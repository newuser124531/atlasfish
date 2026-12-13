#!/usr/bin/env python3
"""Check managed-source provenance, optionally against the exact upstream Git tree."""
import argparse
import collections
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess

from prepare_source import PIN, payload
from source_utils import checked

ROOT = Path(__file__).resolve().parent
REPORT = ROOT / 'docs/provenance.tsv'
MARKER = b'Modified by AtlasFish contributors (2026).'
FIELDS = ('path', 'status', 'upstream_path', 'upstream_blob', 'sha256')


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args], stderr=subprocess.PIPE)


def upstream_rows(repo, files):
    """Use committed blobs, never the upstream checkout's working files."""
    tree = {}
    by_blob = {}
    for record in git(repo, 'ls-tree', '-r', '-z', PIN).split(b'\0'):
        if not record:
            continue
        meta, raw = record.split(b'\t', 1)
        mode, kind, oid = meta.decode().split()
        if kind == 'blob':
            name = raw.decode()
            tree[name] = oid
            by_blob.setdefault(oid, name)
    rows = []
    for name, digest in sorted(files.items()):
        data = checked(ROOT / 'source', name).read_bytes()
        blob = hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest()
        origin = name if name in tree else by_blob.get(blob, '')
        oid = tree.get(origin, '')
        status = 'added' if not origin else ('unchanged' if blob == oid else 'modified')
        if origin:
            original = git(repo, 'cat-file', 'blob', oid)
            # Retain any explicit licence/copyright header lines, including on renames.
            for line in original.splitlines():
                if re.match(rb'^\s*(?://|/\*|\*|#|<!--)?\s*(?:Copyright\b|SPDX-License-Identifier:|Licensed under\b)', line, re.I):
                    if line not in data:
                        raise ValueError('Upstream legal notice missing: ' + name)
            if name == 'NOTICE' and original not in data:
                raise ValueError('Upstream NOTICE text differs')
        rows.append(dict(zip(FIELDS, (name, status, origin, oid, digest))))
    return rows


def encode(rows):
    output = io.StringIO(newline='')
    writer = csv.DictWriter(output, fieldnames=FIELDS, delimiter='\t', lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
    return output.getvalue()


def verify(rows, files):
    if len(rows) != len(files) or {r['path'] for r in rows} != set(files):
        raise ValueError('Provenance inventory differs from the source manifest')
    for row in rows:
        name, status = row['path'], row['status']
        if row['sha256'] != files[name]:
            raise ValueError('Stale provenance checksum: ' + name)
        if status not in ('added', 'unchanged', 'modified'):
            raise ValueError('Unknown provenance status: ' + name)
        if bool(row['upstream_path']) != (status != 'added') or bool(row['upstream_blob']) != (status != 'added'):
            raise ValueError('Missing or unexpected upstream origin: ' + name)
        if status == 'modified':
            data = checked(ROOT / 'source', name).read_bytes()
            if MARKER not in data[:1024] and not (name == 'NOTICE' and MARKER in data):
                raise ValueError('File-level modification notice missing: ' + name)
    return dict(sorted(collections.Counter(r['status'] for r in rows).items()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream', type=Path, help='Git repository containing the pinned native port')
    parser.add_argument('--write', action='store_true', help='Refresh the inventory after reviewing changes')
    args = parser.parse_args()
    if args.write and not args.upstream:
        parser.error('--write requires --upstream')
    files = payload(ROOT)
    if args.upstream:
        rows = upstream_rows(args.upstream, files)
    else:
        with REPORT.open(newline='') as source:
            rows = list(csv.DictReader(source, delimiter='\t'))
    counts = verify(rows, files)
    if args.write:
        REPORT.write_text(encode(rows))
    elif args.upstream and REPORT.read_text() != encode(rows):
        raise ValueError('Published provenance differs from pinned upstream')
    print('Managed source provenance:', json.dumps(counts, sort_keys=True))


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        raise SystemExit('Provenance check stopped: ' + str(error))
