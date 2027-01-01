// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>
#include <QDesktopServices>
#include <QUrl>
#include <QStringList>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRegularExpression>
#include "sailfish/account_settings.hpp"
#include <QTimer>
#include <QUrlQuery>
#include "sailfish/osm_account.hpp"
#include "sailfish/review_controller.hpp"

#include "sailfish/helpers.hpp"

#include "editor/osm_auth.hpp"
#include "editor/osm_editor.hpp"

#include "platform/platform.hpp"

#include "std/target_os.hpp"
#include "platform/settings.hpp"

#include "base/timer.hpp"

#include <QDesktopServices>
#include <QGuiApplication>
#include <QPointer>
#include <QUrl>

namespace sailfish
{
namespace
{
std::string_view constexpr kToken = "AtlasFishOsmToken";
std::string_view constexpr kStored = "AtlasFishOsmSecureSession";
std::string_view constexpr kUserName = "AtlasFishOsmUserName";
std::string_view constexpr kChangesets = "AtlasFishOsmChangesets";
std::string_view constexpr kImageUrl = "AtlasFishOsmImageUrl";
constexpr char kOsmSecretSlot[] = "osm/secretSlot";
constexpr char kOsmSignedOut[] = "osm/signedOut";

using namespace Sailfish::Secrets;
bool OsmSecretSlot()
{
  return AccountSettings().value(kOsmSecretSlot, false).toBool();
}
bool OsmSignedOut()
{
  return AccountSettings().value(kOsmSignedOut, false).toBool();
}
Secret::Identifier OsmSecretId(bool alternate)
{
  return Secret::Identifier(alternate ? QStringLiteral("app.atlasfish.atlasfish.osm-token-next")
                                      : QStringLiteral("app.atlasfish.atlasfish.osm-token"), QString(),
                            SecretManager::DefaultStoragePluginName);
}
// This opaque binding never leaves the device. A replacement editor login
// cannot silently unlock a previous editor's linked review session.
QString EditorBinding(std::string const & token)
{
  if (token.empty()) return {};
  return QString::fromLatin1(QCryptographicHash::hash(QByteArray::fromStdString(token),
                                                     QCryptographicHash::Sha256).toHex());
}
bool ValidToken(QString const & token)
{
  static const QRegularExpression pattern(QStringLiteral("\\A[A-Za-z0-9._~+/=-]{1,8192}\\z"));
  return pattern.match(token).hasMatch();
}

struct EditorProfile
{
  int status = 0;
  quint64 id = 0;
  QString name;
  int changesets = 0;
};

EditorProfile ReadEditorProfile(std::string const & token)
{
  try
  {
    auto const response = osm::OsmOAuth::ServerAuth(token).Request("/user/details.json");
    EditorProfile profile;
    profile.status = response.first;
    if (response.first != osm::OsmOAuth::HTTP::OK || response.second.size() > 65536) return profile;
    auto const user = QJsonDocument::fromJson(QByteArray::fromStdString(response.second))
                          .object().value("user").toObject();
    profile.id = user.value("id").toVariant().toULongLong();
    profile.name = user.value("display_name").toString();
    profile.changesets = user.value("changesets").toObject().value("count").toInt();
    return profile;
  }
  catch (std::exception const &)
  {
    // Avoid logging provider data or credentials during a session check.
    return {};
  }
}
}  // namespace

OsmAccount::OsmAccount(QObject * parent) : QObject(parent)
{
  updateEdits();
  // No background job: upload on start and when the app is put aside.
  connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state)
  {
    if (state != Qt::ApplicationActive)
      uploadChanges();
  });
  // Never retain an access token in ordinary settings. Migrate once, without an
  // unexpected device-lock prompt at startup; if secure storage is locked, sign in again.
  QString const legacy = QString::fromStdString(LoadSetting(kToken, std::string()));
  settings::Delete(kToken);
  settings::Delete(kImageUrl);
  m_loggingIn = true;
  QTimer::singleShot(0, this, [this, legacy] {
    if (!OsmSignedOut() && ValidToken(legacy)) StoreToken(legacy, false);
    else LoadToken(false);
  });
}

bool OsmAccount::loggedIn() const
{
  return !m_token.empty();
}

bool OsmAccount::storedSession() const
{
  return !OsmSignedOut() && LoadSetting(kStored, false);
}

bool OsmAccount::canUnlock() const
{
  return storedSession() && !m_unlockFailed;
}

