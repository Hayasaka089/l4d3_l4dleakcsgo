"""Real self-heal and exit-checkpoint HUD capture in an exclusive owned game.
No synthetic use-action/transition props. The checkpoint warp is an explicit
cheat-assisted placement, not a forced changelevel. PNGs are diagnostic.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as common

NUM = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only", action="store_true")
    parser.add_argument("--phase", choices=("heal", "revive", "revive-helper", "transition", "both", "all"), default="all")
    parser.add_argument("--resolution", nargs=2, type=int, default=(1280, 720))
    parser.add_argument("--startup-timeout", type=int, default=120)
    args = parser.parse_args()
    if not all(320 <= n <= 7680 for n in args.resolution):
        parser.error("Resolution out of range")
    root = common.GAME.resolve()
    try:
        common.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        print("BLOCKED: " + str(exc))
        return 2
    if args.guard_only:
        print("PASS: guard only; no launch")
        return 0
    phases = ("heal", "revive", "revive-helper", "transition") if args.phase == "all" else ("heal", "transition") if args.phase == "both" else (args.phase,)
    results = [probe(root, phase, args) for phase in phases]
    return 0 if all(results) else 1


def probe(root, phase, args):
    from PIL import Image, ImageStat
    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    tag = "hud_progress_" + phase + "_" + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + ".log")
    common.LOG = log
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game / "cfg" / n for n in ("config.cfg", "video.txt", "video.cfg"))}
    password = secrets.token_hex(24)
    ports, held = common.reserve_ports()
    server, client, console = ports
    resolution = tuple(args.resolution)
    cmd = [str(root / "left4dead3.exe"), "-game", str(game), "-novid", "-windowed", "-noborder",
           "-w", str(resolution[0]), "-h", str(resolution[1]), "-console", "-condebug",
           "-port", str(server), "+clientport", str(client), "-netconport", str(console),
           "-netconpassword", password, "+con_logfile", log.name, "+sv_lan", "1",
           "+mp_gamemode", "coop", "+map", "c1m2_streets"]
    report = dict(phase=phase, resolution=resolution, captures={}, samples=[], errors=[], success=False,
                  dll_hashes={n: hashlib.sha256((game / 'bin/x64' / n).read_bytes()).hexdigest() for n in ('client.dll', 'server.dll')})
    proc = conn = None
    original_style = None

    def send(command):
        common.require_owned_listener(proc, console)
        conn.send(command)

    def query(expression, pattern, timeout=8):
        nonce = "HUDPROG_" + secrets.token_hex(5)
        mark = log.stat().st_size if log.exists() else 0
        send('script printl("' + nonce + ' "+(' + expression + '))')
        return expect(r"^" + nonce + " " + pattern + r"\s*$", mark, timeout)

    def expect(pattern, mark, timeout=8):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if proc.poll() is not None:
                raise RuntimeError("Owned game exited")
            match = re.search(pattern, common.read_since(mark), re.M)
            if match:
                return match
            time.sleep(.1)
        raise RuntimeError("Missing readback: " + pattern)

    def state():
        m = query('Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetEntityIndex()+" "+GetListenServerHost().GetTeam()+" "+GetListenServerHost().GetHealth()', r"(\S+) (\S+) (\d+) (\d+) (\d+)")
        result = dict(map=m[1], mode=m[2], host=int(m[3]), team=int(m[4]), health=int(m[5]))
        if result["mode"] != "coop" or result["team"] != 2 or result["health"] <= 0:
            raise RuntimeError("Not a living Coop survivor: " + repr(result))
        return result

    def style():
        mark = log.stat().st_size if log.exists() else 0
        send("ui_style_l4d")
        return int(expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)', mark)[1])

    def use():
        # The console tokenizer has a finite argument buffer. Keep the query
        # short with an alias initialized in the owned server script VM.
        p = "hudProgHost"
        expression = '+" "+'.join(("Time()", f'NetProps.GetPropInt({p},"m_iCurrentUseAction")',
            f'NetProps.GetPropFloat({p},"m_flProgressBarDuration")', f'NetProps.GetPropFloat({p},"m_flProgressBarStartTime")',
            f'(NetProps.GetPropEntity({p},"m_useActionOwner")=={p})', f'(NetProps.GetPropEntity({p},"m_useActionTarget")=={p})', f'{p}.GetHealth()'))
        m = query(expression, f"({NUM}) (\\d+) ({NUM}) ({NUM}) (true|false) (true|false) (\\d+)")
        data = dict(time=float(m[1]), action=int(m[2]), duration=float(m[3]), start=float(m[4]), owner=m[5]=="true", target=m[6]=="true", health=int(m[7]))
        report["samples"].append(data)
        return data

    def checkpoint():
        m = query('Director.GetMapName()+" "+NetProps.GetPropInt(Entities.FindByName(null,"checkpoint_entrance"),"DataMap.m_eDoorState")+" "+NetProps.GetPropBool(Entities.FindByName(null,"c1m2_c1m3_changelevel"),"DataMap.m_bCheckpointDoorOpen")+" "+NetProps.GetPropBool(Entities.FindByName(null,"c1m2_c1m3_changelevel"),"DataMap.m_bChanging")+" "+Director.IsAnySurvivorInExitCheckpoint()', r"(\S+) (\d+) (true|false) (true|false) (true|false)")
        data = dict(map=m[1], door=int(m[2]), open=m[3]=="true", changing=m[4]=="true", exit_occupied=m[5]=="true")
        report["samples"].append(data)
        return data

    def revive():
        m = query('Time()+" "+hudProgHost.IsIncapacitated()+" "+hudProgHost.IsDead()+" "+NetProps.GetPropFloat(hudProgHost,"m_flProgressBarDuration")+" "+NetProps.GetPropFloat(hudProgHost,"m_flProgressBarStartTime")+" "+(NetProps.GetPropEntity(hudProgHost,"m_reviveOwner")!=null)+" "+hudProgHost.GetHealth()', f"({NUM}) (true|false) (true|false) ({NUM}) ({NUM}) (true|false) (\\d+)")
        data = dict(time=float(m[1]), incap=m[2]=="true", dead=m[3]=="true", duration=float(m[4]), start=float(m[5]), owner=m[6]=="true", health=int(m[7]))
        report["samples"].append(data)
        return data

    def wait(test, timeout=20):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                result = test()
                if result:
                    return result
            except RuntimeError:
                if proc.poll() is not None:
                    raise
            time.sleep(.2)
        raise RuntimeError("State precondition timed out")

    def capture(label, sample, predicate):
        before = sample()
        if not predicate(before):
            raise RuntimeError("Invalid pre-capture state: " + repr(before))
        wanted = style()
        name = tag + "_" + label
        send("hideconsole")
        send("screenshot " + name)
        end = time.monotonic() + 10
        target = out / (label + ".png")
        while time.monotonic() < end:
            if proc.poll() is not None:
                raise RuntimeError("Owned game exited during capture")
            hits = list((game / "screenshots").glob(name + "*.tga"))
            if len(hits) > 1:
                raise RuntimeError("Ambiguous screenshot")
            if hits:
                try:
                    with Image.open(hits[0]) as im:
                        im.load()
                        if im.size != resolution or max(ImageStat.Stat(im.convert("RGB").resize((64,36))).stddev) < 4:
                            raise RuntimeError("Invalid capture dimensions/content")
                        im.convert("RGB").save(target, "PNG")
                    with Image.open(target) as png:
                        png.load()
                        if png.format != "PNG" or png.size != resolution:
                            raise RuntimeError("Invalid PNG conversion")
                    break
                except OSError:
                    pass
            time.sleep(.1)
        else:
            raise RuntimeError("No complete TGA: " + label)
        after = sample()
        if not predicate(after) or style() != wanted:
            raise RuntimeError("Invalid post-capture state: " + repr(after))
        report["captures"][label] = dict(path=str(target), sha256=hashlib.sha256(target.read_bytes()).hexdigest(), before=before, after=after, style=wanted, visual_verified=False)
        print("CAPTURE " + str(target), flush=True)

    def revive_helper_phase():
        """Human holds USE on a genuinely incapacitated survivor bot."""
        import math

        h, b = "hudProgHost", "hpReviveBot"
        send("survivor_incap_decay_rate 0; sb_stop 1; -attack; -attack2; -use")
        used = set()

        def vector(expr):
            m = query('+" "+'.join(expr + "." + axis for axis in "xyz"),
                      " ".join("(" + NUM + ")" for _ in range(3)))
            result = tuple(map(float, m.groups()))
            if not all(math.isfinite(v) for v in result):
                raise RuntimeError("Nonfinite position")
            return result

        def sample():
            # Both reciprocal handles and both progress clocks are read
            # from the real entities, not synthesized by this probe.
            m = query('+" "+'.join(("Time()", b+".GetEntityIndex()", b+".IsIncapacitated()", b+".IsDead()", b+".GetHealth()",
                f'(NetProps.GetPropEntity({b},"m_reviveOwner")=={h})', f'(NetProps.GetPropEntity({h},"m_reviveTarget")=={b})',
                f'NetProps.GetPropFloat({h},"m_flProgressBarDuration")', f'NetProps.GetPropFloat({h},"m_flProgressBarStartTime")')),
                f"({NUM}) (\\d+) (true|false) (true|false) (-?\\d+) (true|false) (true|false) ({NUM}) ({NUM})")
            n = query('+" "+'.join((f'NetProps.GetPropFloat({b},"m_flProgressBarDuration")',
                f'NetProps.GetPropFloat({b},"m_flProgressBarStartTime")', h+".GetButtonMask()",
                f'(NetProps.GetPropInt({h},"m_fFlags") & 1)', f'({h}.GetOrigin()-{b}.GetOrigin()).Length()')),
                f"({NUM}) ({NUM}) (\\d+) (\\d+) ({NUM})")
            row = dict(time=float(m[1]), bot=int(m[2]), incap=m[3]=="true", dead=m[4]=="true", health=int(m[5]),
                       owner=m[6]=="true", target=m[7]=="true", duration=float(m[8]), start=float(m[9]),
                       bot_duration=float(n[1]), bot_start=float(n[2]), buttons=int(n[3]), grounded=bool(int(n[4])), distance=float(n[5]))
            report["samples"].append(row)
            return row

        def active(s):
            return (s["bot"] == index and s["incap"] and not s["dead"] and s["owner"] and s["target"]
                    and s["grounded"] and s["distance"] <= 90 and s["buttons"] & 32
                    and s["duration"] > 0 and s["duration"] == s["bot_duration"]
                    and abs(s["start"] - s["bot_start"]) < .05
                    and 0 <= s["time"] - s["start"] < s["duration"])

        for wanted in (1, 2):
            send(f"ui_style_l4d {wanted}")
            time.sleep(2)
            if style() != wanted:
                raise RuntimeError("Wrong revive-helper style")
            # Select a fresh actual bot each time; never incapacitate the host.
            nonce = "REVIVEBOT_" + secrets.token_hex(5)
            mark = log.stat().st_size if log.exists() else 0
            send('script foreach(i in ['+','.join(map(str, range(1,33)))+']) if(PlayerInstanceFromIndex(i)!=null && PlayerInstanceFromIndex(i).GetTeam()==2 && IsPlayerABot(PlayerInstanceFromIndex(i)) && !PlayerInstanceFromIndex(i).IsDead() && !PlayerInstanceFromIndex(i).IsIncapacitated()) printl("'+nonce+' "+i)')
            send('script printl("'+nonce+' DONE")')
            expect(r'^'+nonce+r' DONE\s*$', mark)
            indices = set(map(int, re.findall(r'^'+nonce+r' (\d+)\s*$', common.read_since(mark), re.M))) - used
            if not indices:
                raise RuntimeError("No unused living survivor bot")
            index = min(indices)
            used.add(index)
            send(f"script ::{b} <- PlayerInstanceFromIndex({index})")
            send(f'script {b}.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')
            wait(lambda: (s if (s := sample())["bot"] == index and s["incap"] and not s["dead"] else None), 10)
            # Try current origin first. If out of reach/occluded, bounded
            # explicit cheat-assisted host placement around the read-back
            # bot origin. No teleport of the patient or admission properties.
            positions = [None] + [(r, yaw) for r in (60, 48) for yaw in range(0, 360, 90)]
            started = None
            for candidate in positions:
                if candidate is not None:
                    r, yaw = candidate
                    bx, by, bz = vector(b+".GetOrigin()")
                    angle = math.radians(yaw)
                    send(f"setpos {bx+r*math.cos(angle):.3f} {by+r*math.sin(angle):.3f} {bz+2:.3f}")
                    time.sleep(.6)
                before = sample()
                if before["bot"] != index or before["dead"] or not before["incap"]:
                    raise RuntimeError("Patient lost before real revive: " + repr(before))
                if not before["grounded"] or not 0 < before["distance"] <= 90 or before["owner"] or before["target"]:
                    continue
                eyes, center = vector(h+".EyePosition()"), vector(b+".GetCenter()")
                dx, dy, dz = (c-e for c,e in zip(center,eyes))
                yaw = math.degrees(math.atan2(dy,dx))
                pitch = -math.degrees(math.atan2(dz, math.hypot(dx,dy)))
                send(f"setang {pitch:.3f} {yaw:.3f} 0; hideconsole")
                time.sleep(.3)
                report.setdefault("revive_helper_placements", []).append(dict(style=wanted, bot=index, candidate=candidate,
                    host=vector(h+".GetOrigin()"), patient=vector(b+".GetOrigin()"), aim=[pitch,yaw,0], before=before))
                send("+use")
                try:
                    started = wait(lambda: (s if active(s := sample()) else None), 3)
                except RuntimeError:
                    send("-use")
                    if proc.poll() is not None:
                        raise
                    continue
                break
            if started is None:
                raise RuntimeError("No real human revive admitted after bounded placement")
            try:
                capture(f"style{wanted}_revive_helper", sample, active)
                final = wait(lambda: (s if (s := sample())["bot"] == index and not s["incap"] and not s["dead"]
                    and s["health"] > 0 and not s["owner"] and not s["target"] and s["duration"] == 0
                    and s["bot_duration"] == 0 and s["time"] >= started["start"] + started["duration"] - .1 else None), 20)
                report[f"style{wanted}_revive_helper_completed"] = dict(started=started, recovered=final)
            finally:
                send("-use")
            time.sleep(2)

    try:
        with (out / "stdout.log").open("wb") as stdout:
            common.require_exclusive_game_session(root)
            for sock in held:
                sock.close()
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not common.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError("Owned console not ready")
            conn = common.PersistentConsole(password, console, proc)
            report["initial"] = wait(state, args.startup_timeout)
            if report["initial"]["map"] != "c1m2_streets":
                raise RuntimeError("Wrong initial chapter")
            original_style = style()
            send("script ::hudProgHost <- GetListenServerHost()")
            send("sv_cheats 1; director_stop; sb_stop 1; sb_dont_shoot 1; gameui_hide; hideconsole")
            time.sleep(5)
            if phase == "heal":
                for wanted in (1, 2):
                    send("ui_style_l4d " + str(wanted))
                    time.sleep(2)
                    send("hurtme 35")
                    send("give first_aid_kit")
                    time.sleep(1)
                    def ready():
                        send("slot4")
                        time.sleep(.4)
                        m = query('hudProgHost.GetActiveWeapon().GetClassname()+" "+NetProps.GetPropInt(hudProgHost,"m_fFlags")', r"(\S+) (\d+)")
                        return m[1] == "weapon_first_aid_kit" and int(m[2]) & 1
                    wait(ready, 15)
                    # Let the real equip and damage reaction finish before
                    # holding attack. Verify the active weapon and ground.
                    time.sleep(3)
                    initial = use()
                    if initial["action"] != 0 or not 0 < initial["health"] < 100:
                        raise RuntimeError("Heal precondition failed: " + repr(initial))
                    send("+attack")
                    time.sleep(.5)
                    report["style%d_buttons" % wanted] = int(query('hudProgHost.GetButtonMask()', r"(\d+)")[1])
                    active = lambda s: s["action"] == 1 and s["duration"] > 0 and s["owner"] and s["target"] and 0 <= s["time"]-s["start"] < s["duration"]
                    wait(lambda: (s if active(s := use()) else None), 8)
                    capture("style%d_heal" % wanted, use, active)
                    final = wait(lambda: (s if (s := use())["action"] == 0 and s["health"] > initial["health"] else None), 15)
                    send("-attack")
                    report["style%d_heal_completed" % wanted] = final
            elif phase == "revive":
                send("survivor_incap_decay_rate 0; sb_stop 0")
                for wanted in (1, 2):
                    send("ui_style_l4d " + str(wanted))
                    time.sleep(2)
                    send('script hudProgHost.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')
                    wait(lambda: (s if (s := revive())["incap"] and not s["dead"] else None), 10)
                    active = lambda s: s["incap"] and not s["dead"] and s["owner"] and s["duration"] > 0 and 0 <= s["time"]-s["start"] < s["duration"]
                    wait(lambda: (s if active(s := revive()) else None), 30)
                    capture("style%d_revive" % wanted, revive, active)
                    report["style%d_revive_completed" % wanted] = wait(lambda: (s if not (s := revive())["incap"] and not s["dead"] and not s["owner"] else None), 20)
                    time.sleep(3)
            elif phase == "revive-helper":
                revive_helper_phase()
            else:
                # Native authored checkpoint entities, not a synthetic trigger.
                query('Entities.FindByName(null,"checkpoint_entrance").GetClassname()+" "+Entities.FindByName(null,"c1m2_c1m3_changelevel").GetClassname()', r"prop_door_rotating_checkpoint info_changelevel")
                # BSP model *18: (-7720,-4800,384)..(-7192,-4592,624).
                # Door hinge (-7504,-4584,438), 90 degree sweep. Discover
                # actual mounted NAV centers inside the brush, not hardcoded
                # player positions. Keep clearance from the entire sweep.
                import math
                import struct
                bsp = game / "maps/c1m2_streets.bsp"
                with bsp.open("rb") as source:
                    header = source.read(1036)
                    if header[:4] != b"VBSP":
                        raise RuntimeError("Invalid authored BSP")
                    model_offset, model_length, _, _ = struct.unpack_from("<4i", header, 8+14*16)
                    if model_length < 19*48:
                        raise RuntimeError("Missing checkpoint brush model")
                    source.seek(model_offset + 18*48)
                    bounds = struct.unpack("<9f3i", source.read(48))[:6]
                if bounds != (-7720., -4800., 384., -7192., -4592., 624.):
                    raise RuntimeError("Unexpected checkpoint brush bounds: " + repr(bounds))
                report["checkpoint_brush_bounds"] = bounds
                send('script ::hpDoor <- Entities.FindByName(null,"checkpoint_entrance")')
                send('script ::hpAreas <- {}')
                send('script NavMesh.GetNavAreasInRadius(Vector(-7456,-4696,504),320,hpAreas)')
                mark = log.stat().st_size if log.exists() else 0
                nonce = "HUDNAV_" + secrets.token_hex(5)
                send('script foreach(k,a in hpAreas) if(a.GetSpawnAttributes() & 2048) printl("'+nonce+' "+a.GetID()+" "+a.GetCenter().x+" "+a.GetCenter().y+" "+a.GetCenter().z+" "+a.GetSizeX()+" "+a.GetSizeY()+" "+a.GetSpawnAttributes())')
                send('script printl("'+nonce+' DONE")')
                expect(r'^'+nonce+r' DONE\s*$', mark)
                rows = re.findall(r'^'+nonce+r' (\d+) '+r' '.join('('+NUM+')' for _ in range(5))+r' (\d+)\s*$', common.read_since(mark), re.M)
                candidates = []
                for row in rows:
                    aid, x, y, z, sx, sy, attr = int(row[0]), *map(float,row[1:6]), int(row[6])
                    # Full player hull margin, no PLAYER_START or DOOR areas.
                    if not (bounds[0]+20 < x < bounds[3]-20 and bounds[1]+20 < y < bounds[4]-20 and bounds[2] <= z < bounds[5]-72): continue
                    if min(sx,sy) < 36 or attr & ((1<<7)|(1<<18)): continue
                    # A single large NAV area can contain several survivors.
                    # Sample its interior with a standing hull margin and
                    # check the actual last-known area after placement.
                    for px in range(math.ceil(x-sx/2+24), math.floor(x+sx/2-24)+1, 48):
                        for py in range(math.ceil(y-sy/2+24), math.floor(y+sy/2-24)+1, 48):
                            if not (bounds[0]+20 < px < bounds[3]-20 and bounds[1]+20 < py < bounds[4]-20): continue
                            if math.hypot(px+7504,py+4584) < 112: continue
                            candidates.append((aid,px,py,z))
                candidates.sort(key=lambda a: -math.hypot(a[1]+7504,a[2]+4584))
                report["checkpoint_nav_candidates"] = candidates
                def roster():
                    mark = log.stat().st_size if log.exists() else 0
                    nonce = "HUDROSTER_" + secrets.token_hex(5)
                    send('script foreach(i in [1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32]) if(PlayerInstanceFromIndex(i)!=null && PlayerInstanceFromIndex(i).GetTeam()==2 && !PlayerInstanceFromIndex(i).IsDead()) printl("'+nonce+' "+i)')
                    send('script printl("'+nonce+' DONE")')
                    expect(r'^'+nonce+r' DONE\s*$', mark)
                    indices = sorted(set(map(int,re.findall(r'^'+nonce+r' (\d+)\s*$',common.read_since(mark),re.M))))
                    result = []
                    for index in indices:
                        send('script ::hpP <- PlayerInstanceFromIndex('+str(index)+')')
                        m = query('hpP.GetOrigin().x+" "+hpP.GetOrigin().y+" "+hpP.GetOrigin().z+" "+(hpP.GetLastKnownArea()==null?-1:hpP.GetLastKnownArea().GetID())+" "+(hpP.GetLastKnownArea()==null?0:hpP.GetLastKnownArea().GetSpawnAttributes())', r'('+NUM+r') ('+NUM+r') ('+NUM+r') (-?\d+) (\d+)')
                        result.append(dict(index=index,pos=list(map(float,m.groups()[:3])),area=int(m[4]),attributes=int(m[5])))
                    report.setdefault("checkpoint_rosters",[]).append(result)
                    return result
                wait(lambda: query('Time()', '(' + NUM + ')') and float(query('Time()', '(' + NUM + ')')[1]) > 12, 30)
                # A real survivor bot can close the checkpoint before our
                # explicit Close input. Reserve capture time before occupancy.
                send("changelevel_pause_interval 40")
                send("ui_style_l4d 1")
                send("ent_fire checkpoint_entrance Unlock")
                send("ent_fire checkpoint_entrance PlayerOpen")
                wait(lambda: (s if (s := checkpoint())["open"] and not s["changing"] else None))
                send("warp_all_survivors_to_checkpoint")
                wait(lambda: (s if (s := checkpoint())["exit_occupied"] and s["open"] and not s["changing"] else None))
                players = roster()
                if len(players) != 4 or report["initial"]["host"] not in [p["index"] for p in players]:
                    raise RuntimeError("Expected four living survivors")
                # Bounded placement using distinct measured NAV centers. No
                # collision/flag overrides. Actual last-known-area readback
                # must confirm each placement before closing the door.
                assigned = []
                for p in players:
                    chosen = next((a for a in candidates if all(math.hypot(a[1]-b[1],a[2]-b[2]) >= 40 for b in assigned)),None)
                    if chosen is None:
                        raise RuntimeError("Insufficient separated checkpoint NAV centers")
                    assigned.append(chosen)
                    aid,x,y,z = chosen
                    send('script foreach(k,a in hpAreas) if(a.GetID()=='+str(aid)+') ::hpPlaceArea <- a')
                    m = query('hpPlaceArea.GetZ(Vector('+f'{x:.3f},{y:.3f},{z:.3f}'+'))', '('+NUM+')')
                    z = float(m[1])
                    send('script PlayerInstanceFromIndex('+str(p["index"])+').SetOrigin(Vector('+f'{x:.3f},{y:.3f},{z+2:.3f}'+'))')
                report["checkpoint_placements"] = assigned
                time.sleep(2)
                def placed():
                    actual = roster()
                    return len(actual)==len(players) and all(p["index"]==old["index"] and p["area"]==a[0] and p["attributes"] & 2048 and math.hypot(p["pos"][0]+7504,p["pos"][1]+4584)>=100 for p,old,a in zip(actual,players,assigned))
                wait(placed,10)
                pending = lambda s: s["map"] == "c1m2_streets" and s["changing"] and not s["open"]
                if not pending(checkpoint()):
                    try:
                        capture("style1_checkpoint_open", checkpoint, lambda s: s["exit_occupied"] and s["open"] and not s["changing"])
                    except RuntimeError as exc:
                        if not str(exc).startswith(('Invalid pre-capture state:', 'Invalid post-capture state:')) or not pending(checkpoint()):
                            raise
                        report['checkpoint_open_capture_race'] = str(exc)
                if pending(checkpoint()):
                    report['checkpoint_close_source'] = 'observed actual automatic close'
                else:
                    # Map I/O Close, not a forced map or synthetic transition.
                    send("ent_fire checkpoint_entrance Close")
                    report['checkpoint_close_source'] = 'actual Close input'
                def closed_transition():
                    s = checkpoint()
                    roster()
                    return s if pending(s) else None
                wait(closed_transition)
                def transition_capture(label):
                    # The native transition starts with a fade. Reject a
                    # near-black frame, but allow the real transition to
                    # continue; it is not proof of a visible statistics HUD.
                    for attempt in range(3):
                        try:
                            capture(label + ("_retry"+str(attempt) if attempt else ""), checkpoint, pending)
                            return
                        except RuntimeError as exc:
                            if str(exc) != "Invalid capture dimensions/content":
                                raise
                            report.setdefault("rejected_transition_frames", []).append(label+":"+str(attempt))
                            time.sleep(.7)
                    report["errors"].append("No visible statistics frame: "+label)
                transition_capture("style1_transition")
                send("ui_style_l4d 2")
                time.sleep(2)
                transition_capture("style2_transition_hot")
                destination = wait(lambda: (s if (s := state())["map"] == "c1m3_mall" else None), args.startup_timeout)
                report["destination"] = destination
                capture("destination", state, lambda s: s["map"] == "c1m3_mall")
            report["success"] = True
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    send("-attack")
                    if original_style is not None:
                        send("ui_style_l4d " + str(original_style))
                    send("quit")
                    proc.wait(timeout=10)
                except (OSError, RuntimeError, subprocess.TimeoutExpired) as exc:
                    report["errors"].append("Cleanup: " + str(exc))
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
            for path, data in configs.items():
                try:
                    if data is None:
                        if path.exists(): path.unlink()
                    elif not path.exists() or path.read_bytes() != data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None) != data:
                        raise RuntimeError("Config bytes differ: " + str(path))
                except (OSError, RuntimeError) as exc:
                    report["errors"].append("Config restore: " + str(exc))
            report["config_restored"] = not any(e.startswith("Config restore:") for e in report["errors"])
        report["success"] = report["success"] and not report["errors"]
        report["exit_code"] = proc.poll() if proc else None
        (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(str(out / "report.json"), flush=True)
    return report["success"]


if __name__ == "__main__":
    raise SystemExit(main())
