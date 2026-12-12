//===== Copyright 1996-2009, Valve Corporation, All rights reserved. ======//
// Native L4D2 mission/mode manager adapted to CS:GO x64.
// Original source snapshot: porting/backups/l4d2_native_matchmaking_20261209/retail_source.
#include "../terror/matchext_terror.h"
#include "../terror/mm_title_gamesettingsmgr.h"
#include "matchmaking/terror/terror_mode_metadata.h"
#include "filesystem.h"
#include "tier1/fmtstr.h"
#include "vstdlib/random.h"
#define L4D_MATCH_INTERFACE_ONLY
#include "matchmaking/left4dead/imatchext_l4d.h"
#undef L4D_MATCH_INTERFACE_ONLY
#define g_pFileSystem g_pFullFileSystem
#include "tier0/memdbgon.h"

// Native L4D2 mission manager (adapted from matchmaking/left4dead2/matchext_l4d.cpp).
void CMatchExtTerror::ParseMissionFromFile( char const *szFile, bool bBuiltIn )
{
	ParseMissionFromFile( szFile, bBuiltIn, 0 );
}

void CMatchExtTerror::ParseMissionFromFile( char const *szFile, bool bBuiltIn, uint64 fileID )
{
	KeyValues *pMissionModes = m_pKeyValues->FindKey( "GameModes" );
	KeyValues *pMissionsRoot = m_pKeyValues->FindKey( "Missions" );
	if ( !pMissionsRoot || !pMissionModes )
		return;

	// See if we already have this mission
	if ( m_mapFilesLoaded.Find( szFile ) != m_mapFilesLoaded.InvalidIndex() )
		return;
	m_mapFilesLoaded[ szFile ] = NULL;

	KeyValues *missionKeys = new KeyValues( "mission" );
	KeyValues::AutoDelete autodelete_missionKeys( missionKeys );	// allows for early error-return

	if ( !g_pFileSystem->FileExists( szFile, "GAME" ) )
		return;
	bool bLoadResult = missionKeys->LoadFromFile( g_pFileSystem, szFile, "GAME" );
	if ( !bLoadResult )
	{
		Warning( "MissionManager:  Mission file \"%s\" is malformed, failed to parse.\n", szFile );
		return;
	}

	missionKeys->SetBool( "gfs_mission", !Q_stricmp( missionKeys->GetName(), "GFSMission" ) );
	const char *name = missionKeys->GetString( "name", NULL );
	const char *campaignVersion = missionKeys->GetString( "version", NULL );

	if ( !name || !campaignVersion )
	{
		Warning( "MissionManager:  Mission file \"%s\" is missing name and version\n", szFile );
		return;
	}

	// Check invalid characters
	for ( char const *pCharCheck = name; *pCharCheck; ++ pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( ( c >= 'a' && c <= 'z' ) ||
				( c >= 'A' && c <= 'Z' ) ||
				( c >= '0' && c <= '9' ) ) )
		{
			Warning( "MissionManager:  Only alphanumeric characters allowed in mission name: \"%s\" in \"%s\"\n", name, szFile );
			return;
		}
	}
	for ( char const *pCharCheck = campaignVersion; *pCharCheck; ++ pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( c >= '0' && c <= '9' ) )
		{
			Warning( "MissionManager:  Only numeric characters allowed in mission version: \"%s\" in \"%s\"\n", campaignVersion, szFile );
			return;
		}
	}

	// Now go through the game modes
	KeyValues *modes = missionKeys->FindKey( "modes" );
	if ( !modes )
	{
		Warning( "MissionManager:  Mission file \"%s\" is missing data for any game modes\n", szFile );
		return;
	}

	CFmtStr sNameVersion( "%s_%s", name, campaignVersion );

	// Don't allow duplicates
	if ( m_mapMissionsLoaded.Find( name ) != m_mapMissionsLoaded.InvalidIndex() )
	{
		Warning( "MissionManager:  Duplicate mission \"%s\" in file \"%s\", already loaded from \"%s\".\n",
			name, szFile, m_mapMissionsLoaded[ name ]->GetString( "CfgFile" ) );
		return;
	}

	DevMsg( "\tMission %s ver %s loading...\n", name, campaignVersion );

	// Validate DisplayTitle and Description
	char const *szDisplayTitle = missionKeys->GetString( "DisplayTitle" );
	if ( !szDisplayTitle || !*szDisplayTitle )
		missionKeys->SetString( "DisplayTitle", name );

	// Set auto-generated fields
	missionKeys->SetName( name );
	missionKeys->SetInt( "BuiltIn", bBuiltIn ? 1 : 0 );
	missionKeys->SetBool( "addon", !bBuiltIn );
	missionKeys->SetString( "CfgFile", szFile );
	missionKeys->SetString( "CfgTag", sNameVersion );
	missionKeys->SetUint64( "workshopid", fileID );

	// Determine required DLC
	uint64 uDlcMask = missionKeys->GetUint64( "dlcmask" );
	if ( !IsX360() )	// Only x360 has DLCs
	{
		uDlcMask = 0ull;
		missionKeys->SetUint64( "dlcmask", uDlcMask );
	}
	// PC availability is governed by mounted content, not Xbox DLC ownership.
	missionKeys->SetInt( "dlcrequired", 0 );

	// Load game modes
	int numGameModes = 0;
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName; modeName = modeName->GetNextTrueSubKey() )
	{
		KeyValues *mode = modes->FindKey( modeName->GetName() );
		if ( !mode )
			continue;

		int numChapters = 0;
		while ( KeyValues *pChapterKey = mode->FindKey( CFmtStr( "%d", numChapters + 1 ) ) )
		{
			// Check required fields
			char const *szMap = pChapterKey->GetString( "map" );
			if ( !szMap || !*szMap )
			{
				Warning( "MissionManager:  Mission file \"%s\" has invalid map specified for modes/%s/%s\n",
					szFile, modeName->GetName(), pChapterKey->GetName() );
				numChapters = 0;
				break;
			}

			// DisplayName
			char const *szDisplayName = pChapterKey->GetString( "DisplayName" );
			if ( !szDisplayName || !*szDisplayName )
			{
				pChapterKey->SetString( "DisplayName", CFmtStr( "%s-%s", name, pChapterKey->GetName() ) );
			}

			// Image
			char const *szImage = pChapterKey->GetString( "image" );
			if ( !szImage || !*szImage )
			{
				pChapterKey->SetString( "image", "maps/unknown" );
			}

			// Set the automatic fields
			pChapterKey->SetInt( "chapter", numChapters + 1 );
			
			// This chapter was valid
			++ numChapters;
		}

		if ( !numChapters )
		{
			modes->RemoveSubKey( mode );
			mode->deleteThis();
			mode = NULL;

			Warning( "MissionManager:  Mission file \"%s\" has invalid settings for game mode %s\n",
				szFile, modeName->GetName() );
			continue;
		}

		// Don't count the credits mission towards the mission count
		if ( Q_stricmp( name, "credits" ) && !missionKeys->GetBool( "gfs_mission" ) )
		{
			bool bSingleChapter = modeName->GetBool( "singlechapter" );
			int increment = bSingleChapter ? numChapters : 1;

			modeName->SetInt( "missions", modeName->GetInt( "missions", 0 ) + increment );
		}

		mode->SetInt( "chapters", numChapters );
		DevMsg( "\t\tloaded %d %s chapters.\n", numChapters, modeName->GetName() );

		++ numGameModes;
	}

	if ( !numGameModes )
	{
		Warning( "MissionManager:  Mission file \"%s\" does not have valid data for any supported game mode\n", szFile );
		return;
	}

	//
	// Bind the loaded mission keys into the system
	//
	m_mapFilesLoaded[ szFile ] = missionKeys;
	m_mapMissionsLoaded[ name ] = missionKeys;

	pMissionsRoot->AddSubKey( missionKeys );
	autodelete_missionKeys.Assign( NULL ); // prevent automatic deletion

	// Register all the loaded game modes
	CFmtStr sMissionsPtrFmt( "missions/%s", name );
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName; modeName = modeName->GetNextTrueSubKey() )
	{
		KeyValues *mode = modes->FindKey( modeName->GetName() );
		if ( !mode )
			continue;

		modeName->SetPtr( sMissionsPtrFmt, missionKeys );
	}

	DevMsg( "\tMission %s ver %s loaded %d game modes.\n", name, campaignVersion, numGameModes );
}

