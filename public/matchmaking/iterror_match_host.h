#pragma once
#include "imatchframework.h"
// Steam lobby metadata schema, independent of the engine network protocol.
// Bump only for incompatible matchmaking metadata changes.
#define TERROR_STEAM_LOBBY_VERSION "1"
#define TERROR_STEAM_LOBBY_MARKER "l4d3_lobby"
#define TERROR_STEAM_LOBBY_VERSION_KEY "l4d3_lobby_version"
class CSteamAPIContext;
// Client-owned services; the module owns sessions and event subscriptions.
class ITerrorMatchHost {
public:
    virtual XUID GetLocalXUID() = 0;
    virtual const char *GetLocalName() = 0;
    virtual void PopulateSettings(KeyValues *settings) = 0;
    virtual bool StartGame(KeyValues *settings) = 0;
    virtual CSteamAPIContext *GetSteamContext() = 0;
    virtual const char *GetModDirectory() = 0;
    virtual void ConnectToServer(uint32 ip, uint16 port) = 0;
    virtual void LobbyReady(KeyValues *settings) = 0;
    virtual bool GetHostedServer(uint32 &ip,uint16 &port) = 0;
    virtual void ApplyAvatar(const char *avatar) = 0;
    // NULL means the local authenticated player may enter a protected match.
    // Ordinary matches must not call this service.
    virtual const char *GetProtectedMatchError() = 0;
};
class ITerrorMatchModule {
public:
    virtual void SetHost(ITerrorMatchHost *host) = 0;
};
#define TERROR_MATCH_MODULE_VERSION "TERROR_MATCH_MODULE_004"
#ifdef MATCHMAKING_DLL
#define TERROR_MATCH_MODULE_API __declspec(dllexport)
#else
#define TERROR_MATCH_MODULE_API __declspec(dllimport)
#endif
TERROR_MATCH_MODULE_API bool ConnectTerrorMatchmaking(CreateInterfaceFn factory);
TERROR_MATCH_MODULE_API IMatchFramework *GetTerrorMatchFramework();
TERROR_MATCH_MODULE_API void SetTerrorMatchHost(ITerrorMatchHost *host);

TERROR_MATCH_MODULE_API bool SetTerrorMatchHostV3(ITerrorMatchHost *host, const char *version);
