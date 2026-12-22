#include "sailfish/location_worker.hpp"
#include "sailfish/gnss_location_source.hpp"
#include "platform/location_service/qt_location_service.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSemaphore>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <cassert>

namespace
{
QSemaphore startPermission;
QSemaphore satellitePermission;
std::atomic<int> starts{0};
std::atomic<int> satelliteRequests{0};
std::atomic<int> destroyed{0};
std::atomic<int> nativeStarts{0};
std::atomic<int> referencesChecked{0};
std::atomic<int> nativeReleased{0};
std::atomic<bool> nativeSupported{false};

void AssertWorkerThread()
{
  assert(QThread::currentThread() != QCoreApplication::instance()->thread());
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
  ++destroyed;
}

void QtLocationService::Start()
{
  AssertWorkerThread();
  m_started = true;
  auto const serial = ++starts;
  assert(startPermission.tryAcquire(1, 5000));
  if (m_satellite)
    m_observer.OnLocationError(location::EUnknown);
  m_observer.OnLocationUpdated({serial});
}

void QtLocationService::Stop() { AssertWorkerThread(); }
void QtLocationService::SetInterval(int) { AssertWorkerThread(); }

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
  return true;
}

void sailfish::GnssLocationSource::EnsureReference()
{
  AssertWorkerThread();
  ++referencesChecked;
  emit positionUpdated({100});
}

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  auto service = std::make_unique<sailfish::SailfishLocationService>();
  int delivered = 0;
  int lastSerial = 0;
  int errors = 0;
  bool satelliteDelivered = false;
  QObject::connect(service.get(), &sailfish::SailfishLocationService::positionUpdated, &app,
                   [&](location::GpsInfo const & info) {
    assert(QThread::currentThread() == app.thread());
    ++delivered;
    lastSerial = info.serial;
  });
  QObject::connect(service.get(), &sailfish::SailfishLocationService::satelliteRequested, &app,
                   [&] { satelliteDelivered = true; });
  QObject::connect(service.get(), &sailfish::SailfishLocationService::errorOccurred, &app,
                   [&](location::TLocationError) { ++errors; });

  service->Restart(1000);
  WaitFor([] { return starts == 1; });
  bool timerRan = false;
  QTimer::singleShot(0, [&] { timerRan = true; });
  WaitFor([&] { return timerRan; });

  service->Restart(3000);
  startPermission.release();
  WaitFor([] { return starts == 2; });
  assert(delivered == 0);
  startPermission.release();
  WaitFor([&] { return delivered == 1; });
  assert(lastSerial == 2);

  service->PreferSatellite();
  WaitFor([] { return satelliteRequests == 1; });
  assert(destroyed == 1);
  satellitePermission.release();
  WaitFor([] { return starts == 3; });
  startPermission.release();
  WaitFor([&] { return satelliteDelivered && delivered == 2; });
  assert(lastSerial == 3 && errors == 0 && destroyed == 1);

  service->Restart(1000);
  WaitFor([] { return starts == 4; });
  startPermission.release();
  WaitFor([&] { return delivered == 3; });
  assert(satelliteRequests == 1 && destroyed == 2);

  service->Stop();
  WaitFor([] { return destroyed == 4; });
  nativeSupported = true;
  satelliteDelivered = false;
  service->Restart(1000, true);
  WaitFor([] { return starts == 5; });
  assert(nativeStarts == 1 && nativeReleased == 0 && satelliteRequests == 1);
  WaitFor([&] { return satelliteDelivered; });

  // Recover the combined source while keeping GNSS subscribed. It can still deliver a fix.
  service->Restart(1000, true);
  startPermission.release();
  WaitFor([] { return starts == 6; });
  WaitFor([&] { return delivered == 4; });
  assert(lastSerial == 100 && referencesChecked == 1 && nativeStarts == 1 && nativeReleased == 0);

  timerRan = false;
  QTimer::singleShot(0, [&] { timerRan = true; });
  WaitFor([&] { return timerRan; });
  service.reset();
  startPermission.release();
  WaitFor([] { return destroyed == 6 && nativeReleased == 1; });
  QCoreApplication::processEvents();
  assert(delivered == 4 && errors == 0);
}