void CMatchExtTerror::MakeGameModeCopy( char const *szGameMode, char const *szCopyName )
{
	// Fix the GameModes key
	KeyValues *pOldMode = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szGameMode ) );
	KeyValues *pNewMode = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szCopyName ) );
	if ( !pNewMode && pOldMode )
	{
		pNewMode = pOldMode->MakeCopy();
		pNewMode->SetName( szCopyName );
		m_pKeyValues->FindKey( "GameModes" )->AddSubKey( pNewMode );
	}

	// Copy the missions of the game mode
	if ( pNewMode && pOldMode )
	{
		if ( KeyValues *sourceMissions = pOldMode->FindKey( "missions" ) )
			pNewMode->FindKey( "missions", true )->MergeFrom( sourceMissions, KeyValues::MERGE_KV_UPDATE );
		pNewMode->SetInt( "missions", pOldMode->GetInt( "missions" ) );
	}

	if ( !pNewMode ) return;
	pNewMode->SetBool( "team", StringHasPrefix( szCopyName, "team" ) );

	// Fix all missions
	KeyValues *pMission = GetAllMissions();
	for ( pMission = pMission ? pMission->GetFirstTrueSubKey() : NULL;
		  pMission; pMission = pMission->GetNextTrueSubKey() )
	{
		if ( pMission->GetBool( "gfs_mission" ) || !Q_stricmp( szCopyName, "gfs" ) )
			continue;
		if ( pMission->FindKey( "Modes" )->FindKey( szCopyName ) )
			// Mission explicitly defines game mode, no need to make a copy
			continue;

		if ( KeyValues *pKeyMode = pMission->FindKey( CFmtStr( "Modes/%s", szGameMode ) ) )
		{
			pKeyMode = pKeyMode->MakeCopy();
			pKeyMode->SetName( szCopyName );
			pMission->FindKey( "Modes" )->AddSubKey( pKeyMode );
		}
	}
}

