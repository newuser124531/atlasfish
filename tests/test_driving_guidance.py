"""Exercise the production driving voice, recovery and route progress decisions."""
from pathlib import Path
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
source = (KIT/'source/sailfish/routing.cpp').read_text()
signatures = ('Routing::VoiceSelection Routing::SelectVoice(', 'bool Routing::ResumeDrivingAtPosition()',
              'void Routing::UpdateDrivingProgress()')
methods = [source[source.index(signature):source.index('\n}\n', source.index(signature)) + 3]
           for signature in signatures]
fixture = (KIT/'tests/driving_guidance_fixture.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='atlasfish-driving-guidance-') as directory:
    cpp = Path(directory)/'test.cpp'
    binary = cpp.with_suffix('')
    cpp.write_text(fixture.replace('@PRODUCTION_METHODS@', '\n'.join(methods)))
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('Driving voice fallback, one-shot recovery and next-turn progress passed.')
