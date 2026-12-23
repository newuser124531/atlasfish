#!/usr/bin/env python3
"""Bundle the voice helpers' non-Harbour SDK dependencies and record their origins."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess

PRIVATE_VOICE_LIBS = {
    'libarchive.so.13', 'libresourceqt5.so.1', 'libresource.so.0',
    'libdbus-qeventloop-qt5.so.1', 'libacl.so.1', 'libattr.so.1',
    'libb2.so.1', 'liblz4.so.1', 'liblzo2.so.2', 'libzstd.so.1', 'libgomp.so.1',
}
VOICE_LIBS = {'libarchive.so.13', 'libresourceqt5.so.1'}
RPATH = '/usr/share/harbour-atlasfish/lib'


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def needed(path):
    return set(re.findall(r'\(NEEDED\).*?\[([^\]]+)\]', command('readelf', '-dW', path)))


def stage(root, validator, output):
    permitted = {
        line.split('!(', 1)[0].strip()
        for line in (validator/'allowed_libraries.conf').read_text().splitlines()
        if line.strip() and not line.lstrip().startswith('#')
    }
    libdir = root/'lib'
    helpers = root/'libexec'
    private = {'libatlasfish.so'}
    roots = [root.parents[1]/'bin/harbour-atlasfish', libdir/'libatlasfish.so', *helpers.iterdir()]
    queue = set().union(*(needed(path) for path in roots))
    records = []
    licences = set()
    notices = root/'licences/sdk-voice-libraries'
    while queue:
        name = min(queue)
        queue.remove(name)
        if name in private or (name in permitted and name not in VOICE_LIBS):
            continue
        if name not in PRIVATE_VOICE_LIBS:
            raise ValueError(f'Unreviewed Harbour library dependency: {name}')
        source = next((folder/name for folder in map(Path, ('/usr/lib64', '/lib64'))
                       if (folder/name).is_file()), Path('/usr/lib64', name)).resolve(strict=True)
        if source.parent not in (Path('/usr/lib64'), Path('/lib64')):
            raise ValueError(f'Unexpected SDK library location: {name}')
        dynamic = command('readelf', '-dW', source)
        if re.findall(r'\(SONAME\).*?\[([^\]]+)\]', dynamic) != [name]:
            raise ValueError(f'SDK library SONAME differs from its expected name: {name}')
        owner, binary_rpm, source_rpm, licence, url = command(
            'rpm', '-qf', '--qf', '%{NAME}\n%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n%{SOURCERPM}\n%{LICENSE}\n%{URL}', source
        ).splitlines()
        if not re.fullmatch(r'[A-Za-z0-9_.+-]+', owner) or not re.fullmatch(r'[A-Za-z0-9+.,() /_-]+', licence):
            raise ValueError(f'Unexpected SDK package metadata: {name}')
        licences.add(licence)
        for entry in command('rpm', '-q', '--licensefiles', owner).splitlines():
            notice = Path(entry)
            if notice.is_file():
                target = notices/owner/notice.name
                target.parent.mkdir(parents=True, exist_ok=True)
                if target.exists() and target.read_bytes() != notice.read_bytes():
                    raise ValueError(f'Colliding licence files in {owner}')
                shutil.copyfile(notice, target)
                target.chmod(0o644)
        target = libdir/name
        shutil.copyfile(source, target)
        target.chmod(0o644)
        private.add(name)
        queue.update(needed(source))
        records.append({'soname': name, 'sdk_rpm': binary_rpm, 'source_rpm': source_rpm,
                        'license': licence, 'upstream': url, 'sdk_sha256': hashlib.sha256(source.read_bytes()).hexdigest()})
    if not VOICE_LIBS <= private:
        raise ValueError('Expected private voice libraries were not linked')
    for name in ('atlasfish-voice-player', 'atlasfish-voice-install'):
        dynamic = command('readelf', '-dW', helpers/name)
        if '(RUNPATH)' in dynamic or re.findall(r'\(RPATH\).*?\[([^\]]+)\]', dynamic) != [RPATH]:
            raise ValueError(f'{name} cannot resolve private voice libraries')
    if needed(helpers/'atlasfish-neural-tts') & private:
        raise ValueError('The inherited synthesis runtime requires a private library search path')
    notices.mkdir(parents=True, exist_ok=True)
    receipt = json.dumps(sorted(records, key=lambda row: row['soname']), indent=2) + '\n'
    (notices/'sources.json').write_text(receipt)
    (notices/'sources.json').chmod(0o644)
    (output/'harbour-sdk-libraries.json').write_text(receipt)
    (output/'harbour-licence.txt').write_text('Apache-2.0 AND CC-BY-3.0' +
        ''.join(f' AND ({licence})' for licence in sorted(licences)) + '\n')
    # Suppress only RPM requirements satisfied by exact SONAMEs in the
    # app's own directory. Platform dependencies still go to the validator.
    sonames = '|'.join(name.replace('.', '[.]') for name in sorted(private))
    (output/'harbour-private-requires.txt').write_text(f'^({sonames})([(][^)]*[)])*$\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('app_data', type=Path)
    parser.add_argument('validator', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    stage(args.app_data, args.validator, args.output)


if __name__ == '__main__':
    main()
