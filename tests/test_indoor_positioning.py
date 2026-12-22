"""Compile the production Qt radio and fix selection code without starting a system lookup."""
from pathlib import Path
import os
import subprocess
import tempfile

from qt_sdk import qt_flags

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
    # Give the fixture access to feed a completed scan and intercept HTTP.
    # Only the policy file path changes in the compiled implementation.
    (work / 'sailfish').mkdir()
    header = work / 'sailfish/indoor_positioning.hpp'
    header.write_text((src / 'sailfish/indoor_positioning.hpp').read_text().replace(
        'private:', 'private: friend struct IndoorFixture;'))
    cpp = work / 'indoor.cpp'
    cpp.write_text((src / 'sailfish/indoor_positioning.cpp').read_text().replace(
        '/var/lib/location/location.conf', 'location.conf'))
    (work / 'location.conf').write_text('[location]\nenabled=true\n')
    output = work / 'moc_indoor.cpp'
    subprocess.run([moc, str(header), '-o', str(output)], check=True)
    flags = qt_flags('Qt5Network', 'Qt5DBus')
    binary = work / 'indoor'
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-Wall', '-Wextra',
                    '-I'+name, '-I'+str(src), str(cpp),
                    str(src / 'sailfish/position_monitor.cpp'), str(output),
                    str(root / 'tests/indoor_positioning_fixture.cpp'), *flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=10, cwd=work)
print('Concurrent provider requests, cooldowns, cancellation, radio filters, response formats, delayed precise fixes, repeat rejection and metrics passed.')
