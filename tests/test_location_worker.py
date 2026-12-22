"""Verify that a blocked provider leaves the Qt event loop and app shutdown responsive."""

import os
from pathlib import Path
import shlex
import subprocess
import tempfile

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
enum TLocationError { EUnknown };
struct GpsInfo { int serial; };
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
private:
  location::LocationObserver & m_observer;
  bool m_started = false;
  bool m_satellite = false;
};
''')
    moc_header = root / 'moc_location_worker.cpp'
    subprocess.run([moc, str(WORKER.with_suffix('.hpp')), '-o', str(moc_header)], check=True)
    subprocess.run([moc, str(WORKER.with_suffix('.cpp')), '-o', str(root / 'location_worker.moc')], check=True)
    flags = iter(shlex.split(subprocess.check_output(['pkg-config', '--cflags', 'Qt5Core'], text=True)))
    cflags = []
    for flag in flags:
        if flag == '-I':
            cflags.extend(['-isystem', next(flags)])
        elif flag.startswith('-I'):
            cflags.extend(['-isystem', flag[2:]])
        else:
            cflags.append(flag)
    libs = shlex.split(subprocess.check_output(['pkg-config', '--libs', 'Qt5Core'], text=True))
    binary = root / 'test'
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-pthread', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(root), '-I'+str(SOURCE), *cflags, str(WORKER.with_suffix('.cpp')),
                    str(moc_header), str(KIT / 'tests' / 'location_worker_fixture.cpp'),
                    *libs, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=20)
print('Independent GNSS refinement, Qt responsiveness, reconnect and shutdown checks passed.')
