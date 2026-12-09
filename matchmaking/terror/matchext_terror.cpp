//===== Copyright � 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose:
//
//===========================================================================//

#include "matchext_terror.h"
#include "mm_loading_metadata.h"
#include "mm_title_gamesettingsmgr.h"
#include "matchmaking/terror/terror_mode_metadata.h"
#include "vstdlib/random.h"


#include "utlvector.h"
#include "utlstringmap.h"
#include "fmtstr.h"
#include "filesystem.h"
#define L4D_MATCH_INTERFACE_ONLY
#include "matchmaking/left4dead/imatchext_l4d.h"
#undef L4D_MATCH_INTERFACE_ONLY

#define g_pFileSystem g_pFullFileSystem

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CMatchExtTerror::CMatchExtTerror()
{
	m_nMissionRevision = 0;
	m_pKeyValues = NULL;
}

CMatchExtTerror::~CMatchExtTerror()
{
	m_TypedMissions.PurgeAndDeleteElements();
	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}
}

static CMatchExtTerror g_MatchExtTerror;
CMatchExtTerror &MatchExtTerror()
{
	return g_MatchExtTerror;
}
CMatchExtTerror *g_pMatchExtTerror = &g_MatchExtTerror;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CMatchExtTerror, IMatchExtTerror, IMATCHEXT_TERROR_INTERFACE,
                                   g_MatchExtTerror );
class CL4DMatchExtension final : public IMatchExtL4D
{
public:
	KeyValues *GetAllMissions() override { return g_MatchExtTerror.GetAllMissions(); }
	KeyValues *GetAllModes() override { return g_MatchExtTerror.GetAllModes(); }
	KeyValues *GetMapInfo( KeyValues *settings, KeyValues **mission ) override
	{
		return g_MatchExtTerror.GetMapInfo( settings, mission );
	}
	KeyValues *GetMapInfoByBspName( KeyValues *settings, const char *map, KeyValues **mission ) override
	{
		return g_MatchExtTerror.GetMapInfoByBspName( settings, map, mission );
	}
	KeyValues *GetGameModeInfo( const char *mode ) override { return g_MatchExtTerror.GetGameModeInfo( mode ); }
	KeyValues *GetRandomMission( KeyValues *settings, uint64 dlcMask ) override
	{
		return g_MatchExtTerror.GetRandomMission( settings, dlcMask );
	}
};
static CL4DMatchExtension s_L4DMatchExtension;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CL4DMatchExtension, IMatchExtL4D, IMATCHEXT_L4D_INTERFACE,
                                   s_L4DMatchExtension );

void *QueryTerrorL4DMatchExtension( const char *name )
{
	return name && !Q_strcmp( name, IMATCHEXT_L4D_INTERFACE )
	    ? static_cast<IMatchExtL4D *>( &s_L4DMatchExtension ) : NULL;
}



//
// Implementation
//

