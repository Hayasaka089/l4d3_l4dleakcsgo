//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#ifdef GAME_DLL
#include "gamestats.h"
#endif
#include "asw_gamestats_shared.h"

//-----------------------------------------------------------------------------
// Purpose: Constructor
// Input  :  - 
//-----------------------------------------------------------------------------
ASW_Gamestats_LevelStats_t::ASW_Gamestats_LevelStats_t()
{
	m_bInitialized = false;
	m_flRoundStartTime = 0.0f;	
	m_Header.m_iTotalTime = 0;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
// Input  :  - 
//-----------------------------------------------------------------------------
ASW_Gamestats_LevelStats_t::~ASW_Gamestats_LevelStats_t()
{
	m_aMarineDeaths.Purge();
	m_aMarineTookDamage.Purge();
	m_aBreadcrumbs.Purge();
	m_aReloads.Purge();
	m_aPickups.Purge();
	m_aAlienSpawns.Purge();
	m_aAlienDeaths.Purge();
}

//-----------------------------------------------------------------------------
// Purpose: Copy constructor
// Input  :  - 
//-----------------------------------------------------------------------------
ASW_Gamestats_LevelStats_t::ASW_Gamestats_LevelStats_t( const ASW_Gamestats_LevelStats_t &stats )
{
	m_bInitialized		= stats.m_bInitialized;
	m_flRoundStartTime	= stats.m_flRoundStartTime;
	m_Header			= stats.m_Header;
	m_aMarineDeaths		= stats.m_aMarineDeaths;
	m_aMarineTookDamage	= stats.m_aMarineTookDamage;
	m_aBreadcrumbs		= stats.m_aBreadcrumbs;
	m_aReloads			= stats.m_aReloads;
	m_aPickups			= stats.m_aPickups;
	m_aAlienSpawns		= stats.m_aAlienSpawns;
	m_aAlienDeaths		= stats.m_aAlienDeaths;
	m_aMarines			= stats.m_aMarines;
	m_aTeam				= stats.m_aTeam;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pszMapName - 
//			nIPAddr - 
//			nPort - 
//			flStartTime - 
//-----------------------------------------------------------------------------
void ASW_Gamestats_LevelStats_t::Init( const char *pszMapName, int nIPAddr, short nPort, float flStartTime  )
{
	// Initialize.
	Q_strncpy( m_Header.m_szMapName, pszMapName, sizeof( m_Header.m_szMapName ) );
	m_Header.m_nIPAddr = nIPAddr;
	m_Header.m_nPort = nPort;
	
	// Start the level timer.
	m_flRoundStartTime = flStartTime;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : flEndTime - 
//-----------------------------------------------------------------------------
void ASW_Gamestats_LevelStats_t::Shutdown( float flEndTime )
{
}

struct StatClass_t
{
	int iStatID;
	const char *szEntityClass;
	const char *szEntityName;
};

static StatClass_t s_StatsClasses[]={
	{ 0,	"unknown", "" },

	{ 1,	"asw_marine", "sarge" },
	{ 2,	"asw_marine", "jaeger" },
	{ 3,	"asw_marine", "wildcat" },
	{ 4,	"asw_marine", "wolfe" },
	{ 5,	"asw_marine", "faith" },
	{ 6,	"asw_marine", "bastille" }, 
	{ 7,	"asw_marine", "crash" },
	{ 8,	"asw_marine", "flynn" },
	{ 9,	"asw_marine", "vegas" },

	{ 10,	"asw_barrel_radioactive", "" }, 
	{ 11,	"prop_physics", "" },					{ 11,	"physics_prop", "" },

	{ 12,	"asw_alien_goo", "" },
	{ 13,	"asw_buzzer", "" },
	{ 14,	"asw_drone", "" },
	{ 15,	"asw_drone_jumper", "" },
	{ 16,	"asw_harvester", "" }, 
	{ 17,	"asw_parasite", "" }, 
	{ 18,	"asw_parasite_defanged", "" },
	{ 19,	"asw_shieldbug", "" },
	{ 20,	"asw_queen", "" }, 

	// Weapons and pickups for those weapons resolve to the same stat ID
	{ 21,	"asw_pickup_rifle", "" },				{ 21,	"asw_weapon_rifle", "" },
	{ 22,	"asw_pickup_prifle", "" },				{ 22,	"asw_weapon_prifle", "" },
	{ 23,	"asw_pickup_autogun", "" },				{ 23,	"asw_weapon_autogun", "" },
	{ 24,	"asw_pickup_shotgun", "" },				{ 24,	"asw_weapon_shotgun", "" },
	{ 25,	"asw_pickup_vindicator", "" },			{ 25,	"asw_weapon_vindicator", "" },
	{ 26,	"asw_pickup_flamer", "" },				{ 26,	"asw_weapon_flamer", "" },
	{ 27,	"asw_pickup_pistol", "" },				{ 27,	"asw_weapon_pistol", "" },
	{ 28,	"asw_pickup_railgun", "" },				{ 28,	"asw_weapon_railgun", "" },
	{ 29,	"asw_pickup_pdw", "" },					{ 29,	"asw_weapon_pdw", "" },
	{ 30,	"asw_pickup_grenades", "" },			{ 30,	"asw_weapon_grenades", "" },	
	{ 31,	"asw_pickup_medkit", "" },				{ 31,	"asw_weapon_medkit", "" },
	{ 32,	"asw_pickup_medical_satchel", "" },		{ 32,	"asw_weapon_medical_satchel", "" },
	{ 33,	"asw_pickup_sentry", "" },				{ 33,	"asw_weapon_sentry", "" },
	{ 34,	"asw_pickup_stim", "" },				{ 34,	"asw_weapon_stim", "" },
	{ 35,	"asw_pickup_flares", "" },				{ 35,	"asw_weapon_flares", "" },
	{ 36,	"asw_pickup_mines", "" },				{ 36,	"asw_weapon_mines", "" },
	{ 37,	"asw_pickup_flashlight", "" },			{ 37,	"asw_weapon_flashlight", "" },
	{ 38,	"asw_pickup_welder", "" },				{ 38,	"asw_weapon_welder", "" },
	{ 39,	"asw_pickup_ammo_bag", "" },			{ 39,	"asw_weapon_ammo_bag", "" },
	{ 40,	"asw_pickup_mining_laser", "" },		{ 40,	"asw_weapon_mining_laser", "" },

	{ 41,	"asw_ammo_rifle", "" },				
	{ 42,	"asw_ammo_autogun", "" },			
	{ 43,	"asw_ammo_shotgun", "" },				
	{ 44,	"asw_ammo_vindicator", "" },	
	{ 45,	"asw_ammo_flamer", "" },			
	{ 46,	"asw_ammo_pistol", "" },			
	{ 47,	"asw_ammo_railgun", "" },			
	{ 48,	"asw_ammo_pdw", "" },				
	{ 49,	"asw_ammo_pdw", "" },				
};

int ASW_Gamestats_LevelStats_t::GetStatsClass( const char *szClassname, const char *szTargetname)
{
	if ( szClassname == NULL )
		return 0;

	int num_classes = NELEMS(s_StatsClasses);
	
	for (int i=0;i<num_classes;i++)
	{
		if ( Q_stricmp( szClassname, s_StatsClasses[i].szEntityClass ) )
			continue;
		
		if ( szTargetname && Q_strlen( s_StatsClasses[i].szEntityName ) > 0 && Q_stricmp( szTargetname, s_StatsClasses[i].szEntityName ) )
			continue;

		return s_StatsClasses[i].iStatID;
	}

	//Msg("Failed to get stats class for class=%s name=%s\n", szClassname, szTargetname);
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: constructor
//-----------------------------------------------------------------------------
ASWReportedStats_t::ASWReportedStats_t()
{
	Clear();
	m_bValidData = false;
	m_pCurrentGame = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: destructor
//-----------------------------------------------------------------------------
ASWReportedStats_t::~ASWReportedStats_t()
{
	if ( m_pCurrentGame )
	{
		delete m_pCurrentGame;
		m_pCurrentGame = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Clears data
//-----------------------------------------------------------------------------
void ASWReportedStats_t::Clear()
{
	m_pCurrentGame = NULL;
	m_dictMapStats.Purge();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *szMapName - 
// Output : ASW_Gamestats_LevelStats_t
//-----------------------------------------------------------------------------
ASW_Gamestats_LevelStats_t *ASWReportedStats_t::FindOrAddMapStats( const char *szMapName )
{
	int iMap = m_dictMapStats.Find( szMapName );
	if( iMap == m_dictMapStats.InvalidIndex() )
	{
		iMap = m_dictMapStats.Insert( szMapName );
	}	

	return &m_dictMapStats[iMap];
}

#ifdef GAME_DLL
//-----------------------------------------------------------------------------
// Purpose: Saves data to buffer
//-----------------------------------------------------------------------------
void ASWReportedStats_t::AppendCustomDataToSaveBuffer( CUtlBuffer &SaveBuffer )
{
	// save a version lump at beginning of file
	ASW_Gamestats_Version_t versionLump;
	versionLump.m_iMagic = ASW_GAMESTATS_MAGIC;
	versionLump.m_iVersion = ASW_GAMESTATS_FILE_VERSION;
	CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_VERSION, 1, sizeof( versionLump ), &versionLump );

	// Save data per map.
	for ( int iMap =  m_dictMapStats.First(); iMap != m_dictMapStats.InvalidIndex(); iMap =  m_dictMapStats.Next( iMap ) )
	{
		// Get the current map.
		ASW_Gamestats_LevelStats_t *pCurrentMap = &m_dictMapStats[iMap];
		Assert( pCurrentMap );

		// Write out the lumps.
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_MAPHEADER, 1, sizeof( ASW_Gamestats_LevelStats_t::LevelHeader_t ), static_cast<void*>( &pCurrentMap->m_Header ) );

		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_MARINE_KILLED, pCurrentMap->m_aMarineDeaths.Count(), sizeof( ASW_Gamestats_LevelStats_t::MarineDeathsLump_t ), static_cast<void*>( pCurrentMap->m_aMarineDeaths.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_MARINE_DAMAGED, pCurrentMap->m_aMarineTookDamage.Count(), sizeof( ASW_Gamestats_LevelStats_t::MarineTookDamageLump_t ), static_cast<void*>( pCurrentMap->m_aMarineTookDamage.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_BREADCRUMBS, pCurrentMap->m_aBreadcrumbs.Count(), sizeof( ASW_Gamestats_LevelStats_t::BreadcrumbLump_t ), static_cast<void*>( pCurrentMap->m_aBreadcrumbs.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_RELOADS, pCurrentMap->m_aReloads.Count(), sizeof( ASW_Gamestats_LevelStats_t::ReloadLump_t ), static_cast<void*>( pCurrentMap->m_aReloads.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_PICKUPS, pCurrentMap->m_aPickups.Count(), sizeof( ASW_Gamestats_LevelStats_t::PickupLump_t ), static_cast<void*>( pCurrentMap->m_aPickups.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_ALIEN_SPAWNS, pCurrentMap->m_aAlienSpawns.Count(), sizeof( ASW_Gamestats_LevelStats_t::AlienSpawnsLump_t ), static_cast<void*>( pCurrentMap->m_aAlienSpawns.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_ALIEN_DEATHS, pCurrentMap->m_aAlienDeaths.Count(), sizeof( ASW_Gamestats_LevelStats_t::AlienDeathsLump_t ), static_cast<void*>( pCurrentMap->m_aAlienDeaths.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_MARINES, pCurrentMap->m_aMarines.Count(), sizeof( ASW_Gamestats_LevelStats_t::MarinesLump_t ), static_cast<void*>( pCurrentMap->m_aMarines.Base() ) );
		CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_TEAM, pCurrentMap->m_aTeam.Count(), sizeof( ASW_Gamestats_LevelStats_t::TeamLump_t ), static_cast<void*>( pCurrentMap->m_aTeam.Base() ) );
	}

	// Append an end tag to verify we've reached end of file and data was sane.  (Sometimes we receive stat files that start sane but become filled
	// with garbage partway through.)
	CBaseGameStats::AppendLump( MAX_LUMP_COUNT, SaveBuffer, ASWSTATS_LUMP_ENDTAG, 1, sizeof( versionLump ), &versionLump );
}

//-----------------------------------------------------------------------------
// Purpose: Loads data from buffer
//-----------------------------------------------------------------------------
bool ASWReportedStats_t::LoadCustomDataFromBuffer( CUtlBuffer &LoadBuffer )
{
	// read the version lump of beginning of file and verify version
	bool bGotEndTag = false;
	unsigned short iLump = 0;
	unsigned short iLumpCount = 0;
	if ( !CBaseGameStats::GetLumpHeader( MAX_LUMP_COUNT, LoadBuffer, iLump, iLumpCount ) )
		return false;
	if ( iLump != ASWSTATS_LUMP_VERSION )
	{
		Msg( "Didn't find version header.  Expected lump type ASWSTATS_LUMP_VERSION, got lump type %d.  Skipping file.\n", iLump );
		return false;
	}
	ASW_Gamestats_Version_t versionLump;
	CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( versionLump ), &versionLump );
	if ( versionLump.m_iMagic != ASW_GAMESTATS_MAGIC )
	{
		Msg( "Incorrect magic # in version header.  Expected %x, got %x.  Skipping file.\n", ASW_GAMESTATS_MAGIC, versionLump.m_iMagic );
		return false;
	}
	if ( versionLump.m_iVersion != ASW_GAMESTATS_FILE_VERSION )
	{
		Msg( "Mismatched file version.  Expected file version %d, got %d. Skipping file.\n", ASW_GAMESTATS_FILE_VERSION, versionLump.m_iVersion  );
		return false;
	}

	ASW_Gamestats_LevelStats_t *pCurrentGame = NULL;

	// read all the lumps in the file
	while( CBaseGameStats::GetLumpHeader( MAX_LUMP_COUNT, LoadBuffer, iLump, iLumpCount ) )
	{
		switch ( iLump )
		{
		case ASWSTATS_LUMP_MAPHEADER: 
			{
				ASW_Gamestats_LevelStats_t::LevelHeader_t header;
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::LevelHeader_t ), &header );

				// quick sanity check on some data -- we get some stat files that start out OK but are corrupted later in the file
				if ( header.m_iTotalTime < 0 )
					return false;

				// if there's no interesting data, skip this file.  (Need to have server not send it in this case.)
				if ( header.m_iTotalTime == 0 )
					return false;

				pCurrentGame = FindOrAddMapStats( header.m_szMapName );
				if ( pCurrentGame )
				{
					pCurrentGame->m_Header = header;
				}
				break; 
			}
		case ASWSTATS_LUMP_MARINE_KILLED:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::MarineDeathsLump_t> playerDeaths;

				playerDeaths.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::MarineDeathsLump_t ), static_cast<void*>( playerDeaths.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aMarineDeaths = playerDeaths;
				}
				break;
			}
		case ASWSTATS_LUMP_MARINE_DAMAGED:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::MarineTookDamageLump_t> playerDamage;

				playerDamage.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::MarineTookDamageLump_t ), static_cast<void*>( playerDamage.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aMarineTookDamage = playerDamage;
				}
				break;
			}
		case ASWSTATS_LUMP_BREADCRUMBS:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::BreadcrumbLump_t> breadcrumb;

				breadcrumb.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::BreadcrumbLump_t ), static_cast<void*>( breadcrumb.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aBreadcrumbs = breadcrumb;
				}
				break;
			}
		case ASWSTATS_LUMP_RELOADS:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::ReloadLump_t> reloads;

				reloads.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::ReloadLump_t ), static_cast<void*>( reloads.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aReloads = reloads;
				}
				break;
			}
		case ASWSTATS_LUMP_PICKUPS:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::PickupLump_t> pickups;

				pickups.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::PickupLump_t ), static_cast<void*>( pickups.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aPickups = pickups;
				}
				break;
			}
		case ASWSTATS_LUMP_ALIEN_SPAWNS:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::AlienSpawnsLump_t> spawns;

				spawns.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::AlienSpawnsLump_t ), static_cast<void*>( spawns.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aAlienSpawns = spawns;
				}
				break;
			}
		case ASWSTATS_LUMP_ALIEN_DEATHS:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::AlienDeathsLump_t> deaths;

				deaths.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::AlienDeathsLump_t ), static_cast<void*>( deaths.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aAlienDeaths = deaths;
				}
				break;
			}
		case ASWSTATS_LUMP_MARINES:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::MarinesLump_t> marines;

				marines.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::MarinesLump_t ), static_cast<void*>( marines.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aMarines = marines;
				}
				break;
			}
		case ASWSTATS_LUMP_TEAM:
			{
				CUtlVector<ASW_Gamestats_LevelStats_t::TeamLump_t> team;

				team.SetCount( iLumpCount );
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( ASW_Gamestats_LevelStats_t::TeamLump_t ), static_cast<void*>( team.Base() ) );
				if ( pCurrentGame )
				{
					pCurrentGame->m_aTeam = team;
				}
				break;
			}
		case ASWSTATS_LUMP_ENDTAG:
			{
				// check that end tag is valid -- should be version lump again
				ASW_Gamestats_Version_t versionLump;
				CBaseGameStats::LoadLump( LoadBuffer, iLumpCount, sizeof( versionLump ), &versionLump );
				if ( versionLump.m_iMagic != ASW_GAMESTATS_MAGIC )
				{
					Msg( "Incorrect magic # in version header.  Expected %x, got %x.  Skipping file.\n", ASW_GAMESTATS_MAGIC, versionLump.m_iMagic );
					return false;
				}
				if ( versionLump.m_iVersion != ASW_GAMESTATS_FILE_VERSION )
				{
					Msg( "Mismatched file version.  Expected file version %d, got %d. Skipping file.\n", ASW_GAMESTATS_FILE_VERSION, versionLump.m_iVersion  );
					return false;
				}
				bGotEndTag = true;
				break;
			}

		}
	}

	return bGotEndTag;
}
#endif
