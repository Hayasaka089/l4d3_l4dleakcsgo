"""Owned-process The Passing support actor orientation regression probe.

Run after all other L4D3 instances exit:
    python porting/tests/probe_passing_orientation_runtime.py
Runs c6m1_riverbank and c6m3_port independently; no synthetic actors or markers.
For an existing support actor at a real info_survivor_position, force the
replicated intro sequence to -1, sample real animation state, restore a valid
sequence, and exercise the real ReleaseFromSurvivorPosition input.
Screenshots are diagnostic, not automatic client-pose parity assertions.
"""
import argparse
import json
import math
import re
import secrets
import shutil
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as harness

MAPS = ("c6m1_riverbank", "c6m3_port")
FROZEN = 1 << 6  # public/const.h
SUPPORT_TEAM = 4  # TerrorSharedDefs.h
NUM = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"
FIELDS = ("time", "actor", "marker", "position", "intro", "sequence", "cycle",
          "flags", "yaw", "marker_yaw", "x", "y", "z", "eye_yaw")


def angle_delta(a, b):
    return abs((a - b + 180) % 360 - 180)


def verify_missing(samples, tolerance):
    errors = []
    if len(samples) < 3:
        return ["Insufficient missing-sequence samples"]
    first = samples[0]
    if any(s["intro"] != -1 or not s["flags"] & FROZEN or
           s["marker"] != first["marker"] or s["position"] != first["marker"]
           for s in samples):
        errors.append("Missing intro / frozen marker precondition did not persist")
    if any(s["sequence"] < 0 or not 0 <= s["cycle"] <= 1.01 for s in samples):
        errors.append("Invalid fallback animation sequence/cycle")
    if any(angle_delta(s["yaw"], s["marker_yaw"]) > tolerance for s in samples):
        errors.append("Actor yaw deviated from its marker")
    if len({s["sequence"] for s in samples}) != 1:
        errors.append("Fallback sequence changed across missing-intro samples")
    if samples[-1]["time"] <= first["time"]:
        errors.append("Simulation clock did not advance")
    return errors


