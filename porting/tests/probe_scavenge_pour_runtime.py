"""Real C1M4 Scavenge pour via held client use, optionally after physical authored pickup.

The default legacy probe explicitly labels GiveItem fallback. --authored-pickup
forbids GiveItem/PickupObject and proves the SAME can came from a VMF spawner,
was physically carried, then consumed by native pour and scored by the Director.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as common


def run(root: Path, startup_timeout: int, wait_overtime: bool = False,
        authored_pickup: bool = False):
    common.require_exclusive_game_session(root)
    game = root / 'left4dead3'
    tag = ('scavenge_authored_pickup_pour_' if authored_pickup else
           'scavenge_pour_overtime_' if wait_overtime else 'scavenge_pour_') + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m4_atrium', 'mode': 'scavenge',
              'source': 'porting/l4d2_maps/sources/c1m4_atrium.vmf',
              'authored_ids': [942455, 942461], 'synthetic_event': False,
              'inputs_injected': True, 'score_injected': False, 'wait_overtime': wait_overtime,
              'authored_pickup_required': authored_pickup, 'giveitem_used': False,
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
               '45' if wait_overtime else '180', '+scavenge_round_restart_delay', '60',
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
            send('script ::spHost <- GetListenServerHost()')
            send('script ::spRules <- Entities.FindByClassname(null,"terror_gamerules")')
            send('script ::spTarget <- Entities.FindByName(null,"pour_target")')
            send('script ::spBranch <- Entities.FindByName(null,"branch_gascan_used")')
            send('script ::spDirector <- Entities.FindByName(null,"@director")')
            def require(label, expr):
                if query(label, expr) != "true":
                    raise RuntimeError("Precondition: "+label)
                check(label, True)
            require("authored_entities", 'spHost!=null && spRules!=null && spTarget!=null && spBranch!=null && spDirector!=null')
            require("survivor_host", 'spHost.GetTeam()==2 && !spHost.IsDead() && !spHost.IsIncapacitated()')
            require("target_class", 'spTarget.GetClassname()=="point_prop_use_target"')
            require("director_output_authored", 'EntityOutputs.GetNumElements(spDirector,"OnTeamScored")>=2')
            require("branch_initial_false", '!NetProps.GetPropBool(spBranch,"DataMap.m_bInValue")')
            send('script ::spEvents <- {}')
            for name in ("gascan_pour_completed","gascan_pour_interrupted","gascan_pour_blocked", "begin_scavenge_overtime", "scavenge_round_halftime", "round_end"):
                send('script spEvents.OnGameEvent_'+name+' <- function(p) { printl("'+tag+' EVENT '+name+' "+("userid" in p ? p.userid : -1)+" "+Time()) }')
            send('script __CollectGameEventCallbacks(spEvents)')
            userid=int(query("host_userid","spHost.GetPlayerUserId()"))
            if float(query("round_start_before","NetProps.GetPropFloat(spRules,\"m_flRoundStartTime\")"))==0:
                send("scavenge_start")
            deadline=time.monotonic()+20
            while time.monotonic()<deadline:
                if float(query("round_start","NetProps.GetPropFloat(spRules,\"m_flRoundStartTime\")"))>0:
                    break
                time.sleep(.2)
            else:
                raise RuntimeError("Round not active")
            require("round_not_ended",'NetProps.GetPropFloat(spRules,"m_flRoundEndTime")==0')
            if authored_pickup and wait_overtime:
                # The long authored pickup setup otherwise allows a live mob
                # to attack and force-drop this specific carried item before
                # the timer expires. Suppress subsequent population early;
                # the native Scavenge clock keeps running, as previously shown.
                send("director_stop")
                report["procedural_population_suppressed"] = True
                report["procedural_population_suppressed_before_pickup"] = True
            # The new mode *requires* a genuine native SpawnItem from VMF
            # 943139, while legacy probes retain the old fallback behavior.
            send('script ::spSpawner <- null')
            send('script ::spCan <- null')
            if authored_pickup:
                report["vmf_spawner_id"] = 943139
                report["vmf_spawner_origin"] = [-6148, -3401, 291.469]
                send('script ::spSpawner=Entities.FindByClassname(null,"weapon_scavenge_item_spawn")')
                for i in range(64):
                    if query("authored_candidate_present", "spSpawner!=null") != "true":
                        break
                    if query("authored_candidate_match",
                             'spSpawner.GetName()=="scavenge_gascans_spawn" && '
                             'spSpawner.GetOrigin().x > -6149 && spSpawner.GetOrigin().x < -6147 && '
                             'spSpawner.GetOrigin().y > -3402 && spSpawner.GetOrigin().y < -3400 && '
                             'spSpawner.GetOrigin().z > 290.469 && spSpawner.GetOrigin().z < 292.469') == "true":
                        break
                    send('script ::spSpawner=Entities.FindByClassname(spSpawner,"weapon_scavenge_item_spawn")')
                require("exact_authored_spawner", 'spSpawner!=null && spSpawner.GetName()=="scavenge_gascans_spawn"')
                report["spawner_index"] = query("spawner_index", "spSpawner.GetEntityIndex()")
                # Map Director has not populated this inactive group. Prove
                # the spawned object is new, and bound to this very spawner.
                require("pre_spawn_handle_empty",
                        'NetProps.GetPropEntity(spSpawner,"DataMap.m_hSpawnedItem")==null')
                send('script EntFireByHandle(spSpawner,"SpawnItem","",0,null,null)')
                time.sleep(.4)
                send('script ::spCan=NetProps.GetPropEntity(spSpawner,"DataMap.m_hSpawnedItem")')
                require("authored_spawned_can",
                        'spCan!=null && spCan.GetClassname()=="weapon_gascan" && spCan.GetOwnerEntity()==null')
                require("authored_reverse_link",
                        'NetProps.GetPropEntity(spCan,"DataMap.m_hScavengeItemSpawner")==spSpawner')
                report["can_index"] = query("can_index", "spCan.GetEntityIndex()")
                report["pickup_path"] = "authored_spawnitem_plus_use"
            else:
                send('script ::spSpawner=Entities.FindByClassname(null,"weapon_scavenge_item_spawn")')
                require("authored_spawner_exists","spSpawner!=null")
                # Console splits semicolons, so walk entities one command at a time.
                for i in range(64):
                    if query("spawner_candidate", "spSpawner!=null")!="true":
                        break
                    send('script ::spCan=NetProps.GetPropEntity(spSpawner,"DataMap.m_hSpawnedItem")')
                    if query("can_candidate",'spCan!=null && spCan.GetClassname()=="weapon_gascan"')=="true":
                        break
                    send('script ::spSpawner=Entities.FindByClassname(spSpawner,"weapon_scavenge_item_spawn")')
                else:
                    send('script ::spCan=null')
                report["pickup_path"]="authored_spawner" if query("linked_can",'spCan!=null && spSpawner!=null && NetProps.GetPropEntity(spSpawner,"DataMap.m_hSpawnedItem")==spCan')=="true" else "unavailable"
            # Actual use requires client input. Use a local geometric position
            # and aim via setang (client view), not an injected score/input event.
            def vector(label, expr):
                raw=query(label, f'({expr}).x+" "+({expr}).y+" "+({expr}).z')
                return tuple(map(float,raw.split()))
            import math
            def aim_at(target, dx, dy):
                pos=vector("aim_target",target+".GetOrigin()")
                # Try standing on the floor near target; eye height measured
                # from actual player rather than hardcoded.
                origin=vector("host_origin","spHost.GetOrigin()")
                eye=vector("host_eye","spHost.EyePosition()")
                height=eye[2]-origin[2]
                x,y,z=pos[0]+dx,pos[1]+dy,(pos[2]+4 if authored_pickup and target=="spCan" else pos[2]-height)
                send(f'script spHost.SetOrigin(Vector({x},{y},{z}))')
                time.sleep(.3)
                eye=vector("aim_eye","spHost.EyePosition()")
                vx,vy,vz=[p-e for p,e in zip(pos,eye)]
                yaw=math.degrees(math.atan2(vy,vx))
                pitch=-math.degrees(math.atan2(vz,math.hypot(vx,vy)))
                send(f"setang {pitch:.5f} {yaw:.5f} 0")
                return math.sqrt(vx*vx+vy*vy+vz*vz)
            def carrying():
                return query("active_can",'spHost.GetActiveWeapon()!=null && spHost.GetActiveWeapon().GetClassname()=="weapon_gascan"')=="true"
            if authored_pickup:
                for dx,dy in ((30,0),(-30,0),(0,30),(0,-30),(20,20),(-20,-20)):
                    aim_at("spCan",dx,dy)
                    send("+use")
                    try:
                        deadline=time.monotonic()+1.5
                        while time.monotonic()<deadline:
                            if query("authored_same_can_active",
                                     'spHost.GetActiveWeapon()==spCan && spCan.GetOwnerEntity()==spHost')=="true":
                                break
                            time.sleep(.12)
                    finally:
                        send("-use")
                    if carrying():
                        break
                require("physical_authored_same_can_equipped",
                        'spHost.GetActiveWeapon()==spCan && spCan.GetOwnerEntity()==spHost')
            elif report["pickup_path"]=="authored_spawner":
                report["spawner_index"]=query("spawner_index","spSpawner.GetEntityIndex()")
                report["can_index"]=query("can_index","spCan.GetEntityIndex()")
                for dx,dy in ((40,0),(-40,0),(0,40),(0,-40)):
                    aim_at("spCan",dx,dy)
                    send("+use")
                    time.sleep(.4)
                    send("-use")
                    if carrying():
                        break
                if not carrying():
                    report["pickup_path"]="authored_pickupobject_attempt"
                    send('script PickupObject(spHost,spCan)')
                    time.sleep(.4)
            if not carrying():
                if authored_pickup:
                    raise RuntimeError("Authored pickup lost before native pour; GiveItem forbidden")
                report["pickup_path"]="GiveItem_fallback"
                report["giveitem_used"]=True
                send('script spHost.GiveItem("weapon_gascan")')
                send('script spHost.SwitchToItem("weapon_gascan")')
                time.sleep(.5)
            require("active_gascan",'spHost.GetActiveWeapon()!=null && spHost.GetActiveWeapon().GetClassname()=="weapon_gascan"')
            if authored_pickup or report["pickup_path"]=="authored_spawner":
                require("same_authored_can_equipped","spHost.GetActiveWeapon()==spCan")
            if wait_overtime:
                # Isolate clock/overtime from procedurally spawned attackers;
                # CDirector::Update still updates Scavenge before the
                # director_stop population gate. This is explicit harness
                # control, not a fabricated scoring/event input.
                if not report.get("procedural_population_suppressed"):
                    send('director_stop')
                    report['procedural_population_suppressed'] = True
                if authored_pickup:
                    report["can_before_target_aim"] = query(
                        "can_before_target_aim",
                        '""+spCan.IsValid()+"/"+(spCan.IsValid() && spCan.GetOwnerEntity()==spHost)'
                        '+"/"+(spHost.GetActiveWeapon()==spCan)+"/"+Time()')
                aim_at('spTarget', 40, 0)
                if authored_pickup:
                    report["can_after_target_aim"] = query(
                        "can_after_target_aim",
                        '""+spCan.IsValid()+"/"+(spCan.IsValid() && spCan.GetOwnerEntity()==spHost)'
                        '+"/"+(spHost.GetActiveWeapon()==spCan)+"/"+Time()')
                # The *native* Scavenge clock and HasCarriedCan predicate
                # determine when the event fires. No Scavenge mode function,
                # score or event is invoked from the probe.
                overtime_mark = log.stat().st_size if log.exists() else 0
                # The original C1M4 VMF authors the Director output action
                # but contains no entity with the relay targetname. Verify
                # the authored connection instead; do not synthesize its
                # missing target and treat the gap as separate map evidence.
                check("authored_overtime_output_defined", query("overtime_output_count",
                      'EntityOutputs.GetNumElements(spDirector,"OnScavengeOvertimeStart")') == '1')
                report['overtime_relay_target_present'] = query("overtime_relay",
                      'Entities.FindByName(null,"relay_scvng_overtime_start")!=null') == 'true'
                deadline = time.monotonic() + 80
                while time.monotonic() < deadline:
                    if re.search(r'^'+re.escape(tag)+r' EVENT begin_scavenge_overtime [^\r\n]+\r?$',
                                 common.read_since(overtime_mark), re.M):
                        break
                    if query("overtime_weapon", 'spHost.GetActiveWeapon()!=null && spHost.GetActiveWeapon().GetClassname()=="weapon_gascan"') != 'true':
                        if authored_pickup:
                            report["can_lost_at"] = query(
                                "can_lost_at",
                                '""+spCan.IsValid()+"/"+(spCan.IsValid() && spCan.GetOwnerEntity()==spHost)'
                                '+"/"+(spHost.GetActiveWeapon()==spCan)+"/"+Time()')
                            report["can_lost_active_class"] = query(
                                "can_lost_active_class",
                                'spHost.GetActiveWeapon()==null ? "null" : spHost.GetActiveWeapon().GetClassname()')
                            report["can_lost_player_state"] = query(
                                "can_lost_player_state",
                                '""+spHost.GetHealth()+"/"+spHost.IsDead()+"/"+spHost.IsIncapacitated()+"/"+spHost.GetTeam()')
                            report["can_lost_position"] = query(
                                "can_lost_position", "spCan.GetOrigin()")
                        send('script spHost.SwitchToItem("weapon_gascan")')
                        time.sleep(.2)
                        if query("overtime_weapon_resumed", 'spHost.GetActiveWeapon()!=null && spHost.GetActiveWeapon().GetClassname()=="weapon_gascan"') != 'true':
                            raise RuntimeError('The player lost the gascan before overtime')
                        report['gascan_reselected_before_overtime'] = True
                    time.sleep(.2)
                else:
                    raise RuntimeError('Native begin_scavenge_overtime not observed while carrying a gascan')
                report["overtime_events"] = re.findall(r'^'+re.escape(tag)+r' EVENT begin_scavenge_overtime ([^\r\n]+)\r?$',
                                                          common.read_since(overtime_mark), re.M)
                check("genuine_overtime_event", len(report["overtime_events"]) == 1)
                check("overtime_round_still_active", query("overtime_round_end",
                      'NetProps.GetPropFloat(spRules,"m_flRoundEndTime")') == '0')
            def score():
                return [int(x) for x in query("score_slots", '+ " " +'.join(f'NetProps.GetPropIntArray(spRules,"m_iScavengeTeamScore",{i})' for i in range(2))).split()]
            def clock():
                return float(query("accumulated_time",'NetProps.GetPropFloat(spRules,"m_flAccumulatedTime")'))
            before_score=score()
            before_clock=clock()
            report["before"]={"score":before_score,"accumulated_time":before_clock}
            require("no_score_before_pour",'!NetProps.GetPropBool(spBranch,"DataMap.m_bInValue")')
            mark=log.stat().st_size if log.exists() else 0
            def completed():
                return re.search(r'^'+re.escape(tag)+r' EVENT gascan_pour_completed '+str(userid)+r' ([0-9.eE+-]+)\s*$',common.read_since(mark),re.M)
            report["aim_attempts"]=[]
            for dx,dy in ((40,0),(-40,0),(0,40),(0,-40),(30,30),(-30,-30)):
                distance=aim_at("spTarget",dx,dy)
                attempt={"offset":[dx,dy],"distance":distance}
                report["aim_attempts"].append(attempt)
                if distance>65 or not carrying():
                    continue
                send("+use")
                try:
                    deadline=time.monotonic()+4
                    while time.monotonic()<deadline:
                        attempt["buttons"]=query("held_buttons","spHost.GetButtonMask()")
                        if completed():
                            break
                        time.sleep(.15)
                finally:
                    send("-use")
                if completed():
                    break
            report["events"]=re.findall(r'^'+re.escape(tag)+r' EVENT (\w+) (\d+) ([0-9.eE+-]+)\s*$',common.read_since(mark),re.M)
            if not completed():
                raise RuntimeError("Delivery unverified: no native gascan_pour_completed for host; inspect aim/input readbacks")
            time.sleep(.5)
            after_score=score()
            after_clock=clock()
            report["after"]={"score":after_score,"accumulated_time":after_clock}
            check("native_host_pour_event",bool(completed()))
            check("single_score_increment",[b-a for a,b in zip(before_score,after_score)] in ([1,0],[0,1]))
            check("time_bonus",after_clock>before_clock)
            check("authored_director_output_effect",query("branch_after",'NetProps.GetPropBool(spBranch,"DataMap.m_bInValue")')=="true")
            check("gascan_consumed",not carrying())
            if authored_pickup:
                check("same_authored_can_consumed",
                      query("same_can_after_pour",
                            'spCan==null || !spCan.IsValid() || spCan.GetOwnerEntity()!=spHost')=="true")
            if wait_overtime:
                check("overtime_cancelled_by_score_time", after_clock > before_clock and
                      query("after_overtime_end", 'NetProps.GetPropFloat(spRules,"m_flRoundEndTime")') == '0')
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
    parser.add_argument('--wait-overtime', action='store_true', help='Carry a can through native clock expiry, then pour to cancel overtime')
    parser.add_argument('--authored-pickup', action='store_true',
                        help='Require physical pickup of VMF spawner 943139 gascan before native pour; never GiveItem')
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout,
                              args.wait_overtime, args.authored_pickup) else 1)
