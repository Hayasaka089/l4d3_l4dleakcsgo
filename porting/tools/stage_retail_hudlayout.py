"""Stage one missing retail HUD layout entry without editing a running game.

The mounted Steam update VPK is the authority for HudScriptedMode. Keep every
existing byte of the user's L4D3 HudLayout.res except for the inserted Valve
entry; new generated resources are staged under runtime/, not deployed here.
"""
from pathlib import Path
import hashlib
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import read_pack

STEAM = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
LOCAL = ROOT.parent / "game/left4dead3/scripts/HudLayout.res"
OUTPUT = ROOT / "runtime/left4dead3/scripts/HudLayout.res"
RESOURCE = "scripts/hudlayout.res"
START = b"\tHudScriptedMode\r\n\t{"
NEXT = b"\tHudScavengeTimer\r\n\t{"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def native_entry():
    update = STEAM / "update/pak01_dir.vpk"
    resource = read_pack(update, lambda name: name.lower() == RESOURCE)[RESOURCE]
    assert resource.count(START) == 1, "Valve update missing unique scripted-mode entry"
    assert resource.count(NEXT) == 1, "Valve update missing Scavenge timer anchor"
    begin = resource.index(START)
    end = resource.index(NEXT, begin)
    entry = resource[begin:end]
    assert b'"fieldName"\t"HudScriptedMode"' in entry
    for expected in (b'"xpos"\t\t"c-320"', b'"wide"\t\t"640"',
                     b'"tall"\t \t"480"', b'"NumberFont"\t"HudNumbers"'):
        assert expected in entry, expected
    return entry


def stage():
    current = LOCAL.read_bytes()
    assert START not in current, "Source file already has HudScriptedMode; reconcile manually"
    assert current.count(NEXT) == 1, "Source HudScavengeTimer anchor changed"
    entry = native_entry()
    combined = current.replace(NEXT, entry + NEXT, 1)
    assert combined.replace(entry, b"", 1) == current, "Source resource not preserved"
    if OUTPUT.exists():
        assert OUTPUT.read_bytes() == combined, (
            "Staged HudLayout has unrelated edits; refusing to overwrite"
        )
    else:
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_bytes(combined)
    print(f"PASS: staged retail HudScriptedMode; source SHA256 {sha(current)}, "
          f"staged SHA256 {sha(combined)}, bytes {len(combined)}")


if __name__ == "__main__":
    stage()
