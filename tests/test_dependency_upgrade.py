#!/usr/bin/env python3
"""Offline integration fixtures for strict gitlink transitions and actual Ninja evidence."""
import hashlib, importlib, json, pathlib, subprocess, sys, tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
import dependency_upgrade as d
import source_evidence as se

def git(p,*a):return subprocess.check_output(['git','-C',str(p),*a],stderr=subprocess.DEVNULL).decode().strip()
def init(p):
    p.mkdir(parents=True,exist_ok=True);git(p,'init','-q');git(p,'config','user.name','Fixture');git(p,'config','user.email','fixture@example.invalid');git(p,'config','commit.gpgsign','false')
def commit(p):git(p,'add','.');git(p,'commit','-qm','fixture');return git(p,'rev-parse','HEAD')
def refused(fn):
    try:fn()
    except (ValueError,subprocess.CalledProcessError):return
    raise AssertionError('Unexpected acceptance')
with tempfile.TemporaryDirectory() as temp:
    root=pathlib.Path(temp)/'source';init(root);rows=[]
    for i,n in enumerate(sorted(d.COMPONENTS)):
        p=root/n;init(p);f=p/'component.cpp';f.write_text('int value_'+str(i)+'(){return 1;}\n')
        if n==d.NESTED_PARENT:
            child=p/d.NESTED_PATH;init(child);(child/'log.c').write_text('int log_fixture=1;\n');d.NESTED_OLD=commit(child)
            (child/'log.c').write_text('int log_fixture=2;\n');d.NESTED_NEW=commit(child);git(child,'checkout','--detach',d.NESTED_OLD)
            (p/'.gitmodules').write_text('[submodule "dlg"]\n    path = '+d.NESTED_PATH+'\n    url = '+d.NESTED_URL+'\n')
            d.NESTED_MODULES=git(p,'hash-object','.gitmodules')
        old=commit(p)
        f.write_text('int value_'+str(i)+'(){return 2;}\n')
        if n==d.NESTED_PARENT:git(child,'checkout','--detach',d.NESTED_NEW)
        new=commit(p);git(p,'checkout','--detach',old)
        if n==d.NESTED_PARENT:git(child,'checkout','--detach',d.NESTED_OLD)
        rows.append({'path':n,'name':'fixture'+str(i),'version':'2','old':old,'commit':new,'tag':'v2','urls':[],'library':['libexpat.a','libfreetype.a','libharfbuzz.a'][i]})
        git(root,'update-index','--add','--cacheinfo','160000,'+old+','+n)
    git(root,'commit','-qm','root gitlinks');plan={'components':rows};se.PIN=git(root,'rev-parse','HEAD')
    # Dirty worktrees and wrong old gitlink must fail before any dependency is changed.
    first=root/rows[0]['path'];(first/'unexpected.txt').write_text('local change')
    refused(lambda:d.prepare(root,plan));assert all(d.head(root/x['path'])==x['old'] for x in rows)
    (first/'unexpected.txt').unlink();bad=[dict(x) for x in rows];bad[-1]['old']='0'*40
    refused(lambda:d.prepare(root,{'components':bad}));assert all(d.head(root/x['path'])==x['old'] for x in rows)
    original_fetch=d.fetch_pin
    def failed(repo,x):
        if x==rows[-1]:raise ValueError('fetch failed fixture')
        original_fetch(repo,x)
    d.fetch_pin=failed;refused(lambda:d.prepare(root,plan));assert all(d.head(root/x['path'])==x['old'] for x in rows);d.fetch_pin=original_fetch
    # Dirty child, unexpected .gitmodules and unreviewed nested pin must refuse before checkout.
    child=root/d.NESTED_PARENT/d.NESTED_PATH
    (child/'local.txt').write_text('keep me')
    refused(lambda:d.prepare(root,plan));assert (child/'local.txt').read_text()=='keep me';(child/'local.txt').unlink()
    oldpin=d.NESTED_NEW;d.NESTED_NEW='0'*40
    refused(lambda:d.prepare(root,plan));assert all(d.head(root/x['path'])==x['old'] for x in rows);d.NESTED_NEW=oldpin
    oldblob=d.NESTED_MODULES;d.NESTED_MODULES='0'*40
    refused(lambda:d.prepare(root,plan));assert all(d.head(root/x['path'])==x['old'] for x in rows);d.NESTED_MODULES=oldblob
    # A failure after the child checkout must roll back both parent and child.
    real_check=d.check_all
    def fail_check(root,plan):raise ValueError('simulated post-checkout failure')
    d.check_all=fail_check;refused(lambda:d.prepare(root,plan));d.check_all=real_check
    assert d.head(child)==d.NESTED_OLD and all(d.head(root/x['path'])==x['old'] for x in rows)
    d.prepare(root,plan);d.prepare(root,plan);d.check_all(root,plan);assert d.head(child)==d.NESTED_NEW
    report=se.inventory(root,[],{x['path']:x for x in rows})
    assert len(report['repositories'])==5 and all(x['pin_matches'] for x in report['repositories'])
    for x in report['repositories'][1:]:
        if x['path'] in d.COMPONENTS:assert x['upstream_expected_commit']!=x['actual_commit']
        else:assert x['path']==d.NESTED_PARENT+'/'+d.NESTED_PATH and x['actual_commit']==d.NESTED_NEW
    # Exercise exact link archive discovery, compiler coverage and repeatable symbol scope.
    build=root.parent/'build';build.mkdir();src=root/'main.cpp';src.write_text('int entry(){return 3;}\n')
    script=['rule compile','  command = c++ -fPIC -MMD -MF $out.d -c $in -o $out','  depfile = $out.d','  deps = gcc','rule archive','  command = ar rcs $out $in','rule link','  command = c++ -shared -o $out $in']
    libs=[]
    for i,x in enumerate(rows):
        script+=['build c'+str(i)+'.o: compile '+str(root/x['path']/'component.cpp'),'build '+x['library']+': archive c'+str(i)+'.o'];libs.append(x['library'])
    script+=['build main.o: compile '+str(src),'build libatlasfish.so: link main.o '+' '.join(libs),'build atlasfish_sailfish: phony libatlasfish.so']
    (build/'build.ninja').write_text('\n'.join(script)+'\n');subprocess.run(['ninja','-C',str(build),'atlasfish_sailfish'],check=True,stdout=subprocess.DEVNULL)
    archives,counts,graph=d.build_inputs(root,build,plan);assert len(archives)==3 and all(n>0 for n in counts.values()) and graph['status']=='no-build-evidence' and graph['valid_dependency_records']==4
    (build/rows[0]['library']).unlink()
    try:d.build_inputs(root,build,plan)
    except OSError:pass
    else:raise AssertionError('Missing archive accepted')
print('Dependency gitlink validation, dirty/mismatched tree refusal, fetch failure before checkout, repeatability, exact archive/actual Ninja compiler record checks: PASS')
