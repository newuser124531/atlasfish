// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <memory>

#ifndef Q_MOC_RUN
#include "platform/location_service/location_service.hpp"
#endif

#include <QObject>
#include <QVariantMap>

namespace sailfish
{
class LocationWorker;

class SailfishLocationService final : public QObject
{
  Q_OBJECT

public:
  ~SailfishLocationService() override;

  static void PrimeForMap();
  static std::unique_ptr<SailfishLocationService> TakeForMap();
  QVariantMap receiverStatus() const { return m_receiverStatus; }
  qint64 startedMs() const { return m_startedMs; }
  bool IsActive() const { return m_active; }
  void Restart(int interval);
  void Stop();
  void SetInterval(int interval);
  void PreferSatellite();

signals:
  void positionUpdated(location::GpsInfo const & info, QString const & source);
  void errorOccurred(location::TLocationError error);

private:
  void StartWorkers();
  void Deliver(location::GpsInfo const & info, QString const & source);
  bool IsCurrent(quint64 generation) const { return m_active && generation == m_generation; }

  Q_SIGNAL void restartRequested(quint64 generation, int interval);
  Q_SIGNAL void refreshRequested(quint64 generation);
  Q_SIGNAL void stopRequested();
  Q_SIGNAL void intervalChanged(quint64 generation, int interval);
  Q_SIGNAL void satelliteFallbackRequested(quint64 generation);
  Q_SIGNAL void gnssRequested(quint64 session);
  Q_SIGNAL void gnssStopped();
  Q_SIGNAL void shutdownRequested();

  LocationWorker * m_worker = nullptr;
  std::unique_ptr<location::GpsInfo> m_launchFix;
  QString m_launchSource;
  location::TLocationError m_launchError = location::ENoError;
  QVariantMap m_receiverStatus;
  qint64 m_startedMs = 0;
  bool m_launching = false;
  quint64 m_generation = 0;
  quint64 m_session = 0;
  int m_interval = 0;
  bool m_active = false;
  bool m_restartPending = false;
  bool m_replaceProvider = false;
};
}  // namespace sailfish
