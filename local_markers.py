#!/usr/bin/env python3
import os,pathlib,subprocess,sys
allowed={'newuser124531','newuser124531@users.noreply.github.com'}
generic={'root','defaultuser','nemo','agent','builder','builduser','sdk',
         '/root','/home/defaultuser','/home/nemo','/home/agent','/home/builder','/home/builduser','/home/sdk'}
values=[]
for key in ('user.name','user.email'):
    r=subprocess.run(['git','config','--global','--get',key],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,text=True)
    if r.returncode==0:values.extend(r.stdout.splitlines())
values.append(str(pathlib.Path.home()))
values.append(pathlib.Path.home().name)
values=[value for value in values if value.strip().lower() not in generic]
if os.environ.get('ATLASFISH_PRIVATE_MARKERS'):
    values.extend(pathlib.Path(os.environ['ATLASFISH_PRIVATE_MARKERS']).read_text().splitlines())
for v in sorted({x.strip() for x in values if 4<=len(x.strip())<=2048}):
    if v.lower() not in allowed and not v.lower().endswith('+newuser124531@users.noreply.github.com'):
        print(v)