void CMatchExtTerror::LoadGameModesFromFile( char const *szFile )
{
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	if ( !pGameModes )
		return;

	bool bLoadResult = pGameModes->LoadFromFile( g_pFileSystem, szFile, "GAME" );
	if ( bLoadResult && !Q_stricmp( szFile, "scripts/gamemodes.txt" ) )
	{
		KeyValues fallback( "GameModes" );
		LoadTerrorModeCatalog( g_pFileSystem, &fallback );
		pGameModes->MergeResourceBase( &fallback );
	}
	if ( !bLoadResult )
	{
		Warning( "CMatchExtL4D:  Unabled to load game modes from \"%s\".\n", szFile );
		return;
	}

	// Load game modes
	int numGameModes = 0;
	KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); 
	while ( modeName ) 
	{
		KeyValues *nextModeName = modeName->GetNextTrueSubKey();

#ifdef _DEMO // demo only allows coop, nuke everything else
		if ( Q_stricmp( modeName->GetName(), "coop") != 0 )
		{
			pGameModes->RemoveSubKey( modeName );
			modeName->deleteThis();
			modeName = nextModeName;
			continue;
		}
#endif
		
		if ( !IsX360() && modeName->GetUint64( "dlcmask" ) )
		{
			modeName->SetUint64( "dlcmask", 0ull );
		}

		// if mode is different from base mode, assume this is a mutation. This is true for all built-in mutations. Addon mutations are handled separately.
		bool bMutation = false;
		const char *szGameMode = modeName->GetName();
		CFmtStr sBaseGameMode( "%s%s", StringHasPrefix( szGameMode, "team" ) ? "team" : "", modeName->GetString( "base", szGameMode ) );
		if ( Q_stricmp( sBaseGameMode, szGameMode ) != 0 && Q_stricmp( szGameMode, "gfs" ) )
		{
			bMutation = true;
			modeName->SetBool( "mutation", true );
		}

		bool bAddon = false;

		if ( bMutation )
		{
			// Before we implemented a system to define modes outside gamemodes.txt (see LoadCustomGameModes() below), 
			// modders would override the file and add their own custom modes. Those need to be correctly tagged as addons
			// so we manage the vpks correctly at load time.
			bAddon = true;
			if ( const char *pMutationIdx = StringAfterPrefix( szGameMode, L4D2_OFFICIAL_MODE_SUBSTR ) )
			{
				const int idx = atoi( pMutationIdx );
				if ( idx >= L4D2_FIRST_OFFICIAL_MODE_IDX && idx <= L4D2_LAST_OFFICIAL_MODE_IDX )
				{
					bAddon = false;
				}
			}
			else if ( const char *pCommunityIdx = StringAfterPrefix( szGameMode, L4D2_COMMUNITY_MODE_SUBSTR ) )
			{
				const int idx = atoi( pCommunityIdx );
				if ( idx >= L4D2_FIRST_COMMUNITY_MODE_IDX && idx <= L4D2_LAST_COMMUNITY_MODE_IDX )
				{
					bAddon = false;
				}
			}
		}
		
		modeName->SetBool( "addon", bAddon );

		modeName = nextModeName;
		++numGameModes;
	}

	DevMsg( "\tLoaded %d game modes.\n", numGameModes );
}

