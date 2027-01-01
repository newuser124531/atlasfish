#!/usr/bin/env python3
"""Record the bundled source checksum and embed the exact bundle in a release ZIP."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import zipfile

from vendor_comaps import ARCHIVE, LOCK, MAX_ASSET, assert_bundle


def record(kit):
    archive = kit / "vendor" / ARCHIVE
    lock = kit / "vendor" / LOCK
    assert_bundle(archive, lock)
    payload = kit / "release-payload.json"
    data = json.loads(payload.read_text())
    name = "vendor/" + LOCK
    digest = hashlib.sha256(lock.read_bytes()).hexdigest()
    previous = data["sha256"].setdefault(name, digest)
    if previous != digest:
        raise ValueError("Source lock changed since the release workspace was prepared")
    payload.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")


def append(kit, target):
    archive = kit / "vendor" / ARCHIVE
    lock = kit / "vendor" / LOCK
    assert_bundle(archive, lock)
    if archive.stat().st_size + target.stat().st_size + 4096 >= MAX_ASSET:
        raise ValueError("The source ZIP exceeds the GitHub release asset limit")
    with zipfile.ZipFile(target, "a") as output:
        prefix = "atlasfish-1.0.10/vendor/"
        if output.read(prefix + LOCK) != lock.read_bytes():
            raise ValueError("Tagged CoMaps source lock differs from the build input")
        info = zipfile.ZipInfo(prefix + ARCHIVE)
        info.external_attr = 0o100644 << 16
        with archive.open("rb") as src, output.open(info, "w", force_zip64=True) as dst:
            shutil.copyfileobj(src, dst, 1024 * 1024)
    with zipfile.ZipFile(target) as output:
        if output.testzip() is not None:
            raise ValueError("Corrupt file in completed source ZIP")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kit", type=Path)
    parser.add_argument("--append-to", type=Path)
    args = parser.parse_args()
    if args.append_to:
        append(args.kit, args.append_to)
    else:
        record(args.kit)


if __name__ == "__main__":
    main()
