#include "cbase.h"
#include "Nakama.h"

#ifdef USE_NAKAMA

#include "NakamaConfig.h"
#include "achievementmgr.h"
#include "baseachievement.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"
#include "GameEventListener.h"
#include "matchmaking/imatchframework.h"
#include "terror/TerrorSharedDefs.h"
#include "terror/TerrorGameRules.h"
#include "terror/ClientTerrorPlayer.h"
#include "terror/TerrorWeaponIDs.h"

#include <nakama-cpp/ClientFactory.h>
#include <nakama-cpp/NClientInterface.h>
#include <nakama-cpp/NSessionInterface.h>
#include <nakama-cpp/data/NNotificationList.h>
#include <nakama-cpp/data/NLeaderboardRecordList.h>
#include <nakama-cpp/data/NFriendList.h>
#include <nakama-cpp/data/NStorageObjectList.h>
#include <nakama-cpp/realtime/NRtClientInterface.h>
#include <nakama-cpp/realtime/NRtDefaultClientListener.h>

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <windows.h>
#ifdef CreateEvent
#undef CreateEvent
#endif

#include "tier0/memdbgon.h"

static ConVar nakama_enabled("nakama_enabled", "1", FCVAR_ARCHIVE,
    "Enable online profile services.");
static ConVar nakama_host("nakama_host", NAKAMA_DEFAULT_HOST, FCVAR_ARCHIVE,
    "Nakama server hostname or IP address.");
static ConVar nakama_port("nakama_port", "7350", FCVAR_ARCHIVE,
    "Nakama HTTP API port.");
static ConVar nakama_ssl("nakama_ssl", "0", FCVAR_ARCHIVE,
    "Use HTTPS for the Nakama API. Required for public deployments.");

namespace
{
    const char *kConsentFile = "nakama_consent.txt";

    bool ReadLocalProfileProof(std::string &proof)
    {
        // This credential is provisioned by the private loopback server,
        // not by the game. Never transmit it to a configurable remote host.
        HKEY key = NULL;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\SourcePort\\OnlineServices",
            0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
            return false;
        char value[65] = {};
        DWORD type = 0, size = sizeof(value);
        const LONG result = RegQueryValueExA(key, "LocalProfileKey", NULL, &type,
            reinterpret_cast<BYTE *>(value), &size);
        RegCloseKey(key);
        if (result != ERROR_SUCCESS || type != REG_SZ || size != sizeof(value) || value[64] != '\0')
            return false;
        for (int i = 0; i < 64; ++i)
            if (!((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f')))
                return false;
        proof.assign(value, 64);
        return true;
    }

    unsigned long long GetCurrentSteamID()
    {
#ifndef NO_STEAM
        if (steamapicontext && steamapicontext->SteamUser() &&
            steamapicontext->SteamUser()->BLoggedOn())
        {
            const CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();
            if (steamID.IsValid())
                return steamID.ConvertToUint64();
        }
#endif
        return 0;
    }

    bool ReadSmallFile(const char *path, char *buffer, DWORD bufferSize)
    {
        if (!path || !buffer || bufferSize < 2)
            return false;
        HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        DWORD bytesRead = 0;
        const BOOL ok = ReadFile(file, buffer, bufferSize - 1, &bytesRead, NULL);
        CloseHandle(file);
        if (!ok)
            return false;
        buffer[bytesRead] = 0;
        return bytesRead > 0;
    }

    bool WriteSmallFile(const char *path, const char *value, DWORD length)
    {
        if (!path || !value)
            return false;
        HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        DWORD bytesWritten = 0;
        const BOOL ok = WriteFile(file, value, length, &bytesWritten, NULL);
        CloseHandle(file);
        return ok && bytesWritten == length;
    }

    int ReadConsent()
    {
        char path[MAX_PATH];
        char value[8];
        if (!CNakama::GetAppDataFilePath(kConsentFile, path, sizeof(path)) ||
            !ReadSmallFile(path, value, sizeof(value)))
            return -1;
        return value[0] == '1' ? 1 : (value[0] == '0' ? 0 : -1);
    }

    bool WriteConsent(bool accepted)
    {
        char path[MAX_PATH];
        if (!CNakama::GetAppDataFilePath(kConsentFile, path, sizeof(path)))
            return false;
        const char value = accepted ? '1' : '0';
        return WriteSmallFile(path, &value, 1);
    }

    std::string EscapeJsonString(const char *value)
    {
        std::string escaped;
        if (!value)
            return escaped;
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(value); *p; ++p)
        {
            switch (*p)
            {
            case '"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\b': escaped += "\\b"; break;
            case '\f': escaped += "\\f"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default:
                if (*p < 0x20)
                    escaped += ' ';
                else
                    escaped += static_cast<char>(*p);
                break;
            }
        }
        return escaped;
    }

    std::string ExtractJsonString(const std::string &json, const char *key)
    {
        if (!key || !*key)
            return std::string();
        const std::string token = std::string("\"") + key + "\"";
        size_t position = json.find(token);
        if (position == std::string::npos)
            return std::string();
        position = json.find(':', position + token.length());
        if (position == std::string::npos)
            return std::string();
        ++position;
        while (position < json.length() && (json[position] == ' ' || json[position] == '\t'))
            ++position;
        if (position >= json.length() || json[position] != '"')
            return std::string();
        ++position;
        std::string value;
        for (; position < json.length(); ++position)
        {
            const char c = json[position];
            if (c == '"')
                break;
            if (c == '\\' && position + 1 < json.length())
            {
                const char escaped = json[++position];
                switch (escaped)
                {
                case 'n': value += '\n'; break;
                case 'r': value += '\r'; break;
                case 't': value += '\t'; break;
                default: value += escaped; break;
                }
            }
            else
                value += c;
        }
        return value;
    }

    const char *FindJsonValue(const std::string &json, const char *key)
    {
        const std::string token = std::string("\"") + key + "\"";
        size_t pos = json.find(token);
        if (pos == std::string::npos)
            return "";
        pos = json.find(':', pos + token.length());
        if (pos == std::string::npos)
            return "";
        const char *value = json.c_str() + pos + 1;
        while (*value == ' ' || *value == '\t' || *value == '\r' || *value == '\n')
            ++value;
        return value;
    }

    unsigned long long ExtractJsonNumber(const std::string &json, const char *key)
    {
        const char *value = FindJsonValue(json, key);
        return *value >= '0' && *value <= '9' ? _strtoui64(value, NULL, 10) : 0;
    }

    void BroadcastNakamaNotification(const char *title, const char *message)
    {
        if (!g_pMatchFramework || !g_pMatchFramework->GetEventsSubscription())
            return;
        KeyValues *event = new KeyValues("OnNakamaNotification");
        event->SetString("title", title && *title ? title : "#L4D360UI_Nakama_NotificationTitle");
        event->SetString("message", message ? message : "");
        g_pMatchFramework->GetEventsSubscription()->BroadcastEvent(event);
    }

    std::string SanitizeChannelPart(const char *value)
    {
        std::string result;
        if (!value)
            return "local";
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(value); *p; ++p)
        {
            const unsigned char c = *p;
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_')
                result += static_cast<char>(c);
            else if (c == '.' || c == ':' || c == '-' || c == '/')
                result += '_';
        }
        if (result.empty())
            result = "local";
        if (result.length() > 48)
            result.resize(48);
        return result;
    }

    std::string ResolveMatchChannelId(const char *mapName)
    {
        if (g_pMatchFramework)
        {
            IMatchSession *matchSession = g_pMatchFramework->GetMatchSession();
            KeyValues *settings = matchSession ? matchSession->GetSessionSettings() : NULL;
            const unsigned long long lobbyId = settings ? settings->GetUint64("system/lobby", 0) : 0;
            if (lobbyId)
                return std::to_string(lobbyId);
        }

        const char *address = "local";
        if (engine && engine->GetNetChannelInfo())
            address = engine->GetNetChannelInfo()->GetAddress();
        return SanitizeChannelPart(address) + "_" + SanitizeChannelPart(mapName);
    }
}

class CNakamaGameEventListener : public CGameEventListener
{
public:
    CNakamaGameEventListener() : m_pOwner(NULL) {}

    void Start(CNakama *owner)
    {
        m_pOwner = owner;
        ListenForGameEvent("terror_survival_record");
        static const char * const events[] = {
            "weapon_fire", "infected_death", "player_death", "player_hurt",
            "heal_success", "pills_used", "adrenaline_used", "defibrillator_used",
            "weapon_given", "revive_success", "round_start", "map_transition",
            "finale_win", "survival_round_start", "scavenge_round_start",
            "gascan_pour_completed", "scavenge_match_finished", "player_now_it",
            "lunge_pounce", "tongue_grab", "jockey_ride", "charger_carry_start"
        };
        for (const char *name : events)
            ListenForGameEvent(name);
    }

    void Stop()
    {
        StopListeningForAllEvents();
        m_pOwner = NULL;
    }