void CMatchExtTerror::ParseMissionFromFile( char const *szFile, bool bBuiltIn )
{
	KeyValues *pMissionModes = m_pKeyValues->FindKey( "GameModes" );
	KeyValues *pMissionsRoot = m_pKeyValues->FindKey( "Missions" );
	if ( !pMissionsRoot || !pMissionModes )
		return;

	// See if we already have this mission
	if ( m_mapFilesLoaded.Find( szFile ) != m_mapFilesLoaded.InvalidIndex() )
		return;
	m_mapFilesLoaded[szFile] = NULL;

	KeyValues *missionKeys = new KeyValues( "mission" );
	KeyValues::AutoDelete autodelete_missionKeys( missionKeys ); // allows for early error-return

	// Prefer local manifests over mounted L4D2 packs.
	bool bLoadResult = missionKeys->LoadFromFile( g_pFileSystem, szFile, "GAME_WRITE" );
	if ( !bLoadResult )
		bLoadResult = missionKeys->LoadFromFile( g_pFileSystem, szFile, "GAME" );
	if ( !bLoadResult )
	{
		Warning( "MissionManager:  Mission file \"%s\" is malformed, failed to parse.\n", szFile );
		return;
	}

	// GFSMission preserves native metadata and adds per-chapter Escape rules.
	missionKeys->SetBool( "gfs_mission", !Q_stricmp( missionKeys->GetName(), "GFSMission" ) );

	const char *name = missionKeys->GetString( "name", NULL );
	const char *campaignVersion = missionKeys->GetString( "version", NULL );

	if ( !name || !campaignVersion )
	{
		Warning( "MissionManager:  Mission file \"%s\" is missing name and version\n", szFile );
		return;
	}

	// Check invalid characters
	for ( char const *pCharCheck = name; *pCharCheck; ++pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) ) )
		{
			Warning(
			    "MissionManager:  Only alphanumeric characters allowed in mission name: \"%s\" in \"%s\"\n",
			    name, szFile );
			return;
		}
	}
	for ( char const *pCharCheck = campaignVersion; *pCharCheck; ++pCharCheck )
	{
		char const c = *pCharCheck;
		if ( !( c >= '0' && c <= '9' ) )
		{
			Warning(
			    "MissionManager:  Only numeric characters allowed in mission version: \"%s\" in \"%s\"\n",
			    campaignVersion, szFile );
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
		         name, szFile, m_mapMissionsLoaded[name]->GetString( "cfgfile" ) );
		return;
	}

	DevMsg( "\tMission %s ver %s loading...\n", name, campaignVersion );

	// Validate DisplayTitle and Description
	char const *szDisplayTitle = missionKeys->GetString( "displaytitle" );
	if ( !szDisplayTitle || !*szDisplayTitle )
		missionKeys->SetString( "displaytitle", name );

	// Set auto-generated fields
	missionKeys->SetName( name );
	missionKeys->SetInt( "builtin", bBuiltIn ? 1 : 0 );
	missionKeys->SetString( "cfgfile", szFile );
	missionKeys->SetString( "cfgtag", sNameVersion );

	// Load game modes
	int numGameModes = 0;
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName;
	      modeName = modeName->GetNextTrueSubKey() )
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
			char const *szDisplayName = pChapterKey->GetString( "displayname" );
			if ( !szDisplayName || !*szDisplayName )
			{
				pChapterKey->SetString( "displayname", CFmtStr( "%s-%s", name, pChapterKey->GetName() ) );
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
			++numChapters;
		}

		if ( !numChapters )
		{
			modes->RemoveSubKey( mode );
			mode->deleteThis();
			mode = NULL;

			Warning( "MissionManager:  Mission file \"%s\" has invalid settings for game mode %s\n", szFile,
			         modeName->GetName() );
			continue;
		}

		mode->SetInt( "chapters", numChapters );
		DevMsg( "\t\tloaded %d %s chapters.\n", numChapters, modeName->GetName() );

		++numGameModes;
	}

	if ( !numGameModes )
	{
		Warning(
		    "MissionManager:  Mission file \"%s\" does not have valid data for any supported game mode\n",
		    szFile );
		return;
	}

	//
	// Bind the loaded mission keys into the system
	//
	m_mapFilesLoaded[szFile] = missionKeys;
	m_mapMissionsLoaded[name] = missionKeys;

	pMissionsRoot->AddSubKey( missionKeys );
	autodelete_missionKeys.Assign( NULL ); // prevent automatic deletion

	// Register all the loaded game modes
	for ( KeyValues *modeName = pMissionModes->GetFirstTrueSubKey(); modeName;
	      modeName = modeName->GetNextTrueSubKey() )
	{
		KeyValues *mode = modes->FindKey( modeName->GetName() );
		if ( !mode )
			continue;

		modeName->SetPtr( name, missionKeys );
	}

	DevMsg( "\tMission %s ver %s loaded %d game modes.\n", name, campaignVersion, numGameModes );
}

void CMatchExtTerror::MakeGameModeCopy( char const *szGameMode, char const *szCopyName )
{
	// Fix the GameModes key
	if ( KeyValues *pKeyMode = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szGameMode ) ) )
	{
		pKeyMode = pKeyMode->MakeCopy();
		pKeyMode->SetName( szCopyName );
		m_pKeyValues->FindKey( "GameModes" )->AddSubKey( pKeyMode );
	}

	// Fix all missions
	KeyValues *pMission = GetAllMissions();
	for ( pMission = pMission ? pMission->GetFirstTrueSubKey() : NULL; pMission;
	      pMission = pMission->GetNextTrueSubKey() )
	{
		if ( KeyValues *pKeyMode = pMission->FindKey( CFmtStr( "modes/%s", szGameMode ) ) )
		{
			pKeyMode = pKeyMode->MakeCopy();
			pKeyMode->SetName( szCopyName );
			pMission->FindKey( "modes" )->AddSubKey( pKeyMode );
		}
	}
}

