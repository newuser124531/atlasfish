// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/location_worker.hpp"

#include <QMetaType>
#include <QThread>

// Qt 5.6 moc only needs the QObject declarations. The logging headers
// pull in C++20 library code that its parser cannot read.
#ifndef Q_MOC_RUN
#include "sailfish/gnss_location_source.hpp"

#include "base/logging.hpp"
#include "platform/location_service/qt_location_service.hpp"

#include <atomic>
#include <memory>

Q_DECLARE_METATYPE(location::GpsInfo)
Q_DECLARE_METATYPE(location::TLocationError)
#endif

namespace sailfish
{
class LocationWorker final : public QObject, public location::LocationObserver
{
  Q_OBJECT

public:
  ~LocationWorker() override { ResetProvider(); }

  // The controller can invalidate queued or in-flight work without waiting for GeoClue.
  quint64 NextGeneration() { return ++m_requestedGeneration; }

  void Restart(quint64 generation, int interval)
  {
    if (generation != m_requestedGeneration)
      return;
    // Keep any Qt satellite fallback active across a combined-source reconnect.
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
    m_provider->SetInterval(interval);
    if (m_satellite)
      m_satellite->SetInterval(interval);
    if (generation == m_requestedGeneration)
    {
      m_provider->Start();
      emit restartFinished(generation);
    }
  }

  void Stop() { ResetProvider(); }

  void SetInterval(quint64 generation, int interval)
  {
    if (!IsCurrent(generation))
      return;
    m_interval = interval;
    m_provider->SetInterval(interval);
    if (m_satellite)
      m_satellite->SetInterval(interval);
  }

  void StartQtSatellite(quint64 generation)
  {
    if (!IsCurrent(generation))
      return;
    m_provider->Refresh();
    if (m_satellite)
    {
      m_satellite->Refresh();
      return;
    }

    auto provider = std::make_unique<QtLocationService>(m_satelliteObserver, "geoclue");
    if (!provider->PreferSatellite() || !IsCurrent(generation))
      return;
    provider->SetInterval(m_interval);
    if (!IsCurrent(generation))
      return;
    m_satellite = std::move(provider);
    m_satellite->Start();
  }

  void Shutdown()
  {
    ResetProvider();
    QThread::currentThread()->quit();
  }

signals:
  void positionUpdated(quint64 generation, location::GpsInfo const & info);
  void errorOccurred(quint64 generation, location::TLocationError error);
  void restartFinished(quint64 generation);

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
    if (m_satellite)
      m_satellite->Stop();
    m_satellite.reset();
    if (m_provider)
      m_provider->Stop();
    m_provider.reset();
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
  std::atomic<quint64> m_requestedGeneration{0};
  quint64 m_generation = 0;
  int m_interval = 0;
};

// Keep the direct subscription independent of synchronous work in Qt's GeoClue plugin.
class GnssWorker final : public QObject
{
  Q_OBJECT

public:
  void Open(quint64 session)
  {
    if (m_source)
    {
      m_source->EnsureReference();
      return;
    }

    LOG(LINFO, ("Opening Sailfish GNSS source"));
    auto source = std::make_unique<GnssLocationSource>();
    connect(source.get(), &GnssLocationSource::positionUpdated, this, [this, session](location::GpsInfo const & info) {
      emit positionUpdated(session, info);
    });
    connect(source.get(), &GnssLocationSource::referenceUnavailable, this, [this, session] {
      emit referenceUnavailable(session);
    });
    if (source->Start())
      m_source = std::move(source);
    else
      emit referenceUnavailable(session);
  }

  void Close() { m_source.reset(); }

  void Shutdown()
  {
    Close();
    QThread::currentThread()->quit();
  }

signals:
  void positionUpdated(quint64 session, location::GpsInfo const & info);
  void referenceUnavailable(quint64 session);

private:
  std::unique_ptr<GnssLocationSource> m_source;
};

namespace
{
QThread * WorkerThread(QObject * worker, QString const & name)
{
  auto * thread = new QThread;
  thread->setObjectName(name);
  worker->moveToThread(thread);
  QObject::connect(thread, &QThread::finished, worker, &QObject::deleteLater);
  QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
  return thread;
}
}  // namespace

SailfishLocationService::~SailfishLocationService()
{
  if (!m_worker)
    return;
  m_worker->NextGeneration();
  // The worker releases the provider before quitting so its teardown cannot block the GUI.
  emit shutdownRequested();
}

void SailfishLocationService::StartWorkers()
{
  qRegisterMetaType<location::GpsInfo>("location::GpsInfo");
  qRegisterMetaType<location::TLocationError>("location::TLocationError");
  m_worker = new LocationWorker;
  auto * qtThread = WorkerThread(m_worker, QStringLiteral("AtlasFish location"));
  auto * gnssWorker = new GnssWorker;
  auto * gnssThread = WorkerThread(gnssWorker, QStringLiteral("AtlasFish GNSS"));
  connect(this, &SailfishLocationService::gnssRequested, gnssWorker, &GnssWorker::Open, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::gnssStopped, gnssWorker, &GnssWorker::Close, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::shutdownRequested, gnssWorker, &GnssWorker::Shutdown, Qt::QueuedConnection);
  connect(gnssWorker, &GnssWorker::positionUpdated, this, [this](quint64 session, location::GpsInfo const & info) {
    if (m_active && session == m_session)
      emit positionUpdated(info);
  }, Qt::QueuedConnection);
  connect(gnssWorker, &GnssWorker::referenceUnavailable, this, [this](quint64 session) {
    if (m_active && session == m_session)
      emit satelliteFallbackRequested(m_generation);
  }, Qt::QueuedConnection);

  // GeoClue can wait for D-Bus while creating, starting, or reconfiguring its client.
  connect(this, &SailfishLocationService::restartRequested, m_worker, &LocationWorker::Restart, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::stopRequested, m_worker, &LocationWorker::Stop, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::intervalChanged, m_worker, &LocationWorker::SetInterval, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::satelliteFallbackRequested, m_worker, &LocationWorker::StartQtSatellite,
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
  connect(m_worker, &LocationWorker::restartFinished, this, [this](quint64 generation) {
    if (IsCurrent(generation))
      m_restartPending = false;
  }, Qt::QueuedConnection);
  gnssThread->start();
  qtThread->start();
}

void SailfishLocationService::Restart(int interval)
{
  if (!m_worker)
    StartWorkers();
  m_active = true;
  emit gnssRequested(m_session);
  if (m_restartPending)
  {
    SetInterval(interval);
    return;
  }
  m_restartPending = true;
  m_interval = interval;
  m_generation = m_worker->NextGeneration();
  emit restartRequested(m_generation, interval);
}

void SailfishLocationService::Stop()
{
  if (!m_active)
    return;
  m_active = false;
  m_restartPending = false;
  m_generation = m_worker->NextGeneration();
  ++m_session;
  emit stopRequested();
  emit gnssStopped();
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
  if (!m_active)
    return;
  emit gnssRequested(m_session);
  // A second master client can select the GPS resource even when the
  // combined provider is reporting only network positions.
  emit satelliteFallbackRequested(m_generation);
}
}  // namespace sailfish

#include "location_worker.moc"
