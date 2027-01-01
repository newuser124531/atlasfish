"""HTTP source verification accepts released bytes and rejects changes and links."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

KIT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(KIT))
import sdk_identity as identity


def refused(function):
    try:
        function()
    except ValueError:
        return
    raise AssertionError('Unreviewed HTTP source was accepted')


with tempfile.TemporaryDirectory(prefix='atlasfish-http-identity-') as temporary:
    root = Path(temporary)
    def git(*arguments):
        return subprocess.check_output(['git', '-C', str(root), *arguments],
                                       stderr=subprocess.PIPE)
    git('init', '-q')
    git('config', 'user.name', 'Fixture')
    git('config', 'user.email', 'fixture@example.invalid')
    git('config', 'commit.gpgsign', 'false')
    for name in identity.TRANSPORTS:
        path = root/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b'original native-port transport\n')
    git('add', '.')
    git('commit', '-qm', 'fixture')
    identity.PIN = git('rev-parse', 'HEAD').decode().strip()
    for name in identity.TRANSPORTS:
        (root/name).write_bytes((KIT/'source'/name).read_bytes())
    result = identity.inspect_identity(root, KIT)
    assert len(result['transports']) == 2
    assert all(x['base_sha256'] == hashlib.sha256(b'original native-port transport\n').hexdigest()
               for x in result['transports'])
    path = root/identity.TRANSPORTS[0]
    released = path.read_bytes()
    path.write_bytes(released.replace(b'AtlasFish/1.0.10', b'AtlasFish/0.5.3'))
    refused(lambda: identity.inspect_identity(root, KIT))
    assert path.read_bytes() != released, 'Read-only check changed the source'
    path.unlink()
    path.symlink_to(KIT/'source'/identity.TRANSPORTS[0])
    refused(lambda: identity.inspect_identity(root, KIT))
    path.unlink()
    path.write_bytes(released)
    assert identity.inspect_identity(root, KIT) == result
    identity.PIN = '0'*40
    refused(lambda: identity.inspect_identity(root, KIT))

print('HTTP identity: released files, upstream provenance, modified bytes, links and unknown revision: PASS')
