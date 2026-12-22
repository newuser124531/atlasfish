"""Compile the production Qt radio and fix selection code without starting a system lookup."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'source'
qt = subprocess.check_output(['pkg-config', '--variable=host_bins', 'Qt5Core'], text=True).strip()
moc = os.environ.get('ATLASFISH_MOC', str(Path(qt) / 'moc') if qt else 'moc')
with tempfile.TemporaryDirectory(prefix='atlasfish-network-') as name:
    work = Path(name)
    (work / 'platform').mkdir()
    (work / 'platform/location.hpp').write_text('''#pragma once
namespace location {
enum Source { EUndefined, EGeoClue2 };
struct GpsInfo {
  Source m_source = EUndefined;
  double m_timestamp = 0, m_latitude = 0, m_longitude = 0, m_horizontalAccuracy = 0;
};
}
''')
    output = work / 'moc_indoor.cpp'
    subprocess.run([moc, str(src / 'sailfish/indoor_positioning.hpp'), '-o', str(output)], check=True)
    flags = shlex.split(subprocess.check_output(
        ['pkg-config', '--cflags', '--libs', 'Qt5Network', 'Qt5DBus'], text=True))
    binary = work / 'indoor'
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-Wall', '-Wextra',
                    '-I'+name, '-I'+str(src), str(src / 'sailfish/indoor_positioning.cpp'),
                    str(src / 'sailfish/position_monitor.cpp'), str(output),
                    str(root / 'tests/indoor_positioning_fixture.cpp'), *flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=10)
print('Indoor request filters, response formats, delayed precise fixes, repeat rejection and metrics passed.')
