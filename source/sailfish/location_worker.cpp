// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/location_worker.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QMetaType>
#include <QThread>
#include <QTimer>

// Qt 5.6 moc only needs the QObject declarations. The logging headers
// pull in C++20 library code that its parser cannot read.
#ifndef Q_MOC_RUN
#include "sailfish/gnss_location_source.hpp"
#include "sailfish/location_policy.hpp"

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

  void Refresh(quint64 generation)
  {
    if (!IsCurrent(generation))
      return;
    m_provider->Refresh();
    if (m_satellite)
      m_satellite->Refresh();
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

// AllPositioningMethods lets GeoClue choose one provider. A separate
// network-only client keeps cellular and WLAN observations available even
// while the master is waiting on a satellite provider. Its startup may block.
class NetworkWorker final : public QObject, public location::LocationObserver
{
  Q_OBJECT

public:
  void Open(quint64 session)
  {
    if (m_provider && m_session == session && !m_failed)
    {
      m_provider->Refresh();
      return;
    }
    Close();
    m_session = session;
    m_failed = false;
    auto provider = std::make_unique<QtLocationService>(*this, "geoclue");
    if (!provider->PreferNetwork())
      return;
    provider->SetInterval(3000);
    m_provider = std::move(provider);
    m_provider->Start();
  }

  void Close()
  {
    if (m_provider)
      m_provider->Stop();
    m_provider.reset();
  }

  void Shutdown()
  {
    Close();
    QThread::currentThread()->quit();
  }

signals:
  void positionUpdated(quint64 session, location::GpsInfo const & info);

private:
  void OnLocationUpdated(location::GpsInfo const & info) override
  {
    if (m_provider)
      emit positionUpdated(m_session, info);
  }
  void OnLocationError(location::TLocationError error) override
  {
    // An unavailable optional source must never invalidate a working fix.
    m_failed = error == location::EDenied || error == location::EGPSIsOff || error == location::ENotSupported;
  }
  quint64 m_session = 0;
  bool m_failed = false;
  std::unique_ptr<QtLocationService> m_provider;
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
    connect(source.get(), &GnssLocationSource::receiverChanged, this, [this, session](QVariantMap const & status) {
      emit receiverChanged(session, status);
    });
    if (source->Start())
      m_source = std::move(source);
    else
    {
      emit receiverChanged(session, QVariantMap{{"state", -2}});
      emit referenceUnavailable(session);
    }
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
  void receiverChanged(quint64 session, QVariantMap const & status);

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

void SailfishLocationService::PrimeForMap()
{
  // The application owns the request until the first map adopts it.
  auto * service = new SailfishLocationService;
  service->setParent(QCoreApplication::instance());
  service->Restart(1000);
  service->m_launching = true;
  emit service->satelliteFallbackRequested(service->m_generation);
  QTimer::singleShot(30000, service, [service] {
    if (service->m_launching)
      service->Stop();
  });
}

std::unique_ptr<SailfishLocationService> SailfishLocationService::TakeForMap()
{
  auto * service = QCoreApplication::instance()->findChild<SailfishLocationService *>(
      QString(), Qt::FindDirectChildrenOnly);
  if (!service)
    return std::make_unique<SailfishLocationService>();
  service->setParent(nullptr);
  return std::unique_ptr<SailfishLocationService>(service);
}

void SailfishLocationService::Deliver(location::GpsInfo const & info, QString const & source)
{
  if (!m_launching)
  {
    emit positionUpdated(info, source);
    return;
  }
  // A nested event loop can dispatch a fix before the map has connected.
  // Keep the best recent sample. The map revalidates it on handover.
  auto const now = QDateTime::currentMSecsSinceEpoch();
  auto const rank = [now](location::GpsInfo const & fix) {
    if (!positioning::Fresh(fix.m_timestamp * 1000, now, positioning::kLastKnownAgeMs))
      return 0;
    if (!positioning::Measured(fix.m_horizontalAccuracy, positioning::kPlanningAccuracyM))
      return 1;
    // A newer area-only preview must not evict an eligible journey origin.
    auto const stamp = fix.m_timestamp * 1000;
    if (!positioning::CanStartFromEstimate(stamp, fix.m_horizontalAccuracy, now))
      return 2;
    if (!positioning::Fresh(stamp, now, positioning::kGuidanceAgeMs))
      return 3;
    return positioning::Measured(fix.m_horizontalAccuracy, positioning::kGuidanceAccuracyM) ? 5 : 4;
  };
  if (m_launchFix)
  {
    auto const oldRank = rank(*m_launchFix);
    auto const newRank = rank(info);
    bool const newer = info.m_timestamp > m_launchFix->m_timestamp;
    bool const refined = info.m_timestamp == m_launchFix->m_timestamp &&
                         info.m_horizontalAccuracy < m_launchFix->m_horizontalAccuracy;
    if (newRank < oldRank || (newRank == oldRank && !newer && !refined))
      return;
  }
  m_launchSource = source;
  m_launchFix = std::make_unique<location::GpsInfo>(info);
}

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
  auto * network = new NetworkWorker;
  auto * networkThread = WorkerThread(network, QStringLiteral("AtlasFish network location"));
  connect(this, &SailfishLocationService::gnssRequested, network, &NetworkWorker::Open, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::gnssStopped, network, &NetworkWorker::Close, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::shutdownRequested, network, &NetworkWorker::Shutdown, Qt::QueuedConnection);
  connect(network, &NetworkWorker::positionUpdated, this, [this](quint64 session, location::GpsInfo const & info) {
    if (m_active && session == m_session)
      Deliver(info, QStringLiteral("Network"));
  }, Qt::QueuedConnection);
  auto * gnssWorker = new GnssWorker;
  auto * gnssThread = WorkerThread(gnssWorker, QStringLiteral("AtlasFish GNSS"));
  connect(this, &SailfishLocationService::gnssRequested, gnssWorker, &GnssWorker::Open, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::gnssStopped, gnssWorker, &GnssWorker::Close, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::shutdownRequested, gnssWorker, &GnssWorker::Shutdown, Qt::QueuedConnection);
  connect(gnssWorker, &GnssWorker::positionUpdated, this, [this](quint64 session, location::GpsInfo const & info) {
    if (m_active && session == m_session)
      Deliver(info, QStringLiteral("GNSS"));
  }, Qt::QueuedConnection);
  connect(gnssWorker, &GnssWorker::receiverChanged, this, [this](quint64 session, QVariantMap const & status) {
    if (m_active && session == m_session)
      m_receiverStatus = status;
  }, Qt::QueuedConnection);
  connect(gnssWorker, &GnssWorker::referenceUnavailable, this, [this](quint64 session) {
    if (m_active && session == m_session)
      emit satelliteFallbackRequested(m_generation);
  }, Qt::QueuedConnection);

  // GeoClue can wait for D-Bus while creating, starting, or reconfiguring its client.
  connect(this, &SailfishLocationService::restartRequested, m_worker, &LocationWorker::Restart, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::refreshRequested, m_worker, &LocationWorker::Refresh, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::stopRequested, m_worker, &LocationWorker::Stop, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::intervalChanged, m_worker, &LocationWorker::SetInterval, Qt::QueuedConnection);
  connect(this, &SailfishLocationService::satelliteFallbackRequested, m_worker, &LocationWorker::StartQtSatellite,
          Qt::QueuedConnection);
  connect(this, &SailfishLocationService::shutdownRequested, m_worker, &LocationWorker::Shutdown, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::positionUpdated, this, [this](quint64 generation, location::GpsInfo const & info) {
    if (IsCurrent(generation))
      Deliver(info, QStringLiteral("GeoClue"));
  }, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::errorOccurred, this, [this](quint64 generation, location::TLocationError error) {
    if (!IsCurrent(generation))
      return;
    // Loss of precision or a timeout is not evidence that the source closed.
    if (error == location::EDenied || error == location::EGPSIsOff || error == location::ENotSupported)
      m_replaceProvider = true;
    if (m_launching && (error == location::EDenied || error == location::EGPSIsOff))
    {
      m_launchFix.reset();
      m_launchError = error;
      return;
    }
    emit errorOccurred(error);
  }, Qt::QueuedConnection);
  connect(m_worker, &LocationWorker::restartFinished, this, [this](quint64 generation) {
    if (IsCurrent(generation))
      m_restartPending = false;
  }, Qt::QueuedConnection);
  networkThread->start();
  gnssThread->start();
  qtThread->start();
}

void SailfishLocationService::Restart(int interval)
{
  if (m_launching)
  {
    // Adopt the live subscriptions. Restarting them here loses early fixes.
    SetInterval(interval);
    auto const session = m_session;
    // Keep buffering until the renderer leaves its initialisation stack.
    QTimer::singleShot(0, this, [this, session] {
      if (!m_launching || session != m_session)
        return;
      m_launching = false;
      auto const first = std::move(m_launchFix);
      auto const error = m_launchError;
      m_launchError = location::ENoError;
      if (error != location::ENoError)
        emit errorOccurred(error);
      else if (first)
        emit positionUpdated(*first, m_launchSource);
    });
    return;
  }
  if (!m_worker)
    StartWorkers();
  if (!m_active)
    m_startedMs = QDateTime::currentMSecsSinceEpoch();
  bool const refresh = m_active && !m_replaceProvider;
  m_active = true;
  emit gnssRequested(m_session);
  if (m_restartPending)
  {
    SetInterval(interval);
    return;
  }
  if (refresh)
  {
    // Preserve the combined and satellite subscriptions and their queued fixes.
    SetInterval(interval);
    emit refreshRequested(m_generation);
    return;
  }
  m_replaceProvider = false;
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
  m_replaceProvider = false;
  m_launching = false;
  m_launchFix.reset();
  m_launchError = location::ENoError;
  m_receiverStatus.clear();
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
