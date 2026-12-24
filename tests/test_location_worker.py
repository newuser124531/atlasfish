"""Exercise the location worker with independent and Qt satellite sources."""

import os
from pathlib import Path
import subprocess
import tempfile

from qt_sdk import qt_flags

KIT = Path(__file__).resolve().parents[1]
SOURCE = KIT / 'source'
WORKER = SOURCE / 'sailfish' / 'location_worker'
qt_bin = subprocess.check_output(['pkg-config', '--variable=host_bins', 'Qt5Core'], text=True).strip()
moc = os.environ.get('ATLASFISH_MOC', str(Path(qt_bin) / 'moc') if qt_bin else 'moc')

with tempfile.TemporaryDirectory(prefix='atlasfish-location-worker-') as directory:
    root = Path(directory)
    stubs = root / 'platform' / 'location_service'
    stubs.mkdir(parents=True)
    (stubs / 'location_service.hpp').write_text('''#pragma once
namespace location {
enum TLocationError { ENoError, EDenied, EGPSIsOff, ENotSupported, EUnknown };
struct GpsInfo { int serial = 0; double m_timestamp = 0; double m_horizontalAccuracy = 0; };
class LocationObserver {
public:
  virtual ~LocationObserver() = default;
  virtual void OnLocationError(TLocationError) = 0;
  virtual void OnLocationUpdated(GpsInfo const &) = 0;
};
}
''')
    (stubs / 'qt_location_service.hpp').write_text('''#pragma once
#include "location_service.hpp"
class QtLocationService {
public:
  QtLocationService(location::LocationObserver &, char const *);
  ~QtLocationService();
  void Start();
  void Stop();
  void SetInterval(int);
  bool PreferSatellite();
  bool PreferNetwork();
  bool m_network = false;
  void Refresh();
private:
  location::LocationObserver & m_observer;
  bool m_started = false;
  bool m_satellite = false;
};
''')
    (root / 'base').mkdir()
    (root / 'base' / 'logging.hpp').write_text('''#pragma once
#ifdef Q_MOC_RUN
struct AtlasFishMocMustNotReadNativeDependencies {};
#endif
#define LOG(level, arguments) do {} while (false)
''')
    (root / 'sailfish').mkdir()
    gnss = root / 'sailfish' / 'gnss_location_source.hpp'
    gnss.write_text('''#pragma once
#include "platform/location_service/location_service.hpp"
#include <QObject>
#include <QVariantMap>
namespace sailfish {
class GnssLocationSource : public QObject {
  Q_OBJECT
public:
  GnssLocationSource();
  ~GnssLocationSource() override;
  bool Start();
  void EnsureReference();
signals:
  void positionUpdated(location::GpsInfo const &);
  void referenceUnavailable();
  void receiverChanged(QVariantMap const &);
};
}
''')
    moc_header = root / 'moc_location_worker.cpp'
    moc_gnss = root / 'moc_gnss.cpp'
    subprocess.run([moc, str(WORKER.with_suffix('.hpp')), '-o', str(moc_header)], check=True)
    worker_moc = [moc, '-I'+str(root), '-I'+str(SOURCE), str(WORKER.with_suffix('.cpp'))]
    preprocessed = subprocess.check_output([*worker_moc, '-E'], text=True)
    assert 'AtlasFishMocMustNotReadNativeDependencies' not in preprocessed
    subprocess.run([*worker_moc, '-o', str(root / 'location_worker.moc')], check=True)
    subprocess.run([moc, '-I'+str(root), str(gnss), '-o', str(moc_gnss)], check=True)
    flags = qt_flags('Qt5Core')
    binary = root / 'test'
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-pthread', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(root), '-I'+str(SOURCE), str(WORKER.with_suffix('.cpp')),
                    str(moc_header), str(moc_gnss), str(KIT / 'tests' / 'location_worker_fixture.cpp'),
                    *flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=20)
    service = (SOURCE / 'libs/platform/location_service/qt_location_service.cpp').read_text()
    start = service.index('QGeoPositionInfoSource * CreateSailfishPositionSource')
    factory = service[start:service.index('\n#endif', start)]
    assert 'm_positionSource = CreateSailfishPositionSource' in service
    fixture = root / 'position_factory.cpp'
    fixture.write_text('''
#include <QString>
#include <atomic>
#include <cassert>
#include <chrono>
#include <mutex>
#include <thread>

class QObject {};
std::atomic<int> ready{0}, active{0}, overlap{0}, named{0}, defaults{0};
struct QGeoPositionInfoSource
{
  static QGeoPositionInfoSource * createSource(QString const &, QObject *)
  {
    if (++active != 1) ++overlap;
    ++named;
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    return nullptr;
  }

  static QGeoPositionInfoSource * createDefaultSource(QObject *)
  {
    static QGeoPositionInfoSource source;
    ++defaults;
    --active;
    return &source;
  }
};
''' + factory + '''
int main()
{
  auto open = [] {
    ++ready;
    while (ready != 2) std::this_thread::yield();
    assert(CreateSailfishPositionSource(QStringLiteral("geoclue"), nullptr));
  };
  std::thread combined(open);
  std::thread network(open);
  combined.join();
  network.join();
  assert(named == 2 && defaults == 2 && active == 0 && overlap == 0);
}
''')
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-pthread', '-Wall', '-Wextra', '-Werror',
                    str(fixture), *flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=20)
print('Independent GNSS acquisition, coalesced Qt startup, fallback and shutdown checks passed.')
print('Concurrent Qt positioning factory calls are serialized across named and default providers.')
