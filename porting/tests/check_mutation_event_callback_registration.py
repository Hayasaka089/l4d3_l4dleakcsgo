"""Ensure retail mutation IncludeScript callbacks reach the Source event dispatcher."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/vscript_server.cpp").read_bytes().decode("latin1")
include = source.split("bool DoIncludeScript(", 1)[1].split("int GetDeveloperLevel()", 1)[0]
assert include.index("VScriptRunScript( pszScript, hScope") < include.index(
    'LookupFunction( "__CollectGameEventCallbacks" )'
)
assert include.index('LookupFunction( "__CollectGameEventCallbacks" )') < include.index("return true;")
assert "ExecuteFunction( collect, &scope, 1, NULL, NULL, true )" in include
assert "ReleaseFunction( collect )" in include
assert '#ifdef TERROR' in include

helper = source.split("static const char s_TerrorGameEventCallbacks[]", 1)[1]
assert "function __CollectGameEventCallbacks( scope )" in helper
assert '"OnGameEvent_", "GameEventCallbacks", ::RegisterScriptGameEventListener' in helper
assert "s_TerrorScriptGameEvents.ListenForGameEvent( name )" in source

# Use the actual installed retail L4D2 script corpus to verify the callback names
# that must be collected. This is a source fixture, not an in-game confirmation.
sys.path[:0] = [str(ROOT / "porting/tools"), str(ROOT / "porting/tests")]
from audit_l4d2_script_corpus import LAYERS, read_pack
from audit_nuc_director import decode

steam = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
scripts = {}
for layer in LAYERS:
    scripts.update(
        read_pack(
            steam / layer / "pak01_dir.vpk",
            lambda key: key in (
                "scripts/vscripts/scriptedmode.nuc",
                "scripts/vscripts/tankrun.nuc",
            ),
        )
    )

bootstrap = decode(scripts["scripts/vscripts/scriptedmode.nuc"]).decode("utf-8")
tankrun = decode(scripts["scripts/vscripts/tankrun.nuc"]).decode("utf-8")
assert 'IncludeScript( modename, g_ModeScript )' in bootstrap
assert "ClearGameEventCallbacks()" in bootstrap
for event in ("player_left_safe_area", "round_start_post_nav", "tank_spawn", "tank_killed"):
    assert f"function OnGameEvent_{event}(" in tankrun

print("PASS: retail mutation callbacks collected after IncludeScript and dispatched via registered game events")
