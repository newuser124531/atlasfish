#!/usr/bin/env python3
"""Qt 5 parsing check; platform imports remain unavailable outside the Sailfish SDK."""
import os
import pathlib
import re
import tempfile

os.environ.setdefault('QT_QPA_PLATFORM', 'offscreen')
from PyQt5.QtCore import QUrl
from PyQt5.QtGui import QGuiApplication
from PyQt5.QtQml import QQmlEngine, QQmlComponent

KIT = pathlib.Path(__file__).resolve().parents[1]
missing = re.compile(r'^module "(?:Sailfish\.Silica|Sailfish\.Share|Sailfish\.Pickers|app\.atlasfish|Nemo\.Notifications|Nemo\.KeepAlive)" is not installed$')
with tempfile.TemporaryDirectory(prefix='atlasfish-qml-parser-') as tmp:
    os.chmod(tmp, 0o700)
    os.environ['XDG_RUNTIME_DIR'] = tmp
    app = QGuiApplication([])
    engine = QQmlEngine()
    for path in (KIT / 'source/sailfish/qml/pages').glob('*.qml'):
        component = QQmlComponent(engine)
        component.setData(path.read_bytes(), QUrl.fromLocalFile(str(path)))
        errors = [e.description() for e in component.errors()]
        # A local component can report unavailable when its own Silica import is absent.
        platform_missing = any(missing.fullmatch(error) for error in errors)
        assert all(missing.fullmatch(error) or (platform_missing and re.fullmatch(r'Type [A-Za-z0-9_.]+ unavailable',error))
                   for error in errors), (path.name, errors)
        # Confirm syntax errors are detected even while platform imports are absent.
        broken = QQmlComponent(engine)
        broken.setData(path.read_bytes() + b'\n@\n', QUrl.fromLocalFile(str(path)))
        assert any(not missing.fullmatch(e.description()) for e in broken.errors())
    del engine
    del app

print('Changed QML files parsed by Qt 5; deliberate syntax-error controls detected. '
      'Sailfish imports and live UI integration remain unverified.')
