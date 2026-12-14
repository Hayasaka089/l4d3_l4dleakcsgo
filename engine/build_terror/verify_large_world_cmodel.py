from pathlib import Path
import re,subprocess
p=Path('build_terror/x64/Release/engine (Terror).tlog/CL.command.1.tlog'); lines=p.read_text(encoding='utf-16').splitlines()
for i,l in enumerate(lines[:-1]):
 if l.startswith('^') and Path(l[1:]).name.upper()=='CMODEL.CPP':
  c=lines[i+1]; break
else: raise RuntimeError('Missing cmodel compile command')
for pattern in [r'/Yu"[^"]+"',r'/Fp"[^"]+"',r'/Fo"[^"]+"',r'/Fd"[^"]+"',r'(?<!\S)/Zi(?!\S)']: c=re.sub(pattern,'',c,flags=re.I)
out=Path('build_terror/large_world_verify');out.mkdir(exist_ok=True);rsp=out/'cmodel.rsp';rsp.write_text('/Zs /Y- '+c,encoding='ascii');r=subprocess.run(['cl.exe','@'+str(rsp)]);raise SystemExit(r.returncode)
