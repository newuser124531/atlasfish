// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0
#include "sailfish/indoor_positioning.hpp"
#include "sailfish/location_policy.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDateTime>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>

namespace sailfish
{
namespace
{
constexpr int kLimit = 8192;
constexpr int kInterval = 12000;
constexpr int kRetry = 30000;
QString const kConnman = QStringLiteral("net.connman");
QString const kOfono = QStringLiteral("org.ofono");

QList<QVariantMap> Objects(QDBusMessage const & msg)
{
  QList<QVariantMap> rows;
  if (msg.type() != QDBusMessage::ReplyMessage || msg.signature() != "a(oa{sv})")
    return rows;
  auto const array = msg.arguments().first().value<QDBusArgument>();
  array.beginArray();
  while (!array.atEnd())
  {
    QDBusObjectPath path;
    QVariantMap fields;
    array.beginStructure();
    array >> path >> fields;
    array.endStructure();
    fields.insert("_path", path.path());
    rows.append(fields);
  }
  array.endArray();
  return rows;
}
}  // namespace

radio::Policy IndoorPositioning::Policy()
{
  QString const path = QStringLiteral("/var/lib/location/location.conf");
  QFile file(QFile::exists(path) ? path : QStringLiteral("/etc/location/location.conf"));
  if (!file.open(QIODevice::ReadOnly) || file.size() > 65536)
    return {};
  return radio::Policy::Read(file.readAll());
}

IndoorPositioning::IndoorPositioning()
{
  m_clock.start();
  m_timer.setSingleShot(true);
  m_timer.setTimerType(Qt::PreciseTimer);
  connect(&m_timer, &QTimer::timeout, this, &IndoorPositioning::Begin);
}

IndoorPositioning::~IndoorPositioning() { Cancel(); }

void IndoorPositioning::Cancel()
{
  ++m_generation;
  m_timer.stop();
  for (auto * lookup : {&m_beacon, &m_here})
  {
    if (auto * pending = lookup->reply.data())
    {
      lookup->reply.clear();
      pending->abort();
    }
  }
  m_cell = {};
  m_macs.clear();
}

void IndoorPositioning::SetActive(bool active)
{
  if (m_active == active)
    return;
  Cancel();
  m_active = active;
  m_status.clear();
  if (active)
  {
    m_posts = 0;
    Schedule();
  }
  else
    m_satellite.invalidate();
}

void IndoorPositioning::Configure(bool enabled, QString const & key)
{
  QString const credential = enabled && QRegularExpression("^[A-Za-z0-9_-]{12,256}$").match(key).hasMatch()
                             ? key : QString();
  if (enabled == m_enabled && credential == m_key)
    return;
  Cancel();
  m_enabled = enabled;
  m_key = credential;
  m_here = {};
  m_status.clear();
  Schedule();
}

QVariantMap IndoorPositioning::Status() const
{
  auto const describe = [this](Lookup const & lookup) {
    if (!m_enabled) return tr("Off");
    if (!m_active) return tr("Idle");
    if (!m_status.isEmpty()) return m_status;
    return lookup.status.isEmpty() ? tr("Waiting") : lookup.status;
  };
  return {{"beacon", describe(m_beacon)}, {"requests", m_posts},
          {"here", m_key.isEmpty() ? tr("Off") : describe(m_here)}};
}

// Share one scan between the online services. Each has its own cooldown so
// a rejected key, a rate limit or a coverage gap never blocks the other.
void IndoorPositioning::Schedule()
{
  if (!m_active || !m_enabled || m_beacon.reply || m_here.reply)
    return;
  auto const next = m_key.isEmpty() ? m_beacon.due : std::min(m_beacon.due, m_here.due);
  m_timer.start(int(std::max<qint64>(0, next - m_clock.elapsed())));
}

void IndoorPositioning::Call(QString const & service, QString const & path, QString const & iface,
                             QString const & method, int timeout, std::function<void(QDBusMessage const &)> done)
{
  auto const msg = QDBusMessage::createMethodCall(service, path, iface, method);
  auto * pending = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg, timeout), this);
  auto const generation = m_generation;
  connect(pending, &QDBusPendingCallWatcher::finished, this, [this, generation, done](QDBusPendingCallWatcher * p) {
    p->deleteLater();
    if (m_active && generation == m_generation)
      done(p->reply());
  });
}

