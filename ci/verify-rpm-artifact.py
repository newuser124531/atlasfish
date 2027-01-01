#!/usr/bin/env python3
"""Check the exact native RPM and its audit reports before publication."""
import argparse
import hashlib
import json
from pathlib import Path


def read_json(path):
    return json.loads(path.read_text())


def check_advisories(linked, advisory):
    """Require an explicit result for each linked pin, including FreeType's dlg."""
    for group, count in (('components', 3), ('nested_gitlinks', 1)):
        commits = {item['commit'] for item in linked[group]}
        rows = advisory[group]
        if len(commits) != count or len(rows) != count or {item['commit'] for item in rows} != commits:
            raise ValueError('Incomplete dependency advisory coverage: ' + group)
        for row in rows:
            if row['returned_advisories'] != []:
                raise ValueError('Review dependency advisories for ' + row['commit'] +
                                 ' in updated-advisories.json before publishing')


def verify(root, voice_lock, harbour=False):
    app = 'harbour-atlasfish' if harbour else 'atlasfish'
    rpm = root/f'{app}-1.0.10-1.aarch64.rpm'
    digest = hashlib.sha256(rpm.read_bytes()).hexdigest()
    if (root/(rpm.name+'.sha256')).read_text().strip() != digest+'  '+rpm.name:
        raise ValueError('RPM checksum does not match its sidecar')

    reports = {}
    for name in ('final-rpm-headers.json', 'final-rpm-privacy.json', 'dependency-security.json',
                 'updated-advisories.json'):
        report = read_json(root/name)
        if report['rpm_sha256'] != digest:
            raise ValueError('Report checksum does not match the RPM: ' + name)
        if name.startswith('final-rpm') and report['findings']:
            raise ValueError('Unresolved RPM finding: ' + name)
        reports[name] = report
    if harbour and ((root/'harbour-validation.sha256').read_text().strip() != digest
                    or not (root/'harbour-validation.log').stat().st_size
                    or reports['final-rpm-headers.json']['expected_identity']['name'] != app):
        raise ValueError('Harbour validator result does not match the candidate')
    linked = reports['dependency-security.json']
    if linked['smoke'] != 'passed':
        raise ValueError('Dependency smoke test failed')
    check_advisories(linked, reports['updated-advisories.json'])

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
    parser.add_argument('--harbour', action='store_true')
    args = parser.parse_args()
    voice_lock = Path(__file__).resolve().parents[1]/'voice-assets.lock.json'
    try:
        verify(args.output, voice_lock, args.harbour)
    except (OSError, ValueError, KeyError) as error:
        raise SystemExit('Publication stopped: ' + str(error))
    print('Native RPM and release evidence verified.')


if __name__ == '__main__':
    main()
