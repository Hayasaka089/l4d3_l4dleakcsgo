from integrate_server_options import root, edit
# NOTE: import would repeat one-shot edits. This module is executed by loading
# only the helpers below instead (see the invocation used during integration).
def search(text):
    text = text.replace('#include "engine/ienginelobbyvoice.h"', '#include "engine/ienginelobbyvoice.h"\n#include "terror_server_rules.h"', 1)
    start = text.index('class TerrorSearchManager : public ISearchManager')
    end = text.index('// PC DLC state', start)
    block = text[start:end]
    block = block.replace('    HServerListRequest m_LanRequest;', '''    HServerListRequest m_LanRequest, m_InternetRequest;
    class ServerRulesQuery : public ISteamMatchmakingRulesResponse {
    public:
        TerrorSearchResult *result;
        HServerQuery query;
        double deadline;
        bool done;
        ServerRulesQuery(TerrorSearchResult *value) : result(value), query(HSERVERQUERY_INVALID),
            deadline(Plat_FloatTime() + 5), done(false) {}
        ~ServerRulesQuery() {
            if (query != HSERVERQUERY_INVALID && Steam() && Steam()->SteamMatchmakingServers())
                Steam()->SteamMatchmakingServers()->CancelServerQuery(query);
            delete result;
        }
        void RulesResponded(const char *key, const char *value) {
            if (!key || !value || done) return;
            KeyValues *details = result->GetGameDetails();
            if (!Q_strcmp(key, "sv_terror_rules")) TerrorAdvanced::DecodeServerRules(value, details);
            else if (!Q_strcmp(key, "sv_terror_mode")) details->SetString("game/mode", value);
            else if (!Q_strcmp(key, "sv_terror_difficulty")) details->SetString("game/difficulty", value);
            else if (!Q_strcmp(key, "sv_terror_dedicated")) details->SetString("server/dedicated", value);
        }
        void RulesFailedToRespond() { done = true; }
        void RulesRefreshComplete() { done = true; }
    };
    CUtlVector<ServerRulesQuery *> m_RulesQueries;
    void AddServerResult(TerrorSearchResult *result) {
        KeyValues *details = result->GetGameDetails();
        const char *mode = m_Params->GetString("game/mode");
        const char *difficulty = m_Params->GetString("game/difficulty");
        const char *builtin = m_Params->GetString("game/missioninfo/builtin");
        if (!TerrorAdvanced::Matches(details) ||
            (*mode && Q_stricmp(mode, "any") && Q_stricmp(mode, details->GetString("game/mode"))) ||
            (*difficulty && Q_stricmp(difficulty, "any") && Q_stricmp(difficulty, details->GetString("game/difficulty"))) ||
            (!Q_stricmp(builtin, "official") && !details->GetInt("game/missioninfo/builtin")) ||
            (!Q_stricmp(builtin, "installedaddon") &&
                (!MatchExtTerror().FindMissionByMap(details->GetString("game/map")) || details->GetInt("game/missioninfo/builtin")))) {
            delete result; return;
        }
        FOR_EACH_VEC(m_LanResults, i)
            if (m_LanResults[i]->GetOnlineId() == result->GetOnlineId()) { delete result; return; }
        m_LanResults.AddToTail(result);
        Notify("searchfinished");
    }
''', 1)
    block = block.replace('        HServerListRequest request = m_LanRequest;', '''        m_RulesQueries.PurgeAndDeleteElements();
        ISteamMatchmakingServers *api = Steam() ? Steam()->SteamMatchmakingServers() : NULL;
        if (m_InternetRequest && api) { api->CancelQuery(m_InternetRequest); api->ReleaseRequest(m_InternetRequest); }
        m_InternetRequest = NULL;
        HServerListRequest request = m_LanRequest;''', 1)
    a = block.index('    void ServerResponded(')
    b = block.index('    void ServerFailedToRespond', a)
    block = block[:a] + '''    void ServerResponded(HServerListRequest request, int index) OVERRIDE
    {
        const bool lan = request == m_LanRequest;
        if ((!lan && request != m_InternetRequest) || !m_Enabled || (lan && !net_allow_multicast.GetBool())) return;
        ISteamMatchmakingServers *servers = Steam() ? Steam()->SteamMatchmakingServers() : NULL;
        gameserveritem_t *server = servers ? servers->GetServerDetails(request, index) : NULL;
        if (!server || !s_Host || Q_stricmp(server->m_szGameDir, s_Host->GetModDirectory()) || m_RulesQueries.Count() >= 64) return;
        TerrorSearchResult *result = new TerrorSearchResult(*server);
        result->GetGameDetails()->SetString("system/network", lan ? "LAN" : "LIVE");
        ServerRulesQuery *query = new ServerRulesQuery(result);
        m_RulesQueries.AddToTail(query);
        query->query = servers->ServerRules(server->m_NetAdr.GetIP(), server->m_NetAdr.GetQueryPort(), query);
        if (query->query == HSERVERQUERY_INVALID) query->done = true;
    }
''' + block[b:]
    block = block.replace('request == m_LanRequest && m_Enabled', '(request == m_LanRequest || request == m_InternetRequest) && m_Enabled')
    block = block.replace('m_LanRequest(NULL)', 'm_LanRequest(NULL),m_InternetRequest(NULL)')
    block = block.replace('(net_allow_multicast.GetBool() ? m_LanResults.Count() : 0)', 'm_LanResults.Count()')
    block = block.replace('net_allow_multicast.GetBool() && m_LanResults.IsValidIndex(index)', 'm_LanResults.IsValidIndex(index)')
    block = block.replace('        if (net_allow_multicast.GetBool())\n            FOR_EACH_VEC', '        FOR_EACH_VEC')
    a = block.index('        if (!net_allow_multicast.GetBool() && m_LanRequest)')
    b = block.index('        if(!m_Enabled)return;', a)
    block = block[:a] + '''        if (!net_allow_multicast.GetBool() && m_LanRequest) {
            if (Steam() && Steam()->SteamMatchmakingServers()) {
                Steam()->SteamMatchmakingServers()->CancelQuery(m_LanRequest);
                Steam()->SteamMatchmakingServers()->ReleaseRequest(m_LanRequest);
            }
            m_LanRequest = NULL;
            for (int i = m_LanResults.Count() - 1; i >= 0; --i)
                if (!Q_stricmp(m_LanResults[i]->GetGameDetails()->GetString("system/network"), "LAN")) {
                    delete m_LanResults[i]; m_LanResults.Remove(i);
                }
        }
        for (int i = m_RulesQueries.Count() - 1; i >= 0; --i) {
            ServerRulesQuery *query = m_RulesQueries[i];
            if (!query->done && Plat_FloatTime() < query->deadline) continue;
            TerrorSearchResult *result = query->result; query->result = NULL;
            delete query; m_RulesQueries.Remove(i);
            if (!Q_stricmp(result->GetGameDetails()->GetString("system/network"), "LAN") && !net_allow_multicast.GetBool()) delete result;
            else AddServerResult(result);
        }
''' + block[b:]
    needle = '        ISteamMatchmaking *mm=Steam()?Steam()->SteamMatchmaking():NULL;\n        m_NextSearch=now+10;'
    assert needle in block
    block = block.replace(needle, '''        if (Steam() && Steam()->SteamMatchmakingServers() && Steam()->SteamUtils() &&
            Q_stricmp(m_Params->GetString("system/network"), "LAN")) {
            MatchMakingKeyValuePair_t filter;
            Q_strncpy(filter.m_szKey, "gamedir", sizeof(filter.m_szKey));
            Q_strncpy(filter.m_szValue, s_Host->GetModDirectory(), sizeof(filter.m_szValue));
            MatchMakingKeyValuePair_t *first = &filter;
            m_InternetRequest = Steam()->SteamMatchmakingServers()->RequestInternetServerList(
                Steam()->SteamUtils()->GetAppID(), &first, 1, this);
        }
''' + needle, 1)
    text = text[:start] + block + text[end:]
    text = text.replace('event->SetString("error","map");', 'event->SetString("error",Q_stricmp(settings->GetString("options/server", "listen"), "listen") ? "connect" : "map");', 1)
    return text
edit('matchmaking/terror/mm_framework.cpp', search)
