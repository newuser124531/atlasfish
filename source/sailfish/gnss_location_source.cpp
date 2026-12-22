// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0

#include "sailfish/gnss_location_source.hpp"
#include "sailfish/location_policy.hpp"

#include "base/logging.hpp"

#include <QDBusArgument>
#include <QDBusPendingCallWatcher>
#include <QDateTime>
#include <QUuid>

#include <cmath>

namespace sailfish
{
namespace
{
QString const kService = QStringLiteral("org.freedesktop.Geoclue.Providers.Hybris");
QString const kPath = QStringLiteral("/org/freedesktop/Geoclue/Providers/Hybris");
QString const kProvider = QStringLiteral("org.freedesktop.Geoclue");
QString const kPosition = QStringLiteral("org.freedesktop.Geoclue.Position");
QString const kVelocity = QStringLiteral("org.freedesktop.Geoclue.Velocity");

QDBusMessage Call(QString const & interface, QString const & method)
{
  return QDBusMessage::createMethodCall(kService, kPath, interface, method);
}

// GeoClue 1's Position interface sends Unix seconds and degrees. Its accuracy tuple
// contains the accuracy level followed by horizontal and vertical accuracy in metres.
bool ReadPosition(QDBusMessage const & message, location::GpsInfo & fix)
{
  if (message.signature() != QStringLiteral("iiddd(idd)"))
    return false;

  auto const args = message.arguments();
  int const fields = args.at(0).toInt();
  int const stamp = args.at(1).toInt();
  double const lat = args.at(2).toDouble();
  double const lon = args.at(3).toDouble();
  if ((fields & 3) != 3 || stamp <= 0 || !std::isfinite(lat) || !std::isfinite(lon) ||
      std::abs(lat) > 90 || std::abs(lon) > 180)
    return false;

  auto const accuracy = args.at(5).value<QDBusArgument>();
  int level;
  double horizontal, vertical;
  accuracy.beginStructure();
  accuracy >> level >> horizontal >> vertical;
  accuracy.endStructure();

  fix.m_source = location::EGeoClue2;
  fix.m_timestamp = stamp;
  fix.m_latitude = lat;
  fix.m_longitude = lon;
  fix.m_horizontalAccuracy = std::isfinite(horizontal) && horizontal > 0 ? horizontal : 0;
  auto const altitude = args.at(4).toDouble();
  if ((fields & 4) != 0 && std::isfinite(altitude))
  {
    fix.m_altitude = altitude;
    if (std::isfinite(vertical) && vertical > 0)
      fix.m_verticalAccuracy = vertical;
  }
  return true;
}
}  // namespace

GnssLocationSource::GnssLocationSource()
  : m_connectionName(QStringLiteral("AtlasFish GNSS ") + QUuid::createUuid().toString())
  , m_bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_connectionName))
  , m_providerWatcher(kService, m_bus, QDBusServiceWatcher::WatchForOwnerChange)
{
  m_restart.setSingleShot(true);
  connect(&m_restart, &QTimer::timeout, this, &GnssLocationSource::EnsureReference);
  // An accepted AddReference says nothing about whether the receiver is
  // producing fixes. Recover missed signals without dropping the reference.
  m_watchdog.setSingleShot(true);
  connect(&m_watchdog, &QTimer::timeout, this, [this] {
    emit referenceUnavailable();
    EnsureReference();
    m_watchdog.start(10000);
  });
  connect(&m_providerWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
          [this](QString const &, QString const & previous, QString const & current) {
    if (!previous.isEmpty())
    {
      ++m_ownerGeneration;
      m_readPending = false;
      m_referencePending = false;
      m_referenced = false;
      m_loggedFix = false;
      m_velocityStamp = 0;
    }
    if (current.isEmpty())
      m_restart.start(2000);
    else
      EnsureReference();
  });
}

GnssLocationSource::~GnssLocationSource()
{
  if (m_referenced)
    m_bus.send(Call(kProvider, QStringLiteral("RemoveReference")));
  // The provider also releases a reference when its unique D-Bus client disconnects.
  QDBusConnection::disconnectFromBus(m_connectionName);
}