void CMatchExtTerror::LoadCustomGameModes()
{
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	CUtlVector<CUtlString> files;
	g_pFileSystem->FindFileAbsoluteList( files, "modes/*.txt", "GAME" );
	CUtlStringMap<int> seen;
	int count = 0;
	FOR_EACH_VEC( files, i )
	{
		char name[MAX_PATH];
		V_FileBase( files[i].Get(), name, sizeof( name ) );
		V_strlower( name );
		if ( !IsTerrorModeName( name ) || seen.Find( name ) != seen.InvalidIndex() )
			continue;
		seen[name] = 1;
		KeyValues *pMode = LoadTerrorModeDefinition( g_pFileSystem, pGameModes, name );
		if ( !pMode )
			continue;
		pMode->SetString( "CfgFile", name );
		pMode->SetBool( "mutation", Q_stricmp( name, "gfs" ) != 0 );
		pMode->SetBool( "addon", true );
		if ( !IsX360() )
			pMode->SetUint64( "dlcmask", 0ull );
		// Only tag Workshop IDs when the discovered physical source is a workshop package.
		char resolved[MAX_PATH];
		const char *actual = g_pFileSystem->RelativePathToFullPath( CFmtStr( "modes/%s.txt", name ), "GAME", resolved, sizeof( resolved ) );
		if ( actual )
		{
			V_FixSlashes( resolved, '/' );
			const char *workshop = V_stristr( resolved, "addons/workshop/" );
			if ( workshop )
			{
				uint64 id = 0;
				if ( sscanf( workshop + sizeof( "addons/workshop/" ) - 1, "%llu.vpk", &id ) == 1 )
					pMode->SetUint64( "workshopid", id );
			}
		}
		if ( KeyValues *existing = pGameModes->FindKey( name ) )
		{
			pGameModes->RemoveSubKey( existing );
			existing->deleteThis();
		}
		pGameModes->AddSubKey( pMode );
		++count;
	}
	DevMsg( "\tLoaded %d custom game modes.\n", count );
}

