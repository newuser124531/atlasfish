"""Source verification rejects changed files, altered manifests and linked inputs."""
from pathlib import Path
import hashlib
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
    shutil.move(source, bundle/'source')
    shutil.copyfile(KIT/'source-manifest.json', bundle/'source-manifest.json')
    source = bundle/'source'
    assert verify(source, bundle)
    unlisted = source/'unlisted.cpp'
    unlisted.write_text('unlisted source\n')
    refused(lambda: verify(source, bundle))
    unlisted.unlink()

    manifest_name = 'comapsfish-dev/integration.json'
    review_path = source/manifest_name
    review = json.loads(review_path.read_text())
    spec = 'atlasfish-dev/atlasfish.spec'
    review['sha256'][spec] = '0' * 64
    review_path.write_text(json.dumps(review))
    build_path = bundle/'source-manifest.json'
    build = json.loads(build_path.read_text())
    build['sha256'][manifest_name] = hashlib.sha256(review_path.read_bytes()).hexdigest()
    build_path.write_text(json.dumps(build))
    try:
        verify(source, bundle)
    except ValueError as error:
        assert str(error) == 'Source review checksum differs from the build manifest: ' + spec
    else:
        raise AssertionError('Stale RPM spec in the review manifest was accepted')

print('Source manifest: real bundle, changed or linked input, unlisted file and stale review checksum: PASS')
