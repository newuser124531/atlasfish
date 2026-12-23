#!/usr/bin/env python3
"""Set installed directory and notice modes without changing payload bytes."""
import argparse
import os
from pathlib import Path
import stat


def prepare(stage, app="atlasfish"):
    if stage.is_symlink() or not stage.is_dir():
        raise ValueError('Expected a real package staging directory')
    directories = []
    for current, names, _ in os.walk(stage, followlinks=False):
        for name in names:
            path = Path(current) / name
            if path.is_symlink():
                continue  # The final payload audit checks installed links.
            if not stat.S_ISDIR(path.lstat().st_mode):
                raise ValueError('Unexpected staged directory type')
            directories.append(path)
    notices = [stage/'usr/share'/app/'licences'/name for name in ('LICENSE', 'NOTICE')]
    for path in notices:
        parent = path.parent
        while parent != stage:
            if parent.is_symlink():
                raise ValueError('Linked package notice directory')
            parent = parent.parent
        if path.is_symlink() or not path.is_file():
            raise ValueError('Missing regular package notice')
    for path in directories:
        path.chmod(0o755)
    for path in notices:
        path.chmod(0o644)
    return len(directories)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('--harbour', action='store_true')
    args = parser.parse_args()
    count = prepare(args.stage, 'harbour-atlasfish' if args.harbour else 'atlasfish')
    print('Installed permissions: %d directories at 0755; original notices at 0644.' % count)


if __name__ == '__main__':
    main()
