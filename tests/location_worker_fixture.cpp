#include "sailfish/location_worker.hpp"
#include "sailfish/gnss_location_source.hpp"
#include "platform/location_service/qt_location_service.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QDateTime>
#include <QSemaphore>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <cassert>

namespace
{
QSemaphore startPermission;
QSemaphore satellitePermission;
std::atomic<int> workerThreads{0};
std::atomic<int> starts{0}, netStarts{0}, netEnds{0};
std::atomic<bool> netPosition{false};
std::atomic<bool> failRefresh{false};
std::atomic<int> satelliteRequests{0};
std::atomic<int> refreshes{0};
std::atomic<int> destroyed{0};
std::atomic<int> nativeStarts{0};
std::atomic<int> referencesChecked{0};
std::atomic<int> nativeReleased{0};
std::atomic<bool> nativeSupported{false};
std::atomic<bool> replayCache{false};

void AssertWorkerThread()
{
  auto * thread = QThread::currentThread();
  assert(thread != QCoreApplication::instance()->thread());
  thread_local bool tracked = false;
  if (!tracked)
  {
    tracked = true;
    ++workerThreads;
    QObject::connect(thread, &QObject::destroyed, [] { --workerThreads; });
  }
}

template <typename Predicate> void WaitFor(Predicate ready)
{
  QElapsedTimer timeout;
  timeout.start();
  while (!ready() && timeout.elapsed() < 5000)
  {
    QCoreApplication::processEvents();
    QThread::msleep(1);
  }
  assert(ready());
}
}  // namespace

QtLocationService::QtLocationService(location::LocationObserver & observer, char const *) : m_observer(observer)
{
  AssertWorkerThread();
}

QtLocationService::~QtLocationService()
{
  AssertWorkerThread();
  if (m_network) ++netEnds; else ++destroyed;
}

void QtLocationService::Start()
{
  AssertWorkerThread();
  m_started = true;
  if (m_network)
  {
    ++netStarts;
    if (netPosition)
      m_observer.OnLocationUpdated({333, QDateTime::currentMSecsSinceEpoch() / 1000.0, 27});
    return;
  }
  auto const serial = ++starts;
  assert(startPermission.tryAcquire(1, 5000));
  if (m_satellite)
    m_observer.OnLocationError(location::EUnknown);
  if (replayCache)
  {
    auto const now = QDateTime::currentMSecsSinceEpoch() / 1000.0;
    m_observer.OnLocationUpdated({200, now - 48.2, 241});
    m_observer.OnLocationUpdated({201, now - 1.0, 900});
    return;
  }
  m_observer.OnLocationUpdated({serial});
}

void QtLocationService::Refresh()
{
  AssertWorkerThread();
  assert(m_started);
  if (m_network) return;
  if (!m_satellite && failRefresh.exchange(false))
    m_observer.OnLocationError(location::ENotSupported);
  ++refreshes;
}

void QtLocationService::Stop() { AssertWorkerThread(); }
void QtLocationService::SetInterval(int) { AssertWorkerThread(); }

bool QtLocationService::PreferNetwork()
{
  AssertWorkerThread();
  assert(!m_started);
  m_network = true;
  return true;
}

bool QtLocationService::PreferSatellite()
{
  AssertWorkerThread();
  assert(!m_started);
  m_satellite = true;
  ++satelliteRequests;
  assert(satellitePermission.tryAcquire(1, 5000));
  return true;
}

sailfish::GnssLocationSource::GnssLocationSource() { AssertWorkerThread(); }
sailfish::GnssLocationSource::~GnssLocationSource()
{
  AssertWorkerThread();
  if (nativeSupported)
    ++nativeReleased;
}

bool sailfish::GnssLocationSource::Start()
{
  AssertWorkerThread();
  if (!nativeSupported)
    return false;
  ++nativeStarts;
  emit positionUpdated({100, QDateTime::currentMSecsSinceEpoch() / 1000.0, 9.0});
  emit receiverChanged(QVariantMap{{"state", 2}});
  return true;
}