    void FireGameEvent(IGameEvent *event) OVERRIDE
    {
        if (!m_pOwner || !event || !engine || !m_pOwner->CanEarnAchievements() ||
            engine->IsPlayingDemo() || engine->IsHLTV())
            return;
        C_ClientTerrorPlayer *pPlayer = ToClientTerrorPlayer(C_BasePlayer::GetLocalPlayer());
        if (!pPlayer || pPlayer->GetUserID() <= 0)
            return;
        CAchievementMgr *manager = CAchievementMgr::GetInstance();
        if (!manager || !manager->CheckAchievementsEnabled())
            return;
        const int local = pPlayer->GetUserID();
        const char *name = event->GetName();
        const int actor = event->GetInt("userid");
        const int attacker = event->GetInt("attacker");
        const int subject = event->GetInt("subject");
        const bool survivor = pPlayer->IsSurvivor();
        const bool infected = pPlayer->IsZombie();
        CTerrorGameRules *rules = TerrorGameRules();
        const bool versus = rules && rules->IsVersusMode();
        const bool scavenge = rules && rules->IsScavengeMode();
        const bool survival = rules && rules->IsSurvivalMode();
        const char *modeSection = versus ? "Versus" : scavenge ? "Scavenge" : NULL;
        const char *map = engine->GetLevelNameShort();
        auto add = [this](const char *section, const char *counter, int value = 1, bool maximum = false)
        {
            m_pOwner->AddPlayerStat(section, counter, value, maximum);
        };
        auto mapStat = [&](const char *section, const char *counter, int value = 1, bool maximum = false)
        {
            if (!map || !*map)
                return;
            const std::string key = std::string("maps.") + SanitizeChannelPart(map) + "." + counter;
            add(section, key.c_str(), value, maximum);
        };
        if (FStrEq(event->GetName(), "terror_survival_record"))
        {
            C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
            if (!pLocal || pLocal->GetUserID() != event->GetInt("userid") ||
                !m_pOwner->IsAuthenticated())
                return;
            unsigned long long ullSteamID = 0;
#ifndef NO_STEAM
            if (steamapicontext && steamapicontext->SteamUser())
                ullSteamID = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
#endif
            const std::string sBoard = std::string("survival_") + event->GetString("map", "");
            const int ms = event->GetInt("time");
            m_pOwner->RecordSurvivalLeaderboard(sBoard.c_str(), ms, 0, ullSteamID);
            if (ms > 0)
            {
                add("Survival", "rounds_completed");
                add("Survival", "best_time_ms", ms, true);
                mapStat("Survival", "rounds_completed");
                mapStat("Survival", "best_time_ms", ms, true);
                if (ms >= 240000) add("Survival", "bronze_times");
                if (ms >= 420000) add("Survival", "silver_times");
                if (ms >= 600000) add("Survival", "gold_times");
            }
            return;
        }
        if (FStrEq(name, "round_start") && (survivor || infected))
        {
            add("Overview", "rounds_started");
            if (versus) { add("Versus", "halves_started"); mapStat("Versus", "halves_started"); }
            return;
        }
        if (FStrEq(name, "survival_round_start") && survivor && survival)
        {
            add("Survival", "rounds_started");
            mapStat("Survival", "rounds_started");
            return;
        }
        if (FStrEq(name, "scavenge_round_start") && scavenge && (survivor || infected))
        {
            add("Scavenge", "halves_started");
            mapStat("Scavenge", "halves_started");
            return;
        }
        if (FStrEq(name, "scavenge_match_finished") && scavenge && (survivor || infected))
        {
            const int winner = event->GetInt("winners");
            const int team = rules->GetVersusTeamFor(pPlayer->GetTeamNumber());
            add("Scavenge", "matches_completed");
            if (winner == 0) add("Scavenge", "matches_tied");
            else if (winner == team) add("Scavenge", "matches_won");
            else if (winner == 1 || winner == 2) add("Scavenge", "matches_lost");
            return;
        }
        if (survivor && actor == local && FStrEq(name, "weapon_fire"))
        {
            const char *weapon = event->GetString("weapon", "");
            if (*weapon)
            {
                const std::string key = std::string("weapons.") + SanitizeChannelPart(weapon) + ".shots";
                add("Weapons", key.c_str());
            }
        }
        else if (survivor && attacker == local && FStrEq(name, "infected_death"))
        {
            add("Overview", "common_infected_killed");
            // Keep the retail weapon ID where the authoritative death event supplies
            // no classname; do not guess the active weapon after projectile impact.
            static const char *const weapons[] = {
                "unknown", "pistol", "smg", "pumpshotgun", "autoshotgun", "rifle",
                "hunting_rifle", "smg_silenced", "shotgun_chrome", "rifle_desert",
                "sniper_military", "shotgun_spas", "first_aid_kit", "molotov", "pipe_bomb",
                "pain_pills", "gascan", "propanetank", "oxygentank", "melee", "chainsaw",
                "grenade_launcher", "ammo_pack", "adrenaline", "defibrillator", "vomitjar",
                "rifle_ak47", "gnome", "unknown", "unknown", "upgradepack_incendiary",
                "upgradepack_explosive", "pistol_magnum", "smg_mp5", "rifle_sg552",
                "sniper_awp", "sniper_scout", "rifle_m60"
            };
            const int id = event->GetInt("weapon_id");
            if (id > 0 && id < ARRAYSIZE(weapons))
            {
                const std::string key = std::string("weapons.") + weapons[id] + ".common_kills";
                add("Weapons", key.c_str());
            }
        }
        else if (FStrEq(name, "player_death") && survivor && attacker == local)
        {
            const C_ClientTerrorPlayer *victim = ToClientTerrorPlayer(UTIL_PlayerByIndex(engine->GetPlayerForUserID(actor)));
            if (victim && victim->IsZombie())
            {
                add("Overview", "special_infected_killed");
                const char *weapon = event->GetString("weapon", "");
                if (*weapon)
                {
                    const std::string key = std::string("weapons.") + SanitizeChannelPart(weapon) + ".special_kills";
                    add("Weapons", key.c_str());
                }
            }
        }
        else if (survivor && FStrEq(name, "heal_success") && actor == local)
        {
            add("Overview", "first_aid_kits_used");
            if (subject > 0 && subject != local) add("Overview", "teammates_healed");
        }
        else if (survivor && actor == local && FStrEq(name, "pills_used")) add("Overview", "pain_pills_used");
        else if (survivor && actor == local && FStrEq(name, "adrenaline_used")) add("Overview", "adrenaline_used");
        else if (survivor && actor == local && FStrEq(name, "defibrillator_used")) add("Overview", "defibrillators_used");
        else if (survivor && FStrEq(name, "weapon_given") && event->GetInt("giver") == local)
        {
            const int weapon = event->GetInt("weapon");
            if (weapon == TERROR_WEAPON_PAIN_PILLS) add("Overview", "pain_pills_shared");
            if (weapon == TERROR_WEAPON_ADRENALINE) add("Overview", "adrenaline_shared");
        }
        else if (survivor && FStrEq(name, "revive_success") && actor != subject && actor > 0 && subject > 0)
        {
            if (actor == local) add("Overview", "teammates_revived");
            if (subject == local) add("Overview", "revived_by_teammates");
        }
        else if (FStrEq(name, "player_hurt") && attacker == local && actor != local)
        {
            const C_ClientTerrorPlayer *victim = ToClientTerrorPlayer(UTIL_PlayerByIndex(engine->GetPlayerForUserID(actor)));
            const int damage = event->GetInt("dmg_health");
            if (victim && victim->IsSurvivor() && damage > 0)
            {
                if (survivor) add("Overview", "friendly_fire_damage", damage);
                if (infected && modeSection) add(modeSection, "survivor_damage", damage);
            }
        }
        else if (survivor && scavenge && actor == local && FStrEq(name, "gascan_pour_completed"))
        {
            add("Scavenge", "gas_cans_poured");
            mapStat("Scavenge", "gas_cans_poured");
        }
        else if (infected && modeSection)
        {
            if (FStrEq(name, "player_now_it") && attacker == local && event->GetBool("by_boomer"))
                add(modeSection, "boomer.survivors_vomited_on");
            else if (actor == local && FStrEq(name, "lunge_pounce")) add(modeSection, "hunter.successful_pounces");
            else if (actor == local && FStrEq(name, "tongue_grab")) add(modeSection, "smoker.survivors_caught");
            else if (actor == local && FStrEq(name, "jockey_ride")) add(modeSection, "jockey.successful_rides");
            else if (actor == local && FStrEq(name, "charger_carry_start")) add(modeSection, "charger.survivors_carried");
        }
    }

private:
    CNakama *m_pOwner;
};

struct CNakama::Implementation_t
{
    struct AchievementState
    {
        int id;
        std::string name;
        int count;
        int goal;
        bool achieved;
        unsigned int unlockTime;
        std::string version;
    };

    struct PendingChatMessage
    {
        std::string channelName;
        std::string content;
    };

