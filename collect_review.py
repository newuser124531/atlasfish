#!/usr/bin/env python3
"""Create a local review archive from the exact successful 1.0.10 build receipt."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import zipfile
from privacy_audit import scan_stream, HARD

VERSION = '1.0.10'
RELEASE = '1'
REPORTS = ('dependency-security.json','final-rpm-privacy.json','final-rpm-headers.json',
           'dependency-evidence.json','runtime-review.json','extra-source-overrides.json',
           'build-environment.json','source-inventory.json','source-export-review.json',
           'payload-privacy.json','source-privacy.json','locale-report.txt','rpm-permissions.txt',
           'rpm-scriptlets.txt','voice-runtime-help.txt','voice-catalogue.json',
           'voice-assets.lock.json','http-identity.json','integration.json',
           'updated-advisories.json','sdk-packages.txt','cdn-audit.txt',
           'atlasfish-managed-source-review.tar.gz')


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(1048576), b''):
            h.update(block)
    return h.hexdigest()


def collect(rpm, destination, markers):
    folder = rpm.parent
    checksum = digest(rpm)
    for name in ('dependency-security.json','final-rpm-privacy.json','final-rpm-headers.json',
                 'updated-advisories.json'):
        report = json.loads((folder/name).read_text())
        if report.get('rpm_sha256') != checksum:
            raise ValueError('A report does not match the exact RPM: ' + name)
    for name in ('final-rpm-privacy.json','final-rpm-headers.json'):
        report = json.loads((folder/name).read_text())
        if report['findings']:
            raise ValueError('Resolve the RPM privacy findings before collecting: ' + name)
    if json.loads((folder/'dependency-security.json').read_text()).get('smoke') != 'passed':
        raise ValueError('Native dependency smoke test has not passed')
    if json.loads((folder/'integration.json').read_text())['upstream']['application_version'] != VERSION:
        raise ValueError('Managed source version does not match the candidate')
    exported = folder/'atlasfish-managed-source-review.tar.gz'
    if json.loads((folder/'source-export-review.json').read_text())['archive_sha256'] != digest(exported):
        raise ValueError('Managed-source export checksum mismatch')
    files = {}
    for name in REPORTS:
        path = folder/name
        if path.is_symlink() or not path.is_file() or path.stat().st_size > 64000000:
            raise ValueError('Missing or oversized build evidence: ' + name)
        files[name] = path
    for directory in ('voice-notices','voice-model-metadata','extra-source-overrides'):
        root = folder/directory
        if not root.is_dir() or root.is_symlink():
            raise ValueError('Missing build evidence directory: ' + directory)
        for path in sorted(root.rglob('*')):
            if path.is_symlink():
                raise ValueError('Linked review input')
            if path.is_file():
                if path.stat().st_size > 8000000:
                    raise ValueError('Oversized review input')
                files[path.relative_to(folder).as_posix()] = path
    if len(files) > 10000 or sum(p.stat().st_size for p in files.values()) > 128000000:
        raise ValueError('Oversized review archive')
    for name,path in files.items():
        if markers and any(marker in name.encode().lower() for marker in markers):
            raise ValueError('A review filename contains a local personal marker')
        if name.endswith('.tar.gz'):
            with tarfile.open(path) as archive:
                members = archive.getmembers()
                if len(members) > 10000 or sum(m.size for m in members) > 64000000:
                    raise ValueError('Oversized managed-source export')
                seen = set()
                for member in members:
                    rel = Path(member.name)
                    if (not member.isfile() or rel.is_absolute() or '..' in rel.parts or '\\' in member.name
                            or member.name in seen or member.size > 8000000
                            or member.uid or member.gid or member.uname or member.gname):
                        raise ValueError('Unsafe managed-source export')
                    seen.add(member.name)
                    stream = archive.extractfile(member)
                    if scan_stream(stream, member.size, markers) & HARD:
                        raise ValueError('Personal data or a secret found in the source export')
        else:
            with path.open('rb') as stream:
                if scan_stream(stream, markers=markers) & HARD:
                    raise ValueError('Personal data or a secret found in review evidence: ' + name)
    manifest = {'schema':1,'application_version':VERSION,'rpm_name':rpm.name,
                'rpm_sha256':checksum,'files':{name:digest(path) for name,path in sorted(files.items())},
                'purpose':'Private release review; no RPM, credentials, device data, Git history or build logs included.'}
    if destination.exists():
        raise ValueError('Review archive already exists; retain or rename it before collecting again')
    destination.parent.mkdir(parents=True, exist_ok=True)
    try:
        with destination.open('xb') as raw, zipfile.ZipFile(raw,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
            for name,path in sorted(files.items()):
                info = zipfile.ZipInfo(name,(1980,1,1,0,0,0))
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o100644 << 16
                archive.writestr(info,path.read_bytes())
            archive.writestr(zipfile.ZipInfo('release-review-manifest.json',(1980,1,1,0,0,0)),json.dumps(manifest,indent=2)+'\n')
    except Exception:
        destination.unlink(missing_ok=True)
        raise
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--rpm',type=Path,help='Exact RPM from a standalone SDK build; otherwise use the Mac receipt')
    parser.add_argument('--harbour', action='store_true')
    args = parser.parse_args()
    os.umask(0o077)
    if args.rpm:
        rpm=args.rpm.resolve(strict=True)
    else:
        root = (Path.home()/'Developer/atlasfish-builds').resolve(strict=True)
        receipt = root/('atlasfish-'+VERSION+'-last-rpm.txt')
        rpm = Path(receipt.read_text().strip()).resolve(strict=True)
        if rpm.parent.parent != root:
            raise ValueError('Unexpected successful-build directory')
    if rpm.name != ('harbour-' if args.harbour else '')+'atlasfish-'+VERSION+'-'+RELEASE+'.aarch64.rpm':
        raise ValueError('Unexpected successful-build receipt')
    kit = Path(__file__).resolve().parent
    data = subprocess.check_output([sys.executable,str(kit/'local_markers.py')])
    markers = tuple(m.strip().lower() for m in data.splitlines() if 4 <= len(m.strip()) <= 2048)
    output = args.output or Path.home()/'Downloads'/('atlasfish-'+VERSION+'-release-review.zip')
    result = collect(rpm,output,markers)
    print('Review archive: ' + str(output))
    print('RPM SHA-256: ' + result['rpm_sha256'])
    print('No GitHub publication or phone installation performed.')


if __name__ == '__main__':
    try:
        main()
    except (OSError,ValueError,KeyError,tarfile.TarError) as error:
        raise SystemExit('Review collection stopped: ' + str(error))
