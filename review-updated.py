#!/usr/bin/env python3
"""Opt-in advisory recheck for the three exact updated upstream commits and reviewed dlg gitlink only."""
import argparse, datetime, hashlib, json, os, pathlib, sys
from advisory_review import query, fetch
import dependency_upgrade as d

def main():
    p=argparse.ArgumentParser();p.add_argument('--online',action='store_true',required=True);p.add_argument('--rpm',type=pathlib.Path,required=True);p.add_argument('--harbour',action='store_true');a=p.parse_args();os.umask(0o077)
    kit=pathlib.Path(__file__).resolve().parent
    rpm=a.rpm.resolve(strict=True);out=rpm.parent
    if rpm.name != ('harbour-' if a.harbour else '') + 'atlasfish-1.0.10-1.aarch64.rpm':raise ValueError('Unexpected package name')
    plan=json.loads((kit/'docs/dependency-pins.json').read_text());r=json.loads((out/'dependency-security.json').read_text())
    expected={x['path']:x['commit'] for x in plan['components']};actual={x['path']:x['commit'] for x in r['components']}
    if expected!=actual or r['smoke']!='passed' or r.get('application_version')!='1.0.10':raise ValueError('Dependency report mismatch')
    h=hashlib.sha256()
    with rpm.open('rb') as f:
        for b in iter(lambda:f.read(1048576),b''):h.update(b)
    if r['rpm_sha256']!=h.hexdigest():raise ValueError('RPM digest mismatch')
    nested={'path':d.NESTED_PARENT+'/'+d.NESTED_PATH,'previous_commit':d.NESTED_OLD,'commit':d.NESTED_NEW,'url':d.NESTED_URL}
    if r.get('nested_gitlinks')!=[nested]:raise ValueError('Nested dependency report mismatch')
    found=query(sorted(set(expected.values())|{d.NESTED_NEW}),fetch)
    result={'application_version':'1.0.10','queried_at':datetime.datetime.now(datetime.timezone.utc).isoformat(),'rpm_sha256':h.hexdigest(),'components':[{'name':x['name'],'version':x['version'],'commit':x['commit'],'returned_advisories':found[x['commit']]} for x in plan['components']],'nested_gitlinks':[dict(nested,returned_advisories=found[d.NESTED_NEW])],'limitations':'Three verified replacement Git commits and the reviewed FreeType dlg gitlink queried. No returned advisory does not establish safety; reachability, missing advisories, system libraries and speech runtime still need review.'}
    with (out/'updated-advisories.json').open('w') as f:json.dump(result,f,indent=2);f.write('\n')
    print('=== UPDATED DEPENDENCY ADVISORIES ===');print(json.dumps(result,indent=2))
if __name__=='__main__':
    try:main()
    except (OSError,ValueError,KeyError) as e:raise SystemExit('Advisory recheck stopped; no public release clearance: '+str(e))
