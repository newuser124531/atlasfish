#include "sailfish/regional_transit.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSslSocket>
#include <QTimer>
#include <QUrlQuery>
#include <cmath>

namespace sailfish
{
namespace
{
constexpr int kMaxRegionalBody = 2 * 1024 * 1024;
bool code(QString const & value, int maxLength = 100)
{
  static QRegularExpression const rx(QStringLiteral("^[A-Za-z0-9_-]+$"));
  return !value.isEmpty() && value.size() <= maxLength && rx.match(value).hasMatch();
}
QUrl endpoint(QString const & host, QString const & path, QString const & key, QString const & id = {})
{
  QUrl url;
  url.setScheme(QStringLiteral("https")); url.setHost(host); url.setPath(path);
  QUrlQuery query;
  if (!key.isEmpty()) query.addQueryItem(QStringLiteral("app_key"), key);
  if (!id.isEmpty()) query.addQueryItem(QStringLiteral("app_id"), id);
  url.setQuery(query);
  return url;
}
}
RegionalTransit::RegionalTransit(QObject * parent) : QObject(parent) {}
RegionalTransit::~RegionalTransit() { abort(); }
void RegionalTransit::abort()
{
  if (m_reply)
  {
    auto * reply = m_reply.data(); m_reply.clear();
    disconnect(reply, nullptr, this, nullptr); reply->abort(); reply->deleteLater();
  }
  m_body.clear();
}
void RegionalTransit::fail(QString const & error)
{
  abort(); m_error = error; m_payload = QVariant(); m_received = 0; emit changed();
}
void RegionalTransit::cancel() { fail(QStringLiteral("Request cancelled.")); }
bool RegionalTransit::begin(QString const & kind)
{
  if (busy()) return false;
  m_kind = kind; m_error.clear(); m_payload = QVariant(); m_received = 0;
  if (!QSslSocket::supportsSsl()) { fail(QStringLiteral("HTTPS unavailable.")); return false; }
  if (m_rate.isValid() && m_rate.elapsed() < 3000) { fail(QStringLiteral("Allow three seconds between regional requests.")); return false; }
  return true;
}
void RegionalTransit::nearbyTfL(double lat, double lon, QString const & rawKey)
{
  if (!begin(QStringLiteral("tfl-nearby"))) return;
  auto const key = rawKey.trimmed();
  if (!std::isfinite(lat) || !std::isfinite(lon) || lat < 51.25 || lat > 51.75 || lon < -0.55 || lon > 0.35 || (!key.isEmpty() && !code(key,256)))
    return fail(QStringLiteral("Choose a location in Greater London."));
  auto url = endpoint(QStringLiteral("api.tfl.gov.uk"), QStringLiteral("/StopPoint"), key);
  QUrlQuery query(url);
  query.addQueryItem("lat", QString::number(lat, 'f', 6));
  query.addQueryItem("lon", QString::number(lon, 'f', 6));
  query.addQueryItem("radius", "500");
  query.addQueryItem("stopTypes", "NaptanMetroStation,NaptanRailStation,NaptanPublicBusCoachTram,NaptanFerryPort");
  query.addQueryItem("useStopPointHierarchy", "false");
  query.addQueryItem("includeLines", "false");
  url.setQuery(query); fetch(url);
}
void RegionalTransit::searchTfL(QString const & input, QString const & rawKey)
{
  if (!begin(QStringLiteral("tfl-search"))) return;
  auto const name = input.trimmed(), key = rawKey.trimmed();
  if (name.isEmpty() || name.size() > 100 || name.contains('/') || name.contains('\\') || name.contains('?') || name.contains('#') || name.contains('%') || (!key.isEmpty() && !code(key,256)))
    return fail(QStringLiteral("Enter a station name and, if required, a valid TfL app key."));
  for (auto c : name) if (c.unicode() < 32 || c.unicode() == 127) return fail(QStringLiteral("Invalid station name."));
  fetch(endpoint(QStringLiteral("api.tfl.gov.uk"), QStringLiteral("/StopPoint/Search/") + name, key));
}
void RegionalTransit::arrivalsTfL(QString const & stopId, QString const & rawKey)
{
  if (!begin(QStringLiteral("tfl-arrivals"))) return;
  auto const id = stopId.trimmed(), key = rawKey.trimmed();
  if (!code(id) || (!key.isEmpty() && !code(key,256))) return fail(QStringLiteral("Choose a TfL stop identifier and, if required, a valid app key."));
  fetch(endpoint(QStringLiteral("api.tfl.gov.uk"), QStringLiteral("/StopPoint/") + id + QStringLiteral("/Arrivals"), key));
}
void RegionalTransit::statusTfL(QString const & rawKey)
{
  if (!begin(QStringLiteral("tfl-status"))) return;
  auto const key = rawKey.trimmed();
  if (!key.isEmpty() && !code(key,256)) return fail(QStringLiteral("Invalid TfL app key."));
  fetch(endpoint(QStringLiteral("api.tfl.gov.uk"), QStringLiteral("/Line/Mode/tube,dlr,overground,elizabeth-line,tram/Status"), key));
}
void RegionalTransit::busTmb(QString const & rawStop, QString const & rawLine, QString const & rawId, QString const & rawKey)
{
  if (!begin(QStringLiteral("tmb-bus"))) return;
  auto const stop = rawStop.trimmed(), line = rawLine.trimmed(), id = rawId.trimmed(), key = rawKey.trimmed();
  static QRegularExpression const stopRx(QStringLiteral("^[0-9]{1,10}$"));
  if (!stopRx.match(stop).hasMatch() || !code(line,20) || !code(id,256) || !code(key,256))
    return fail(QStringLiteral("Enter a TMB bus stop code, line, application ID and key."));
  fetch(endpoint(QStringLiteral("api.tmb.cat"), QStringLiteral("/v1/ibus/lines/") + line + QStringLiteral("/stops/") + stop, key, id));
}
void RegionalTransit::fetch(QUrl const & url)
{
  QNetworkRequest req(url);
  req.setRawHeader("Accept", "application/json"); req.setRawHeader("User-Agent", "AtlasFish/1.0.10");
  // Refuse redirects, TLS failures, and oversized replies; never log URLs or key material.
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
  req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
  req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
  req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
  m_body.clear(); m_rate.start();
  auto * reply = m_network.get(req); m_reply = reply;
  reply->setReadBufferSize(kMaxRegionalBody);
  connect(reply, &QNetworkReply::readyRead, this, [this,reply]
  {
    if (m_reply.data() != reply) return;
    m_body += reply->readAll();
    if (m_body.size() > kMaxRegionalBody) fail(QStringLiteral("Regional response too large."));
  });
  QTimer::singleShot(20000, this, [this, guard=QPointer<QNetworkReply>(reply)]
  { if (guard && m_reply.data() == guard.data()) fail(QStringLiteral("Regional provider timed out.")); });
  connect(reply, &QNetworkReply::finished, this, [this,reply]
  {
    if (m_reply.data() != reply) return;
    m_reply.clear(); m_body += reply->readAll();
    auto const status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    auto const error = reply->error(); reply->deleteLater();
    if (status != 200 || error != QNetworkReply::NoError)
      return fail(status > 0 ? QStringLiteral("Provider returned HTTP %1. Check access, rate limits and credentials.").arg(status) : QStringLiteral("Provider connection failed. Check Internet and HTTPS."));
    if (m_body.size() > kMaxRegionalBody) return fail(QStringLiteral("Regional response too large."));
    QJsonParseError err;
    auto const doc = QJsonDocument::fromJson(m_body, &err); m_body.clear();
    if (err.error != QJsonParseError::NoError || (!doc.isObject() && !doc.isArray())) return fail(QStringLiteral("Unexpected regional provider response."));
    m_payload = doc.toVariant(); m_received = QDateTime::currentMSecsSinceEpoch(); emit changed();
  });
  emit changed();
}
}  // namespace sailfish