void OsmAccount::LoadToken(bool interactive)
{
  if (OsmSignedOut())
  {
    m_loggingIn = false;
    emit busyChanged();
    emit changed();
    return;
  }
  using namespace Sailfish::Secrets;
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  auto * req = new StoredSecretRequest(this);
  req->setManager(m_secretManager);
  req->setIdentifier(OsmSecretId(OsmSecretSlot()));
  req->setUserInteractionMode(interactive ? SecretManager::SystemInteraction : SecretManager::PreventInteraction);
  connect(req, &Request::statusChanged, this, [this, req, interactive] {
    if (req->status() != Request::Finished) return;
    m_loggingIn = false;
    if (req->result().code() == Result::Succeeded) {
      auto const token = QString::fromUtf8(req->secret().data());
      if (ValidToken(token)) { m_token = token.toStdString(); settings::Set(kStored, true); }
    } else if (req->result().errorCode() == Result::InvalidSecretError) {
      settings::Delete(kStored);
      settings::Delete(kUserName);
      settings::Delete(kChangesets);
    }
    req->deleteLater();
    m_unlockFailed = interactive && !loggedIn();
    if (m_reviews) {
      m_reviews->editorReady(EditorBinding(m_token));
      if (loggedIn()) m_reviews->resumeSaved(interactive && m_reviews->linked());
    }
    emit busyChanged(); emit changed();
    if (loggedIn())
    {
      if (interactive && m_reviews && canLinkReviews() && m_reviews->beginLink()) return startBrowser(true);
      LoadProfile();
      uploadChanges();
    }
    else if (interactive) emit loginFailed(QStringLiteral("Could not unlock OpenStreetMap. Sign in to renew the session."));
  });
  req->startRequest();
}

void OsmAccount::StoreToken(QString const & token, bool interactive)
{
  m_loggingIn = true;
  emit busyChanged();
  bool const active = OsmSecretSlot();
  WriteToken(token, interactive, active, !active, true);
}

void OsmAccount::WriteToken(QString const & token, bool interactive, bool active, bool slot, bool replaceInactive)
{
  using namespace Sailfish::Secrets;
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  auto * req = new StoreSecretRequest(this);
  Secret secret{OsmSecretId(slot)};
  secret.setType(Secret::TypeBlob);
  secret.setData(token.toUtf8());
  req->setManager(m_secretManager);
  req->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
  req->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
  req->setAccessControlMode(SecretManager::OwnerOnlyMode);
  req->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);
  req->setUserInteractionMode(interactive ? SecretManager::SystemInteraction : SecretManager::PreventInteraction);
  req->setSecret(secret);
  auto failed = [this](int error) {
    m_loggingIn = false;
    if (m_reviews) m_reviews->linkFailed();
    emit busyChanged();
    emit loginFailed(QStringLiteral("Could not save the OpenStreetMap session (%1).").arg(error));
  };
  auto blocked = [this, token, interactive, active, slot, failed](int error) {
    // If the inactive entry is protected, an insert-only write can still fill an empty active slot.
    if (slot != active && !loggedIn() && OsmSecretSlot() == active &&
        (error == Result::PermissionsError || error == Result::SecretAlreadyExistsError))
      return WriteToken(token, interactive, active, active, false);
    failed(error);
  };
  connect(req, &Request::statusChanged, this, [this, req, token, interactive, active, slot, replaceInactive, failed, blocked] {
    if (req->status() != Request::Finished) return;
    auto const result = req->result();
    req->deleteLater();
    // An interrupted write can leave the inactive entry occupied. Only an
    // explicit duplicate permits deleting that entry before one retry.
    if (result.errorCode() == Result::SecretAlreadyExistsError && replaceInactive && OsmSecretSlot() == active)
      return RemoveToken(slot, interactive, [this, token, interactive, active, slot, failed, blocked](int error) {
        if (error) return blocked(error);
        if (OsmSecretSlot() != active) return failed(-1);
        WriteToken(token, interactive, active, slot, false);
      });
    if (result.code() != Result::Succeeded) return blocked(result.errorCode());
    auto slotSettings = AccountSettings();
    bool const signedOut = slotSettings.value(kOsmSignedOut, false).toBool();
    slotSettings.setValue(kOsmSecretSlot, slot);
    slotSettings.remove(kOsmSignedOut);
    slotSettings.sync();
    if (slotSettings.status() != QSettings::NoError)
    {
      slotSettings.setValue(kOsmSecretSlot, active);
      if (signedOut) slotSettings.setValue(kOsmSignedOut, true);
      return failed(-1);
    }
    m_token = token.toStdString();
    m_profileId = 0;
    m_checkingProfile = false;
    m_unlockFailed = false;
    settings::Set(kStored, true);
    auto stored = [this, interactive](int) {
      m_loggingIn = false;
      if (m_reviews)
      {
        m_reviews->editorReady(EditorBinding(m_token));
        if (m_reviews->linked()) m_reviews->resumeSaved(interactive);
      }
      emit busyChanged(); emit changed();
      LoadProfile();
      uploadChanges();
    };
    if (slot != active) RemoveToken(active, false, stored);
    else stored(0);
  });
  req->startRequest();
}

