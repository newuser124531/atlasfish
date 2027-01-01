#!/usr/bin/env python3
"""Upgrade three exact upstream gitlinks in the existing SDK checkout, then verify actual build inputs.
Never install system packages, operate on phone/user data, or upload anything. Exact full SHA-1
pins use published upstream tags or the explicitly reviewed Expat security revision.
"""
import argparse, hashlib, json, os, pathlib, re, shlex, shutil, subprocess, sys, tempfile

PIN = 'cf7624006685c2c9bd6c94937939e7267a477c10'
COMPONENTS = {'3party/expat', '3party/freetype/freetype', '3party/harfbuzz/harfbuzz'}
# Reviewed against both exact upstream FreeType trees. No generic nested-pin exemption.
NESTED_PARENT = '3party/freetype/freetype'
NESTED_PATH = 'subprojects/dlg'
NESTED_OLD = '72dfcc858c040c54a6a0b88fcb7e70ee186d3167'
NESTED_NEW = '395ccad2c1e0daae535c4d20bb0a3f2424648e17'
NESTED_URL = 'https://github.com/nyorain/dlg.git'
NESTED_MODULES = 'b452dffb93b18b41c75a50de9c08e4b07962ee6e'
OPTIONS = ['-c','core.hooksPath=/dev/null','-c','http.sslVerify=true','-c','protocol.file.allow=never','-c','protocol.ext.allow=never','-c','fetch.fsckObjects=true','-c','transfer.fsckObjects=true']
EXPAT_RELEASE = 'bbdb35e85b68284cb20ad8876c56e9b80175babb'
EXPAT_SECURITY = 'c878885fe8fbee8b63ab2d7068be70c83cd7f1b4'
EXPAT_FIXES = {
    'CVE-2026-137951':'e263ba0223b802e24d2541f6140f667cef505e86',
    'CVE-2026-137992':'ae1ada35c87169f48202ac37b007c27c92cc5a61',
    'CVE-2026-139881':'506dc1424afcfea4837f3b402aa9de0ce44e08b4',
    'CVE-2026-141595':'d6febd894fd9e1df62af203d16bd478f7e7e50b4',
    'CVE-2026-141596':EXPAT_SECURITY,
}

def git(root,*args):
    return subprocess.check_output(['git',*OPTIONS,'-C',str(root),*args],stderr=subprocess.PIPE,timeout=300)

def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1048576),b''):h.update(b)
    return h.hexdigest()

def safe(root,name):
    path=pathlib.PurePosixPath(name)
    if path.is_absolute() or '..' in path.parts or not path.parts:raise ValueError('Unsafe path')
    p=root
    for part in path.parts:
        p=p/part
        if p.is_symlink():raise ValueError('Unexpected symbolic link: '+name)
    return p

def head(repo):return git(repo,'rev-parse','HEAD').decode().strip()

def load_plan(root):
    p=safe(root,'atlasfish-dev/dependency-pins.json')
    manifest=json.loads(safe(root,'comapsfish-dev/integration.json').read_text())
    if manifest['upstream']['application_version']!='1.0.10' or manifest['sha256']['atlasfish-dev/dependency-pins.json']!=digest(p):raise ValueError('Dependency plan differs from verified 1.0.10 integration manifest')
    plan=json.loads(p.read_text());rows=plan['components']
    if plan['schema']!=1 or plan['application_version']!='1.0.10' or plan['upstream_root']!=PIN or len(rows)!=3 or {x['path'] for x in rows}!=COMPONENTS:raise ValueError('Unexpected dependency plan')
    for x in rows:
        if not all(re.fullmatch(r'[0-9a-f]{40}',x[k]) for k in ('old','commit')):raise ValueError('Invalid dependency pin')
        if x['path']=='3party/expat':
            if (x.get('source_kind')!='upstream-security-commit' or x.get('previous_commit')!=EXPAT_RELEASE
                    or x['commit']!=EXPAT_SECURITY or x.get('base_tag')!='R_2_11_0'
                    or x.get('security_fixes')!=EXPAT_FIXES):raise ValueError('Unreviewed Expat security revision')
        elif not re.fullmatch(r'[A-Za-z0-9_.-]+',x['tag']):raise ValueError('Invalid release tag')
        if not x['urls'] or any(not re.fullmatch(r'https://(?:github\.com|gitlab\.freedesktop\.org)/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+\.git',u) for u in x['urls']):raise ValueError('Unexpected dependency fetch URL')
    return plan

def gitlinks(repo,rev):
    links={}
    for r in git(repo,'ls-tree','-r','-z',rev).split(b'\0'):
        if not r:continue
        meta,name=r.split(b'\t',1);mode,kind,oid=meta.decode().split()
        if mode=='160000':links[name.decode('utf-8')]=oid
    return links