void CMatchExtTerror::Initialize()
{
	++m_nMissionRevision;
	m_TypedMissions.PurgeAndDeleteElements();
	DevMsg( "Loading Mission Data\n" );
	MEM_ALLOC_CREDIT();

	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}

	m_mapFilesLoaded.Purge();
	m_mapMissionsLoaded.Purge();

	m_pKeyValues = new KeyValues( "Terror" );
	KeyValues *modes = m_pKeyValues->FindKey( "GameModes", true );
	KeyValues modeCatalog( "GameModes" );
	LoadTerrorModeCatalog( g_pFileSystem, &modeCatalog );
	modes->MergeResourceBase( &modeCatalog );
	const char *baseModes[] = { "coop", "versus", "survival", "scavenge" };
	for ( int i = 0; i < ARRAYSIZE( baseModes ); ++i )
		modes->FindKey( baseModes[i], true );
	m_pKeyValues->FindKey( "Missions", true );
	if ( !g_pFileSystem )
	{
		Warning( "Matchmaking mission filesystem is unavailable\n" );
		return;
	}

	//
	// Parse built-in missions
	//

#ifndef _DEMO
	// Built-in order: L4D3, L4D2, L4D1.
	// L4D3 placeholders.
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

	//
	// Search missions using the wildcards
	//
	// Preserve the flat Valve mission list and discover the GFS collection.
	const char *missionDirectories[] = { "missions", "missions/GFS" };
	for ( int directory = 0; directory < ARRAYSIZE( missionDirectories ); ++directory )
	{
		char pattern[MAX_PATH];
		V_snprintf( pattern, sizeof( pattern ), "%s/*.txt", missionDirectories[directory] );
		Q_FixSlashes( pattern );
		FileFindHandle_t handle = FILESYSTEM_INVALID_FIND_HANDLE;
		const char *found = g_pFileSystem->FindFirstEx( pattern, "GAME", &handle );
		while ( found )
		{
			if ( !g_pFileSystem->FindIsDirectory( handle ) )
			{
				char filename[MAX_PATH];
				V_snprintf( filename, sizeof( filename ), "%s/%s", missionDirectories[directory], found );
				ParseMissionFromFile( filename, false );
			}
			found = g_pFileSystem->FindNext( handle );
		}
		if ( handle != FILESYSTEM_INVALID_FIND_HANDLE ) g_pFileSystem->FindClose( handle );
	}

#else
	ParseMissionFromFile( "missions/demo.txt", true );
#endif


#ifndef _DEMO
	// Make game mode copies
	MakeGameModeCopy( "versus", "teamversus" );
	MakeGameModeCopy( "scavenge", "teamscavenge" );
	MakeGameModeCopy( "coop", "realism" );
#endif

	DevMsg( "Loading Mission Data Finished\n" );
}

