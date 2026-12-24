// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "platform/location_service/qt_location_service.hpp"

#include "base/logging.hpp"
#include "std/target_os.hpp"

#include <QDateTime>
#include <QVariant>

#include <algorithm>
#include <mutex>

namespace
{
#if defined(OMIM_OS_SAILFISH)
QGeoPositionInfoSource * CreateSailfishPositionSource(QString const & name, QObject * parent)
{
  // The Qt 5.6 positioning plugin cache is populated without a lock on
  // first use. AtlasFish opens the combined and network sources on different
  // threads at launch. Keep discovery and factory calls serial.
  static std::mutex factoryMutex;
  std::lock_guard<std::mutex> lock(factoryMutex);
  auto * source = QGeoPositionInfoSource::createSource(name, parent);
  return source ? source : QGeoPositionInfoSource::createDefaultSource(parent);
}
#endif

location::GpsInfo ToGpsInfo(QGeoPositionInfo const & position, location::TLocationSource source)
{
  auto const coordinate = position.coordinate();
  location::GpsInfo fix;
  fix.m_source = source;
  fix.m_timestamp = position.timestamp().toMSecsSinceEpoch() / 1000.0;
  fix.m_latitude = coordinate.latitude();
  fix.m_longitude = coordinate.longitude();
  if (position.hasAttribute(QGeoPositionInfo::HorizontalAccuracy))
    fix.m_horizontalAccuracy = position.attribute(QGeoPositionInfo::HorizontalAccuracy);
#if defined(OMIM_OS_SAILFISH)
  else
    fix.m_horizontalAccuracy = 0;  // GeoClue's cached startup position may lack an accuracy measurement.
#endif
  if (coordinate.type() == QGeoCoordinate::Coordinate3D)
  {
    fix.m_altitude = coordinate.altitude();
    if (position.hasAttribute(QGeoPositionInfo::VerticalAccuracy))
      fix.m_verticalAccuracy = position.attribute(QGeoPositionInfo::VerticalAccuracy);
  }
  if (position.hasAttribute(QGeoPositionInfo::Direction))
    fix.m_bearing = position.attribute(QGeoPositionInfo::Direction);
  if (position.hasAttribute(QGeoPositionInfo::GroundSpeed))
    fix.m_speed = position.attribute(QGeoPositionInfo::GroundSpeed);
  return fix;
}

location::TLocationError ToLocationError(QGeoPositionInfoSource::Error error)
{
  switch (error)
  {
  case QGeoPositionInfoSource::AccessError: return location::EDenied;
  case QGeoPositionInfoSource::ClosedError: return location::EGPSIsOff;
  case QGeoPositionInfoSource::NoError: return location::ENoError;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  case QGeoPositionInfoSource::UpdateTimeoutError: return location::ETimeout;
#endif
  default: return location::EUnknown;
  }
}
}  // namespace

QtLocationService::QtLocationService(location::LocationObserver & observer, std::string const & sourceName)
  : LocationService(observer)
{
#if defined(OMIM_OS_SAILFISH)
  m_positionSource = CreateSailfishPositionSource(QString::fromStdString(sourceName), this);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
  QVariantMap params;
  params["desktopId"] = "app.comaps.comaps";
  m_positionSource = QGeoPositionInfoSource::createSource(QString::fromStdString(sourceName), params, this);
#else
  m_positionSource = QGeoPositionInfoSource::createSource(QString::fromStdString(sourceName), this);
#endif
  if (!m_positionSource)
  {
    LOG(LWARNING, ("Location provider unavailable", sourceName));
    return;
  }

  connect(m_positionSource, &QGeoPositionInfoSource::positionUpdated, this, &QtLocationService::OnLocationUpdate);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  auto const errorSignal = &QGeoPositionInfoSource::errorOccurred;
  connect(m_positionSource, &QGeoPositionInfoSource::supportedPositioningMethodsChanged, this,
          &QtLocationService::OnSupportedPositioningMethodsChanged);
#else
  auto const errorSignal =
      static_cast<void (QGeoPositionInfoSource::*)(QGeoPositionInfoSource::Error)>(&QGeoPositionInfoSource::error);
#endif
  connect(m_positionSource, errorSignal, this, &QtLocationService::OnErrorOccurred);
  SetInterval(1000);
  m_positionSource->setPreferredPositioningMethods(QGeoPositionInfoSource::AllPositioningMethods);
}

