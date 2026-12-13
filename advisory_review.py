#!/usr/bin/env python3
"""Opt-in local OSV lookup: send only verified pinned upstream commit hashes, no paths or source."""
import argparse, datetime, json, pathlib, re, urllib.request
class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs):raise ValueError('Unexpected OSV redirect')
def query(commits,fetch):
    results={c:set() for c in commits}
    for offset in range(0,len(commits),50):
        pending=[{'commit':c} for c in commits[offset:offset+50]]
        for page in range(20):
            if not pending:break
            response=fetch(pending)
            if not isinstance(response,list) or len(response)!=len(pending):raise ValueError('Unexpected OSV response')
            again=[]
            for q,r in zip(pending,response):
                for v in r.get('vulns',[]):
                    ident=v['id']
                    if not isinstance(ident,str) or len(ident)>256:raise ValueError('Invalid advisory identifier')
                    results[q['commit']].add(ident)
                if r.get('next_page_token'):again.append({'commit':q['commit'],'page_token':r['next_page_token']})
            pending=again
        if pending:raise ValueError('OSV pagination limit reached')
    return {k:sorted(v) for k,v in results.items()}
def fetch(queries):
    req=urllib.request.Request('https://api.osv.dev/v1/querybatch',data=json.dumps({'queries':queries}).encode(),headers={'Content-Type':'application/json','User-Agent':'AtlasFish dependency review'})
    with urllib.request.build_opener(NoRedirect).open(req,timeout=60) as r:
        b=r.read(32*1024*1024+1)
    if len(b)>32*1024*1024:raise ValueError('Oversized advisory response')
    return json.loads(b)['results']
def main():
    p=argparse.ArgumentParser();p.add_argument('inventory',type=pathlib.Path);p.add_argument('--online',action='store_true',required=True);a=p.parse_args()
    repos=json.loads(a.inventory.read_text())['repositories'];commits=sorted({r['expected_commit'] for r in repos if r.get('pin_matches') and re.fullmatch(r'[a-f0-9]{40}',r.get('expected_commit',''))})
    if not commits:raise ValueError('No verified pins')
    r=query(commits,fetch)
    print(json.dumps({'queried_at':datetime.datetime.now(datetime.timezone.utc).isoformat(),'advisories_by_upstream_commit':r,'limitations':'No returned advisory is not proof of safety. Coverage is incomplete, especially for C/C++ and vendor RPMs. Backports and linked dependency scope require manual review.'},indent=2))
if __name__=='__main__':main()
