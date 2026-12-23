#!/usr/bin/env python3
"""Inspect the final RPM's cpio stream without extracting or executing any content."""
import argparse, hashlib, json, os, pathlib, posixpath, re, stat, subprocess, sys
from privacy_audit import scan_stream, HARD
MAX_FILE=2*1024**3
MAX_TOTAL=8*1024**3
MAX_ENTRIES=200000
ARCHIVE_SUFFIXES=('.zip','.kmz','.tar','.tgz','.gz','.bz2','.xz','.7z','.zst','.rpm','.apk','.deb','.jar')

def exact(stream,n):
    b=stream.read(n)
    if len(b)!=n: raise ValueError('Truncated cpio stream')
    return b

def allowed(name, app='atlasfish'):
    data = f'usr/share/{app}'
    shared = {f'usr/bin/{app}', f'usr/share/applications/{app}.desktop', data}
    if app == 'atlasfish':
        shared.update({'usr/bin/atlasfish-neural-tts', 'usr/bin/atlasfish-voice-player',
                       'usr/bin/atlasfish-voice-install', 'etc/sailjail/permissions/atlasfish.profile'})
    return (name in shared or name.startswith(data + '/') or
            re.fullmatch(rf'usr/share/icons/hicolor/(86|108|128|172)x(86|108|128|172)/apps/{app}\.png', name) is not None)

def path_name(raw):
    if not raw.endswith(b'\0') or b'\0' in raw[:-1]:raise ValueError('Malformed cpio name')
    name=raw[:-1].decode('utf-8','strict')
    if name.startswith('./'):name=name[2:]
    if not name or '\\' in name or any(c in ('','..','.') for c in name.split('/')) or any(ord(c)<32 for c in name):raise ValueError('Unsafe cpio path')
    return name

def inspect(stream,markers=(),app='atlasfish'):
    data = f'usr/share/{app}'
    catalogue = f'{data}/voice/catalogue.json'
    required = {catalogue, f'usr/bin/{app}', f'usr/share/applications/{app}.desktop'}
    if app == 'harbour-atlasfish':
        required.update(f'{data}/libexec/atlasfish-{helper}' for helper in ('neural-tts', 'voice-player', 'voice-install'))
        required.update(f'{data}/lib/{library}' for library in ('libarchive.so.13', 'libresourceqt5.so.1'))
    entries={};findings=[];archives=[];total=0
    while True:
        header=exact(stream,110)
        if header[:6] not in (b'070701',b'070702'):raise ValueError('Unsupported cpio format')
        fields=[int(header[i:i+8],16) for i in range(6,110,8)]
        _,mode,uid,gid,links,_,size,_,_,_,_,namesize,_=fields
        if namesize<2 or namesize>4096 or size>MAX_FILE:raise ValueError('Invalid cpio size')
        name=path_name(exact(stream,namesize));exact(stream,(-(110+namesize))%4)
        if name=='TRAILER!!!':
            if size:raise ValueError('Invalid trailer')
            break
        total+=size
        if total>MAX_TOTAL or len(entries)>=MAX_ENTRIES or name in entries:raise ValueError('Duplicate or oversized payload')
        if not allowed(name,app):raise ValueError('Unexpected installed path')
        kind=stat.S_IFMT(mode);entries[name]=kind
        hits=set()
        if markers and any(m in name.encode().lower() for m in markers):hits.add('local-personal-marker')
        if mode & 0o7000 or (kind!=stat.S_IFLNK and mode & 0o022):hits.add('unsafe-permissions')
        if kind==stat.S_IFREG:
            if links!=1: hits.add('unexpected-hardlink')
            if not mode & 0o004: hits.add('unreadable-public-file')
            if name in required and size==0:hits.add('empty-required-file')
            if name==catalogue and stat.S_IMODE(mode)!=0o644:hits.add('wrong-catalogue-mode')
            if name.endswith(ARCHIVE_SUFFIXES):archives.append(name)
            hits.update(scan_stream(stream,size,markers))
        elif kind==stat.S_IFDIR:
            if size or (mode & 0o005)!=0o005:hits.add('unreadable-directory')
            scan_stream(stream,size,markers)
        elif kind==stat.S_IFLNK:
            if size>4096:raise ValueError('Oversized link')
            target=exact(stream,size).decode('utf-8','strict')
            dest=posixpath.normpath(posixpath.join(posixpath.dirname(name),target))
            if target.startswith('/') or not allowed(dest,app) or dest==name or '\\' in target or any(ord(c)<32 for c in target):hits.add('unsafe-symlink')
            if markers and any(m in target.encode().lower() for m in markers):hits.add('local-personal-marker')
        else:raise ValueError('Special files are not permitted in the package')
        exact(stream,(-size)%4)
        if hits:findings.append({'file':name,'checks':sorted(hits)})
    # No symlink may be an ancestor of another packaged path.
    for name in entries:
        if any(entries.get(p.as_posix())==stat.S_IFLNK for p in pathlib.PurePosixPath(name).parents):raise ValueError('Symlink ancestor')
    if any(entries.get(n)!=stat.S_IFREG for n in required):raise ValueError('Missing required files')
    # CPIO may pad the stream after its trailer; reject unrelated trailing content.
    while True:
        b=stream.read(65536)
        if not b:break
        if any(b):raise ValueError('Nonzero trailing payload')
    return {'entries_scanned':len(entries),'payload_bytes_scanned':total,'findings':findings,'nested_archives_needing_review':archives}

BLOCK=HARD|{'unsafe-permissions','unreadable-public-file','unreadable-directory','wrong-catalogue-mode','unsafe-symlink','unexpected-hardlink','empty-required-file'}

def filehash(p):
    h=hashlib.sha256()
    with open(p,'rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
    return h.hexdigest()

def main():
    p=argparse.ArgumentParser();p.add_argument('rpm');p.add_argument('--markers-file',type=pathlib.Path);p.add_argument('--harbour',action='store_true');p.add_argument('--fail-hard',action='store_true');a=p.parse_args()
    markers=tuple(x.strip().lower() for x in a.markers_file.read_bytes().splitlines() if 4<=len(x.strip())<=2048) if a.markers_file else ()
    digest=filehash(a.rpm)
    child=subprocess.Popen(['rpm2cpio',a.rpm],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
    try:
        r=inspect(child.stdout,markers,'harbour-atlasfish' if a.harbour else 'atlasfish')
        if child.wait(timeout=30)!=0:raise ValueError('RPM decompression failed')
    finally:
        if child.poll() is None:child.kill();child.wait()
    if digest!=filehash(a.rpm):raise ValueError('RPM changed during audit')
    r.update({'schema':1,'rpm_sha256':digest,'local_marker_count':len(markers),'limitations':'Decompressed RPM file bytes and cpio metadata only; nested archives, RPM header/signature and runtime behavior require separate review.'})
    print(json.dumps(r,indent=2))
    return 2 if a.fail_hard and any(BLOCK.intersection(x['checks']) for x in r['findings']) else 0
if __name__=='__main__':
    try:sys.exit(main())
    except (OSError,ValueError,subprocess.SubprocessError,UnicodeError):
        print('Final payload audit refused or could not complete; inspect locally.',file=sys.stderr);sys.exit(1)
