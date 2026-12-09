"""Site-level correspondence ledger; not a claim of behavioral parity.

The export omits instructions and sometimes assigns the wrong function
boundary. Retain ambiguous matches instead of fabricating a 1:1 alignment.
"""
from collections import defaultdict, Counter
from pathlib import Path
import json
import mmap
import struct
import re

ROOT = Path(__file__).resolve().parents[2]
LOG = ROOT / "porting/logs"
machine = json.loads((LOG/"native_director_getter_machine_calls.json").read_text())
textual = json.loads((LOG/"native_director_script_calls_final.json").read_text())

with open("C:/ReverseEngineering/L4D2/Server/Binary/server.so","rb") as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as d:
    ph = struct.unpack_from("<I",d,28)[0]
    stride,n = struct.unpack_from("<HH",d,42)
    seg = [struct.unpack_from("<8I",d,ph+i*stride) for i in range(n)]
    def off(a):
        return next(o+a-v for t,o,v,p,s,m,g,l in seg if t==1 and v<=a<v+s)
    def string(a):
        p=off(a)
        return d[p:d.find(b"\0",p)].decode("ascii")
    def table(a):
        return [string(v) for v in struct.unpack_from("<6I",d,off(a))]
    dynamic = {
        "0086aacf":(table(0xcd1e54),"indexed class limit table at 0x86aabe"),
        "0086ab01":(table(0xcd1e3c),"indexed class quota table at 0x86aae8"),
        "008a8894":([string(0xcd5f4a)],"format 0x8a885b"),
        "008a8941":([string(0xcd5f0a)],"current prefix and index"),
        "008a89a6":([string(0xcd5f76)],"format 0x8a896d, integer branch"),
        "008a89ef":([string(0xcd5f0a)],"format 0x8a89cb, retained prefix check"),
        "008a8a56":([string(0xcd5f76)],"same buffer, string branch"),
        "008a8ad5":([string(0xcd5f5b)],"format 0x8a8aa9"),
        "008a917d":([string(0xcd5f76)],"script-start value buffer from 0x8a8fb0"),
        "008a94d1":([string(0xcd6014)],"music format before 0x8a94a6"),
        "008ac12b":(table(0xcd6f48),"indexed quota table at 0x8ac115"),
    }
    for r in machine["rows"]:
        site=int(r["site"],16)
        p=off(site)
        assert d[p]==0xe8
        assert site+5+struct.unpack_from("<i",d,p+1)[0]==int(r["getter"],16)-0x10000

source_index=defaultdict(list)
for folder in ("game/server/terror","game/shared/terror"):
    for p in (ROOT/folder).rglob("*.cpp"):
        for i,line in enumerate(p.read_text(encoding="latin1").splitlines(),1):
            for key in re.findall(r'"([A-Za-z_][A-Za-z_0-9]*|%c_CustomFinale[^"]*)"',line):
                source_index[key.replace("%1d","%d")].append(f"{p.relative_to(ROOT).as_posix()}:{i}")

def textual_keys(r):
    key=r.get("recovered_key",r["key"])
    if "PTR_s_SmokerLimit" in key:
        return dynamic["0086aacf"][0]
    if "PTR_s_TotalSmokers" in key:
        return dynamic["0086ab01"][0]
    if key=="param_1 + 2" and r["owner"]=="008b8fb0":
        return dynamic["008a917d"][0]
    return [key]

rows=[]
matched_text=set()
for r in machine["rows"]:
    site=r["site"]
    if site in dynamic:
        keys,evidence=dynamic[site]
        kind="resolved_dynamic"
    else:
        keys=[r["immediate_key_candidate"]] if r["immediate_key_candidate"] else []
        evidence="immediate stack-write candidate; manual reaching-definition review required"
        kind="literal_candidate" if keys else "unresolved"
    matches=[i for i,t in enumerate(textual["rows"])
             if t["owner"]==r["owner_hint"] and t["getter"]==r["getter"]
             and set(keys).intersection(textual_keys(t))]
    matched_text.update(matches)
    refs=sorted({ref for k in keys for ref in source_index[k.replace("%1d","%d")]})
    rows.append(dict(site=site,owner_hint=r["owner_hint"],getter=r["getter"],
        keys=keys,kind=kind,evidence=evidence,textual_row_candidates=matches,
        production_string_references=refs,
        status="candidate_match" if len(matches)==1 else "ambiguous_match" if matches else "no_exact_textual_match"))
report=dict(machine_count=len(rows),textual_count=len(textual["rows"]),
            site_status=dict(Counter(r["status"] for r in rows)),
            dynamic_recovered=sum(r["kind"]=="resolved_dynamic" for r in rows),
            textual_rows_without_exact_candidate=[i for i in range(len(textual["rows"])) if i not in matched_text],
            caveat="Not behavioral coverage. Repeated calls, owner hints and lost stack arguments can prevent unique mapping; production references are string references, not verified consumers. Indirect calls remain outside this ledger.",
            rows=rows)
(LOG/"native_director_getter_reconciliation.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")
print({k:v for k,v in report.items() if k!="rows"})
