"""Capture real normal, teammate-incap and host-incap HUDs in an owned game.

Run after coherent client/server deployment, with all other L4D3 games closed:
    python porting/tests/probe_classic_incap_runtime.py
    python porting/tests/probe_classic_incap_runtime.py --guard-only

Default No Mercy map uses the four classic survivors. No NetProp mutations
or fake HUD states: damage uses the live player damage path; screenshots
are engine JPEGs. A successful run establishes state/capture evidence,
not automatic visual parity (inspect the resulting images).
"""
import argparse
import hashlib
import json
import re
import secrets
import shutil
import subprocess
import time

import probe_terror_gameplay as harness


STYLES = {"l4d1": 1, "l4d2": 2, "arcade": 3}


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only", action="store_true")
    parser.add_argument("--startup-timeout", type=int, default=120)
    parser.add_argument("--classic-only", action="store_true")
    parser.add_argument("--map", default="c8m1_apartment")
    parser.add_argument("--cast", choices=("l4d1", "l4d2"), default="l4d1", help="Expected actual survivor models")
    parser.add_argument("--teammate-model", help="Select the downed teammate by model basename (e.g. survivor_biker.mdl)")
    parser.add_argument("--resolution", nargs=2, type=int, metavar=("WIDTH", "HEIGHT"), default=(1280, 720))
    parser.add_argument("--styles", nargs="+", choices=tuple(STYLES), help="Limit the style matrix")
    parser.add_argument("--pistol", action="store_true", help="Capture pistol selection in each requested style")
    parser.add_argument("--weapon-only", action="store_true", help="Skip incapacitation; capture all five weapon slots")
    parser.add_argument("--equipment", action="store_true", help="Capture live selected throwable, medkit and pills in each style")
    parser.add_argument("--tga", action="store_true", help="Capture lossless engine TGA and convert to PNG")
    args = parser.parse_args()
    resolution = tuple(args.resolution)
    if not all(320 <= n <= 7680 for n in resolution):
        parser.error("Resolution out of range")
    styles = {"l4d1": 1} if args.classic_only else {name: STYLES[name] for name in (args.styles or STYLES)}
    root = harness.GAME.resolve()
    # This is deliberately unconditional, even for a separately staged runtime.
    try:
        harness.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        print("BLOCKED: " + str(error), flush=True)
        return 2
    if args.guard_only:
        print("PASS: no other L4D3 game; guard-only, no launch", flush=True)
        return 0

    from PIL import Image
    game = root / "left4dead3"
    tag = "classic_incap_" + secrets.token_hex(6)
    output = harness.OUT / tag
    output.mkdir(parents=True, exist_ok=False)
    # Restore only settings owned by this launch after the owned process exits.
    config_paths = [game / "cfg" / name for name in ("config.cfg", "video.txt", "video.cfg")]
    original_configs = {path: path.read_bytes() if path.exists() else None for path in config_paths}
    log = game / (tag + ".log")
    harness.LOG = log
    password = secrets.token_hex(24)
    ports, held = harness.reserve_ports()
    server, client, console = ports
    command = [str(root / "left4dead3.exe"), "-game", str(game),
               "-novid", "-windowed", "-noborder", "-w", str(resolution[0]), "-h", str(resolution[1]),
               "-console", "-condebug", "-port", str(server),
               "+clientport", str(client), "-netconport", str(console),
               "-netconpassword", password, "+con_logfile", log.name,
               "+developer", "1", "+sv_lan", "1", "+mp_gamemode", "coop",
               "+map", args.map]
    report = {"owned_pid": None, "console_log": str(log), "map": args.map, "cast": args.cast,
              "resolution": list(resolution), "client_sha256": hashlib.sha256((game / "bin/x64/client.dll").read_bytes()).hexdigest(),
              "captures": {}, "errors": [], "success": False}
    proc = conn = None
    original_style = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(text):
        harness.require_owned_listener(proc, console)
        conn.send(text)

    def expect(pattern, start, timeout=10):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned game exited: " + str(proc.returncode))
            match = re.search(pattern, harness.read_since(start), re.M)
            if match:
                return match
            time.sleep(.2)
        raise RuntimeError("Missing console evidence: " + pattern)

    def style_readback():
        mark = offset()
        send("ui_style_l4d")
        match = expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)', mark)
        return int(match[1])

    def player_state():
        # Each request has a unique marker and explicit completion boundary;
        # command echo cannot satisfy a numeric full-line record.
        nonce = "INCAP_" + secrets.token_hex(5)
        mark = offset()
        send('script ::incapProbe <- function(p) { if(p!=null && p.GetTeam()==2) printl("' +
             nonce + ' "+p.GetEntityIndex()+" "+p.GetSurvivorCharacter()+" "+p.GetHealth()+" "+p.IsDead()+" "+p.IsIncapacitated()+" "+p.IsHangingFromLedge()+" "+p.GetModelName()) }')
        send('script if(GetListenServerHost()!=null) printl("' + nonce +
             ' HOST "+GetListenServerHost().GetEntityIndex())')
        for first in range(1, 33, 8):
            indices = ",".join(str(i) for i in range(first, first + 8))
            send("script foreach(i in [" + indices + "]) incapProbe(PlayerInstanceFromIndex(i))")
        send('script printl("' + nonce + ' DONE")')
        expect(r'^' + nonce + r' DONE\s*$', mark)
        data = harness.read_since(mark)
        host = re.search(r'^' + nonce + r' HOST (\d+)\s*$', data, re.M)
        rows = re.findall(r'^' + nonce +
                          r' (\d+) (\d+) (-?\d+) (true|false) (true|false) (true|false) (\S+)\s*$',
                          data, re.M)
        players = {int(i): {"character": int(c), "health": int(h), "dead": d == "true",
                            "incap": a == "true", "ledge": l == "true", "model": m.lower()}
                   for i, c, h, d, a, l, m in rows}
        if not host or len(rows) != 4 or len(players) != 4 or int(host[1]) not in players:
            raise RuntimeError("Missing four distinct survivor slots or host: " + repr(rows))
        expected_cast = ({"survivor_namvet.mdl", "survivor_teenangst.mdl", "survivor_biker.mdl", "survivor_manager.mdl"}
                         if args.cast == "l4d1" else {"survivor_gambler.mdl", "survivor_producer.mdl", "survivor_coach.mdl", "survivor_mechanic.mdl"})
        if {p["model"].rsplit('/', 1)[-1] for p in players.values()} != expected_cast:
            raise RuntimeError("Expected four " + args.cast + " survivor models: " + repr(players))
        return int(host[1]), players

    def check_state(host, teammate, down):
        actual_host, players = player_state()
        if actual_host != host or teammate not in players:
            raise RuntimeError("Host or teammate identity changed")
        for idx, player in players.items():
            if player["dead"] or player["ledge"] or player["health"] <= 0:
                raise RuntimeError("Unexpected death, ledge or depleted health: " + repr(players))
            if player["incap"] != (idx in down):
                raise RuntimeError("Incapacitation state mismatch: " + repr(players))
        return {"host": host, "teammate": teammate, "players": players}

    def active_weapon():
        nonce = "WEAPON_" + secrets.token_hex(5)
        mark = offset()
        send('script if(GetListenServerHost().GetActiveWeapon()!=null) printl("' + nonce + ' "+GetListenServerHost().GetActiveWeapon().GetClassname())')
        return expect(r'^' + nonce + r' (weapon_\w+)\s*$', mark)[1]

    def select_weapon(slot, expected):
        send("slot" + str(slot))
        until = time.monotonic() + 10
        while time.monotonic() < until:
            if active_weapon() == expected:
                return
            time.sleep(.4)
        raise RuntimeError("Expected selected weapon " + expected)

    def capture(label, style, host, teammate, down, expected_weapon=None):
        send("ui_style_l4d " + str(style) + "; gameui_hide; hideconsole")
        time.sleep(2)
        if style_readback() != style:
            raise RuntimeError("HUD style did not apply: " + label)
        before = check_state(host, teammate, down)
        if expected_weapon:
            before["active_weapon"] = active_weapon()
            if before["active_weapon"] != expected_weapon:
                raise RuntimeError("Selected weapon mismatch before capture: " + label)
        name = tag + "_" + label
        send("hideconsole")
        time.sleep(.4)
        send("screenshot " + name if args.tga else "jpeg " + name + " 95")
        deadline = time.monotonic() + 12
        target = output / (label + (".png" if args.tga else ".jpg"))
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("Game exited during screenshot")
            hits = list((game / "screenshots").glob(name + ("*.tga" if args.tga else "*.jpg")))
            if len(hits) > 1:
                raise RuntimeError("Ambiguous screenshot: " + label)
            if hits:
                try:
                    with Image.open(hits[0]) as shot:
                        shot.load()
                        if shot.size != resolution:
                            raise RuntimeError("Unexpected screenshot size: " + repr(shot.size))
                        if args.tga:
                            shot.convert("RGB").save(target, "PNG")
                    if not args.tga:
                        shutil.copy2(hits[0], target)
                    break
                except OSError:
                    pass
            time.sleep(.2)
        else:
            raise RuntimeError("Missing complete engine screenshot: " + label)
        after = check_state(host, teammate, down)
        if expected_weapon:
            after["active_weapon"] = active_weapon()
            if after["active_weapon"] != expected_weapon:
                raise RuntimeError("Selected weapon mismatch after capture: " + label)
        if style_readback() != style:
            raise RuntimeError("Style changed during capture: " + label)
        report["captures"][label] = {
            "path": str(target), "sha256": hashlib.sha256(target.read_bytes()).hexdigest(),
            "style": style, "before": before, "after": after,
        }
        print("CAPTURE " + str(target), flush=True)

    def wait_state(host, teammate, down, timeout=20):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            try:
                return check_state(host, teammate, down)
            except RuntimeError:
                if proc.poll() is not None:
                    raise
                time.sleep(.4)
        raise RuntimeError("Expected live incap state did not settle: " + repr(down))

    try:
        with (output / "stdout.log").open("wb") as stdout:
            # Check again just before releasing reserved ports and launching.
            harness.require_exclusive_game_session(root)
            for sock in held:
                sock.close()
            proc = subprocess.Popen(command, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not harness.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError("Owned netconsole did not start")
            conn = harness.PersistentConsole(password, console, proc)
            expect(r"Initializing Director.s script", 0, args.startup_timeout)
            until = time.monotonic() + args.startup_timeout
            while time.monotonic() < until:
                try:
                    host, players = player_state()
                    break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                    time.sleep(1)
            else:
                raise RuntimeError("Expected survivor roster did not become ready")
            eligible = [i for i, player in players.items() if i != host and
                        (not args.teammate_model or player["model"].rsplit("/", 1)[-1] == args.teammate_model.lower())]
            if not eligible:
                raise RuntimeError("Requested teammate model is not present on a non-host survivor")
            teammate = min(eligible)
            report["initial_roster"] = players
            original_style = style_readback()
            report["original_style"] = original_style
            send("developer 0; sv_cheats 1; director_stop; sb_stop 1; sb_dont_shoot 1; sb_revive_friend_distance 0; sb_rescue_max_range 0; survivor_incap_decay_rate 0; gameui_hide; hideconsole")
            # Wait for the real campaign introduction to release the player.
            time.sleep(28 if args.map == "c8m1_apartment" else 5)
            send("give rifle; give pipe_bomb; give first_aid_kit; give pain_pills; slot1")
            time.sleep(2)
            wait_state(host, teammate, set())
            select_weapon(1, "weapon_rifle")
            for name, style in styles.items():
                capture(name + "_normal", style, host, teammate, set(), "weapon_rifle")
            if args.classic_only or args.pistol or args.weapon_only:
                select_weapon(2, "weapon_pistol")
                for name, style in styles.items():
                    capture(name + "_pistol", style, host, teammate, set(), "weapon_pistol")
            if args.equipment or args.weapon_only:
                for slot, label, weapon in ((3, "throwable", "weapon_pipe_bomb"), (4, "medkit", "weapon_first_aid_kit"), (5, "pills", "weapon_pain_pills")):
                    select_weapon(slot, weapon)
                    for name, style in styles.items():
                        capture(name + "_" + label, style, host, teammate, set(), weapon)
            if args.weapon_only:
                if len(report["captures"]) != len(styles) * 5: raise RuntimeError("Incomplete weapon matrix")
            else:
                select_weapon(1, "weapon_rifle")

                def incapacitate(index):
                    # Same live damage route used by the common round-loss probe.
                    send('script PlayerInstanceFromIndex(' + str(index) +
                         ').TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')

                incapacitate(teammate)
                wait_state(host, teammate, {teammate})
                for name, style in styles.items():
                    capture(name + "_teammate_incap", style, host, teammate, {teammate})
                incapacitate(host)
                wait_state(host, teammate, {host, teammate})
                for name, style in styles.items():
                    capture(name + "_host_and_teammate_incap", style, host, teammate, {host, teammate})
                if len(report["captures"]) != len(styles) * (3 + int(args.classic_only or args.pistol) + 3 * int(args.equipment)):
                    raise RuntimeError("Incomplete capture matrix")
            report["success"] = True
    except Exception as error:
        report["errors"].append(str(error))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    if original_style is not None:
                        send("ui_style_l4d " + str(original_style))
                        if style_readback() != original_style:
                            raise RuntimeError("Original HUD style did not restore")
                    report["restored_style"] = original_style
                except (OSError, RuntimeError) as error:
                    report["errors"].append("Cleanup: " + str(error))
                try:
                    send("quit")
                    proc.wait(timeout=10)
                except (OSError, RuntimeError, subprocess.TimeoutExpired):
                    pass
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
            for path, data in original_configs.items():
                try:
                    if data is not None:
                        if not path.exists() or path.read_bytes() != data:
                            path.write_bytes(data)
                    elif path.exists():
                        path.unlink()
                except OSError as error:
                    report["errors"].append("Config restoration: " + str(error))
            report["config_restored"] = all((path.read_bytes() if path.exists() else None) == data for path, data in original_configs.items())
        report["success"] = report["success"] and not report["errors"]
        report["exit_code"] = proc.poll() if proc else None
        (output / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(json.dumps({"success": report["success"], "errors": report["errors"],
                          "report": str(output / "report.json")}), flush=True)
    return 0 if report["success"] else 1


if __name__ == "__main__":
    raise SystemExit(run())