def checked_repo(root,x,require_new=False,root_links=None):
    p=safe(root,x['path']);root_links=gitlinks(root,'HEAD') if root_links is None else root_links
    if root_links.get(x['path'])!=x['old']:raise ValueError('Original gitlink mismatch: '+x['path'])
    if not p.is_dir() or pathlib.Path(git(p,'rev-parse','--show-toplevel').decode().strip()).resolve()!=p:raise ValueError('Missing or unexpected dependency checkout: '+x['path'])
    rev=head(p)
    allowed={x['commit']} if require_new else {x['old'],x['commit']}
    if not require_new and x.get('source_kind')=='upstream-security-commit':allowed.add(x['previous_commit'])
    if rev not in allowed:raise ValueError('Unexpected dependency HEAD: '+x['path'])
    if git(p,'status','--porcelain=v1','--untracked-files=all','--ignore-submodules=none').strip():raise ValueError('Dirty dependency tree: '+x['path']+'; preserve local changes and review, do not reset')
    return p,rev

def security_history(repo,x):
    if x.get('source_kind')!='upstream-security-commit':return
    for ancestor in (x['previous_commit'],*x['security_fixes'].values()):
        try:git(repo,'merge-base','--is-ancestor',ancestor,x['commit'])
        except subprocess.CalledProcessError as e:
            raise ValueError('Expat security-fix ancestry is incomplete or incorrect') from e

def fetch_pin(repo,x):
    # A previously fetched exact commit is sufficient on a repeat run. Do not follow moving branches.
    try:
        resolved=git(repo,'rev-parse','--verify',x['commit']+'^{commit}').decode().strip()
        if resolved==x['commit']:
            security_history(repo,x)
            return
    except (subprocess.CalledProcessError,ValueError):pass
    for url in x['urls']:
        security=x.get('source_kind')=='upstream-security-commit'
        ref=x['commit'] if security else 'refs/tags/'+x['tag']
        try:git(repo,'fetch','--no-tags','--no-recurse-submodules','--depth='+('200' if security else '1'),url,ref)
        except subprocess.CalledProcessError:continue
        if git(repo,'rev-parse','FETCH_HEAD^{commit}').decode().strip()!=x['commit']:
            raise ValueError('Fetched revision differs from the exact dependency pin: '+x['path'])
        security_history(repo,x)
        return
    raise ValueError('Unable to fetch pinned release: '+x['path'])

def nested_state(repo,x,rev):
    # Both parent commits and the .gitmodules blob must be exactly the reviewed trees.
    for parent, child in ((x['old'],NESTED_OLD),(x['commit'],NESTED_NEW)):
        if gitlinks(repo,parent)!={NESTED_PATH:child}:
            raise ValueError('Unexpected FreeType nested gitlink map')
        if git(repo,'rev-parse',parent+':.gitmodules').decode().strip()!=NESTED_MODULES:
            raise ValueError('Unexpected FreeType .gitmodules blob')
        if git(repo,'config','--blob',parent+':.gitmodules','--get','submodule.dlg.url').decode().strip()!=NESTED_URL:
            raise ValueError('Unexpected dlg fetch URL')
        if git(repo,'config','--blob',parent+':.gitmodules','--get','submodule.dlg.path').decode().strip()!=NESTED_PATH:
            raise ValueError('Unexpected dlg path')
    child=safe(repo,NESTED_PATH)
    if not (child/'.git').exists() or (child/'.git').is_symlink() or pathlib.Path(git(child,'rev-parse','--show-toplevel').decode().strip()).resolve()!=child:
        raise ValueError('Missing or unexpected dlg checkout')
    expected=NESTED_NEW if rev==x['commit'] else NESTED_OLD
    if head(child)!=expected or git(child,'status','--porcelain=v1','--untracked-files=all','--ignore-submodules=none').strip():
        raise ValueError('Unexpected or dirty dlg checkout; preserve local changes')
    if gitlinks(child,expected):raise ValueError('Unexpected deeper dlg gitlinks')
    return child,expected

def fetch_nested(repo):
    # Fetch only the exact gitlink object published by the reviewed parent commit.
    try:
        present=git(repo,'rev-parse','--verify',NESTED_NEW+'^{commit}').decode().strip()==NESTED_NEW
    except subprocess.CalledProcessError:present=False
    if not present:
        git(repo,'fetch','--no-tags','--no-recurse-submodules','--depth=1',NESTED_URL,NESTED_NEW)
        if git(repo,'rev-parse','FETCH_HEAD^{commit}').decode().strip()!=NESTED_NEW:
            raise ValueError('Fetched dlg commit differs from reviewed pin')
    if gitlinks(repo,NESTED_NEW):raise ValueError('Unexpected deeper dlg gitlinks in replacement')

