"""Verify C7M3 Port pre-finale and custom-finale scripts against retail VPKs."""

from pathlib import Path
import hashlib
import importlib.util
import json
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import read_pack

spec = importlib.util.spec_from_file_location(
    "ice", ROOT / "porting/tests/audit_nuc_director.py")
ice = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ice)

sources = {
    "scripts/vscripts/c7m3_port.nuc": "left4dead2_dlc2",
    "scripts/vscripts/c7m3_port_finale.nuc": "update",
}
game = ROOT.parent / "game/left4dead3"
report = {"success": False, "scripts": {}, "checks": {}, "errors": []}

def check(name, value):
    report["checks"][name] = bool(value)
    if not value:
        report["errors"].append("Failed: " + name)

for name, layer in sources.items():
    archive = RETAIL / layer / "pak01_dir.vpk"
    if not archive.exists():
        raise SystemExit("Missing retail VPK: " + str(archive))
    payloads = read_pack(archive, lambda entry: entry == name)
    if name not in payloads:
        raise SystemExit("Missing retail script: " + layer + "/" + name)
    retail_bytes = payloads[name]
    local_path = game / name
    local_bytes = local_path.read_bytes() if local_path.exists() else b""
    retail_plain = ice.decode(retail_bytes).rstrip(b"\0")
    local_plain = ice.decode(local_bytes).rstrip(b"\0") if local_bytes else b""
    text = retail_plain.decode("utf-8")
    row = {
        "retail_layer": layer,
        "retail_sha256": hashlib.sha256(retail_bytes).hexdigest(),
        "port_sha256": hashlib.sha256(local_bytes).hexdigest() if local_bytes else None,
        "retail_bytes": len(retail_bytes),
        "port_bytes": len(local_bytes),
        "byte_identical": retail_bytes == local_bytes,
        "decoded_sha256": hashlib.sha256(retail_plain).hexdigest(),
        "decoded_lines": len(text.splitlines()),
    }
    report["scripts"][name] = row
    check(name + "_byte_identical", retail_bytes == local_bytes)
    if name.endswith("c7m3_port.nuc"):
        check("pre_finale_generator_callback", "function GeneratorButtonPressed()" in text)
        check("pre_finale_force_start", 'EntFire( "generator_start_model", "ForceFinaleStart" )' in text)
        check("pre_finale_bosses_prohibited", "ProhibitBosses = true" in text)
    else:
        check("finale_stage_callback", "function OnBeginCustomFinaleStage( num, type )" in text)
        check("finale_button_callback", "function GeneratorButtonPressed()" in text)
        check("finale_update_callback", "function Update()" in text)
        check("finale_escape_tank_callback", "function EnableEscapeTanks()" in text)
        check("finale_stage_count_eight", re.search(r"A_CustomFinale_StageCount\s*=\s*8", text) is not None)
        check("finale_has_all_eight_stages",
              all(re.search(r"A_CustomFinale" + str(i) + r"\s*=", text) for i in range(1, 9)))
        check("finale_nag_event", "Director.UserDefinedEvent1()" in text)

report["success"] = all(report["checks"].values()) and not report["errors"]
print(json.dumps(report, indent=2))
raise SystemExit(0 if report["success"] else 1)
