"""Compare real ghost input on the same BSP lane in Steam L4D2 and L4D3.

An authored c1m4_atrium spawn is only a candidate. Both games must independently
trace a clear lane and grounded endpoints before measuring. Repositioning is
diagnostic; all measured movement is from real +forward/+speed/+duck/+jump.
No writes to ghost flags, movement ConVars, speeds, or score state.
"""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import time

import probe_terror_gameplay as common

STEAM=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
NUM=r'[-+\d.eE]+'
MAP='c1m4_atrium'
MASK=0x8242420b-0x100000000
# Origins of actual info_survivor_position entities in c1m4_atrium BSP.
ANCHORS=[(-4608,-3768,1),(-4193.58,-3651.88,5.15399),(-4323,-3644.11,5.15399)]


def ensure_idle():
    rows=csv.reader(subprocess.check_output(['tasklist','/FO','CSV','/NH'],text=True,errors='replace').splitlines())
    busy=[r[:2] for r in rows if r and r[0].lower() in ('left4dead2.exe','left4dead3.exe','left4dead3_x86.exe','cl.exe','link.exe')]
    if busy:
        raise RuntimeError('Another game or build is active: '+str(busy))
    if any(r and r[0].lower()=='msbuild.exe' for r in rows):
        # The IDE keeps idle reusable build nodes alive after successful links.
        # Never stop them; admit read-only gameplay only if all are reusable,
        # childless, and unchanged across two independent CPU samples.
        ps = r'''$ErrorActionPreference='Stop'; $nodes=@(Get-CimInstance Win32_Process -Filter "Name='MSBuild.exe'"); if($nodes | Where-Object {$_.CommandLine -notmatch '/nodemode:1' -or $_.CommandLine -notmatch '/nodeReuse:true'}){exit 1}; $ids=@($nodes.ProcessId); if(Get-CimInstance Win32_Process | Where-Object {$ids -contains $_.ParentProcessId}){exit 2}; $a=@{}; Get-Process MSBuild -ErrorAction SilentlyContinue | ForEach-Object {$a[$_.Id]=$_.CPU}; Start-Sleep -Seconds 2; $b=@(Get-Process MSBuild -ErrorAction SilentlyContinue); if($b.Count -ne $a.Count -or ($b | Where-Object {!$a.ContainsKey($_.Id) -or $_.CPU -ne $a[$_.Id]})){exit 3}; if(Get-Process left4dead2,left4dead3,left4dead3_x86,cl,link -ErrorAction SilentlyContinue){exit 4}; if(Get-CimInstance Win32_Process | Where-Object {$ids -contains $_.ParentProcessId}){exit 5}'''
        if subprocess.run(['powershell','-NoProfile','-Command',ps],capture_output=True).returncode:
            raise RuntimeError('MSBuild activity or non-reusable build nodes detected')


