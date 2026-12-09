//-----------------------------------------------------------------------------
// TERROR_MISSION_RESOLVE.CPP
// Mission resolution helpers for GameUI/Matchmaking.
//-----------------------------------------------------------------------------

#include "tier0/platform.h"
#include "tier1/strtools.h"
#include "filesystem.h"
#include "tier1/utlstring.h"
#include "tier1/fmtstr.h"
#include "matchmaking/terror/mm_title_gamesettingsmgr.h"
#include "matchmaking/terror/matchext_terror.h"
#include "matchmaking/terror/terror_mode_metadata.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// These aliases have fixed mission mappings, independent of addon metadata.
// Keep the common gameplay/UI queries free of filesystem I/O and KV parsing.
static const char *ResolveBuiltinMissionMode( const char *mode )
{
	if ( !mode || !*mode || !Q_stricmp( mode, "coop" ) || !Q_stricmp( mode, "campaign" ) ||
	     !Q_stricmp( mode, "gfs" ) || !Q_stricmp( mode, "single_mission" ) || !Q_stricmp( mode, "realism" ) )
		return "coop";
	if ( !Q_stricmp( mode, "versus" ) || !Q_stricmp( mode, "teamversus" ) ||
	     !Q_stricmp( mode, "realismversus" ) )
		return "versus";
	if ( !Q_stricmp( mode, "survival" ) || !Q_stricmp( mode, "teamsurvival" ) ||
	     !Q_stricmp( mode, "versussurvival" ) )
		return "survival";
	if ( !Q_stricmp( mode, "scavenge" ) || !Q_stricmp( mode, "teamscavenge" ) )
		return "scavenge";
	return NULL;
}

const char *ResolveMissionMode( const char *szGameMode )
{
	if ( const char *base = ResolveBuiltinMissionMode( szGameMode ) )
		return base;
	if ( !IsTerrorModeName( szGameMode ) )
		return "coop";
	// Missions list base modes, not every mutation that inherits their maps.
	// Return stable literals: callers may retain the result while resolving again.
	// L4D2 loads built-in metadata from scripts/gamemodes.txt and custom
	// metadata from modes/*.txt (CMatchExtL4D::FUN_000407c0/FUN_00041120).
	KeyValues *builtins = new KeyValues( "GameModes" );
	KeyValues::AutoDelete cleanupBuiltins( builtins );
	LoadTerrorModeCatalog( g_pFullFileSystem, builtins );
	CUtlString current = szGameMode;
	for ( int depth = 0; depth < 16; ++depth )
	{
		const char *mode = current.Get();
		if ( const char *base = ResolveBuiltinMissionMode( mode ) )
			return base;
		if ( !IsTerrorModeName( mode ) )
			return "coop";
		KeyValues *metadata = LoadTerrorModeDefinition( g_pFullFileSystem, builtins, mode );
		KeyValues::AutoDelete cleanup( metadata );
		// Modes with their own maps (e.g. dash) must keep their own name.
		if ( !metadata || !*metadata->GetString( "base" ) ||
		     !Q_stricmp( metadata->GetString( "base" ), mode ) )
			return szGameMode;
		current = metadata->GetString( "base" );
	}
	return "coop";
}

