//-----------------------------------------------------------------------------
// TERROR_MISSION_RESOLVE.H
// Mission resolution helpers for GameUI/Matchmaking.
// Bridges TerrorMissionManager to the session settings system.
//-----------------------------------------------------------------------------

#ifndef TERROR_MISSION_RESOLVE_H
#define TERROR_MISSION_RESOLVE_H

#ifdef _WIN32
#pragma once
#endif

#include "KeyValues.h"
#include "matchmaking/terror/matchext_terror.h"

// Runtime settings updates replace supplied values, preserving unrelated fields.
// RecursiveMergeKeyValues is for resource defaults and intentionally keeps old values.
inline void ApplyTerrorSettingsUpdate( KeyValues *target, KeyValues *update )
{
	if ( !target || !update || target == update )
		return;
	for ( KeyValues *field = update->GetFirstSubKey(); field; field = field->GetNextKey() )
	{
		KeyValues *old = target->FindKey( field->GetName() );
		if ( old && old->GetDataType() == KeyValues::TYPE_NONE &&
		     field->GetDataType() == KeyValues::TYPE_NONE )
		{
			ApplyTerrorSettingsUpdate( old, field );
		}
		else
		{
			if ( old )
			{
				target->RemoveSubKey( old );
				old->deleteThis();
			}
			target->AddSubKey( field->MakeCopy() );
		}
	}
}

struct MissionInfo_t;
struct MissionChapterInfo_t;

// ResolveMissionMode
// Translates UI game mode names to mission file mode names.
// UI uses "campaign" but mission files define "coop".
TERROR_MATCH_API const char *ResolveMissionMode( const char *szGameMode );

// GetMapInfoRespectingAnyChapter
// Resolves campaign+chapter+mode from session settings to mission/chapter info.
// This is the function that was commented out in vgamelobby.cpp and caused the
// DLC bug because pInfoMission and pInfoChapter were always NULL.
//
// pSettings keys used:
//   "game/campaign"  - campaign ID (e.g. "L4D3C1")
//   "game/chapter"   - chapter number (1-based)
//   "game/mode"      - game mode (e.g. "coop", "versus")
//
// Returns chapter info, sets ppMissionInfo to the parent mission.
TERROR_MATCH_API const MissionChapterInfo_t *GetMapInfoRespectingAnyChapter(
    KeyValues *pSettings, const MissionInfo_t **ppMissionInfo = NULL );

// PopulateMissionInfoSettings
// Fills session settings with mission info for the lobby.
// Sets keys under "game/missioninfo/" namespace:
//   game/missioninfo/displaytitle
//   game/missioninfo/author
//   game/missioninfo/website
//   game/missioninfo/version
//   game/missioninfo/builtin
TERROR_MATCH_API void PopulateMissionInfoSettings( KeyValues *pSettings, const MissionInfo_t *pMission );
void PopulateL4D2NativeSessionMetadata( KeyValues *settings );

// GetMissionFileForMap
// Given a BSP map name, returns the mission file path.
TERROR_MATCH_API const char *GetMissionFileForMap( const char *szMapName );

// IsBuiltinMission
// Checks if a campaign name is a builtin/official mission.
TERROR_MATCH_API bool IsBuiltinMission( const char *szCampaignName );

TERROR_MATCH_API bool TerrorModeAllowsInfected( const char *mode );
TERROR_MATCH_API int GetTerrorLobbyPlayerLimit( const char *mode );
TERROR_MATCH_API bool TerrorModeSupportsExtraSurvivors( const char *mode );
TERROR_MATCH_API int GetTerrorConfiguredPlayerLimit( KeyValues *settings );
TERROR_MATCH_API int GetTerrorConfiguredSurvivorLimit( KeyValues *settings );

#endif // TERROR_MISSION_RESOLVE_H
