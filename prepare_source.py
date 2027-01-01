#!/usr/bin/env python3
"""Assemble the pinned native core and verified AtlasFish sources in a new directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import dependency_upgrade as dependency
from source_utils import checked
from vendor_comaps import ARCHIVE, LOCK, restore_vendor

UPSTREAM = 'https://tangled.org/snatch.dk/comaps-sailfish.git'
PIN = 'cf7624006685c2c9bd6c94937939e7267a477c10'


def payload(kit):
    manifest = json.loads((kit/'source-manifest.json').read_text())
    if manifest['schema'] != 1 or manifest['upstream_commit'] != PIN or manifest['application_version'] != '1.0.10':
        raise ValueError('Unexpected source manifest')
    paths = manifest['sha256']
    if not 380 <= len(paths) <= 1000:
        raise ValueError('Unexpected source file count')
    for name, wanted in paths.items():
        path = checked(kit/'source',name)
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != wanted:
            raise ValueError('Source payload checksum mismatch: ' + name)
    actual = {p.relative_to(kit/'source').as_posix() for p in (kit/'source').rglob('*') if p.is_file()}
    if actual != set(paths):
        raise ValueError('Unlisted source files in payload')
    review = json.loads(checked(kit/'source', 'comapsfish-dev/integration.json').read_text())
    for name, expected in review['sha256'].items():
        if paths.get(name) != expected:
            raise ValueError('Source review checksum differs from the build manifest: ' + name)
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination',type=Path)
    parser.add_argument('--voice-runtime',type=Path,
                        help='Reviewed voice runtime directory containing comapsfish-neural-tts, model and notices')
    parser.add_argument('--fetch-upstream', action='store_true',
                        help='Fetch exact pins to seed a new maintainer bundle')
    args = parser.parse_args()
    kit = Path(__file__).resolve().parent
    paths = payload(kit)
    destination = args.destination.absolute()
    if destination.exists() or destination.is_symlink():
        raise ValueError('Choose a new, empty destination name')
    destination.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='atlasfish-source-',dir=destination.parent) as temporary:
        root = Path(temporary)/'source'
        def git(*arguments, progress=False):
            return subprocess.check_output(['git',*dependency.OPTIONS,'-C',str(root),*arguments],
                                           stderr=None if progress else subprocess.PIPE,timeout=1800)
        vendor = kit / 'vendor'
        if not args.fetch_upstream and ((vendor / LOCK).exists() or (vendor / ARCHIVE).exists()):
            print('Restoring bundled CoMaps Sailfish source and submodules.', flush=True)
            restore_vendor(vendor, root, dependency.load_plan(kit / 'source'))
        else:
            root.mkdir()
            git('init','--quiet')
            git('remote','add','origin',UPSTREAM)
            print('Fetching the pinned CoMaps Sailfish source.', flush=True)
            git('fetch','--progress','--depth=1','--no-tags','origin',PIN,progress=True)
            git('checkout','--detach',PIN)
            if git('rev-parse','HEAD').decode().strip() != PIN:
                raise ValueError('Upstream revision did not verify')
            raw = git('config','--file','.gitmodules','--get-regexp',r'^submodule\..*\.path$').decode()
            modules = [line.split(None,1)[1] for line in raw.splitlines()]
            modules = [name for name in modules if name != 'tools/osmctools']
            for name in modules:
                checked(root,name)
            git('submodule','init','--',*modules)
            git('config','submodule.3party/freetype/freetype.url','https://github.com/freetype/freetype.git')
            print('Fetching the pinned native dependencies.', flush=True)
            git('submodule','update','--progress','--init','--recursive','--depth=1','--jobs=4','--',*modules,progress=True)
        for name in sorted(paths):
            target = checked(root,name)
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(checked(kit/'source',name),target)
        plan = dependency.load_plan(root)
        print('Applying the verified native dependency updates.', flush=True)
        dependency.prepare(root,plan)
        if args.voice_runtime:
            inputs = args.voice_runtime.resolve(strict=True)
            target = root/'sailfish/voice_runtime'
            if target.exists():
                raise ValueError('Unexpected existing voice runtime directory')
            target.mkdir()
            runtime = checked(inputs,'comapsfish-neural-tts')
            if not runtime.is_file():
                raise ValueError('Voice runtime executable missing')
            shutil.copyfile(runtime,target/runtime.name)
            (target/runtime.name).chmod(0o755)
            for directory in ('model','notices'):
                source = checked(inputs,directory)
                if not source.is_dir() or not any(p.is_file() for p in source.rglob('*')):
                    raise ValueError('Voice model or notices missing')
                if any(p.is_symlink() for p in source.rglob('*')):
                    raise ValueError('Linked voice input')
                shutil.copytree(source,target/directory)
        if destination.exists():
            raise ValueError('Destination appeared during source preparation')
        os.rename(root,destination)
    print('Prepared source: ' + str(destination))
    print('Native SDK configuration/build and exact speech-input review are separate steps.')


if __name__ == '__main__':
    try:
        main()
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        raise SystemExit('Source preparation stopped: ' + str(error))
