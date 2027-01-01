#!/usr/bin/env python3
"""Collect local-only evidence from the real checkout, never from a user's phone.
The export is a review snapshot of managed source and HTTP patches, not a clean-build kit.
"""
import argparse, hashlib, json, os, pathlib, re, stat, subprocess, tarfile, gzip, io
from privacy_audit import scan_stream
PIN='cf7624006685c2c9bd6c94937939e7267a477c10'
HTTP=['libs/platform/http_client_libcurl.cpp','libs/platform/http_thread_qt.cpp']
MAX_SCAN=64*1024*1024

def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*args],stderr=subprocess.DEVNULL)

def safe(root,name):
    rel=pathlib.PurePosixPath(name)
    if rel.is_absolute() or '..' in rel.parts or not rel.parts:raise ValueError('Unsafe source path')
    p=root
    for part in rel.parts:
        p=p/part
        if p.is_symlink():raise ValueError('Source path contains symlink')
    return p

def index(root):
    result=[]
    for record in git(root,'ls-tree','-r','-z','HEAD').split(b'\0'):
        if not record:continue
        meta,raw=record.split(b'\t',1);mode,kind,oid=meta.decode().split()
        if kind not in ('blob','commit'):raise ValueError('Unexpected Git tree entry')
        name=raw.decode('utf-8','strict');result.append((mode,oid,name))
    return result

def inventory(root,markers,overrides=None):
    overrides=overrides or {}
    repos=[];findings=[];skipped=[];count=0;total=0;visits=set();licences=[]
    def visit(repo,rel,expected):
        nonlocal count,total
        if rel in visits:raise ValueError('Duplicate submodule')
        visits.add(rel)
        head=git(repo,'rev-parse','HEAD').decode().strip()
        modified=[x.decode('utf-8','strict') for x in git(repo,'diff','--name-only','--no-renames','-z','HEAD','--').split(b'\0') if x]
        extras=[x.decode('utf-8','strict') for x in git(repo,'ls-files','--others','--exclude-standard','-z').split(b'\0') if x]
        repos.append({'path':rel or '.','expected_commit':expected,'actual_commit':head,'pin_matches':head==expected,'modified_tracked':modified,'untracked_nonignored':extras})
        for mode,oid,name in index(repo):
            label=(rel+'/' if rel else '')+name
            try:p=safe(repo,name)
            except ValueError:
                skipped.append({'path':label,'reason':'symlink path'});continue
            if mode=='160000':
                if not (p/'.git').exists():
                    repos.append({'path':label,'expected_commit':oid,'actual_commit':None,'pin_matches':False,'status':'not checked out'});continue
                if label in overrides:
                    if oid!=overrides[label]['old']:raise ValueError('Unexpected original gitlink: '+label)
                    i=len(repos);visit(p,label,overrides[label]['commit']);repos[i]['upstream_expected_commit']=oid
                else:visit(p,label,oid)
                continue
            if not p.is_file() or not stat.S_ISREG(p.lstat().st_mode):skipped.append({'path':label,'reason':'missing or nonregular'});continue
            size=p.stat().st_size
            if size>MAX_SCAN:skipped.append({'path':label,'reason':'over scan limit','size':size});continue
            with p.open('rb') as f:hits=scan_stream(f,markers=markers)
            if markers and any(m in label.encode().lower() for m in markers):hits.add('local-personal-marker')
            if hits:findings.append({'file':label,'checks':sorted(hits)})
            count+=1;total+=size
            if re.match(r'(?i)^(licen[cs]e|copying|notice|copyright)([._-].*)?$',p.name):licences.append({'path':label,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()})
    visit(root,'',PIN)
    return {'repositories':repos,'tracked_files_scanned':count,'tracked_bytes_scanned':total,'findings':findings,'skipped':skipped,'licence_candidates':licences,'limitations':'Tracked checkout files only, including checked-out submodules. Untracked paths inventoried, not scanned here. Symlinks and files over 64 MiB skipped. Findings in inherited source may be test fixtures. Licence candidates are evidence, not a licence conclusion.'}

