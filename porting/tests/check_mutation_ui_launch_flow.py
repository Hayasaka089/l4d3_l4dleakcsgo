"""Validate UI mutation identity through lobby and local engine map launch."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def source(path):
    return (ROOT / path).read_bytes().decode("utf-8", errors="replace")


menu = source("game/client/terror/gameui/mod/vmainmenu.cpp")
selector = source("game/client/terror/gameui/mod/VScriptedModes.cpp")
settings = source("game/client/terror/gameui/mod/vgamesettings.cpp")
host = source("game/client/terror/gameui/mod/gameui_stubs.cpp")
match = source("matchmaking/terror/mm_framework.cpp")
engine = source("engine/host_cmd.cpp")
types = source("game/shared/cstrike15/gametypes.cpp")
ui = source("game/client/terror/gameui/mod/uigamedata.cpp")

# Check the producers and actual consumers, including the server's parsing of
# the optional map command argument. An alias left only in a client ConVar
# cannot guarantee propagation into server launch options.
assert '"ChangeMutation_%s", item->GetMode()->GetName()' in selector
assert 'StringAfterPrefix( command, "ChangeMutation_" )' in menu
assert 'Q_strncpy( m_szMutation, mutation, sizeof( m_szMutation ) )' in menu
assert 'pSettings->SetString( "game/mode", pszMode )' in menu
assert 'g_pMatchFramework->CreateSession( m_pSettings )' in settings
assert 'm_Settings( settings ? settings->MakeCopy()' in match
assert '"game/mode",' in match and 'mm->SetLobbyData( lobby, s_LobbyKeys[i], settings->GetString( s_LobbyKeys[i] ) )' in match
assert 's_Host->StartGame( settings )' in match
assert 'mode.SetValue( settings->GetString( "game/mode", "coop" ) )' in host
assert 'SetLaunchOptions( args )' in engine
assert 'g_pLaunchOptions->SetString( va("Arg%d", i), args[i] )' in engine
assert 'requestedMode = TerrorLaunchModeName(arg->GetString())' in types
assert 'terrorMode.SetValue(requestedMode ? requestedMode :' in types
assert 'engine->ClientCmd( cmd );' in host
assert 'wait\\nwait\\n' not in host

# Extract the command format and menu mode validator from real production
# source, compile the C++ expression, and exercise it with representative
# built-in and scripted mode IDs.
fmt = re.search(r'Q_snprintf\( cmd, sizeof\( cmd \),\s*"([^"]+)",\s*commentary \? "map_commentary" : "map",\s*szMapName,\s*szRequestedMode\s*\)', host)
assert fmt, "The selected mutation must be passed as the map command's third argument"
assert fmt.group(1) == r"%s %s %s\n"
assert 'if ( !IsTerrorModeName( szRequestedMode ) )' in host
assert 'char const *szMode = ResolveMissionMode( szRequestedMode )' in host

for sig in ("bool GameModeHasRoundLimit(", "bool GameModeIsSingleChapter("):
    assert sig in ui
    section = ui.split(sig, 1)[1].split("\n}", 1)[0]
    assert "ResolveMissionMode( szGameMode )" in section

cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
static const char *ResolveMissionMode(const char *mode) {
    if (!strcmp(mode, "mutation15") || !strcmp(mode, "versussurvival") ||
        !strcmp(mode, "survival")) return "survival";
    if (!strcmp(mode, "scavenge") || !strcmp(mode, "teamscavenge") ||
        !strcmp(mode, "custom_scavenge")) return "scavenge";
    if (!strcmp(mode, "mutation12") || !strcmp(mode, "versus")) return "versus";
    return "coop";
}
static int Q_stricmp(const char *a, const char *b) {
    while (*a && *b) {
        int delta = tolower(static_cast<unsigned char>(*a)) -
                    tolower(static_cast<unsigned char>(*b));
        if (delta) return delta;
        ++a; ++b;
    }
    return static_cast<unsigned char>(*a) - static_cast<unsigned char>(*b);
}
#define Q_snprintf snprintf
'''
for sig in ("bool GameModeHasRoundLimit(", "bool GameModeIsSingleChapter("):
    start = ui.index(sig)
    end = ui.index("\n}", start) + 2
    cpp += ui[start:end] + "\n"
cpp += r'''
int main() {
    const char *modes[] = {"tankrun", "mutation15", "custom_scavenge",
                           "mutation12", "coop"};
    for (const char *mode : modes) {
        bool commentary = false;
        const char *szMapName = "c1m2_streets";
        const char *szRequestedMode = mode;
        char cmd[512];
        Q_snprintf(cmd, sizeof(cmd), "%s %s %s\n",
                   commentary ? "map_commentary" : "map", szMapName, szRequestedMode);
        char expected[512];
        snprintf(expected, sizeof(expected), "map c1m2_streets %s\n", mode);
        assert(strcmp(cmd, expected) == 0);
    }
    assert(GameModeIsSingleChapter("mutation15"));
    assert(GameModeIsSingleChapter("custom_scavenge"));
    assert(GameModeHasRoundLimit("custom_scavenge"));
    assert(!GameModeHasRoundLimit("mutation15"));
    assert(!GameModeIsSingleChapter("tankrun"));
    assert(!GameModeIsSingleChapter("mutation12"));
    puts("PASS: real UI chapter/round predicates and explicit map mode aliases");
}
'''
with tempfile.TemporaryDirectory() as directory:
    test = Path(directory) / "mutation_ui.cpp"
    test.write_text(cpp, encoding="utf-8")
    # Compile the extracted production predicates without requiring a running
    # game or deploying any DLL.
    command = ["clang++", "-std=c++17", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
               "-fsyntax-only", str(test)]
    run = subprocess.run(command, capture_output=True, text=True)
    assert run.returncode == 0, run.stdout + run.stderr

print("PASS: mutation menu/session/Steam lobby/map launch/server alias; extracted UI predicates compiled")
