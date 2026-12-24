#!/usr/bin/env python3
"""Freeze and restore only the Git objects behind AtlasFish's reviewed source pins."""
import argparse
import hashlib
from io import BytesIO
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile

import dependency_upgrade as dependency
from source_utils import checked

KIT = Path(__file__).resolve().parent
ARCHIVE = "comaps-sailfish-source.tar"
LOCK = "comaps-sailfish-source.sha256"
MAP_TOOL = "tools/osmctools"
MAP_TOOL_URL = "https://github.com/organicmaps/osmctools.git"
MAX_ASSET = 2 * 1024**3


def git(repo, *args, **kwargs):
    options = ["-c", "core.autocrlf=false", "-c", "core.fsmonitor=false"]
    environment = dict(os.environ, GIT_NO_REPLACE_OBJECTS="1")
    return subprocess.run(
        ["git", *dependency.OPTIONS, *options, "-C", str(repo), *args],
        env=environment, check=True, timeout=1800, **kwargs
    ).stdout


def read_git(repo, *args):
    return git(repo, *args, stdout=subprocess.PIPE)


def cache_checkout(root, name, revision, cache_miss):
    repo = checked(root, name) if name else root
    if not (repo / ".git").exists() and name == MAP_TOOL:
        repo = cache_miss / "osmctools"
        repo.mkdir(exist_ok=True)
        git(repo, "init", "-q")
        git(repo, "fetch", "--depth=1", "--no-tags", "--no-recurse-submodules",
            MAP_TOOL_URL, revision)
    if not (repo / ".git").exists():
        raise ValueError("Source cache is missing Git checkout " + (name or "."))
    actual = read_git(repo, "rev-parse", "--verify", revision + "^{commit}").decode().strip()
    if actual != revision:
        raise ValueError("Git object differs from the pin: " + (name or "."))
    return repo


def commit_ids(repo, name, current, prior):
    # Keep the ancestry which the native Expat security check verifies.
    commits = {current, prior}
    if name == "3party/expat":
        commits.update(read_git(repo, "rev-list", "--max-count=1000", current).decode().split())
    return sorted(commits - {None})


def pack_repository(repo, name, current, prior, pack):
    commits = commit_ids(repo, name, current, prior)
    objects = set(commits)
    shallow = []
    for commit in commits:
        raw = read_git(repo, "cat-file", "commit", commit).split(b"\n\n", 1)[0]
        parents = [line[7:].decode() for line in raw.splitlines() if line.startswith(b"parent ")]
        if any(parent not in commits for parent in parents):
            shallow.append(commit)
        objects.add(read_git(repo, "rev-parse", commit + "^{tree}").decode().strip())
        for record in read_git(repo, "ls-tree", "--full-tree", "-rtz", commit).split(b"\0"):
            if not record:
                continue
            mode, _, oid = record.split(b"\t", 1)[0].decode().split()
            if mode != "160000":
                objects.add(oid)
    with pack.open("wb") as output:
        git(repo, "pack-objects", "--stdout", "--delta-base-offset",
            input=("\n".join(sorted(objects)) + "\n").encode(), stdout=output)
    return shallow


def planned_revision(name, linked, plan):
    for row in plan["components"]:
        if name == row["path"]:
            if linked != row["old"]:
                raise ValueError("Gitlink differs from the dependency plan: " + name)
            return row["commit"], linked
    if name == dependency.NESTED_PARENT + "/" + dependency.NESTED_PATH:
        if linked != dependency.NESTED_NEW:
            raise ValueError("Unexpected FreeType dlg pin")
        return linked, dependency.NESTED_OLD
    return linked, None


def manifest_rows(root, plan, scratch, archive):
    rows = []

    def visit(name, linked):
        current, prior = planned_revision(name, linked, plan)
        repo = cache_checkout(root, name, current, scratch)
        if name == "3party/expat":
            dependency.security_history(repo, next(x for x in plan["components"] if x["path"] == name))
        pack = scratch / "repository.pack"
        shallow = pack_repository(repo, name, current, prior, pack)
        filename = "objects/{:04d}.pack".format(len(rows))
        rows.append({"path": name, "commit": current, "shallow": shallow,
                     "file": filename, "sha256": dependency.digest(pack)})
        info = tarfile.TarInfo(filename)
        info.size = pack.stat().st_size
        with pack.open("rb") as source:
            archive.addfile(info, source)
        pack.unlink()
        print(name or "CoMaps Sailfish", current, flush=True)
        for subpath, commit in sorted(dependency.gitlinks(repo, current).items()):
            visit(name + "/" + subpath if name else subpath, commit)

    visit("", dependency.PIN)
    return rows


def assert_bundle(path, checksum):
    if path.is_symlink() or checksum.is_symlink():
        raise ValueError("CoMaps bundle or checksum is a symlink")
    digest = checksum.read_text().strip().split()
    if (len(digest) != 2 or not re.fullmatch("[0-9a-f]{64}", digest[0])
            or digest[1] != ARCHIVE or path.stat().st_size >= MAX_ASSET
            or dependency.digest(path) != digest[0]):
        raise ValueError("CoMaps bundle checksum or size differs")


