from pathlib import Path
import subprocess, concurrent.futures
root=Path.cwd()/'build_terror/apocalypse_verify'
names=['NAV_MESH.CPP','NAV_AREA.CPP','NAV_GENERATE.CPP','NAV_NODE.CPP','NAV_SIMPLIFY.CPP','TERRORNAV.CPP','TERRORPLAYER.CPP','DIRECTOR.CPP']
def run(n):
 p=root/(n+'.rsp'); assert p.exists(),p
 with (root/(n+'.final.log')).open('wb') as f: r=subprocess.run(['cl.exe','@'+str(p)],stdout=f,stderr=subprocess.STDOUT)
 print(n,'exit',r.returncode,flush=True)
 if r.returncode: print((root/(n+'.final.log')).read_text(errors='replace')[-3000:],flush=True)
 return r.returncode
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool: result=list(pool.map(run,names))
raise SystemExit(any(result))