QString OsmAccount::userName() const
{
  return QString::fromStdString(LoadSetting(kUserName, std::string()));
}

int OsmAccount::changesets() const
{
  return LoadSetting(kChangesets, -1);
}

QString OsmAccount::historyUrl() const
{
  return QString::fromStdString(osm::OsmOAuth::ServerAuth().GetHistoryURL(userName().toStdString()));
}

QString OsmAccount::notesUrl() const
{
  return QString::fromStdString(osm::OsmOAuth::ServerAuth().GetNotesURL(userName().toStdString()));
}

QString OsmAccount::imageUrl() const
{
  return QString::fromStdString(LoadSetting(kImageUrl, std::string()));
}

QString OsmAccount::registrationUrl() const
{
  return QString::fromStdString(osm::OsmOAuth::ServerAuth().GetRegistrationURL());
}

// SailNav native OAuth 2 authorisation. The existing OSM editor still owns the token,
// profile, and pending edits. No client secret or password is needed.
namespace
{
constexpr char kSailNavOsmClient[] = "AtlasFishOsmPublicClientId";
constexpr char kSailNavDefaultOsmClient[] = "WW3sS67nRLyZvCpmep1AtoyLJV_e35eEUJM09S-FO6k";
constexpr char kSailNavRedirect[] = "atlasfish://oauth2/osm/callback";
constexpr char kSailNavScopes[] = "read_prefs write_api write_notes";

QByteArray SailNavRandom()
{
  QFile random(QStringLiteral("/dev/urandom"));
  if (!random.open(QIODevice::ReadOnly))
    return {};
  QByteArray bytes = random.read(32);
  if (bytes.size() != 32)
    return {};
  return bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QByteArray SailNavForm(QList<QPair<QString, QString>> const & fields)
{
  QByteArray data;
  for (auto const & field : fields)
  {
    if (!data.isEmpty())
      data += '&';
    data += QUrl::toPercentEncoding(field.first);
    data += '=';
    data += QUrl::toPercentEncoding(field.second);
  }
  return data;
}
}  // namespace

QString OsmAccount::sailNavClientId() const
{
  auto const configured = LoadSetting(kSailNavOsmClient, std::string(kSailNavDefaultOsmClient));
  return QString::fromStdString(configured.empty() ? std::string(kSailNavDefaultOsmClient) : configured);
}

bool OsmAccount::setSailNavClientId(QString const & client)
{
  QString const value = client.trimmed();
  static const QRegularExpression valid(QStringLiteral("\\A[A-Za-z0-9_-]{16,200}\\z"));
  if (loggedIn() || storedSession() || busy() || !valid.match(value).hasMatch())
    return false;
  CancelSailNavLogin();
  settings::Set(kSailNavOsmClient, value.toStdString());
  emit changed();
  return true;
}

void OsmAccount::CancelSailNavLogin()
{
  bool const wasWaiting = waitingForBrowser();
  m_atlasfishState.clear();
  m_atlasfishVerifier.clear();
  m_atlasfishLoginAge.invalidate();
  if (m_atlasfishReply)
  {
    auto * reply = m_atlasfishReply.data();
    m_atlasfishReply.clear();
    reply->abort();
    reply->deleteLater();
    m_loggingIn = false;
  }
  if (wasWaiting) emit busyChanged();
}

void OsmAccount::setReviewController(ReviewController * controller)
{
  m_reviews = controller;
  connect(controller, &QObject::destroyed, this, [this] { m_reviews = nullptr; });
  connect(controller, &ReviewController::linkCancelled, this, [this] {
    if (!m_loginWithReviews) return;
    m_loginWithReviews = false;
    ++m_loginSerial;
    CancelSailNavLogin();
    emit busyChanged();
  });
  connect(this, &OsmAccount::loginFailed, controller, [this] {
    if (m_loginWithReviews && m_reviews) m_reviews->linkFailed();
  });
}

bool OsmAccount::canLinkReviews() const
{
  return sailNavClientId() == QString::fromLatin1(kSailNavDefaultOsmClient) &&
         (loggedIn() || !canUnlock());
}

void OsmAccount::cancelBrowserLogin()
{
  if (!waitingForBrowser()) return;
  if (m_loginWithReviews && m_reviews) m_reviews->cancel();
  else CancelSailNavLogin();
}

void OsmAccount::loginInBrowser()
{
  if (busy()) return;
  if (!loggedIn() && canUnlock()) {
    m_loggingIn = true; emit busyChanged(); LoadToken(true); return;
  }
  if (loggedIn() && m_reviews && m_reviews->locked())
  {
    m_reviews->resumeSaved(true);
    return;
  }
  bool const reviews = m_reviews && canLinkReviews() && m_reviews->beginLink(!loggedIn());
  if (!loggedIn() || reviews) startBrowser(reviews);
}

void OsmAccount::startBrowser(bool reviews)
{
  CancelSailNavLogin();
  ++m_loginSerial;
  m_loginWithReviews = reviews;
  emit busyChanged();
  QString const client = sailNavClientId();
  if (client.isEmpty())
  {
    emit loginFailed(QStringLiteral("Register Newuser Atlas and save its public Client ID under Saved & OSM."));
    return;
  }
  m_atlasfishState = SailNavRandom();
  m_atlasfishVerifier = SailNavRandom();
  if (m_atlasfishState.isEmpty() || m_atlasfishVerifier.isEmpty())
  {
    CancelSailNavLogin();
    emit loginFailed(QStringLiteral("Secure random data is unavailable. Sign-in was not started."));
    return;
  }
  QByteArray const challenge = QCryptographicHash::hash(m_atlasfishVerifier, QCryptographicHash::Sha256)
                                 .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
  // Only the explicit combined-login action requests an OpenID credential.
  QString scopes = QString::fromLatin1(kSailNavScopes);
  if (reviews) scopes += QStringLiteral(" openid");
  QByteArray const query = SailNavForm({{"response_type", "code"}, {"client_id", client},
      {"redirect_uri", QString::fromLatin1(kSailNavRedirect)}, {"scope", scopes},
      {"state", QString::fromLatin1(m_atlasfishState)}, {"code_challenge", QString::fromLatin1(challenge)},
      {"code_challenge_method", "S256"}});
  m_atlasfishLoginAge.start();
  emit busyChanged();
  if (!QDesktopServices::openUrl(QUrl::fromEncoded(QByteArray("https://www.openstreetmap.org/oauth2/authorize?") + query)))
  {
    CancelSailNavLogin();
    emit loginFailed(QStringLiteral("Could not open the browser for OpenStreetMap sign-in."));
    return;
  }
  QTimer::singleShot(10 * 60 * 1000, this, [this, serial = m_loginSerial] {
    if (serial != m_loginSerial || !waitingForBrowser()) return;
    cancelBrowserLogin();
    emit loginFailed(QStringLiteral("OpenStreetMap sign-in timed out."));
  });
}

void OsmAccount::LoginWithCode(QString const & callback)
{
  // This slot accepts the entire dedicated callback, never an unverified code.
  QUrl const url(callback, QUrl::StrictMode);
  if (!url.isValid() || url.scheme() != QStringLiteral("atlasfish") ||
      url.authority() != QStringLiteral("oauth2") || url.path() != QStringLiteral("/osm/callback") ||
      url.hasFragment() || callback.size() > 8192 || m_loggingIn || m_uploading ||
      (loggedIn() && !m_loginWithReviews) ||
      m_atlasfishState.isEmpty() || !m_atlasfishLoginAge.isValid())
    return;
  if (m_atlasfishLoginAge.elapsed() > 10 * 60 * 1000)
  {
    CancelSailNavLogin();
    emit loginFailed(QStringLiteral("Sign-in expired. Start a new browser sign-in."));
    return;
  }
  QUrlQuery const query(url);
  auto const states = query.allQueryItemValues(QStringLiteral("state"), QUrl::FullyDecoded);
  auto const codes = query.allQueryItemValues(QStringLiteral("code"), QUrl::FullyDecoded);
  if (states.size() != 1 || states.front().toLatin1() != m_atlasfishState)
    return;
  QByteArray const verifier = m_atlasfishVerifier;
  CancelSailNavLogin();  // Consume the matching state before exchanging a code.
  if (query.hasQueryItem(QStringLiteral("error")) || codes.size() != 1 || codes.front().isEmpty() || codes.front().size() > 2048)
  {
    emit loginFailed(QStringLiteral("OpenStreetMap sign-in was cancelled or returned an invalid response."));
    return;
  }
  if (m_loginWithReviews && (!m_reviews || !m_reviews->editorCallbackAccepted()))
    return;
  QByteArray const form = SailNavForm({{"grant_type", "authorization_code"}, {"code", codes.front()},
      {"client_id", sailNavClientId()}, {"redirect_uri", QString::fromLatin1(kSailNavRedirect)},
      {"code_verifier", QString::fromLatin1(verifier)}});
  QNetworkRequest request(QUrl(QStringLiteral("https://www.openstreetmap.org/oauth2/token")));
  request.setRawHeader("User-Agent", "AtlasFish/1.0.10");
  request.setRawHeader("Accept", "application/json");
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
  request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
  request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
  request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
  m_loggingIn = true;
  emit busyChanged();
  auto * reply = m_atlasfishNetwork.post(request, form);
  m_atlasfishReply = reply;
  QPointer<QNetworkReply> guard(reply);
  connect(reply, &QNetworkReply::readyRead, this, [guard]() {
    if (guard && guard->bytesAvailable() > 65536)
    {
      guard->setProperty("atlasfishOversize", true);
      guard->abort();
    }
  });
  QTimer::singleShot(20000, this, [this, guard]() {
    if (guard && m_atlasfishReply.data() == guard.data() && !guard->isFinished())
    {
      guard->setProperty("atlasfishTimeout", true);
      guard->abort();
    }
  });
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    if (m_atlasfishReply.data() != reply)
      return;
    m_atlasfishReply.clear();
    m_loggingIn = false;
    int const status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    auto const networkError = reply->error();
    bool const redirected = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid() ||
                            (status >= 300 && status < 400);
    bool const oversized = reply->property("atlasfishOversize").toBool() || reply->bytesAvailable() > 65536;
    bool const timedOut = reply->property("atlasfishTimeout").toBool() || networkError == QNetworkReply::TimeoutError;
    bool const validReply = networkError == QNetworkReply::NoError && status == 200 && !redirected && !oversized && !timedOut;
    // Parse bounded error responses too. Never display or log the response body,
    // error_description, tokens, the callback URL, authorisation code or verifier.
    QJsonObject const result = !oversized && !redirected && !timedOut
        ? QJsonDocument::fromJson(reply->readAll()).object() : QJsonObject();
    reply->deleteLater();
    QString const token = result.value(QStringLiteral("access_token")).toString();
    QString const type = result.value(QStringLiteral("token_type")).toString();
    QStringList const granted = result.value(QStringLiteral("scope")).toString().split(' ', QString::SkipEmptyParts);
    bool const scopeOK = !result.contains(QStringLiteral("scope")) ||
      (granted.contains(QStringLiteral("read_prefs")) && granted.contains(QStringLiteral("write_api")) && granted.contains(QStringLiteral("write_notes")));
    static const QRegularExpression tokenPattern(QStringLiteral("\\A[A-Za-z0-9._~+/=-]{1,8192}\\z"));
    if (!validReply || !scopeOK || type.compare(QStringLiteral("Bearer"), Qt::CaseInsensitive) != 0 ||
        !tokenPattern.match(token).hasMatch() || (loggedIn() && !m_loginWithReviews))
    {
      emit busyChanged();
      QString reason;
      QString const error = result.value(QStringLiteral("error")).toString();
      if (oversized || redirected)
        reason = QStringLiteral("Unexpected sign-in response. Try again.");
      else if (timedOut)
        reason = QStringLiteral("OpenStreetMap did not respond in time. Try again.");
      else if (networkError == QNetworkReply::SslHandshakeFailedError)
        reason = QStringLiteral("Could not establish a secure connection to OpenStreetMap.");
      else if (error == QStringLiteral("invalid_client") || error == QStringLiteral("unauthorized_client"))
        reason = QStringLiteral("OpenStreetMap rejected the application. Check the public OAuth registration.");
      else if (error == QStringLiteral("invalid_grant"))
        reason = QStringLiteral("OpenStreetMap rejected or expired the sign-in code. Start a new sign-in.");
      else if (error == QStringLiteral("invalid_scope") || (validReply && !scopeOK))
        reason = QStringLiteral("OpenStreetMap did not grant the required map and note permissions.");
      else if (error == QStringLiteral("access_denied"))
        reason = QStringLiteral("OpenStreetMap access was denied.");
      else if (status == 429)
        reason = QStringLiteral("Too many requests to OpenStreetMap. Try again later.");
      else if (status >= 500)
        reason = QStringLiteral("OpenStreetMap is temporarily unavailable. Try again later.");
      else if (status == 0)
        reason = QStringLiteral("Could not connect to OpenStreetMap. Check your connection and try again.");
      else if (validReply)
        reason = QStringLiteral("OpenStreetMap returned an invalid sign-in response.");
      else
        reason = QStringLiteral("OpenStreetMap rejected the sign-in request.");
      if (status >= 100 && status <= 599)
        reason += QStringLiteral(" (HTTP %1)").arg(status);
      emit loginFailed(reason);
      return;
    }
    if (m_loginWithReviews && m_reviews)
    {
      QString const idToken = result.value(QStringLiteral("id_token")).toString();
      bool const openid = !result.contains(QStringLiteral("scope")) || granted.contains(QStringLiteral("openid"));
      if (!openid || idToken.isEmpty() || idToken == token)
      {
        m_reviews->linkFailed("cmf_link_rejected");
        if (loggedIn()) return;
      }
      else if (loggedIn())
      {
        // An upgrade must not overwrite the editor's existing token or upload
        // pending edits with the browser's potentially different account.
        return verifyExistingEditor(token, idToken);
      }
      else
      {
        m_loginWithReviews = false;
        m_reviews->exchange(idToken, EditorBinding(token.toStdString()));
      }
    }
    // Only an owner-only encrypted secret is accepted; never fall back to plaintext.
    StoreToken(token, true);
  });
}