def prepare(root,plan):
    links=gitlinks(root,'HEAD');states=[];nested={}
    # Preflight all repositories and fetch every object before changing any worktree.
    for x in plan['components']:
        p,old=checked_repo(root,x,root_links=links);states.append((x,p,old))
    for x,p,old in states:
        fetch_pin(p,x)
        if x['path']==NESTED_PARENT:
            child,child_old=nested_state(p,x,old)
            fetch_nested(child)
            nested[x['path']]=(child,child_old)
        elif gitlinks(p,x['old'])!=gitlinks(p,x['commit']):
            raise ValueError('Nested submodule pins changed; review required: '+x['path'])
    changed=[]
    try:
        for x,p,old in states:
            if old!=x['commit']:
                git(p,'checkout','--detach','--no-recurse-submodules',x['commit']);changed.append((p,old))
            if x['path'] in nested:
                child,child_old=nested[x['path']]
                if child_old!=NESTED_NEW:
                    git(child,'checkout','--detach','--no-recurse-submodules',NESTED_NEW);changed.append((child,child_old))
                nested_state(p,x,x['commit'])
                print('FreeType dlg',NESTED_NEW,flush=True)
            checked_repo(root,x,True,links)
            print(x['name'],x['version'],x['commit'],flush=True)
        check_all(root,plan)
    except Exception:
        # Roll back in reverse order (child first), without force/reset/delete.
        for p,old in reversed(changed):
            try:git(p,'checkout','--detach','--no-recurse-submodules',old)
            except Exception:print('Automatic checkout rollback failed; keep source and review.',file=sys.stderr)
        raise

def check_all(root,plan):
    links=gitlinks(root,'HEAD')
    for x in plan['components']:
        p,rev=checked_repo(root,x,True,links)
        security_history(p,x)
        if x['path']==NESTED_PARENT:nested_state(p,x,rev)
        elif gitlinks(p,x['old'])!=gitlinks(p,x['commit']):raise ValueError('Unreviewed nested dependency change')

def norm(build,value):
    p=pathlib.Path(value)
    return pathlib.Path(os.path.normpath(str(p if p.is_absolute() else build/p)))

def within(p,root):
    try:p.relative_to(root);return True
    except ValueError:return False

def build_inputs(root,build,plan):
    commands=subprocess.check_output(['ninja','-C',str(build),'-t','commands','atlasfish_sailfish'],text=True,timeout=120)
    objects=set();links=[];archives={}
    for line in commands.splitlines():
        args=shlex.split(line)
        for i,v in enumerate(args[:-1]):
            if v!='-o':continue
            p=norm(build,args[i+1])
            if p.name=='libatlasfish.so':links.append(args)
            if '-c' in args and p.suffix in ('.o','.obj'):objects.add(p)
    if len(links)!=1 or not objects:raise ValueError('Cannot identify actual AtlasFish link command')
    for x in plan['components']:
        candidates={norm(build,v) for v in links[0] if pathlib.PurePosixPath(v).name==x['library']}
        if len(candidates)!=1:raise ValueError('Missing or ambiguous linked static library: '+x['library'])
        archive=candidates.pop();archive.resolve(strict=True).relative_to(build)
        if archive.is_symlink() or not archive.is_file():raise ValueError('Unexpected static archive')
        archives[x['path']]=archive
    # Compiler dependency records include actual C/C++ sources inside unity translation units.
    records=subprocess.check_output(['ninja','-C',str(build),'-t','deps'],text=True,errors='strict',timeout=120)
    counts={x['path']:set() for x in plan['components']}; graph=set();covered=set();current=None
    prefixes={k:root/k for k in counts}
    for line in records.splitlines():
        m=re.match(r'^(.*): #deps \d+,.*\((VALID|STALE)\)\s*$',line)
        if m:
            p=norm(build,m.group(1));current=p if p in objects and m.group(2)=='VALID' else None
            if current:covered.add(current)
        elif not line.strip():current=None
        elif current and line.startswith('    '):
            p=norm(build,line.strip()); candidates={p}
            try:p.relative_to(root);candidates.add(p.resolve(strict=False))
            except (OSError,ValueError,RuntimeError):pass
            for q in candidates:
                if ('/boost/graph/' in str(q) or '/libs/graph/' in str(q)) and re.search(r'graphviz|read_graph',str(q),re.I):graph.add(q.relative_to(root).as_posix() if within(q,root) else q.name)
                for k,prefix in prefixes.items():
                    if within(q,prefix):counts[k].add(q)
    if covered!=objects:raise ValueError('Incomplete target compiler dependency coverage: '+str(len(covered))+'/'+str(len(objects)))
    if any(not v for v in counts.values()):raise ValueError('Missing actual compiler dependencies for an upgraded library')
    shared=norm(build,links[0][links[0].index('-o')+1]);shared.resolve(strict=True).relative_to(build)
    symbols=subprocess.check_output(['nm','--defined-only',str(shared)],text=True,errors='replace',timeout=120)
    graph_symbols=len([s for s in symbols.splitlines() if 'read_graphviz' in s])
    # A missing parser symbol/header is scope evidence, not function-level or transitive proof.
    graph_review={'status':'review-required' if graph or graph_symbols else 'no-build-evidence','matching_dependency_paths':len(graph),'matching_defined_symbols':graph_symbols,'target_objects':len(objects),'valid_dependency_records':len(covered)}
    return archives,{k:len(v) for k,v in counts.items()},graph_review

