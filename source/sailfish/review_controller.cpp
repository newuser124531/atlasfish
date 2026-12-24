#include "sailfish/review_controller.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include "sailfish/account_settings.hpp"
#include <QUuid>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>
#include <cmath>

namespace sailfish
{
using namespace review;
namespace
{
qint64 now() { return QDateTime::currentMSecsSinceEpoch() / 1000; }
QByteArray json(QVariantMap const & fields)
{
  return QJsonDocument(QJsonObject::fromVariantMap(fields)).toJson(QJsonDocument::Compact);
}
QString const kSaved = "reviews/session";
QString const kLinked = "reviews/linked";
QString const kForget = "reviews/forget";
constexpr int kBrowserTimeoutMs = 5 * 60 * 1000;
}
struct ReviewController::Fetch
{
  QString sub, did;
  QVariantMap versions, draft;
  bool deleting = false;
  int offset = 0, limit = 50;
  quint64 generation = 0;
};

ReviewController::ReviewController(Services * services, QString const & dir)
  : m_services(services), m_store(dir), m_index(m_store.ratings())
{
  services->setParent(this);
  setObjectName("atlasfishReviews");
  m_clock.start();
  auto settings = AccountSettings();
  m_forget = settings.value(kForget, false).toBool();
  m_saved = !m_forget && settings.value(kSaved, false).toBool();
  m_linked = m_saved && settings.value(kLinked, false).toBool();
  m_online = services->online();
  services->networkChanged = [this] { updateNetwork(); };
  m_networkCheck.setInterval(15000);
  connect(&m_networkCheck, &QTimer::timeout, this, &ReviewController::updateNetwork);
  m_refreshTimer.setSingleShot(true);
  connect(&m_refreshTimer, &QTimer::timeout, this, [this] {
    if (m_clock.elapsed() >= m_nextAuto && !m_loading) refresh();
  });
  m_loginDeadline.setSingleShot(true);
  connect(&m_loginDeadline, &QTimer::timeout, this, &ReviewController::browserTimedOut);
  m_restoreTimer.setSingleShot(true);
  connect(&m_restoreTimer, &QTimer::timeout, this, [this] { resumeSaved(false); });
  if (m_saved && !m_linked)
    QTimer::singleShot(0, this, [this] { resumeSaved(false); });
}
ReviewController * ReviewController::instance()
{
  return QCoreApplication::instance()->findChild<ReviewController *>("atlasfishReviews");
}
void ReviewController::status(QString const & key, int storageError)
{
  m_message = key;
  m_storageError = storageError;
  emit changed();
}
void ReviewController::fail(QString const & key, int storageError)
{
  m_busy = m_loading = false;
  status(key, storageError);
}
// Invalidate the job before aborting. Qt can emit finished() synchronously.
// User-initiated writes and account actions are never replayed on reconnection.
void ReviewController::cancelRead()
{
  ++m_generation;
  m_refreshTimer.stop();
  if (!m_loading) return;
  m_loading = false;
  m_services->cancelRead();
}
void ReviewController::updateNetwork()
{
  bool const online = m_services->online();
  if (online == m_online) return;
  m_online = online;
  if (!online)
  {
    // The browser can finish after a bearer switch. Keep the pending state
    // until the original deadline, a valid return or an explicit cancellation.
    if (!m_expectedBinding.isEmpty()) linkFailed();
    cancelRead();
    m_live = false;
  }
  scheduleRefresh();
  emit changed();
  if (m_online) resumeSaved(false);
}
void ReviewController::scheduleRefresh()
{
  m_refreshTimer.stop();
  m_networkCheck.stop();
  if (!m_online)
  {
    // Local checks only, also covering devices with no connectivity change signals.
    if (!m_subject.isEmpty() || (m_saved && m_did.isEmpty())) m_networkCheck.start();
    return;
  }
  if (m_subject.isEmpty()) return;
  if (!Store::fresh(m_store.snapshot(m_subject), now()))
    m_refreshTimer.start(static_cast<int>(qMax<qint64>(350, m_nextAuto - m_clock.elapsed())));
}
void ReviewController::present()
{
  auto cache = m_store.snapshot(m_subject);
  m_updated = cache.value("time").toDouble();
  m_rows = cache.isEmpty() ? m_offline : cache.value("rows").toList();
  m_stars = summary(m_rows).stars;
}
void ReviewController::select(QString const & sub, QString const & name, QVariantList const & offline)
{
  bool different = sub != m_subject;
  if (different)
  {
    cancelRead();
    m_live = false;
    m_online = m_services->online();
    if (!busy() && !waiting()) { m_message.clear(); m_storageError = 0; }
  }
  m_subject = sub;
  m_title = name;
  m_offline = offline;
  present();
  emit changed();
  if (different) scheduleRefresh();
}
void ReviewController::indexChanged()
{
  auto const ratings = m_store.ratings();
  if (ratings == m_index) return;
  m_index = ratings;
  emit ratingsChanged();
}
void ReviewController::clearCache()
{
  if (busy()) return;
  cancelRead();
  m_live = false;
  if (!m_store.clear()) return status("disk_error");
  m_published.clear();
  present();
  indexChanged();
  status("rv_cleared");
}

// Link consent lasts for a single authorisation. A browser-only session is
// independent of the editor and may belong to another OpenStreetMap account.
bool ReviewController::beginLink(bool renewEditor)
{
  if (busy() || waiting() || !m_online) return false;
  if (m_linked ? (!renewEditor || !m_editorBinding.isEmpty()) : (m_saved && m_did.isEmpty())) return false;
  cancelRead();
  m_linking = true;
  m_browserExpires = m_clock.elapsed() + kBrowserTimeoutMs;
  m_loginDeadline.start(kBrowserTimeoutMs);
  status("cmf_link_wait_browser");
  return true;
}

bool ReviewController::editorCallbackAccepted()
{
  if (!m_linking || !m_browserExpires) return false;
  if (m_clock.elapsed() >= m_browserExpires)
  {
    browserTimedOut();
    return false;
  }
  m_browserExpires = 0;
  m_loginDeadline.stop();
  status("cmf_link_verifying");
  return true;
}

void ReviewController::linkFailed(QString const & key)
{
  if (!m_linking && m_expectedBinding.isEmpty()) return;
  m_loginDeadline.stop();
  m_browserExpires = 0;
  bool const cancelBrowser = m_linking;
  m_linking = false;
  ++m_exchangeId;
  m_expectedBinding.clear();
  revoke(m_pendingToken);
  m_pendingToken.clear();
  m_pendingDid.clear();
  if (cancelBrowser) emit linkCancelled();
  fail(key);
}

void ReviewController::exchange(QString const & idToken, QString const & binding)
{
  if (!m_linking) return;
  static QRegularExpression const jwt(QStringLiteral("\\A[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+\\z"));
  m_online = m_services->online();
  if (!m_online) return linkFailed("rv_disconnected");
  if (binding.isEmpty() || (!m_editorBinding.isEmpty() && binding != m_editorBinding) ||
      idToken.size() > 32768 || !jwt.match(idToken).hasMatch())
    return linkFailed();

  // The signer validates the ID token. Never derive an identity from its unverified claims.
  m_linking = false;
  m_loginDeadline.stop();
  m_browserExpires = 0;
  m_expectedBinding = binding;
  m_busy = true;
  auto const attempt = ++m_exchangeId;
  // Bound the wait for a delayed device-lock decision, even after the HTTP reply.
  QTimer::singleShot(90000, this, [this, attempt] {
    if (attempt == m_exchangeId && !m_expectedBinding.isEmpty()) linkFailed();
  });
  status({});
  m_services->request(Call::Exchange, json({{"client_id",QString::fromLatin1(kClientId)},{"id_token",idToken}}),
    [this, attempt](int code, QByteArray const & body) {
      auto const result = QJsonDocument::fromJson(body).object();
      auto const token = result.value("session_token").toString();
      auto const did = result.value("did").toString();
      if (attempt != m_exchangeId)
      {
        if (code == 200) revoke(token);
        return;
      }
      if (code == 400 || code == 404) return linkFailed("cmf_link_registration");
      if (code == 401) return linkFailed("cmf_link_rejected");
      if (code != 200 || token.isEmpty() || token.size() > 4096 || !identity(did) ||
          QUuid(result.value("reviewer_id").toString()).isNull())
      {
        if (code == 200) revoke(token);
        return linkFailed();
      }
      if (!m_did.isEmpty() && m_did != did)
      {
        // Keep an independent session until a replacement for the same reviewer is saved.
        revoke(token);
        return linkFailed("cmf_link_mismatch");
      }
      m_pendingToken = token;
      m_pendingDid = did;
      completeExchange();
    });
}

void ReviewController::editorReady(QString const & binding)
{
  if (binding != m_editorBinding)
  {
    m_restoreTimer.stop();
    m_restoreRetries = 0;
  }
  m_editorBinding = binding;
  if (m_expectedBinding.isEmpty()) return;
  if (binding != m_expectedBinding) return linkFailed();
  completeExchange();
}

void ReviewController::completeExchange()
{
  // The exchange starts immediately, even if secure storage is still prompting
  // for the editor login. Both must succeed before a linked session can be used.
  if (m_pendingToken.isEmpty() || m_editorBinding != m_expectedBinding) return;
  auto const token = m_pendingToken;
  auto const did = m_pendingDid;
  m_expectedBinding.clear();
  m_pendingToken.clear();
  m_pendingDid.clear();
  authenticate(token, did, false, m_editorBinding);
}

bool ReviewController::beginEditorLogout()
{
  if (busy()) return false;
  m_restoreTimer.stop();
  if (m_linking) cancel();
  m_editorLeaving = true;
  emit changed();
  return true;
}

void ReviewController::finishEditorLogout(bool removed)
{
  m_editorLeaving = false;
  if (removed) m_editorBinding.clear();
  if (removed && m_linked) return logout();
  emit changed();
}

bool ReviewController::resumeSaved(bool interactive)
{
  if (busy() || waiting() || m_forget || !m_did.isEmpty()) return false;
  if (interactive && (!m_saved || !m_services->online())) return false;
  bool const knownIndependent = m_saved && !m_linked;
  if (!interactive && m_editorBinding.isEmpty() && !knownIndependent) return false;
  m_restoreTimer.stop();
  cancelRead();
  m_busy = true;
  status({});
  m_services->secret(interactive ? SecretOp::Read : SecretOp::ReadQuiet, {},
    [this, interactive, knownIndependent](int error, QByteArray const & data) {
    if (error == kSecretNotFound && m_saved)
      return expire(true);
    if (error)
    {
      if (!interactive && error != kSecretNotFound) retrySessionRestore();
      return fail(interactive || m_saved ? "rv_unlock" : "", interactive || m_saved ? error : 0);
    }
    auto const saved = QJsonDocument::fromJson(data).object();
    if (!identity(saved.value("did").toString())) return fail(interactive || m_saved ? "rv_unlock" : "");
    auto const binding = saved.value("editor").toString();
    if (!interactive)
    {
      // Recover a linked session only for the matching unlocked editor.
      // Independent sessions must have been explicitly saved by this app.
      bool const matchingEditor = !binding.isEmpty() && binding == m_editorBinding;
      bool const savedIndependent = knownIndependent && !saved.contains("editor");
      if (!matchingEditor && !savedIndependent) return fail(m_saved ? "cmf_link_unlock" : "");
    }
    else if (m_linked || saved.contains("editor"))
    {
      if (m_editorBinding.isEmpty()) return fail(interactive ? "cmf_link_unlock" : "");
      if (binding != m_editorBinding)
        return expire(true);
    }
    auto const token = saved.value("token").toString();
    if (token.isEmpty() || token.size() > 4096) return fail(interactive ? "rv_unlock" : "");
    // A matched encrypted record is enough to know a session can be unlocked.
    // The signer still has to confirm the account before it can be used.
    if ((!m_saved || (!m_linked && !binding.isEmpty())) && !rememberSession(binding))
      return fail("cmf_link_storage", -1);
    m_online = m_services->online();
    if (!m_online)
    {
      scheduleRefresh();
      if (!interactive) retrySessionRestore();
      return fail("rv_disconnected");
    }
    authenticate(token, saved.value("did").toString(), true, binding, !interactive);
  });
  return true;
}

void ReviewController::login()
{
  if (busy() || waiting() || !m_did.isEmpty()) return;
  if (!m_online) return;
  if (m_saved) { resumeSaved(true); return; }
  cancelRead();
  QFile file("/dev/urandom");
  if (!file.open(QIODevice::ReadOnly)) return status("rv_failed");
  auto bytes = file.read(32);
  if (bytes.size() != 32) return status("rv_failed");
  m_state = QString::fromLatin1(bytes.toHex());
  if (!m_services->launch(m_state))
  {
    m_state.clear();
    return status("rv_failed");
  }
  m_browserExpires = m_clock.elapsed() + kBrowserTimeoutMs;
  m_loginDeadline.start(kBrowserTimeoutMs);
  status("cmf_link_wait_browser");
}

void ReviewController::cancel()
{
  if (m_linking) return linkFailed({});
  m_state.clear();
  m_browserExpires = 0;
  m_loginDeadline.stop();
  status({});
}

void ReviewController::browserTimedOut()
{
  if (m_linking) return linkFailed("cmf_link_callback_timeout");
  m_state.clear();
  m_browserExpires = 0;
  status("cmf_link_callback_timeout");
}

void ReviewController::callback(QString const & link)
{
  QUrl url(link, QUrl::StrictMode);
  if (m_state.isEmpty() || link.size() > 8192 || !url.isValid() || url.scheme() != "atlasfish" ||
      url.authority() != "oauth2" || url.path() != "/mangrove/callback" || url.hasQuery()) return;
  QUrlQuery q(url.fragment(QUrl::FullyEncoded));
  auto single = [&q](QString const & name) {
    auto const values = q.allQueryItemValues(name, QUrl::FullyDecoded);
    return values.size() == 1 ? values.first() : QString();
  };
  if (single("state") != m_state) return;
  // Check monotonic time as well as the timer. The phone may have been asleep.
  if (m_clock.elapsed() >= m_browserExpires) return browserTimedOut();
  m_state.clear();
  m_browserExpires = 0;
  m_loginDeadline.stop();
  if (q.hasQueryItem("error")) return fail("rv_failed");
  m_online = m_services->online();
  if (!m_online) return fail("rv_disconnected");
  authenticate(single("session_token"), single("did"), false);
}

void ReviewController::revoke(QString const & token)
{
  if (m_online && !token.isEmpty() && token.size() <= 4096)
    m_services->request(Call::Revoke, json({{"session_token",token}}), [](int, QByteArray const &){});
}

void ReviewController::authenticate(QString const & token, QString const & expected, bool restoring,
                                    QString const & binding, bool quiet)
{
  if (token.isEmpty() || token.size() > 4096 || !identity(expected)) return fail("rv_failed");
  m_busy = true;
  status({});
  m_services->request(Call::Account, json({{"session_token",token}}),
    [this, token, expected, restoring, binding, quiet](int code, QByteArray const & data) {
      if (restoring && !binding.isEmpty() && binding != m_editorBinding)
        return fail(quiet ? "" : "cmf_link_unlock");
      if (code == 401)
      {
        if (!restoring) return fail(binding.isEmpty() ? "rv_failed" : "cmf_link_rejected");
        return expire(true);
      }
      auto account = QJsonDocument::fromJson(data).object();
      if (code != 200 || account.value("did").toString() != expected)
      {
        if (!restoring) revoke(token);
        if (quiet && (code == 0 || code == 408 || code == 429 || code >= 500))
          retrySessionRestore(code == 429 ? 60000 : 0);
        return fail(quiet && code == 0 ? "rv_disconnected" : "rv_failed");
      }
      auto name = account.value("account_name").toString();
      auto const signerKey = account.value("public_key").toString();
      auto ready = [this, token, expected, name, binding, signerKey, restoring](int error, QByteArray const &) {
        if (error) { revoke(token); return fail("cmf_link_storage", error); }
        if (!rememberSession(binding))
        {
          if (!restoring && m_token != token) revoke(token);
          return fail("cmf_link_storage", -1);
        }
        if (m_token != token) revoke(m_token);
        m_restoreRetries = 0;
        m_token = token;
        m_did = expected;
        m_signerKey = signerKey.size() <= 2048 ? signerKey.simplified().remove(' ') : QString();
        m_account = name.isEmpty() ? expected : name;
        m_busy = false;
        status({});
      };
      if (restoring) return ready(0, {});
      QVariantMap secret{{"token",token},{"did",expected}};
      if (!binding.isEmpty()) secret["editor"] = binding;
      m_services->secret(SecretOp::Store, json(secret), ready);
    });
}

bool ReviewController::rememberSession(QString const & binding)
{
  auto settings = AccountSettings();
  settings.setValue(kSaved, true);
  settings.setValue(kLinked, !binding.isEmpty());
  settings.setValue(kForget, false);
  settings.sync();
  if (settings.status() != QSettings::NoError)
  {
    settings.setValue(kSaved, m_saved);
    settings.setValue(kLinked, m_linked);
    settings.setValue(kForget, m_forget);
    return false;
  }
  m_saved = true;
  m_forget = false;
  m_linked = !binding.isEmpty();
  return true;
}

void ReviewController::retrySessionRestore(int minimumDelay)
{
  static int const delays[] = {2000, 5000, 15000};
  if (m_restoreRetries >= 3 || m_restoreTimer.isActive()) return;
  m_restoreTimer.start(qMax(delays[m_restoreRetries++], minimumDelay));
}

void ReviewController::expire(bool expired)
{
  m_restoreTimer.stop();
  auto settings = AccountSettings();
  settings.setValue(kForget, true);
  settings.setValue(kSaved, false);
  settings.setValue(kLinked, false);
  settings.sync();
  if (settings.status() != QSettings::NoError)
  {
    settings.setValue(kForget, m_forget);
    settings.setValue(kSaved, m_saved);
    settings.setValue(kLinked, m_linked);
    return fail("cmf_link_storage", -1);
  }

  // An old record can survive a denied deletion. Keep it signed out until
  // the user explicitly signs in and successfully saves a fresh session.
  m_busy = true;
  m_forget = true;
  m_saved = m_linked = false;
  if (!expired) revoke(m_token);
  m_token.clear();
  m_account.clear();
  m_did.clear();
  m_signerKey.clear();
  m_published.clear();
  emit changed();
  m_services->secret(SecretOp::Remove, {}, [this, expired](int error, QByteArray const &) {
    fail(error ? "rv_unlock" : expired ? "rv_login" : "", error);
  });
}
void ReviewController::logout()
{
  if (busy()) return;
  cancelRead();
  cancel();
  expire(false);
}

bool ReviewController::canManage(QVariantMap const & row) const
{
  auto const issuer = row.value("issuer").toString();
  return !m_did.isEmpty() && row.value("did") == m_did &&
         signature(row.value("root").toString()) && parse(row.value("subject").toString()).valid() &&
         (issuer.isEmpty() || m_signerKey.isEmpty() || issuer.simplified().remove(' ') == m_signerKey);
}
QVariantMap ReviewController::findOwn(QVariantList const & rows, QString const & sub, QString const & root) const
{
  auto const place = parse(sub);
  for (auto const & value : rows)
  {
    auto const row = value.toMap();
    if ((!root.isEmpty() && row.value("root") != root) || !canManage(row)) continue;
    if (matches(place, parse(row.value("subject").toString()))) return row;
  }
  return {};
}
QVariantMap ReviewController::own(QString const & sub, QString const & root) const
{
  auto row = findOwn(m_store.snapshot(sub).value("rows").toList(), sub, root);
  if (row.isEmpty()) row = findOwn(m_published, sub, root);
  return row;
}
bool ReviewController::known(QString const & sub) const
{
  if (sub.isEmpty()) return false;
  if (sub == m_subject || !m_store.draft(sub).isEmpty()) return true;
  for (auto const & row : m_published)
    if (row.toMap().value("subject") == sub) return true;
  return false;
}
QVariantMap ReviewController::editor(QString const & sub, QString const & root) const
{
  auto const place = parse(sub);
  if (!known(sub) || !place.valid()) return {};
  auto result = m_store.draft(sub);
  if (result.isEmpty() || (!root.isEmpty() && result.value("root") != root)) result = own(sub, root);
  if (!root.isEmpty() && result.isEmpty()) return {};
  result["subject"] = sub;
  result["name"] = place.name;
  return result;
}
bool ReviewController::save(QString const & sub, double stars, QString const & text, QString const & name,
                            QString const & root)
{
  if (!known(sub) || !std::isfinite(stars) || stars < 0 || stars > 5 ||
      name.toUcs4().size() > 50 || text.toUcs4().size() > 1000) return false;
  auto const draft = m_store.draft(sub);
  if (!root.isEmpty() && !draft.isEmpty() && draft.value("root") != root)
  {
    status("rv_existing");
    return false;
  }
  auto row = editor(sub, root);
  if (row.isEmpty()) return false;
  if (!row.value("did").toString().isEmpty() && !m_did.isEmpty() && row.value("did") != m_did)
  {
    status("rv_other");
    return false;
  }
  if (row.value("did").toString().isEmpty()) row["did"] = m_did;
  row["time"] = now();
  row["stars"] = stars;
  row["opinion"] = text;
  row["author"] = name;
  if (!m_store.save(row)) { status("disk_error"); return false; }
  emit changed();
  return true;
}
void ReviewController::discard(QString const & sub)
{
  if (!busy()) status(m_store.discard(sub) ? QString() : QString("disk_error"));
}
bool ReviewController::locate(QString const & sub)
{
  auto const place = parse(sub);
  return m_openPlace && place.valid() && known(sub) && std::abs(place.lat) < 85.1 && m_openPlace(place);
}
void ReviewController::publish(QString const & sub)
{
  if (busy() || waiting()) return;
  auto draft = m_store.draft(sub);
  if (draft.isEmpty() || draft.value("stars").toDouble() < 1) return status("rv_stars");
  if (!m_online) return;
  if (m_did.isEmpty()) return status("rv_login");
  if (!draft.value("did").toString().isEmpty() && draft.value("did") != m_did) return status("rv_other");
  if (draft.value("did").toString().isEmpty())
  {
    draft["did"] = m_did;
    if (!m_store.save(draft)) return status("disk_error");
  }
  beginRead(sub, {}, draft);
}
void ReviewController::remove(QString const & sub, QString const & root)
{
  if (busy() || waiting() || !known(sub) || !signature(root)) return;
  auto const row = own(sub, root);
  if (row.isEmpty()) return;
  beginRead(sub, {}, row, true);
}
void ReviewController::refresh()
{
  if (m_online && !m_loading && !busy() && !waiting() && !m_subject.isEmpty()) beginRead(m_subject, {});
}
void ReviewController::refreshMine()
{
  if (!busy() && !waiting() && !m_did.isEmpty()) beginRead({}, m_did);
}

void ReviewController::beginRead(QString const & sub, QString const & did, QVariantMap const & draft, bool deleting)
{
  if (!m_online) return;
  if (m_clock.elapsed() < m_nextAuto) return status("rv_failed");
  cancelRead();
  auto job = std::make_shared<Fetch>();
  job->sub = sub;
  job->did = did;
  job->draft = draft;
  job->deleting = deleting;
  job->generation = ++m_generation;
  m_busy = !draft.isEmpty() || !did.isEmpty();
  m_loading = !m_busy;
  status({});
  page(job);
}
void ReviewController::page(std::shared_ptr<Fetch> const & job)
{
  bool const passive = job->did.isEmpty() && job->draft.isEmpty();
  if (passive && job->generation != m_generation) return;
  if (!m_online) return fail(passive ? "" : "rv_failed");
  auto delay = m_nextRequest - m_clock.elapsed();
  if (delay > 0)
  {
    QTimer::singleShot(static_cast<int>(delay), this, [this, job] { page(job); });
    return;
  }
  m_nextRequest = m_clock.elapsed() + 350;
  auto data = job->did.isEmpty() ? "sub=" + QUrl::toPercentEncoding(job->sub)
                                : "did=" + QUrl::toPercentEncoding(job->did) + "&issuers=true";
  data += "&latest_edits_only=true&limit=" + QByteArray::number(job->limit) +
          "&offset=" + QByteArray::number(job->offset);
  m_services->request(Call::Reviews, data, [this, job, passive](int code, QByteArray const & bytes) {
    if (passive && job->generation != m_generation) return;
    if (passive && !code)
    {
      // A link may have no Internet access. Retain local data and back off.
      m_live = false;
      m_loading = false;
      updateNetwork();
      if (m_online) m_refreshTimer.start(60000);
      return status({});
    }
    if (code == 429) m_nextAuto = m_clock.elapsed() + 60000;
    if (code == 413 && job->limit > 5) { job->limit /= 2; return page(job); }
    int count = 0;
    if (code != 200 || !appendPage(bytes, job->sub, job->did, job->versions, count)
        || count > job->limit || job->offset + count > 5000) return fail("rv_failed");
    job->offset += count;
    if (count == job->limit) return page(job);
    auto rows = newest(job->versions);
    if (!job->sub.isEmpty() && m_store.awaiting(job->sub, rows, now()))
      return fail("rv_failed"); // Retain acknowledged data until the read endpoint catches up.
    if (!job->draft.isEmpty()) return write(job, rows);
    if (!job->did.isEmpty()) m_published = m_store.reconcile(job->did, rows, now());
    else
    {
      if (!m_store.replace(job->sub, rows, now())) return fail("disk_error");
      m_live = m_online;
      present();
      indexChanged();
    }
    fail({});
  });
}

// Always check the complete server snapshot first. This also covers a lost POST response.
void ReviewController::write(std::shared_ptr<Fetch> const & job, QVariantList const & rows)
{
  if (!m_online) return fail("rv_failed");
  auto const previous = job->draft.value("root").toString();
  auto const existing = findOwn(rows, job->sub, previous);
  auto const root = existing.value("root").toString();
  if (job->draft.value("did") != m_did || m_did.isEmpty()) return fail("rv_other");
  if (previous != root || (!root.isEmpty() && existing.value("signature") != job->draft.value("signature")))
  {
    // No implicit replacement. Let the user inspect the existing review before retrying.
    if (!m_store.replace(job->sub, rows, now())) return fail("disk_error");
    if (job->sub == m_subject) present();
    indexChanged();
    if (!job->deleting && !root.isEmpty() && m_store.draft(job->sub) == job->draft)
    {
      auto copy = job->draft;
      copy["root"] = root;
      copy["signature"] = existing.value("signature").toString();
      if (!m_store.save(copy)) return fail("disk_error");
    }
    return fail("rv_existing");
  }
  QVariantMap payload;
  payload["sub"] = root.isEmpty() ? job->sub : "urn:maresi:" + root;
  if (!root.isEmpty()) payload["action"] = job->deleting ? "delete" : "edit";
  if (!job->deleting)
  {
    if (m_store.draft(job->sub) != job->draft) return fail("rv_existing");
    payload["rating"] = qRound((job->draft.value("stars").toDouble() - 1) * 25);
    auto text = job->draft.value("opinion").toString();
    if (!text.isEmpty()) payload["opinion"] = text;
    QVariantMap meta;
    auto name = job->draft.value("author").toString();
    if (!name.isEmpty()) meta["nickname"] = name;
    auto license = existing.value("license").toString();
    if (!license.isEmpty()) meta["license"] = license;
    if (!meta.isEmpty()) payload["metadata"] = meta;
  }
  m_services->request(Call::Sign, json({{"session_token",m_token},{"review",payload}}),
    [this, job, rows, root](int code, QByteArray const & data) {
      if (code == 401) return expire(true);
      auto result = QJsonDocument::fromJson(data).object();
      auto jwt = result.value("jwt").toString().toLatin1();
      auto sig = result.value("signature").toString();
      if (code != 200 || result.value("did").toString() != m_did || !signature(sig) ||
          jwt.count('.') != 2 || !jwt.endsWith("." + sig.toLatin1())) return fail("rv_failed");
      if (!m_online) return fail("rv_failed");
      m_services->request(Call::Submit, jwt, [this, job, rows, root, sig](int statusCode, QByteArray const &) {
        if (statusCode != 200) return fail("rv_failed");
        auto row = job->draft;
        row["time"] = now();
        row["signature"] = sig;
        row["root"] = root.isEmpty() ? sig : root;
        row["issuer"] = m_signerKey;
        if (row.value("license").toString().isEmpty()) row["license"] = "CC-BY-4.0";
        finish(job, rows, row);
      });
    });
}

void ReviewController::finish(std::shared_ptr<Fetch> const & job, QVariantList const & rows, QVariantMap const & row)
{
  auto update = [&](QVariantList list) {
    for (auto it = list.begin(); it != list.end();)
      if (it->toMap().value("root") == row.value("root")) it = list.erase(it);
      else ++it;
    if (!job->deleting) list.prepend(row);
    return list;
  };
  auto fresh = update(rows);
  auto confirmation = row;
  confirmation["removed"] = job->deleting;
  auto const saved = m_store.replace(job->sub, fresh, now(), confirmation);
  m_published = update(m_published);
  bool cleared = true;
  if (!job->deleting && m_store.draft(job->sub) == job->draft)
    cleared = saved && m_store.discard(job->sub);
  if (job->sub == m_subject)
  {
    m_live = m_online && saved;
    m_rows = fresh;
    m_updated = now();
    m_stars = summary(fresh).stars;
  }
  indexChanged();
  fail(!saved || !cleared ? "disk_error" : job->deleting ? "rv_deleted" : "rv_published");
  if (!job->deleting && cleared && m_store.draft(job->sub).isEmpty()) emit submitted(job->sub);
}
}
