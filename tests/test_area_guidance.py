"""Run the actual approximate guidance and speech decisions with Qt 5 values."""
from pathlib import Path
import shlex
import subprocess
import tempfile

kit = Path(__file__).resolve().parents[1]
src = (kit / 'source/sailfish/routing.cpp').read_text()
body = []
for method in ('int Routing::AreaStep()', 'void Routing::UpdateAreaGuidance()',
               'void Routing::SpeakAreaStep(', 'void Routing::reviewTurn(',
               'void Routing::repeatGuidance()', 'void Routing::SuspendGuidance()'):
    start = src.index(method)
    body.append(src[start:src.index('\n}\n', start)+3])
fixture = (kit / 'tests/area_guidance_fixture.cpp').read_text()
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'Qt5Core'], text=True))
with tempfile.TemporaryDirectory(prefix='atlasfish-area-') as tmp:
    binary = Path(tmp)/'area'
    cpp = binary.with_suffix('.cpp')
    cpp.write_text(fixture.replace('@PRODUCTION@', '\n'.join(body)))
    subprocess.run(['c++', '-std=c++17', '-fPIC', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(kit/'source'), str(cpp), '-o', str(binary), *flags], check=True)
    subprocess.run([str(binary)], check=True, timeout=10)
print('Cached voice, approximate movement, ambiguous turns, manual review, language, mute and expiry passed.')
