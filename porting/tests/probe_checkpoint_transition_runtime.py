"""Exercise c1m1_hotel -> c1m2_streets through ORIGINAL info_changelevel.

This is not `changelevel c1m2_streets`: the harness uses the retail-map
checkpoint's own player occupancy, checkpoint door and `ChangeLevel` input.
Report distinguishes missing map prerequisites, unfulfilled checkpoint
conditions and an engine transition failure. Does not modify map entities.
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


def run(root: Path, timeout: int):
    root = root.resolve()
    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    tag = "checkpoint_transition_" + secrets.token_hex(6)
    folder = common.OUT / tag
    folder.mkdir(parents=True, exist_ok=False)
    log = game / (tag + ".log")
    previous_log = common.LOG
    common.LOG = log
    report = {"success": False, "source_map": "c1m1_hotel",
              "destination": "c1m2_streets", "transition_synthetic": False,
              "source_vmf": "porting/l4d2_maps/sources/c1m1_hotel.vmf",
              "checks": {}, "samples": {}, "errors": [], "classification": None}
    backups = {p: p.read_bytes() if p.exists() else None
               for p in (game / "cfg" / n for n in ("config.cfg", "video.txt", "video.cfg"))}
    proc = connection = None
    sockets = []

    def send(command):
        if ";" in command:
            raise ValueError("Semicolon console commands disallowed")
        # A checkpoint/intro can temporarily recycle the netconsole listener.
        # Use the same PID-verified reconnect path as the other runtime probes
        # instead of pinning every readback to one persistent TCP connection.
        common.send(command, password, netport, proc)

    def read(name, expr, limit=6):
        marker = "CP_" + secrets.token_hex(8)
        start = log.stat().st_size if log.exists() else 0
        send('script printl("' + marker + ' "+(' + expr + '))')
        until = time.monotonic() + limit
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited during " + name)
            m = re.search(r'^' + marker + r' ([^\r\n]*)\r?$', common.read_since(start), re.M)
            if m:
                value = m[1].strip()
                report["samples"][name] = value
                return value
            time.sleep(.09)
        raise RuntimeError("Readback missing at " + name)

    def check(name, passed):
        report["checks"][name] = bool(passed)
        if not passed:
            report["errors"].append("Failed condition: " + name)

    def checkpoint_snapshot(stage):
        """Observe the authored entity and local NAV without altering state.

        DataMap flags and the script-visible NavMesh are diagnostic only:
        neither claims to expose native checkpoint->m_center or m_doors.
        A load in progress may invalidate the source-map script handles.
        """
        expressions = {
            "game_time": "Time()",
            "exit_occupancy": "Director.IsAnySurvivorInExitCheckpoint()",
            "exit_changing": 'NetProps.GetPropInt(cpExit,"DataMap.m_bChanging")',
            "exit_door_open": 'NetProps.GetPropInt(cpExit,"DataMap.m_bCheckpointDoorOpen")',
            "exit_disabled": 'NetProps.GetPropInt(cpExit,"DataMap.m_bDisabled")',
            "exit_map_invalid": 'NetProps.GetPropInt(cpExit,"DataMap.m_bMapValidationFailed")',
            "door_state": 'NetProps.GetPropInt(cpDoor,"DataMap.m_eDoorState")',
            "host_nav": ('NavMesh.GetNavArea(GetListenServerHost().GetOrigin(),128)!=null ? '
                         '(NavMesh.GetNavArea(GetListenServerHost().GetOrigin(),128).GetID()'
                         '+"/"+NavMesh.GetNavArea(GetListenServerHost().GetOrigin(),128).GetSpawnAttributes()) : "null"'),
        }
        for key, expr in expressions.items():
            try:
                read(stage + "_" + key, expr, 2)
            except (RuntimeError, ValueError) as exc:
                report["samples"][stage + "_" + key + "_error"] = str(exc)

    def wait_session(mapname, limit):
        until = time.monotonic() + limit
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned game terminated before loading " + mapname)
            try:
                value = read("map_" + mapname, 'Director.GetMapName()+"|"+Director.GetGameMode()', 3)
                if value == mapname + "|coop":
                    return True
            except RuntimeError:
                # The engine interrupts the netconsole briefly across the map load.
                if proc.poll() is not None:
                    raise
            time.sleep(.25)
        return False

    try:
        for name in ("client", "server"):
            report[name + "_sha256"] = hashlib.sha256(
                (game / "bin/x64" / (name + ".dll")).read_bytes()).hexdigest()
        (serverport, clientport, netport), sockets = common.reserve_ports()
        password = secrets.token_hex(24)
        args = [str(root / "left4dead3.exe"), "-game", str(game), "-novid", "-windowed",
                "-w", "640", "-h", "480", "-console", "-condebug", "-port", str(serverport),
                "+clientport", str(clientport), "-netconport", str(netport),
                "-netconpassword", password, "+con_logfile", log.name,
                "+sv_lan", "1", "+mp_gamemode", "coop", "+map", "c1m1_hotel"]
        common.require_exclusive_game_session(root)
        for sock in sockets:
            sock.close()
        with (folder / "stdout.log").open("wb") as stdout:
            proc = subprocess.Popen(args, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not common.wait_for_owned_listener(proc, netport, timeout):
                raise RuntimeError("Owned authenticated netconsole was not ready")
            if not wait_session("c1m1_hotel", timeout):
                raise RuntimeError("Coop C1M1 session unavailable")
            until = time.monotonic() + timeout
            host = "-1"
            while time.monotonic() < until:
                host = read("host", "GetListenServerHost()!=null ? GetListenServerHost().GetTeam() : -1")
                if host == "2":
                    break
                time.sleep(.2)
            check("human_survivor_spawned", host == "2")
            send("sv_cheats 1")
            send("gameui_hide")
            send("changelevel_pause_interval 0")
            send("z_common_limit 0")
            send('script ::cpExit <- Entities.FindByName(null,"c1m1_c1m2_changelevel")')
            send('script ::cpDoor <- Entities.FindByName(null,"checkpoint_entrance")')
            check("authored_exit_and_checkpoint_door", read("entity_types",
                  'cpExit!=null && cpExit.GetClassname()=="info_changelevel" && cpDoor!=null && cpDoor.GetClassname()=="prop_door_rotating_checkpoint"') == "true")
            check("authored_destination", read("exit_destination",
                  'NetProps.GetPropString(cpExit,"DataMap.m_map")') == "c1m2_streets")
            send('script ::cpSeen <- []')
            send('script ::cpCallbacks <- { OnGameEvent_map_transition=function(params) { printl("CP_AUTHORED_MAP_TRANSITION"+Time()) } }')
            send('script __CollectGameEventCallbacks(cpCallbacks)')
            check("transition_event_baseline", read("baseline", "cpSeen.len()") == "0")
            # C1M1's authored OnGameplayStart starts a scripted cinematic.
            # relay_intro_survivor_cameras fires at +14s, then
            # relay_intro_finished releases positions and FinishIntro at
            # +1s. Keep Director running until this authored intro completes;
            # stopping it here can suspend the very VScript lifecycle whose
            # end this probe is waiting for. Warp/SetOrigin before that point
            # are overwritten by the genuine movie controllers.
            deadline = time.monotonic() + 65
            while time.monotonic() < deadline:
                if float(read("await_intro_end", "Time()")) >= 25.0:
                    break
                time.sleep(.3)
            else:
                raise RuntimeError("C1M1 scripted intro did not finish before checkpoint setup")
            report["samples"]["intro_waited_to_game_time"] = read("intro_end_time", "Time()")
            # Keep Director's NAV last-known-area updates active: stopping it
            # freezes GetLastKnownArea at the entrance checkpoint after the
            # controlled move, so InfoChangelevel correctly rejects the exit.
            send("director_no_mobs 1")
            send("director_no_specials 1")
            send("director_no_bosses 1")
            before = float(read("time_before_warp", "Time()"))
            send('script Director.WarpAllSurvivorsToCheckpoint()')
            # The landmark/door NAV checks are native, not forced via a script.
            time.sleep(1.2)
            in_exit = read("in_exit_checkpoint", "Director.IsAnySurvivorInExitCheckpoint()")
            report["samples"]["in_exit_checkpoint"] = in_exit
            if in_exit != "true":
                # The installed port NAV sent WarpAllSurvivorsToCheckpoint to
                # (-3279, 2482, 4037) in a prior run, away from VMF id
                # 2654373, whose brush lies at (1840..2288,4288..4656,1184).
                # Use the original *authored* checkpoint brush as a controlled
                # test setup; this is not evidence of natural traversal.
                report["samples"]["author_vmfbased_position_setup"] = True
                send('script ::cpWalker <- Entities.FindByClassname(null,"player")')
                for index in range(32):
                    team = read("walk_team_" + str(index), 'cpWalker!=null ? cpWalker.GetTeam() : -1')
                    if team == "-1":
                        break
                    if team == "2":
                        send('script cpWalker.SetOrigin(Vector(' + str(2080 + index * 6) + ',4400,1250))')
                        report["samples"]["placed_player_" + str(index)] = read("placed_" + str(index), "cpWalker.GetOrigin()")
                    send('script ::cpWalker = Entities.FindByClassname(cpWalker,"player")')
                time.sleep(2)
                in_exit = read("in_exit_after_setup", "Director.IsAnySurvivorInExitCheckpoint()")
                report["samples"]["in_exit_checkpoint"] = in_exit
            report["samples"]["source_player_origin"] = read("source_player_origin", "GetListenServerHost().GetOrigin()")
            checkpoint_snapshot("before_close")
            # Closing the authored door forces a real CheckpointDoorClosed
            # notification. It is not an artificial `map_transition` event.
            send('script EntFireByHandle(cpDoor,"Close","",0,GetListenServerHost(),cpDoor)')
            # Wait for the authored door's full-close callback, not an early
            # 0.4s snapshot while its animation is still running. Never invoke
            # info_changelevel.ChangeLevel manually: that would mask a broken
            # CheckpointDoorClosed path and is not the retail gameplay flow.
            deadline = time.monotonic() + 12
            door_state = "unknown"
            while time.monotonic() < deadline:
                try:
                    door_state = read("door_close_state", 'NetProps.GetPropInt(cpDoor,"DataMap.m_eDoorState")', 2)
                except RuntimeError:
                    source_log = log.read_text(encoding="latin1", errors="replace") if log.exists() else ""
                    if "CP_AUTHORED_MAP_TRANSITION" in source_log:
                        door_state = "transition_started"
                        break
                    raise
                if door_state == "0":
                    break
                time.sleep(.4)
            report["samples"]["door_closed_state"] = door_state
            try:
                changing = read("door_close_started_changelevel",
                                'NetProps.GetPropInt(cpExit,"DataMap.m_bChanging")', 2)
            except RuntimeError as exc:
                # The authored map_transition callback runs immediately before
                # Host_Changelevel tears down the source VM. Once that event is
                # in the log, a source-entity NetProps readback is expected to
                # disappear; use the native event + engine map-load evidence.
                source_log = log.read_text(encoding="latin1", errors="replace") if log.exists() else ""
                if "CP_AUTHORED_MAP_TRANSITION" not in source_log:
                    raise
                changing = "1"
                report["samples"]["door_close_changelevel_readback"] = str(exc)
            report["samples"]["door_close_started_changelevel"] = changing
            report["samples"]["changelevel_input_sent"] = False
            report["samples"]["trigger_path"] = "authored_checkpoint_door_close" if changing == "1" else "unresolved"
            moved = wait_session("c1m2_streets", 70)
            check("actual_c1m1_to_c1m2_engine_transition", moved)
            source_log = log.read_text(encoding="latin1", errors="replace") if log.exists() else ""
            check("source_map_transition_event", "CP_AUTHORED_MAP_TRANSITION" in source_log)
            if moved:
                # Director.GetMapName becomes visible during ServerActivate,
                # before the listen host has finished joining and spawning.
                # Do not misclassify that loading interval as a lost player.
                survivor_spawned = False
                deadline = time.monotonic() + 45
                while time.monotonic() < deadline:
                    if read("new_map_survivor", 
                            'GetListenServerHost()!=null && GetListenServerHost().GetTeam()==2') == "true":
                        survivor_spawned = True
                        break
                    time.sleep(.2)
                check("human_survived_map_load", survivor_spawned)
                check("old_script_scope_gone", read("old_scope_gone", 
                      '! ("cpSeen" in getroottable())') == "true")
                report["classification"] = "source authored checkpoint -> engine map transition"
            elif report["samples"].get("in_exit_checkpoint") != "true":
                report["classification"] = "harness/precondition: survivor not in NAV exit checkpoint even after authored brush placement"
            else:
                report["classification"] = "checkpoint requirements or engine changelevel unresolved"
            report["success"] = all(report["checks"].values()) and not report["errors"]
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in sockets:
            sock.close()
        if proc is not None and proc.poll() is None:
            try:
                send("quit")
                proc.wait(timeout=10)
            except Exception as exc:
                report["cleanup_warning"] = str(exc)
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if connection:
            connection.close()
        if proc is not None and proc.poll() is not None:
            try:
                common.require_exclusive_game_session(root)
                for path, content in backups.items():
                    if content is None:
                        if path.exists():
                            path.unlink()
                    elif not path.exists() or path.read_bytes() != content:
                        path.write_bytes(content)
                    if (path.read_bytes() if path.exists() else None) != content:
                        raise RuntimeError("Config restore mismatch " + str(path))
                report["config_restored"] = True
            except Exception as exc:
                report["errors"].append("Config restoration error: " + str(exc))
        common.LOG = previous_log
        if log.exists():
            (folder / "console.log").write_bytes(log.read_bytes())
        report["exit_code"] = proc.poll() if proc else None
        report["success"] = report["success"] and not report["errors"] and report.get("config_restored", False)
        (folder / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(folder / "report.json", flush=True)
    return report["success"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-root", type=Path, default=common.GAME)
    parser.add_argument("--startup-timeout", type=int, default=100)
    arguments = parser.parse_args()
    raise SystemExit(0 if run(arguments.game_root, arguments.startup_timeout) else 1)