const MissionChapterInfo_t *GetMapInfoRespectingAnyChapter( KeyValues *pSettings,
                                                            const MissionInfo_t **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;

	if ( !pSettings || !g_pMatchExtTerror )
		return NULL;

	const char *szCampaign = pSettings->GetString( "game/campaign", "" );
	const char *szMode = ResolveMissionMode( pSettings->GetString( "game/mode", "coop" ) );
	int nChapter = pSettings->GetInt( "game/chapter", 1 );

	if ( !szCampaign || !*szCampaign )
	{
		// Try to resolve from map name if no campaign specified
		const char *szMap = pSettings->GetString( "game/mission", "" );
		if ( szMap && *szMap )
		{
			const MissionInfo_t *pMission = g_pMatchExtTerror->FindMissionByMap( szMap );
			if ( pMission )
			{
				if ( ppMissionInfo )
					*ppMissionInfo = pMission;
				// Find which chapter this map is in the given mode
				for ( int m = 0; m < pMission->m_Modes.Count(); ++m )
				{
					if ( !Q_stricmp( pMission->m_Modes[m].m_strModeName.Get(), szMode ) )
					{
						for ( int c = 0; c < pMission->m_Modes[m].m_Chapters.Count(); ++c )
						{
							if ( !Q_stricmp( pMission->m_Modes[m].m_Chapters[c].m_strMap.Get(), szMap ) )
								return &pMission->m_Modes[m].m_Chapters[c];
						}
					}
				}
			}
		}
		return NULL;
	}

	// Try by campaign name first (e.g. "L4D3C1")
	const MissionChapterInfo_t *pResult =
	    g_pMatchExtTerror->GetMapInfo( szCampaign, szMode, nChapter, ppMissionInfo );
	if ( pResult )
		return pResult;

	// Fallback: try by file basename (e.g. "campaign1" from "missions/campaign1.txt")
	const MissionInfo_t *pMission = g_pMatchExtTerror->FindMissionByFileBasename( szCampaign );
	if ( pMission )
	{
		if ( ppMissionInfo )
			*ppMissionInfo = pMission;
		for ( int m = 0; m < pMission->m_Modes.Count(); ++m )
		{
			if ( !Q_stricmp( pMission->m_Modes[m].m_strModeName.Get(), szMode ) )
			{
				for ( int c = 0; c < pMission->m_Modes[m].m_Chapters.Count(); ++c )
				{
					if ( pMission->m_Modes[m].m_Chapters[c].m_nChapter == nChapter )
						return &pMission->m_Modes[m].m_Chapters[c];
				}
				// If exact chapter not found, return first chapter
				if ( pMission->m_Modes[m].m_Chapters.Count() > 0 )
					return &pMission->m_Modes[m].m_Chapters[0];
			}
		}
	}

	return NULL;
}

void PopulateMissionInfoSettings( KeyValues *pSettings, const MissionInfo_t *pMission )
{
	if ( !pSettings || !pMission )
		return;

	KeyValues *pInfo = pSettings->FindKey( "game/missioninfo", true );
	pInfo->SetString( "displaytitle", pMission->m_strDisplayTitle.Get() );
	pInfo->SetString( "author", pMission->m_strAuthor.Get() );
	pInfo->SetString( "description", pMission->m_strDescription.Get() );
	pInfo->SetString( "website", pMission->m_strWebsite.Get() );
	pInfo->SetInt( "version", pMission->m_nVersion );
	pInfo->SetInt( "builtin", pMission->m_bBuiltin ? 1 : 0 );
	pInfo->SetInt( "addon", pMission->m_bAddon ? 1 : 0 );
	pInfo->SetInt( "dlcrequired", pMission->m_nDLCRequired );
	pInfo->SetString( "image", pMission->m_strImage.Get() );
	pInfo->SetString( "outtroimage", pMission->m_strOuttroImage.Get() );
}

const char *GetMissionFileForMap( const char *szMapName )
{
	if ( !szMapName || !*szMapName || !g_pMatchExtTerror )
		return "";

	const MissionInfo_t *pMission = g_pMatchExtTerror->FindMissionByMap( szMapName );
	return pMission ? pMission->m_strFileName.Get() : "";
}

bool IsBuiltinMission( const char *szCampaignName )
{
	if ( !szCampaignName || !*szCampaignName || !g_pMatchExtTerror )
		return false;

	const MissionInfo_t *pMission = g_pMatchExtTerror->FindMissionByName( szCampaignName );
	if ( !pMission )
		pMission = g_pMatchExtTerror->FindMissionByFileBasename( szCampaignName );
	return pMission ? pMission->m_bBuiltin : false;
}

