#include "sailfish/review_api.hpp"

#include <QDesktopServices>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkConfigurationManager>
#include <QNetworkInterface>
#include <QPointer>
#include "sailfish/account_settings.hpp"
#include <QTimer>
#include <QUuid>
#include <QUrl>
#include <Secrets/secretmanager.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>

namespace sailfish
{
namespace review
{
namespace
{
using namespace Sailfish::Secrets;
constexpr char kSigner[] = "https://signer.mangrove.reviews";
constexpr char kApi[] = "https://api.mangrove.reviews";
constexpr char kSecretSlot[] = "reviews/secretSlot";

bool secretSlot()
{
  return AccountSettings().value(kSecretSlot, false).toBool();
}

class NativeServices final : public Services
{
  QNetworkAccessManager m_http;
  QNetworkConfigurationManager m_bearer;
  QPointer<QNetworkReply> m_read;
  SecretManager m_secrets;

public:
  NativeServices()
  {
    auto changed = [this] { if (networkChanged) networkChanged(); };
    connect(&m_bearer, &QNetworkConfigurationManager::onlineStateChanged, this, changed);
    connect(&m_http, &QNetworkAccessManager::networkAccessibleChanged, this, changed);
  }

  bool online() const override
  {
    if (m_http.networkAccessible() == QNetworkAccessManager::NotAccessible) return false;
    if (!m_bearer.allConfigurations().isEmpty()) return m_bearer.isOnline();
    // A missing bearer plugin is common on some targets. Check local interfaces only.
    for (auto const & iface : QNetworkInterface::allInterfaces())
    {
      auto const flags = iface.flags();
      if (flags.testFlag(QNetworkInterface::IsUp) && flags.testFlag(QNetworkInterface::IsRunning) &&
          !flags.testFlag(QNetworkInterface::IsLoopBack) && !iface.addressEntries().isEmpty()) return true;
    }
    return false;
  }

  void cancelRead() override
  {
    if (m_read && m_read->isRunning()) m_read->abort();
  }

  bool launch(QString const & state) override
  {
    if (QUuid(QString::fromLatin1(kClientId)).isNull()) return false;
    QByteArray const link = QByteArray(kSigner) + "/auth/login?provider=osm&client_id=" + kClientId +
        "&redirect_uri=" + QUrl::toPercentEncoding("atlasfish://oauth2/mangrove/callback") +
        "&state=" + state.toLatin1();
    return QDesktopServices::openUrl(QUrl::fromEncoded(link, QUrl::StrictMode));
  }

