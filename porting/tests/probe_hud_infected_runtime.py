"""State-verified infected HUD capture matrix using owned Versus sessions.

After coherent game deployment, with other game instances closed:
    python porting/tests/probe_hud_infected_runtime.py --guard-only
    python porting/tests/probe_hud_infected_runtime.py
    python porting/tests/probe_hud_infected_runtime.py --resolution 1280 720 --resolution 1024 768

Each style/resolution gets a fresh owned process so a short death countdown
cannot expire while switching styles. The default matrix is 1280x720 and
1920x1080, styles 1 and 2. No NetProp writes, forced ghost flags or fake HUD
events: use Versus team entry, actual attack input, and the real kill command.
Screenshots are engine TGA files decoded to lossless PNG (no JPEG path).
For the death capture only, raise the actual ghost-delay cvars so the
native six-second death animation does not consume the entire reservation.
Success verifies state/capture evidence, not pixel-level visual parity.
"""
import argparse
import hashlib
import json
import math
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as harness


STYLES = {"l4d1": 1, "l4d2": 2}
STATES = ("ghost", "materialized", "death_countdown", "respawn_ghost")
FLOAT = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def matches_state(sample, phase):
    if sample["team"] != 3:
        return False
    alive = not sample["dead"] and sample["health"] > 0
    if phase in ("ghost", "respawn_ghost"):
        return alive and sample["ghost"] and sample["deadline"] < 0
    if phase == "materialized":
        return alive and not sample["ghost"] and sample["deadline"] < 0
    if phase == "death_countdown":
        return (sample["dead"] and not sample["ghost"] and
                sample["health"] <= 0 and sample["player_state"] == 6 and
                sample["deadline"] > sample["time"] and
                sample["resource_deadline"] > sample["time"] and
                abs(sample["resource_deadline"] - sample["deadline"]) < .05)
    raise ValueError(phase)


