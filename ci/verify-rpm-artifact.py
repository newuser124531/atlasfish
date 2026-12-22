#!/usr/bin/env python3
"""Check the exact native RPM and its audit reports before publication."""
import argparse
import hashlib
import json
from pathlib import Path


def read_json(path):
    return json.loads(path.read_text())


def verify(root, voice_lock):
    rpm = root/'atlasfish-0.5.4-20.aarch64.rpm'
    digest = hashlib.sha256(rpm.read_bytes()).hexdigest()
    if (root/(rpm.name+'.sha256')).read_text().strip() != digest+'  '+rpm.name:
        raise ValueError('RPM checksum does not match its sidecar')

    for name in ('final-rpm-headers.json', 'final-rpm-privacy.json', 'dependency-security.json',
                 'updated-advisories.json'):
        report = read_json(root/name)
        if report['rpm_sha256'] != digest:
            raise ValueError('Report checksum does not match the RPM: ' + name)
        if name.startswith('final-rpm') and report['findings']:
            raise ValueError('Unresolved RPM finding: ' + name)
        if name == 'dependency-security.json' and report['smoke'] != 'passed':
            raise ValueError('Dependency smoke test failed')

    voices = read_json(root/'voice-install-smoke.json')['voices']
    if {row['code'] for row in voices} != {'en', 'pt', 'es', 'ja', 'ko'}:
        raise ValueError('Missing voice installation results')
    packs = read_json(voice_lock)['assets']
    for row in voices:
        if (row['result'] != 'passed' or row['wav_bytes'] <= 44
                or row['archive_sha256'] != packs[row['pack']]['sha256']):
            raise ValueError('Invalid voice installation result: ' + row['code'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    voice_lock = Path(__file__).resolve().parents[1]/'voice-assets.lock.json'
    try:
        verify(args.output, voice_lock)
    except (OSError, ValueError, KeyError) as error:
        raise SystemExit('Publication stopped: ' + str(error))
    print('Native RPM and release evidence verified.')


if __name__ == '__main__':
    main()
