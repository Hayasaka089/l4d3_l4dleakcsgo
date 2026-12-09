"""Verify staged L4D2 update HUD layout is an exact non-destructive overlay.

Production L4D3 currently installs an older HudLayout.res lacking the
HudScriptedMode entry present in the Steam update. This fixture checks the
resource in the staging tree without modifying an in-use game installation.
"""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import read_pack
from stage_retail_hudlayout import LOCAL, OUTPUT, STEAM, RESOURCE, START, NEXT

original = LOCAL.read_bytes()
staged = OUTPUT.read_bytes()
retail = read_pack(
    STEAM / "update/pak01_dir.vpk",
    lambda key: key.lower() == RESOURCE,
)[RESOURCE]

native_start = retail.index(START)
native_end = retail.index(NEXT, native_start)
native = retail[native_start:native_end]

assert START not in original
assert staged.count(START) == 1
assert original.count(NEXT) == staged.count(NEXT) == 1
assert staged.replace(native, b"", 1) == original
assert native in staged
assert b"transition_stats" in original and b"transition_stats" in staged
assert staged.index(START) < staged.index(NEXT)

source = (ROOT / "game/client/terror/hud/ScriptedModeHud.cpp").read_text(
    encoding="utf-8"
)
assert "HudScriptedMode" in source
assert "HudScriptedMode.res" in source
assert 'pScheme->GetFont( "HudNumbers"' in source

# Running the staging operation again must leave the bytes unchanged.
subprocess.run(
    [sys.executable, str(ROOT / "porting/tools/stage_retail_hudlayout.py")],
    check=True,
)
assert OUTPUT.read_bytes() == staged
print("PASS: original Steam update HudScriptedMode entry staged exactly, original layout unmodified")