    Nakama::NClientPtr m_pClient;
    Nakama::NSessionPtr m_pSession;
    Nakama::NRtClientPtr m_pRealtimeClient;
    Nakama::NRtDefaultClientListener m_RealtimeListener;
    CNakamaGameEventListener m_GameEventListener;
    std::map<int, AchievementState> m_mapQueuedAchievements;
    std::set<int> m_setPendingAchievements;
    std::map<int, AchievementState> m_mapLoadedAchievements;
    std::map<int, std::string> m_mapAchievementVersions;
    bool m_bAchievementsReady = false;
    bool m_bAchievementsLoading = false;
    bool m_bProfileRevoked = false;
    std::string m_sProfileUserID;
    unsigned int m_nSessionGeneration = 0;
    unsigned int m_nAccessGeneration = 0;
    int m_nMultiplayerAccess = 0;
    int m_nSuspensionMinutes = 0;
    std::string m_sSanctionReason;
    double m_flAccessValidUntil = 0.0;
    double m_flNextAccessQuery = 0.0;
    bool m_bAccessPending = false;
    float m_flNextAchievementLoad = 0.0f;
    float m_flNextHonoraryCheck = 0.0f;
    bool m_bHonoraryChecked = false;
    std::vector<PendingChatMessage> m_vecPendingChatMessages;
    std::map<std::string, std::string> m_mapJoinedChannels;
    std::string m_sJoiningChannel;
    bool m_bChatWritePending = false;
    unsigned int m_nChatGeneration = 0;
    bool m_bConsentGranted = false;
    bool m_bPromptRequested = false;
    bool m_bInitialized = false;
    bool m_bLocalTransport = false;
    bool m_bAuthenticating = false;
    bool m_bLoginFailureShown = false;
    float m_flRetryAuthenticationTime = 0.0f;
    float m_flRetryWriteTime = 0.0f;
    float m_flRetryChatTime = 0.0f;
    float m_flRetrySocketTime = 0.0f;
    bool m_bProfilePending = false;
    float m_flNextProfileUpdate = 0.0f;
    std::string m_sSyncedSteamName;
    unsigned long long m_ullSyncedSteamID = 0;
    unsigned long long m_ullAuthenticationSteamID = 0;
    unsigned int m_nLeaderboardQuery = 0;
    int m_nLeaderboardStatus = -1;
    std::string m_sLeaderboard;
    std::vector<NakamaLeaderboardEntry_t> m_vecLeaderboard;
    std::vector<std::string> m_vecLeaderboardOwners;
    struct StatCounter_t
    {
        int value = 0;
        bool maximum = false;
    };
    typedef std::map<std::pair<std::string, std::string>, StatCounter_t> StatMap_t;
    StatMap_t m_mapStats;
    std::string m_sStatsBatch;
    std::string m_sStatsRun;
    unsigned int m_nStatsSequence = 0;
    bool m_bStatsPending = false;
    float m_flNextStatsWrite = 0.0f;

    void FlushStats()
    {
        if (!m_bAchievementsReady || !m_pClient || !m_pSession || !m_ullSyncedSteamID ||
            m_bStatsPending || Plat_FloatTime() < m_flNextStatsWrite)
            return;
        if (m_sStatsBatch.empty())
        {
            if (m_mapStats.empty())
                return;
            if (m_sStatsRun.empty())
            {
                try
                {
                    std::random_device random;
                    static const char hex[] = "0123456789abcdef";
                    for (int i = 0; i < 32; ++i)
                        m_sStatsRun += hex[random() & 15];
                }
                catch (const std::exception &)
                {
                    m_sStatsRun.clear();
                    m_flNextStatsWrite = Plat_FloatTime() + 30.0f;
                    return;
                }
            }
            std::string payload = "{\"steam_id\":\"" + std::to_string(m_ullSyncedSteamID) +
                "\",\"run\":\"" + m_sStatsRun + "\",\"sequence\":" +
                std::to_string(++m_nStatsSequence) + ",\"sent_at\":" +
                std::to_string(std::time(NULL)) + ",\"counters\":[";
            bool first = true;
            for (auto it = m_mapStats.begin(); it != m_mapStats.end();)
            {
                if (!first) payload += ",";
                first = false;
                payload += "{\"section\":\"" + EscapeJsonString(it->first.first.c_str()) +
                    "\",\"name\":\"" + EscapeJsonString(it->first.second.c_str()) +
                    "\",\"value\":" + std::to_string(it->second.value) +
                    ",\"maximum\":" + (it->second.maximum ? "true}" : "false}");
                it = m_mapStats.erase(it);
                // Keep requests bounded even with many community maps.
                if (payload.size() >= 24000)
                    break;
            }
            payload += "]}";
            m_sStatsBatch.swap(payload);
        }
        m_bStatsPending = true;
        const unsigned int generation = m_nSessionGeneration;
        try
        {
            m_pClient->rpc(m_pSession, "submit_player_statistics", std::optional<std::string>(m_sStatsBatch),
                [this, generation](const Nakama::NRpc &)
                {
                    if (generation != m_nSessionGeneration) return;
                    m_bStatsPending = false;
                    m_sStatsBatch.clear();
                    m_flNextStatsWrite = Plat_FloatTime() + 10.0f;
                },
                [this, generation](const Nakama::NError &error)
                {
                    if (generation != m_nSessionGeneration) return;
                    m_bStatsPending = false;
                    m_flNextStatsWrite = Plat_FloatTime() + 15.0f;
                    Warning("[Nakama] Statistics synchronization failed: %s\n", error.message.c_str());
                });
        }
        catch (const std::exception &error)
        {
            m_bStatsPending = false;
            m_flNextStatsWrite = Plat_FloatTime() + 15.0f;
            Warning("[Nakama] Could not queue statistics: %s\n", error.what());
        }
    }

    void OnLeaderboardRecords(unsigned int nRequest, Nakama::NLeaderboardRecordListPtr pRecords, bool bOwners)
    {
        if (nRequest != m_nLeaderboardQuery || !m_pSession)
            return;
        m_vecLeaderboard.clear();
        if (pRecords)
        {
            const auto &records = bOwners ? pRecords->ownerRecords : pRecords->records;
            for (const auto &record : records)
            {
                if (record.rank <= 0 || record.rank > INT_MAX || record.score <= 0 || record.score > INT_MAX)
                    continue;
                NakamaLeaderboardEntry_t row = {};
                row.m_nRank = static_cast<int>(record.rank);
                row.m_nScore = static_cast<int>(record.score);
                row.m_bLocalPlayer = record.ownerId == m_pSession->getUserId();
                const std::string sSteamID = ExtractJsonString(record.metadata, "steam_id");
                if (!sSteamID.empty())
                    row.m_ullSteamID = _strtoui64(sSteamID.c_str(), NULL, 10);
                Q_strncpy(row.m_szName, record.username.empty() ? "Player" : record.username.c_str(), sizeof(row.m_szName));
                m_vecLeaderboard.push_back(row);
            }
        }
        m_nLeaderboardStatus = 1;
    }

    void OnLeaderboardError(unsigned int nRequest, const Nakama::NError &error)
    {
        if (nRequest != m_nLeaderboardQuery)
            return;
        m_nLeaderboardStatus = error.code == Nakama::ErrorCode::NotFound ? 1 : -1;
        if (m_nLeaderboardStatus < 0)
            Warning("[Nakama] Leaderboard query failed: %s\n", error.message.c_str());
    }

