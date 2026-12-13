#!/usr/bin/env python3
"""Local, non-uploading, redacted privacy checks. A heuristic, not proof of absence.
Scans managed source files, installed payloads, or all reachable Git object contents.
Never print matched bytes, access tokens, author emails or local personal markers.
"""
import argparse, json, os, pathlib, re, subprocess, sys

PATTERNS = {
 'github-token': rb'(?<![A-Za-z0-9])(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{50,})',
 'private-key': rb'-----BEGIN (?:RSA |EC |DSA |OPENSSH |ENCRYPTED )?PRIVATE KEY-----',
 'bearer-token-literal': rb'(?i)Authorization:[ \t]*Bearer[ \t]+[A-Za-z0-9._~+/=-]{24,}',
 'jwt-literal': rb'(?<![A-Za-z0-9])eyJ[A-Za-z0-9_-]{12,}\.[A-Za-z0-9_-]{12,}\.[A-Za-z0-9_-]{20,}',
 'host-home-path': rb'/Users/[A-Za-z0-9_.-]{2,}/',
 'private-ip-literal': rb'(?<![0-9])192\.168\.[0-9]{1,3}\.[0-9]{1,3}(?![0-9])',
 'literal-credential-assignment': rb'(?i)(?:api[_-]?key|access[_-]?token|client[_-]?secret|password)[ \t]*[=:][ \t]*[\"\x27][A-Za-z0-9_+/=-]{24,}[\"\x27]',
}
COMPILED = {k:re.compile(v) for k,v in PATTERNS.items()}
HARD = {'github-token','private-key','bearer-token-literal','jwt-literal','local-personal-marker'}
MAX_CHUNK = 1024*1024
OVERLAP = 8192

def scan_stream(stream, size=None, markers=()):
    hits=set(); tail=b''; remaining=size
    while remaining is None or remaining>0:
        block=stream.read(MAX_CHUNK if remaining is None else min(MAX_CHUNK,remaining))
        if not block:
            if remaining not in (None,0): raise ValueError('Truncated input')
            break
        if remaining is not None: remaining-=len(block)
        chunk=tail+block
        hits.update(k for k,v in COMPILED.items() if v.search(chunk))
        if markers and any(m in chunk.lower() for m in markers): hits.add('local-personal-marker')
        tail=chunk[-OVERLAP:]
    return hits

def scan_files(root, paths, markers=()):
    findings=[]; count=0
    for name in paths:
        p=root/name
        if p.is_symlink():
            # Ignore safe links only if their target stays within the scanned tree.
            try: p.resolve(strict=True).relative_to(root.resolve())
            except (ValueError,OSError): findings.append({'file':str(name),'checks':['unsafe-symlink']})
            continue
        if not p.is_file(): raise ValueError('Missing expected file')
        with p.open('rb') as f: hits=scan_stream(f,markers=markers)
        if markers and any(m in str(name).encode().lower() for m in markers):hits.add('local-personal-marker')
        if hits: findings.append({'file':str(name),'checks':sorted(hits)})
        count+=1
    return {'files_scanned':count,'findings':findings}

def git(repo,*args):
    return subprocess.check_output(['git','-C',str(repo),*args],stderr=subprocess.DEVNULL)

def scan_git(repo, markers):
    raw=git(repo,'rev-list','--objects','--all','--no-object-names').splitlines()
    ids=list(dict.fromkeys(x for x in raw if re.fullmatch(rb'[a-f0-9]{40,64}',x)))
    p=subprocess.Popen(['git','-C',str(repo),'cat-file','--batch'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
    findings=[]; authors=set(); author_names=set(); commits=0; count=0
    try:
        for oid in ids:
            p.stdin.write(oid+b'\n');p.stdin.flush()
            fields=p.stdout.readline().split()
            if len(fields)!=3: raise ValueError('Unexpected Git object response')
            kind=fields[1];size=int(fields[2]);count+=1
            if kind in (b'commit',b'tag') and size<=MAX_CHUNK:
                import io
                data=p.stdout.read(size)
                if len(data)!=size: raise ValueError('Truncated Git object')
                for m in re.finditer(rb'(?m)^(?:author|committer|tagger) ([^\n<>]*) <([^\n<>]+)> ',data):
                    name,mail=m.groups(); author_names.add(name);authors.add(mail.lower())
                hits=scan_stream(io.BytesIO(data),markers=markers)
                if kind==b'commit': commits+=1
            else: hits=scan_stream(p.stdout,size,markers)
            if p.stdout.read(1)!=b'\n': raise ValueError('Git object framing failure')
            if hits: findings.append({'object':oid.decode(),'type':kind.decode(),'checks':sorted(hits)})
        p.stdin.close();rc=p.wait(timeout=30)
        if rc: raise ValueError('Git object reader failed')
    finally:
        if p.poll() is None:p.kill();p.wait()
    # Count non-noreply addresses without exposing any names or actual addresses.
    return {'objects_scanned':count,'commits_scanned':commits,'distinct_author_names':len(author_names),'distinct_commit_emails':len(authors),'non_noreply_commit_emails':sum(not a.endswith(b'@users.noreply.github.com') for a in authors),'findings':findings}

def main():
    ap=argparse.ArgumentParser();ap.add_argument('root',type=pathlib.Path);ap.add_argument('--mode',choices=['source','stage','git'],required=True);ap.add_argument('--manifest',type=pathlib.Path);ap.add_argument('--markers-file',type=pathlib.Path);ap.add_argument('--fail-hard',action='store_true');args=ap.parse_args()
    root=args.root.resolve();markers=()
    if args.markers_file:
        markers=tuple(x.strip().lower() for x in args.markers_file.read_bytes().splitlines() if 4<=len(x.strip())<=2048)
    if args.mode=='source':
        manifest=json.loads(args.manifest.read_text());result=scan_files(root,sorted(manifest['sha256']),markers)
    elif args.mode=='stage':
        paths=[]
        for d,dirs,files in os.walk(root,followlinks=False):
            dirs.sort();files.sort()
            for n in list(dirs):
                p=pathlib.Path(d)/n
                if p.is_symlink():paths.append(p.relative_to(root));dirs.remove(n)
            paths.extend((pathlib.Path(d)/n).relative_to(root) for n in files)
        result=scan_files(root,paths,markers)
    else:result=scan_git(root,markers)
    result.update({'mode':args.mode,'limitations':'Heuristic byte-pattern and optional private-marker scan. Does not certify absence of secrets or personal data; does not inspect remote Actions logs, issues, releases, archives or runtime traffic unless separately supplied.'})
    print(json.dumps(result,indent=2))
    if args.fail_hard and any(set(f['checks'])&(HARD|{'unsafe-symlink'}) for f in result['findings']):return 2
    return 0
if __name__=='__main__':
    try:sys.exit(main())
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as e:
        # Error detail may contain a path; do not echo exception text in a report.
        print('Privacy audit could not complete; inspect locally.',file=sys.stderr);sys.exit(1)