void OsmAccount::verifyExistingEditor(QString const & access, QString const & idToken)
{
  auto const serial = m_loginSerial;
  // Ask OSM for the numeric account ID. Display names can change, and the
  // opaque ID token is for the signer to validate, never for local authorisation.
  QPointer<OsmAccount> self(this);
  QElapsedTimer age;
  age.start();
  QTimer::singleShot(20000, this, [this, serial] {
    if (m_reviews && m_loginWithReviews && serial == m_loginSerial) m_reviews->linkFailed();
  });
  GetPlatform().RunTask(Platform::Thread::Network,
      [self, serial, age, access, idToken, original = m_token, knownId = m_profileId] {
    auto const current = knownId ? knownId : ReadEditorProfile(original).id;
    auto const fresh = ReadEditorProfile(access.toStdString()).id;
    GetPlatform().RunTask(Platform::Thread::Gui, [self, serial, age, current, fresh, idToken] {
      if (!self || !self->m_reviews || !self->m_loginWithReviews || serial != self->m_loginSerial) return;
      if (!fresh || !current || age.elapsed() > 20000) return self->m_reviews->linkFailed();
      if (fresh != current) return self->m_reviews->linkFailed("cmf_link_mismatch");
      self->m_loginWithReviews = false;
      self->m_reviews->exchange(idToken, EditorBinding(self->m_token));
      emit self->busyChanged();
    });
  });
}