def probe(root, output, map_name, style_name, resolution, startup_timeout, state_timeout, death_delay):
    from PIL import Image

    game = root / "left4dead3"
    style = STYLES[style_name]
    output.mkdir(parents=True, exist_ok=False)
    tag = "infectedhud_" + secrets.token_hex(8)
    log = game / (tag + ".log")
    old_log = harness.LOG
    config_paths = [game / "cfg" / name for name in ("config.cfg", "video.txt", "video.cfg")]
    originals = {path: path.read_bytes() if path.exists() else None for path in config_paths}
    report = {"map": map_name, "style": style, "resolution": list(resolution),
              "owned_pid": None, "console_log": str(log), "captures": {},
              "samples": [], "errors": [], "success": False}
    proc = conn = None
    held = []
    original_style = None
    original_delays = {}
    identity = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(command):
        if command.startswith("script ") and ";" in command:
            raise ValueError("VScript must not contain console command separators")
        harness.require_owned_listener(proc, console)
        conn.send(command)

    def expect(pattern, start, timeout=8):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError(f"Owned game exited: {proc.returncode}")
            match = re.search(pattern, harness.read_since(start), re.M)
            if match:
                return match
            time.sleep(.1)
        raise RuntimeError("Missing console evidence: " + pattern)

    def style_readback():
        mark = offset()
        send("ui_style_l4d")
        return int(expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)', mark)[1])

    def delay_readback(name):
        mark = offset()
        send(name)
        value = float(expect(r'^\s*"' + re.escape(name) + rf'"\s*=\s*"?({FLOAT})"?(?=\s|$)', mark)[1])
        if not math.isfinite(value):
            raise RuntimeError("Nonfinite cvar: " + name)
        return value

    def sample(label):
        # Atomic read-only query with a unique anchored record; echoed command
        # text cannot satisfy the full numeric record. All time values come
        # from the server clock, not the Python wall clock.
        nonce = "INFHUD_" + secrets.token_hex(6)
        mark = offset()
        send('script ::ihHost <- GetListenServerHost()')
        send('script ::ihResource <- Entities.FindByClassname(null,"terror_player_manager")')
        # Define short read-only expressions separately to avoid Source's
        # CCommand argument buffer limit. All three execute in the final
        # single print, preserving one atomic server-frame readback.
        send('script ::ihA <- function(){return Time()+" "+ihHost.GetEntityIndex()+" "+ihHost.GetTeam()+" "+ihHost.GetHealth()+" "+ihHost.IsGhost()+" "+ihHost.IsDead()+" "+ihHost.GetZombieType()}')
        send('script ::ihB <- function(){return NetProps.GetPropFloat(ihHost,"m_flBecomeGhostAt")+" "+NetProps.GetPropInt(ihHost,"m_iObserverMode")+" "+NetProps.GetPropInt(ihHost,"m_ghostSpawnState")}')
        send('script ::ihC <- function(){return NetProps.GetPropInt(ihHost,"m_ghostSpawnClockCurrentDelay")+" "+NetProps.GetPropInt(ihHost,"m_ghostSpawnClockMaxDelay")+" "+NetProps.GetPropInt(ihHost,"m_iPlayerState")+" "+NetProps.GetPropFloatArray(ihResource,"m_flBecomeGhostAt",ihHost.GetEntityIndex())}')
        send('script if(ihHost!=null && ihResource!=null) printl("' + nonce + ' "+ihA()+" "+ihB()+" "+ihC())')
        m = expect(r'^' + nonce + rf' ({FLOAT}) (\d+) (\d+) (-?\d+) (true|false) (true|false) (-?\d+) ({FLOAT}) (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) ({FLOAT})\s*$', mark)
        row = {"label": label, "time": float(m[1]), "entity": int(m[2]), "team": int(m[3]),
               "health": int(m[4]), "ghost": m[5] == "true", "dead": m[6] == "true",
               "class": int(m[7]), "deadline": float(m[8]), "observer": int(m[9]),
               "spawn_state": int(m[10]), "spawn_clock": int(m[11]),
               "spawn_max": int(m[12]), "player_state": int(m[13]),
               "resource_deadline": float(m[14])}
        if not all(math.isfinite(row[k]) for k in ("time", "deadline", "resource_deadline")):
            raise RuntimeError("Nonfinite server clock: " + repr(row))
        if identity is not None and row["entity"] != identity:
            raise RuntimeError("Listen host identity changed: " + repr(row))
        report["samples"].append(row)
        return row

    def wait_state(phase, timeout=state_timeout):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            row = sample("wait_" + phase)
            if matches_state(row, phase):
                return row
            time.sleep(.25)
        raise RuntimeError("Real state not observed: " + phase)

    def capture(phase):
        if style_readback() != style:
            raise RuntimeError("Wrong HUD style before " + phase)
        before = sample(phase + "_before")
        if not matches_state(before, phase):
            raise RuntimeError("Unexpected pre-capture state: " + repr(before))
        name = tag + "_" + phase
        send("screenshot " + name)
        target = output / (phase + ".png")
        until = time.monotonic() + 10
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned game exited during screenshot")
            hits = list((game / "screenshots").glob(name + "*.tga"))
            if len(hits) > 1:
                raise RuntimeError("Ambiguous screenshot: " + phase)
            if hits:
                try:
                    with Image.open(hits[0]) as shot:
                        shot.load()
                        if shot.size != resolution:
                            raise RuntimeError(f"Incorrect screenshot size: {shot.size}, expected {resolution}")
                        if shot.format != "TGA":
                            raise RuntimeError("Engine screenshot is not TGA")
                        pixels = shot.convert("RGB")
                        pixel_sha256 = hashlib.sha256(pixels.tobytes()).hexdigest()
                        pixels.save(target, "PNG")
                    tga_sha256 = digest(hits[0])
                    with Image.open(target) as decoded:
                        decoded.load()
                        if decoded.format != "PNG" or decoded.size != resolution or hashlib.sha256(decoded.convert("RGB").tobytes()).hexdigest() != pixel_sha256:
                            raise RuntimeError("Lossless PNG verification failed")
                    break
                except OSError:
                    pass  # Engine may still be writing the TGA.
            time.sleep(.1)
        else:
            raise RuntimeError("No complete engine screenshot: " + phase)
        after = sample(phase + "_after")
        if (not matches_state(after, phase) or after["entity"] != before["entity"]
                or after["class"] != before["class"] or after["time"] < before["time"]):
            raise RuntimeError("State changed during screenshot: " + repr((before, after)))
        if phase == "death_countdown" and abs(after["deadline"] - before["deadline"]) > .05:
            raise RuntimeError("Respawn deadline changed during screenshot")
        if style_readback() != style:
            raise RuntimeError("HUD style changed during screenshot")
        report["captures"][phase] = {"path": str(target), "sha256": digest(target),
                                      "tga_sha256": tga_sha256, "pixel_sha256": pixel_sha256,
                                      "decoded_resolution": list(resolution),
                                      "before": before, "after": after}
        print("CAPTURE " + str(target), flush=True)

    def materialize():
        # Same natural input route as probe_terror_gameplay --exercise-ghost.
        # The first short walk is the common probe's movement exercise. If a
        # location is illegal, bounded real-input retries are allowed; no
        # teleport or writes to admission/timer/ghost properties.
        until = time.monotonic() + state_timeout
        attempt = 0
        while time.monotonic() < until:
            row = sample("materialize_attempt_" + str(attempt))
            if matches_state(row, "materialized"):
                return
            if not matches_state(row, "ghost"):
                raise RuntimeError("Lost real ghost before materialization: " + repr(row))
            # OnPreThinkGhostState requires all admission bits clear, a
            # positive maximum and zero cached delay. The ready location
            # should never be abandoned by an unconditional movement loop.
            if row["spawn_state"] == 0 and row["spawn_clock"] == 0 and row["spawn_max"] > 0:
                button, duration = "attack", .3
            elif row["spawn_state"] & 2:
                # ForceStart unlocks/opens actual checkpoint doors over
                # repeated calls; it does not directly change ghost flags.
                send("director_force_versus_start")
                time.sleep(1)
                attempt += 1
                continue
            elif row["spawn_state"] & 0x780:
                # Real ghost use relocates via the server's own placement
                # search. Alternate with movement if a chosen site is bad.
                button = "use" if attempt % 3 == 0 else ("forward", "moveleft", "moveright")[attempt % 3]
                duration = .3 if button == "use" else .8
            else:
                # Arming, Director pause or other restriction: wait rather
                # than consume attack input or fabricate readiness.
                time.sleep(.5)
                attempt += 1
                continue
            send("+" + button)
            try:
                time.sleep(duration)
            finally:
                send("-" + button)
            attempt += 1
            time.sleep(.2)
        raise RuntimeError("Spawn eligibility not satisfied by actual movement/attack; no materialized capture claimed")

    try:
        harness.require_exclusive_game_session(root)
        report["client_sha256"] = digest(game / "bin/x64/client.dll")
        report["server_sha256"] = digest(game / "bin/x64/server.dll")
        harness.LOG = log
        ports, held = harness.reserve_ports()
        server, client, console = ports
        password = secrets.token_hex(24)
        command = [str(root / "left4dead3.exe"), "-game", str(game), "-novid", "-windowed",
                   "-noborder", "-w", str(resolution[0]), "-h", str(resolution[1]), "-console",
                   "-condebug", "-port", str(server), "+clientport", str(client),
                   "-netconport", str(console), "-netconpassword", password,
                   "+con_logfile", log.name, "+sv_lan", "1", "+mp_gamemode", "versus", "+map", map_name]
        with (output / "stdout.log").open("wb") as stdout:
            harness.require_exclusive_game_session(root)
            for sock in held:
                sock.close()
            proc = subprocess.Popen(command, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not harness.wait_for_owned_listener(proc, console, startup_timeout):
                raise RuntimeError("Owned netconsole unavailable")
            conn = harness.PersistentConsole(password, console, proc)
            expect(r"Initializing Director.s script", 0, startup_timeout)
            send("sv_cheats 1; sb_all_bot_game 1; gameui_hide; hideconsole")
            mark = offset()
            nonce = "INFHUD_MODE_" + secrets.token_hex(6)
            send('script printl("' + nonce + ' "+Director.GetGameMode()+" "+Director.GetGameModeBase())')
            expect(r'^' + nonce + r' versus versus\s*$', mark)
            until = time.monotonic() + startup_timeout
            while time.monotonic() < until:
                try:
                    host = sample("host_ready")
                    if host["team"] in (2, 3):
                        identity = host["entity"]
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.5)
            else:
                raise RuntimeError("Listen host did not enter a playable team")
            original_style = style_readback()
            send(f"ui_style_l4d {style}; gameui_hide; hideconsole")
            time.sleep(1.5)
            if style_readback() != style:
                raise RuntimeError("Requested style did not apply")
            send("director_force_versus_start; cmd jointeam 3")
            wait_state("ghost")
            capture("ghost")
            materialize()
            capture("materialized")
            # Native 0x64a3b0 waits six seconds before state 5, then 0x64a520
            # enters observer state 6. Population scaling at 0x9b6c9c can
            # reserve a slot earlier than that in a one-human Versus game.
            # The actual player-controlled path uses these two cvars as
            # script-option fallbacks (not versus_special_respawn_interval).
            # Adjust only in our isolated test session, before the real kill.
            report["death_delay_cvars"] = {}
            for name in ("z_ghost_delay_min", "z_ghost_delay_max"):
                original_delays[name] = delay_readback(name)
            for name in original_delays:
                send(f"{name} {death_delay:g}")
                actual = delay_readback(name)
                report["death_delay_cvars"][name] = {"original": original_delays[name], "applied": actual}
                if abs(actual - death_delay) > .01:
                    raise RuntimeError("Ghost-delay cvar did not apply: " + name)
            send("cmd kill")
            # Reject a too-short effective reservation promptly instead of
            # waiting for a second death that the probe never caused. A map
            # or mutation may override the cvar through Director options.
            until = time.monotonic() + state_timeout
            initial_death = None
            while time.monotonic() < until:
                row = sample("wait_death_countdown")
                if not row["ghost"] and row["health"] <= 0 and row["deadline"] > row["time"] and initial_death is None:
                    initial_death = row
                    report["initial_death_reservation"] = row
                    if row["player_state"] == 4 and row["deadline"] - row["time"] < 6:
                        raise RuntimeError("Effective reservation too short for native deathcam; Director override/population scaling may apply: " + repr(row))
                if matches_state(row, "death_countdown"):
                    death = row
                    break
                if initial_death is not None and row["ghost"]:
                    raise RuntimeError("Real respawn occurred before observer countdown")
                time.sleep(.25)
            else:
                raise RuntimeError("Real observer countdown not observed")
            capture("death_countdown")
            respawn = wait_state("respawn_ghost", max(state_timeout, death["deadline"] - death["time"] + 15))
            if respawn["time"] + .05 < death["deadline"]:
                raise RuntimeError("Ghost re-entry preceded observed death deadline")
            capture("respawn_ghost")
            if set(report["captures"]) != set(STATES):
                raise RuntimeError("Incomplete state capture matrix")
            report["success"] = True
    except Exception as error:
        report["errors"].append(str(error))
    finally:
        for sock in held:
            sock.close()
        if proc is not None and proc.poll() is None:
            if conn is not None:
                try:
                    send("-attack; -use; -forward; -moveleft; -moveright")
                    for name, value in original_delays.items():
                        send(f"{name} {value:g}")
                        if abs(delay_readback(name) - value) > .01:
                            raise RuntimeError("Original ghost-delay cvar did not restore: " + name)
                    if original_style is not None:
                        send(f"ui_style_l4d {original_style}")
                        if style_readback() != original_style:
                            raise RuntimeError("Original HUD style did not restore")
                    send("quit")
                    proc.wait(timeout=10)
                except (RuntimeError, OSError, subprocess.SubprocessError) as error:
                    report["errors"].append("Graceful cleanup: " + str(error))
            if proc.poll() is None:
                proc.terminate()  # Only the Popen handle owned by this probe.
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn is not None:
            conn.close()
        if proc is not None and proc.poll() is not None:
            try:
                harness.require_exclusive_game_session(root)
                for path, data in originals.items():
                    if data is None:
                        if path.exists():
                            path.unlink()
                    elif not path.exists() or path.read_bytes() != data:
                        path.write_bytes(data)
                report["config_restored"] = all((p.read_bytes() if p.exists() else None) == v for p, v in originals.items())
                if not report["config_restored"]:
                    raise RuntimeError("Config restoration mismatch")
            except (RuntimeError, OSError, subprocess.SubprocessError) as error:
                report["errors"].append("Config cleanup: " + str(error))
        harness.LOG = old_log
        report["success"] = report["success"] and not report["errors"]
        report["exit_code"] = proc.poll() if proc else None
        (output / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only", action="store_true", help="Check exclusivity, do not start a game or create output")
    parser.add_argument("--map", default="c1m1_hotel")
    parser.add_argument("--resolution", nargs=2, type=int, action="append", metavar=("WIDTH", "HEIGHT"))
    parser.add_argument("--styles", nargs="+", choices=tuple(STYLES), default=list(STYLES))
    parser.add_argument("--startup-timeout", type=int, default=120)
    parser.add_argument("--state-timeout", type=int, default=60)
    parser.add_argument("--death-delay", type=float, default=120.0,
                        help="Actual ghost-delay min/max override for the death phase of the owned session (default: 120)")
    args = parser.parse_args()
    resolutions = list(dict.fromkeys(tuple(r) for r in (args.resolution or [(1280, 720), (1920, 1080)])))
    styles = list(dict.fromkeys(args.styles))
    if not re.fullmatch(r"[a-zA-Z0-9_]+", args.map):
        parser.error("Invalid map name")
    if not all(320 <= n <= 7680 for r in resolutions for n in r):
        parser.error("Resolution out of range")
    if args.startup_timeout <= 0 or args.state_timeout <= 0:
        parser.error("Timeouts must be positive")
    if not math.isfinite(args.death_delay) or not 12 <= args.death_delay <= 300:
        parser.error("Death delay must be finite and between 12 and 300")
    root = harness.GAME.resolve()
    try:
        harness.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        print("BLOCKED: " + str(error), flush=True)
        return 2
    if args.guard_only:
        print("PASS: no other L4D3 game; guard-only, no launch", flush=True)
        return 0
    output = harness.OUT / ("hud_infected_" + secrets.token_hex(6))
    output.mkdir(parents=True, exist_ok=False)
    matrix = {}
    for resolution in resolutions:
        for style in styles:
            key = f"{style}_{resolution[0]}x{resolution[1]}"
            matrix[key] = probe(root, output / key, args.map, style, resolution,
                                args.startup_timeout, args.state_timeout, args.death_delay)
    success = all(row["success"] for row in matrix.values())
    summary = {"success": success, "cases": matrix}
    (output / "report.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(json.dumps({"success": success, "report": str(output / "report.json")}), flush=True)
    return 0 if success else 1


if __name__ == "__main__":
    raise SystemExit(main())
