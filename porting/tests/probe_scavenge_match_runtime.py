"""Owned C1M4 Scavenge two-half natural match probe. Native start/end, autonomous gascans, team flip and match decision. No score/event injection or granted items."""
import argparse
import hashlib
import json
import math
import re
import secrets
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as common


def run(root: Path, startup_timeout: int, isolated_concurrent=False,
        score_one_per_half=False, wipe_second_half=False):
    if wipe_second_half and not score_one_per_half:
        raise ValueError("--wipe-second-half requires --score-one-per-half")
    common.require_exclusive_game_session(root, isolated_concurrent)
    game = root / 'left4dead3'
    tag = 'scavenge_match_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    setup_time = 3 if score_one_per_half else 60
    initial_time = 45 if score_one_per_half else 90
    restart_delay = 5 if score_one_per_half else 45
    report = {'success': False, 'map': 'c1m4_atrium', 'mode': 'scavenge',
              'source': 'porting/l4d2_maps/sources/c1m4_atrium.vmf',
              'authored_ids': [942455, 942461], 'synthetic_event': False,
              'inputs_injected': False, 'injected_commands': [],
              'score_one_per_half': score_one_per_half,
              'wipe_second_half': wipe_second_half,
              'pre_map_cvars': {'scavenge_round_setup_time': setup_time,
                                'scavenge_round_initial_time': initial_time,
                                'scavenge_round_restart_delay': restart_delay,
                                'scavenge_round_restart_delay_tied': restart_delay,
                                'scavenge_match_finished_delay': restart_delay,
                                'mp_roundlimit': 1 if score_one_per_half else 3},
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
               '+sv_cheats', '1', '+scavenge_round_setup_time', str(setup_time),
               '+scavenge_round_initial_time', str(initial_time),
               '+scavenge_round_restart_delay', str(restart_delay),
               '+scavenge_round_restart_delay_tied', str(restart_delay),
               '+scavenge_match_finished_delay', str(restart_delay),
               *(['+mp_roundlimit', '1'] if score_one_per_half else []),
               *(['-allowmultiple'] if isolated_concurrent else []),
               '+mp_gamemode', 'scavenge', '+map', 'c1m4_atrium']
        common.require_exclusive_game_session(root, isolated_concurrent)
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
            send("sb_all_bot_game 1")
            send("sb_stop 1")
            # No artificial damage, score, event, entity spawn or equipment.
            # Stop combat population for reproducibility; authored Scavenge
            # item spawners remain live and are inspected below.
            send("director_stop")
            report["procedural_population_suppressed"]=True
            report["suppressed_population"]="Director combat population only; authored Scavenge item spawners remain active"
            report["halves"]=[]
            report["snapshots"]=[]
            report["events"]=[]
            def register():
                send('script ::smEvents <- {}')
                for name in ("scavenge_round_start","scavenge_round_halftime","scavenge_round_finished","begin_scavenge_overtime","gascan_pour_completed"):
                    send('script if(!("OnGameEvent_'+name+'" in smEvents)) smEvents.OnGameEvent_'+name+' <- function(p) { printl("'+tag+' EVENT '+name+' "+Time()) }')
                send('script if(!("OnGameEvent_scavenge_match_finished" in smEvents)) smEvents.OnGameEvent_scavenge_match_finished <- function(p) { printl("'+tag+' MATCH "+p.winners+" "+Time()) }')
                send('script if(!("OnGameEvent_round_end" in smEvents)) smEvents.OnGameEvent_round_end <- function(p) { printl("'+tag+' END "+p.reason+" "+p.winner+" "+Time()) }')
                send('script __CollectGameEventCallbacks(smEvents)')
                send('script ::smRegistered <- true')
                if query("listener_registered",'("smEvents" in getroottable()) && smRegistered')!="true":
                    raise RuntimeError("Listener registration failed")
            def sample(label):
                # Game rules and player handles may be recreated on restart.
                send('script ::smRules <- Entities.FindByClassname(null,"terror_gamerules")')
                send('script ::smHost <- GetListenServerHost()')
                # Netconsole/Cbuf commands are bounded: keep each read below 400 bytes.
                identity=query(label+"_identity",'Director.GetMapName()+" "+Director.GetGameMode()+" "+Time()+" "+smHost.GetEntityIndex()+" "+smHost.GetTeam()+" "+smHost.IsDead()')
                phase=query(label+"_phase",'NetProps.GetPropInt(smRules,"m_nRoundNumber")+" "+NetProps.GetPropBool(smRules,"m_bInSecondHalfOfRound")+" "+NetProps.GetPropBool(smRules,"m_bAreTeamsFlipped")')
                clock=query(label+"_clock",'NetProps.GetPropFloat(smRules,"m_flRoundStartTime")+" "+NetProps.GetPropFloat(smRules,"m_flRoundEndTime")+" "+NetProps.GetPropFloat(smRules,"m_flScavengeTimeRemaining")+" "+(Entities.FindByName(null,"brush_scavenge_boundary")!=null)')
                mapname,mode,now,host,team,dead=identity.split()
                roundnum,second,flipped=phase.split()
                start,end,remaining,boundary=clock.split()
                if mapname!="c1m4_atrium" or mode!="scavenge" or int(team) not in (2,3):
                    raise RuntimeError("Unexpected session: "+identity)
                r=int(roundnum)*2
                scores=query(label+"_scores",' + " " + '.join(f'NetProps.GetPropIntArray(smRules,"m_iScavengeTeamScore",{i})' for i in (r,r+1)))
                match=query(label+"_match",' + " " + '.join(f'NetProps.GetPropIntArray(smRules,"m_iScavengeMatchScore",{i})' for i in (0,1)))
                times=query(label+"_times",' + " " + '.join(f'NetProps.GetPropFloatArray(smRules,"m_flTeamRoundTime",{i})' for i in (0,1)))
                score=" ".join((scores,match,times))
                a,b,ma,mb,ta,tb=score.split()
                row=dict(label=label,time=float(now),host=int(host),team=int(team),host_dead=dead=="true",round=int(roundnum),second=second=="true",flipped=flipped=="true",start=float(start),end=float(end),remaining=float(remaining),boundary=boundary=="true",scores=[int(a),int(b)],match=[int(ma),int(mb)],team_times=[float(ta),float(tb)])
                report["snapshots"].append(row)
                return row
            def wait(label,predicate,seconds):
                deadline=time.monotonic()+seconds
                while time.monotonic()<deadline:
                    state=sample(label)
                    if predicate(state):
                        return state
                    time.sleep(.25)
                raise RuntimeError("State not reached: "+label)
            def offset():
                return log.stat().st_size if log.exists() else 0
            def events(mark):
                raw=common.read_since(mark)
                found=[dict(name=n,time=float(t)) for n,t in re.findall(r'^'+re.escape(tag)+r' EVENT (\w+) ([0-9.eE+-]+)\s*$',raw,re.M)]
                found += [dict(name="scavenge_match_finished",winners=int(w),time=float(t))
                          for w,t in re.findall(r'^'+re.escape(tag)+r' MATCH (\d+) ([0-9.eE+-]+)\s*$',raw,re.M)]
                found += [dict(name="round_end",reason=int(r),winner=int(w),time=float(t))
                          for r,w,t in re.findall(r'^'+re.escape(tag)+r' END (\d+) (\d+) ([0-9.eE+-]+)\s*$',raw,re.M)]
                return found
            def roster(label):
                mark=offset()
                nonce="SM_ROSTER_"+secrets.token_hex(5)
                for i in range(1,33,8):
                    send('script foreach(i in ['+','.join(map(str,range(i,i+8)))+']) if(PlayerInstanceFromIndex(i)!=null) printl("'+nonce+' "+i+" "+PlayerInstanceFromIndex(i).GetTeam()+" "+PlayerInstanceFromIndex(i).IsDead()+" "+PlayerInstanceFromIndex(i).IsIncapacitated())')
                query(label+"_done","true")
                return [dict(index=int(i),team=int(t),dead=d=="true",incap=k=="true") for i,t,d,k in re.findall(r'^'+nonce+r' (\d+) (\d+) (true|false) (true|false)\s*$',common.read_since(mark),re.M)]
            def spawn_state(label):
                # No SpawnItem input: inspect autonomous population only.
                mark=offset()
                nonce="SM_CAN_"+secrets.token_hex(5)
                send('script ::smCan <- Entities.FindByClassname(null,"weapon_gascan")')
                for i in range(64):
                    if query(label+"_can_present","smCan!=null")!="true":
                        break
                    send('script printl("'+nonce+' "+smCan.GetEntityIndex()+" "+(smCan.GetOwnerEntity()==null ? -1 : smCan.GetOwnerEntity().GetEntityIndex())+" "+(NetProps.GetPropEntity(smCan,"DataMap.m_hScavengeItemSpawner")==null ? -1 : NetProps.GetPropEntity(smCan,"DataMap.m_hScavengeItemSpawner").GetEntityIndex()))')
                    send('script ::smCan=Entities.FindByClassname(smCan,"weapon_gascan")')
                query(label+"_done","true")
                return [dict(index=int(i),owner=int(o),spawner=int(s)) for i,o,s in re.findall(r'^'+nonce+r' (\d+) (-?\d+) (-?\d+)\s*$',common.read_since(mark),re.M)]
            def vector(label, expression):
                raw=query(label,'('+expression+').x+" "+('+expression+').y+" "+('+expression+').z')
                return tuple(map(float,raw.split()))
            def aim(target, dx, dy, pickup):
                position=vector("aim_target_position",target+".GetOrigin()")
                origin=vector("aim_host_origin","smHost.GetOrigin()")
                eye=vector("aim_host_eye","smHost.EyePosition()")
                z=position[2]+4 if pickup else position[2]-(eye[2]-origin[2])
                send('script smHost.SetOrigin(Vector(%.3f,%.3f,%.3f))' %
                     (position[0]+dx,position[1]+dy,z))
                time.sleep(.3)
                eye=vector("aim_adjusted_eye","smHost.EyePosition()")
                x,y,z=[p-e for p,e in zip(position,eye)]
                pitch=-math.degrees(math.atan2(z,math.hypot(x,y)))
                yaw=math.degrees(math.atan2(y,x))
                send("setang %.5f %.5f 0" % (pitch,yaw))
            def physical_pour(prefix):
                send('script ::smHost <- GetListenServerHost()')
                send('script ::smTarget <- Entities.FindByName(null,"pour_target")')
                check(prefix+"_authored_pour_target",
                      query(prefix+"_pour_target",'smTarget!=null && smTarget.GetClassname()=="point_prop_use_target"')=="true")
                send('script ::smCan <- Entities.FindByClassname(null,"weapon_gascan")')
                chosen=False
                best_distance=float("inf")
                can_count=0
                while can_count<64 and query(prefix+"_can_present","smCan!=null")=="true":
                    unowned=query(prefix+"_can_unowned","smCan.GetOwnerEntity()==null")=="true"
                    linked=query(prefix+"_can_linked",'NetProps.GetPropEntity(smCan,"DataMap.m_hScavengeItemSpawner")!=null')=="true"
                    if unowned and linked:
                        position=vector("candidate_can_position","smCan.GetOrigin()")
                        distance=sum((a-b)**2 for a,b in zip(position,(-6148.0,-3401.0,291.469)))
                        if distance<best_distance:
                            best_distance=distance
                            chosen=True
                            send("script ::smChosenCan <- smCan")
                    can_count+=1
                    send('script ::smCan <- Entities.FindByClassname(smCan,"weapon_gascan")')
                check(prefix+"_selected_authored_can",chosen)
                if not chosen:
                    raise RuntimeError(prefix+": no unowned gascan linked to an authored spawner")
                send('script ::smCan <- smChosenCan')
                evidence={"entity":int(query(prefix+"_can_index","smCan.GetEntityIndex()")),
                          "position":vector("chosen_can_position","smCan.GetOrigin()"),
                          "distance_to_reference_spawner":math.sqrt(best_distance)}
                owned=False
                for dx,dy in ((30,0),(-30,0),(0,30),(0,-30),(20,20),(-20,-20)):
                    aim("smCan",dx,dy,True)
                    send("+use")
                    try:
                        time.sleep(.6)
                        owned=query(prefix+"_same_can_carried",
                                    "smCan.GetOwnerEntity()==smHost && smHost.GetActiveWeapon()==smCan")=="true"
                    finally:
                        send("-use")
                    if owned:
                        break
                check(prefix+"_physical_same_can_pickup",owned)
                if not owned:
                    raise RuntimeError(prefix+": physical +use did not pick up the selected gascan")
                send('script ::smCan <- smHost.GetActiveWeapon()')
                evidence["active_weapon_before_pour"]=int(
                    query(prefix+"_active_weapon_before_pour","smHost.GetActiveWeapon().GetEntityIndex()"))
                before=sample(prefix+"_before_pour")
                mark=offset()
                poured=False
                attempts=[]
                for dx,dy in ((40,0),(0,40),(-40,0),(0,-40),(25,25)):
                    if attempts:
                        if query(prefix+"_can_still_carried",
                                 'smHost.GetActiveWeapon()!=null && smHost.GetActiveWeapon().GetClassname()=="weapon_gascan"')!="true":
                            break
                        send('script ::smCan <- smHost.GetActiveWeapon()')
                    aim("smTarget",dx,dy,False)
                    attempts.append([dx,dy])
                    send("+use")
                    try:
                        for _ in range(6):
                            time.sleep(.5)
                            if re.search(r'^'+re.escape(tag)+r' EVENT gascan_pour_completed ',common.read_since(mark),re.M):
                                poured=True
                                break
                    finally:
                        send("-use")
                    if poured:
                        break
                check(prefix+"_native_pour_event",poured)
                if not poured:
                    raise RuntimeError(prefix+": physical gascan use did not emit gascan_pour_completed")
                time.sleep(.5)
                after=sample(prefix+"_after_pour")
                side=int(after["flipped"])
                delta=after["scores"][side]-before["scores"][side]
                other_delta=after["scores"][1-side]-before["scores"][1-side]
                pour_events=sum(e["name"]=="gascan_pour_completed" for e in events(mark))
                bonus_observed=after["remaining"]-before["remaining"]+(after["time"]-before["time"])
                bonus=float(query(prefix+"_score_bonus_cvar",'Convars.GetFloat("scavenge_score_bonus_time")'))
                check(prefix+"_score_matches_physical_pour",delta==pour_events==1)
                check(prefix+"_other_side_unchanged",other_delta==0)
                check(prefix+"_score_time_bonus",bonus_observed>=bonus-2.0)
                evidence.update({"pickup_and_pour":"physical +use","attempts":attempts,
                                 "score_delta":delta,"pour_events":pour_events,
                                 "time_bonus_expected":bonus,"time_bonus_observed":bonus_observed,
                                 "remaining_before":before["remaining"],"remaining_after":after["remaining"]})
                return evidence
            register()
            initial=sample("initial")
            report["initial"]=initial
            first=None
            for second in (False,True):
                prefix="half"+str(int(second)+1)
                ready=wait(prefix+"_ready",lambda s:s["second"]==second and s["end"]==0,120)
                if second:
                    register()
                # Preserve a genuine auto-start; only request the existing
                # start command when still in setup. Never reconstruct an event.
                mark=offset()
                if ready["start"]==0:
                    send("scavenge_start")
                    report["inputs_injected"]=True
                    report["injected_commands"].append(prefix+":scavenge_start")
                active=wait(prefix+"_active",lambda s:s["second"]==second and s["start"]>0 and s["end"]==0 and not s["boundary"],25)
                if score_one_per_half and active["team"] != 2:
                    # After halftime the local player is assigned to the other
                    # side. Rejoin the live survivor side to perform a real
                    # player pickup/pour; do not grant an item or score.
                    send("jointeam 2")
                    active=wait(prefix+"_host_survivor",
                                lambda s:s["second"]==second and s["start"]>0 and
                                s["end"]==0 and s["team"]==2 and not s["host_dead"],30)
                if score_one_per_half and active["host_dead"]:
                    raise RuntimeError(prefix+": listen host is dead before physical pour")
                evidence=dict(ready=ready,active=active,roster_start=roster(prefix+"_start"))
                report["halves"].append(evidence)
                check(prefix+"_authored_boundary_removed",not active["boundary"])
                if second:
                    check("same_round_number",active["round"]==first["round"])
                    check("teams_flipped",active["flipped"]!=first["flipped"])
                    check("previous_half_score_retained",active["scores"][int(first["flipped"])]==first["scores"][int(first["flipped"])])
                    check("previous_half_time_retained",abs(active["team_times"][int(first["flipped"])]-first["team_times"][int(first["flipped"])])<.01)
                    check("match_unchanged_at_halftime",active["match"]==first["match"])
                # Population snapshot before timer expiry; no manual spawner
                # input or pickup. If none exist, make the failure explicit.
                evidence["autonomous_cans"]=spawn_state(prefix)
                linked=[c for c in evidence["autonomous_cans"] if c["spawner"]>0 and c["owner"]<0]
                check(prefix+"_autonomous_linked_gascan",bool(linked))
                check(prefix+"_unique_linked_spawners",bool(linked) and len({c["spawner"] for c in linked})==len(linked))
                if score_one_per_half:
                    evidence["physical_score"]=physical_pour(prefix)
                if wipe_second_half and second:
                    before_wipe=roster(prefix+"_pre_wipe")
                    living=[p for p in before_wipe
                            if p["team"]==2 and not p["dead"] and not p["incap"]]
                    check(prefix+"_wipe_has_survivor_roster",len(living)>=4)
                    # Exercise the actual player damage/incap/death path. No
                    # round-end command, event injection or state write.
                    for player in living:
                        send("script ::smWipePlayer <- PlayerInstanceFromIndex("+str(player["index"])+")")
                        send('script if(smWipePlayer!=null && !smWipePlayer.IsDead()) smWipePlayer.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')
                        send('script if(smWipePlayer!=null && !smWipePlayer.IsDead()) smWipePlayer.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')
                    deadline=time.monotonic()+15
                    after_wipe=[]
                    while time.monotonic()<deadline:
                        after_wipe=roster(prefix+"_after_wipe")
                        survivors=[p for p in after_wipe if p["team"]==2]
                        if len(survivors)>=4 and all(p["dead"] or p["incap"] for p in survivors):
                            break
                        time.sleep(.25)
                    check(prefix+"_all_survivors_dead_or_incap",
                          len(survivors)>=4 and all(p["dead"] or p["incap"] for p in survivors))
                    evidence["wipe"]={"before":before_wipe,"after":after_wipe,
                                      "living_before":len(living)}
                ended=wait(prefix+"_ended",lambda s:s["second"]==second and s["start"]==active["start"] and s["end"]>s["start"],180)
                evidence["ended"]=ended
                if wipe_second_half and second:
                    check(prefix+"_wipe_ended_before_timer",ended["remaining"]>.1)
                    check(prefix+"_human_host_dead",ended["host_dead"])
                evidence["roster_end"]=roster(prefix+"_end")
                deadline=time.monotonic()+8
                while time.monotonic()<deadline:
                    ev=events(mark)
                    if any(e["name"]=="round_end" for e in ev):
                        break
                    time.sleep(.2)
                ev=events(mark)
                evidence["events"]=ev
                report["events"].extend(ev)
                check(prefix+"_native_end",any(e["name"]=="round_end" and abs(e["time"]-ended["end"])<.2 and e["reason"] in ((9,10,12) if second else (9,)) for e in ev))
                side=int(ended["flipped"])
                actual_pours=ended["scores"][side]-active["scores"][side]
                observed_pours=sum(e["name"]=="gascan_pour_completed" for e in ev)
                check(prefix+"_score_matches_native_pours",actual_pours==observed_pours and actual_pours>=0)
                check(prefix+"_other_side_unchanged",ended["scores"][1-side]==active["scores"][1-side])
                evidence["resolution"]={"remaining":ended["remaining"],"score_delta":actual_pours,"pour_events":observed_pours,"timer_expired":ended["remaining"]<=.1,"overtime_observed":any(e["name"]=="begin_scavenge_overtime" for e in ev)}
                check(prefix+"_time_committed",ended["team_times"][int(ended["flipped"])]>0)
                if not second:
                    check("native_halftime",any(e["name"]=="scavenge_round_halftime" for e in ev))
                    check("no_match_points_first_half",ended["match"]==active["match"])
                    first=ended
                else:
                    check("native_round_result",any(e["name"] in ("scavenge_round_finished","scavenge_match_finished") for e in ev))
                    ta,tb=ended["team_times"]
                    a,b=ended["scores"]
                    if a!=b:expected=[1,0] if a>b else [0,1]
                    elif abs(ta-tb)<.001:expected=[1,1]
                    elif a==0:expected=[1,0] if ta>tb else [0,1]
                    else:expected=[1,0] if ta<tb else [0,1]
                    delta=[x-y for x,y in zip(ended["match"],first["match"])]
                    evidence["decision"]={"expected_match_points":expected,"actual_delta":delta}
                    check("natural_match_decision",delta==expected)
                    if score_one_per_half:
                        match_event=next((e for e in ev if e["name"]=="scavenge_match_finished"),None)
                        expected_winners=0 if delta[0]==delta[1] else 1 if delta[0]>delta[1] else 2
                        check("full_match_finished_event",match_event is not None)
                        check("full_match_winners_payload",match_event is not None and match_event["winners"]==expected_winners)
                        check("full_match_restart_reason",any(e["name"]=="round_end" and e["reason"]==12 for e in ev))
                        check("full_match_round_end_winner",any(e["name"]=="round_end" and e["winner"]==expected_winners for e in ev))
                        evidence["match_result"]={"winners_payload":match_event["winners"] if match_event else None,
                                                  "expected_winners":expected_winners,
                                                  "round_end_reason":12}
            report["scope_limitation"]=("Two genuine halves, one physical pickup/pour per half, score/time-bonus conservation, "
                "best-of-one match completion and winner payload; combat Director population suppressed while authored "
                "Scavenge spawners remain active; second half ends by real survivor wipe."
                " No client replication or carried-can overtime proof."
                if score_one_per_half and wipe_second_half else
                "Two genuine halves, one physical pickup/pour per half, score/time-bonus conservation, "
                "best-of-one match completion and winner payload; combat Director population suppressed while authored "
                "Scavenge spawners remain active. No client replication or carried-can overtime proof."
                if score_one_per_half else
                "Two natural timer-only halves and score event conservation; no host pickup or carried-can overtime proof. "
                "No client replication proof.")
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
                common.require_exclusive_game_session(root, isolated_concurrent)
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
    parser.add_argument('--isolated-concurrent', action='store_true')
    parser.add_argument('--score-one-per-half', action='store_true',
                        help='Physically pick up and pour one authored gascan in each half, then finish a best-of-one match.')
    parser.add_argument('--wipe-second-half', action='store_true',
                        help='After the second physical pour, kill the real survivor roster and verify Scavenge ends before timer expiry.')
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout,
                              isolated_concurrent=args.isolated_concurrent,
                              score_one_per_half=args.score_one_per_half,
                              wipe_second_half=args.wipe_second_half) else 1)