def read_manifest(archive):
    members = archive.getmembers()
    by_name = {member.name: member for member in members}
    if len(by_name) != len(members) or not all(member.isfile() for member in members):
        raise ValueError("Unexpected or duplicate CoMaps bundle member")
    meta = by_name["manifest.json"]
    if meta.size > 512 * 1024:
        raise ValueError("CoMaps bundle manifest is oversized")
    manifest = json.load(archive.extractfile(meta))
    if manifest["schema"] != 1 or manifest["upstream_commit"] != dependency.PIN:
        raise ValueError("Unexpected CoMaps bundle version or source pin")
    repos = {}
    expected = {"manifest.json"}
    for index, row in enumerate(manifest["repositories"]):
        name, member = row["path"], row["file"]
        if (name in repos or member != "objects/{:04d}.pack".format(index)
                or not re.fullmatch("[0-9a-f]{40}", row["commit"])
                or not re.fullmatch("[0-9a-f]{64}", row["sha256"])
                or not all(re.fullmatch("[0-9a-f]{40}", oid) for oid in row["shallow"])):
            raise ValueError("Invalid CoMaps repository record")
        repos[name] = row
        expected.add(member)
    if set(by_name) != expected:
        raise ValueError("Unlisted CoMaps bundle member")
    return repos


def restore_contents(path, root, plan):
    with tarfile.open(path, "r:") as archive:
        repos = read_manifest(archive)

        def visit(name, linked):
            current, _ = planned_revision(name, linked, plan)
            if name not in repos:
                raise ValueError("CoMaps bundle is missing " + (name or "."))
            row = repos.pop(name)
            if row["commit"] != current:
                raise ValueError("Unexpected bundled gitlink revision: " + name)
            repo = checked(root, name) if name else root
            repo.mkdir(parents=True, exist_ok=True)
            if any(repo.iterdir()):
                raise ValueError("Git checkout destination is not empty: " + name)
            git(repo, "init", "-q", "--template=")
            if row["shallow"]:
                (repo / ".git" / "shallow").write_text("\n".join(row["shallow"]) + "\n")
            # Validate each stored pack separately before interpreting it as Git objects.
            with tempfile.TemporaryFile(dir=root.parent) as pack:
                sha = hashlib.sha256()
                with archive.extractfile(row["file"]) as source:
                    for chunk in iter(lambda: source.read(1024 * 1024), b""):
                        sha.update(chunk)
                        pack.write(chunk)
                if sha.hexdigest() != row["sha256"]:
                    raise ValueError("Git pack checksum mismatch: " + name)
                pack.seek(0)
                git(repo, "index-pack", "--stdin", stdin=pack, stdout=subprocess.DEVNULL)
            git(repo, "fsck", "--full", "--strict", "--no-reflogs", "--no-dangling",
                current, stdout=subprocess.DEVNULL)
            git(repo, "checkout", "-q", "--detach", "--no-recurse-submodules", current)
            if dependency.head(repo) != current:
                raise ValueError("Restored Git revision differs: " + name)
            for subpath, oid in sorted(dependency.gitlinks(repo, current).items()):
                visit(name + "/" + subpath if name else subpath, oid)

        visit("", dependency.PIN)
        if repos:
            raise ValueError("CoMaps bundle contains unreferenced repositories")
        dependency.check_all(root, plan)


def restore_vendor(directory, root, plan):
    archive = directory / ARCHIVE
    assert_bundle(archive, directory / LOCK)
    restore_contents(archive, root, plan)


def make_bundle(root, output, plan):
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists():
        raise ValueError("Choose a fresh vendor directory for a new bundle")
    with tempfile.TemporaryDirectory(prefix=".comaps-", dir=output.parent) as name:
        staging = Path(name)
        completed = staging / "vendor"
        completed.mkdir()
        package = completed / ARCHIVE
        with tarfile.open(package, "w", encoding="utf-8") as archive:
            rows = manifest_rows(root, plan, staging, archive)
            data = json.dumps({"schema": 1, "upstream_commit": dependency.PIN,
                               "repositories": rows}, indent=2).encode() + b"\n"
            info = tarfile.TarInfo("manifest.json")
            info.size = len(data)
            archive.addfile(info, BytesIO(data))
        lock = completed / LOCK
        lock.write_text(dependency.digest(package) + "  " + ARCHIVE + "\n")
        assert_bundle(package, lock)
        # Exercise a clean restoration before making this bundle available to a build.
        restore_contents(package, staging / "restored", plan)
        completed.rename(output)
    print("Verified pinned source and {} submodule checkouts.".format(len(rows) - 1), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--developer", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    plan = dependency.load_plan(KIT / "source")
    if (output / ARCHIVE).exists() and (output / LOCK).exists():
        assert_bundle(output / ARCHIVE, output / LOCK)
        return
    caches = sorted(args.developer.glob("atlasfish-*/build/source"),
                    key=lambda p: p.parent.stat().st_mtime, reverse=True)
    for root in caches:
        if not (root / ".git").exists():
            continue
        try:
            if dependency.head(root) != dependency.PIN:
                continue
            print("Checking cached pinned source at " + str(root), flush=True)
            make_bundle(root, output, plan)
        except (ValueError, subprocess.CalledProcessError, OSError) as error:
            print("Source cache unavailable: " + str(error), file=sys.stderr)
            continue
        return
    print("Fetching the pinned sources once to create the release bundle.", flush=True)
    with tempfile.TemporaryDirectory(prefix="comaps-input-", dir=output.parent) as temporary:
        checkout = Path(temporary) / "source"
        subprocess.run([sys.executable, str(KIT / "prepare_source.py"), str(checkout),
                        "--fetch-upstream"], check=True)
        make_bundle(checkout, output, plan)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        raise SystemExit("CoMaps bundle preparation stopped: " + str(error)) from error
