#!/usr/bin/env python3
"""Install and verify the matching catalogue, feature types and map styles."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
from zipfile import BadZipFile, ZipFile

from source_utils import checked

KIT = Path(__file__).resolve().parent


def load_lock():
    lock = json.loads((KIT/'map-data.lock.json').read_text())
    if lock['schema'] != 1 or lock['archive'] != f"map-data-{lock['series']}.zip":
        raise ValueError('Unexpected map resource lock')
    return lock


def verify_bytes(name, data, expected):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError('Map resource checksum mismatch: ' + name)


def install(source, lock):
    header = checked(source, 'private.h').read_text()
    series = re.findall(r'^#define MAP_SERIES "([0-9.]+)"$', header, re.MULTILINE)
    if series != [lock['series']]:
        raise ValueError('The native core and map resources use different series')

    archive = checked(KIT, lock['archive'])
    verify_bytes(archive.name, archive.read_bytes(), lock['archive_sha256'])
    with ZipFile(archive) as package:
        if sorted(package.namelist()) != sorted(lock['files']):
            raise ValueError('Map resource archive members differ from the lock')
        resources = {name: package.read(name) for name in lock['files']}
    for name, contents in resources.items():
        verify_bytes(name, contents, lock['files'][name])
    catalogue = json.loads(resources['countries.txt'])
    if (catalogue['map_series'], catalogue['v']) != (lock['series'], lock['catalogue_version']):
        raise ValueError('Unexpected map series or version in the offline catalogue')

    for name, contents in resources.items():
        relative = PurePosixPath(name)
        if relative.is_absolute() or '..' in relative.parts or '.git' in relative.parts:
            raise ValueError('Unsafe map resource path: ' + name)
        target = checked(source, 'data/' + relative.parent.as_posix())/relative.name
        target.parent.mkdir(parents=True, exist_ok=True)
        # The upstream string generator can leave relative symlinks for locales.
        # Replace each file entry without following its old link.
        target.unlink(missing_ok=True)
        target.write_bytes(contents)


def verify_installed(data_dir, lock):
    for name, expected in lock['files'].items():
        verify_bytes(name, checked(data_dir, name).read_bytes(), expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('install', 'verify'))
    parser.add_argument('directory', type=Path,
                        help='Native source directory for install, staged data directory for verify')
    args = parser.parse_args()
    directory = args.directory.resolve(strict=True)
    lock = load_lock()
    if args.action == 'install':
        install(directory, lock)
    else:
        verify_installed(directory, lock)
    print(f"Map resources {args.action}: {lock['series']} / {lock['catalogue_version']}")


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, BadZipFile) as error:
        raise SystemExit('Map resources stopped: ' + str(error))
