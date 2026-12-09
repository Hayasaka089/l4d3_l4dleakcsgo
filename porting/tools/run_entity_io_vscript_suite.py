"""Build-neutral, reversible real-game verification of L4D2 script/I/O changes.

Stages the freshly built client and server only in the preexisting isolated
porting runtime. Preserves and restores that runtime's DLLs byte for byte.
The playable ../game install is not modified.
"""
import argparse
import hashlib
import json
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
TESTS = ROOT / "porting/tests"
sys.path.insert(0, str(TESTS))
import probe_terror_gameplay as common


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probes", nargs="+", type=int, choices=tuple(range(22)),
                        default=tuple(range(22)), help="Run only the selected probe indices")
    parser.add_argument("--isolated-concurrent", action="store_true", help="Allow only supported probes in a separately owned porting runtime")
    args = parser.parse_args()
    if args.isolated_concurrent and not set(args.probes).issubset({19, 20}):
        parser.error("Concurrent isolation is supported only by probes 19 and 20")
    selected = tuple(dict.fromkeys(args.probes))
    game_root = ROOT / "porting/runtime_campaign_probe_20261129"
    gamedir = game_root / "left4dead3"
    tag = "entity_vscript_runtime_" + secrets.token_hex(5)
    out = ROOT / "porting/logs" / tag
    out.mkdir(parents=True, exist_ok=False)
    source = {
        kind: ROOT / "game" / kind / "build_terror/x64/Release" / (kind + ".dll")
        for kind in ("client", "server")
    }
    target = {
        kind: gamedir / "bin/x64" / (kind + ".dll") for kind in source
    }
    backup = {kind: out / "backup" / (kind + ".dll") for kind in source}
    report = {"runtime_root": str(game_root), "attempted": [],
              "tests": [], "restored": False, "errors": [], "sha256": {}}
    staged = []
    try:
        common.require_exclusive_game_session(game_root, args.isolated_concurrent)
        if not (game_root / "left4dead3.exe").is_file() or not (gamedir / "gameinfo.txt").is_file():
            raise RuntimeError("Isolated runtime executable or gameinfo missing")
        if not all(p.is_file() for p in (*source.values(), *target.values())):
            raise RuntimeError("Source or isolated runtime binaries missing")
        for kind in source:
            backup[kind].parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(target[kind], backup[kind])
            report["sha256"][kind] = {"before": digest(target[kind]),
                                     "compiled": digest(source[kind])}
        for kind in source:
            shutil.copy2(source[kind], target[kind])
            staged.append(kind)
            if digest(target[kind]) != report["sha256"][kind]["compiled"]:
                raise RuntimeError("Staging hash mismatch: " + kind)

        tests = [
            [sys.executable, "porting/tests/probe_terror_gameplay.py",
             "--game-root", str(game_root), "--modes", "coop",
             "--label", tag, "--input-io", "--netprop-io-contract",
             "--persistent-console", "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_vscript_netprops_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_entity_io_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_authored_intro_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_authored_versus_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_authored_game_event_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_authored_finale_event_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_authored_scavenge_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_netprops_boundaries_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "95"],
            [sys.executable, "porting/tests/probe_checkpoint_transition_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_mutation_lifecycle_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110", "--transition"],
            [sys.executable, "porting/tests/probe_scavenge_full_round_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_scavenge_pour_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_vscript_think_lifecycle_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_scavenge_pour_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110", "--wait-overtime"],
            [sys.executable, "porting/tests/probe_convars_setvalue_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_scavenge_spawn_pickup_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_scavenge_pour_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110",
             "--authored-pickup"],
            [sys.executable, "porting/tests/probe_scavenge_pour_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110",
             "--authored-pickup", "--wait-overtime"],
            [sys.executable, "porting/tests/probe_mutation_shutdown_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_scavenge_match_runtime.py",
             "--game-root", str(game_root), "--startup-timeout", "110"],
            [sys.executable, "porting/tests/probe_retail_scavenge_comparison.py",
             "--game-root", str(game_root), "--startup-timeout", "110", "--engine", "both"]
        ]
        for index in selected:
            command = tests[index] + (["--isolated-concurrent"] if args.isolated_concurrent else [])
            common.require_exclusive_game_session(game_root, args.isolated_concurrent)
            report["attempted"].append("probe_" + str(index))
            with (out / ("probe_" + str(index) + ".console.log")).open("w", encoding="utf-8") as logfile:
                status = subprocess.run(command, cwd=ROOT, stdout=logfile,
                                        stderr=subprocess.STDOUT, timeout=1100 if index==21 else 650 if index in (19, 20) else 300)
            report["tests"].append({"name": "probe_" + str(index),
                                    "exit_code": status.returncode})
            if status.returncode != 0:
                report["errors"].append("Runtime probe " + str(index)
                                        + " failed; review its console and JSON")
    except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
        report["errors"].append(str(exc))
    finally:
        try:
            common.require_exclusive_game_session(game_root, args.isolated_concurrent)
            for kind in staged:
                shutil.copy2(backup[kind], target[kind])
                if digest(target[kind]) != report["sha256"][kind]["before"]:
                    raise RuntimeError("Isolated runtime restoration differs: " + kind)
            report["restored"] = len(staged) == 2 and all(
                digest(target[kind]) == report["sha256"][kind]["before"]
                for kind in source)
        except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
            report["errors"].append("Restore: " + str(exc))
        report["success"] = (report["restored"] and len(report["tests"]) == len(selected)
                             and all(t["exit_code"] == 0 for t in report["tests"])
                             and not report["errors"])
        (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(out / "report.json", flush=True)
        print(json.dumps(report, ensure_ascii=True), flush=True)
    return 0 if report["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