void IndoorPositioning::Begin()
{
  if (!m_active || !m_enabled)
    return;
  if (m_satellite.isValid() && m_satellite.elapsed() < 8000)
    return Finish(tr("Using satellite fixes"), 5000);
  auto const policy = Policy();
  if (!policy.wifi && !policy.cell)
    return Finish(tr("Check Sailfish location and online permissions"), kRetry);

  // The measurement cannot be newer than the radio scan. Never use the
  // arrival time of an HTTP reply or a previously cached ConnMan list.
  m_cycle.start();
  m_stamp = QDateTime::currentMSecsSinceEpoch();
  m_status = tr("Checking nearby networks");
  m_cellDone = !policy.cell;
  m_wifiDone = !policy.wifi;
  if (policy.cell)
    Call(kOfono, "/", "org.ofono.Manager", "GetModems", 1500, [this](QDBusMessage const & msg) {
      QStringList paths;
      for (auto const & modem : Objects(msg))
        if (modem.value("Online").toBool() && modem.value("Powered").toBool())
          paths.append(modem.value("_path").toString());
      ReadCell(paths.mid(0, 2));
    });
  if (policy.wifi)
    Call(kConnman, "/", "net.connman.Manager", "GetTechnologies", 1500, [this](QDBusMessage const & msg) {
      for (auto const & tech : Objects(msg))
      {
        if (tech.value("Type").toString() != "wifi" || !tech.value("Powered").toBool())
          continue;
        Call(kConnman, tech.value("_path").toString(), "net.connman.Technology", "Scan", 8000,
             [this](QDBusMessage const & scan) {
          if (scan.type() != QDBusMessage::ReplyMessage)
          {
            m_wifiDone = true;
            return Submit();
          }
          Call(kConnman, "/", "net.connman.Manager", "GetServices", 1500, [this](QDBusMessage const & rows) {
            m_macs = radio::AccessPoints(Objects(rows));
            m_wifiDone = true;
            Submit();
          });
        });
        return;
      }
      m_wifiDone = true;
      Submit();
    });
}

void IndoorPositioning::ReadCell(QStringList paths)
{
  if (paths.isEmpty() || m_cell.cid)
  {
    m_cellDone = true;
    return Submit();
  }
  auto const path = paths.takeFirst();
  Call(kOfono, path, "org.ofono.NetworkRegistration", "GetProperties", 1500, [this, paths](QDBusMessage const & msg) {
    if (msg.type() == QDBusMessage::ReplyMessage && msg.signature() == "a{sv}")
      m_cell = radio::Cell::From(qdbus_cast<QVariantMap>(msg.arguments().first()));
    ReadCell(paths);
  });
}

void IndoorPositioning::Submit()
{
  if (!m_wifiDone || !m_cellDone)
    return;
  auto const policy = Policy();
  if (!policy.cell) m_cell = {};
  if (!policy.wifi) m_macs.clear();
  if (m_cycle.elapsed() >= 12000 || (m_satellite.isValid() && m_satellite.elapsed() < 8000))
    return Finish(tr("Waiting for next scan"), 5000);

  auto const now = m_clock.elapsed();
  m_status.clear();
  if (now >= m_beacon.due)
    Post(radio::Beacon, m_beacon, radio::Request(radio::Beacon, m_macs, m_cell));
  if (!m_key.isEmpty() && now >= m_here.due)
    Post(radio::Here, m_here, radio::Request(radio::Here, m_macs, m_cell));
  Schedule();
}

