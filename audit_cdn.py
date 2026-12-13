#!/usr/bin/env python3
"""Report actual pinned HTTP implementation. This is evidence collection, not a compliance verdict."""
from pathlib import Path
import sys,hashlib,re
r=Path(sys.argv[1]).resolve();assert r.is_dir()
pat=re.compile(r'(?i)user.?agent|X-OM-AppVersion|CURLOPT_HTTPHEADER|CURLOPT_USERAGENT|EnsureMetaConfigReady|MakeUrlListLegacy|GetMetaServer|GetServers|SetServers|GetDownloader|GetAppVersion|SetAppVersion|SetUserAgent|SetHttpHeader|comaps\.app|metaserver')
print('AtlasFish 0.5.3 source audit (not a wire-level compliance verdict)')
for parent in ['libs/platform','libs/storage','libs/downloader','sailfish','platform','storage']:
 d=r/parent
 if not d.is_dir():continue
 for p in sorted(d.rglob('*')):
  if p.is_symlink() or not p.is_file() or p.suffix not in ('.cpp','.hpp','.h','.mm','.c') or p.stat().st_size>2000000:continue
  if parent=='sailfish' and p.name not in ['app.cpp','world_download.cpp','maps_storage.cpp']:continue
  data=p.read_bytes();lines=data.decode('utf-8','replace').splitlines();hits=[i for i,l in enumerate(lines) if pat.search(l)]
  if not hits:continue
  print('\n'+p.relative_to(r).as_posix(),hashlib.sha256(data).hexdigest())
  for i in sorted({j for i in hits for j in range(max(0,i-2),min(len(lines),i+3))}):
   line=lines[i]
   if re.search(r'(?i)authorization|api[_ -]?key|bearer|password|secret|token',line):line='[credential-related source line omitted]'
   print(f'{i+1}: {line}')
print('\nReview all meta and map request paths, actual app identity/version and mirror discovery; never infer compliance from a single header occurrence.')
