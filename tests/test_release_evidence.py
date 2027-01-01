#!/usr/bin/env python3
import io, json, pathlib, stat, subprocess, sys, tempfile, tarfile, hashlib
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
import audit_payload as rpm, source_evidence as source, advisory_review as advisory

def entry(name,data=b'',mode=stat.S_IFREG|0o644,nlink=1):
    name=name.encode()+b'\0';fields=(1,mode,0,0,nlink,0,len(data),0,0,0,0,len(name),0)
    head=b'070701'+b''.join(('%08x'%n).encode() for n in fields)+name
    return head+b'\0'*((-len(head))%4)+data+b'\0'*((-len(data))%4)
required=[entry('./usr/share/atlasfish/voice/catalogue.json',b'[]'),entry('./usr/bin/atlasfish',b'ELF',stat.S_IFREG|0o755),entry('./usr/share/applications/atlasfish.desktop',b'[Desktop Entry]')]
trailer=entry('TRAILER!!!')
def parse(*more,base=required):return rpm.inspect(io.BytesIO(b''.join(base+list(more))+trailer),[b'private-example'])
def rejects(*more,base=required):
    try:parse(*more,base=base)
    except ValueError:return
    raise AssertionError('malformed payload accepted')
assert parse()['entries_scanned']==3
assert not parse()['findings']
assert 'local-personal-marker' in parse(entry('./usr/share/atlasfish/example',b'PRIVATE-EXAMPLE'))['findings'][0]['checks']
assert 'wrong-catalogue-mode' in parse(base=[entry('./usr/share/atlasfish/voice/catalogue.json',b'[]',stat.S_IFREG|0o600)]+required[1:])['findings'][0]['checks']
assert 'unexpected-hardlink' in parse(entry('./usr/share/atlasfish/link',b'test',nlink=2))['findings'][0]['checks']
assert 'unsafe-symlink' in parse(entry('./usr/share/atlasfish/link',b'../../../../etc/passwd',stat.S_IFLNK|0o777))['findings'][0]['checks']
assert 'unsafe-permissions' in parse(entry('./usr/share/atlasfish/exe',b'test',stat.S_IFREG|0o4755))['findings'][0]['checks']
rejects(entry('./usr/share/atlasfish/../../escape',b'x'))
rejects(entry('./etc/passwd',b'x'))
rejects(required[0]);rejects(base=required[1:])
rejects(entry('./usr/share/atlasfish/link',b'other',stat.S_IFLNK|0o777),entry('./usr/share/atlasfish/link/file',b'x'))
rejects(entry('./usr/share/atlasfish/fifo',b'',stat.S_IFIFO|0o644))
try:rpm.inspect(io.BytesIO(b''.join(required)+trailer+b'wrong'))
except ValueError:pass
else:raise AssertionError('trailing data accepted')
harbour = 'harbour-atlasfish'
harbour_data = f'./usr/share/{harbour}'
harbour_payload = [
    entry(f'./usr/bin/{harbour}', b'ELF', stat.S_IFREG | 0o755),
    entry(f'./usr/share/applications/{harbour}.desktop', b'[Desktop Entry]'),
    entry(f'{harbour_data}/voice/catalogue.json', b'[]'),
    *(entry(f'{harbour_data}/libexec/atlasfish-{name}', b'ELF', stat.S_IFREG | 0o755)
      for name in ('neural-tts', 'voice-player', 'voice-install')),
    *(entry(f'{harbour_data}/lib/{name}', b'ELF') for name in ('libarchive.so.13', 'libresourceqt5.so.1')),
]
assert not rpm.inspect(io.BytesIO(b''.join(harbour_payload) + trailer), app=harbour)['findings']
for package in (harbour_payload[:-1], harbour_payload + [
        entry('./etc/sailjail/permissions/atlasfish.profile', b'profile')]):
    try:
        rpm.inspect(io.BytesIO(b''.join(package) + trailer), app=harbour)
    except ValueError:
        pass
    else:
        raise AssertionError('Harbour payload accepted without private libraries or with a custom profile')

with tempfile.TemporaryDirectory() as tmp:
    root=pathlib.Path(tmp)/'root';root.mkdir()
    def git(*args):return subprocess.check_output(['git','-C',str(root),*args],stderr=subprocess.DEVNULL)
    git('init','-q');git('config','user.name','Fixture');git('config','user.email','fixture@example.invalid')
    (root/'tracked.txt').write_text('original');(root/'LICENSE').write_text('fixture licence');(root/'NOTICE').write_text('fixture notice');git('add','.');git('commit','-qm','fixture');head=git('rev-parse','HEAD').decode().strip()
    source.PIN=head;(root/'tracked.txt').write_text('PRIVATE-EXAMPLE');(root/'untracked.txt').write_text('untracked')
    r=source.inventory(root,[b'private-example']);assert r['repositories'][0]['pin_matches'];assert r['tracked_files_scanned']==3;assert r['repositories'][0]['modified_tracked']==['tracked.txt'];assert r['repositories'][0]['untracked_nonignored']==['untracked.txt'];assert r['findings'][0]['checks']==['local-personal-marker']
    assert len(r['licence_candidates'])==2
    (root/'tracked.txt').write_text('safe test')
    def h(p):return hashlib.sha256(p.read_bytes()).hexdigest()
    m=root/'manifest.json';m.write_text(json.dumps({'sha256':{'tracked.txt':h(root/'tracked.txt')}}));ir=root/'identity.json';trans=[]
    for n in source.HTTP:
        p=root/n;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('fixture HTTP');trans.append({'path':n,'atlasfish_sha256':h(p)})
    ir.write_text(json.dumps({'transports':trans,'app_version':'1.0.10'}));lock=root/'lock.json';lock.write_text('{}');out=root/'export.tar.gz'
    result=source.export(root,out,m,ir,lock,[b'private-example']);assert not result['findings']
    with tarfile.open(out) as t:
        assert 'source/tracked.txt' in t.getnames() and 'source/untracked.txt' not in t.getnames();assert all(x.uid==0 and x.gid==0 and x.mtime==0 for x in t.getmembers());assert all(x.isfile() for x in t.getmembers())
    old=h(out);source.export(root,out,m,ir,lock,[b'private-example']);assert h(out)==old
    (root/'tracked.txt').write_text('changed')
    try:source.export(root,out,m,ir,lock,[])
    except ValueError as error:assert str(error)=='Review source differs from manifest: tracked.txt'
    else:raise AssertionError('modified export accepted')

calls=[]
def fake(q):
    calls.append(q)
    if len(calls)==1:return [{'vulns':[{'id':'OSV-FIXTURE'}],'next_page_token':'next'},{}]
    return [{'vulns':[{'id':'OSV-FIXTURE-2'}]}]
assert advisory.query(['a'*40,'b'*40],fake)=={'a'*40:['OSV-FIXTURE','OSV-FIXTURE-2'],'b'*40:[]}
assert calls[1]==[{'commit':'a'*40,'page_token':'next'}]
print('Final cpio safety, privacy and permissions; source inventory, deterministic export and checksum refusal; OSV pagination fixtures: PASS')