void OsmAccount::logout()
{
  if (busy() || (m_reviews && !m_reviews->beginEditorLogout())) return;
  CancelSailNavLogin();
  m_loggingIn = true;
  emit busyChanged();
  auto state = AccountSettings();
  state.setValue(kOsmSignedOut, true);
  state.sync();
  if (state.status() != QSettings::NoError)
  {
    state.remove(kOsmSignedOut);
    m_loggingIn = false;
    if (m_reviews) m_reviews->finishEditorLogout(false);
    emit busyChanged();
    emit loginFailed(QStringLiteral("Could not save your OpenStreetMap sign-out on this device."));
    return;
  }

  // Keep the slot selection for cleanup and rotation, but never restore it
  // while the signed-out marker is present.
  m_token.clear();
  m_profileId = 0;
  m_checkingProfile = false;
  m_unlockFailed = false;
  settings::Delete(kStored);
  settings::Delete(kToken);
  settings::Delete(kUserName);
  settings::Delete(kChangesets);
  settings::Delete(kImageUrl);
  if (m_reviews) m_reviews->finishEditorLogout(true);
  emit changed();
  bool const active = OsmSecretSlot();
  auto finished = [this](int error) {
    m_loggingIn = false;
    emit busyChanged();
    if (error)
      emit loginFailed(QStringLiteral("Signed out of Newuser Atlas. Could not remove the saved OpenStreetMap credential (%1).")
                       .arg(error));
  };
  RemoveToken(active, true, [this, active, finished](int error) {
    RemoveToken(!active, false, [finished, error](int) { finished(error); });
  });
}

