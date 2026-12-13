#!/usr/bin/env python3
"""No real credentials. Test the scanner against synthetic data and deleted history."""
import io,json,pathlib,subprocess,sys,tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
import privacy_audit as scanner

def main():
    token=b'ghp_'+b'x'*36
    marker=b'ExamplePrivateMarker'
    assert 'github-token' in scanner.scan_stream(io.BytesIO(b' '*(scanner.MAX_CHUNK-10)+token))
    with tempfile.TemporaryDirectory() as tmp:
        p=pathlib.Path(tmp)
        def git(*args):
            return subprocess.check_output(['git','-C',tmp,*args],stderr=subprocess.DEVNULL)
        git('init','-q');git('config','user.name','Synthetic Person');git('config','user.email','example@example.invalid')
        (p/'fixture.txt').write_bytes(token+b'\n'+marker)
        git('add','.');git('commit','-qm','fixture');git('rm','fixture.txt');git('commit','-qm','remove')
        result=scanner.scan_git(p,[marker.lower()]);raw=json.dumps(result).encode()
        assert result['commits_scanned']==2 and result['non_noreply_commit_emails']==1
        assert any({'github-token','local-personal-marker'}<=set(x['checks']) for x in result['findings'])
        assert not any(x in raw for x in (token,marker,b'example@example.invalid'))
        (p/'unsafe').symlink_to('/nonexistent')
        assert scanner.scan_files(p,['unsafe'])['findings'][0]['checks']==['unsafe-symlink']
    print('Synthetic credential, chunk boundary, deleted Git history, author count, redaction and symlink checks passed.')
if __name__=='__main__':main()