void CMatchExtTerror::Initialize()
{
	++m_nMissionRevision;
	m_TypedMissions.PurgeAndDeleteElements();
	if ( !g_pFileSystem ) return;
	DevMsg( "Loading native L4D2 Mission Data\n" );
	MEM_ALLOC_CREDIT();

	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}

	m_mapFilesLoaded.Purge();
	m_mapMissionsLoaded.Purge();

	m_pKeyValues = KeyValues::FromString(
		"Left4Dead2",
		" GameModes { } "
		" Missions { "
			// read from mission files
		" } "
		);

	//
	// Load Game Modes
	//
	LoadGameModesFromFile( "scripts/gamemodes.txt" );
	LoadCustomGameModes();

	//
	// Parse built-in missions
	//
#ifndef _DEMO
	ParseMissionFromFile( "missions/campaign20.txt", true);
	ParseMissionFromFile( "missions/campaign1.txt", true );
	ParseMissionFromFile( "missions/campaign2.txt", true );
	ParseMissionFromFile( "missions/campaign3.txt", true );
	ParseMissionFromFile( "missions/campaign4.txt", true );
	ParseMissionFromFile( "missions/campaign5.txt", true );
	// L4D2: The Passing follows Dead Center.
	ParseMissionFromFile( "missions/campaign6.txt", true );
	ParseMissionFromFile( "missions/campaign11.txt", true );
	ParseMissionFromFile( "missions/campaign7.txt", true );
	ParseMissionFromFile( "missions/campaign8.txt", true );
	ParseMissionFromFile( "missions/campaign9.txt", true );
	ParseMissionFromFile( "missions/campaign10.txt", true );
	// L4D1 and additional campaigns, in Valve manifest order.
	ParseMissionFromFile( "missions/campaign12.txt", true );
	ParseMissionFromFile( "missions/campaign13.txt", true );
	ParseMissionFromFile( "missions/campaign14.txt", true );
	ParseMissionFromFile( "missions/campaign15.txt", true );
	ParseMissionFromFile( "missions/campaign16.txt", true );
	ParseMissionFromFile( "missions/campaign17.txt", true );
	ParseMissionFromFile( "missions/campaign18.txt", true );
	ParseMissionFromFile( "missions/campaign19.txt", true );
	ParseMissionFromFile( "missions/credits.txt", true );

	const char *missionDirs[] = { "missions", "missions/GFS" };
	for ( int d = 0; d < ARRAYSIZE( missionDirs ); ++d )
	{
		CUtlVector<CUtlString> files;
		g_pFileSystem->FindFileAbsoluteList( files, CFmtStr( "%s/*.txt", missionDirs[d] ), "GAME" );
		FOR_EACH_VEC( files, i )
		{
			char name[MAX_PATH];
			V_FileBase( files[i].Get(), name, sizeof( name ) );
			CFmtStr relative( "%s/%s.txt", missionDirs[d], name );
			char resolved[MAX_PATH];
			uint64 id = 0;
			if ( g_pFileSystem->RelativePathToFullPath( relative, "GAME", resolved, sizeof( resolved ) ) )
			{
				V_FixSlashes( resolved, '/' );
				if ( const char *workshop = V_stristr( resolved, "addons/workshop/" ) )
					sscanf( workshop + sizeof( "addons/workshop/" ) - 1, "%llu.vpk", &id );
			}
			ParseMissionFromFile( relative, false, id );
		}
	}
#else
	ParseMissionFromFile( "missions/demo.txt", true );
