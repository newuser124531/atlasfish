"""Check the real Qt storage code with independent roots and a failed move."""
import os
from pathlib import Path
import subprocess
import tempfile

from qt_sdk import qt_flags

KIT = Path(__file__).resolve().parents[1]
flags = qt_flags('Qt5Core')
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
                    *flags, '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True, env={**os.environ, 'HOME': str(home),
                   'XDG_CONFIG_HOME': str(config), 'XDG_DATA_HOME': str(root/'data')})
print('Unified offline storage, legacy migration, conflict recovery, unavailable storage and return to phone: PASS')
