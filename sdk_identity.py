#!/usr/bin/env python3
"""Verify the released native HTTP transports and record their upstream provenance.

The released transport files already contain the AtlasFish request headers.
This check reads source only; it never rewrites URLs, TLS settings or user data.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from prepare_source import payload
from source_utils import checked

PIN = 'cf7624006685c2c9bd6c94937939e7267a477c10'
VERSION = '1.0.10'
TRANSPORTS = ('libs/platform/http_client_libcurl.cpp',
              'libs/platform/http_thread_qt.cpp')


def inspect_identity(root, kit):
    """Bind exact managed transport bytes to the original native-port revision."""
    def git(*arguments):
        return subprocess.check_output(['git', '-C', str(root), *arguments],
                                       stderr=subprocess.PIPE)
    if git('rev-parse', 'HEAD').decode().strip() != PIN:
        raise ValueError('Unexpected native source revision')
    expected = payload(kit)
    entries = []
    for name in TRANSPORTS:
        data = checked(root, name).read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if digest != expected[name]:
            raise ValueError('Unexpected HTTP transport source: ' + name)
        original = git('show', 'HEAD:' + name)
        entries.append({'path': name,
                        'base_sha256': hashlib.sha256(original).hexdigest(),
                        'atlasfish_sha256': digest})
    return {'app': 'AtlasFish/' + VERSION, 'app_version': VERSION,
            'pin': PIN, 'mode': 'check', 'transports': entries,
            'wire_validation': 'Source verification; live network traffic is a separate check.'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    args = parser.parse_args()
    result = inspect_identity(args.source.resolve(strict=True), Path(__file__).resolve().parent)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, KeyError, subprocess.SubprocessError) as error:
        raise SystemExit('HTTP source verification stopped: ' + str(error))
