import io
from pathlib import Path
import struct
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import audit_rpm_headers as audit


def header(rows):
    data = b''
    indexes = b''
    for tag, kind, value in rows:
        indexes += struct.pack('>IIII', tag, kind, len(data), 1 if kind == 6 else len(value))
        data += value + (b'\0' if kind == 6 else b'')
    return b'\x8e\xad\xe8\x01\0\0\0\0' + struct.pack('>II', len(rows), len(data)) + indexes + data


fields = {1000:'atlasfish',1001:'0.5.4',1002:'1',1007:'atlasfish-build',1011:'AtlasFish',
          1014:'Apache-2.0',1015:'AtlasFish contributors',
          1020:'https://github.com/newuser124531/atlasfish',1022:'aarch64'}


def fixture(values=fields, signature=None, extra=None):
    lead = b'\xed\xab\xee\xdb\x03\x00' + b'\0' * 90
    sig = header([(1004, 7, b'digest')]) if signature is None else header(signature)
    main = [(tag,6,value.encode()) for tag,value in values.items()]
    if extra:
        main += extra
    return lead + sig + b'\0' * ((-(len(lead)+len(sig))) % 8) + header(main) + b'payload'


assert audit.inspect(io.BytesIO(fixture()))['findings'] == []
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
