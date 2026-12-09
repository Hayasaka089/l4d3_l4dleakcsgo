"""Continue the full map queue after the active hotel pilot finishes."""
from pathlib import Path
import json, time, subprocess, sys, argparse, msvcrt, os
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'porting/l4d2_maps'
if (BASE/'PAUSED_BY_USER').exists():
    raise SystemExit('Compilation paused by user')
lock=(BASE/'queue.lock').open('a+b')
lock.seek(0); lock.write(b'0'); lock.flush(); lock.seek(0)
try: msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
except OSError: raise SystemExit('A map queue is already running')
(BASE/'queue_worker.pid').write_text(str(os.getpid()),encoding='ascii')
p=argparse.ArgumentParser(); p.add_argument('--after',type=float,default=0); p.add_argument('--only',nargs='+'); p.add_argument('--samples',type=int,choices=[1,2,4,8,16]); p.add_argument('--profile',choices=['preview','balanced','final'],default='final'); p.add_argument('--threads',type=int); p.add_argument('--install',action='store_true'); p.add_argument('--resources',choices=['auto','background','throughput'],default='auto'); a=p.parse_args()
results=BASE/'compile_results.json'
state=BASE/'queue_status.json'
if a.after:
    raise SystemExit('Legacy pilot wait removed: use the checkpointed pipeline instead')
state.write_text(json.dumps({'status':'running_selected_queue' if a.only else 'running_full_queue','maps':a.only,'samples':a.samples,'profile':a.profile,'threads':a.threads,'install':a.install,'started':time.time()},indent=2),encoding='utf-8')
with (BASE/'queue_console.log').open('ab',buffering=0) as log:
    command=[sys.executable,str(ROOT/'porting/tools/prepare_l4d2_maps.py'),'--compile']
    command+=['--profile',a.profile,'--resources',a.resources]
    if a.threads: command+=['--threads',str(a.threads)]
    if a.install: command+=['--install']
    if a.samples: command+=['--samples',str(a.samples)]
    if a.only: command+=['--only',*a.only]
    code=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT).returncode
state.write_text(json.dumps({'status':'paused_by_user' if code==2 else ('finished' if code==0 else 'finished_with_failures'),'maps':a.only,'samples':a.samples,'exit_code':code,'finished':time.time()},indent=2),encoding='utf-8')
