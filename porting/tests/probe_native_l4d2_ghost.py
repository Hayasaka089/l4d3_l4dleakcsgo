"""Owned Steam L4D2 comparison run. No attachment to an existing session.

The death reservation and rendered frames are recorded separately from
locomotion. An obstructed spawn is not an acceleration measurement.
"""
from pathlib import Path
import csv
import hashlib
import json
import re
import secrets
import shutil
import subprocess
import time

import probe_terror_gameplay as common

ROOT=common.ROOT
STEAM=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
OUT=common.OUT

def ensure_idle():
    for name in ('left4dead2.exe','left4dead3.exe'):
        rows=csv.reader(subprocess.check_output(['tasklist','/FI','IMAGENAME eq '+name,'/FO','CSV','/NH'],text=True,errors='replace').splitlines())
        if any(row and row[0].lower()==name for row in rows):raise RuntimeError('Existing '+name+'; refusing to launch')

def main():
    ensure_idle()
    tag=secrets.token_hex(6)
    log_name='parity_native_'+tag+'.log'
    # Retail ignores con_logfile in this build; -condebug writes console.log.
    common.LOG=STEAM/'left4dead2'/'console.log'
    previous_log=common.LOG.read_bytes() if common.LOG.exists() else b''
    ports,held=common.reserve_ports()
    password=secrets.token_hex(24)
    server_port,client_port,console_port=ports
    result={'game':'Steam Left 4 Dead 2','map':'c1m4_atrium','captures':[],'samples':{},'startup':False,'death_cycle':False}
    for n in ('client','server'):
        result[n+'_sha256']=hashlib.sha256((STEAM/'left4dead2/bin'/(n+'.dll')).read_bytes()).hexdigest()
    cmd=[str(STEAM/'left4dead2.exe'),'-game','left4dead2','-novid','-windowed','-w','800','-h','600','-console','-condebug','-port',str(server_port),'+clientport',str(client_port),'-netconport',str(console_port),'-netconpassword',password,'+sv_lan','1','+mp_gamemode','versus','+map','c1m4_atrium']
    peer=None; proc=None
    with (OUT/'parity_native_l4d2_ghost.stdout.log').open('wb') as stdout:
        try:
            for s in held:s.close()
            proc=subprocess.Popen(cmd,cwd=STEAM,stdout=stdout,stderr=subprocess.STDOUT)
            result['owned_pid']=proc.pid
            if not common.wait_for_owned_listener(proc,console_port,60):raise RuntimeError('Retail owned netconsole not ready')
            peer=common.PersistentConsole(password,console_port,proc)
            send=peer.send
            for i in range(35):
                start=common.LOG.stat().st_size if common.LOG.exists() else 0
                send('sv_cheats 1')
                send('script if(GetListenServerHost()!=null) printl("PARITY_NATIVE_HOST "+NetProps.GetPropInt(GetListenServerHost(),"m_iTeamNum"))')
                if common.wait_for(start,'PARITY_NATIVE_HOST ',2,proc):break
                time.sleep(.5)
            else:raise RuntimeError('Retail local host not initialized')
            result['startup']=True
            send('sv_cheats 1; sb_all_bot_game 1; gameui_hide; hideconsole')
            def sample(label):
                start=common.LOG.stat().st_size
                send('script ::pg <- GetListenServerHost()')
                send('script if(pg!=null) printl("PARITY_NATIVE '+label+' "+Time()+" "+NetProps.GetPropInt(pg,"m_iTeamNum")+" "+pg.GetHealth()+" "+pg.IsGhost())')
                send('script ::pr <- Entities.FindByClassname(null,"terror_player_manager")')
                send('script if(pg!=null && pr!=null) printl("PARITY_NATIVE_EXTRA '+label+' "+NetProps.GetPropFloatArray(pr,"m_flBecomeGhostAt",pg.GetEntityIndex())+" "+NetProps.GetPropInt(pg,"m_iObserverMode")+" "+pg.GetVelocity().Length())')
                if not common.wait_for(start,'PARITY_NATIVE_EXTRA '+label+' ',8,proc):raise RuntimeError('Retail sample missing '+label)
                data=common.read_since(start)
                a=re.search(r'PARITY_NATIVE '+label+r' ([\d.eE+-]+) (\d+) (-?\d+) (true|false)',data)
                b=re.search(r'PARITY_NATIVE_EXTRA '+label+r' ([\d.eE+-]+) (\d+) ([\d.eE+-]+)',data)
                if not a or not b:raise RuntimeError('Malformed native sample '+label)
                value=dict(time=float(a[1]),team=int(a[2]),health=int(a[3]),ghost=a[4]=='true',deadline=float(b[1]),observer=int(b[2]),speed=float(b[3]));result['samples'][label]=value;return value
            def capture(label):
                name='parity_native_'+tag+'_'+label
                send('jpeg '+name+' 95');time.sleep(1)
                for f in (STEAM/'left4dead2/screenshots').glob(name+'*.jpg'):
                    out=OUT/f.name;shutil.copy2(f,out);result['captures'].append(str(out))
            send('director_force_versus_start; cmd jointeam 3')
            for i in range(40):
                s=sample('entry'+str(i))
                if s['team']==3 and s['ghost']:break
                time.sleep(.8)
            else:raise RuntimeError('Retail host did not enter ghost state')
            capture('ghost')
            send('+forward')
            try:
                for i in range(4):time.sleep(.25);sample('forward'+str(i))
            finally:send('-forward')
            sample('stop')
            send('+attack');time.sleep(.3);send('-attack')
            if sample('materialize')['ghost']:raise RuntimeError('Retail spawn location not eligible for materialization')
            capture('alive');send('cmd kill')
            for i in range(50):
                s=sample('death'+str(i))
                if i in (1,7,13):capture('death'+str(i))
                if s['ghost']:break
                time.sleep(.8)
            result['death_cycle']=s['ghost'] and any(x['deadline']>=0 and not x['ghost'] for k,x in result['samples'].items() if k.startswith('death'))
            capture('respawn')
        except Exception as exc:result['error']=str(exc)
        finally:
            if peer:peer.close()
            if proc:
                result['exit_before_cleanup']=proc.poll()
                if proc.poll() is None:proc.terminate();proc.wait(timeout=15)
            if common.LOG.exists():
                data=common.LOG.read_bytes()
                if data.startswith(previous_log):data=data[len(previous_log):]
                (OUT/'parity_native_l4d2_ghost.log').write_bytes(data)
            (OUT/'parity_native_l4d2_ghost.json').write_text(json.dumps(result,indent=2))
    print(json.dumps(result,ensure_ascii=True))
    return int(not result['death_cycle'] or 'error' in result)

if __name__=='__main__':raise SystemExit(main())
