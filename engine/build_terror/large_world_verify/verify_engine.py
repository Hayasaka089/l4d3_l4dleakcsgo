from pathlib import Path
import re,subprocess,concurrent.futures
p=Path('build_terror/x64/Release/engine (Terror).tlog/CL.command.1.tlog'); lines=p.read_text(encoding='utf-16').splitlines(); names={'SPATIALPARTITION.CPP','MODELLOADER.CPP','CMODEL_BSP.CPP','CMODEL.CPP'}; commands={}
for i,l in enumerate(lines[:-1]):
 if l.startswith('^'):
  for part in l[1:].split('|'):
   n=Path(part).name.upper()
   if n in names: commands[n]=lines[i+1]
assert set(commands)==names,(set(commands),names)
out=Path('build_terror/large_world_verify');out.mkdir(exist_ok=True)
def run(n):
 c=commands[n]
 for pat in [r'/Yu"[^"]+"',r'/Fp"[^"]+"',r'/Fo"[^"]+"',r'/Fd"[^"]+"',r'(?<!\S)/Zi(?!\S)']: c=re.sub(pat,'',c,flags=re.I)
 rsp=out/(n+'.rsp');rsp.write_text('/Zs /Y- '+c,encoding='ascii'); log=out/(n+'.log')
 with log.open('wb') as f: r=subprocess.run(['cl.exe','@'+str(rsp)],stdout=f,stderr=subprocess.STDOUT)
 print(n,r.returncode,flush=True)
 if r.returncode: print(log.read_text(errors='replace')[-4500:],flush=True)
 return r.returncode
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool: result=list(pool.map(run,sorted(names)))
raise SystemExit(any(result))
