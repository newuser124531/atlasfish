#!/usr/bin/env python3
"""Reproduce a private-umask CMake install and audit the repaired package bytes."""
import hashlib
import io
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile

KIT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(KIT))
import audit_payload
import package_permissions


def contents(root):
    """Fingerprint file bytes and link targets independently of permission changes."""
    return {p.relative_to(root).as_posix():
            ('link', os.readlink(p)) if p.is_symlink()
            else ('file', hashlib.sha256(p.read_bytes()).hexdigest())
            for p in root.rglob('*') if p.is_symlink() or p.is_file()}


def cpio_entry(name, data, mode):
    raw_name = name.encode()+b'\0'
    fields = (1, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(raw_name), 0)
    head = b'070701'+b''.join(('%08x' % n).encode() for n in fields)+raw_name
    return head+b'\0'*((-len(head)) % 4)+data+b'\0'*((-len(data)) % 4)


def inspect(stage):
    chunks = []
    for path in sorted(stage.rglob('*')):
        name = path.relative_to(stage).as_posix()
        if not audit_payload.allowed(name):
            continue
        mode = path.lstat().st_mode
        if path.is_symlink():
            data = os.readlink(path).encode()
        else:
            data = path.read_bytes() if path.is_file() else b''
        chunks.append(cpio_entry(name, data, mode))
    chunks.append(cpio_entry('TRAILER!!!', b'', stat.S_IFREG|0o644))
    return audit_payload.inspect(io.BytesIO(b''.join(chunks)))


with tempfile.TemporaryDirectory(prefix='atlasfish-permissions-') as tmp:
    work = Path(tmp)
    stage = work/'stage'
    stage.mkdir(mode=0o700)
    resource = work/'resource.txt'
    resource.write_text('original resource\n')
    resource.chmod(0o644)
    executable = work/'executable'
    executable.write_text('#!/bin/sh\nexit 0\n')
    executable.chmod(0o755)
    install = work/'install.cmake'
    install.write_text('''file(INSTALL DESTINATION "/usr/share/atlasfish/data/strings" TYPE FILE FILES "${RESOURCE}")
file(INSTALL DESTINATION "/usr/share/atlasfish/icons/branding" TYPE FILE FILES "${RESOURCE}")
file(INSTALL DESTINATION "/usr/share/atlasfish/lib" TYPE FILE FILES "${RESOURCE}")
file(INSTALL DESTINATION "/usr/share/atlasfish/voice" TYPE FILE RENAME catalogue.json FILES "${RESOURCE}")
file(INSTALL DESTINATION "/usr/bin" TYPE PROGRAM RENAME atlasfish FILES "${EXECUTABLE}")
file(INSTALL DESTINATION "/usr/share/applications" TYPE FILE RENAME atlasfish.desktop FILES "${RESOURCE}")
''')
    # The production build uses umask 077 for evidence and CMake staging.
    env = dict(os.environ, DESTDIR=str(stage))
    old_mask = os.umask(0o077)
    try:
        subprocess.run(['cmake', '-DRESOURCE='+str(resource), '-DEXECUTABLE='+str(executable),
                        '-P', str(install)], env=env, check=True, stdout=subprocess.DEVNULL)
        notices = stage/'usr/share/atlasfish/licences'
        notices.mkdir()
        for name in ('LICENSE', 'NOTICE'):
            (notices/name).write_bytes(b'exact original notice\n')
    finally:
        os.umask(old_mask)
    before = inspect(stage)
    findings = {f['file']: f['checks'] for f in before['findings']}
    for directory in ('', '/data', '/data/strings', '/icons/branding', '/lib', '/licences', '/voice'):
        assert 'unreadable-directory' in findings['usr/share/atlasfish'+directory], findings
    for name in ('LICENSE', 'NOTICE'):
        assert 'unreadable-public-file' in findings['usr/share/atlasfish/licences/'+name]
    original = contents(stage)
    executable_mode = (stage/'usr/bin/atlasfish').stat().st_mode
    resource_mode = (stage/'usr/share/atlasfish/data/strings/resource.txt').stat().st_mode
    outside = work/'outside'
    outside.mkdir(mode=0o700)
    (stage/'usr/share/atlasfish/external').symlink_to(outside, target_is_directory=True)
    package_permissions.prepare(stage)
    assert stat.S_IMODE(outside.stat().st_mode) == 0o700, 'Directory link was followed'
    (stage/'usr/share/atlasfish/external').unlink()
    assert contents(stage) == original, 'Payload bytes or link targets changed'
    assert (stage/'usr/bin/atlasfish').stat().st_mode == executable_mode
    assert (stage/'usr/share/atlasfish/data/strings/resource.txt').stat().st_mode == resource_mode
    assert stat.S_IMODE(stage.stat().st_mode) == 0o700, 'Private stage container became public'
    assert not inspect(stage)['findings']
    package_permissions.prepare(stage)
    assert contents(stage) == original and not inspect(stage)['findings']
    # Refuse a notice-directory link before touching the outside directory.
    saved = stage/'usr/share/atlasfish/licences-original'
    notices.rename(saved)
    notices.symlink_to(saved, target_is_directory=True)
    try:
        package_permissions.prepare(stage)
    except ValueError:
        pass
    else:
        raise AssertionError('Linked notice parent accepted')
    notices.unlink()
    saved.rename(notices)

print('Package permissions: private-umask failure, exact file bytes, executable modes, '
      'repeat repair and link isolation: PASS')