def export(root,out,manifest,identity,lock,markers):
    managed=json.loads(manifest.read_text()); hashes=dict(managed['sha256']); ir=json.loads(identity.read_text())
    if {x['path'] for x in ir['transports']}!=set(HTTP) or ir['app_version']!='1.0.10':raise ValueError('HTTP identity mismatch')
    for x in ir['transports']:hashes[x['path']]=x['atlasfish_sha256']
    files={}
    for name,wanted in hashes.items():
        p=safe(root,name);data=p.read_bytes()
        if hashlib.sha256(data).hexdigest()!=wanted:raise ValueError('Review source differs from manifest: '+name)
        files['source/'+name]=data
    for name in ('LICENSE','NOTICE'):files['source/'+name]=safe(root,name).read_bytes()
    files['integration.json']=manifest.read_bytes();files['http-identity.json']=identity.read_bytes();files['voice-assets.lock.json']=lock.read_bytes()
    files['README.txt']=b'AtlasFish 1.0.10 managed-source review snapshot. Local review only. Not a full checkout or a standalone clean-build kit. Upstream pin and file checksums in integration.json. No Git history, personal settings, SDK, compiled binaries or build logs are intentionally exported.\n'
    report=[]
    for name,data in sorted(files.items()):
        hits=scan_stream(io.BytesIO(data),markers=markers)
        if markers and any(m in name.encode().lower() for m in markers):hits.add('local-personal-marker')
        if hits:report.append({'file':name,'checks':sorted(hits)})
    from privacy_audit import HARD
    if any(set(x['checks'])&HARD for x in report):raise ValueError('Managed review export contains a high-confidence privacy finding')
    files['SHA256SUMS']=(''.join(hashlib.sha256(b).hexdigest()+'  '+n+'\n' for n,b in sorted(files.items()))).encode()
    with out.open('wb') as raw, gzip.GzipFile(filename='',fileobj=raw,mode='wb',mtime=0) as z, tarfile.open(fileobj=z,mode='w|') as t:
        for name,data in sorted(files.items()):
            ti=tarfile.TarInfo(name);ti.size=len(data);ti.mode=0o644;ti.mtime=0;ti.uid=ti.gid=0;ti.uname=ti.gname='';t.addfile(ti,io.BytesIO(data))
    return {'files_exported':len(files),'findings':report,'archive_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'limitations':'Managed files only, not complete public source or standalone build. Local review before publication required.'}

def main():
    p=argparse.ArgumentParser();p.add_argument('root',type=pathlib.Path);p.add_argument('out',type=pathlib.Path);p.add_argument('--identity',type=pathlib.Path,required=True);p.add_argument('--voice-lock',type=pathlib.Path,required=True);p.add_argument('--markers-file',type=pathlib.Path,required=True);a=p.parse_args()
    root=a.root.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True);markers=tuple(x.strip().lower() for x in a.markers_file.read_bytes().splitlines() if 4<=len(x.strip())<=2048)
    if git(root,'rev-parse','HEAD').decode().strip()!=PIN:raise ValueError('Unknown root pin')
    from dependency_upgrade import load_plan
    plan=load_plan(root); overrides={x['path']:x for x in plan['components']}
    r=inventory(root,markers,overrides)
    for entry in r['repositories']:
        if entry['path'] in plan['intentional_exclusions'] and entry.get('status')=='not checked out':entry['status']='intentional-exclusion'
    mismatches=[x['path'] for x in r['repositories'] if not x['pin_matches'] and x.get('status')!='intentional-exclusion']
    if mismatches:raise ValueError('Unexpected dependency pin mismatch: '+', '.join(mismatches))
    (out/'source-inventory.json').write_text(json.dumps(r,indent=2)+'\n')
    e=export(root,out/'atlasfish-managed-source-review.tar.gz',root/'comapsfish-dev/integration.json',a.identity,a.voice_lock,markers)
    (out/'source-export-review.json').write_text(json.dumps(e,indent=2)+'\n')
    print('Source evidence:',r['tracked_files_scanned'],'tracked files scanned;',len(r['repositories']),'repository entries;',len(r['skipped']),'skipped. Review inherited-source findings locally.')
if __name__=='__main__':main()