bool GnssLocationSource::Start()
{
  if (!m_bus.isConnected() ||
      !m_bus.connect(kService, kPath, kPosition, QStringLiteral("PositionChanged"),
                     this, SLOT(OnPosition(QDBusMessage))))
    return false;

  m_bus.connect(kService, kPath, kVelocity, QStringLiteral("VelocityChanged"),
                this, SLOT(OnVelocity(int,int,double,double,double)));
  m_listening = true;
  m_watchdog.start(2500);
  EnsureReference();
  return true;
}

void GnssLocationSource::EnsureReference()
{
  if (!m_listening || m_referencePending)
    return;
  if (m_referenced)
  {
    RequestPosition();
    return;
  }

  m_restart.stop();
  m_referencePending = true;
  auto const generation = m_ownerGeneration;
  auto * pending = new QDBusPendingCallWatcher(m_bus.asyncCall(Call(kProvider, QStringLiteral("AddReference")), 5000),
                                              this);
  connect(pending, &QDBusPendingCallWatcher::finished, this, [this, generation](QDBusPendingCallWatcher * reply) {
    reply->deleteLater();
    if (generation != m_ownerGeneration)
      return;

    m_referencePending = false;
    if (reply->isError())
    {
      // A call can time out after the provider has received it. Balance it
      // before another attempt on the same connection.
      if (reply->error().type() == QDBusError::NoReply || reply->error().type() == QDBusError::Timeout)
        m_bus.send(Call(kProvider, QStringLiteral("RemoveReference")));
      LOG(LWARNING, ("Direct Sailfish GNSS reference unavailable"));
      emit referenceUnavailable();
      return;
    }

    m_referenced = true;
    LOG(LINFO, ("Direct Sailfish GNSS reference active"));
    auto options = Call(kProvider, QStringLiteral("SetOptions"));
    options << QVariantMap{{QStringLiteral("UpdateInterval"), 1000}};
    m_bus.send(options);
    RequestPosition();
  });
}

void GnssLocationSource::RequestPosition()
{
  if (m_readPending)
    return;
  m_readPending = true;
  auto const generation = m_ownerGeneration;
  auto * pending = new QDBusPendingCallWatcher(m_bus.asyncCall(Call(kPosition, QStringLiteral("GetPosition")), 5000),
                                              this);
  connect(pending, &QDBusPendingCallWatcher::finished, this, [this, generation](QDBusPendingCallWatcher * reply) {
    reply->deleteLater();
    if (generation != m_ownerGeneration)
      return;
    m_readPending = false;
    if (!reply->isError())
      OnPosition(reply->reply());
  });
}

void GnssLocationSource::OnPosition(QDBusMessage const & message)
{
  location::GpsInfo fix;
  if (!m_referenced || !ReadPosition(message, fix))
    return;
  if (fix.m_timestamp == m_velocityStamp)
  {
    fix.m_speed = m_speed;
    fix.m_bearing = m_bearing;
  }
  if (positioning::Fresh(fix.m_timestamp * 1000.0, QDateTime::currentMSecsSinceEpoch(), positioning::kGuidanceAgeMs) &&
      positioning::Measured(fix.m_horizontalAccuracy, positioning::kGuidanceAccuracyM))
  {
    m_watchdog.start(10000);
    if (!m_loggedFix)
    {
      m_loggedFix = true;
      LOG(LINFO, ("First usable direct Sailfish GNSS fix received"));
    }
  }
  emit positionUpdated(fix);
}

void GnssLocationSource::OnVelocity(int fields, int stamp, double knots, double bearing, double)
{
  m_velocityStamp = stamp;
  m_speed = (fields & 1) != 0 && std::isfinite(knots) && knots >= 0 ? knots * (1852.0 / 3600.0) : -1;
  m_bearing = (fields & 2) != 0 && std::isfinite(bearing) && bearing >= 0 && bearing <= 360 ? bearing : -1;
}
}  // namespace sailfish
