"""Verify security-fix ancestry against an existing complete upstream Expat checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
KIT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(KIT))
import dependency_upgrade as dependency


def refused(function):
    try:function()
    except (ValueError,subprocess.CalledProcessError):return
    raise AssertionError('Unreviewed Expat state accepted')


row=next(x for x in json.loads((KIT/'docs/dependency-pins.json').read_text())['components']
         if x['path']=='3party/expat')
assert row['security_fixes']==dependency.EXPAT_FIXES
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('upstream',type=Path,help='Existing Expat Git checkout with the release and security commits')
upstream=parser.parse_args().upstream.resolve(strict=True)
dependency.security_history(upstream,row)
refused(lambda:dependency.security_history(upstream,dict(row,security_fixes={'unreviewed':'0'*40})))

with tempfile.TemporaryDirectory(prefix='atlasfish-expat-security-') as temporary:
    root=Path(temporary);source=root/'source';source.mkdir()
    checkout=source/'3party/expat';checkout.parent.mkdir(parents=True)
    subprocess.run(['git','clone','--quiet','--shared',str(upstream),str(checkout)],check=True)
    dependency.git(checkout,'checkout','--detach',dependency.EXPAT_RELEASE)
    path,old=dependency.checked_repo(source,row,root_links={row['path']:row['old']})
    assert old==dependency.EXPAT_RELEASE
    dependency.fetch_pin(path,row)  # Already present: must work without network.
    dependency.git(path,'checkout','--detach',row['commit'])
    dependency.checked_repo(source,row,require_new=True,root_links={row['path']:row['old']})
    dependency.security_history(path,row)
    (path/'local-change.txt').write_text('Preserve local work\n')
    refused(lambda:dependency.checked_repo(source,row,root_links={row['path']:row['old']}))
    assert (path/'local-change.txt').read_text()=='Preserve local work\n'
    (path/'local-change.txt').unlink()
    metadata=root/'metadata';shutil.copytree(KIT/'source',metadata)
    plan=metadata/'atlasfish-dev/dependency-pins.json'
    modified=json.loads(plan.read_text())
    next(x for x in modified['components'] if x['path']=='3party/expat')['security_fixes']['unreviewed']='0'*40
    plan.write_text(json.dumps(modified,indent=2)+'\n')
    manifest=metadata/'comapsfish-dev/integration.json'
    integration=json.loads(manifest.read_text())
    integration['sha256']['atlasfish-dev/dependency-pins.json']=hashlib.sha256(plan.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(integration))
    refused(lambda:dependency.load_plan(metadata))
print('Exact Expat security ancestry, known prior-release transition, offline reuse and dirty/unreviewed revision refusal: PASS')
