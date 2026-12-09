from pathlib import Path
helpers = Path(__file__).with_name('integrate_server_options.py').read_text()
exec(helpers[:helpers.index('def ui(')])
def ui(text):
    text = text.replace('class CTerrorMatchHost : public ITerrorMatchHost {\npublic:', '''class CTerrorMatchHost : public ITerrorMatchHost {
    bool m_StartingListen;
public:
    CTerrorMatchHost() : m_StartingListen(false) {}''', 1)
    text = text.replace('    bool StartGame(KeyValues *settings) { return StartTerrorGame(settings); }', '''    bool StartGame(KeyValues *settings) {
        m_StartingListen = settings && (!Q_stricmp(settings->GetString("system/network", "offline"), "offline") ||
            !Q_stricmp(settings->GetString("options/server", "listen"), "listen"));
        const bool started = StartTerrorGame(settings);
        if (!started) m_StartingListen = false;
        return started;
    }''', 1)
    text = text.replace('        if (!engine->IsInGame() || !s_TerrorNetSupport)', '        if (!m_StartingListen || !engine->IsInGame() || !s_TerrorNetSupport)', 1)
    a = text.index('        ConVarRef hostip(')
    b = text.index('        return ip!=0', a)
    text = text[:a] + '''        ip = info.m_netAdrOnline.GetIPHostByteOrder();
        port = info.m_nPort;
''' + text[b:]
    text = text.replace('        if (!ip || !port) return;', '        if (!ip || !port) return;\n        m_StartingListen = false;', 1)
    return text
edit('game/client/terror/gameui/mod/gameui_stubs.cpp', ui)
def server(text):
    text = text.replace('    char snapshot[ARRAYSIZE', '''    static double nextUpdate = 0;
    const double now = Plat_FloatTime();
    if (now < nextUpdate) return;
    nextUpdate = now + 1.0;
    char snapshot[ARRAYSIZE''', 1)
    return text
edit('game/shared/terror/TerrorGameRules.cpp', server)
def apply(text):
    text = text.replace('    return;\n#endif\n\n\tif ( !pKV )', '''    if (pKV && g_pGameRules)
        pKV->SetInt("members/numSlots", clamp(g_pGameRules->GetMaxHumanPlayers(), 1, gpGlobals->maxClients));
    return;
#endif

\tif ( !pKV )''', 1)
    return text
edit('game/server/cstrike15/cs_gameinterface.cpp', apply)
def engine(text):
    needle = '\tSendReservationStatus( bAccepted ? kEReservationStatusPending : kEReservationStatusRejected );'
    assert needle in text
    return text.replace(needle, '''#ifdef TERROR
    // Terror selects a compatible map already running on an empty server.
    // Unlike CS allocation, no changelevel is needed to finish this reservation.
    SendReservationStatus(bAccepted ? (IsActive() ? kEReservationStatusSuccess : kEReservationStatusPending) : kEReservationStatusRejected);
#else
''' + needle + '\n#endif', 1)
edit('engine/baseserver.cpp', engine)
def framework(text):
    text = text.replace('        settings->SetString("system/lock","loading"); UpdateSteamLobby(settings);', '''        if (*settings->GetString("system/lock")) return;
        const bool dedicated = Q_stricmp(settings->GetString("system/network", "offline"), "offline") &&
            Q_stricmp(settings->GetString("options/server", "listen"), "listen");
        settings->SetString("system/lock", dedicated ? "matchingdedicated" : "loading");
        if (mm && lobby.IsValid()) mm->SetLobbyData(lobby, "server/reservation", "");
        UpdateSteamLobby(settings);''', 1)
    text = text.replace('m_Details->SetInt("members/numPlayers", server.m_nPlayers);', 'm_Details->SetInt("members/numPlayers", MAX(0, server.m_nPlayers - server.m_nBotPlayers));', 1)
    text = text.replace('        if (m_LanIP && s_Host) s_Host->ConnectToServer(m_LanIP, m_LanPort);', '''        if (m_LanIP && s_Host) {
            // Direct server browsing has no lobby reservation cookie.
            GetTerrorMatchFramework()->CloseSession();
            s_Host->ConnectToServer(m_LanIP, m_LanPort);
        }''', 1)
    text = text.replace('        const char *mode = m_Params->GetString("game/mode");\n        const char *difficulty', '''        const char *serverMode = details->GetString("game/mode");
        const int survivorSlots = details->GetInt(TerrorModeSupportsExtraSurvivors(serverMode) ?
            "game/advanced/campaign_slots" : "game/advanced/team_slots", -1);
        const int infectedSlots = details->GetInt("server/infected_slots", -1);
        if (survivorSlots > 0 && infectedSlots >= 0)
            details->SetInt("members/numSlots", MIN(details->GetInt("members/numSlots"), survivorSlots + infectedSlots));
        const char *mode = m_Params->GetString("game/mode");
        const char *difficulty''', 1)
    text = text.replace('            else if (!Q_strcmp(key, "sv_terror_dedicated")) details->SetString("server/dedicated", value);', '''            else if (!Q_strcmp(key, "sv_terror_infected_slots") && value[0] >= '0' && value[0] <= '4' && !value[1])
                details->SetInt("server/infected_slots", value[0] - '0');
            else if (!Q_strcmp(key, "sv_terror_dedicated")) {
                details->SetString("server/dedicated", value);
                details->SetString("options/server", !Q_strcmp(value, "1") ? "dedicated" : "listen");
            }''', 1)
    text = text.replace('        m_NextSearch=now+10;\n        if(!mm)', '''        m_NextSearch=now+10;
        if (!Q_stricmp(m_Params->GetString("system/network"), "LAN")) { Notify("searchfinished"); return; }
        if(!mm)''', 1)
    return text
edit('matchmaking/terror/mm_framework.cpp', framework)