void CMatchExtTerror::DebugPrint()
{
	KeyValuesDumpAsDevMsg( m_pKeyValues, 1, 0 );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( mission_reload, "Reload mission metadata" )
{
	g_MatchExtTerror.Initialize();
}

CON_COMMAND_F( mission_debug_print, "Print all mission metadata", FCVAR_DEVELOPMENTONLY )
{
	g_MatchExtTerror.DebugPrint();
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
	const CFmtStr chapterKey( "modes/%s/chapters", base );
	KeyValues *selected = NULL;
	int totalWeight = 0;
	for ( KeyValues *mission = GetAllMissions()->GetFirstTrueSubKey(); mission; mission = mission->GetNextTrueSubKey() )
	{
		const uint64 required = mission->GetUint64( "dlcmask" );
		const int chapters = mission->GetInt( chapterKey.Get() );
		if ( chapters < 1 || ( !allowAddons && !mission->GetBool( "builtin" ) ) ||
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
	szGameMode = ResolveMissionMode( szGameMode );

	char const *szCampaign = pSettings->GetString( "game/campaign", NULL );
	if ( !szCampaign || !*szCampaign )
		return NULL;

	int nMapNumber = pSettings->GetInt( "game/chapter", 0 );
	if ( nMapNumber <= 0 )
		return NULL;

	// Find the campaign key
	KeyValues *pMissionKey =
	    (KeyValues *)m_pKeyValues->GetPtr( CFmtStr( "GameModes/%s/%s", szGameMode, szCampaign ), NULL );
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
	szGameMode = ResolveMissionMode( szGameMode );

	// Walk all the missions in that game mode
	KeyValues *pModeMissions = m_pKeyValues->FindKey( CFmtStr( "GameModes/%s", szGameMode ) );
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

const MissionModeInfo_t *MissionInfo_t::FindMode( const char *name ) const
{
	for ( int i = 0; i < m_Modes.Count(); ++i )
		if ( !Q_stricmp( m_Modes[i].m_strModeName.Get(), name ) )
			return &m_Modes[i];
	return NULL;
}

const MissionChapterInfo_t *MissionInfo_t::GetChapterInfo( const char *mode, int chapter ) const
{
	const MissionModeInfo_t *m = FindMode( mode );
	if ( m )
		for ( int i = 0; i < m->m_Chapters.Count(); ++i )
			if ( m->m_Chapters[i].m_nChapter == chapter )
				return &m->m_Chapters[i];
	return NULL;
}

const char *MissionInfo_t::GetFirstMap( const char *mode ) const
{
	const MissionChapterInfo_t *c = GetChapterInfo( mode, 1 );
	return c ? c->m_strMap.Get() : "";
}

const char *MissionInfo_t::GetNextMap( const char *mode, int chapter ) const
{
	const MissionChapterInfo_t *c = GetChapterInfo( mode, chapter + 1 );
	return c ? c->m_strMap.Get() : "";
}

bool MissionInfo_t::SupportsMode( const char *mode ) const
{
	return FindMode( mode ) != NULL;
}

const CUtlVector<MissionInfo_t *> &CMatchExtTerror::GetMissions() const
{
	if ( !m_pKeyValues )
		const_cast<CMatchExtTerror *>( this )->Initialize();
	if ( m_TypedMissions.Count() )
		return m_TypedMissions;
	KeyValues *all = const_cast<CMatchExtTerror *>( this )->GetAllMissions();
	for ( KeyValues *kv = all ? all->GetFirstTrueSubKey() : NULL; kv; kv = kv->GetNextTrueSubKey() )
	{
		MissionInfo_t *view = new MissionInfo_t;
		view->m_pRawKV = kv->MakeCopy();
		view->m_strName = kv->GetName();
		view->m_strFileName = kv->GetString( "cfgfile" );
		view->m_nVersion = kv->GetInt( "version", 1 );
		view->m_nSurvivorSet = GetTerrorMissionSurvivorSet( kv );
		view->m_bBuiltin = kv->GetBool( "builtin" );
		view->m_bAddon = !view->m_bBuiltin;
		view->m_nDLCRequired = kv->GetInt( "dlcrequired" );
		view->m_strAuthor = kv->GetString( "author" );
		view->m_strWebsite = kv->GetString( "website" );
		view->m_strDisplayTitle = kv->GetString( "displaytitle" );
		view->m_strDescription = kv->GetString( "description" );
		view->m_strImage = kv->GetString( "image" );
		view->m_strOuttroImage = kv->GetString( "outtroimage" );
		view->m_strMeleeWeapons = kv->GetString( "meleeweapons" );
		view->m_bAllowCola = kv->GetBool( "allow_cola" );
		view->m_bAllowDiesel = kv->GetBool( "allow_diesel" );
		view->m_bNoWpnRestore = kv->GetBool( "no_wpn_restore" );
		view->m_bNoFemaleBoomers = kv->GetBool( "no_female_boomers" );
		view->m_bNoCSWeapons = kv->GetBool( "no_cs_weapons" );
		KeyValues *poster = kv->FindKey( "poster" );
		if ( poster )
		{
			view->m_strPosterImage = poster->GetString( "posterImage" );
			view->m_strPosterImageWidescreen = poster->GetString( "posterImage_widescreen" );
			view->m_bPosterFullscreen = poster->GetBool( "fullscreen" );
			view->m_strPosterTitle = poster->GetString( "posterTitle" );
			view->m_nPosterTitleY = poster->GetInt( "posterTitle_y" );
			view->m_strPosterTagline = poster->GetString( "posterTagline" );
			view->m_nPosterTaglineY = poster->GetInt( "posterTagline_y" );
			view->m_bL4D2Names = poster->GetBool( "l4d2_names" );
			view->m_strCharacterOrder = poster->GetString( "character_order" );
		}
		KeyValues *modes = kv->FindKey( "modes" );
		for ( KeyValues *mode = modes ? modes->GetFirstTrueSubKey() : NULL; mode;
		      mode = mode->GetNextTrueSubKey() )
		{
			int i = view->m_Modes.AddToTail();
			MissionModeInfo_t &typed = view->m_Modes[i];
			typed.m_strModeName = mode->GetName();
			for ( int c = 1; c <= mode->GetInt( "chapters" ); ++c )
			{
				KeyValues *chapter = mode->FindKey( CFmtStr( "%d", c ) );
				if ( !chapter )
					continue;
				MissionChapterInfo_t value;
				value.m_nChapter = c;
				value.m_strMap = chapter->GetString( "map" );
				value.m_strDisplayName = chapter->GetString( "displayname" );
				value.m_strImage = chapter->GetString( "image" );
				value.m_nX360Ctx = chapter->GetInt( "x360ctx", -1 );
				value.m_bRevisitable = chapter->GetBool( "revisitable" );
				value.m_strRevisitSource = chapter->GetString( "revisit_source" );
				value.m_nVersusCompletionScore = chapter->GetInt( "VersusCompletionScore" );
				typed.m_Chapters.AddToTail( value );
			}
		}
		m_TypedMissions.AddToTail( view );
	}
	return m_TypedMissions;
}

const MissionInfo_t *CMatchExtTerror::GetMissionByIndex( int i ) const
{
	return GetMissions().IsValidIndex( i ) ? GetMissions()[i] : NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByName( const char *name ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		if ( !Q_stricmp( all[i]->m_strName.Get(), name ) )
			return all[i];
	return NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByFileBasename( const char *name ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
	{
		char base[MAX_PATH];
		V_FileBase( all[i]->m_strFileName.Get(), base, sizeof( base ) );
		if ( !Q_stricmp( base, name ) )
			return all[i];
	}
	return NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByMap( const char *map ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		for ( int m = 0; m < all[i]->m_Modes.Count(); ++m )
			for ( int c = 0; c < all[i]->m_Modes[m].m_Chapters.Count(); ++c )
				if ( !Q_stricmp( all[i]->m_Modes[m].m_Chapters[c].m_strMap.Get(), map ) )
					return all[i];
	return NULL;
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfo( const char *campaign, const char *mode, int chapter,
                                                         const MissionInfo_t **mission ) const
{
	KeyValues *settings = new KeyValues( "settings" );
	KeyValues::AutoDelete cleanup( settings );
	settings->SetString( "game/campaign", campaign );
	settings->SetString( "game/mode", mode );
	settings->SetInt( "game/chapter", chapter );
	return GetMapInfoFromSettings( settings, mission );
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfoFromSettings( KeyValues *settings,
                                                                     const MissionInfo_t **mission ) const
{
	if ( mission )
		*mission = NULL;
	KeyValues *rawMission = NULL;
	KeyValues *raw = const_cast<CMatchExtTerror *>( this )->GetMapInfo( settings, &rawMission );
	const MissionInfo_t *typed = rawMission ? FindMissionByName( rawMission->GetName() ) : NULL;
	if ( mission )
		*mission = typed;
	return typed && raw ? typed->GetChapterInfo( ResolveMissionMode( settings->GetString( "game/mode" ) ),
	                                             raw->GetInt( "chapter" ) )
	                    : NULL;
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfoByBspName( const char *map,
                                                                  const MissionInfo_t **mission ) const
{
	if ( mission )
		*mission = NULL;
	const MissionInfo_t *typed = FindMissionByMap( map );
	if ( !typed )
		return NULL;
	if ( mission )
		*mission = typed;
	for ( int m = 0; m < typed->m_Modes.Count(); ++m )
	{
		KeyValues *settings = new KeyValues( "settings" );
		KeyValues::AutoDelete cleanup( settings );
		settings->SetString( "game/mode", typed->m_Modes[m].m_strModeName.Get() );
		KeyValues *raw = const_cast<CMatchExtTerror *>( this )->GetMapInfoByBspName( settings, map, NULL );
		if ( raw )
			return typed->GetChapterInfo( ResolveMissionMode( settings->GetString( "game/mode" ) ),
			                              raw->GetInt( "chapter" ) );
	}
	return NULL;
}

const char *CMatchExtTerror::ResolveMapName( const char *campaign, const char *mode, int chapter ) const
{
	const MissionChapterInfo_t *info = GetMapInfo( campaign, mode, chapter );
	return info ? info->m_strMap.Get() : "";
}

int CMatchExtTerror::GetNumChapters( const char *campaign, const char *mode ) const
{
	const MissionInfo_t *mission = FindMissionByName( campaign );
	const MissionModeInfo_t *info = mission ? mission->FindMode( ResolveMissionMode( mode ) ) : NULL;
	return info ? info->m_Chapters.Count() : 0;
}

void CMatchExtTerror::GetCampaignList( CUtlVector<const MissionInfo_t *> &out ) const
{
	out.RemoveAll();
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		out.AddToTail( all[i] );
}