int GetTerrorLobbyPlayerLimit( const char *mode )
{
	KeyValues *builtins = new KeyValues( "GameModes" );
	KeyValues::AutoDelete cleanup( builtins );
	LoadTerrorModeCatalog( g_pFullFileSystem, builtins );
	CUtlString current = mode && *mode ? mode : "coop";
	for ( int depth = 0; depth < 16; ++depth )
	{
		for ( const char *c = current.Get(); *c; ++c )
			if ( !( ( *c >= 'a' && *c <= 'z' ) || ( *c >= 'A' && *c <= 'Z' ) || ( *c >= '0' && *c <= '9' ) ||
			        *c == '_' ) )
				return 4;
		KeyValues *metadata = LoadTerrorModeDefinition( g_pFullFileSystem, builtins, current.Get() );
		KeyValues::AutoDelete cleanupMetadata( metadata );
		const int players = metadata ? metadata->GetInt( "maxplayers", 0 ) : 0;
		if ( players > 0 )
			return clamp( players, 1, 8 );
		const char *base = metadata ? metadata->GetString( "base" ) : "";
		if ( *base && Q_stricmp( base, current.Get() ) )
		{
			current = base;
			continue;
		}
		if ( !Q_stricmp( current.Get(), "mutation1" ) || !Q_stricmp( current.Get(), "mutation17" ) )
			return 1;
		if ( !Q_stricmp( current.Get(), "versussurvival" ) )
			return 8;
		const char *resolved = ResolveMissionMode( current.Get() );
		return !Q_stricmp( resolved, "versus" ) || !Q_stricmp( resolved, "scavenge" ) ? 8 : 4;
	}
	return 4;
}

bool TerrorModeAllowsInfected( const char *mode )
{
	KeyValues *builtins = new KeyValues( "GameModes" );
	KeyValues::AutoDelete cleanup( builtins );
	LoadTerrorModeCatalog( g_pFullFileSystem, builtins );
	CUtlString current = mode && *mode ? mode : "coop";
	for ( int depth = 0; depth < 16; ++depth )
	{
		for ( const char *c = current.Get(); *c; ++c )
			if ( !( ( *c >= 'a' && *c <= 'z' ) || ( *c >= 'A' && *c <= 'Z' ) || ( *c >= '0' && *c <= '9' ) ||
			        *c == '_' ) )
				return false;
		KeyValues *metadata = LoadTerrorModeDefinition( g_pFullFileSystem, builtins, current.Get() );
		KeyValues::AutoDelete cleanupMetadata( metadata );
		if ( metadata && metadata->FindKey( "playercontrolledzombies" ) )
			return metadata->GetInt( "playercontrolledzombies" ) != 0;
		const char *base = metadata ? metadata->GetString( "base" ) : "";
		if ( *base && Q_stricmp( base, current.Get() ) )
		{
			current = base;
			continue;
		}
		const char *resolved = ResolveMissionMode( current.Get() );
		return !Q_stricmp( resolved, "versus" ) || !Q_stricmp( resolved, "scavenge" ) ||
		       !Q_stricmp( current.Get(), "versussurvival" );
	}
	return false;
}


bool TerrorModeSupportsExtraSurvivors( const char *mode )
{
	const char *base = ResolveMissionMode( mode );
	return !TerrorModeAllowsInfected( mode ) && GetTerrorLobbyPlayerLimit( mode ) > 1 &&
	       ( !Q_stricmp( base, "coop" ) || !Q_stricmp( base, "realism" ) );
}

int GetTerrorConfiguredSurvivorLimit( KeyValues *settings )
{
	if ( !settings )
		return 4;
	const char *mode = settings->GetString( "game/mode", "coop" );
	const int normal = GetTerrorLobbyPlayerLimit( mode );
	if ( normal == 1 )
		return 1;
	if ( TerrorModeSupportsExtraSurvivors( mode ) )
	{
		const int selected = clamp( settings->GetInt( "game/advanced/campaign_slots", 0 ), 0, 8 );
		return selected ? clamp( selected, 1, 8 ) : clamp( normal, 1, 8 );
	}
	const int selected = clamp( settings->GetInt( "game/advanced/team_slots", 0 ), 0, 4 );
	const bool infected = TerrorModeAllowsInfected( mode );
	const int maximum = infected ? 4 : clamp( normal, 1, 4 );
	return selected ? clamp( selected, 1, maximum ) : ( infected ? clamp( normal / 2, 1, 4 ) : maximum );
}

int GetTerrorConfiguredPlayerLimit( KeyValues *settings )
{
	return GetTerrorConfiguredSurvivorLimit( settings ) *
	       ( settings && TerrorModeAllowsInfected( settings->GetString( "game/mode", "coop" ) ) ? 2 : 1 );
}