void IndoorPositioning::Post(radio::Provider provider, Lookup & lookup, QByteArray const & payload)
{
  if (payload.isEmpty())
  {
    lookup.status = tr("No usable Wi-Fi or LTE data");
    lookup.due = m_clock.elapsed() + kRetry;
    return;
  }
  bool const here = provider == radio::Here;
  QUrl url(here ? QStringLiteral("https://positioning.hereapi.com/v2/locate")
                : QStringLiteral("https://api.beacondb.net/v1/geolocate"));
  if (here)
  {
    QUrlQuery query;
    query.addQueryItem("apiKey", m_key);
    url.setQuery(query);
  }
  QNetworkRequest req(url);
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("User-Agent", "AtlasFish/1.0.10 (+https://github.com/newuser124531/atlasfish)");
  req.setRawHeader("Cache-Control", "no-store");
  req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
  req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
  req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
  if (!m_http)
    m_http = new QNetworkAccessManager(this);
  lookup.status = m_macs.size() >= 2 ? tr("Looking up Wi-Fi") : tr("Looking up LTE");
  lookup.due = m_clock.elapsed() + kInterval;
  ++m_posts;
  auto * reply = m_http->post(req, payload);
  lookup.reply = reply;
  auto const generation = m_generation;
  reply->setReadBufferSize(kLimit + 1);
  connect(reply, &QNetworkReply::readyRead, reply, [reply] {
    if (reply->bytesAvailable() > kLimit)
      reply->abort();
  });
  QTimer::singleShot(6000, reply, [reply] { if (reply->isRunning()) reply->abort(); });
  connect(reply, &QNetworkReply::finished, this, [this, reply, generation, provider, &lookup] {
    reply->deleteLater();
    if (generation != m_generation || !m_active)
      return;
    lookup.reply.clear();
    int const code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (code == 401 || code == 403)
      return Complete(lookup, tr("Access denied"), 300000);
    if (code == 429)
      return Complete(lookup, tr("Service rate limit"), 300000);
    if (code == 404)
      return Complete(lookup, tr("No coverage for this scan"), 60000);
    if (reply->error() != QNetworkReply::NoError || code != 200 || reply->bytesAvailable() > kLimit ||
        reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid())
      return Complete(lookup, tr("Lookup failed"), kRetry);
    auto const current = Policy();
    auto const point = radio::Result::Parse(provider, reply->readAll());
    auto const now = QDateTime::currentMSecsSinceEpoch();
    if ((!current.wifi && m_macs.size() >= 2) || (!current.cell && m_cell.cid) ||
        !point.radius || now < m_stamp || now - m_stamp >= positioning::kGuidanceAgeMs ||
        m_cycle.elapsed() >= positioning::kGuidanceAgeMs)
      return Complete(lookup, tr("Location unavailable or expired"), kRetry);

    location::GpsInfo info;
    info.m_source = location::EGeoClue2;
    info.m_timestamp = m_stamp / 1000.0;
    info.m_latitude = point.latitude;
    info.m_longitude = point.longitude;
    info.m_horizontalAccuracy = point.radius;
    Complete(lookup, tr("%1 m").arg(std::ceil(point.radius)), 0);
    emit positionUpdated(info, provider == radio::Here ? QStringLiteral("HERE API") : QStringLiteral("beaconDB"));
  });
}

void IndoorPositioning::Complete(Lookup & lookup, QString const & status, int retryMs)
{
  lookup.status = status;
  lookup.due = std::max(lookup.due, m_clock.elapsed() + retryMs);
  if (!m_beacon.reply && !m_here.reply)
  {
    m_macs.clear();
    m_cell = {};
    Schedule();
  }
}

void IndoorPositioning::Finish(QString const & status, int retryMs)
{
  Cancel();
  m_status = status;
  if (retryMs > 0 && m_active && m_enabled)
    m_timer.start(retryMs);
}
}  // namespace sailfish
