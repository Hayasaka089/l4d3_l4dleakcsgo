"""Owned private Coop runtime probe for NetProps index and metadata boundaries. No launch with --guard-only; --game-root supports a separate existing runtime. No replication parity claim."""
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
    tag = "netprops_boundaries_" + secrets.token_hex(6)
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
    report = dict(success=False, samples={}, checks={}, errors=[], event_synthetic=False)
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
            send('script ::nbRules <- Entities.FindByClassname(null,"terror_gamerules")')
            send('script ::nbBranch <- SpawnEntityFromTable("logic_branch",{targetname="'+tag+'",InitialValue=1})')
            boolean("entity_handles", "nbRules!=null && nbBranch!=null", True)
            path = "SendTable.terror_gamerules_data.m_flTeamRoundTime"
            short = "m_flTeamRoundTime"
            report["contract"] = {
                "array": path, "valid_indices": [0, 1],
                "invalid_indices": [-1, 2, 2147483647],
                "float_failure": -1.0, "missing_size": -1,
                "metadata_source": "TerrorGameRules.cpp SendPropArray and TerrorGameRules.h CNetworkArray(float,m_flTeamRoundTime,2)",
                "scope": "server VM readbacks; no client replication claim"
            }
            check("nested_array_size", query("nested_array_size", f'NetProps.GetPropArraySize(nbRules,"{path}")'), "2")
            check("nested_array_type", query("nested_array_type", f'NetProps.GetPropType(nbRules,"{path}")'), "array")
            for index in (0, 1):
                boolean(f"qualified_matches_{index}",
                        f'NetProps.GetPropFloatArray(nbRules,"{path}",{index})==NetProps.GetPropFloatArray(nbRules,"{short}",{index})', True)
                send(f'script ::nbInfo <- {{}}')
                boolean(f"metadata_valid_{index}", f'NetProps.GetPropInfo(nbRules,"{path}",{index},nbInfo)', True)
                boolean(f"metadata_sendprop_{index}", "nbInfo.is_sendprop", True)
                check(f"metadata_count_{index}", query(f"metadata_count_{index}", "nbInfo.array_props"), "2")
                check(f"metadata_elements_{index}", query(f"metadata_elements_{index}", "nbInfo.elements"), "2")
                report["samples"][f"offset_{index}"] = query(f"offset_{index}", "nbInfo.offset")
            check("float_stride", int(report["samples"]["offset_1"])-int(report["samples"]["offset_0"]), 4)
            for label, prop in (("short", short), ("qualified", path)):
                for index in (-1, 2, 2147483647):
                    key = f"{label}_{index}"
                    check("read_"+key, float(query("read_"+key, f'NetProps.GetPropFloatArray(nbRules,"{prop}",{index})')), -1.0)
                    send('script ::nbBadInfo <- {sentinel=731}')
                    boolean("metadata_reject_"+key, f'NetProps.GetPropInfo(nbRules,"{prop}",{index},nbBadInfo)', False)
                    boolean("metadata_untouched_"+key, 'nbBadInfo.len()==1 && nbBadInfo.sentinel==731', True)
            for label, ent, prop in (("missing", "nbRules", "__nb_no_such_property"), ("null_entity", "null", short), ("empty_name", "nbRules", "")):
                boolean("has_"+label, f'NetProps.HasProp({ent},"{prop}")', False)
                check("size_"+label, query("size_"+label, f'NetProps.GetPropArraySize({ent},"{prop}")'), "-1")
                boolean("type_null_"+label, f'NetProps.GetPropType({ent},"{prop}")==null', True)
                check("float_"+label, float(query("float_"+label, f'NetProps.GetPropFloatArray({ent},"{prop}",0)')), -1.0)
            # Negative/out-of-range writes only on disposable scalar storage.
            # The live gamerules array is never written by this test.
            scalar = "DataMap.m_bInValue"
            boolean("scalar_baseline", f'NetProps.GetPropBool(nbBranch,"{scalar}")', True)
            for index in (-1, 1, 2147483647):
                send(f'script NetProps.SetPropBoolArray(nbBranch,"{scalar}",false,{index})')
                boolean(f"scalar_unchanged_{index}", f'NetProps.GetPropBool(nbBranch,"{scalar}")', True)
                boolean(f"scalar_reject_{index}", f'NetProps.GetPropBoolArray(nbBranch,"{scalar}",{index})', False)
            send('script EntFireByHandle(nbBranch,"Kill","",0,null,null)')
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
