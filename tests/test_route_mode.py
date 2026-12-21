"""Verify that the last router alone cannot trigger a build for a new trip."""

from pathlib import Path
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
source = (KIT / 'source/sailfish/routing.cpp').read_text()
methods = []
for signature in ('void Routing::setRouterType(', 'void Routing::UseRouter(', 'void Routing::Build()'):
    start = source.index(signature)
    methods.append(source[start:source.index('\n}\n', start) + 3])
fixture = (KIT / 'tests/route_mode_fixture.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='atlasfish-route-mode-') as directory:
    cpp = Path(directory) / 'test.cpp'
    binary = cpp.with_suffix('')
    cpp.write_text(fixture.replace('@PRODUCTION_METHODS@', '\n'.join(methods)))
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('Route mode choice and explicit shortcut routing passed.')
