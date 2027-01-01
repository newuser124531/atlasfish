"""Exercise the archive and clean restoration of a pinned root and nested gitlinks."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import vendor_comaps as vendor
import release_vendor


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args]).decode().strip()


def init(repo):
    repo.mkdir(parents=True)
    git(repo, "init", "-q")
    git(repo, "config", "user.name", "Test")
    git(repo, "config", "user.email", "fixture@example.invalid")


def commit(repo, message):
    git(repo, "commit", "-qm", message)
    return git(repo, "rev-parse", "HEAD")


def gitlink(repo, name, commit_id):
    git(repo, "config", "-f", ".gitmodules", "submodule." + name + ".path", name)
    git(repo, "config", "-f", ".gitmodules", "submodule." + name + ".url", "https://example.invalid/source.git")
    git(repo, "add", ".gitmodules")
    git(repo, "update-index", "--add", "--cacheinfo", "160000," + commit_id + "," + name)


with tempfile.TemporaryDirectory(prefix="atlasfish-vendor-") as folder:
    scratch = Path(folder)
    root = scratch / "root"
    lib = root / "deps/lib"
    submodule = lib / "nested/child"
    init(root)
    init(lib)
    init(submodule)
    (submodule / "COPYING").write_text("License example\n")
    git(submodule, "add", "COPYING")
    subcommit = commit(submodule, "Child")
    (lib / "code").write_text("Old\n")
    git(lib, "add", "code")
    gitlink(lib, "nested/child", subcommit)
    old = commit(lib, "Old")
    (lib / "code").write_text("New\n")
    git(lib, "add", "code")
    current = commit(lib, "Reviewed update")
    executable = root / "build.sh"
    executable.write_text("#!/bin/sh\n")
    executable.chmod(0o755)
    (root / "alias").symlink_to("build.sh")
    git(root, "add", "build.sh", "alias")
    gitlink(root, "deps/lib", old)
    root_commit = commit(root, "CoMaps")
    (root / "untracked-private").write_text("not part of the pinned Git tree")

    vendor.dependency.PIN = root_commit
    plan = {"components": [{"path": "deps/lib", "old": old, "commit": current}]}
    vendor.dependency.check_all = lambda *_: None
    vendor.make_bundle(root, scratch / "vendor", plan)
    restored = scratch / "restored"
    vendor.restore_vendor(scratch / "vendor", restored, plan)
    assert git(restored, "rev-parse", "HEAD") == root_commit
    assert git(restored / "deps/lib", "rev-parse", "HEAD") == current
    assert git(restored / "deps/lib", "show", old + ":code") == "Old"
    assert git(restored / "deps/lib/nested/child", "rev-parse", "HEAD") == subcommit
    assert (restored / "build.sh").stat().st_mode & 0o111
    assert (restored / "alias").is_symlink()
    assert not (restored / "untracked-private").exists()
    assert not git(restored, "remote")

    (scratch / "release-payload.json").write_text('{"sha256":{}}')
    release_vendor.record(scratch)
    output = scratch / "source.zip"
    with zipfile.ZipFile(output, "w") as z:
        z.write(scratch / "vendor" / vendor.LOCK, "atlasfish-1.0.10/vendor/" + vendor.LOCK)
    release_vendor.append(scratch, output)
    with zipfile.ZipFile(output) as z:
        asset = z.read("atlasfish-1.0.10/vendor/" + vendor.ARCHIVE)
        assert hashlib.sha256(asset).hexdigest() == (scratch / "vendor" / vendor.LOCK).read_text().split()[0]
    try:
        vendor.restore_vendor(scratch / "vendor", restored, plan)
    except ValueError as error:
        assert "not empty" in str(error)
    else:
        raise AssertionError("Restore should refuse an occupied checkout")
    with (scratch / "vendor" / vendor.ARCHIVE).open("ab") as source:
        source.write(b"corruption")
    try:
        vendor.restore_vendor(scratch / "vendor", scratch / "bad", plan)
    except ValueError as error:
        assert "checksum" in str(error)
    else:
        raise AssertionError("Restore should refuse a corrupt archive")

print("Vendored root, updated and original gitlinks, nested source, mode and symlink, ZIP bytes, and refusal checks passed.")