def verify(root,build,plan,output,smoke):
    check_all(root,plan)
    archives,counts,graph=build_inputs(root,build,plan)
    font=safe(root,'data/fonts/01_dejavusans.ttf')
    if not font.is_file():raise ValueError('Expected bundled test font missing')
    # Link and run a small benign parse/render/shape test using exactly the archive paths from the application link.
    with tempfile.TemporaryDirectory(prefix='atlasfish-dependency-smoke-',dir=output.parent) as tmp:
        exe=pathlib.Path(tmp)/'smoke'
        args=['c++','-std=c++17','-O2',str(smoke),'-I'+str(root/'3party/expat/expat/lib'),'-I'+str(root/'3party/freetype/freetype/include'),'-I'+str(root/'3party/harfbuzz/harfbuzz/src'),'-Wl,--start-group',*(str(p) for p in archives.values()),'-Wl,--end-group','-lpng','-lz','-lm','-pthread','-ldl','-o',str(exe)]
        subprocess.run(args,check=True,timeout=120)
        observed=subprocess.check_output([str(exe),str(font)],text=True,timeout=30).strip()
        if observed!='Expat 2.11.0; FreeType 2.15.0; HarfBuzz 15.2.0; smoke PASS':raise ValueError('Unexpected dependency smoke output or version')
    report={'application_version':'1.0.10','components':[{'name':x['name'],'version':x['version'],'path':x['path'],'previous_commit':x['old'],'commit':x['commit'],'linked_archive':archives[x['path']].relative_to(build).as_posix(),'archive_sha256':digest(archives[x['path']]),'compiler_dependency_count':counts[x['path']],**({'source_base_commit':x['previous_commit'],'security_fixes':x['security_fixes']} if x.get('source_kind')=='upstream-security-commit' else {})} for x in plan['components']], 'nested_gitlinks':[{'path':NESTED_PARENT+'/'+NESTED_PATH,'previous_commit':NESTED_OLD,'commit':NESTED_NEW,'url':NESTED_URL}],'smoke':'passed','boost_graphviz':graph,'limitations':'Exact pinned source and build link evidence, plus benign static-library API smoke test. Not a complete SBOM, VEX, vulnerability clearance or runtime test of the full application. System libraries and prebuilt speech runtime remain separate.'}
    output.write_text(json.dumps(report,indent=2)+'\n');print(observed,flush=True)

def notices(root,plan,output):
    check_all(root,plan)
    output.mkdir(parents=True,exist_ok=False);output.chmod(0o755)
    for x in plan['components']:
        for path in x['notices']:
            src=safe(root/x['path'],path);dest=output/(x['name']+'-'+pathlib.PurePosixPath(path).name+'.txt')
            if not src.is_file() or src.stat().st_size>4_000_000 or dest.exists():raise ValueError('Missing or invalid pinned dependency licence: '+path)
            shutil.copyfile(src,dest);dest.chmod(0o644)

def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['prepare','verify','notices','bind']);p.add_argument('root',type=pathlib.Path);p.add_argument('--build',type=pathlib.Path);p.add_argument('--output',type=pathlib.Path);p.add_argument('--smoke',type=pathlib.Path);p.add_argument('--rpm',type=pathlib.Path);a=p.parse_args()
    root=a.root.resolve(strict=True)
    if head(root)!=PIN:raise ValueError('Unrecognised upstream root pin')
    plan=load_plan(root)
    if a.action=='prepare':prepare(root,plan)
    elif a.action=='verify':verify(root,a.build.resolve(strict=True),plan,a.output,a.smoke.resolve(strict=True))
    elif a.action=='notices':notices(root,plan,a.output)
    else:
        check_all(root,plan);r=json.loads(a.output.read_text());r['rpm_sha256']=digest(a.rpm);a.output.write_text(json.dumps(r,indent=2)+'\n')
if __name__=='__main__':
    try:main()
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as e:raise SystemExit('Dependency upgrade stopped: '+str(e).split('\n')[0])