void OsmAccount::RemoveToken(bool slot, bool interactive, std::function<void(int)> done)
{
  using namespace Sailfish::Secrets;
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  auto * req = new DeleteSecretRequest(this);
  req->setManager(m_secretManager);
  req->setIdentifier(OsmSecretId(slot));
  req->setUserInteractionMode(interactive ? SecretManager::SystemInteraction : SecretManager::PreventInteraction);
  connect(req, &Request::statusChanged, this, [req, done] {
    if (req->status() != Request::Finished) return;
    bool const removed = req->result().code() == Result::Succeeded ||
                         req->result().errorCode() == Result::InvalidSecretError;
    int const error = req->result().errorCode();
    req->deleteLater();
    done(removed ? 0 : (error ? error : -1));
  });
  req->startRequest();
}

void OsmAccount::LoadProfile()
{
  if (!loggedIn() || m_checkingProfile) return;
  m_checkingProfile = true;
  QPointer<OsmAccount> self(this);
  GetPlatform().RunTask(Platform::Thread::Network, [self, token = m_token]
  {
    auto const profile = ReadEditorProfile(token);
    GetPlatform().RunTask(Platform::Thread::Gui, [self, profile, token]
    {
      if (!self || self->m_token != token)
        return;
      self->m_checkingProfile = false;
      if (profile.status == osm::OsmOAuth::HTTP::BadAuth)
      {
        self->m_token.clear();
        self->m_profileId = 0;
        self->m_unlockFailed = true;
        if (self->m_reviews) self->m_reviews->editorReady({});
        emit self->changed();
        emit self->loginFailed(QStringLiteral("OpenStreetMap session expired. Sign in again."));
        return;
      }
      if (!profile.id) return;
      bool const firstCheck = self->m_profileId == 0;
      self->m_profileId = profile.id;
      settings::Set(kUserName, profile.name.toStdString());
      settings::Set(kChangesets, profile.changesets);
      settings::Delete(kImageUrl);
      emit self->changed();
      if (firstCheck) self->uploadChanges();
    });
  });
}