void sailfish::GnssLocationSource::EnsureReference()
{
  AssertWorkerThread();
  ++referencesChecked;
  emit positionUpdated({101});
}

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  auto service = std::make_unique<sailfish::SailfishLocationService>();
  int delivered = 0;
  int lastSerial = 0;
  int errors = 0;
  QObject::connect(service.get(), &sailfish::SailfishLocationService::positionUpdated, &app,
                   [&](location::GpsInfo const & info) {
    assert(QThread::currentThread() == app.thread());
    ++delivered;
    lastSerial = info.serial;
  });
  QObject::connect(service.get(), &sailfish::SailfishLocationService::errorOccurred, &app,
                   [&](location::TLocationError) { ++errors; });

  // Even when the combined Qt startup blocks, GNSS starts and can deliver a fix.
  nativeSupported = true;
  service->Restart(1000);
  WaitFor([&] { return starts == 1 && delivered == 1; });
  assert(lastSerial == 100 && nativeStarts == 1);
  service->Restart(3000);
  WaitFor([&] { return delivered == 2; });
  assert(lastSerial == 101 && starts == 1 && destroyed == 0);

  // A retry during startup must neither discard the first Qt fix nor queue another startup.
  startPermission.release();
  WaitFor([&] { return delivered == 3; });
  assert(lastSerial == 1 && starts == 1);
  WaitFor([] { return referencesChecked == 1; });
  QCoreApplication::processEvents();

  service->Restart(1000);
  WaitFor([&] { return delivered == 4 && refreshes == 1; });
  assert(starts == 1 && nativeReleased == 0 && destroyed == 0);
  // Only a hard error warrants replacement of the combined source.
  failRefresh = true;
  service->Restart(1000);
  WaitFor([&] { return errors == 1 && delivered == 5 && refreshes == 2; });
  assert(starts == 1 && nativeReleased == 0 && destroyed == 0);
  service->Restart(1000);
  WaitFor([&] { return starts == 2 && delivered == 6; });
  assert(lastSerial == 101 && nativeStarts == 1 && nativeReleased == 0);
  service->Stop();
  WaitFor([] { return nativeReleased == 1; });
  startPermission.release();
  WaitFor([] { return destroyed == 2; });
  QCoreApplication::processEvents();
  assert(delivered == 6);

  // Keep the Qt satellite fallback when the native provider is unavailable.
  nativeSupported = false;
  service->Restart(1000);
  WaitFor([] { return starts == 3; });
  startPermission.release();
  WaitFor([] { return satelliteRequests == 1; });
  satellitePermission.release();
  WaitFor([] { return starts == 4; });
  startPermission.release();
  WaitFor([&] { return delivered == 8; });
  assert(lastSerial == 4 && errors == 1);

  service->PreferSatellite();
  // Both the explicit request and the unavailable GNSS reply refresh the
  // combined and satellite clients. Wait for both pairs before stopping.
  WaitFor([] { return refreshes == 7; });
  assert(starts == 4 && satelliteRequests == 1);
  service->Stop();
  WaitFor([] { return destroyed == 4; });

  // Even a successfully referenced GNSS service may be silent. A locate
  // or routing request also starts the independent Qt satellite client.
  nativeSupported = true;
  startPermission.release(2);
  satellitePermission.release();
  service->Restart(1000);
  WaitFor([] { return starts == 5 && nativeStarts == 2; });
  service->PreferSatellite();
  WaitFor([] { return starts == 6 && satelliteRequests == 2; });
  assert(refreshes == 8);
  service.reset();
  WaitFor([] { return destroyed == 6 && nativeReleased == 2; });

  // Application launch overlaps a blocked Qt startup. The first map gets
  // the fix and the existing receiver without acquiring a second reference.
  sailfish::SailfishLocationService::PrimeForMap();
  auto * pending = app.findChild<sailfish::SailfishLocationService *>();
  assert(pending);
  WaitFor([&] { return nativeStarts == 3 && starts == 7 && pending->receiverStatus().value("state").toInt() == 2; });
  auto map = sailfish::SailfishLocationService::TakeForMap();
  assert(map.get() == pending && !map->parent() && map->IsActive());
  int first = 0;
  QObject::connect(map.get(), &sailfish::SailfishLocationService::positionUpdated, &app,
                   [&](location::GpsInfo const & info) { if (!first) first = info.serial; });
  map->Restart(1000);
  WaitFor([&] { return first == 100; });
  startPermission.release(2);
  satellitePermission.release();
  WaitFor([] { return satelliteRequests == 3 && starts == 8; });
  assert(nativeStarts == 3 && nativeReleased == 2);
  map->Stop();
  WaitFor([] { return destroyed == 8 && nativeReleased == 3; });
  assert(map->receiverStatus().isEmpty());
  assert(!sailfish::SailfishLocationService::TakeForMap()->IsActive());

  // A wide, recent observation must not displace a usable launch estimate.
  nativeSupported = false;
  replayCache = true;
  startPermission.release(2);
  satellitePermission.release();
  sailfish::SailfishLocationService::PrimeForMap();
  WaitFor([] { return starts == 10; });
  auto cached = sailfish::SailfishLocationService::TakeForMap();
  int original = 0;
  QObject::connect(cached.get(), &sailfish::SailfishLocationService::positionUpdated, &app,
                   [&](location::GpsInfo const & info) { if (!original) original = info.serial; });
  cached->Restart(1000);
  WaitFor([&] { return original != 0; });
  assert(original == 200);
  cached->Stop();
  WaitFor([] { return destroyed == 10 && netStarts == 5 && netEnds == 5; });
  // An indoor fix must arrive even when GNSS is unavailable and the
  // combined source is blocked in its synchronous start call.
  replayCache = false;
  netPosition = true;
  auto indoor = std::make_unique<sailfish::SailfishLocationService>();
  bool gotNetwork = false;
  QObject::connect(indoor.get(), &sailfish::SailfishLocationService::positionUpdated, &app,
                   [&](location::GpsInfo const & fix, QString const & source) {
    gotNetwork = source == "Network" && fix.serial == 333 && fix.m_horizontalAccuracy == 27;
  });
  indoor->Restart(1000);
  WaitFor([&] { return gotNetwork && starts == 11; });
  indoor->Stop();
  startPermission.release();
  WaitFor([] { return netEnds == 6 && destroyed == 11; });

  // Service teardown is asynchronous. Let Qt dispose of the threads while
  // the test application and its event dispatcher are still alive.
  indoor.reset();
  cached.reset();
  map.reset();
  WaitFor([] {
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return workerThreads == 0;
  });
}