#endif
	

	// Make game mode copies
	MakeGameModeCopy( "coop", "realism" );
	// SvS has independent game rules, but every campaign chapter is available
	// for testing. Explicit SvS chapter lists remain supported for custom maps.
	if ( m_pKeyValues->FindKey( "GameModes/survivorsvssurvivors" ) )
		MakeGameModeCopy( "coop", "survivorsvssurvivors" );
	for ( KeyValues *pMode = m_pKeyValues->FindKey( "GameModes" )->GetFirstTrueSubKey(); pMode; pMode = pMode->GetNextTrueSubKey() )
	{
		// If the game mode has a different base, then we need to make a copy
		char const *szMode = pMode->GetName();
		char const *szBaseMode = pMode->GetString( "base", szMode );
		if ( Q_stricmp( szMode, szBaseMode ) && Q_stricmp( szMode, "gfs" ) )
		{
			MakeGameModeCopy( szBaseMode, szMode );
		}

		// Create "teamversus", "teamscavenge", "team..." game modes for all 8-player modes
		if ( pMode->GetInt( "maxplayers" ) > 4 && !StringHasPrefix( szMode, "team" ) && Q_stricmp( szMode, "survivorsvssurvivors" ) )
		{
			CFmtStr sTeamModeName( "team%s", szMode );
			MakeGameModeCopy( szMode, sTeamModeName );
			m_pKeyValues->FindKey( "GameModes" )->FindKey( sTeamModeName )->SetInt( "x360ctx", pMode->GetInt( "x360ctx" ) + 1 );
		}
	}


	// Set the 'vanilla' flag for each mode
	KeyValues *pGameModes = m_pKeyValues->FindKey( "GameModes", true );
	if ( pGameModes )
	{
		// Load the addon config file
		KeyValues::AutoDelete autodelete_AddonConfig( "AddonConfig" );
		if ( autodelete_AddonConfig->LoadFromFile( g_pFileSystem, "cfg/addonconfig.cfg", "GAME" ) )
		{
			KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); 
			while ( modeName ) 
			{
				const char *szGameMode = modeName->GetName();
				CFmtStr sBaseGameMode( "%s%s", StringHasPrefix( szGameMode, "team" ) ? "team" : "", modeName->GetString( "base", szGameMode ) );

				// check if this mode should allow custom content - check the mode, else the base mode, else the defaut.
				const char *szBaseGameMode = modeName->GetString( "base", szGameMode );
				bool bVanilla = autodelete_AddonConfig->GetBool( szGameMode, autodelete_AddonConfig->GetBool( szBaseGameMode, autodelete_AddonConfig->GetBool( "default" ) ) );
				modeName->SetBool( "vanilla",  bVanilla );

				modeName = modeName->GetNextTrueSubKey();
			}
		}
	}


	int visible = 0;
	KeyValues *all = m_pKeyValues->FindKey( "Missions" );
	for ( KeyValues *mode = m_pKeyValues->FindKey( "GameModes" )->GetFirstTrueSubKey(); mode; mode = mode->GetNextTrueSubKey() )
	{
		int count = 0;
		const char *name = mode->GetName();
		KeyValues *base = m_pKeyValues->FindKey( "GameModes" )->FindKey( mode->GetString( "base", name ) );
		const bool single = mode->GetBool( "singlechapter", base && base->GetBool( "singlechapter" ) );
		KeyValues *index = mode->FindKey( "missions", true );
		for ( KeyValues *mission = all->GetFirstTrueSubKey(); mission; mission = mission->GetNextTrueSubKey() )
		{
			const int chapters = mission->GetInt( CFmtStr( "modes/%s/chapters", name ) );
			if ( chapters <= 0 ) continue;
			index->SetPtr( mission->GetName(), mission );
			// Legacy Terror callers still use the flat pointer index.
			mode->SetPtr( mission->GetName(), mission );
			if ( !mission->GetBool( "gfs_mission" ) && Q_stricmp( mission->GetName(), "credits" ) )
				count += single ? chapters : 1;
		}
		mode->SetInt( "missions", count );
		if ( mode->GetBool( "mutation" ) && !mode->GetBool( "hidden" ) && !mode->GetBool( "team" ) )
			++visible;
	}
	Msg( "MissionManager: native L4D2 catalog loaded %d visible mutations from GAME mounts.\n", visible );
	DevMsg( "Loading Mission Data Finished\n" );
}

