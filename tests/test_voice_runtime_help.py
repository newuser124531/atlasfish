#!/usr/bin/env python3
"""Exercise real help launch, errors, bounded timeout and no coreutils dependency."""
import pathlib
import signal
import subprocess
import sys
import tempfile

SCRIPT = pathlib.Path(__file__).resolve().parents[1] / 'voice_runtime_help.py'

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    program = root / 'speech runtime'

    def fixture(body):
        program.write_text('#!' + sys.executable + '\n' + body)
        program.chmod(0o755)

    def run(*args):
        # No external executables are available through PATH, including timeout.
        return subprocess.run([sys.executable, str(SCRIPT), str(program), *args],
                              env={'PATH': '/unavailable'}, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, timeout=10)

    fixture('import sys\nassert sys.argv[1:] == ["--help"]\nprint("real help output")\n')
    result = run()
    assert result.returncode == 0 and 'real help output' in result.stdout
    assert 'exit status: 0' in result.stdout
    fixture('import sys\nprint("help on stderr", file=sys.stderr)\nsys.exit(2)\n')
    result = run()
    assert result.returncode == 2 and 'help on stderr' in result.stdout
    assert 'exit status: 2' in result.stdout
    fixture('import time\nprint("started", flush=True)\ntime.sleep(60)\n')
    result = run('--seconds', '0.2')
    assert result.returncode == 124 and 'started' in result.stdout
    assert 'timed out' in result.stdout
    fixture('import os, signal\nos.kill(os.getpid(), signal.SIGTERM)\n')
    result = run()
    assert result.returncode == 128 + signal.SIGTERM
    program.unlink()
    result = run()
    assert result.returncode == 127 and 'could not start' in result.stdout
    for value in ('0', '-1', 'nan', 'inf', '31'):
        result = run('--seconds', value)
        assert result.returncode == 2 and '--seconds must be' in result.stdout

print('Voice help: no timeout/PATH dependency, actual output and status, missing executable, '
      'signal, deadline and invalid duration checks: PASS')
