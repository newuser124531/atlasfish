"""Check the real Qt storage code with independent roots and a failed move."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
flags = iter(shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'Qt5Core'], text=True)))
# Keep -Werror for AtlasFish code while allowing older Qt SDK headers.
qt_flags = []
for flag in flags:
    if flag == '-I':
        qt_flags.extend(('-isystem', next(flags)))
    elif flag.startswith('-I'):
        qt_flags.extend(('-isystem', flag[2:]))
    else:
        qt_flags.append(flag)
with tempfile.TemporaryDirectory(prefix='atlasfish-storage-') as path:
    root = Path(path)
    home = root/'home'
    home.mkdir()
    config = root/'config'
    config.mkdir()
    (config/'user-dirs.dirs').write_text('XDG_DOCUMENTS_DIR="$HOME/Documents"\n')
    binary = root/'storage-test'
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-Wall', '-Wextra', '-Werror', '-I'+str(KIT/'source'),
                    str(KIT/'tests/offline_storage_fixture.cpp'), str(KIT/'source/sailfish/offline_storage.cpp'),
                    *qt_flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, env={**os.environ, 'HOME': str(home),
                   'XDG_CONFIG_HOME': str(config), 'XDG_DATA_HOME': str(root/'data')})
print('Unified offline storage, legacy migration, conflict recovery, unavailable storage and return to phone: PASS')
