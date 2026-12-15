"""Exercise the production map-update scheduler with a fake clock and storage."""
from pathlib import Path
import re
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
source = (KIT / 'source/sailfish/countries_model.cpp').read_text()
methods = []
for signature in ('void DownloadStatus::checkUpdates()', 'void DownloadStatus::runAutomaticMapUpdates()',
                  'void DownloadStatus::OnUpdatesChecked('):
    start = source.index(signature)
    end = source.index('\n}\n', start) + 3
    methods.append(source[start:end])
constants = re.findall(r'^.*constexpr k(?:LastAutomaticMapCheck|AutomaticMapCheckInterval) = .*;$',
                       source, re.MULTILINE)
assert len(constants) == 2
fixture = (KIT / 'tests/map_updates_fixture.cpp').read_text()
fixture = fixture.replace('@PRODUCTION_CONSTANTS@', '\n'.join(constants))
fixture = fixture.replace('@PRODUCTION_METHODS@', '\n'.join(methods))
with tempfile.TemporaryDirectory(prefix='atlasfish-map-updates-') as temporary:
    root = Path(temporary)
    cpp = root / 'test.cpp'
    cpp.write_text(fixture)
    binary = root / 'test'
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
