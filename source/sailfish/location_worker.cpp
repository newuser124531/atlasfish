// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/location_worker.hpp"
#include "sailfish/gnss_location_source.hpp"

#include "platform/location_service/qt_location_service.hpp"

#include <QMetaType>
#include <QThread>

#include <atomic>
#include <memory>

Q_DECLARE_METATYPE(location::GpsInfo)
Q_DECLARE_METATYPE(location::TLocationError)

namespace sailfish
{
class LocationWorker final : public QObject, public location::LocationObserver
{
  Q_OBJECT

public:
  ~LocationWorker() override { ResetProvider(); }

  // The controller can invalidate queued or in-flight work without waiting for GeoClue.
  quint64 NextGeneration() { return ++m_requestedGeneration; }

  void Restart(quint64 generation, int interval, bool requestSatellite)
  {
    if (generation != m_requestedGeneration)
      return;
    // Keep an active receiver subscription across a GeoClue master reconnect.
    if (m_provider)
      m_provider->Stop();
    m_provider.reset();
    if (generation != m_requestedGeneration)
      return;
    m_provider = std::make_unique<QtLocationService>(*this, "geoclue");
    if (generation != m_requestedGeneration)
      return;
    m_generation = generation;
    m_interval = interval;
    if (requestSatellite || m_gnss || m_satellite)
      PreferSatellite(generation);
    m_provider->SetInterval(interval);
    if (m_satellite)
      m_satellite->SetInterval(interval);
    if (generation == m_requestedGeneration)
      m_provider->Start();
  }

  void Stop(quint64 generation)
  {
    if (generation == m_requestedGeneration)
      ResetProvider();
  }

  void SetInterval(quint64 generation, int interval)
  {
    if (!IsCurrent(generation))
      return;
    m_interval = interval;
    m_provider->SetInterval(interval);
    if (m_satellite)
      m_satellite->SetInterval(interval);
  }

  void PreferSatellite(quint64 generation)
  {
    if (!IsCurrent(generation))
      return;
    if (m_gnss)
    {
      m_gnss->EnsureReference();
      return;
    }
    if (m_satellite)
      return;

    auto gnss = std::make_unique<GnssLocationSource>();
    connect(gnss.get(), &GnssLocationSource::positionUpdated, this, &LocationWorker::OnLocationUpdated);
    connect(gnss.get(), &GnssLocationSource::referenceUnavailable, this, &LocationWorker::StartQtSatellite);
    if (gnss->Start())
    {
      m_gnss = std::move(gnss);
      emit satelliteRequested(generation);
    }
    else
    {
      StartQtSatellite();
    }
  }

  void Shutdown()
  {
    ResetProvider();
    QThread::currentThread()->quit();
  }

signals:
  void positionUpdated(quint64 generation, location::GpsInfo const & info);
  void errorOccurred(quint64 generation, location::TLocationError error);
  void satelliteRequested(quint64 generation);

private:
  class SatelliteObserver final : public location::LocationObserver
  {
  public:
    explicit SatelliteObserver(LocationWorker & worker) : m_worker(worker) {}
    void OnLocationUpdated(location::GpsInfo const & info) override { m_worker.OnLocationUpdated(info); }
    // Only the main source reports availability. A GNSS-specific error leaves that source running.
    void OnLocationError(location::TLocationError) override {}

  private:
    LocationWorker & m_worker;
  };

  bool IsCurrent(quint64 generation) const
  {
    return m_provider && generation == m_generation && generation == m_requestedGeneration;
  }

  void ResetProvider()
  {
    m_gnss.reset();
    if (m_satellite)
      m_satellite->Stop();
    m_satellite.reset();
    if (m_provider)
      m_provider->Stop();
    m_provider.reset();
  }

  void StartQtSatellite()
  {
    auto const generation = m_generation;
    if (!IsCurrent(generation) || m_satellite)
      return;

    // Keep the Qt satellite path for devices where the native provider is unavailable.
    auto provider = std::make_unique<QtLocationService>(m_satelliteObserver, "geoclue");
    if (!provider->PreferSatellite() || !IsCurrent(generation))
      return;
    provider->SetInterval(m_interval);
    if (!IsCurrent(generation))
      return;
    m_satellite = std::move(provider);
    m_satellite->Start();
    if (IsCurrent(generation))
      emit satelliteRequested(generation);
  }

  void OnLocationError(location::TLocationError error) override
  {
    if (IsCurrent(m_generation))
      emit errorOccurred(m_generation, error);
  }

  void OnLocationUpdated(location::GpsInfo const & info) override
  {
    if (IsCurrent(m_generation))
      emit positionUpdated(m_generation, info);
  }

  SatelliteObserver m_satelliteObserver{*this};
  std::unique_ptr<QtLocationService> m_provider;
  std::unique_ptr<QtLocationService> m_satellite;
  std::unique_ptr<GnssLocationSource> m_gnss;
  std::atomic<quint64> m_requestedGeneration{0};
  quint64 m_generation = 0;
  int m_interval = 0;
};

SailfishLocationService::~SailfishLocationService()
{
  if (!m_worker)
    return;
  m_worker->NextGeneration();
  // The worker releases the provider before quitting so its teardown cannot block the GUI.
  emit shutdownRequested();
}

void SailfishLocationService::StartWorker()
{
  qRegisterMetaType<location::GpsInfo>("location::GpsInfo");
  qRegisterMetaType<location::TLocationError>("location::TLocationError");
  auto * thread = new QThread;
  thread->setObjectName(QStringLiteral("AtlasFish location"));
  m_worker = new LocationWorker;
  m_worker->moveToThread(thread);
  connect(thread, &QThread::finished, m_worker, &QObject::deleteLater);
  connect(thread, &QThread::finished, thread, &QObject::deleteLater);

  // GeoClue can wait for D-Bus while creating, starting, or reconfiguring its client.
  connect(this, &SailfishLocationService::restartRequested, m_worker, &LocationWorker::Restart, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::stopRequested, m_worker, &LocationWorker::Stop, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::intervalChanged, m_worker, &LocationWorker::SetInterval, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::satellitePreferenceChanged, m_worker, &LocationWorker::PreferSatellite,
          Qt::QueuedConnection);
  connect(this, &SailfishLocationService::shutdownRequested, m_worker, &LocationWorker::Shutdown, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::positionUpdated, this, [this](quint64 generation, location::GpsInfo const & info) {
    if (IsCurrent(generation))
      emit positionUpdated(info);
  }, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::errorOccurred, this, [this](quint64 generation, location::TLocationError error) {
    if (IsCurrent(generation))
      emit errorOccurred(error);
  }, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::satelliteRequested, this, [this](quint64 generation) {
    if (IsCurrent(generation))
      emit satelliteRequested();
  }, Qt::QueuedConnection);
  thread->start();
}

void SailfishLocationService::Restart(int interval, bool requestSatellite)
{
  if (!m_worker)
    StartWorker();
  m_active = true;
  m_interval = interval;
  m_generation = m_worker->NextGeneration();
  emit restartRequested(m_generation, interval, requestSatellite);
}

void SailfishLocationService::Stop()
{
  if (!m_active)
    return;
  m_active = false;
  m_generation = m_worker->NextGeneration();
  emit stopRequested(m_generation);
}

void SailfishLocationService::SetInterval(int interval)
{
  if (!m_active || interval == m_interval)
    return;
  m_interval = interval;
  emit intervalChanged(m_generation, interval);
}

void SailfishLocationService::PreferSatellite()
{
  if (m_active)
    emit satellitePreferenceChanged(m_generation);
}
}  // namespace sailfish

#include "location_worker.moc"
