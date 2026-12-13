#!/usr/bin/env python3
"""Verify the prepared application files against the released source manifest."""
import argparse
import hashlib
from pathlib import Path

from prepare_source import payload
from source_utils import checked


def verify(root, kit):
    """Validate both the distributed source bundle and the prepared build tree.

    Upstream core files and dependency Git revisions are checked separately by
    the native build. Only AtlasFish-managed files belong in this manifest.
    """
    files = payload(kit)
    for name, expected in files.items():
        path = checked(root, name)
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError('Prepared source differs from the release: ' + name)
    return len(files)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    args = parser.parse_args()
    count = verify(args.source.resolve(strict=True), Path(__file__).resolve().parent)
    print('Verified ' + str(count) + ' managed source files.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        raise SystemExit('Source verification stopped: ' + str(error))
