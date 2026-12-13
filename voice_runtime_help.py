#!/usr/bin/env python3
"""Record the speech runtime's actual help and exit status without coreutils."""
import argparse
import os
import signal
import subprocess
import sys


def check(program, seconds=30):
    try:
        process = subprocess.Popen([program, '--help'], stdin=subprocess.DEVNULL,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   start_new_session=True)
    except OSError as error:
        print('Voice runtime could not start: ' + str(error), flush=True)
        return 127
    timed_out = False
    try:
        output, _ = process.communicate(timeout=seconds)
    except subprocess.TimeoutExpired:
        timed_out = True
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        output, _ = process.communicate()
    sys.stdout.buffer.write(output)
    sys.stdout.buffer.flush()
    if timed_out:
        print('\nVoice runtime help timed out after %g seconds.' % seconds, flush=True)
        return 124
    print('\nVoice runtime help exit status: %d' % process.returncode, flush=True)
    return process.returncode if process.returncode >= 0 else 128 - process.returncode


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program')
    parser.add_argument('--seconds', type=float, default=30)
    args = parser.parse_args()
    if not 0 < args.seconds <= 30:
        parser.error('--seconds must be greater than zero and no more than 30')
    sys.exit(check(args.program, args.seconds))
