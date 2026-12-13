#!/usr/bin/env python3
"""Generate About text from actual shipped licence/notice files, preserving the exact originals."""
from pathlib import Path
import sys,html
r=Path(sys.argv[1]).resolve();files=[r/'licences'/'LICENSE',r/'licences'/'NOTICE']
for p in files:
 if not p.is_file() or p.is_symlink():raise SystemExit('Missing required upstream notice: '+str(p))
dep=r/'licences'/'dependencies'
if dep.is_dir():files += [p for p in sorted(dep.rglob('*')) if p.is_file() and not p.is_symlink()]
voice=r/'voice'/'notices'
if not voice.is_dir():raise SystemExit('Missing notices for bundled speech components')
files += [p for p in sorted(voice.rglob('*')) if p.is_file() and not p.is_symlink()]
assert len(files)>2,'No voice licence notices staged'
parts=[]
for i,p in enumerate(files):
 if p.stat().st_size>4000000:raise SystemExit('Oversized notice: '+str(p))
 text=p.read_text(encoding='utf-8',errors='strict');assert text.strip(),p
 name=p.relative_to(r).as_posix()
 parts.append('<h2 id="notice'+str(i)+'">'+html.escape(name)+'</h2><p>'+html.escape(text).replace('\n','<br/>')+'</p>')
(r/'data'/'licences.html').write_text('<html><body>'+''.join(parts)+'</body></html>',encoding='utf-8')
(r/'data'/'licences.html').chmod(0o644)
print('About licence page generated from',len(files),'shipped notices')
