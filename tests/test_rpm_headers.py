import io
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import audit_rpm_headers as audit


def header(rows):
    data = b''
    indexes = b''
    for tag, kind, value in rows:
        indexes += struct.pack('>IIII', tag, kind, len(data), 1 if kind == 6 else len(value))
        data += value + (b'\0' if kind == 6 else b'')
    return b'\x8e\xad\xe8\x01\0\0\0\0' + struct.pack('>II', len(rows), len(data)) + indexes + data


spec = Path(audit.__file__).parent/'source/atlasfish-dev/atlasfish.spec'
release = next(line.split(':', 1)[1].strip() for line in spec.read_text().splitlines() if line.startswith('Release:'))
fields = {1000:'atlasfish',1001:'1.0.10',1002:release,1007:'atlasfish-build',1011:'AtlasFish',
          1014:'Apache-2.0 AND CC-BY-3.0',1015:'AtlasFish contributors',
          1020:'https://github.com/newuser124531/atlasfish',1022:'aarch64'}


def fixture(values=fields, signature=None, extra=None):
    lead = b'\xed\xab\xee\xdb\x03\x00' + b'\0' * 90
    sig = header([(1004, 7, b'digest')]) if signature is None else header(signature)
    main = [(tag,6,value.encode()) for tag,value in values.items()]
    if extra:
        main += extra
    return lead + sig + b'\0' * ((-(len(lead)+len(sig))) % 8) + header(main) + b'payload'


assert audit.inspect(io.BytesIO(fixture()))['findings'] == []
# Test the production CLI used after rpmbuild, including its current revision.
with tempfile.TemporaryDirectory(prefix='atlasfish-header-test-') as temporary:
    rpm=Path(temporary)/'candidate.rpm'
    rpm.write_bytes(fixture())
    command=[sys.executable,str(Path(audit.__file__)),str(rpm),'--fail-hard']
    assert subprocess.run(command,capture_output=True).returncode == 0
    harbour = dict(fields)
    harbour[1000] = 'harbour-atlasfish'
    harbour[1014] += ' AND (BSD-2-Clause)'
    harbour.pop(1011)
    rpm.write_bytes(fixture(harbour))
    assert subprocess.run([*command, '--harbour'], capture_output=True).returncode == 0
    harbour[1011] = 'AtlasFish'
    rpm.write_bytes(fixture(harbour))
    result = subprocess.run([*command, '--harbour'], capture_output=True)
    assert result.returncode == 2
    assert audit.inspect(io.BytesIO(fixture(harbour)), app='harbour-atlasfish')['findings'] == [
        {'field':'vendor','checks':['unexpected-rpm-identity']}]
    previous=dict(fields)
    previous[1002]=str(int(release)-1)
    rpm.write_bytes(fixture(previous))
    result=subprocess.run(command,capture_output=True,text=True)
    assert result.returncode == 2 and 'unexpected-rpm-identity' in result.stdout
    assert audit.inspect(io.BytesIO(fixture(previous)))['findings'] == [
        {'field':'release','checks':['unexpected-rpm-identity']}]

wrong = dict(fields, **{})
wrong[1007] = 'fixture-person-host'
report = audit.inspect(io.BytesIO(fixture(wrong)))
assert report['findings'] == [{'field':'buildhost','checks':['unexpected-rpm-identity']}]
assert 'fixture-person-host' not in str(report)
report = audit.inspect(io.BytesIO(fixture(extra=[(1094,6,b'fixture-private-marker')])) , (b'fixture-private-marker',))
assert any('local-personal-marker' in f['checks'] for f in report['findings'])
report = audit.inspect(io.BytesIO(fixture(signature=[(268,7,b'opaque-signature')])))
assert any('unreviewed-signing-identity' in f['checks'] for f in report['findings'])
for bad in (b'', fixture()[:100], b'badmagic'+fixture()[8:]):
    try:
        audit.inspect(io.BytesIO(bad))
    except ValueError:
        pass
    else:
        raise AssertionError('Malformed RPM accepted')
print('RPM header identity, marker scanning, signing identity, malformed input and redacted reporting: PASS')