    void QueryLeaderboardFriends(unsigned int nRequest)
    {
#ifndef NO_STEAM
        std::string payload = "{\"steam_ids\":[";
        if (steamapicontext && steamapicontext->SteamFriends())
        {
            ISteamFriends *friends = steamapicontext->SteamFriends();
            const int count = MIN(1000, friends->GetFriendCount(k_EFriendFlagImmediate));
            bool first = true;
            for (int i = 0; i < count; ++i)
            {
                const CSteamID id = friends->GetFriendByIndex(i, k_EFriendFlagImmediate);
                if (!id.IsValid()) continue;
                if (!first) payload += ",";
                first = false;
                payload += "\"" + std::to_string(id.ConvertToUint64()) + "\"";
            }
        }
        payload += "]}";
        m_pClient->rpc(m_pSession, "resolve_friend_profiles", std::optional<std::string>(payload),
            [this, nRequest](const Nakama::NRpc &response)
            {
                if (nRequest != m_nLeaderboardQuery || !m_pSession) return;
                const std::string owners = ExtractJsonString(response.payload, "owners");
                size_t start = 0;
                while (start < owners.size() && m_vecLeaderboardOwners.size() < 100)
                {
                    const size_t end = owners.find(',', start);
                    const std::string owner = owners.substr(start, end == std::string::npos ? end : end - start);
                    if (owner.size() == 36 && owner != m_pSession->getUserId()) m_vecLeaderboardOwners.push_back(owner);
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
                m_pClient->listLeaderboardRecords(m_pSession, m_sLeaderboard, m_vecLeaderboardOwners, 1, std::nullopt,
                    [this, nRequest](Nakama::NLeaderboardRecordListPtr records)
                    { OnLeaderboardRecords(nRequest, records, true); },
                    [this, nRequest](const Nakama::NError &error)
                    { OnLeaderboardError(nRequest, error); });
            },
            [this, nRequest](const Nakama::NError &error)
            { OnLeaderboardError(nRequest, error); });
#else
        m_nLeaderboardStatus = -1;
#endif
    }

    void UpdatePlayerProfile()
    {
#ifndef NO_STEAM
        if (!m_bConsentGranted || !m_pClient || !m_pSession || m_pSession->isExpired() ||
            m_bProfilePending || Plat_FloatTime() < m_flNextProfileUpdate)
            return;
        m_flNextProfileUpdate = Plat_FloatTime() + 10.0f;
        if (!steamapicontext || !steamapicontext->SteamUser() || !steamapicontext->SteamFriends())
            return;
        const CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();
        if (!steamID.IsValid())
            return;
        const unsigned long long ullSteamID = steamID.ConvertToUint64();
        const char *pszName = steamapicontext->SteamFriends()->GetPersonaName();
        if (!pszName || !*pszName)
            return;
        const std::string sName(pszName);
        if (m_ullSyncedSteamID == ullSteamID && m_sSyncedSteamName == sName)
            return;
        const std::string sPayload = "{\"steam_id\":\"" + std::to_string(ullSteamID) +
            "\",\"steam_name\":\"" + EscapeJsonString(pszName) + "\"}";
        const Nakama::NSessionPtr pSession = m_pSession;
        m_bProfilePending = true;
        try
        {
            m_pClient->rpc(m_pSession, "sync_player_profile", std::optional<std::string>(sPayload),
                [this, pSession, ullSteamID, sName](const Nakama::NRpc &)
                {
                    if (m_pSession != pSession)
                        return;
                    m_bProfilePending = false;
                    m_ullSyncedSteamID = ullSteamID;
                    m_sSyncedSteamName = sName;
                    Msg("[Nakama] Player profile synchronized.\n");
                },
                [this, pSession](const Nakama::NError &error)
                {
                    if (m_pSession != pSession)
                        return;
                    m_bProfilePending = false;
                    m_flNextProfileUpdate = Plat_FloatTime() + 30.0f;
                    Warning("[Nakama] Profile update failed: %s\n", error.message.c_str());
                });
        }
        catch (const std::exception &error)
        {
            m_bProfilePending = false;
            m_flNextProfileUpdate = Plat_FloatTime() + 30.0f;
            Warning("[Nakama] Could not queue profile update: %s\n", error.what());
        }
#endif
    }

    void ConnectRealtime(CNakama *owner)
    {
        if (!m_pClient || !m_pSession || m_pRealtimeClient)
            return;
        try
        {
            m_pRealtimeClient = m_pClient->createRtClient();
            if (!m_pRealtimeClient)
            {
                Warning("[Nakama] Realtime client factory returned null. Chat persistence is unavailable.\n");
                return;
            }

            m_RealtimeListener.setConnectCallback([this]()
            {
                Msg("[Nakama] Realtime chat connected.\n");
                FlushChatMessages();
            });
            m_RealtimeListener.setDisconnectCallback([this](const Nakama::NRtClientDisconnectInfo &)
            {
                ResetChatTransport();
                m_flRetrySocketTime = Plat_FloatTime() + 5.0f;
                Warning("[Nakama] Realtime chat disconnected; reconnecting.\n");
            });
            m_RealtimeListener.setErrorCallback([](const Nakama::NRtError &error)
            {
                Warning("[Nakama] Realtime error: %s\n", error.message.c_str());
            });
            m_RealtimeListener.setNotificationsCallback([](const Nakama::NNotificationList &notifications)
            {
                for (size_t i = 0; i < notifications.notifications.size(); ++i)
                {
                    const Nakama::NNotification &notification = notifications.notifications[i];
                    std::string message = ExtractJsonString(notification.content, "message");
                    if (message.empty())
                        message = notification.content;
                    BroadcastNakamaNotification(notification.subject.c_str(), message.c_str());
                }
            });
            m_RealtimeListener.setChannelMessageCallback([](const Nakama::NChannelMessage &message)
            {
                // Reserved server-originated system message code. Ordinary chat remains in Source HUD.
                if (message.code == 1001)
                {
                    std::string title = ExtractJsonString(message.content, "title");
                    std::string body = ExtractJsonString(message.content, "message");
                    if (!body.empty())
                        BroadcastNakamaNotification(title.empty() ? "#L4D360UI_Nakama_NotificationTitle" : title.c_str(), body.c_str());
                }
            });

            m_pRealtimeClient->setListener(&m_RealtimeListener);
            m_pRealtimeClient->connect(m_pSession, true, Nakama::NRtClientProtocol::Protobuf);
        }
        catch (const std::exception &error)
        {
            Warning("[Nakama] Could not start realtime chat: %s\n", error.what());
            m_pRealtimeClient.reset();
        }
    }

    void ResetChatTransport()
    {
        ++m_nChatGeneration;
        m_mapJoinedChannels.clear();
        m_sJoiningChannel.clear();
        // A disconnected write may already have been committed. Do not replay
        // an ambiguous acknowledgement and create duplicate chat history.
        if (m_bChatWritePending && !m_vecPendingChatMessages.empty())
            m_vecPendingChatMessages.erase(m_vecPendingChatMessages.begin());
        m_bChatWritePending = false;
    }

    void EnsureChatChannel(const std::string &channelName)
    {
        if (!m_pRealtimeClient || !m_pRealtimeClient->isConnected() || channelName.empty() ||
            m_mapJoinedChannels.find(channelName) != m_mapJoinedChannels.end() ||
            !m_sJoiningChannel.empty())
            return;

        m_sJoiningChannel = channelName;
        const unsigned int nGeneration = m_nChatGeneration;
        try
        {
            // Never move an SDK-owned std::string out of a future into Source's
            // tier0 allocator. Copy borrowed data while the SDK owns it.
            m_pRealtimeClient->joinChat(channelName, Nakama::NChannelType::ROOM, true, false,
                [this, nGeneration](Nakama::NChannelPtr pChannel)
                {
                    if (nGeneration != m_nChatGeneration)
                        return;
                    if (pChannel && !pChannel->id.empty())
                        m_mapJoinedChannels[m_sJoiningChannel].assign(pChannel->id.data(), pChannel->id.size());
                    else
                        m_flRetryChatTime = Plat_FloatTime() + 5.0f;
                    m_sJoiningChannel.clear();
                },
                [this, nGeneration](const Nakama::NRtError &error)
                {
                    if (nGeneration != m_nChatGeneration)
                        return;
                    Warning("[Nakama] Chat channel join failed: %s\n", error.message.c_str());
                    m_sJoiningChannel.clear();
                    m_flRetryChatTime = Plat_FloatTime() + 5.0f;
                });
        }
        catch (const std::exception &error)
        {
            Warning("[Nakama] Could not join chat channel %s: %s\n", channelName.c_str(), error.what());
            m_sJoiningChannel.clear();
            m_flRetryChatTime = Plat_FloatTime() + 5.0f;
        }
    }

    void QueueChatMessage(const std::string &channelName, const std::string &content)
    {
        if (!m_pSession || m_pSession->isExpired() || channelName.empty() || content.empty() ||
            m_vecPendingChatMessages.size() >= 64)
            return;
        PendingChatMessage pending;
        pending.channelName = channelName;
        pending.content = content;
        m_vecPendingChatMessages.push_back(std::move(pending));
        FlushChatMessages();
    }

    void FlushChatMessages()
    {
        if (!m_pRealtimeClient || !m_pRealtimeClient->isConnected() || Plat_FloatTime() < m_flRetryChatTime ||
            m_bChatWritePending || m_vecPendingChatMessages.empty())
            return;
        const PendingChatMessage &message = m_vecPendingChatMessages.front();
        const auto channel = m_mapJoinedChannels.find(message.channelName);
        if (channel == m_mapJoinedChannels.end())
        {
            EnsureChatChannel(message.channelName);
            return;
        }
        // Local copies keep parameters alive even if the SDK completes inline.
        const std::string sChannelID = channel->second;
        const std::string sContent = message.content;
        const unsigned int nGeneration = m_nChatGeneration;
        m_bChatWritePending = true;
        try
        {
            m_pRealtimeClient->writeChatMessage(sChannelID, sContent,
                [this, nGeneration](const Nakama::NChannelMessageAck &)
                {
                    if (nGeneration != m_nChatGeneration || !m_bChatWritePending)
                        return;
                    m_bChatWritePending = false;
                    if (!m_vecPendingChatMessages.empty())
                        m_vecPendingChatMessages.erase(m_vecPendingChatMessages.begin());
                    DevMsg("[Nakama] Chat message saved.\n");
                },
                [this, nGeneration](const Nakama::NRtError &error)
                {
                    if (nGeneration != m_nChatGeneration || !m_bChatWritePending)
                        return;
                    Warning("[Nakama] Chat save failed: %s\n", error.message.c_str());
                    m_bChatWritePending = false;
                    if (!m_vecPendingChatMessages.empty())
                        m_vecPendingChatMessages.erase(m_vecPendingChatMessages.begin());
                    m_flRetryChatTime = Plat_FloatTime() + 5.0f;
                });
        }
        catch (const std::exception &error)
        {
            Warning("[Nakama] Could not queue chat message: %s\n", error.what());
            m_bChatWritePending = false;
            m_flRetryChatTime = Plat_FloatTime() + 5.0f;
        }
    }

    void Authenticate(CNakama *owner)
    {
        if (!m_pClient || m_pSession || m_bAuthenticating || Plat_FloatTime() < m_flRetryAuthenticationTime)
            return;

        const unsigned long long steamID = GetCurrentSteamID();
        if (!steamID)
        {
            m_flRetryAuthenticationTime = Plat_FloatTime() + 5.0f;
            return;
        }
        std::string proof;
        if (!m_bLocalTransport || !ReadLocalProfileProof(proof))
        {
            m_flRetryAuthenticationTime = Plat_FloatTime() + 30.0f;
            Warning("[Nakama] Local profile authentication is not provisioned. Start the private local service. Public servers require verified identity authentication.\n");
            return;
        }

        m_ullAuthenticationSteamID = steamID;
        m_bAuthenticating = true;
        m_pClient->authenticateCustom(
            std::string("steam-local-") + std::to_string(steamID),
            "",
            m_sProfileUserID.empty(),
            {{"local_proof", proof}},
            [this, owner](Nakama::NSessionPtr authenticatedSession)
            {
                if (authenticatedSession && !m_sProfileUserID.empty() &&
                    authenticatedSession->getUserId() != m_sProfileUserID)
                {
                    m_bAuthenticating = false;
                    m_bProfileRevoked = true;
                    m_bAchievementsReady = false;
                    return;
                }
                m_pSession = authenticatedSession;
                m_bAuthenticating = false;
                m_flRetryAuthenticationTime = 0.0f;
                if (m_pSession)
                {
                    m_sProfileUserID.assign(m_pSession->getUserId().data(), m_pSession->getUserId().size());
                    Msg("[Nakama] Authenticated player profile (%s).\n", m_pSession->getUserId().c_str());
                    m_bLoginFailureShown = false;
                    m_bProfilePending = false;
                    m_flNextProfileUpdate = 0.0f;
                    m_ullSyncedSteamID = 0;
                    m_sSyncedSteamName.clear();
                    UpdatePlayerProfile();
                    m_GameEventListener.Stop();
                    m_GameEventListener.Start(owner);
                    ConnectRealtime(owner);
                }
            },
            [this](const Nakama::NError &error)
            {
                m_bAuthenticating = false;
                if (!m_sProfileUserID.empty() && error.code == Nakama::ErrorCode::NotFound)
                {
                    m_bProfileRevoked = true;
                    m_bAchievementsReady = false;
                    return;
                }
                m_flRetryAuthenticationTime = Plat_FloatTime() + 30.0f;
                Warning("[Nakama] Authentication failed: %s. Retrying in 30 seconds.\n", error.message.c_str());
                if (!m_bLoginFailureShown)
                {
                    BroadcastNakamaNotification("#L4D360UI_Nakama_ConnectionFailedTitle",
                        "#L4D360UI_Nakama_ConnectionFailedText");
                    m_bLoginFailureShown = true;
                }
            });
    }

    void ClearAchievementState()
    {
        CAchievementMgr *manager = CAchievementMgr::GetInstance();
        if (!manager)
            return;
        CUtlMap<int, CBaseAchievement *> &achievements = manager->GetAchievements(STEAM_PLAYER_SLOT);
        FOR_EACH_MAP(achievements, index)
        {
            CBaseAchievement *achievement = achievements[index];
            if (!achievement) continue;
            achievement->SetAchieved(false);
            achievement->SetCount(0);
            achievement->SetUnlockTime(0);
            if (achievement->HasComponents()) achievement->SetComponentBits(0);
        }
        if (IGameEvent *event = gameeventmanager->CreateEvent("achievement_info_loaded"))
            gameeventmanager->FireEventClientSide(event);
    }

    std::string GetAchievementVersion(int id) const
    {
        const auto version = m_mapAchievementVersions.find(id);
        return version == m_mapAchievementVersions.end() ? "*" : version->second;
    }

    void CompleteAchievementLoad()
    {
        CAchievementMgr *manager = CAchievementMgr::GetInstance();
        m_bAchievementsLoading = false;
        if (!manager)
        {
            m_flNextAchievementLoad = Plat_FloatTime() + 5.0f;
            return;
        }

        const bool initial = !m_bAchievementsReady;
        bool changed = initial;
        m_mapAchievementVersions.clear();
        CUtlMap<int, CBaseAchievement *> &achievements = manager->GetAchievements(STEAM_PLAYER_SLOT);
        FOR_EACH_MAP(achievements, index)
        {
            CBaseAchievement *achievement = achievements[index];
            if (!achievement || !achievement->IsAvailable())
                continue;
            const int id = achievement->GetAchievementID();
            auto stored = m_mapLoadedAchievements.find(id);
            auto pending = m_mapQueuedAchievements.find(id);
            const AchievementState *pState = stored == m_mapLoadedAchievements.end() ? NULL : &stored->second;
            const std::string serverVersion = pState ? pState->version : "*";
            if (pState)
                m_mapAchievementVersions[id] = serverVersion;
            if (pending != m_mapQueuedAchievements.end())
            {
                // Pending gameplay is retained only if the server object is
                // unchanged. A reset/deletion wins over obsolete local progress.
                if (pending->second.version == serverVersion)
                    pState = &pending->second;
                else
                    m_mapQueuedAchievements.erase(pending);
            }
            const bool achieved = pState && pState->achieved;
            const int count = pState ? MIN(pState->count, achievement->GetGoal()) : 0;
            const unsigned int unlock = pState ? pState->unlockTime : 0;
            changed |= achievement->IsAchieved() != achieved || achievement->GetCount() != count ||
                achievement->GetUnlockTime() != unlock;
            achievement->SetAchieved(achieved);
            achievement->SetCount(count);
            achievement->SetUnlockTime(unlock);
            if (!pState && achievement->HasComponents()) achievement->SetComponentBits(0);
        }
#undef CreateEvent
        m_mapLoadedAchievements.clear();
        m_bAchievementsReady = true;
        m_flNextAchievementLoad = Plat_FloatTime() + 15.0f;
        if (changed)
        {
            if (IGameEvent *event = gameeventmanager->CreateEvent("achievement_info_loaded"))
                gameeventmanager->FireEventClientSide(event);
            Msg("[Nakama] Achievement profile loaded from the server.\n");
        }
    }

    void LoadAchievementPage(const std::string &cursor, unsigned int nGeneration)
    {
        m_pClient->listUsersStorageObjects(m_pSession, "Achievements",
            m_pSession->getUserId(), 100, cursor.empty() ? std::nullopt : std::optional<std::string>(cursor),
            [this, nGeneration](Nakama::NStorageObjectListPtr pList)
            {
                if (nGeneration != m_nSessionGeneration || !m_pSession)
                    return;
                CAchievementMgr *manager = CAchievementMgr::GetInstance();
                if (!pList || !manager)
                {
                    m_bAchievementsLoading = false;
                    m_flNextAchievementLoad = Plat_FloatTime() + 10.0f;
                    return;
                }
                if (pList && manager)
                {
                    for (const auto &object : pList->objects)
                    {
                        const auto id = ExtractJsonNumber(object.value, "id");
                        if (!id || id > INT_MAX)
                            continue;
                        CBaseAchievement *pAchievement = manager->GetAchievementByID(static_cast<int>(id), STEAM_PLAYER_SLOT);
                        if (!pAchievement || !pAchievement->IsAvailable() ||
                            ExtractJsonString(object.value, "name") != pAchievement->GetName() ||
                            ExtractJsonNumber(object.value, "goal") != static_cast<unsigned int>(pAchievement->GetGoal()))
                            continue;
                        AchievementState state;
                        state.id = static_cast<int>(id);
                        state.name = pAchievement->GetName();
                        state.goal = pAchievement->GetGoal();
                        const auto count = ExtractJsonNumber(object.value, "count");
                        state.count = static_cast<int>(MIN(count, static_cast<unsigned long long>(state.goal)));
                        state.achieved = !Q_strncmp(FindJsonValue(object.value, "achieved"), "true", 4);
                        if (state.achieved)
                            state.count = state.goal;
                        state.unlockTime = static_cast<unsigned int>(ExtractJsonNumber(object.value, "unlock_time"));
                        state.version.assign(object.version.data(), object.version.size());
                        if (state.version.empty()) continue;
                        auto old = m_mapLoadedAchievements.find(state.id);
                        if (old == m_mapLoadedAchievements.end() ||
                            (!old->second.achieved && (state.achieved || state.count >= old->second.count)))
                            m_mapLoadedAchievements[state.id] = state;
                    }
                    if (!pList->cursor.empty())
                    {
                        const std::string next(pList->cursor.data(), pList->cursor.size());
                        LoadAchievementPage(next, nGeneration);
                        return;
                    }
                }
                CompleteAchievementLoad();
            },
            [this, nGeneration](const Nakama::NError &error)
            {
                if (nGeneration != m_nSessionGeneration)
                    return;
                m_bAchievementsLoading = false;
                m_flNextAchievementLoad = Plat_FloatTime() + 10.0f;
                if (error.code == Nakama::ErrorCode::NotFound || error.code == Nakama::ErrorCode::PermissionDenied ||
                    error.code == Nakama::ErrorCode::Unauthenticated)
                {
                    m_bAchievementsReady = false;
                    m_bProfileRevoked = true;
                }
                Warning("[Nakama] Achievement profile read failed: %s\n", error.message.c_str());
            });
    }

    void LoadAchievements()
    {
        if (!m_pClient || !m_pSession || !m_ullSyncedSteamID || m_bProfileRevoked ||
            m_bAchievementsLoading || !m_setPendingAchievements.empty() ||
            Plat_FloatTime() < m_flNextAchievementLoad)
            return;
        m_mapLoadedAchievements.clear();
        m_bAchievementsLoading = true;
        const unsigned int generation = m_nSessionGeneration;
        const std::string payload = "{\"steam_id\":\"" + std::to_string(m_ullSyncedSteamID) + "\"}";
        m_pClient->rpc(m_pSession, "profile_status", std::optional<std::string>(payload),
            [this, generation](const Nakama::NRpc &response)
            {
                if (generation != m_nSessionGeneration) return;
                if (!Q_strncmp(FindJsonValue(response.payload, "active"), "false", 5))
                {
                    m_bAchievementsLoading = false;
                    m_bAchievementsReady = false;
                    m_bProfileRevoked = true;
                    return;
                }
                if (Q_strncmp(FindJsonValue(response.payload, "active"), "true", 4))
                {
                    m_bAchievementsLoading = false;
                    m_flNextAchievementLoad = Plat_FloatTime() + 10.0f;
                    return;
                }
                LoadAchievementPage("", generation);
            },
            [this, generation](const Nakama::NError &error)
            {
                if (generation != m_nSessionGeneration) return;
                m_bAchievementsLoading = false;
                m_flNextAchievementLoad = Plat_FloatTime() + 10.0f;
                if (error.code == Nakama::ErrorCode::NotFound || error.code == Nakama::ErrorCode::PermissionDenied ||
                    (error.code == Nakama::ErrorCode::Unauthenticated && m_pSession && !m_pSession->isExpired()))
                {
                    m_bAchievementsReady = false;
                    m_bProfileRevoked = true;
                }
                Warning("[Nakama] Profile status unavailable: %s\n", error.message.c_str());
            });
    }

    void FlushWrites()
    {
        if (!m_pClient || !m_pSession || !m_ullSyncedSteamID || !m_bAchievementsReady ||
            m_bAchievementsLoading || m_bProfileRevoked || m_pSession->isExpired() ||
            Plat_FloatTime() >= m_flNextAchievementLoad || Plat_FloatTime() < m_flRetryWriteTime)
            return;

        for (std::map<int, AchievementState>::iterator it = m_mapQueuedAchievements.begin(); it != m_mapQueuedAchievements.end();)
        {
            if (m_setPendingAchievements.find(it->first) != m_setPendingAchievements.end() || m_setPendingAchievements.size() >= 8)
            {
                ++it;
                continue;
            }

            const AchievementState state = it->second;
            const unsigned long long steamId = m_ullSyncedSteamID;

            std::string payload;
            payload.reserve(256);
            payload += "{\"id\":" + std::to_string(state.id);
            payload += ",\"name\":\"" + EscapeJsonString(state.name.c_str()) + "\",\"count\":";
            payload += std::to_string(state.count);
            payload += ",\"goal\":" + std::to_string(state.goal);
            payload += ",\"achieved\":" + std::string(state.achieved ? "true" : "false");
            payload += ",\"unlock_time\":" + std::to_string(state.unlockTime);
            payload += ",\"base_version\":\"" + EscapeJsonString(state.version.c_str()) + "\"";
            payload += ",\"steam_id\":\"" + std::to_string(steamId) + "\"}";

            try
            {
                m_setPendingAchievements.insert(state.id);
                ++it;
                const int id = state.id, count = state.count;
                const bool achieved = state.achieved;
                const unsigned int generation = m_nSessionGeneration;
                m_pClient->rpc(m_pSession, "save_achievement", std::optional<std::string>(payload),
                    [this, id, count, achieved, generation](const Nakama::NRpc &response)
                    {
                        if (generation != m_nSessionGeneration)
                            return;
                        m_setPendingAchievements.erase(id);
                        auto pending = m_mapQueuedAchievements.find(id);
                        const std::string status = ExtractJsonString(response.payload, "status");
                        const std::string version = ExtractJsonString(response.payload, "version");
                        if (status != "saved" || version.empty())
                        {
                            // A stale write must not resurrect a deleted row.
                            if (pending != m_mapQueuedAchievements.end()) m_mapQueuedAchievements.erase(pending);
                            m_bAchievementsReady = false;
                            m_flNextAchievementLoad = 0.0f;
                            return;
                        }
                        m_mapAchievementVersions[id] = version;
                        if (pending != m_mapQueuedAchievements.end() &&
                            pending->second.count <= count && pending->second.achieved == achieved)
                            m_mapQueuedAchievements.erase(pending);
                        else if (pending != m_mapQueuedAchievements.end())
                            pending->second.version = version;
                    },
                    [this, id, generation](const Nakama::NError &error)
                    {
                        if (generation != m_nSessionGeneration)
                            return;
                        m_setPendingAchievements.erase(id);
                        m_flRetryWriteTime = Plat_FloatTime() + 5.0f;
                        Warning("[Nakama] Achievement %d save failed: %s. Retrying.\n",
                            id, error.message.c_str());
                    });
            }
            catch (const std::exception &error)
            {
                m_setPendingAchievements.erase(state.id);
                Warning("[Nakama] Could not queue achievement %d: %s\n", state.id, error.what());
                m_flRetryWriteTime = Plat_FloatTime() + 5.0f;
                return;
            }
        }
    }
};

CNakama::CNakama() : m_pImpl(new Implementation_t) {}
CNakama::~CNakama() { Shutdown(); }

CNakama &CNakama::GetInstance()
{
    static CNakama instance;
    return instance;
}

bool CNakama::GetAppDataFilePath(const char *fileName, char *outPath, int outPathSize)
{
    if (!fileName || !*fileName || !outPath || outPathSize <= 0 ||
        strchr(fileName, '\\') || strchr(fileName, '/') || strstr(fileName, ".."))
        return false;

    char appData[MAX_PATH];
    const DWORD length = GetEnvironmentVariableA("APPDATA", appData, sizeof(appData));
    if (!length || length >= sizeof(appData))
        return false;

    char directory[MAX_PATH];
    Q_snprintf(directory, sizeof(directory), "%s\\Left 4 Dead 3", appData);
    if (!CreateDirectoryA(directory, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    const DWORD attributes = GetFileAttributesA(directory);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;

    const int written = Q_snprintf(outPath, outPathSize, "%s\\%s", directory, fileName);
    return written > 0 && written < outPathSize;
}

bool CNakama::Init()
{
    const int consent = ReadConsent();
    if (consent < 0)
    {
        if (!m_pImpl->m_bPromptRequested && engine)
        {
            m_pImpl->m_bPromptRequested = true;
            engine->ClientCmd_Unrestricted("ui_nakama_prompt\n");
        }
        return false;
    }
    m_pImpl->m_bConsentGranted = consent == 1;
    if (!m_pImpl->m_bConsentGranted)
        return false;
    if (!nakama_enabled.GetBool())
        return false;
    if (m_pImpl->m_pClient)
        return true;

    Nakama::NClientParameters parameters;
    parameters.host = nakama_host.GetString();
    parameters.port = nakama_port.GetInt();
    parameters.serverKey = NAKAMA_PUBLIC_SERVER_KEY;
    parameters.ssl = nakama_ssl.GetBool();
    parameters.timeout = std::chrono::seconds(8);
    m_pImpl->m_bLocalTransport = parameters.host == "127.0.0.1" && parameters.port == 7350;

    try
    {
        m_pImpl->m_pClient = Nakama::createDefaultClient(parameters);
    }
    catch (const std::exception &error)
    {
        Warning("[Nakama] Client creation failed: %s\n", error.what());
        return false;
    }

    if (!m_pImpl->m_pClient)
    {
        Warning("[Nakama] Client factory returned null.\n");
        return false;
    }

    m_pImpl->m_pClient->setErrorCallback([](const Nakama::NError &error)
    {
        Warning("[Nakama] Request failed: %s\n", error.message.c_str());
    });
    m_pImpl->m_bInitialized = true;
    m_pImpl->Authenticate(this);
    Msg("[Nakama] Client initialized for %s:%d.\n", parameters.host.c_str(), parameters.port);
    return true;
}

void CNakama::Update()
{
    if (!m_pImpl->m_pClient)
        return;

    // Never pump a previous account's queued writes after a Steam user switch.
    // A transient Steam disconnect merely pauses this profile.
    const unsigned long long steamID = GetCurrentSteamID();
    if (!steamID)
        return;
    if (m_pImpl->m_ullAuthenticationSteamID &&
        steamID != m_pImpl->m_ullAuthenticationSteamID)
    {
        Warning("[Nakama] Steam account changed; disconnecting the previous online profile.\n");
        m_pImpl->ClearAchievementState();
        Shutdown();
        Init();
        return;
    }

    m_pImpl->m_pClient->tick();
    if (m_pImpl->m_bProfileRevoked)
    {
        m_pImpl->ClearAchievementState();
        Shutdown();
        Warning("[Nakama] Profile removed or unlinked. Local progress cleared; reconnect explicitly to create a new profile.\n");
        return;
    }
    if (m_pImpl->m_pSession && m_pImpl->m_pSession->isExpired())
    {
        if (m_pImpl->m_pRealtimeClient)
        {
            m_pImpl->ResetChatTransport();
            m_pImpl->m_pRealtimeClient->disconnect();
            m_pImpl->m_pRealtimeClient.reset();
        }
        m_pImpl->m_pSession.reset();
        ++m_pImpl->m_nSessionGeneration;
        m_pImpl->m_bAchievementsReady = false;
        m_pImpl->m_bAchievementsLoading = false;
        m_pImpl->m_flNextAchievementLoad = 0.0f;
        m_pImpl->m_bStatsPending = false;
        m_pImpl->m_setPendingAchievements.clear();
        m_pImpl->m_ullSyncedSteamID = 0;
        m_pImpl->m_flNextProfileUpdate = 0.0f;
        ++m_pImpl->m_nLeaderboardQuery;
        m_pImpl->m_nLeaderboardStatus = -1;
        m_pImpl->m_bProfilePending = false;
    }
    if (m_pImpl->m_pRealtimeClient)
    {
        m_pImpl->m_pRealtimeClient->tick();
        if (!m_pImpl->m_pRealtimeClient->isConnected() && !m_pImpl->m_pRealtimeClient->isConnecting() &&
            m_pImpl->m_pSession && Plat_FloatTime() >= m_pImpl->m_flRetrySocketTime)
        {
            m_pImpl->m_flRetrySocketTime = Plat_FloatTime() + 5.0f;
            m_pImpl->m_pRealtimeClient->connect(m_pImpl->m_pSession, true, Nakama::NRtClientProtocol::Protobuf);
        }
        m_pImpl->FlushChatMessages();
    }
    if (!m_pImpl->m_pSession && !m_pImpl->m_bAuthenticating && m_pImpl->m_bConsentGranted &&
        Plat_FloatTime() >= m_pImpl->m_flRetryAuthenticationTime)
        m_pImpl->Authenticate(this);
    m_pImpl->UpdatePlayerProfile();
    RequestMultiplayerAccess();
    m_pImpl->LoadAchievements();
    if (engine && !engine->IsInGame())
        m_pImpl->m_bHonoraryChecked = false;
    if (!m_pImpl->m_bHonoraryChecked && CanEarnAchievements() && engine && engine->IsInGame() && !engine->IsPlayingDemo() &&
        C_BasePlayer::GetLocalPlayer() && Plat_FloatTime() >= m_pImpl->m_flNextHonoraryCheck)
    {
        m_pImpl->m_flNextHonoraryCheck = Plat_FloatTime() + 5.0f;
        CAchievementMgr *manager = CAchievementMgr::GetInstance();
        CBaseAchievement *gnome = manager ? manager->GetAchievementByID(1103, STEAM_PLAYER_SLOT) : NULL;
        // Honorary global award after Chompski's 2020-11-20 launch.
        if (gnome && manager->CheckAchievementsEnabled() && std::time(NULL) >= 1605850201)
        {
            m_pImpl->m_bHonoraryChecked = true;
            if (!gnome->IsAchieved()) manager->AwardAchievement(1103, STEAM_PLAYER_SLOT);
        }
    }
    m_pImpl->FlushWrites();
    m_pImpl->FlushStats();
}

void CNakama::Shutdown()
{
    if (!m_pImpl)
        return;
    m_pImpl->m_GameEventListener.Stop();
    ++m_pImpl->m_nSessionGeneration;
    m_pImpl->m_bAchievementsReady = false;
    m_pImpl->m_bAchievementsLoading = false;
    ++m_pImpl->m_nLeaderboardQuery;
    m_pImpl->m_nLeaderboardStatus = -1;
    m_pImpl->ResetChatTransport();
    if (m_pImpl->m_pRealtimeClient)
    {
        m_pImpl->m_pRealtimeClient->disconnect();
        m_pImpl->m_pRealtimeClient.reset();
    }
    if (m_pImpl->m_pClient)
        m_pImpl->m_pClient->disconnect();
    m_pImpl->m_vecPendingChatMessages.clear();
    m_pImpl->m_setPendingAchievements.clear();
    m_pImpl->m_mapQueuedAchievements.clear();
    m_pImpl->m_mapLoadedAchievements.clear();
    m_pImpl->m_mapAchievementVersions.clear();
    m_pImpl->m_sProfileUserID.clear();
    m_pImpl->m_bProfileRevoked = false;
    m_pImpl->m_flNextAchievementLoad = 0.0f;
    m_pImpl->m_bHonoraryChecked = false;
    m_pImpl->m_mapStats.clear();
    m_pImpl->m_sStatsBatch.clear();
    m_pImpl->m_sStatsRun.clear();
    m_pImpl->m_nStatsSequence = 0;
    m_pImpl->m_bStatsPending = false;
    m_pImpl->m_pSession.reset();
    m_pImpl->m_pClient.reset();
    m_pImpl->m_bAuthenticating = false;
    m_pImpl->m_bInitialized = false;
    m_pImpl->m_bLocalTransport = false;
    m_pImpl->m_bProfilePending = false;
    m_pImpl->m_flNextProfileUpdate = 0.0f;
    m_pImpl->m_ullSyncedSteamID = 0;
    m_pImpl->m_ullAuthenticationSteamID = 0;
    m_pImpl->m_sSyncedSteamName.clear();
}

bool CNakama::IsAuthenticated() const
{
    return m_pImpl && m_pImpl->m_pSession && !m_pImpl->m_pSession->isExpired() &&
        m_pImpl->m_ullSyncedSteamID != 0 &&
        m_pImpl->m_ullSyncedSteamID == GetCurrentSteamID();
}

bool CNakama::HasConsent() const
{
    return m_pImpl && m_pImpl->m_bConsentGranted;
}

void CNakama::RequestMultiplayerAccess()
{
    if (!m_pImpl) return;
    auto &s = *m_pImpl;
    if (s.m_nAccessGeneration != s.m_nSessionGeneration)
    {
        s.m_nAccessGeneration = s.m_nSessionGeneration;
        s.m_bAccessPending = false;
        s.m_nMultiplayerAccess = 0;
        s.m_flAccessValidUntil = s.m_flNextAccessQuery = 0.0;
    }
    if (!IsAuthenticated() || !s.m_bConsentGranted || s.m_bProfileRevoked ||
        !s.m_pClient || s.m_bAccessPending || Plat_FloatTime() < s.m_flNextAccessQuery)
        return;
    s.m_bAccessPending = true;
    s.m_flNextAccessQuery = Plat_FloatTime() + 10.0;
    const unsigned int generation = s.m_nSessionGeneration;
    s.m_pClient->rpc(s.m_pSession, "anticheat_my_status", std::optional<std::string>("{}"),
        [this, generation](const Nakama::NRpc &response)
        {
            auto &state = *m_pImpl;
            if (generation != state.m_nSessionGeneration) return;
            state.m_bAccessPending = false;
            state.m_nMultiplayerAccess = 0;
            state.m_flAccessValidUntil = 0.0;
            const std::string status = ExtractJsonString(response.payload, "status");
            const std::string reason = ExtractJsonString(response.payload, "reason");
            const unsigned long long minutes = ExtractJsonNumber(response.payload, "minutes");
            if (status == "clear" && reason == "none" && minutes == 0)
                state.m_nMultiplayerAccess = 1;
            else if (status == "suspended" && minutes > 0 && minutes <= 10080)
                state.m_nMultiplayerAccess = 2;
            else if (status == "permanent" && minutes == 0)
                state.m_nMultiplayerAccess = 3;
            else return;
            state.m_nSuspensionMinutes = static_cast<int>(minutes);
            state.m_sSanctionReason = reason;
            state.m_flAccessValidUntil = Plat_FloatTime() + 15.0;
        },
        [this, generation](const Nakama::NError &)
        {
            auto &state = *m_pImpl;
            if (generation != state.m_nSessionGeneration) return;
            state.m_bAccessPending = false;
            state.m_nMultiplayerAccess = 0;
            state.m_flAccessValidUntil = 0.0;
        });
}

int CNakama::GetMultiplayerAccess(int &minutes, char *reason, int reasonSize) const
{
    minutes = 0;
    if (reason && reasonSize > 0) reason[0] = 0;
    if (!IsAuthenticated() || !m_pImpl->m_bConsentGranted || m_pImpl->m_bProfileRevoked ||
        m_pImpl->m_nAccessGeneration != m_pImpl->m_nSessionGeneration ||
        Plat_FloatTime() >= m_pImpl->m_flAccessValidUntil)
        return 0;
    minutes = m_pImpl->m_nSuspensionMinutes;
    if (reason && reasonSize > 0) Q_strncpy(reason, m_pImpl->m_sSanctionReason.c_str(), reasonSize);
    return m_pImpl->m_nMultiplayerAccess;
}

bool CNakama::CanEarnAchievements() const
{
    return m_pImpl && m_pImpl->m_bConsentGranted && IsAuthenticated() && m_pImpl->m_bAchievementsReady;
}

void CNakama::SetConsent(bool accepted)
{
    if (!m_pImpl)
        return;
    m_pImpl->m_bConsentGranted = accepted;
    m_pImpl->m_bPromptRequested = false;
    if (!WriteConsent(accepted))
        Warning("[Nakama] Could not save the Nakama consent preference in APPDATA.\n");
    if (accepted)
        Init();
    else
    {
        m_pImpl->ClearAchievementState();
        Shutdown();
    }
}

void CNakama::LoadAchievements()
{
    m_pImpl->LoadAchievements();
}

void CNakama::AddPlayerStat(const char *pszSection, const char *pszCounter, int nValue, bool bMaximum)
{
    if (!CanEarnAchievements() || !pszSection || !pszCounter || nValue <= 0)
        return;
    const auto key = std::make_pair(std::string(pszSection), std::string(pszCounter));
    auto it = m_pImpl->m_mapStats.find(key);
    if (it == m_pImpl->m_mapStats.end() && m_pImpl->m_mapStats.size() >= 2048)
        return;
    auto &stat = m_pImpl->m_mapStats[key];
    stat.maximum = bMaximum;
    stat.value = bMaximum ? MAX(stat.value, nValue) :
        static_cast<int>(MIN(static_cast<long long>(INT_MAX), static_cast<long long>(stat.value) + nValue));
}

void CNakama::SaveAchievement(int achievementId, const char *name, int count,
                              int goal, bool achieved, unsigned int unlockTime)
{
    if (!CanEarnAchievements() || achievementId <= 0 || !name || !name[0] || goal <= 0)
        return;

    Implementation_t::AchievementState state;
    state.id = achievementId;
    state.name = name;
    state.count = achieved ? goal : clamp(count, 0, goal);
    state.goal = goal;
    state.achieved = achieved;
    state.unlockTime = unlockTime;
    state.version = m_pImpl->GetAchievementVersion(achievementId);
    m_pImpl->m_mapQueuedAchievements[achievementId] = state;
    m_pImpl->FlushWrites();
}

void CNakama::RecordSurvivalLeaderboard(const char *leaderboardId, int score, int steamRank,
                                        unsigned long long steamId)
{
    if (!CanEarnAchievements() || !leaderboardId || score <= 0 ||
        Q_strnicmp(leaderboardId, "survival_", 9) != 0)
        return;

    const std::string id(leaderboardId);
    if (id.length() <= 9 || id.length() > 64)
        return;
    for (size_t i = 0; i < id.length(); ++i)
    {
        const char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_'))
            return;
    }

    const std::string mapName = id.substr(9);
    const std::string payload = std::string("{\"map\":\"") + EscapeJsonString(mapName.c_str()) +
        "\",\"score\":" + std::to_string(score) + ",\"steam_rank\":" +
        std::to_string(steamRank) + ",\"steam_id\":\"" + std::to_string(steamId) + "\"}";
    m_pImpl->m_pClient->rpc(m_pImpl->m_pSession, "submit_survival_score",
        std::optional<std::string>(payload),
        [id, score](const Nakama::NRpc &response)
        {
            Msg("[Nakama] Steam Survival score %d submitted to %s. Server response: %s\n",
                score, id.c_str(), response.payload.c_str());
        },
        [id](const Nakama::NError &error)
        {
            Warning("[Nakama] Survival leaderboard %s submit failed: %s\n", id.c_str(), error.message.c_str());
        });
}

unsigned int CNakama::QuerySurvivalLeaderboard(const char *pszBoard, bool bAroundLocal, bool bFriends)
{
    if (!IsAuthenticated() || !pszBoard || Q_strnicmp(pszBoard, "survival_", 9))
        return 0;
    Implementation_t &impl = *m_pImpl;
    const unsigned int nRequest = ++impl.m_nLeaderboardQuery;
    impl.m_nLeaderboardStatus = 0;
    impl.m_sLeaderboard = pszBoard;
    impl.m_vecLeaderboard.clear();
    impl.m_vecLeaderboardOwners.clear();
    Implementation_t *pImpl = &impl;
    auto success = [pImpl, nRequest](Nakama::NLeaderboardRecordListPtr pRecords)
    { pImpl->OnLeaderboardRecords(nRequest, pRecords, false); };
    auto failure = [pImpl, nRequest](const Nakama::NError &error)
    { pImpl->OnLeaderboardError(nRequest, error); };
    try
    {
        if (bFriends)
        {
            impl.m_vecLeaderboardOwners.emplace_back(impl.m_pSession->getUserId().data(), impl.m_pSession->getUserId().size());
            impl.QueryLeaderboardFriends(nRequest);
        }
        else if (bAroundLocal)
            impl.m_pClient->listLeaderboardRecordsAroundOwner(impl.m_pSession, impl.m_sLeaderboard,
                impl.m_pSession->getUserId(), 100, success, failure);
        else
            impl.m_pClient->listLeaderboardRecords(impl.m_pSession, impl.m_sLeaderboard, {}, 100, std::nullopt, success, failure);
    }
    catch (const std::exception &error)
    {
        Warning("[Nakama] Leaderboard query failed: %s\n", error.what());
        impl.m_nLeaderboardStatus = -1;
    }
    return nRequest;
}

int CNakama::GetSurvivalLeaderboard(unsigned int nRequest, const NakamaLeaderboardEntry_t *&pEntries, int &nCount) const
{
    pEntries = NULL;
    nCount = 0;
    if (!nRequest || nRequest != m_pImpl->m_nLeaderboardQuery)
        return -1;
    if (m_pImpl->m_nLeaderboardStatus == 1)
    {
        pEntries = m_pImpl->m_vecLeaderboard.data();
        nCount = static_cast<int>(m_pImpl->m_vecLeaderboard.size());
    }
    return m_pImpl->m_nLeaderboardStatus;
}

void CNakama::SendGameChatMessage(int team, bool teamOnly, const char *text,
                                  const char *senderName, const char *mapName)
{
    if (!IsAuthenticated() || !m_pImpl->m_pRealtimeClient || !text || !text[0])
        return;

    const char *channelType = "global";
    if (teamOnly)
    {
        if (team == TEAM_SURVIVOR)
            channelType = "survivors";
        else if (team == TEAM_ZOMBIE)
            channelType = "infected";
        else
            channelType = "spectators";
    }

    const std::string matchId = ResolveMatchChannelId(mapName);
    const std::string channelName = std::string("match_") + matchId + "_" + channelType;
    unsigned long long steamId = 0;
#ifndef NO_STEAM
    if (steamapicontext && steamapicontext->SteamUser())
        steamId = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
#endif
    std::string content = "{\"type\":\"chat\",\"channel\":\"" + std::string(channelType) +
        "\",\"team\":" + std::to_string(team) + ",\"map\":\"" + EscapeJsonString(mapName) +
        "\",\"steam_id\":\"" + std::to_string(steamId) + "\",\"sender\":\"" +
        EscapeJsonString(senderName) + "\",\"text\":\"" + EscapeJsonString(text) + "\"}";
    m_pImpl->QueueChatMessage(channelName, content);
}

void CNakama::SendLobbyChatMessage(unsigned long long lobbyId, unsigned long long steamId,
                                   const char *senderName, const char *text)
{
    if (!IsAuthenticated() || !m_pImpl->m_pRealtimeClient || !lobbyId || !text || !text[0])
        return;

    const std::string channelName = std::string("lobby_") + std::to_string(lobbyId);
    std::string content = "{\"type\":\"chat\",\"channel\":\"lobby\",\"steam_id\":\"" +
        std::to_string(steamId) + "\",\"sender\":\"" + EscapeJsonString(senderName) +
        "\",\"text\":\"" + EscapeJsonString(text) + "\"}";
    m_pImpl->QueueChatMessage(channelName, content);
}

CON_COMMAND(nakama_set_consent, "Set consent for online profile services (0 or 1).")
{
    if (args.ArgC() < 2)
        return;
    CNakama::GetInstance().SetConsent(Q_atoi(args[1]) != 0);
}

#endif // USE_NAKAMA
