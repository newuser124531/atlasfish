import hashlib
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import zipfile
KIT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(KIT))
import collect_review as review


def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*args],stderr=subprocess.DEVNULL)


def refused(function):
    try:function()
    except (ValueError,subprocess.CalledProcessError):return
    raise AssertionError('Unsafe review input accepted')


with tempfile.TemporaryDirectory(prefix='atlasfish-review-test-') as temporary:
    root=Path(temporary);source=root/'source';build=root/'build';package=root/'package'
    source.mkdir();build.mkdir();package.mkdir()
    git(source,'init','-q');git(source,'config','user.name','Fixture');git(source,'config','user.email','fixture@example.invalid')
    git(source,'config','commit.gpgsign','false')
    (source/'extra.cmake').write_text('set(EXTRA_OPTION ON)\n');git(source,'add','.');git(source,'commit','-qm','fixture')
    (source/'extra.cmake').write_text('set(EXTRA_OPTION OFF)\n')
    (source/'comapsfish-dev').mkdir();(source/'comapsfish-dev/integration.json').write_text(json.dumps({'sha256':{}}))
    (build/'CMakeCache.txt').write_text('SAILFISH:BOOL=ON\nCMAKE_BUILD_TYPE:STRING=Release\nCMAKE_HOME_DIRECTORY:INTERNAL=/private/path\n')
    voice=package/'stage/usr/share/atlasfish/voice'
    (voice/'model').mkdir(parents=True);(voice/'model/model.onnx').write_bytes(b'fixture model')
    (voice/'model/model.onnx.json').write_text('{"sample_rate":22050}\n')
    (voice/'notices').mkdir();(voice/'notices/LICENSE').write_text('Fixture public notice\n')
    binary=package/'stage/usr/bin/atlasfish-neural-tts';binary.parent.mkdir(parents=True);binary.write_bytes(b'fixture runtime')
    (package/'voice-assets.lock.json').write_text(json.dumps({'runtime':'v1.13.8','repository':'k2-fsa/sherpa-onnx'}))
    markers=root/'markers';markers.write_text('private-fixture-marker\n')
    command=[sys.executable,str(KIT/'collect_build_inputs.py'),str(source),str(build),str(package),'--markers-file',str(markers)]
    subprocess.run(command,check=True,stdout=subprocess.DEVNULL)
    runtime=json.loads((package/'runtime-review.json').read_text())
    assert runtime['runtime_sha256']==hashlib.sha256(binary.read_bytes()).hexdigest()
    assert (package/'voice-notices/LICENSE').read_bytes()==(voice/'notices/LICENSE').read_bytes()
    assert (package/'voice-model-metadata/model.onnx.json').read_bytes()==(voice/'model/model.onnx.json').read_bytes()
    separate=root/'separate';separate.mkdir()
    (separate/'voice-assets.lock.json').write_bytes((package/'voice-assets.lock.json').read_bytes())
    subprocess.run([sys.executable,str(KIT/'collect_build_inputs.py'),str(source),str(build),str(separate),
                    '--stage',str(package/'stage'),'--markers-file',str(markers)],check=True,stdout=subprocess.DEVNULL)
    assert (separate/'voice-notices/LICENSE').read_bytes()==(voice/'notices/LICENSE').read_bytes()
    assert not (separate/'stage').exists()
    assert (package/'extra-source-overrides/extra.cmake').read_bytes()==(source/'extra.cmake').read_bytes()
    assert '/private/path' not in (package/'build-environment.json').read_text()
    (source/'extra.cmake').write_text('private-fixture-marker\n')
    assert subprocess.run(command,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0

    rpm=package/'atlasfish-1.0.10-1.aarch64.rpm';rpm.write_bytes(b'fixture rpm')
    checksum=review.digest(rpm)
    for name in review.REPORTS:
        path=package/name
        if not path.exists():path.write_text('{}\n' if name.endswith('.json') else 'Fixture report\n')
    for name in ('dependency-security.json','final-rpm-privacy.json','final-rpm-headers.json','updated-advisories.json'):
        (package/name).write_text(json.dumps({'rpm_sha256':checksum,'findings':[],'smoke':'passed'}))
    (package/'integration.json').write_text(json.dumps({'upstream':{'application_version':'1.0.10'}}))
    exported=package/'atlasfish-managed-source-review.tar.gz'
    with tarfile.open(exported,'w:gz') as archive:
        data=b'Fixture source\n';info=tarfile.TarInfo('source/app.cpp');info.size=len(data);archive.addfile(info,io.BytesIO(data))
    (package/'source-export-review.json').write_text(json.dumps({'archive_sha256':review.digest(exported)}))
    out=root/'review.zip';result=review.collect(rpm,out,(b'private-fixture-marker',))
    assert result['rpm_sha256']==checksum
    with zipfile.ZipFile(out) as archive:
        assert archive.testzip() is None
        assert 'release-review-manifest.json' in archive.namelist()
        assert not any(n.endswith('.rpm') or n.endswith('build.log') for n in archive.namelist())
        assert all(i.date_time==(1980,1,1,0,0,0) for i in archive.infolist())
    out.unlink()
    # Exercise the actual build entry point; a stale RPM-release check used to
    # reject the repaired package after compilation and all native checks passed.
    subprocess.run([sys.executable,str(KIT/'collect_review.py'),'--rpm',str(rpm),
                    '--output',str(out)],check=True,stdout=subprocess.DEVNULL)
    assert out.is_file()
    out.unlink()
    previous=package/'atlasfish-0.5.4-11.aarch64.rpm'
    previous.write_bytes(rpm.read_bytes())
    result=subprocess.run([sys.executable,str(KIT/'collect_review.py'),'--rpm',str(previous),
                           '--output',str(out)],capture_output=True,text=True)
    assert result.returncode != 0 and 'Unexpected successful-build receipt' in result.stderr
    assert not out.exists()
    (package/'runtime-review.json').write_text('private-fixture-marker\n')
    refused(lambda:review.collect(rpm,out,(b'private-fixture-marker',)));assert not out.exists()
    (package/'runtime-review.json').write_text('{}\n')
    (package/'dependency-security.json').write_text(json.dumps({'rpm_sha256':'0'*64,'smoke':'passed'}))
    refused(lambda:review.collect(rpm,out,()));assert not out.exists()
    (package/'dependency-security.json').write_text(json.dumps({'rpm_sha256':checksum,'smoke':'passed'}))
    (package/'runtime-review.json').unlink();(package/'runtime-review.json').symlink_to(rpm)
    refused(lambda:review.collect(rpm,out,()));assert not out.exists()
print('Release input collection, exact hashes, source/notice privacy, bounded ZIP export and mismatch/link refusal: PASS')