  void request(Call call, QByteArray const & data, Reply done) override
  {
    if (!online()) return done(0, {});
    // No arbitrary hosts, ambient cookies, redirects, query-string credentials or disk caching.
    QByteArray endpoint;
    switch (call)
    {
    case Call::Reviews: endpoint = QByteArray(kApi) + "/reviews?" + data; break;
    case Call::Submit: endpoint = QByteArray(kApi) + "/submit"; break;
    case Call::Exchange: endpoint = QByteArray(kSigner) + "/auth/osm-id-token"; break;
    case Call::Account: endpoint = QByteArray(kSigner) + "/account"; break;
    case Call::Sign: endpoint = QByteArray(kSigner) + "/reviews/sign"; break;
    case Call::Revoke: endpoint = QByteArray(kSigner) + "/auth/revoke"; break;
    }
    QNetworkRequest req(QUrl::fromEncoded(endpoint, QUrl::StrictMode));
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    req.setRawHeader("User-Agent", "AtlasFish/1.0.10 (+https://github.com/newuser124531/atlasfish)");
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Accept", call == Call::Submit ? "*/*" : "application/json");
    if (call != Call::Reviews)
      req.setRawHeader("Content-Type", call == Call::Submit ? "text/plain" : "application/json");
    auto * reply = call == Call::Reviews ? m_http.get(req) : m_http.post(req, data);
    if (call == Call::Reviews) m_read = reply;
    QTimer::singleShot(18000, reply, [reply] { if (reply->isRunning()) reply->abort(); });
    connect(reply, &QIODevice::readyRead, reply, [reply] {
      if (reply->bytesAvailable() > 1024 * 1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
      int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
      if (reply->error() != QNetworkReply::NoError && status < 400) status = 0;
      reply->deleteLater();
      done(status, status == 200 ? reply->readAll() : QByteArray());
    });
  }

  void secret(SecretOp op, QByteArray const & data, SecretReply done) override
  {
    bool const active = secretSlot();
    if (op == SecretOp::Store)
      return saveSecret(active, !active, data, true, done);
    if (op == SecretOp::Read || op == SecretOp::ReadQuiet)
      return readSecret(active, op == SecretOp::Read, [done](int error, QByteArray const & bytes) {
        done(error == Result::InvalidSecretError ? kSecretNotFound : error, bytes);
      });
    // An explicit selection prevents quiet restore from recovering an old
    // alternate record after logout, even if we could not remove it.
    auto settings = AccountSettings();
    if (!settings.contains(kSecretSlot))
    {
      settings.setValue(kSecretSlot, active);
      settings.sync();
      if (settings.status() != QSettings::NoError) return done(-1, {});
    }
    secretRequest(SecretOp::Remove, active, {}, true, [this, active, done](int error, QByteArray const &) {
      if (error) return done(error, {});
      secretRequest(SecretOp::Remove, !active, {}, false, [done](int, QByteArray const &) { done(0, {}); });
    });
  }

private:
  void readSecret(bool active, bool interactive, SecretReply done)
  {
    if (interactive || AccountSettings().contains(kSecretSlot))
      return secretRequest(SecretOp::Read, active, {}, interactive, done);

    // Recover a missing slot preference only when the default slot is empty.
    // A denied read or an explicitly selected slot must not use a stale entry.
    secretRequest(SecretOp::Read, active, {}, false, [this, active, done](int error, QByteArray const & data) {
      if (error != Result::InvalidSecretError || AccountSettings().contains(kSecretSlot)) return done(error, data);
      secretRequest(SecretOp::Read, !active, {}, false, [active, done](int alternateError, QByteArray const & alternate) {
        if (alternateError) return done(alternateError, {});
        auto settings = AccountSettings();
        if (settings.contains(kSecretSlot)) return done(-1, {});
        settings.setValue(kSecretSlot, !active);
        settings.sync();
        if (settings.status() != QSettings::NoError) return done(-1, {});
        done(0, alternate);
      });
    });
  }

  void saveSecret(bool active, bool slot, QByteArray const & data, bool replaceInactive, SecretReply done)
  {
    auto blocked = [this, active, slot, data, done](int error) {
      if (slot != active && secretSlot() == active &&
          (error == Result::PermissionsError || error == Result::SecretAlreadyExistsError))
      {
        // An insert-only write to the selected slot succeeds only if it is empty.
        return saveSecret(active, active, data, false, [done, error](int fallback, QByteArray const &) {
          done(fallback == Result::SecretAlreadyExistsError ? error : fallback, {});
        });
      }
      done(error, {});
    };
    secretRequest(SecretOp::Store, slot, data, true, [this, active, slot, data, replaceInactive, done, blocked](int error, QByteArray const &) {
      // Some Sailfish plugins only insert standalone secrets. Clean an inactive
      // record on a confirmed collision, once, and keep the active record intact.
      if (error == Result::SecretAlreadyExistsError && replaceInactive && secretSlot() == active)
      {
        return secretRequest(SecretOp::Remove, slot, {}, true, [this, active, slot, data, done, blocked](int err, QByteArray const &) {
          if (err) return blocked(err);
          if (secretSlot() != active) return done(-1, {});
          saveSecret(active, slot, data, false, done);
        });
      }
      if (error) return blocked(error);
      if (slot == active) return done(0, {});
      auto settings = AccountSettings();
      settings.setValue(kSecretSlot, slot);
      settings.sync();
      if (settings.status() != QSettings::NoError)
      {
        settings.setValue(kSecretSlot, active);
        return done(-1, {});
      }
      // The new session is now durable. A locked old slot can be cleaned later.
      secretRequest(SecretOp::Remove, active, {}, false, [done](int, QByteArray const &) { done(0, {}); });
    });
  }

  void secretRequest(SecretOp op, bool slot, QByteArray const & data, bool interactive, SecretReply done)
  {
    Secret::Identifier const id(slot ? QStringLiteral("app.atlasfish.atlasfish.mangrove-session-next")
                                    : QStringLiteral("app.atlasfish.atlasfish.mangrove-session"), QString(),
                                SecretManager::DefaultStoragePluginName);
    auto const interaction = interactive ? SecretManager::SystemInteraction : SecretManager::PreventInteraction;
    Request * request = nullptr;
    StoredSecretRequest * read = nullptr;
    if (op == SecretOp::Read)
    {
      read = new StoredSecretRequest(this);
      read->setIdentifier(id);
      read->setUserInteractionMode(interaction);
      request = read;
    }
    else if (op == SecretOp::Store)
    {
      auto * put = new StoreSecretRequest(this);
      Secret value{id};
      value.setType(Secret::TypeBlob);
      value.setData(data);
      put->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
      put->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
      put->setAccessControlMode(SecretManager::OwnerOnlyMode);
      put->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);
      put->setUserInteractionMode(interaction);
      put->setSecret(value);
      request = put;
    }
    else
    {
      auto * del = new DeleteSecretRequest(this);
      del->setIdentifier(id);
      del->setUserInteractionMode(interaction);
      request = del;
    }
    request->setManager(&m_secrets);
    connect(request, &Request::statusChanged, this, [request, read, done, op] {
      if (request->status() != Request::Finished) return;
      auto result = request->result();
      bool ok = result.code() == Result::Succeeded ||
                (op == SecretOp::Remove && result.errorCode() == Result::InvalidSecretError);
      request->deleteLater();
      int const error = result.errorCode();
      done(ok ? 0 : (error ? error : -1), ok && read ? read->secret().data() : QByteArray());
    });
    request->startRequest();
  }
};
}
Services * createServices() { return new NativeServices; }
}
}
