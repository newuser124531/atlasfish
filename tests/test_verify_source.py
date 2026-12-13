"""Source verification rejects changed files, altered manifests and linked inputs."""
from pathlib import Path
import json
import shutil
import sys
import tempfile

KIT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(KIT))
from verify_source import verify


def refused(function):
    try:
        function()
    except ValueError:
        return
    raise AssertionError('Unreviewed source was accepted')


with tempfile.TemporaryDirectory(prefix='atlasfish-source-check-') as temporary:
    root = Path(temporary)
    source = root/'source'
    shutil.copytree(KIT/'source', source)
    assert verify(source, KIT) == len(json.loads((KIT/'source-manifest.json').read_text())['sha256'])
    changed = source/'sailfish/main.cpp'
    original = changed.read_bytes()
    changed.write_bytes(original + b'\n// local change\n')
    refused(lambda: verify(source, KIT))
    changed.unlink()
    changed.symlink_to(KIT/'source/sailfish/main.cpp')
    refused(lambda: verify(source, KIT))
    changed.unlink()
    changed.write_bytes(original)
    assert verify(source, KIT) == len(json.loads((KIT/'source-manifest.json').read_text())['sha256'])
    bundle = root/'kit'
    bundle.mkdir()
    shutil.copytree(KIT/'source', bundle/'source')
    shutil.copyfile(KIT/'source-manifest.json', bundle/'source-manifest.json')
    (bundle/'source/unlisted.cpp').write_text('unlisted source\n')
    refused(lambda: verify(source, bundle))

print('Source manifest: real bundle, changed prepared file, linked input and unlisted bundle file: PASS')
