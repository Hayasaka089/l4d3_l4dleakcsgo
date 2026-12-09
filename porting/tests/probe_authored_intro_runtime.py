"""Observe ORIGINAL c1m1_hotel info_director/relay I/O, without injecting inputs.

Contract: porting/l4d2_maps/sources/c1m1_hotel.vmf IDs 4610056/4609978:
  director.OnGameplayStart -> relay_intro_start.Trigger, delay 0
  director.OnGameplayStart -> intro_zombie_killer.Kill, delay 10
  relay_intro_start.OnTrigger -> fx_intro.Kill, delay 13.9
These are authored map connections. No synthetic event or EntFire is used.
Run only against an isolated installed runtime; no DLL deployment here.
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


def probe(root: Path, timeout: int) -> bool:
    root = root.resolve()
    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    tag = "authored_intro_" + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + ".log")
    old_log = common.LOG
    report = {"success": False, "source_map": "c1m1_hotel.vmf",
              "event_synthetic": False, "inputs_injected": False,
              "samples": {}, "checks": {}, "errors": []}
    proc = conn = None
    held = []
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game / "cfg" / n for n in ("config.cfg", "video.txt", "video.cfg"))}
    common.LOG = log

    def send(command):
        if ";" in command:
            raise ValueError("Console semicolon injection rejected")
        common.require_owned_listener(proc, netconsole)
        conn.send(command)

    def readback(label, expression, limit=9):
        nonce = "AUTH_" + secrets.token_hex(8)
        mark = log.stat().st_size if log.exists() else 0
        send('script printl("'+nonce+' "+('+expression+'))')
        until = time.monotonic() + limit
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited during "+label)
            match = re.search(r'^'+nonce+r' ([^\r\n]*)\r?$', common.read_since(mark), re.M)
            if match:
                value = match[1].strip()
                report["samples"][label] = value
                return value
            time.sleep(.08)
        raise RuntimeError("Missing VScript readback: "+label)

    def check(label, condition):
        report["checks"][label] = bool(condition)
        if not condition:
            report["errors"].append("Contract failed: "+label)

    try:
        for kind in ("client", "server"):
            report[kind+"_sha256"] = hashlib.sha256(
                (game / "bin/x64" / (kind + ".dll")).read_bytes()).hexdigest()
        (server_port, client_port, netconsole), held = common.reserve_ports()
        password = secrets.token_hex(24)
        args = [str(root / "left4dead3.exe"), "-game", str(game), "-novid",
                "-windowed", "-w", "640", "-h", "480", "-console", "-condebug",
                "-port", str(server_port), "+clientport", str(client_port),
                "-netconport", str(netconsole), "-netconpassword", password,
                "+con_logfile", log.name, "+sv_lan", "1",
                "+mp_gamemode", "coop", "+map", "c1m1_hotel"]
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out / "stdout.log").open("wb") as stdout:
            proc = subprocess.Popen(args, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not common.wait_for_owned_listener(proc, netconsole, timeout):
                raise RuntimeError("Owned netconsole did not initialize")
            conn = common.PersistentConsole(password, netconsole, proc)
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                try:
                    session = readback("session", 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                    if session == "c1m1_hotel coop 2":
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.2)
            else:
                raise RuntimeError("Coop session unavailable")

            # No game state modification: only queries on VMF-authored entities.
            send('script ::authDirector <- Entities.FindByName(null,"director")')
            send('script ::authRelay <- Entities.FindByName(null,"relay_intro_start")')
            check("authored_entities", readback("authored_entities",
                  'authDirector!=null && authDirector.GetClassname()=="info_director" && authRelay!=null && authRelay.GetClassname()=="logic_relay"') == "true")
            check("director_four_authored_outputs", readback("director_actions",
                  'EntityOutputs.GetNumElements(authDirector,"OnGameplayStart")') == "4")
            check("relay_eleven_authored_outputs", readback("relay_actions",
                  'EntityOutputs.GetNumElements(authRelay,"OnTrigger")') == "11")

            def authored_action(entity, output, target, input_name, delay):
                count = int(readback("count_"+target,
                                    f'EntityOutputs.GetNumElements({entity},"{output}")'))
                for index in range(count):
                    send('script ::authAction <- {}')
                    send(f'script EntityOutputs.GetOutputTable({entity},"{output}",authAction,{index})')
                    value = readback(target+"_"+str(index),
                                     'authAction.target+"|"+authAction.input+"|"+authAction.delay+"|"+authAction.times_to_fire')
                    parts = value.split("|")
                    if len(parts) == 4 and parts[0] == target and parts[1] == input_name and abs(float(parts[2])-delay) < .01 and parts[3] == "-1":
                        return True
                return False

            check("director_to_intro_relay", authored_action("authDirector", "OnGameplayStart", "relay_intro_start", "Trigger", 0))
            check("director_to_killers", authored_action("authDirector", "OnGameplayStart", "intro_zombie_killer", "Kill", 10))
            check("intro_relay_to_fx", authored_action("authRelay", "OnTrigger", "fx_intro", "Kill", 13.9))

            # Catch already-fired map I/O with no event injection. Use the
            # engine's simulation time, not wall-clock, for delayed outputs.
            deadline = time.monotonic() + 55
            while time.monotonic() < deadline:
                current = float(readback("clock", "Time()"))
                if current >= 23:
                    break
                time.sleep(.2)
            else:
                raise RuntimeError("Simulation time did not reach authored 13.9 s delay")
            check("authored_10s_killers_removed", readback("killers_removed",
                  'Entities.FindByName(null,"intro_zombie_killer")==null') == "true")
            check("authored_relay_13_9s_fx_removed", readback("fx_removed",
                  'Entities.FindByName(null,"fx_intro")==null') == "true")
            report["success"] = all(report["checks"].values()) and not report["errors"]
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc is not None and proc.poll() is None:
            try:
                if conn:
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
        if conn:
            conn.close()
        if proc is not None and proc.poll() is not None:
            try:
                common.require_exclusive_game_session(root)
                for path, data in configs.items():
                    if data is None:
                        if path.exists():
                            path.unlink()
                    elif not path.exists() or path.read_bytes() != data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None) != data:
                        raise RuntimeError("Config restore mismatch: "+str(path))
                report["config_restored"] = True
            except Exception as exc:
                report["errors"].append("Config restore: "+str(exc))
        common.LOG = old_log
        if log.exists():
            (out / "console.log").write_bytes(log.read_bytes())
        report["owned_exit"] = proc.poll() if proc else None
        report["success"] = report["success"] and not report["errors"] and report.get("config_restored", False)
        (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(out / "report.json", flush=True)
    return report["success"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-root", type=Path, default=common.GAME)
    parser.add_argument("--startup-timeout", type=int, default=100)
    options = parser.parse_args()
    raise SystemExit(0 if probe(options.game_root, options.startup_timeout) else 1)