def probe(root, mapname, args):
    game = root / "left4dead3"
    harness.require_exclusive_game_session(root)
    tag = "passing_orientation_" + mapname + "_" + secrets.token_hex(5)
    out = harness.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + ".log")
    harness.LOG = log
    password = secrets.token_hex(24)
    ports, held = harness.reserve_ports()
    server, client, console = ports
    cmd = [str(root / "left4dead3.exe"), "-game", str(game), "-novid",
           "-windowed", "-w", "1280", "-h", "720", "-console", "-condebug",
           "-port", str(server), "+clientport", str(client), "-netconport",
           str(console), "-netconpassword", password, "+con_logfile", log.name,
           "+developer", "1", "+sv_lan", "1", "+mp_gamemode", "coop", "+map", mapname]
    report = dict(map=mapname, log=str(log), actors=[], errors=[], screenshots={})
    proc = conn = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(command):
        harness.require_owned_listener(proc, console)
        conn.send(command)

    def query(code, pattern, timeout=8):
        start = offset()
        send("script " + code)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("Owned game exited: " + str(proc.returncode))
            match = re.search(pattern, harness.read_since(start), re.M)
            if match:
                return match
            time.sleep(.15)
        raise RuntimeError("Missing console evidence: " + pattern)

    def discover():
        # Re-read actor handles each time: map I/O may spawn a different cast.
        start = offset()
        slots = ",".join(map(str, range(1, 33)))
        send('script foreach(i in [' + slots + ']) if(PlayerInstanceFromIndex(i)!=null && PlayerInstanceFromIndex(i).GetTeam()==4 && !PlayerInstanceFromIndex(i).IsDead() && IsPlayerABot(PlayerInstanceFromIndex(i))) printl("PASSING_ACTOR "+i)')
        send('script printl("PASSING_DISCOVERY_DONE")')
        if not harness.wait_for(start, "PASSING_DISCOVERY_DONE", 8, proc):
            raise RuntimeError("Actor discovery did not finish")
        return sorted({int(i) for i in re.findall(r"^PASSING_ACTOR (\d+)\s*$",
                                                  harness.read_since(start), re.M)})

    def select(index):
        send("script ::pa <- PlayerInstanceFromIndex(" + str(index) + ")")
        query('if(pa!=null && pa.GetTeam()==4 && !pa.IsDead()) printl("PASSING_SELECTED "+pa.GetEntityIndex())',
              r"^PASSING_SELECTED " + str(index) + r"\s*$")
        # Both m_positionEntity and actual hierarchy must agree.
        query('if(NetProps.HasProp(pa,"m_positionEntity") && NetProps.HasProp(pa,"m_survivorIntroSequence") && NetProps.HasProp(pa,"m_flCycle") && NetProps.HasProp(pa,"m_fFlags")) printl("PASSING_PROPS_OK")',
              r"^PASSING_PROPS_OK\s*$")

    def sample(label):
        # Actual parent and replicated position entity are independent readbacks.
        code = (
            'if(pa!=null) printl("PASSING_SAMPLE ' + label + ' "+Time()+" "+pa.GetEntityIndex()+" "'
            '+(pa.GetMoveParent()==null?-1:pa.GetMoveParent().GetEntityIndex())+" "'
            '+(NetProps.GetPropEntity(pa,"m_positionEntity")==null?-1:NetProps.GetPropEntity(pa,"m_positionEntity").GetEntityIndex())+" "'
            '+NetProps.GetPropInt(pa,"m_survivorIntroSequence")+" "+pa.GetSequence()+" "'
            '+NetProps.GetPropFloat(pa,"m_flCycle")+" "+NetProps.GetPropInt(pa,"m_fFlags")+" "'
            '+pa.GetAngles().y+" "+(pa.GetMoveParent()==null?0:pa.GetMoveParent().GetAngles().y)+" "'
            '+pa.GetOrigin().x+" "+pa.GetOrigin().y+" "+pa.GetOrigin().z+" "+pa.EyeAngles().y)')
        match = query(code, r"^PASSING_SAMPLE " + label + r" " +
                      r"\s+".join("(" + NUM + ")" for _ in FIELDS) + r"\s*$")
        values = dict(zip(FIELDS, map(float, match.groups())))
        for k in ("actor", "marker", "position", "intro", "sequence", "flags"):
            values[k] = int(values[k])
        return values

    def marker_name():
        return query('if(pa.GetMoveParent()!=null) printl("PASSING_MARKER "+pa.GetMoveParent().GetClassname()+" "+pa.GetMoveParent().GetName())',
                     r"^PASSING_MARKER info_survivor_position ([^\r\n]+)").group(1).strip()

    def trigger_authored_setup():
        # Retail BSP entity lump: c6m1 branch_zoey OnTrue/OnFalse spawns
        # the selected actor and teleports it to the corresponding *_start.
        # c6m3 l4d1_survivors_relay starts disabled and contains the three
        # actual SpawnSurvivor and TeleportToSurvivorPosition outputs.
        # This is an explicitly labelled assisted setup, never a synthetic bot.
        name = "branch_zoey" if mapname == MAPS[0] else "l4d1_survivors_relay"
        cls = "logic_branch" if mapname == MAPS[0] else "logic_relay"
        send(f'script ::passingSetup <- Entities.FindByName(null,"{name}")')
        query('if(passingSetup!=null) printl("PASSING_SETUP "+passingSetup.GetClassname())',
              r"^PASSING_SETUP " + cls + r"\s*$")
        report["setup"] = "assisted authored I/O: " + name
        if mapname == MAPS[1]:
            send('script EntFireByHandle(passingSetup,"Enable","",0,null,null)')
            time.sleep(.25)
        input_name = "Test" if mapname == MAPS[0] else "Trigger"
        send(f'script EntFireByHandle(passingSetup,"{input_name}","",0,null,null)')

    def screenshot(label, state):
        # Place only the owned human observer near the support actor. Looking
        # toward its upper body makes screenshots useful across both chapters.
        yaw = math.radians(state["marker_yaw"])
        x = state["x"] + 112 * math.cos(yaw)
        y = state["y"] + 112 * math.sin(yaw)
        z = state["z"] + 10
        face = (state["marker_yaw"] + 180) % 360
        send(f"setpos {x:.3f} {y:.3f} {z:.3f}; setang 8 {face:.3f} 0; hideconsole")
        time.sleep(.35)
        name = tag + "_" + label
        send("jpeg " + name + " 90")
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            hits = list((game / "screenshots").glob(name + "*.jpg"))
            if hits and hits[0].stat().st_size:
                dest = out / (label + ".jpg")
                shutil.copy2(hits[0], dest)
                report["screenshots"][label] = str(dest)
                return
            time.sleep(.2)
        report["errors"].append("No screenshot: " + label)

    def collect(phase):
        rows = []
        for i in range(args.samples):
            rows.append(sample(phase + str(i)))
            time.sleep(args.interval)
        return rows

    try:
        with (out / "stdout.log").open("wb") as stdout:
            for sock in held:
                sock.close()
            harness.require_exclusive_game_session(root)
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not harness.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError("Owned netconsole failed to initialize")
            conn = harness.PersistentConsole(password, console, proc)
            if not harness.wait_for(0, "Initializing Director's script", args.startup_timeout, proc):
                raise RuntimeError("Director startup missing")
            deadline = time.monotonic() + args.startup_timeout
            while time.monotonic() < deadline:
                try:
                    query('if(GetListenServerHost()!=null && GetListenServerHost().GetTeam()==2) printl("PASSING_HOST "+GetMapName())',
                          r"^PASSING_HOST " + mapname + r"\s*$", 3)
                    break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                    time.sleep(.5)
            else:
                raise RuntimeError("Listen survivor not ready")
            send("sv_cheats 1; god 1; hideconsole")
            # Preserve map I/O; do not synthesize a replacement actor.
            deadline = time.monotonic() + args.actor_timeout
            assist_after = time.monotonic() + min(15, args.actor_timeout / 2)
            report["setup"] = "natural map I/O"
            assisted = False
            candidates = []
            while time.monotonic() < deadline:
                candidates = []
                for index in discover():
                    select(index)
                    state = sample("discovery")
                    if state["marker"] >= 0 and state["position"] == state["marker"] and state["flags"] & FROZEN:
                        candidates.append((index, marker_name()))
                if candidates:
                    break
                if not assisted and time.monotonic() >= assist_after:
                    trigger_authored_setup()
                    assisted = True
                time.sleep(1)
            if not candidates:
                raise RuntimeError("No living support bot attached to an authored marker; natural map I/O did not reach the required state")
            send("director_stop; noclip")
            report["candidates"] = candidates
            for index, marker in candidates:
                select(index)
                prefix = "actor" + str(index)
                case = dict(index=index, marker=marker, errors=[])
                report["actors"].append(case)
                before = sample(prefix + "_baseline")
                case["baseline"] = before
                if before["marker"] < 0 or before["position"] != before["marker"] or not before["flags"] & FROZEN:
                    case["errors"].append("Actor left marker before intervention")
                    report["errors"].extend(prefix + ": " + e for e in case["errors"])
                    continue
                screenshot(prefix + "_baseline", before)
                try:
                    send('script NetProps.SetPropInt(pa,"m_survivorIntroSequence",-1)')
                    case["missing"] = collect(prefix + "_missing")
                    case["errors"].extend(verify_missing(case["missing"], args.yaw_tolerance))
                    screenshot(prefix + "_missing", case["missing"][-1])
                    # Restore original authored sequence if valid; otherwise
                    # use the actual selected fallback (not a guessed index).
                    valid = before["intro"] if before["intro"] >= 0 else case["missing"][-1]["sequence"]
                    if valid >= 0:
                        send(f'script NetProps.SetPropInt(pa,"m_survivorIntroSequence",{valid})')
                        case["valid"] = collect(prefix + "_valid")
                        if any(s["intro"] != valid or s["sequence"] != valid for s in case["valid"]):
                            case["errors"].append("Valid intro sequence was not restored/applied")
                        screenshot(prefix + "_valid", case["valid"][-1])
                    else:
                        case["errors"].append("No valid sequence available to restore")
                    send('script EntFireByHandle(pa,"ReleaseFromSurvivorPosition","",0,null,null)')
                    time.sleep(.5)
                    case["released"] = collect(prefix + "_released")
                    if any(s["marker"] != -1 or s["position"] != -1 or s["flags"] & FROZEN or
                           s["intro"] != -1 for s in case["released"]):
                        case["errors"].append("Release did not clear parent, position, freeze and intro")
                    screenshot(prefix + "_released", case["released"][-1])
                finally:
                    # The owned session is disposable; restore the intro value
                    # if an error interrupts before release.
                    if "released" not in case and proc.poll() is None:
                        send(f'script NetProps.SetPropInt(pa,"m_survivorIntroSequence",{before["intro"]})')
                report["errors"].extend(prefix + ": " + e for e in case["errors"])
    except Exception as error:
        report["errors"].append(str(error))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    send("quit")
                    proc.wait(timeout=8)
                except (OSError, RuntimeError, subprocess.TimeoutExpired):
                    pass
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=8)
        if conn:
            conn.close()
        report["exit_code"] = proc.poll() if proc else None
        report["success"] = bool(report["actors"]) and not report["errors"] and all(
            not c["errors"] and "released" in c for c in report["actors"])
        (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(json.dumps(dict(map=mapname, success=report["success"],
                              errors=report["errors"], report=str(out / "report.json"))), flush=True)
    return report["success"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-root", type=Path, default=harness.GAME)
    parser.add_argument("--maps", nargs="+", choices=MAPS, default=MAPS)
    parser.add_argument("--samples", type=int, default=8)
    parser.add_argument("--interval", type=float, default=.3)
    parser.add_argument("--yaw-tolerance", type=float, default=3.)
    parser.add_argument("--startup-timeout", type=int, default=120)
    parser.add_argument("--actor-timeout", type=int, default=60)
    parser.add_argument("--guard-only", action="store_true",
                        help="Only check existing process exclusion; never start the game")
    args = parser.parse_args()
    if args.samples < 3 or args.interval <= 0 or args.yaw_tolerance < 0:
        parser.error("Require >=3 samples, positive interval and nonnegative yaw tolerance")
    root = args.game_root.resolve()
    try:
        harness.require_exclusive_game_session(root)
    except RuntimeError as error:
        print(str(error), flush=True)
        return 2
    if args.guard_only:
        print("No existing L4D3 session; guard passed; no game launched.")
        return 0
    results = [probe(root, m, args) for m in args.maps]
    return 0 if all(results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
