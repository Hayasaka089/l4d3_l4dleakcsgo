"""Owned C1M4 Scavenge authored SpawnItem and genuine +use acquisition. Requires the same live entity handle and owner; no granted weapons or synthetic events."""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as common


def run(root: Path, startup_timeout: int):
    common.require_exclusive_game_session(root)
    game = root / 'left4dead3'
    tag = 'scavenge_spawn_pickup_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m4_atrium', 'mode': 'scavenge',
              'source': 'porting/l4d2_maps/sources/c1m4_atrium.vmf',
              'vmf_spawner_count': 35,
              'selected_vmf_spawner_id': 943139,
              'selected_vmf_origin': [-6148, -3401, 291.469],
              'synthetic_event': False,
              'inputs_injected': True, 'score_injected': False, 'giveitem_used': False,
              'samples': {}, 'checks': {}, 'errors': []}
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game/'cfg'/n for n in ('config.cfg', 'video.txt', 'video.cfg'))}
    held = []
    proc = conn = None
    common.LOG = log

    def send(command):
        if ';' in command:
            raise ValueError('Command separator disallowed')
        common.require_owned_listener(proc, net_port)
        conn.send(command)

    def query(label, expression, limit=10):
        mark = log.stat().st_size if log.exists() else 0
        nonce = 'AS_' + secrets.token_hex(8)
        send('script printl("'+nonce+' "+('+expression+'))')
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Game exited at '+label)
            match = re.search(r'^'+nonce+r' ([^\r\n]*)\r?$', common.read_since(mark), re.M)
            if match:
                value = match[1].strip()
                report['samples'][label] = value
                return value
            time.sleep(.1)
        raise RuntimeError('No script value returned: '+label)

    def check(label, condition):
        report['checks'][label] = bool(condition)
        if not condition:
            report['errors'].append('Contract failed: '+label)

    try:
        for kind in ('client', 'server'):
            report[kind+'_sha256'] = hashlib.sha256((game/'bin/x64'/(kind+'.dll')).read_bytes()).hexdigest()
        (server_port, client_port, net_port), held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed',
               '-w', '640', '-h', '480', '-console', '-condebug', '-port', str(server_port),
               '+clientport', str(client_port), '-netconport', str(net_port),
               '-netconpassword', password, '+con_logfile', log.name, '+sv_lan', '1',
               '+sv_cheats', '1', '+scavenge_round_setup_time', '60', '+scavenge_round_initial_time',
               '180', '+scavenge_round_restart_delay', '60',
               '+mp_gamemode', 'scavenge', '+map', 'c1m4_atrium']
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, net_port, startup_timeout):
                raise RuntimeError('No owned netconsole')
            conn = common.PersistentConsole(password, net_port, proc)
            deadline = time.monotonic() + startup_timeout
            while time.monotonic() < deadline:
                try:
                    session = query('session', 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode() : "pending"', 3)
                    if session == 'c1m4_atrium scavenge':
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.25)
            else:
                raise RuntimeError('Scavenge session not initialized')

            send("sv_cheats 1")
            send("gameui_hide")
            send("hideconsole")
            send('script ::pkHost <- GetListenServerHost()')
            send('script ::pkRules <- Entities.FindByClassname(null,"terror_gamerules")')
            def require(label, expr):
                ok=query(label,expr)=="true"
                check(label,ok)
                if not ok:
                    raise RuntimeError("Precondition failed: "+label)
            require("survivor_host", 'pkHost!=null && pkRules!=null && pkHost.GetTeam()==2 && !pkHost.IsDead() && !pkHost.IsIncapacitated()')
            if float(query("round_start_before",'NetProps.GetPropFloat(pkRules,"m_flRoundStartTime")'))==0:
                send("scavenge_start")
            deadline=time.monotonic()+20
            while time.monotonic()<deadline:
                if float(query("round_start",'NetProps.GetPropFloat(pkRules,"m_flRoundStartTime")'))>0:
                    break
                time.sleep(.2)
            else:
                raise RuntimeError("Round did not start")
            require("round_active",'NetProps.GetPropFloat(pkRules,"m_flRoundEndTime")==0')
            # Original map VMF contains weapon_scavenge_item_spawn with
            # gascan001a.mdl; SpawnItem creates weapon_gascan and attaches
            # m_hScavengeItemSpawner. Compare both sides if accessible;
            # otherwise explicit authored SpawnItem + new entity identity.
            def enumerate_class(cls, label):
                result=[]
                send(f'script ::pkCursor <- Entities.FindByClassname(null,"{cls}")')
                for i in range(256):
                    if query(label+"_present","pkCursor!=null")!="true":
                        return result
                    raw=query(label+"_entity",'pkCursor.GetEntityIndex()+" "+pkCursor.GetOrigin().x+" "+pkCursor.GetOrigin().y+" "+pkCursor.GetOrigin().z+" "+(pkCursor.GetOwnerEntity()==null ? -1 : pkCursor.GetOwnerEntity().GetEntityIndex())')
                    index,x,y,z,owner=raw.split()
                    result.append(dict(index=int(index),origin=[float(x),float(y),float(z)],owner=int(owner)))
                    send(f'script ::pkCursor=Entities.FindByClassname(pkCursor,"{cls}")')
                raise RuntimeError("Entity enumeration exceeded bound: "+cls)
            report["spawners"]=enumerate_class("weapon_scavenge_item_spawn","spawners")
            report["initial_cans"]=enumerate_class("weapon_gascan","initial_cans")
            if not report["spawners"]:
                raise RuntimeError("No authored weapon_scavenge_item_spawn found")
            # Match the actual authored spawner by VMF id 943139's position,
            # not by enumeration order. Its authored name is
            # scavenge_gascans_spawn, with NO OnItemPickedUp connection.
            # Do not confuse it with the alternative gascans_scavenge group.
            import math
            matches=[v for v in report["spawners"]
                     if math.dist(v["origin"], report["selected_vmf_origin"]) < 1.0]
            if len(matches)!=1:
                raise RuntimeError("Authored VMF spawner 943139 missing or ambiguous")
            chosen=matches[0]
            send(f'script ::pkSpawner <- EntIndexToHScript({chosen["index"]})')
            require("authored_spawner_identity",
                    'pkSpawner!=null && pkSpawner.GetClassname()=="weapon_scavenge_item_spawn" && pkSpawner.GetName()=="scavenge_gascans_spawn"')
            report["authored_spawner_output_count"]=query(
                "spawner_output_count",
                'EntityOutputs.GetNumElements(pkSpawner,"OnItemPickedUp")')
            report["selected_spawner"]=chosen
            report["spawner_handle_metadata"]=query("spawner_handle_type",'NetProps.GetPropType(pkSpawner,"DataMap.m_hSpawnedItem")==null ? "missing" : NetProps.GetPropType(pkSpawner,"DataMap.m_hSpawnedItem")')
            send('script ::pkLinked <- NetProps.GetPropEntity(pkSpawner,"DataMap.m_hSpawnedItem")')
            report["forward_link"]=query("forward_link",'pkLinked==null ? -1 : pkLinked.GetEntityIndex()')
            report["explicit_spawnitem"]=True
            send('script EntFireByHandle(pkSpawner,"SpawnItem","",0,null,null)')
            time.sleep(.4)
            report["post_spawn_cans"]=enumerate_class("weapon_gascan","post_spawn_cans")
            old={v["index"] for v in report["initial_cans"]}
            candidates=[v for v in report["post_spawn_cans"] if v["index"] not in old and v["owner"]==-1 and math.dist(v["origin"],chosen["origin"])<=64]
            report["new_nearby_unowned_candidates"]=candidates
            if len(candidates)!=1:
                raise RuntimeError("Cannot prove unique authored spawn: "+str(len(candidates))+" new unowned nearby cans")
            selected=candidates[0]
            report["selected_can"]=selected
            send(f'script ::pkCan <- EntIndexToHScript({selected["index"]})')
            require("selected_handle_live",'pkCan!=null && pkCan.GetClassname()=="weapon_gascan" && pkCan.GetOwnerEntity()==null')
            send('script ::pkBack <- NetProps.GetPropEntity(pkCan,"DataMap.m_hScavengeItemSpawner")')
            send('script ::pkLinked=NetProps.GetPropEntity(pkSpawner,"DataMap.m_hSpawnedItem")')
            report["post_spawn_forward_link"]=query("post_forward_link",'pkLinked==null ? -1 : pkLinked.GetEntityIndex()')
            report["post_spawn_reverse_link"]=query("post_reverse_link",'pkBack==null ? -1 : pkBack.GetEntityIndex()')
            report["provenance"]="explicit authored SpawnItem, unique new unowned entity near spawner"
            if query("reverse_matches","pkBack==pkSpawner")=="true":
                report["provenance"]+="; reverse EHANDLE confirmed"
            if query("forward_matches","pkLinked==pkCan")=="true":
                report["provenance"]+="; forward EHANDLE confirmed"
            def vector(label,expr):
                return tuple(map(float,query(label,f'({expr}).x+" "+({expr}).y+" "+({expr}).z').split()))
            def aim(dx,dy):
                pos=vector("can_origin","pkCan.GetOrigin()")
                origin=vector("host_origin","pkHost.GetOrigin()")
                eye=vector("host_eye","pkHost.EyePosition()")
                # Gascan origin is near the floor; stand next to the can and
                # look down at it rather than placing feet below the floor.
                z=pos[2]+4
                send(f'script pkHost.SetOrigin(Vector({pos[0]+dx},{pos[1]+dy},{z}))')
                time.sleep(.25)
                eye=vector("actual_eye","pkHost.EyePosition()")
                pos=vector("actual_can_origin","pkCan.GetOrigin()")
                x,y,z=[p-e for p,e in zip(pos,eye)]
                pitch=-math.degrees(math.atan2(z,math.hypot(x,y)))
                yaw=math.degrees(math.atan2(y,x))
                send(f"setang {pitch:.5f} {yaw:.5f} 0")
                time.sleep(.15)
                return dict(offset=[dx,dy],eye=eye,can=pos,distance=math.sqrt(x*x+y*y+z*z),pitch=pitch,yaw=yaw)
            def transferred():
                return query("same_handle_owner",'pkCan!=null && pkCan.GetOwnerEntity()==pkHost && pkHost.GetActiveWeapon()==pkCan')=="true"
            report["pickup_attempts"]=[]
            for dx,dy in ((30,0),(-30,0),(0,30),(0,-30),(20,20),(-20,-20)):
                if transferred():
                    break
                require("can_still_unowned",'pkCan!=null && pkCan.GetOwnerEntity()==null')
                attempt=aim(dx,dy)
                report["pickup_attempts"].append(attempt)
                send("+use")
                try:
                    deadline=time.monotonic()+1.5
                    while time.monotonic()<deadline:
                        attempt["buttons"]=query("buttons","pkHost.GetButtonMask()")
                        if transferred():
                            break
                        time.sleep(.1)
                finally:
                    send("-use")
                if transferred():
                    break
            report["final_can_owner"]=query("final_owner",'pkCan==null || pkCan.GetOwnerEntity()==null ? -1 : pkCan.GetOwnerEntity().GetEntityIndex()')
            report["final_active_weapon"]=query("final_active",'pkHost.GetActiveWeapon()==null ? -1 : pkHost.GetActiveWeapon().GetEntityIndex()')
            report["host_index"]=query("host_index","pkHost.GetEntityIndex()")
            check("same_handle_transferred",transferred())
            check("same_entity_index",report["final_active_weapon"]==str(selected["index"]))
            check("owner_is_host",report["final_can_owner"]==report["host_index"])
            report["scope_limitation"]="Physical pickup only; pour not exercised by this probe."
            report['success'] = all(report['checks'].values()) and not report['errors']
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            try:
                if conn:
                    send('quit')
                    proc.wait(timeout=10)
            except Exception as exc:
                report['cleanup_warning'] = str(exc)
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn:
            conn.close()
        if proc and proc.poll() is not None:
            try:
                common.require_exclusive_game_session(root)
                for path, data in configs.items():
                    if data is None:
                        if path.exists():
                            path.unlink()
                    elif not path.exists() or path.read_bytes() != data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None) != data:
                        raise RuntimeError('Config restoration failed: '+str(path))
                report['config_restored'] = True
            except Exception as exc:
                report['errors'].append('Config restore: '+str(exc))
        common.LOG = old_log
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
        report['exit_code'] = proc.poll() if proc else None
        report['success'] = report['success'] and not report['errors'] and report.get('config_restored', False)
        (out/'report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print(out/'report.json', flush=True)
    return report['success']


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root', type=Path, default=common.GAME)
    parser.add_argument('--startup-timeout', type=int, default=100)

    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout) else 1)
