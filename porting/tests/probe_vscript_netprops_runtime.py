"""Owned Coop runtime probe for NetProps and VScript callback/context semantics.

Run from any directory with Python:
    python porting/tests/probe_vscript_netprops_runtime.py
No launch occurs with --guard-only. No deployment or external process control.
The event is deliberately synthetic and tests script dispatch, not gameplay.
"""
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


def probe(root, timeout):
    common.require_exclusive_game_session(root)
    game = root / "left4dead3"
    tag = "vscript_netprops_" + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + ".log")
    old_log = common.LOG
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game / "cfg" / n for n in ("config.cfg", "video.txt", "video.cfg"))}
    password = secrets.token_hex(24)
    (server, client, console), held = common.reserve_ports()
    command = [str(root / "left4dead3.exe"), "-game", str(game), "-novid",
               "-windowed", "-w", "640", "-h", "480", "-console", "-condebug",
               "-port", str(server), "+clientport", str(client), "-netconport", str(console),
               "-netconpassword", password, "+con_logfile", log.name, "+sv_lan", "1",
               "+mp_gamemode", "coop", "+map", "c1m1_hotel"]
    report = dict(success=False, samples={}, checks={}, errors=[], event_synthetic=True)
    proc = conn = None
    common.LOG = log

    def send(cmd):
        if cmd.startswith("script ") and ";" in cmd:
            raise ValueError("Console splits semicolons")
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def query(label, expression, limit=8):
        nonce = "NP_" + secrets.token_hex(8)
        mark = log.stat().st_size if log.exists() else 0
        send('script printl("'+nonce+' "+('+expression+'))')
        until = time.monotonic() + limit
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError("Owned process exited")
            match = re.search(r'^'+nonce+r' ([^\r\n]*)$', common.read_since(mark), re.M)
            if not match:
                match = re.search(r'^'+nonce+r' ([^\r\n]*)\r$', common.read_since(mark), re.M)
            if match:
                value = match[1].strip()
                report["samples"][label] = value
                return value
            time.sleep(.1)
        raise RuntimeError("Missing script readback: "+label)

    def check(label, actual, expected):
        report["checks"][label] = actual == expected
        if actual != expected:
            report["errors"].append(f"{label}: got {actual!r}, expected {expected!r}")

    def boolean(label, expression, expected):
        actual = query(label, expression)
        check(label, actual in ("true", "1") if actual in ("true", "false", "1", "0") else actual, expected)

    try:
        for module in ("client", "server"):
            dll = game / "bin/x64" / (module + ".dll")
            report[module+"_sha256"] = hashlib.sha256(dll.read_bytes()).hexdigest()
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/"stdout.log").open("wb") as stdout:
            proc = subprocess.Popen(command, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report["owned_pid"] = proc.pid
            if not common.wait_for_owned_listener(proc, console, timeout):
                raise RuntimeError("Owned netconsole unavailable")
            conn = common.PersistentConsole(password, console, proc)
            until = time.monotonic() + timeout
            while time.monotonic() < until:
                try:
                    ready = query("session", 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                    if ready == "c1m1_hotel coop 2":
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.5)
            else:
                raise RuntimeError("Requested Coop survivor session did not initialize")
            send("sv_cheats 1")
            send("gameui_hide")
            send('script ::npHost <- GetListenServerHost()')
            send('script ::npRules <- Entities.FindByClassname(null,"terror_gamerules")')
            send('script ::npBranch <- SpawnEntityFromTable("logic_branch",{targetname="'+tag+'",InitialValue=0})')
            boolean("entity_handles", 'npHost!=null && npRules!=null && npBranch!=null', True)
            for label, ent, prop, expected in (
                    ("owner_type", "npHost", "m_hOwnerEntity", "integer"),
                    ("team_type", "npHost", "m_iTeamNum", "integer"),
                    ("roundtime_type", "npRules", "m_flTeamRoundTime", "array")):
                check(label, query(label, f'NetProps.GetPropType({ent},"{prop}")'), expected)
            check("roundtime_size", query("roundtime_size", 'NetProps.GetPropArraySize(npRules,"m_flTeamRoundTime")'), "2")
            check("team_sendtable", query("team_sendtable", 'NetProps.GetPropInt(npHost,"SendTable.m_iTeamNum")'), "2")
            boolean("team_read_matches", 'NetProps.GetPropInt(npHost,"m_iTeamNum")==npHost.GetTeam()', True)
            for index in (0, 1):
                label = f"roundtime_element_{index}"
                value = float(query(label, f'NetProps.GetPropFloatArray(npRules,"m_flTeamRoundTime",{index})'))
                check(label, math.isfinite(value) and value >= 0, True)
            boolean("branch_initial", 'NetProps.GetPropBool(npBranch,"DataMap.m_bInValue")', False)
            send('script NetProps.SetPropBool(npBranch,"DataMap.m_bInValue",true)')
            boolean("branch_written", 'NetProps.GetPropBool(npBranch,"DataMap.m_bInValue")', True)
            send('script NetProps.SetPropBool(npBranch,"DataMap.m_bInValue",false)')
            boolean("branch_restored", 'NetProps.GetPropBool(npBranch,"DataMap.m_bInValue")', False)
            send('script ::npCount <- 0')
            send('script ::npEvents <- { OnGameEvent_player_left_safe_area=function(p) { if("np_nonce" in p && p.np_nonce==913572) ::npCount += 1 } }')
            send('script __CollectGameEventCallbacks(npEvents)')
            check("callback_baseline", query("callback_baseline", "npCount"), "0")
            send('script FireGameEvent("player_left_safe_area",{np_nonce=913572})')
            check("callback_invoked", query("callback_invoked", "npCount"), "1")
            send('script npBranch.SetContext("np_permanent","probe_value",0)')
            send('script npBranch.SetContext("np_expiring","probe_value",0.25)')
            check("context_initial", query("context_initial", 'npBranch.GetContext("np_permanent")'), "probe_value")
            # Retail ELF server.so_ALL_decompiled.cpp:328110 FUN_0060d420
            # calls FUN_0060d3b0 (name) and FUN_0060d300 (value), but not
            # FUN_0060d360 (separate expiration check, line 328067).
            report["context_native_evidence"] = {
                "binary": "L4D2 Server/Binary/server.so",
                "decompile": "Server/Exports/server.so_ALL_decompiled.cpp",
                "lookup": "FUN_0060d420:328110",
                "name_lookup": "FUN_0060d3b0",
                "value_lookup": "FUN_0060d300",
                "separate_expiry_check": "FUN_0060d360:328067",
                "port_cleanup_path": "ResponseCriteria.GetValue -> ModifyOrAppendCriteria -> AppendContextToCriteria -> RemoveExpiredConcepts",
                "interpretation": "GetContext does not prune expired entries; positive duration is not permanent after explicit expiration cleanup."
            }
            before = float(query("clock_before", "Time()"))
            until = time.monotonic() + 12
            while time.monotonic() < until:
                if float(query("clock_after", "Time()")) >= before + 1.0:
                    break
                time.sleep(.15)
            else:
                raise RuntimeError("Simulation clock did not advance")
            check("context_permanent", query("context_permanent", 'npBranch.GetContext("np_permanent")'), "probe_value")
            check("context_timed_lookup_without_expiry_cleanup",
                  query("context_timed_lookup_without_expiry_cleanup",
                        'npBranch.GetContext("np_expiring")'), "probe_value")
            send('script ResponseCriteria.GetValue(npBranch,"np_expiring")')
            boolean("context_timed_after_criteria_cleanup",
                    'npBranch.GetContext("np_expiring")==null', True)
            check("context_permanent_after_criteria_cleanup",
                  query("context_permanent_after_criteria_cleanup",
                        'npBranch.GetContext("np_permanent")'), "probe_value")
            # Fresh table, compare actual inventory handles against the active
            # weapon rather than assuming a particular campaign loadout.
            send('script ::npInventory <- {}')
            send('script GetInvTable(npHost,npInventory)')
            boolean("inventory_active_weapon_exists", 'npHost.GetActiveWeapon()!=null', True)
            boolean("inventory_contains_active_weapon",
                    '("slot0" in npInventory && npInventory.slot0==npHost.GetActiveWeapon()) || ("slot1" in npInventory && npInventory.slot1==npHost.GetActiveWeapon()) || ("slot2" in npInventory && npInventory.slot2==npHost.GetActiveWeapon()) || ("slot3" in npInventory && npInventory.slot3==npHost.GetActiveWeapon()) || ("slot4" in npInventory && npInventory.slot4==npHost.GetActiveWeapon()) || ("slot5" in npInventory && npInventory.slot5==npHost.GetActiveWeapon())', True)
            send('script EntFireByHandle(npBranch,"Kill","",0,null,null)')
            report["success"] = all(report["checks"].values()) and not report["errors"]
    except Exception as exc:
        report["errors"].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            try:
                if conn:
                    send("quit")
                    proc.wait(timeout=10)
            except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
                report["errors"].append("Cleanup: "+str(exc))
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
                        raise RuntimeError("Config restore mismatch: "+str(path))
                report["config_restored"] = True
            except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
                report["errors"].append("Config restore: "+str(exc))
        common.LOG = old_log
        report["exit_code"] = proc.poll() if proc else None
        report["success"] = report["success"] and not report["errors"] and report.get("config_restored", False)
        (out/"report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(out/"report.json", flush=True)
    return report["success"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--guard-only", action="store_true")
    parser.add_argument("--startup-timeout", type=int, default=120)
    parser.add_argument("--game-root", type=Path, default=common.GAME,
                        help="An isolated existing game root with executable and own writable gameinfo")
    args = parser.parse_args()
    if args.startup_timeout <= 0:
        parser.error("Timeout must be positive")
    root = args.game_root.resolve()
    try:
        common.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        print("BLOCKED: "+str(exc))
        return 2
    if args.guard_only:
        print("PASS: guard only; no launch")
        return 0
    return 0 if probe(root, args.startup_timeout) else 1


if __name__ == "__main__":
    raise SystemExit(main())
