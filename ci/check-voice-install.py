#!/usr/bin/env python3
"""Test real downloads, production extraction/arguments and local speech in the ARM64 SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import wave

KIT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--stage', type=Path, required=True)
parser.add_argument('--work', type=Path, required=True)
parser.add_argument('--report', type=Path, required=True)
parser.add_argument('--harbour', action='store_true')
args = parser.parse_args()
stage = args.stage.resolve(strict=True)
work = args.work.resolve()
work.mkdir(parents=True)
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'Qt5Core'], text=True))
header = KIT/'source/sailfish/voice_packs.hpp'
moc = work/'moc_voice_packs.cpp'
subprocess.run(['moc', str(header), '-o', str(moc)], check=True)
helper = work/'voice-args'
subprocess.run(['c++', '-std=c++17', '-fPIC', '-I'+str(KIT/'source'),
                str(KIT/'tests/voice_pack_args_fixture.cpp'), str(KIT/'source/sailfish/voice_packs.cpp'),
                str(KIT/'source/sailfish/offline_storage.cpp'),
                str(moc), '-o', str(helper), *flags], check=True)
app_data = stage/'usr/share'/('harbour-atlasfish' if args.harbour else 'atlasfish')
helpers = app_data/'libexec' if args.harbour else stage/'usr/bin'
installer = helpers/'atlasfish-voice-install'
runtime = helpers/'atlasfish-neural-tts'
installer_env = dict(os.environ, LD_LIBRARY_PATH=str(app_data/'lib')) if args.harbour else None
rows = json.loads((KIT/'voice-catalogue.json').read_text())
assets = json.loads((KIT/'voice-assets.lock.json').read_text())['assets']
downloaded = {}
results = []
for code in ('en', 'pt', 'es', 'ja', 'ko'):
    row = next(r for r in rows if r['code'] == code)
    pack = row['pack']
    asset = assets[pack]
    target = work/pack
    if pack not in downloaded:
        target.mkdir()
        subprocess.run([str(installer), pack, str(asset['size']), asset['sha256'],
                        str(work/(pack+'.tar.bz2')), str(target), *row['files']], check=True, timeout=1920, env=installer_env)
        assert (target/'archive.sha256').read_text().strip() == asset['sha256']
        downloaded[pack] = target
    config = work/(code+'.json')
    config.write_text(json.dumps(row))
    voice_args = json.loads(subprocess.check_output([str(helper), str(config), str(target)], text=True))
    output = work/(code+'.wav')
    subprocess.run([str(runtime), '--num-threads=2', *voice_args,
                    '--output-filename='+str(output), row['sample']], check=True, timeout=90)
    with wave.open(str(output), 'rb') as wav:
        assert wav.getnchannels() == 1 and wav.getsampwidth() == 2
        assert 8000 <= wav.getframerate() <= 48000 and wav.getnframes() > 0
        assert any(wav.readframes(wav.getnframes())), 'Silent synthesis'
    results.append({'code': code, 'pack': pack, 'archive_sha256': asset['sha256'],
                    'wav_bytes': output.stat().st_size, 'result': 'passed'})
    print('Voice download, extraction and synthesis: '+code+': PASS', flush=True)
args.report.write_text(json.dumps({'voices': results, 'runtime_sha256': hashlib.sha256(runtime.read_bytes()).hexdigest(),
                                   'installer_sha256': hashlib.sha256(installer.read_bytes()).hexdigest()}, indent=2)+'\n')