def run(native, label, lane=None, isolated=False):
    ensure_idle()
    tag=secrets.token_hex(6)
    root=STEAM if native else common.GAME
    game=root/('left4dead2' if native else 'left4dead3')
    exe=root/('left4dead2.exe' if native else 'left4dead3.exe')
    name=label+('_steam' if native else '_port')
    out=common.OUT/name
    out.mkdir(exist_ok=False)
    log=game/('console.log' if native else 'parity_motion_'+tag+'.log')
    common.LOG=log
    previous=log.read_bytes() if log.exists() else b''
    ports,held=common.reserve_ports()
    server,client,console=ports
    password=secrets.token_hex(24)
    cmd=[str(exe),'-game','left4dead2' if native else str(game),'-novid','-windowed','-w','800','-h','600','-console','-condebug','-port',str(server),'+clientport',str(client),'-netconport',str(console),'-netconpassword',password,'+sv_lan','1']
    if native:
        cmd+=['+mp_gamemode','versus','+map',MAP]
    else:
        cmd+=['-terror_pause_probe','+con_logfile',log.name]
    result={'native':native,'map':MAP,'resolution':[800,600],'samples':{},'traces':[],'captures':[],'isolated_diagnostic':isolated}
    for module in ('client','server'):
        result[module+'_sha256']=hashlib.sha256((game/'bin'/('' if native else 'x64')/(module+'.dll')).read_bytes()).hexdigest()
    peer=proc=None
    def offset():
        return log.stat().st_size if log.exists() else 0
    def send(command):
        peer.send(command)
    def query(command, pattern, timeout=8):
        start=offset()
        send(command)
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            if proc.poll() is not None:
                raise RuntimeError('Owned process exited '+str(proc.returncode))
            match=re.search(pattern,common.read_since(start),re.M)
            if match:
                return match
            time.sleep(.05)
        raise RuntimeError('Missing response: '+pattern)
    def capture(label):
        filename='parity_motion_'+tag+'_'+label
        send('jpeg '+filename+' 95')
        for _ in range(40):
            files=list((game/'screenshots').glob(filename+'*.jpg'))
            if files and files[0].stat().st_size:
                dest=out/(label+'.jpg'); shutil.copy2(files[0],dest); result['captures'].append(str(dest)); return
            time.sleep(.1)
        raise RuntimeError('No rendered screenshot: '+label)
    def vector(v):
        return 'Vector('+','.join(f'{x:.3f}' for x in v)+')'
    def trace(a,b,mask=MASK):
        send('script ::pt <- {start='+vector(a)+',end='+vector(b)+',mask='+str(mask)+',ignore=pg}')
        send('script TraceLine(pt)')
        m=query('script printl("PM_TRACE "+pt.fraction+" "+pt.pos.z)',r'PM_TRACE ('+NUM+r') ('+NUM+r')')
        record=dict(start=a,end=b,fraction=float(m[1]),hit_z=float(m[2]))
        result['traces'].append(record)
        return record
    def clear_lane(origin,yaw):
        # Low and high ray sweeps at center and both hull edges. This is a
        # preliminary geometry test, not a substitute for the real moving hull.
        theta=math.radians(yaw); direction=(math.cos(theta),math.sin(theta))
        base=trace((origin[0],origin[1],origin[2]+60),(origin[0],origin[1],origin[2]-24))
        if not 0<base['fraction']<1:
            return None
        z=base['hit_z']+2
        for height in (20,60):
            for side in (0,-16,16):
                a=(origin[0]-direction[1]*side,origin[1]+direction[0]*side,z+height)
                b=(a[0]+direction[0]*550,a[1]+direction[1]*550,a[2])
                if trace(a,b)['fraction']<.995:
                    return None
        for dist in (128,256,384,512):
            x=origin[0]+direction[0]*dist; y=origin[1]+direction[1]*dist
            floor=trace((x,y,z+32),(x,y,z-20))
            if not 0<floor['fraction']<1 or abs(floor['hit_z']-base['hit_z'])>4:
                return None
        return dict(origin=[origin[0],origin[1],z],yaw=yaw,authored_origin=list(origin),length=550)
    def sample(label,detail=False):
        m=query('script pmSample()',r'PM_MOTION '+r' '.join('('+NUM+')' for _ in range(7))+r' (true|false) (\d+) (\d+) (\d+) ('+NUM+r')')
        v=[float(x) for x in m.groups()[:7]]
        s=dict(time=v[0],origin=v[1:4],velocity=v[4:7],speed2d=math.hypot(*v[4:6]),ghost=m[8]=='true',buttons=int(m[9]),entity=int(m[10]),zombie_class=int(m[11]),maxspeed=float(m[12]))
        result['samples'][label]=s
        if not s['ghost']:
            raise RuntimeError('Ghost ownership/state changed at '+label+': '+str(s))
        if detail:
            g=query('script printl("PM_STATE "+pg.IsGhost()+" "+NetProps.GetPropInt(pg,"m_fFlags")+" "+NetProps.GetPropFloat(pg,"m_flMaxspeed"))',r'PM_STATE (true|false) (\d+) ('+NUM+r')')
            s.update(ghost=g[1]=='true',flags=int(g[2]),maxspeed=float(g[3]))
            send('script ::pmins <- NetProps.GetPropVector(pg,"m_Collision.m_vecMins")')
            send('script ::pmaxs <- NetProps.GetPropVector(pg,"m_Collision.m_vecMaxs")')
            h=query('script printl("PM_HULL "+pmins.z+" "+pmaxs.z)',r'PM_HULL ('+NUM+r') ('+NUM+r')')
            s['hull_z']=[float(h[1]),float(h[2])]
            q=query('script printl("PM_ADMISSION "+NetProps.GetPropInt(pg,"m_ghostSpawnState"))',r'PM_ADMISSION (\d+)')
            s['spawn_state']=int(q[1])
        result['samples'][label]=s
        return s
    def reset(chosen):
        send('-forward; -speed; -duck; -jump; -attack')
        # A live bot can push the ghost during the diagnostic reset. Retry
        # the original coordinate rather than accepting a different lane.
        for attempt in range(3):
            send('script pg.SetOrigin('+vector(chosen['origin'])+')')
            send('script pg.SetVelocity(Vector(0,0,0))')
            send('setang 0 '+str(chosen['yaw'])+' 0')
            time.sleep(.45)
            s=sample('reset'+str(len(result['samples'])),True)
            if math.dist(s['origin'],chosen['origin'])<=12 and s['ghost'] and s['speed2d']<=5:
                return s
        raise RuntimeError('Failed grounded ghost reposition: '+str(s))
    def trial(chosen,label,keys,duration):
        base=reset(chosen)
        send('; '.join('+'+k for k in keys))
        try:
            deadline=time.monotonic()+duration
            i=0
            while time.monotonic()<deadline:
                sample(label+str(i)); i+=1
            active=sample(label+'_active',True)
        finally:
            send('; '.join('-'+k for k in keys))
        for i in range(4):
            sample(label+'_release'+str(i))
        stopped=sample(label+'_stop',True)
        return dict(start=base,active=active,stopped=stopped)
    try:
        with (out/'stdout.log').open('wb') as stdout:
            for s in held:s.close()
            ensure_idle()
            proc=subprocess.Popen(cmd,cwd=root,stdout=stdout,stderr=subprocess.STDOUT)
            result['pid']=proc.pid
            if not common.wait_for_owned_listener(proc,console,90):
                raise RuntimeError('Owned netconsole unavailable')
            peer=common.PersistentConsole(password,console,proc)
            if not native:
                for _ in range(30):
                    try:query('gameui_print_state',r'basepanel=ready',3);break
                    except RuntimeError:time.sleep(.4)
                else:raise RuntimeError('Port GameUI unavailable')
                send('terror_pause_probe_start versus LAN '+MAP)
            for _ in range(40):
                send('sv_cheats 1')
                try:
                    query('script if(GetListenServerHost()!=null) printl("PM_HOST "+NetProps.GetPropInt(GetListenServerHost(),"m_iTeamNum"))',r'PM_HOST \d+',2)
                    break
                except RuntimeError:time.sleep(.5)
            else:raise RuntimeError('Listen host not available')
            send('sv_cheats 1; sb_all_bot_game 1; gameui_hide; hideconsole')
            send('-attack; -attack2; -use; -forward; -back; -moveleft; -moveright; -speed; -duck; -jump')
            if isolated:
                send('sb_stop 1')
            send('script ::pmEvents <- { OnGameEvent_player_spawn = function(e) { printl("PM_EVENT spawn "+Time()+" "+e.userid) }, OnGameEvent_player_death = function(e) { printl("PM_EVENT death "+Time()+" "+e.userid) }, OnGameEvent_player_bot_replace = function(e) { printl("PM_EVENT player_bot_replace "+Time()+" "+e.player+" "+e.bot) }, OnGameEvent_bot_player_replace = function(e) { printl("PM_EVENT bot_player_replace "+Time()+" "+e.player+" "+e.bot) } }')
            send('script __CollectGameEventCallbacks(pmEvents)')
            send('director_force_versus_start; cmd jointeam 3')
            for _ in range(40):
                send('script ::pg <- GetListenServerHost()')
                try:
                    m=query('script if(pg!=null) printl("PM_GHOST "+pg.IsGhost())',r'PM_GHOST (true|false)',2)
                    if m[1]=='true':break
                except RuntimeError:pass
                time.sleep(.5)
            else:raise RuntimeError('Real ghost entry failed')
            result['ghost_entry']=True
            # Controlled measurement only: prevent materialization through the
            # existing Director admission rule, without writing ghost flags.
            # Both games use this same condition; default restored before quit.
            if isolated:
                send('director_no_specials 1')
            send('script ::pmSample <- function() { local o=pg.GetOrigin(); local v=pg.GetVelocity(); printl("PM_MOTION "+Time()+" "+o.x+" "+o.y+" "+o.z+" "+v.x+" "+v.y+" "+v.z+" "+pg.IsGhost()+" "+pg.GetButtonMask()+" "+pg.GetEntityIndex()+" "+pg.GetZombieType()+" "+NetProps.GetPropFloat(pg,"m_flMaxspeed")) }')
            capture('entry')
            # Select lane in retail; port independently validates exactly the
            # same authored origin and yaw. No speed conclusions if blocked.
            chosen=None
            if lane:
                chosen=clear_lane(lane['authored_origin'],lane['yaw'])
                if chosen and math.dist(chosen['origin'],lane['origin'])>4:
                    raise RuntimeError('Different floor geometry in paired lane')
            else:
                for anchor in ANCHORS:
                    for yaw in (0,90,180,270):
                        chosen=clear_lane(anchor,yaw)
                        if chosen:break
                    if chosen:break
            if not chosen:raise RuntimeError('No verified unobstructed 550-unit lane')
            result['lane']=chosen
            reset(chosen); capture('lane')
            result['trials']={}
            for label,keys,duration in [('walk',['forward'],.65),('sprint',['forward','speed'],.65),('duck',['forward','duck'],.65),('jump',['forward','jump'],.65)]:
                result['trials'][label]=trial(chosen,label,keys,duration)
            # Capture client getpos readback separately from authoritative server
            # sample; it does not establish per-command prediction correction.
            start=offset(); send('getpos_exact'); time.sleep(.4)
            result['client_position_readback']=common.read_since(start)
            reset(chosen); send('+showscores'); time.sleep(.3); capture('scores'); send('-showscores')
            result['motion_completed']=True
    except Exception as exc:
        result['error']=str(exc)
    finally:
        if proc is not None:
            result['exit_before_cleanup']=proc.poll()
            if proc.poll() is None:
                try:
                    if peer:
                        if isolated:send('director_no_specials 0; sb_stop 0')
                        send('-forward; -speed; -duck; -jump; -showscores; quit')
                    proc.wait(timeout=10)
                except Exception:
                    proc.terminate();proc.wait(timeout=15)
        if peer:peer.close()
        if log.exists():
            data=log.read_bytes()
            if data.startswith(previous):data=data[len(previous):]
            (out/'console.log').write_bytes(data)
        (out/'result.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,ensure_ascii=True))
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--label',default='ghost_motion_'+secrets.token_hex(4))
    parser.add_argument('--native-only',action='store_true')
    parser.add_argument('--port-only',action='store_true')
    parser.add_argument('--lane-from',type=Path)
    parser.add_argument('--isolated',action='store_true',help='Stop survivor bots and gate materialization using DirectorNoSpecials during measurement only')
    args=parser.parse_args()
    lane=json.loads(args.lane_from.read_text())['lane'] if args.lane_from else None
    results=[]
    if not args.port_only:
        native=run(True,args.label,lane,args.isolated); results.append(native); lane=native.get('lane',lane)
    if not args.native_only:
        results.append(run(False,args.label,lane,args.isolated))
    return int(not all(r.get('motion_completed') for r in results))


if __name__=='__main__':
    raise SystemExit(main())