void QtLocationService::OnLocationUpdate(QGeoPositionInfo const & info)
{
  if (!m_listening || !info.isValid())
    return;
#if defined(OMIM_OS_SAILFISH)
  auto constexpr source = location::EGeoClue2;
#else
  auto const name = m_positionSource->sourceName();
  auto const source = name == "geoclue2" || name == "geoclue" ? location::EGeoClue2 : location::EUndefined;
#endif
  if (!m_clientIsActive)
  {
    m_clientIsActive = true;
    m_positionSource->startUpdates();
  }
  m_observer.OnLocationUpdated(ToGpsInfo(info, source));
}

void QtLocationService::OnErrorOccurred(QGeoPositionInfoSource::Error error)
{
  if (!m_listening || error == QGeoPositionInfoSource::NoError)
    return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  m_clientIsActive = false;
#endif
  m_observer.OnLocationError(ToLocationError(error));
}

void QtLocationService::OnSupportedPositioningMethodsChanged()
{
  if (m_listening && m_positionSource->supportedPositioningMethods() == QGeoPositionInfoSource::NoPositioningMethods)
  {
    m_clientIsActive = false;
    m_observer.OnLocationError(location::EGPSIsOff);
  }
}

void QtLocationService::SetInterval(int milliseconds)
{
  if (m_positionSource)
  {
    auto const interval = std::max(milliseconds, m_positionSource->minimumUpdateInterval());
    if (m_positionSource->updateInterval() != interval)
      m_positionSource->setUpdateInterval(interval);
  }
}

bool QtLocationService::PreferSatellite()
{
  auto const satellite = QGeoPositionInfoSource::SatellitePositioningMethods;
  if (!m_positionSource || !(m_positionSource->supportedPositioningMethods() & satellite) ||
      m_positionSource->preferredPositioningMethods() == satellite)
    return false;
  m_positionSource->setPreferredPositioningMethods(satellite);
  return m_positionSource->preferredPositioningMethods() == satellite;
}

bool QtLocationService::PreferNetwork()
{
  auto const network = QGeoPositionInfoSource::NonSatellitePositioningMethods;
  if (!m_positionSource || !(m_positionSource->supportedPositioningMethods() & network))
    return false;
  m_positionSource->setPreferredPositioningMethods(network);
  return m_positionSource->preferredPositioningMethods() == network;
}

void QtLocationService::Start()
{
  m_listening = true;
  if (!m_positionSource)
  {
    m_observer.OnLocationError(location::ENotSupported);
    return;
  }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  // Keep the Qt 6 cold-start allowance for devices without assisted GNSS.
  m_positionSource->requestUpdate(1800000);
#else
  // GeoClue 1 can time out immediately when requestUpdate() is used during a cold start.
  m_clientIsActive = true;
#if defined(OMIM_OS_SAILFISH)
  LOG(LINFO, ("Starting Sailfish Qt positioning"));
  // Give the map a chance to show a recent cached fix before GeoClue completes its D-Bus setup.
  OnLocationUpdate(m_positionSource->lastKnownPosition(
      m_positionSource->preferredPositioningMethods() == QGeoPositionInfoSource::SatellitePositioningMethods));
#endif
  m_positionSource->startUpdates();
#endif
}

void QtLocationService::Refresh()
{
#if defined(OMIM_OS_SAILFISH)
  // Ask the current provider for its latest observation without releasing
  // the continuous subscription. Do this only after startUpdates().
  if (m_listening && m_positionSource && m_clientIsActive)
  {
    // The cache can become available only after GeoClue connects. Keep its
    // original timestamp so repeats cannot prolong the life of a position.
    OnLocationUpdate(m_positionSource->lastKnownPosition(
        m_positionSource->preferredPositioningMethods() == QGeoPositionInfoSource::SatellitePositioningMethods));
    m_positionSource->requestUpdate(5000);
  }
#endif
}

void QtLocationService::Stop()
{
  auto const wasListening = m_listening;
  m_listening = false;
  m_clientIsActive = false;
  if (m_positionSource && wasListening)
    m_positionSource->stopUpdates();
}

std::unique_ptr<location::LocationService> CreateQtLocationService(location::LocationObserver & observer,
                                                                   std::string const & sourceName)
{
  return std::make_unique<QtLocationService>(observer, sourceName);
}
