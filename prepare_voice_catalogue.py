#!/usr/bin/env python3
"""Resolve the fixed candidate list against official public release metadata, then lock it.
Never obtain model assets or executables during a build. Do not invent publisher checksums.
"""
import argparse, hashlib, json, pathlib, re, subprocess, sys, os, tempfile
REPO='k2-fsa/sherpa-onnx'; PREFIX='https://github.com/'+REPO+'/releases/download/tts-models/'
MAX=512*1024*1024

def load(path): return json.loads(path.read_text(encoding='utf-8'))
def write(path,value,public=False):
    path.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(dir=path.parent,prefix='.voice-lock-')
    try:
        with os.fdopen(fd,'w',encoding='utf-8') as f:
            json.dump(value,f,ensure_ascii=False,indent=2);f.write('\n')
            if public: os.fchmod(f.fileno(),0o644)
        os.replace(tmp,path)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)

def candidates(path):
    if not __debug__: raise RuntimeError("Run catalogue validation without Python optimization")
    rows=load(path)
    assert len(rows)==26 and len({r['code'] for r in rows})==26
    for row in rows:
        assert re.fullmatch(r'[A-Za-z0-9_-]+',row['pack']) and row['kind'] in ('piper','lexicon','supertonic')
        assert all(re.fullmatch(r'[A-Za-z0-9_.-]+',n) and n not in ('.','..') for n in row['files'])
        assert row['source'].startswith('https://')
    return rows

def validate(lock,rows):
    assert lock['runtime']=='v1.13.8' and lock['repository']==REPO and lock['tag']=='tts-models'
    packs={r['pack'] for r in rows if r['pack']!='bundled-cori'}
    assert set(lock['assets'])==packs
    for pack,a in lock['assets'].items():
        if a is None: continue
        assert a['url']==PREFIX+pack+'.tar.bz2' and type(a['size']) is int and 0<a['size']<=MAX
        assert type(a['id']) is int and a['id']>0
        assert not a['sha256'] or re.fullmatch(r'[a-f0-9]{64}',a['sha256'])
    return lock

def lock_assets(rows,assets):
    lookup={}
    for a in assets:
        if a['name'] in lookup: raise ValueError('Duplicate release asset')
        lookup[a['name']]=a
    lock={'runtime':'v1.13.8','repository':REPO,'tag':'tts-models','assets':{}}
    for pack in sorted({r['pack'] for r in rows if r['pack']!='bundled-cori'}):
        a=lookup.get(pack+'.tar.bz2')
        if not a or a.get('state','uploaded')!='uploaded': lock['assets'][pack]=None;continue
        digest=a.get('digest') or ''
        if digest and not re.fullmatch(r'sha256:[0-9a-f]{64}',digest): raise ValueError('Invalid publisher digest for '+pack)
        lock['assets'][pack]={'id':a['id'],'size':a['size'],'url':a['browser_download_url'],'sha256':digest[7:] if digest else '','updated':a.get('updated_at','')}
    return validate(lock,rows)

def acquire(path,rows):
    if path.exists(): return validate(load(path),rows)
    # gh is already used by the private-repository release workflow. Public metadata only.
    rid=subprocess.check_output(['gh','api',f'repos/{REPO}/releases/tags/tts-models','--jq','.id'],text=True,timeout=90).strip()
    if not rid.isdigit(): raise ValueError('Unexpected release ID')
    output=subprocess.check_output(['gh','api','--paginate',f'repos/{REPO}/releases/{rid}/assets?per_page=100','--jq','.[] | {id,name,size,digest,browser_download_url,state,updated_at} | @json'],text=True,timeout=180)
    assets=[]
    for line in output.splitlines():
        if not line.strip(): continue
        record=json.loads(line)
        if isinstance(record,str): record=json.loads(record)
        if not isinstance(record,dict): raise ValueError('Unexpected release metadata')
        assets.append(record)
    if not assets: raise ValueError('No public release assets returned')
    lock=lock_assets(rows,assets);write(path,lock);return lock

def stage(root,rows,lock):
    data=root/'data';result=[]
    for row in rows:
        r=dict(row);a=lock['assets'].get(r['pack']);r['bundled']=r['pack']=='bundled-cori';r['asset']=a
        # Never feed one language's instructions to a different language's voice.
        r['road']= (data/'sound-strings'/f"{r['code']}.json"/'localize.json').is_file()
        result.append(r)
    catalogue=root/'voice'/'catalogue.json'
    write(catalogue,result,public=True)
    if (catalogue.stat().st_mode & 0o7777)!=0o644:
        raise ValueError('Public voice catalogue must have mode 0644')
    print('Voice catalogue:',len(result),'language choices;',sum(r['bundled'] or r['asset'] is not None for r in result),'resolved; road phrase files:',sum(r['road'] for r in result))
    for r in result:
        if not r['bundled'] and r['asset'] is None: print('Not available from release:',r['code'],r['pack'])
        elif not r['bundled'] and not r['asset']['sha256']: print('Publisher SHA-256 unavailable (installation disabled pending trusted digest):',r['code'])
        if not r['road']: print('Transit voice only; native road catalogue missing:',r['code'])

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('candidates',type=pathlib.Path);p.add_argument('lock',type=pathlib.Path);p.add_argument('--stage',type=pathlib.Path);a=p.parse_args()
    try:
        rows=candidates(a.candidates);lock=validate(load(a.lock),rows) if a.stage else acquire(a.lock,rows)
        if a.stage:stage(a.stage,rows,lock)
        else:
            print('Official release metadata locked:',sum(x is not None for x in lock['assets'].values()),'of',len(lock['assets']),'packs. Existing lock is reused on rebuild.')
    except (OSError,ValueError,AssertionError,KeyError,subprocess.SubprocessError) as e:p.exit(1,'Voice catalogue preparation failed: '+str(e)+'\n')
