"""Owned L4D3 HUD mode capture matrix. No attachment to existing game sessions.
Run normally only after deployment and closing all other L4D3 processes.
--guard-only performs no launch. Screenshot checks establish capture evidence,
not visual parity; inspect report images for actual scoreboard/menu content.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as common

MODES = {"coop": "c1m2_streets", "versus": "c1m2_streets",
         "survival": "c1m4_atrium", "scavenge": "c1m4_atrium"}


def probe(root, mode, args):
    from PIL import Image, ImageChops, ImageStat
    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    mapname = MODES[mode]
    tag = "hud_modes_" + mode + "_" + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + ".log")
    common.LOG = log
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game / "cfg" / name for name in ("config.cfg", "video.txt", "video.cfg"))}
    password = secrets.token_hex(24)
    ports, held = common.reserve_ports()
    server, client, console = ports
    resolution = tuple(args.resolution)
    command = [str(root / "left4dead3.exe"), "-game", str(game), "-novid", "-windowed", "-noborder",
               "-w", str(resolution[0]), "-h", str(resolution[1]), "-console", "-condebug",
               "-port", str(server), "+clientport", str(client), "-netconport", str(console),
               "-netconpassword", password, "+con_logfile", log.name, "+sv_lan", "1",
               "+mp_gamemode", mode, "+map", mapname]
    report = dict(mode=mode, map=mapname, resolution=resolution, captures={}, errors=[], success=False)
    proc = conn = None
    original_style = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(cmd):
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def expect(pattern, start, timeout=10):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited: " + str(proc.returncode))
            match = re.search(pattern, common.read_since(start), re.M)
            if match:
                return match
            time.sleep(.2)
        raise RuntimeError("Missing readback: " + pattern)

    def state():
        mark = offset()
        nonce = "HUDMODE_" + secrets.token_hex(5)
        send('script if(GetListenServerHost()!=null) printl("' + nonce + ' "+Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetEntityIndex()+" "+GetListenServerHost().GetTeam())')
        m = expect(r"^" + nonce + r" (\S+) (\S+) (\d+) (\d+)\s*$", mark)
        actual = dict(map=m[1], mode=m[2], host=int(m[3]), team=int(m[4]))
        if actual["map"] != mapname or actual["mode"] != mode or actual["team"] not in (2, 3):
            raise RuntimeError("Unexpected live map/mode/host: " + repr(actual))
        return actual

    def style():
        mark = offset()
        send("ui_style_l4d")
        return int(expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)', mark)[1])

    def capture(label, wanted, baseline=None):
        before = state()
        if style() != wanted:
            raise RuntimeError("HUD style mismatch: " + label)
        send("hideconsole")
        time.sleep(.6)
        name = tag + "_" + label
        send("screenshot " + name)
        deadline = time.monotonic() + 12
        target = out / (label + ".png")
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("Process exited during capture")
            hits = list((game / "screenshots").glob(name + "*.tga"))
            if len(hits) > 1:
                raise RuntimeError("Ambiguous capture: " + label)
            if hits:
                try:
                    with Image.open(hits[0]) as im:
                        im.load()
                        if im.size != resolution:
                            raise RuntimeError("Wrong screenshot size: " + repr(im.size))
                        if max(ImageStat.Stat(im.convert("RGB").resize((64, 36))).stddev) < 4:
                            raise RuntimeError("Blank screenshot: " + label)
                        im.convert("RGB").save(target, "PNG")
                    with Image.open(target) as decoded:
                        decoded.load()
                        if decoded.format != "PNG" or decoded.size != resolution:
                            raise RuntimeError("Invalid converted PNG: " + label)
                    break
                except OSError:
                    pass
            time.sleep(.2)
        else:
            raise RuntimeError("Missing screenshot: " + label)
        after = state()
        if before != after or style() != wanted:
            raise RuntimeError("State changed during capture: " + label)
        entry = dict(path=str(target), sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
                     before=before, after=after, style=wanted, visual_verified=False)
        if baseline:
            with Image.open(baseline) as a, Image.open(target) as b:
                # Central region avoids the ordinary survivor HUD. This is
                # a change check, not a semantic assertion of menu visibility.
                w, h = resolution
                box = (w//4, h//5, 3*w//4, 4*h//5)
                delta = ImageChops.difference(a.convert("RGB").crop(box), b.convert("RGB").crop(box))
                entry["central_mean_difference"] = sum(ImageStat.Stat(delta).mean)/3
            if entry["central_mean_difference"] < .5:
                raise RuntimeError("No appreciable central screen change: " + label)
        report["captures"][label] = entry
        print("CAPTURE " + str(target), flush=True)
        return target

    try:
        with (out / "stdout.log").open("wb") as stdout:
            common.require_exclusive_game_session(root)
            for sock in held:
                sock.close()
            proc = subprocess.Popen(command, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not common.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError("Owned netconsole did not start")
            conn = common.PersistentConsole(password, console, proc)
            deadline = time.monotonic() + args.startup_timeout
            while time.monotonic() < deadline:
                try:
                    report["initial_state"] = state()
                    break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                    time.sleep(1)
            else:
                raise RuntimeError("Mode/host did not become ready")
            original_style = style()
            send("sv_cheats 1; director_stop; sb_stop 1; sb_dont_shoot 1; god 1; gameui_hide; hideconsole")
            time.sleep(5)
            # Capture the same live session under 1 -> 2 -> 1. TAB stays
            # open during the first transition, then is closed and reopened.
            send("ui_style_l4d 1")
            time.sleep(2)
            baseline = capture("style1_normal", 1)
            send("+showscores")
            time.sleep(1)
            capture("style1_tab", 1, baseline)
            send("ui_style_l4d 2")
            time.sleep(2)
            capture("style2_tab_hot", 2, baseline)
            send("-showscores; hidescores")
            time.sleep(1)
            baseline2 = capture("style2_normal", 2)
            send("+showscores")
            time.sleep(1)
            capture("style2_tab_reopened", 2, baseline2)
            send("ui_style_l4d 1")
            time.sleep(2)
            capture("style1_tab_hot_return", 1, baseline)
            send("-showscores; hidescores; gameui_hide")
            time.sleep(1)
            send("chooseteam")
            time.sleep(1)
            capture("style1_chooseteam", 1, baseline)
            send("ui_style_l4d 2")
            time.sleep(2)
            capture("style2_chooseteam_hot", 2, baseline2)
            send("chooseteam")
            time.sleep(1)
            capture("style2_chooseteam_reopened", 2, baseline2)
            report["success"] = True
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    send("-showscores; hidescores")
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
                    restored = path.read_bytes() if path.exists() else None
                    if restored != data:
                        raise RuntimeError("Restored config differs: " + str(path))
                except (OSError, RuntimeError) as exc:
                    report["errors"].append("Config restore: " + str(exc))
            report["config_restored"] = not any(e.startswith("Config restore:") for e in report["errors"])
        report["success"] = report["success"] and not report["errors"]
        report["exit_code"] = proc.poll() if proc else None
        (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(str(out / "report.json"), flush=True)
    return report["success"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only", action="store_true")
    parser.add_argument("--modes", nargs="+", choices=tuple(MODES), default=list(MODES))
    parser.add_argument("--resolution", nargs=2, type=int, default=(1280, 720))
    parser.add_argument("--startup-timeout", type=int, default=120)
    args = parser.parse_args()
    if not all(320 <= n <= 7680 for n in args.resolution):
        parser.error("Resolution out of range")
    root = common.GAME.resolve()
    try:
        common.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        print("BLOCKED: " + str(exc), flush=True)
        return 2
    if args.guard_only:
        print("PASS: exclusive-session guard; no launch", flush=True)
        return 0
    results = [probe(root, mode, args) for mode in dict.fromkeys(args.modes)]
    return 0 if all(results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
