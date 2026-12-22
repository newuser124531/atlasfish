#include "sailfish/review_api.hpp"

#include <QDesktopServices>
#include <QNetworkAccessManager>
#include <QNetworkReply>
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
// Replace only with the public UUID issued for this exact redirect. Never use an OAuth token here.
#ifndef ATLASFISH_MANGROVE_CLIENT_ID
#define ATLASFISH_MANGROVE_CLIENT_ID ""
#endif
constexpr char kClientId[] = ATLASFISH_MANGROVE_CLIENT_ID;
constexpr char kSigner[] = "https://signer.mangrove.reviews";
constexpr char kApi[] = "https://api.mangrove.reviews";
class NativeServices final : public Services
{
  QNetworkAccessManager m_http;
  SecretManager m_secrets;

public:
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
    // No arbitrary hosts, ambient cookies, redirects, query-string credentials or disk caching.
    QByteArray endpoint;
    switch (call)
    {
    case Call::Reviews: endpoint = QByteArray(kApi) + "/reviews?" + data; break;
    case Call::Submit: endpoint = QByteArray(kApi) + "/submit"; break;
    case Call::Account: endpoint = QByteArray(kSigner) + "/account"; break;
    case Call::Sign: endpoint = QByteArray(kSigner) + "/reviews/sign"; break;
    case Call::Revoke: endpoint = QByteArray(kSigner) + "/auth/revoke"; break;
    }
    QNetworkRequest req(QUrl::fromEncoded(endpoint, QUrl::StrictMode));
    req.setRawHeader("User-Agent", "AtlasFish/0.6.0 (+https://github.com/newuser124531/atlasfish)");
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Accept", call == Call::Submit ? "*/*" : "application/json");
    if (call != Call::Reviews)
      req.setRawHeader("Content-Type", call == Call::Submit ? "text/plain" : "application/json");
    auto * reply = call == Call::Reviews ? m_http.get(req) : m_http.post(req, data);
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
    Secret::Identifier const id("app.atlasfish.atlasfish.mangrove-session", QString(),
                                SecretManager::DefaultStoragePluginName);
    Request * request = nullptr;
    StoredSecretRequest * read = nullptr;
    if (op == SecretOp::Read)
    {
      read = new StoredSecretRequest(this);
      read->setIdentifier(id);
      read->setUserInteractionMode(SecretManager::SystemInteraction);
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
      put->setUserInteractionMode(SecretManager::SystemInteraction);
      put->setSecret(value);
      request = put;
    }
    else
    {
      auto * del = new DeleteSecretRequest(this);
      del->setIdentifier(id);
      del->setUserInteractionMode(SecretManager::SystemInteraction);
      request = del;
    }
    request->setManager(&m_secrets);
    connect(request, &Request::statusChanged, this, [request, read, done, op] {
      if (request->status() != Request::Finished) return;
      auto result = request->result();
      bool ok = result.code() == Result::Succeeded ||
                (op == SecretOp::Remove && result.errorCode() == Result::InvalidSecretError);
      request->deleteLater();
      done(ok, ok && read ? read->secret().data() : QByteArray());
    });
    request->startRequest();
  }
};
}
Services * createServices() { return new NativeServices; }
}
}
