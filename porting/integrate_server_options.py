"""One-shot source integration; preserve each existing file's encoding/newlines."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def edit(name, transform):
    path = root / name
    data = path.read_bytes()
    try: text, encoding = data.decode('utf-8'), 'utf-8'
    except UnicodeDecodeError: text, encoding = data.decode('cp1252'), 'cp1252'
    newline = '\r\n' if b'\r\n' in data else '\n'
    text = text.replace('\r\n', '\n')
    path.write_bytes(transform(text).replace('\n', newline).encode(encoding))
def ui(text):
    text = text.replace('#include "utlvector.h"', '#include "utlvector.h"\n#include "terror_dedicated_search.h"', 1)
    text = text.replace('    const int survivorSlots =', '''    const char *network = settings->GetString("system/network", "offline");
    const char *serverType = settings->GetString("options/server", "listen");
    if (Q_stricmp(network, "offline") && Q_stricmp(serverType, "listen")) {
        if (Q_stricmp(serverType, "dedicated") && Q_stricmp(serverType, "group") && Q_stricmp(serverType, "official")) return false;
        return s_TerrorDedicatedSearch.Start(settings);
    }
    s_TerrorDedicatedSearch.Cancel();
    const int survivorSlots =''', 1)
    text = text.replace('        if (!engine->IsInGame()) return false;', '''        if (!engine->IsInGame() || !s_TerrorNetSupport) return false;
        INetSupport::ServerInfo_t info;
        s_TerrorNetSupport->GetServerInfo(&info);
        if (!info.m_bActive || info.m_bDedicated || info.m_bInMainMenuBkgnd) return false;''', 1)
    text = text.replace('        if (!ip || !port) return;', '''        if (!ip || !port) return;
        if (s_TerrorNetSupport) {
            uint64 cookie = 0;
            IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
            ISteamMatchmaking *mm = steamapicontext ? steamapicontext->SteamMatchmaking() : NULL;
            if (session && mm && session->GetSessionID()) {
                const char *text = mm->GetLobbyData(CSteamID(session->GetSessionID()), "server/reservation");
                int digits = 0;
                for (const char *p = text; *p; ++p) {
                    if (*p < '0' || *p > '9' || ++digits > 20) return;
                    const uint64 next = cookie * 10 + (*p - '0');
                    if (next / 10 != cookie) return;
                    cookie = next;
                }
            }
            s_TerrorNetSupport->UpdateClientReservation(cookie, 0);
        }''', 1)
    text = text.replace('void TerrorGameUIConnectMatchmaking(CreateInterfaceFn factory) {', '''void TerrorGameUIConnectMatchmaking(CreateInterfaceFn factory) {
    s_TerrorNetSupport = (INetSupport *)factory(INETSUPPORT_VERSION_STRING, NULL);''', 1)
    text = text.replace('void Shutdown() { if(g_pMatchFramework)', 'void Shutdown() { s_TerrorDedicatedSearch.Cancel(); s_TerrorNetSupport = NULL; if(g_pMatchFramework)', 1)
    text = text.replace('void BaseModUI::CUIGameData::RunFrame_Storage()\n{', 'void BaseModUI::CUIGameData::RunFrame_Storage()\n{\n s_TerrorDedicatedSearch.RunFrame();', 1)
    return text
edit('game/client/terror/gameui/mod/gameui_stubs.cpp', ui)
def rules(text):
    text = text.replace('#include "entitylist.h"', '#include "entitylist.h"\n\t#include "terror_server_rules.h"', 1)
    marker = '// memdbgon must be the last include file'
    code = '''#ifndef CLIENT_DLL
static ConVar sv_terror_rules("sv_terror_rules", "", FCVAR_NOTIFY | FCVAR_RELEASE,
    "Read-only effective advanced rules snapshot for Steam server queries.");
static ConVar sv_terror_mode("sv_terror_mode", "", FCVAR_NOTIFY | FCVAR_RELEASE,
    "Effective Terror game mode for Steam server queries.");
static ConVar sv_terror_difficulty("sv_terror_difficulty", "", FCVAR_NOTIFY | FCVAR_RELEASE,
    "Effective Terror difficulty for Steam server queries.");
static ConVar sv_terror_dedicated("sv_terror_dedicated", "0", FCVAR_NOTIFY | FCVAR_RELEASE,
    "Whether this server is a dedicated server (automatically maintained).");
static ConVar sv_terror_infected_slots("sv_terror_infected_slots", "0", FCVAR_NOTIFY | FCVAR_RELEASE,
    "Effective infected team capacity for Steam server queries.");
static void PublishTerrorServerRules()
{
    // Derive values from the server, including dedicated server.cfg changes.
    // Never accept a client's claimed lobby snapshot as server metadata.
    char snapshot[ARRAYSIZE(TerrorAdvanced::options) + 3] = "1:";
    for (int i = 0; i < ARRAYSIZE(TerrorAdvanced::options); ++i) {
        const int value = TerrorAdvanced::ServerValue(i);
        snapshot[i + 2] = value < 0 ? '-' : '0' + value;
    }
    snapshot[ARRAYSIZE(snapshot) - 1] = 0;
    if (Q_strcmp(snapshot, sv_terror_rules.GetString())) sv_terror_rules.SetValue(snapshot);
    ConVarRef mode("mp_gamemode", true), difficulty("z_difficulty", true), infected("z_max_player_zombies", true);
    if (mode.IsValid() && Q_strcmp(mode.GetString(), sv_terror_mode.GetString())) sv_terror_mode.SetValue(mode.GetString());
    if (difficulty.IsValid() && Q_strcmp(difficulty.GetString(), sv_terror_difficulty.GetString())) sv_terror_difficulty.SetValue(difficulty.GetString());
    if (sv_terror_dedicated.GetBool() != engine->IsDedicatedServer()) sv_terror_dedicated.SetValue(engine->IsDedicatedServer());
    const int count = TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies() && infected.IsValid() ? clamp(infected.GetInt(), 1, 4) : 0;
    if (sv_terror_infected_slots.GetInt() != count) sv_terror_infected_slots.SetValue(count);
}
#endif

'''
    text = text.replace(marker, code + marker, 1)
    text = text.replace('void CTerrorGameRules::Think()\n{', 'void CTerrorGameRules::Think()\n{\n\tPublishTerrorServerRules();', 1)
    return text
edit('game/shared/terror/TerrorGameRules.cpp', rules)
def reservation(text):
    needle = 'void CServerGameDLL::ApplyGameSettings( KeyValues *pKV )\n{'
    assert needle in text
    return text.replace(needle, needle + '''
#ifdef TERROR
    // Terror reserves only servers already running the requested rules/map.
    // Keep the dedicated administrator's settings; CS game types/mapgroups do
    // not describe Terror campaigns and must not run for these reservations.
    return;
#endif
''', 1)
edit('game/server/cstrike15/cs_gameinterface.cpp', reservation)
# This file is the engine's existing allowlist for public Steam/A2S rules.
for runtime in (root.parent / 'game/left4dead3', root / 'runtime/left4dead3'):
    path = runtime / 'gamerulescvars.txt'
    if path.exists():
        text = path.read_text(encoding='utf-8-sig')
        end = text.rfind('}')
        assert end >= 0
    else:
        text, end = '"NotifyRulesCvars"\n{\n}\n', len('"NotifyRulesCvars"\n{\n')
    keys = ('sv_terror_rules', 'sv_terror_mode', 'sv_terror_difficulty', 'sv_terror_dedicated',
            'sv_terror_infected_slots', 'sv_steamgroup', 'sv_tags', 'sv_password', 'sv_lan')
    text = text[:end] + ''.join(f'    "{key}" "1"\n' for key in keys if f'"{key}"' not in text) + text[end:]
    path.write_text(text, encoding='utf-8')
print('Integrated Steam dedicated discovery, reservation and authoritative rules publication; not compiled.')
