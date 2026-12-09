"""Inventory decompiler-visible Director script getter calls, not behavioral equivalence."""
import json
import re
from pathlib import Path
import argparse

ROOT = Path(__file__).resolve().parents[2]
GETTERS = {"0087a5c0": ("int", 1), "00878c20": ("float", 1),
           "0087d8a0": ("string", 1), "0087d710": ("vector", 2)}
MARKER = re.compile(r"//===== FUN_([0-9a-fA-F]{8}) @")
CALL = re.compile(r"\bFUN_(" + "|".join(GETTERS) + r")\s*\(")

# For this native export the decompiler lost stack arguments at ten sites.
# Recovered by matching the saved argument slots and ELF string addresses.
RECOVERED = {'008b8620': [('0087a5c0', 'dynamic', '%c_CustomFinale%1d', '0xce5f0a; format buffer param_1+2'), ('0087a5c0', 'literal', 'ScriptedStageValue', '0xce5c50; default 1'), ('0087a5c0', 'literal', 'ScriptedStageType', '0xce5c63; default 9'), ('0087a5c0', 'literal', 'SpawnSetRule', '0xce5f1d; default 0'), ('0087d710', 'literal', 'SpawnSetPosition', 'named string; vector output local_ac'), ('00878c20', 'literal', 'SpawnSetRadius', '0xce5f3b; default 1000.0')], '00a5ab70': [('0087a5c0', 'literal', 'PreferredMobDirection', 'ELF immediate at 0xa4ac18; default -1'), ('0087d710', 'literal', 'PreferredMobPosition', 'named stack argument; vector output local_18'), ('00878c20', 'literal', 'PreferredMobPositionRange', '0xd29dff; previous range fallback')], '00a5eaf0': [('0087a5c0', 'literal', 'PreferredSpecialDirection', 'named stack argument; default -1')]}


def arguments(source, start):
    depth, quote, escaped = 1, None, False
    begin, values = start, []
    for i in range(start, len(source)):
        c = source[i]
        if quote:
            if escaped:
                escaped = False
            elif c == chr(92):
                escaped = True
            elif c == quote:
                quote = None
        elif c in (chr(34), chr(39)):
            quote = c
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                values.append(source[begin:i].strip())
                return values
        elif c == "," and depth == 1:
            values.append(source[begin:i].strip())
            begin = i + 1
    return values


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("native", type=Path, nargs="?", default=Path("C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp"))
    parser.add_argument("--out", type=Path, default=ROOT / "porting/logs/native_director_script_calls_final.json")
    args = parser.parse_args()
    native = args.native.read_text(encoding="latin1")
    marks = list(MARKER.finditer(native))
    source = "\n".join(p.read_text(encoding="latin1") for folder in ("game/server/terror", "game/shared/terror") for p in (ROOT / folder).rglob("*.cpp"))
    rows = []
    for i, mark in enumerate(marks):
        owner = mark[1].lower()
        body = native[mark.end():marks[i+1].start() if i+1 < len(marks) else len(native)]
        for call in CALL.finditer(body):
            getter = call[1]
            if owner == getter and call.start() < body.find("{"):
                continue
            typ, index = GETTERS[getter]
            argv = arguments(body, call.end())
            key = argv[index] if len(argv) > index else ""
            literal = re.fullmatch(r'"([^"\\]+)"', key)
            row = dict(owner=owner, getter=getter, type=typ, key=literal[1] if literal else key,
                       kind="literal" if literal else "dynamic" if key else "unresolved", args=argv)
            if literal:
                row["literal_in_port"] = bool(re.search(r'GetScriptValue\s*\(\s*"' + re.escape(literal[1]) + '"', source))
            rows.append(row)
    literals = {r["key"] for r in rows if r["kind"] == "literal"}
    missing = sorted({r["key"] for r in rows if r.get("literal_in_port") is False})
    report = dict(calls=len(rows), literal_calls=sum(r["kind"]=="literal" for r in rows),
                  distinct_literal_keys=len(literals), missing_literal_keys=missing,
                  dynamic_calls=sum(r["kind"]=="dynamic" for r in rows),
                  unresolved_calls=sum(r["kind"]=="unresolved" for r in rows), rows=rows,
                  caveat="Textual inventory only; getter presence does not prove native consumer equivalence.")
    # Consume the recovery records only when the owner/getter sequence matches.
    recovered = {owner: list(records) for owner, records in RECOVERED.items()}
    for row in rows:
        if row["kind"] != "unresolved" or not recovered.get(row["owner"]):
            continue
        getter, kind, key, evidence = recovered[row["owner"]][0]
        if getter != row["getter"]:
            continue
        recovered[row["owner"]].pop(0)
        row.update(recovered_kind=kind, recovered_key=key, recovery_evidence=evidence)
        if kind == "literal":
            row["literal_in_port"] = bool(re.search(r'GetScriptValue\s*\(\s*"' + re.escape(key) + '"', source))
    effective_kind = lambda row: row.get("recovered_kind", row["kind"])
    report.update(recovered_calls=sum("recovered_kind" in r for r in rows),
                  unresolved_after_recovery=sum(effective_kind(r)=="unresolved" for r in rows),
                  distinct_literal_keys_after_recovery=len({r.get("recovered_key",r["key"]) for r in rows if effective_kind(r)=="literal"}),
                  literal_calls_after_recovery=sum(effective_kind(r)=="literal" for r in rows),
                  dynamic_calls_after_recovery=sum(effective_kind(r)=="dynamic" for r in rows),
                  missing_literal_keys_after_recovery=sorted({r.get("recovered_key",r["key"]) for r in rows if r.get("literal_in_port") is False}))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, indent=2)+"\n", encoding="utf8")
    print(json.dumps({k:v for k,v in report.items() if k != "rows"}, indent=2))


if __name__ == "__main__":
    main()
