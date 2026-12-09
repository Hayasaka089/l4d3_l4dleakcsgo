"""Compile the production C++ listener lifecycle used by retail EMS callbacks.

Clearing Squirrel callback tables must clear the native subscriptions too,
without adding or redefining any modevent.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/vscript_server.cpp").read_bytes().decode("latin1")


def extract(signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


native_clear = extract("static void ClearScriptGameEventListeners()")
native_register = extract("static void RegisterScriptGameEventListener( const char *name )")
script_start = source.index("static const char s_TerrorGameEventCallbacks[]")
script_end = source.index(')TERRORSCRIPT";', script_start)
script = source[script_start:script_end]
clear = script.split("function ClearGameEventCallbacks()", 1)[1].split("ClearGameEventCallbacks();", 1)[0]

assert clear.index("ClearScriptGameEventListeners();") < clear.index("::GameEventCallbacks <- {}")
assert "ClearGameEventCallbacks();" in script
assert "void CTerrorScriptGameEvents::FireGameEvent" not in native_clear
assert 'ScriptRegisterFunction( g_pScriptVM, ClearScriptGameEventListeners,' in source
assert 'ScriptRegisterFunction( g_pScriptVM, RegisterScriptGameEventListener,' in source
assert source.index('ScriptRegisterFunction( g_pScriptVM, ClearScriptGameEventListeners,') < source.index(
    'g_pScriptVM->Run( s_TerrorGameEventCallbacks )')

cpp = r"""
#include <cassert>
struct Listener {
 int count=0;
 void StopListeningForAllEvents(){count=0;}
 void ListenForGameEvent(const char*){++count;}
} s_TerrorScriptGameEvents;
""" + native_register + "\n" + native_clear + r"""
int main() {
 RegisterScriptGameEventListener("round_start");
 RegisterScriptGameEventListener("player_connect_full");
 assert(s_TerrorScriptGameEvents.count==2);
 ClearScriptGameEventListeners();
 assert(s_TerrorScriptGameEvents.count==0);
 RegisterScriptGameEventListener("round_start_post_nav");
 assert(s_TerrorScriptGameEvents.count==1);
 RegisterScriptGameEventListener(nullptr);
 RegisterScriptGameEventListener("");
 assert(s_TerrorScriptGameEvents.count==1);
}
"""
with tempfile.TemporaryDirectory(prefix="mutation_events_lifecycle_") as folder:
    src = Path(folder) / "event_listener.cpp"
    exe = Path(folder) / "event_listener.exe"
    src.write_text(cpp, encoding="utf-8")
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: native listener cleared with Squirrel callback table; subsequent retail callbacks re-register")
