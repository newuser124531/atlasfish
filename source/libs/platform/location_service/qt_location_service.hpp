#pragma once

// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

// Qt 5.6's moc can't parse the C++17 in the core headers, and doesn't need them.
#ifndef Q_MOC_RUN
#include "platform/location_service/location_service.hpp"
#endif

#include <QGeoPositionInfoSource>

class QtLocationService
  : public QObject
  , public location::LocationService
{
  Q_OBJECT
  QGeoPositionInfoSource * m_positionSource;
  // Unfortunately when the source is `geoclue2`
  // we would need access to the `Active` D-Bus property
  // https://www.freedesktop.org/software/geoclue/docs
  // /gdbus-org.freedesktop.GeoClue2.Client.html#gdbus-property-org-freedesktop-GeoClue2-Client.Active
  // But `QGeoPositionInfoSource` doesn't expose that so we have to deduce its state.
  bool m_clientIsActive = false;
  bool m_listening = false;

public:
  explicit QtLocationService(location::LocationObserver &, std::string const &);
  ~QtLocationService() override = default;
  void SetInterval(int milliseconds);
  bool PreferSatellite();
  bool PreferNetwork();
  void Refresh();
  void Start() override;
  void Stop() override;

public slots:
  void OnLocationUpdate(QGeoPositionInfo const &);
  void OnErrorOccurred(QGeoPositionInfoSource::Error);
  void OnSupportedPositioningMethodsChanged();
};
