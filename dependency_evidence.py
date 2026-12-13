#!/usr/bin/env python3
"""Record exact SDK RPMs, direct ELF linkage and installed licence candidates.
No ldd or execution of binaries. This is an inventory, not a complete SBOM.
"""
import json, pathlib, subprocess, sys, re
root=pathlib.Path(sys.argv[1]);rpm=sys.argv[2]
def command(*args):return subprocess.check_output(args,text=True,stderr=subprocess.DEVNULL)
files=[]
for p in sorted(root.rglob('*')):
    if p.is_symlink() or not p.is_file():continue
    with p.open('rb') as f:
        if f.read(4)!=b'\x7fELF':continue
    text=command('readelf','-dW',str(p)); needed=re.findall(r'\(NEEDED\).*?\[(.*?)\]',text); runpath=re.findall(r'\((?:RPATH|RUNPATH)\).*?\[(.*?)\]',text)
    files.append({'file':p.relative_to(root).as_posix(),'needed':needed,'rpath':runpath})
    if any(any(x.startswith(('/Users/','/home/','/build/','/tmp/')) for x in r.split(':')) for r in runpath):raise SystemExit('Unsafe build-host RPATH in staged ELF')
packages=command('rpm','-qa','--qf','%{NAME}\t%{EPOCH}\t%{VERSION}\t%{RELEASE}\t%{ARCH}\t%{SOURCERPM}\t%{LICENSE}\n').splitlines()
print(json.dumps({'elf':files,'rpm_requires':command('rpm','-qpR',rpm).splitlines(),'sdk_rpm_inventory':sorted(packages),'limitations':'SDK RPMs include tools not linked into AtlasFish. DT_NEEDED is direct dynamic linkage, not static or transitive dependencies. Review source pins, build link inputs, bundled speech assets and vendor advisories separately.'},indent=2))