void OsmAccount::uploadChanges()
{
  // A new edit or note counts even when it can't go up yet.
  updateEdits();
  auto const token = m_token;
  if (token.empty() || busy())
    return;
  if (!m_profileId) return LoadProfile();

  m_uploading = true;
  emit busyChanged();
  // CoMaps uploads synchronously, and calls back only if there were edits to upload.
  QPointer<OsmAccount> self(this);
  GetPlatform().RunTask(Platform::Thread::Network, [self, token]
  {
    bool uploaded = false;
    auto const onFinish = [&uploaded](osm::Editor::UploadResult result)
    { uploaded = result == osm::Editor::UploadResult::Success; };
    // Identify this independent application in OSM edits.
    osm::Editor::Instance().UploadChanges(
        token, {{"created_by", "AtlasFish " OMIM_OS_NAME " 1.0.10"}}, onFinish);

    GetPlatform().RunTask(Platform::Thread::Gui, [self, uploaded]
    {
      if (!self)
        return;
      self->m_uploading = false;
      emit self->busyChanged();
      self->updateEdits();
      if (uploaded)
        self->LoadProfile();
    });
  });
}

void OsmAccount::updateEdits()
{
  auto const stats = osm::Editor::Instance().GetStats();
  m_pendingEdits = static_cast<int>(stats.m_edits.size() - stats.m_uploadedCount);
  m_lastUpload = stats.m_lastUploadTimestamp == base::INVALID_TIME_STAMP
                   ? QDateTime()
                   : QDateTime::fromTime_t(static_cast<uint>(stats.m_lastUploadTimestamp));
  emit editsChanged();
}
}  // namespace sailfish
