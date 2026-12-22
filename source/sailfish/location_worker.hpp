// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <memory>

#ifndef Q_MOC_RUN
#include "platform/location_service/location_service.hpp"
#endif

#include <QObject>

namespace sailfish
{
class LocationWorker;

class SailfishLocationService final : public QObject
{
  Q_OBJECT

public:
  ~SailfishLocationService() override;

  bool IsActive() const { return m_active; }
  void Restart(int interval, bool requestSatellite = false);
  void Stop();
  void SetInterval(int interval);
  void PreferSatellite();

signals:
  void positionUpdated(location::GpsInfo const & info);
  void errorOccurred(location::TLocationError error);
  void satelliteRequested();

private:
  void StartWorker();
  bool IsCurrent(quint64 generation) const { return m_active && generation == m_generation; }

  Q_SIGNAL void restartRequested(quint64 generation, int interval, bool requestSatellite);
  Q_SIGNAL void stopRequested(quint64 generation);
  Q_SIGNAL void intervalChanged(quint64 generation, int interval);
  Q_SIGNAL void satellitePreferenceChanged(quint64 generation);
  Q_SIGNAL void shutdownRequested();

  LocationWorker * m_worker = nullptr;
  quint64 m_generation = 0;
  int m_interval = 0;
  bool m_active = false;
};
}  // namespace sailfish
