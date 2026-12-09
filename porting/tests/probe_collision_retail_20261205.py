"""Owned isolated c4m1 movement probe. Position setup is not a gameplay fix.

No success is inferred from command dispatch: record server positions, velocity,
ground flags and capture handles after actual movement inputs.
"""
import hashlib
import json
import math
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as h


def main():
    root = h.ROOT / 'porting/runtime_collision_retail_20261205'
    game = root / 'left4dead3'
    out = h.OUT / 'collision_retail_20261205'
    tag = 'collision_live_' + secrets.token_hex(5)
    h.require_exclusive_game_session(root, isolated_concurrent=True)
    h.LOG = game / (tag + '.log')
    ports, sockets = h.reserve_ports()
    password = secrets.token_hex(24)
    report = {'map': 'c4m1_milltown_a', 'trials': {}, 'errors': [], 'hashes': {}}
    for name in ('client.dll', 'server.dll'):
        report['hashes'][name] = hashlib.sha256((game/'bin/x64'/name).read_bytes()).hexdigest()
    script = game / 'scripts/vscripts' / (tag + '.nut')
    command_script = game / 'scripts/vscripts' / (tag + '_command.nut')
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text('''local p=GetListenServerHost();
if(p!=null){
 local o=p.GetOrigin(),v=p.GetVelocity();
 local a=NetProps.GetPropEntity(p,"m_pounceAttacker");
 printl("COL_STATE "+Time()+" "+o.x+" "+o.y+" "+o.z+" "+v.x+" "+v.y+" "+v.z+" "+NetProps.GetPropInt(p,"m_fFlags")+" "+(a!=null));
 local z=null;
 while((z=Entities.FindByClassname(z,"player"))!=null){
  if(z.GetTeam()==3){local q=z.GetOrigin();printl("COL_ZOMBIE "+z.GetEntityIndex()+" "+z.GetZombieType()+" "+q.x+" "+q.y+" "+q.z);}
 }
}
''', encoding='ascii')
    proc = conn = None

    def offset():
        return h.LOG.stat().st_size if h.LOG.exists() else 0

    def send(cmd):
        h.require_owned_listener(proc, ports[2])
        conn.send(cmd)

    def expect(pattern, start, timeout=8):
        until = time.monotonic()+timeout
        while time.monotonic()<until:
            if proc.poll() is not None:
                raise RuntimeError('Game exited: '+str(proc.returncode))
            m = re.search(pattern, h.read_since(start), re.M)
            if m:
                return m
            time.sleep(.1)
        raise RuntimeError('No evidence for '+pattern)

    def sample():
        start = offset()
        send('script_execute '+tag)
        m = expect(r'^COL_STATE ([\d.eE+\-]+) ([\d.eE+\-]+) ([\d.eE+\-]+) ([\d.eE+\-]+) ([\d.eE+\-]+) ([\d.eE+\-]+) ([\d.eE+\-]+) (\d+) (true|false)', start)
        nums = [float(v) for v in m.groups()[:7]]
        return {'time': nums[0], 'pos': nums[1:4], 'vel': nums[4:7], 'flags': int(m[8]), 'pounced': m[9]=='true', 'zombies': [s for s in h.read_since(start).splitlines() if s.startswith('COL_ZOMBIE ')]}

    def floor(x,y):
        start=offset()
        command_script.write_text('local t={start=Vector(%s,%s,260),end=Vector(%s,%s,-50),mask=33636875,ignore=GetListenServerHost()}; TraceLine(t); printl("COL_FLOOR "+t.fraction+" "+t.pos.z);'%(x,y,x,y),encoding='ascii')
        send('script_execute '+tag+'_command')
        m=expect(r'^COL_FLOOR ([\d.eE+\-]+) ([\d.eE+\-]+)', start)
        if not 0<float(m[1])<1:
            raise RuntimeError('Floor trace did not hit')
        return float(m[2])

    def trial(label,x,y,yaw,buttons,predict):
        rows=[]
        report['trials'][label]={'samples':rows,'buttons':buttons,'cl_predict_requested':predict}
        send('-forward; -duck; -jump')
        z=floor(x,y)
        send(f'setpos_exact {x} {y} {z+3}; setang_exact 0 {yaw} 0')
        time.sleep(.4)
        rows.append(sample())
        if math.dist(rows[0]['pos'][:2],[x,y])>20:
            raise RuntimeError('Position setup did not reach start')
        send(buttons)
        for _ in range(7):
            time.sleep(.24)
            rows.append(sample())
        send('-forward; -duck; -jump')
        time.sleep(.4)
        rows.append(sample())
        trial=report['trials'][label]
        trial['horizontal_displacement']=math.dist(rows[0]['pos'][:2],rows[-1]['pos'][:2])
        trial['max_height_above_start']=max(r['pos'][2] for r in rows)-rows[0]['pos'][2]
        trial['last_position']=rows[-1]['pos']
        print(label,trial['horizontal_displacement'],trial['max_height_above_start'],flush=True)

    try:
        for s in sockets:s.close()
        cmd=[str(root/'left4dead3.exe'),'-game',str(game),'-allowmultiple','-novid','-windowed','-w','800','-h','600','-console','-port',str(ports[0]),'+clientport',str(ports[1]),'-netconport',str(ports[2]),'-netconpassword',password,'+con_logfile',h.LOG.name,'+sv_lan','1','+mp_gamemode','coop','+map','c4m1_milltown_a']
        with (out/'live_stdout.log').open('wb') as f:
            proc=subprocess.Popen(cmd,cwd=root,stdout=f,stderr=subprocess.STDOUT)
        report['owned_pid']=proc.pid
        if not h.wait_for_owned_listener(proc,ports[2],40):raise RuntimeError('Owned netconsole unavailable')
        conn=h.PersistentConsole(password,ports[2],proc)
        expect(r"Initializing Director's script",0,60)
        for _ in range(20):
            start=offset();send('script if(GetListenServerHost()!=null) printl("COL_READY "+GetListenServerHost().GetTeam())')
            try:
                expect(r'^COL_READY 2\s*$',start,3);break
            except RuntimeError:
                if proc.poll() is not None:raise
        else:raise RuntimeError('No survivor host')
        send('sv_cheats 1; nb_stop 1; director_stop; sb_stop 1; engine_no_focus_sleep 0; gameui_hide; hideconsole')
        report['initial']=sample()
        # SUV nearest the actual listen host spawn: (-6536,7546,97.912).
        for label,x,y,yaw,buttons,predict in [
            ('suv_west_jump',-6666,7546,0,'+forward; +jump',1),
            ('suv_east_jump',-6406,7546,180,'+forward; +jump',1),
            ('suv_north_jump',-6536,7676,-90,'+forward; +jump',1),
            ('suv_west_duck',-6666,7546,0,'+forward; +duck',1),
        ]:
            try:trial(label,x,y,yaw,buttons,predict)
            except Exception as exc:report['errors'].append(label+': '+str(exc))
        # A genuine Hunter bot is spawned, never force a pin or alter velocity.
        # Its behavior is observational; if it does not attack, no pass is given.
        send('-forward; -duck; -jump; nb_stop 0; sb_stop 1')
        start=offset()
        command_script.write_text('local p=GetListenServerHost().GetOrigin(); printl("COL_SPAWN "+ZSpawn({type=3,pos=p+Vector(120,0,0),ang=QAngle(0,180,0)}));',encoding='ascii')
        send('script_execute '+tag+'_command')
        try:
            report['hunter_spawn']=expect(r'^COL_SPAWN (true|false|1|0)',start,5)[1]
        except Exception as exc:report['errors'].append('hunter spawn: '+str(exc))
        report['hunter_samples']=[]
        for _ in range(12):
            time.sleep(.4)
            report['hunter_samples'].append(sample())
            if report['hunter_samples'][-1]['pounced']:break
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        if proc is not None and proc.poll() is None:
            try:
                if conn:send('-forward; -duck; -jump; quit')
                proc.wait(timeout=10)
            except Exception:
                proc.terminate();proc.wait(timeout=10)
        if conn:conn.close()
        script.unlink(missing_ok=True)
        command_script.unlink(missing_ok=True)
        if h.LOG.exists():(out/'live_console.log').write_bytes(h.LOG.read_bytes())
        (out/'live_report.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
        print(json.dumps(report,indent=2),flush=True)
    return bool(report['errors'])


if __name__=='__main__':
    raise SystemExit(main())
