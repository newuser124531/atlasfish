"""Run TransitPlanner's actual credential changes against an in-memory Secrets service."""
from pathlib import Path
import subprocess
import tempfile

from qt_sdk import qt_flags

kit = Path(__file__).resolve().parents[1]
source = (kit / 'source/sailfish/transit_planner.cpp').read_text()
start = source.index('namespace\n{\nusing namespace Sailfish::Secrets;', source.index('void TransitPlanner::setHereAllowed'))
methods = source[start:source.index('void TransitPlanner::requestHere(', start)]
# The fake request uses an existing QObject signal for completion.
methods = methods.replace('&Request::statusChanged', '&QObject::objectNameChanged')
fixture = (kit / 'tests/here_credentials_fixture.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='atlasfish-secrets-') as name:
    cpp = Path(name) / 'credentials.cpp'
    cpp.write_text(fixture.replace('@CREDENTIALS@', methods))
    binary = cpp.with_suffix('')
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-Wall', '-Wextra', '-Werror',
                    str(cpp), '-o', str(binary), *qt_flags('Qt5Core')], check=True)
    subprocess.run([str(binary)], cwd=name, check=True, timeout=10)
print('Legacy HERE keys, replacement, denial, interrupted cleanup, restart and removal passed.')
