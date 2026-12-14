from pathlib import Path
import re, subprocess, os, concurrent.futures
root=Path.cwd()
tlog=root/'build_terror/x64/Release/server (Terror).tlog/CL.command.1.tlog'
if not tlog.exists(): tlog=root/'build_terror/apocalypse_server_x64/server (Terror).tlog/CL.command.1.tlog'
lines=tlog.read_text(encoding='utf-16').splitlines()
names={'TERRORPLAYER.CPP','TERRORPLAYERTHINKS.CPP','DIRECTOR.CPP','TONGUESERVER.CPP','LEDGEGRAB.CPP','BOOMERVOMITONVICTIM.CPP','HUNTERLUNGEATVICTIM.CPP','JOCKEYLEAP.CPP','CHARGERCHARGEATVICTIM.CPP','TERRORSHARED.CPP','DIRECTOR_ITEMMANAGER.CPP','ZOMBIEBOTLOCOMOTION.CPP'}
commands={}
for n,l in enumerate(lines[:-1]):
    if l.startswith('^') and '|' not in l and Path(l[1:]).name.upper() in names:
        commands[Path(l[1:]).name.upper()]=lines[n+1]
print('Found:',sorted(commands),flush=True)
assert len(commands)==len(names)
out=root/'build_terror/apocalypse_verify'
out.mkdir(exist_ok=True)
def run(item):
    name,c=item
    c=re.sub(r'/Yu"[^"]+"','/Y-',c,flags=re.I)
    c=re.sub(r'/Fp"[^"]+"','',c,flags=re.I)
    c=re.sub(r'/Fo"[^"]+"','',c,flags=re.I)
    c=re.sub(r'/Fd"[^"]+"','',c,flags=re.I)
    c=re.sub(r'(?<!\S)/Zi(?!\S)','',c,flags=re.I)
    rsp=out/(name+'.rsp')
    rsp.write_text('/Zs '+c,encoding='ascii')
    log=out/(name+'.log')
    with log.open('wb') as f:
        r=subprocess.run(['cl.exe','@'+str(rsp)],stdout=f,stderr=subprocess.STDOUT)
    print(name,'exit',r.returncode,flush=True)
    if r.returncode: 
        for l in log.read_text(errors='replace').splitlines():
            if 'error ' in l.lower() or 'fatal error' in l.lower(): print(l,flush=True)
    return r.returncode
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
    results=list(pool.map(run,commands.items()))
raise SystemExit(any(results))


