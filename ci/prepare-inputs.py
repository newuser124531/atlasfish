#!/usr/bin/env python3
"""Recover bootstrap assets and speech inputs from a pinned RPM."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil


def digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1048576), b''):
            result.update(block)
    return result.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('extracted', type=Path)
    parser.add_argument('workspace', type=Path)
    parser.add_argument('--resources', action='store_true')
    args = parser.parse_args()
    old = args.extracted.resolve(strict=True)
    work = args.workspace.resolve(strict=True)
    if not args.resources:
        voice = work/'voice-inputs'
        voice.mkdir()
        shutil.copyfile(old/'usr/bin/atlasfish-neural-tts', voice/'comapsfish-neural-tts')
        (voice/'comapsfish-neural-tts').chmod(0o755)
        shared = Path('model/espeak-ng-data')
        shutil.copytree(old/'usr/share/atlasfish/voice'/shared, voice/shared)
        shutil.copytree(old/'usr/share/atlasfish/voice/notices', voice/'notices')
        return
    source = work/'source'
    data = old/'usr/share/atlasfish/data'
    shutil.copytree(data, source/'data', dirs_exist_ok=True)
    app = source/'android/app/src/main/res'
    for group in ('routing', 'navigation', 'help', 'placepage'):
        target = source/'sailfish/icons/png'/group
        if not target.exists():
            shutil.copytree(old/'usr/share/atlasfish/icons'/group, target)
    for name, destination in [
        ('route_point_start.png', app/'drawable/route_point_start.png'),
        ('route_finish.png', app/'drawable/route_finish.png'),
        ('ic_direction_fullscreen.png', app/'drawable-sw600dp-xxhdpi/ic_direction_fullscreen.png')]:
        group = 'placepage' if name.startswith('ic_direction') else 'routing'
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(old/'usr/share/atlasfish/icons'/group/name, destination)
    records = {}
    for directory in (work/'voice-inputs', data):
        for path in sorted(directory.rglob('*')):
            if path.is_symlink() and not path.resolve(strict=True).is_relative_to(directory.resolve()):
                raise ValueError('Bootstrap link leaves resource directory: '+path.relative_to(directory).as_posix())
            if path.is_file():
                records[path.relative_to(directory).as_posix()] = digest(path)
    (work/'bootstrap-inputs.json').write_text(json.dumps({
        'schema': 1, 'source_release': 'v0.5.4',
        'rpm_sha256': '2c41c1fad6b2b5665389605cda9088997cf3ef90ae42086c98a155aa81e532df',
        'scope': 'Bundled speech runtime/model/notices, icons and legacy generated data. The build overlays the verified current map resources.',
        'files': records}, indent=2)+'\n')


if __name__ == '__main__':
    main()
