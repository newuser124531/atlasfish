#!/usr/bin/env python3
"""Collect bounded source/build/voice evidence for release review, without SDK history or logs."""
import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
from privacy_audit import scan_stream, HARD


def digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(1048576), b''):
            result.update(block)
    return result.hexdigest()


def checked(root, name):
    rel = PurePosixPath(name)
    if rel.is_absolute() or not rel.parts or '..' in rel.parts:
        raise ValueError('Unsafe review path')
    target = root
    for part in rel.parts:
        target /= part
        if target.is_symlink():
            raise ValueError('Linked review path')
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('build', type=Path)
    parser.add_argument('package', type=Path)
    parser.add_argument('--stage', type=Path, help='Existing staging tree; outputs are written only to package')
    parser.add_argument('--markers-file', type=Path, required=True)
    parser.add_argument('--harbour', action='store_true')
    args = parser.parse_args()
    source, build, package = (p.resolve(strict=True) for p in (args.source,args.build,args.package))
    markers = tuple(m.strip().lower() for m in args.markers_file.read_bytes().splitlines()
                    if 4 <= len(m.strip()) <= 2048)

    def copy_review_file(path, destination, limit=4000000):
        if not path.is_file() or path.is_symlink() or path.stat().st_size > limit:
            raise ValueError('Missing or oversized review input')
        data = path.read_bytes()
        if scan_stream(io.BytesIO(data), markers=markers) & HARD:
            raise ValueError('A review input contains a high-confidence privacy finding')
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, destination)
        destination.chmod(0o644)

    stage = args.stage.resolve(strict=True) if args.stage else package/'stage'
    data = stage/'usr/share'/('harbour-atlasfish' if args.harbour else 'atlasfish')
    voice = data/'voice'
    runtime = (data/'libexec' if args.harbour else stage/'usr/bin')/'atlasfish-neural-tts'
    if not runtime.is_file() or runtime.is_symlink():
        raise ValueError('Bundled speech runtime missing')
    models = []
    notices = []
    (package/'voice-notices').mkdir(exist_ok=True)
    (package/'voice-model-metadata').mkdir(exist_ok=True)
    for directory, entries in [('model',models),('notices',notices)]:
        root = voice/directory
        if not root.is_dir() or root.is_symlink():
            raise ValueError('Bundled speech inputs missing')
        for path in sorted(root.rglob('*')):
            if path.is_symlink():
                raise ValueError('Linked bundled speech input')
            if not path.is_file():
                continue
            name = path.relative_to(root).as_posix()
            entries.append({'path':name,'sha256':digest(path),'bytes':path.stat().st_size})
            if directory == 'notices':
                copy_review_file(path, package/'voice-notices'/name)
            elif path.suffix.lower()=='.json' or path.name.upper() in {
                    'MODEL_CARD','MODEL_CARD.MD','README','README.MD','LICENSE','LICENSE.TXT','COPYING','COPYING.TXT'}:
                copy_review_file(path, package/'voice-model-metadata'/name, 1000000)
    if not models or not notices:
        raise ValueError('Empty bundled speech inputs')
    lock = json.loads((package/'voice-assets.lock.json').read_text())
    runtime_report = {'schema':1,'runtime_sha256':digest(runtime),
                      'catalogue_runtime_target':lock.get('runtime'),
                      'runtime_repository':lock.get('repository'),
                      'models':models,'notices':notices,
                      'limitations':'Catalogue target is not verification of the bundled runtime build or its complete licensing. Compare these exact files with upstream release sources and notices.'}
    (package/'runtime-review.json').write_text(json.dumps(runtime_report,indent=2)+'\n')

    def git(*arguments):
        return subprocess.check_output(['git','-C',str(source),*arguments],stderr=subprocess.DEVNULL)
    managed = set(json.loads((source/'comapsfish-dev/integration.json').read_text())['sha256'])
    managed.update({'libs/platform/http_client_libcurl.cpp','libs/platform/http_thread_qt.cpp'})
    records = {}
    for record in git('ls-tree','-r','-z','HEAD').split(b'\0'):
        if record:
            metadata,name = record.split(b'\t',1)
            records[name.decode()] = metadata.split()[0].decode()
    modified = [p.decode() for p in git('diff','--name-only','--no-renames','-z','HEAD','--').split(b'\0') if p]
    overrides = []
    (package/'extra-source-overrides').mkdir(exist_ok=True)
    for name in sorted(set(modified)-managed):
        if records.get(name) == '160000':
            continue  # Dependency revisions are recorded by dependency-security.json.
        if records.get(name) not in ('100644','100755'):
            raise ValueError('An additional tracked source change requires review')
        path = checked(source,name)
        copy_review_file(path, checked(package/'extra-source-overrides',name), 8000000)
        overrides.append({'path':name,'sha256':digest(path),'original_mode':records[name]})
    (package/'extra-source-overrides.json').write_text(json.dumps({'schema':1,'files':overrides},indent=2)+'\n')

    keep = {'CMAKE_BUILD_TYPE','CMAKE_CXX_STANDARD','CMAKE_C_STANDARD','CMAKE_UNITY_BUILD',
            'SAILFISH','SAILFISH_HARBOUR','SKIP_TESTS','BUILD_TESTING','WITH_SYSTEM_PROVIDED_3PARTY'}
    cache = {}
    for line in (build/'CMakeCache.txt').read_text().splitlines():
        match = re.fullmatch(r'([A-Z_]+):[A-Z_]+=(.*)',line)
        if match and match.group(1) in keep:
            if not re.fullmatch(r'[A-Za-z0-9_.-]{0,80}',match.group(2)):
                raise ValueError('Unexpected build option value')
            cache[match.group(1)] = match.group(2)
    compiler = subprocess.check_output(['c++','-dumpfullversion'],text=True).strip()
    if not re.fullmatch(r'[0-9]+(?:\.[0-9]+){0,3}',compiler):
        raise ValueError('Unexpected compiler version')
    (package/'build-environment.json').write_text(json.dumps({'schema':1,'options':cache,
        'path_compiler_version':compiler,'limitations':'Selected non-personal CMake options and compiler version; SDK package inventory is recorded separately.'},indent=2)+'\n')
    print('Collected bundled speech notices, exact asset hashes and additional source overrides.')


if __name__ == '__main__':
    main()
