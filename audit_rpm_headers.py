#!/usr/bin/env python3
"""Read RPM lead/signature/main headers without extracting or executing the package."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import struct
from privacy_audit import scan_stream, HARD

FIELDS = {1000:'name',1001:'version',1002:'release',1007:'buildhost',
          1011:'vendor',1014:'license',1015:'packager',1020:'url',1022:'arch'}
SIGNATURES = {1002,1005,267,268}  # PGP, GPG, DSA and RSA signature records.


def exact(stream, count):
    data = stream.read(count)
    if len(data) != count:
        raise ValueError('Truncated RPM header')
    return data


def header(stream):
    prefix = exact(stream, 16)
    if prefix[:8] != b'\x8e\xad\xe8\x01\0\0\0\0':
        raise ValueError('Unsupported RPM header format')
    count, size = struct.unpack('>II', prefix[8:])
    if count > 100000 or size > 64 * 1024 * 1024:
        raise ValueError('Oversized RPM header')
    indexes = exact(stream, count * 16)
    data = exact(stream, size)
    rows = {}
    for pos in range(0, len(indexes), 16):
        tag, kind, offset, items = struct.unpack('>IIII', indexes[pos:pos+16])
        if tag in rows or offset >= len(data) or kind > 9 or items > 64 * 1024 * 1024:
            raise ValueError('Invalid or duplicate RPM header entry')
        widths = {1:1,2:1,3:2,4:4,5:8,7:1}
        if kind in widths and offset + items * widths[kind] > len(data):
            raise ValueError('RPM header entry extends beyond its data')
        rows[tag] = (kind, offset, items)
    return rows, data, prefix + indexes + data


def inspect(stream, markers=(), version='1.0.10', release='1', app='atlasfish'):
    lead = exact(stream, 96)
    if lead[:6] != b'\xed\xab\xee\xdb\x03\x00':
        raise ValueError('Unsupported RPM lead')
    signatures, _, signature_bytes = header(stream)
    padding = exact(stream, (-stream.tell()) % 8)
    if any(padding):
        raise ValueError('Nonzero RPM header padding')
    rows, data, main_bytes = header(stream)
    fields = {}
    for tag, name in FIELDS.items():
        if name == 'vendor' and app == 'harbour-atlasfish' and tag not in rows:
            fields[name] = None
            continue
        if tag not in rows or rows[tag][0] != 6 or rows[tag][2] != 1:
            raise ValueError('Missing or malformed RPM identity field: ' + name)
        offset = rows[tag][1]
        end = data.find(b'\0', offset)
        if end < 0:
            raise ValueError('Unterminated RPM identity field')
        fields[name] = data[offset:end].decode('utf-8', 'strict')
    expected = {'name':app,'version':version,'release':release,'arch':'aarch64',
                'buildhost':'atlasfish-build','vendor':None if app == 'harbour-atlasfish' else 'AtlasFish',
                'packager':'AtlasFish contributors',
                'license':'Apache-2.0 AND CC-BY-3.0','url':'https://github.com/newuser124531/atlasfish'}
    findings = []
    for name, wanted in expected.items():
        if name == 'license' and app == 'harbour-atlasfish':
            if fields[name].startswith(wanted + ' AND '):
                continue
        if fields[name] != wanted:
            findings.append({'field':name,'checks':['unexpected-rpm-identity']})
    if any(tag in SIGNATURES and entry[2] for tag, entry in signatures.items()):
        findings.append({'field':'signature','checks':['unreviewed-signing-identity']})
    raw = lead + signature_bytes + padding + main_bytes
    hits = scan_stream(io.BytesIO(raw), len(raw), markers)
    if hits:
        findings.append({'field':'headers','checks':sorted(hits)})
    # Report the expected non-personal identity, never copy unexpected field values into output.
    return {'schema':1,'application_version':version,'header_bytes_scanned':len(raw),
            'expected_identity':expected,'findings':findings,
            'limitations':'RPM identity and raw header/signature privacy checks. Does not authenticate an unsigned package or inspect payload bytes.'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rpm', type=Path)
    parser.add_argument('--markers-file', type=Path)
    parser.add_argument('--harbour', action='store_true')
    parser.add_argument('--fail-hard', action='store_true')
    args = parser.parse_args()
    markers = tuple(x.strip().lower() for x in args.markers_file.read_bytes().splitlines()
                    if 4 <= len(x.strip()) <= 2048) if args.markers_file else ()
    digest = hashlib.sha256()
    with args.rpm.open('rb') as stream:
        for block in iter(lambda:stream.read(1048576), b''):
            digest.update(block)
        stream.seek(0)
        result = inspect(stream, markers, app='harbour-atlasfish' if args.harbour else 'atlasfish')
    result['rpm_sha256'] = digest.hexdigest()
    print(json.dumps(result, indent=2))
    return 2 if args.fail_hard and any(set(f['checks']) &
        (HARD | {'unexpected-rpm-identity','unreviewed-signing-identity'}) for f in result['findings']) else 0


if __name__ == '__main__':
    raise SystemExit(main())
