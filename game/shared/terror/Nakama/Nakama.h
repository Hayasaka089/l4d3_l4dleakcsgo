#pragma once

#include <memory>

struct NakamaLeaderboardEntry_t
{
    char m_szName[128];
    unsigned long long m_ullSteamID;
    int m_nRank;
    int m_nScore;
    bool m_bLocalPlayer;
};

// One client-side Nakama instance shared by the achievement system and other
// L4D3 profile systems. The SDK implementation stays private to Nakama.cpp.
class CNakama
{
public:
    static CNakama &GetInstance();

    // All per-user Nakama data lives outside the game install, under %APPDATA%.
    static bool GetAppDataFilePath(const char *fileName, char *outPath, int outPathSize);

    bool Init();
    void Update();
    void Shutdown();
    bool IsAuthenticated() const;
    bool HasConsent() const;
    // Menu preflight only; authoritative admission belongs to the game server.
    // 0 unavailable/pending, 1 clear, 2 suspended, 3 permanent.
    int GetMultiplayerAccess(int &minutes, char *reason, int reasonSize) const;
    void RequestMultiplayerAccess();
    bool CanEarnAchievements() const;
    void SetConsent(bool accepted);
    void LoadAchievements();
    void AddPlayerStat(const char *pszSection, const char *pszCounter, int nValue, bool bMaximum = false);

    void SaveAchievement(int achievementId, const char *name, int count,
                         int goal, bool achieved, unsigned int unlockTime = 0);
    void RecordSurvivalLeaderboard(const char *leaderboardId, int score, int steamRank,
                                   unsigned long long steamId);
    unsigned int QuerySurvivalLeaderboard(const char *pszBoard, bool bAroundLocal, bool bFriends);
    // Returns 0 pending, 1 complete, -1 failed or stale.
    int GetSurvivalLeaderboard(unsigned int nRequest, const NakamaLeaderboardEntry_t *&pEntries, int &nCount) const;
    void SendGameChatMessage(int team, bool teamOnly, const char *text,
                             const char *senderName, const char *mapName);
    void SendLobbyChatMessage(unsigned long long lobbyId, unsigned long long steamId,
                              const char *senderName, const char *text);

private:
    struct Implementation_t;
    CNakama();
    ~CNakama();
    CNakama(const CNakama &) = delete;
    CNakama &operator=(const CNakama &) = delete;

    std::unique_ptr<Implementation_t> m_pImpl;
};
