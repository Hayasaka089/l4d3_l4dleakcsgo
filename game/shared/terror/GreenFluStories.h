#pragma once
#include "cs_weapon_parse.h"

namespace GreenFluStories
{
// Built-in IDs remain stable; add-on IDs 3..255 require no C++ changes.
enum SurvivorID : int
{
    SURVIVOR_INVALID = -1,
    SURVIVOR_PARAMEDIC,
    SURVIVOR_RAILWORKER,
    SURVIVOR_WATCHMAN,
    SURVIVOR_FIREFIGHTER = 3,
    SURVIVOR_COUNT
};
enum Phase { IDLE, BRIEFING, ESCAPING, DEPARTING, BOMBARDMENT, COMPLETE, FAILED };
enum Failure { NO_FAILURE, SURVIVOR_LOST, TIME_EXPIRED, MAP_SEQUENCE_FAILED };
// CDirector::GetDifficulty(): 0 Easy, 1 Normal, 2 Hard, 3 Impossible (Expert), 4 Apocalypse.
// These are table indices from the existing Director, not a second difficulty system.
enum { MAX_CHARACTERS = 256, MAX_ENCOUNTERS = 32, WEAPON_SLOTS = 2, DIFFICULTY_COUNT = 5 };

struct WeaponLoadout
{
    CSWeaponID weapon; // WEAPON_NONE means an empty slot.
    int clip;
    int reserve; // Absolute rounds, not GiveAmmo additions or engine maximums.
    const char *meleeScript; // WEAPON_MELEE: scripts/melee/<name>.txt
};

struct SurvivorLoadout
{
    WeaponLoadout weapons[WEAPON_SLOTS];
    int health;
    CSWeaponID medicalItem;
    CSWeaponID throwable;
};

struct SurvivorProfile
{
    SurvivorID id;
    const char *nameToken;
    const char *model;
    SurvivorLoadout loadout[DIFFICULTY_COUNT];
    const char *healthPortrait; // VGUI image beside the health bar, not the bar itself.
    const char *incapPortrait;
    const char *scoreboardPortrait;
    bool mute; // Dialogue only; gameplay sounds remain unchanged.
    const char *responseRules; // Native Response Rules script, never a campaign voice fallback.
    const char *voiceWho; // Native "who" / "character" criteria for this protagonist.
};

struct Encounter
{
    const char *zone; // Unique map-owned trigger name; no arbitrary client event.
    const char *spawnGroup; // Map-authored NAV/spawn region ahead of this zone.
    int commons;
    bool tank;
};

struct Scenario
{
    const char *id;
    const char *map;
    SurvivorID survivor;
    float escapeSeconds;
    float departureTimeout;
    float bombardmentTimeout;
    const char *routeSpawnGroup;
    Encounter encounters[MAX_ENCOUNTERS];
    int encounterCount;
    bool dynamicDirector; // Native campaign pacing; no scripted common batches.
    int tankCount; // Maximum scheduled route encounters, never required kills.
    float briefingTimeout; // Zero uses the standard 30-second briefing watchdog.
};

struct PressureSettings
{
    float hordeInterval;
    int hordeSize;
    int maxLivingCommons;
};

struct Results
{
    unsigned int run;
    int difficulty; // Snapshot of CDirector::GetDifficulty() at story start.
    bool escaped;
    Failure failure;
    float elapsedSeconds; // Gameplay only: freezes at boarding or failure.
    float secondsRemaining;
    int commonKills;
    int specialKills;
    int tankKills;
    int damageTaken;
    int shotsFired;
    int shotsHit; // Adapter counts a shot once, not one hit per shotgun pellet.
};

}
