"""Read-only EMS bootstrap/HUD contract against shipped scripts and native handlers.
Does not compile C++, start a VM, or execute decoded Squirrel.
"""
from pathlib import Path
from audit_nuc_director import decode

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / "game/left4dead3/scripts/vscripts"
def read(path):
    return path.read_bytes().decode("latin1").replace("\r\n", "\n")
def script(name):
    return decode((GAME / (name + ".nuc")).read_bytes()).rstrip(b"\0").decode(errors="replace")
v = read(ROOT / "game/server/vscript_server.cpp")
h = read(ROOT / "game/server/vscript_server.h")
c = read(ROOT / "game/server/terror/Director/DirectorChallengeMode.cpp")
native = Path("C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp").read_text(errors="replace")
def function(address):
    start = native.index("//===== FUN_" + address + " @")
    return native[start:native.index("//=====", start + 10)]

# These are actual first-run dependencies, not guessed alternative entrypoints.
mode = script("scriptedmode")
assert "ClearGameEventCallbacks()" in mode and "AddToScriptHelp( g_ModeScript )" in mode
assert "function UpdateHUDTable" in mode and "val.dataval <- val.datafunc()" in mode
utilities = script("sm_utilities")
for name in ("HUDSetLayout", "HUDPlace", "HUDReadTimer", "HUDManageTimers"):
    assert name + "(" in utilities or name + " (" in utilities
    assert '"' + name + '"' in v and "Script_" + name in v
assert "V_strchr" not in v and 'V_strstr( name, ":" )' in v
assert "function ClearGameEventCallbacks()" in v
assert "::GameEventCallbacks <- {};" in v and "::ScriptEventCallbacks <- {};" in v
assert "RegisterFunctionDocumentation(scope[name]" in v
assert 'local prefix = "scripthelp_"' in v

# Original wrappers forward to the scripted HUD, not client commands or local UI.
for wrapper, handler in (("00b43750", "00907310"), ("00b436f0", "00905dc0"),
                         ("00b437b0", "00905ef0"), ("00b43780", "00906050")):
    assert "FUN_" + handler in function(wrapper)
for key in ('"Fields"', '"slot"', '"dataval"', '"special"', '"staticstring"'):
    assert key in function("00906e20") + function("009060d0") and key in v
assert "FUN_00507a00" in function("00507a80")  # STOP freezes current timer
assert "case TIMER_SET: rules->SetScriptedHUDTimerAdd(timer, value); return;" in v
assert 'LookupTerrorScriptFunction( g_pScriptVM, "UpdateHUDTable"' in v
assert "if (serial == m_serial) UpdateFields(layout);" in v  # callback can replace layout
assert "ReferenceScope" not in v  # unavailable in this branch's IScriptVM
assert "void VScriptClearScriptedHUD();" in h
term = v.split("void VScriptServerTerm()", 1)[1].split("bool VScriptServerReplaceClosures", 1)[0]
assert term.index("VScriptClearScriptedHUD()") < term.index("DestroyVM")
end = c.split("void CDirectorChallengeMode::EndScript()", 1)[1].split("void CDirectorChallengeMode::ShutdownScriptedMode", 1)[0]
assert "VScriptClearScriptedHUD()" in end
print("PASS: EMS shipped bootstrap dependencies, native HUD routing/timer contract and source handle cleanup. No C++ build, script VM, rendering or gameplay validation.")