void CMatchExtTerror::DebugPrint()
{
	KeyValuesDumpAsDevMsg( m_pKeyValues, 1, 0 );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( mission_reload, "Reload mission metadata" )
{
	MatchExtTerror().Initialize();
}

CON_COMMAND_F( mission_debug_print, "Print all mission metadata", FCVAR_DEVELOPMENTONLY )
{
	MatchExtTerror().DebugPrint();
}

// Read-only self-test of the native map index, including inherited mutation chapters.
CON_COMMAND( mission_native_check, "Validate native L4D2 mission/chapter lookup." )
{
	CMatchExtTerror &catalog = MatchExtTerror();
	KeyValues *modes = catalog.GetAllModes();
	KeyValues *missions = catalog.GetAllMissions();
	if ( !modes || !missions )
	{
		Warning( "Native L4D2 catalog check: unavailable.\n" );
		return;
	}
	int checked = 0, failed = 0;
	KeyValues settings( "settings" );
	for ( KeyValues *mode = modes->GetFirstTrueSubKey(); mode; mode = mode->GetNextTrueSubKey() )
	{
		const char *name = mode->GetName();
		if ( !Q_stricmp( name, "gfs" ) )
			continue; // GFS has a separate mission-selection path.
		settings.SetString( "game/mode", name );
		for ( KeyValues *mission = missions->GetFirstTrueSubKey(); mission; mission = mission->GetNextTrueSubKey() )
		{
			if ( mission->GetBool( "gfs_mission" ) )
				continue;
			KeyValues *chapterList = mission->FindKey( CFmtStr( "modes/%s", name ) );
			if ( !chapterList )
				continue;
			settings.SetString( "game/campaign", mission->GetName() );
			for ( int chapter = 1; chapter <= chapterList->GetInt( "chapters" ); ++chapter )
			{
				settings.SetInt( "game/chapter", chapter );
				KeyValues *expected = chapterList->FindKey( CFmtStr( "%d", chapter ) );
				KeyValues *actualMission = NULL;
				KeyValues *actual = catalog.GetMapInfo( &settings, &actualMission );
				++checked;
				if ( !expected || actual != expected || actualMission != mission )
				{
					++failed;
					if ( failed <= 8 )
						Warning( "Native L4D2 lookup failed: %s/%s/%d.\n", name, mission->GetName(), chapter );
				}
			}
		}
	}
	Msg( "Native L4D2 catalog check: %d chapter lookups, %d failures.\n", checked, failed );
}

KeyValues *CMatchExtTerror::GetAllMissions()
{
	if ( !m_pKeyValues )
		Initialize();

	return m_pKeyValues->FindKey( "Missions", true );
}

KeyValues *CMatchExtTerror::GetAllModes()
{
	if ( !m_pKeyValues )
		Initialize();
	return m_pKeyValues->FindKey( "GameModes", true );
}

KeyValues *CMatchExtTerror::GetGameModeInfo( const char *mode )
{
	KeyValues *modes = GetAllModes();
	return mode && *mode ? modes->FindKey( mode ) : modes;
}

KeyValues *CMatchExtTerror::GetRandomMission( KeyValues *settings, uint64 dlcMask )
{
	if ( !settings )
		return NULL;

	const char *requested = settings->GetString( "game/mode", "coop" );
	const char *base = ResolveMissionMode( requested );
	KeyValues *mode = GetGameModeInfo( requested );
	KeyValues *baseMode = GetGameModeInfo( base );
	const bool singleChapter = mode
	    ? mode->GetBool( "singlechapter", baseMode && baseMode->GetBool( "singlechapter" ) )
	    : baseMode && baseMode->GetBool( "singlechapter" );
	const bool allowAddons = mode && mode->GetBool( "addon" );
	const CFmtStr chapterKey( "modes/%s/chapters", mode ? requested : base );
	KeyValues *selected = NULL;
	int totalWeight = 0;
	for ( KeyValues *mission = GetAllMissions()->GetFirstTrueSubKey(); mission; mission = mission->GetNextTrueSubKey() )
	{
		const uint64 required = mission->GetUint64( "dlcmask" );
		const int chapters = mission->GetInt( chapterKey.Get() );
		if ( mission->GetBool( "gfs_mission" ) || chapters < 1 || ( !allowAddons && !mission->GetBool( "builtin" ) ) ||
		     mission->GetBool( "dlcrequired" ) || ( required & dlcMask ) != required ||
		     !Q_stricmp( mission->GetString( "name" ), "credits" ) )
			continue;
		const int weight = ( singleChapter ? chapters : 1 ) * ( required ? 2 : 1 );
		totalWeight += weight;
		if ( RandomInt( 1, totalWeight ) <= weight )
			selected = mission;
	}
	return selected;
}

// Get server map information for the session settings
KeyValues *CMatchExtTerror::GetMapInfo( KeyValues *pSettings, KeyValues **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;
	if ( !pSettings )
		return NULL;
	if ( !m_pKeyValues )
		Initialize();

	char const *szGameMode = pSettings->GetString( "game/mode", NULL );
	if ( !szGameMode || !*szGameMode )
		return NULL;
	// Mission chapter lists belong to the mode base, including mutations.
	if ( !GetAllModes()->FindKey( szGameMode ) || !Q_stricmp( szGameMode, "gfs" ) )
		szGameMode = ResolveMissionMode( szGameMode );

	char const *szCampaign = pSettings->GetString( "game/campaign", NULL );
	if ( !szCampaign || !*szCampaign )
		return NULL;

	int nMapNumber = pSettings->GetInt( "game/chapter", 0 );
	if ( nMapNumber <= 0 )
		return NULL;

	// Find the campaign key
	KeyValues *pMissionKey =
	    (KeyValues *)m_pKeyValues->GetPtr( CFmtStr( "GameModes/%s/missions/%s", szGameMode, szCampaign ), NULL );
	if ( !pMissionKey )
		return NULL;

	// Find the total number of chapters in that mission's game mode
	int numChapters = pMissionKey->GetInt( CFmtStr( "modes/%s/chapters", szGameMode ), 0 );
	if ( nMapNumber > numChapters )
		return NULL;

	KeyValues *pChapterKey = pMissionKey->FindKey( CFmtStr( "modes/%s/%d", szGameMode, nMapNumber ) );
	if ( !pChapterKey )
		return NULL;

	if ( ppMissionInfo )
		*ppMissionInfo = pMissionKey;

	return pChapterKey;
}

KeyValues *CMatchExtTerror::GetMapInfoByBspName( KeyValues *pSettings, char const *szBspMapName,
                                                 KeyValues **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;
	if ( !pSettings )
		return NULL;
	if ( !m_pKeyValues )
		Initialize();

	Assert( szBspMapName );
	if ( !szBspMapName || !*szBspMapName )
		return NULL;

	char const *szGameMode = pSettings->GetString( "game/mode", NULL );
	if ( !szGameMode || !*szGameMode )
		return NULL;
	// Mission chapter lists belong to the mode base, including mutations.
	if ( !GetAllModes()->FindKey( szGameMode ) || !Q_stricmp( szGameMode, "gfs" ) )
		szGameMode = ResolveMissionMode( szGameMode );

	// Walk all the missions in that game mode
	KeyValues *pModeMissions = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s/missions", szGameMode ) );
	if ( !pModeMissions )
		return NULL;

	for ( KeyValues *pMissionName = pModeMissions->GetFirstValue(); pMissionName;
	      pMissionName = pMissionName->GetNextValue() )
	{
		KeyValues *pMission = (KeyValues *)pMissionName->GetPtr();
		if ( !pMission )
			continue;

		KeyValues *pChapters = pMission->FindKey( CFmtStr( "modes/%s", szGameMode ) );
		if ( !pChapters )
			continue;

		int numChapters = pChapters->GetInt( "chapters" );
		for ( int k = 1; k <= numChapters; ++k )
		{
			KeyValues *pMap = pChapters->FindKey( CFmtStr( "%d", k ) );
			if ( !pMap )
				break;

			char const *szBspName = pMap->GetString( "map" );
			if ( !Q_stricmp( szBspName, szBspMapName ) )
			{
				if ( ppMissionInfo )
					*ppMissionInfo = pMission;

				return pMap;
			}
		}
	}

	return NULL;
}

