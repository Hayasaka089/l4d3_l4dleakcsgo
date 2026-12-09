//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#ifndef ASW_GAMESTATS_SHARED_H
#define ASW_GAMESTATS_SHARED_H
#ifdef _WIN32
#pragma once
#endif
#include "cbase.h"
#include "tier1/utlvector.h"
#include "tier1/utldict.h"
#include "shareddefs.h"
#include "asw_shareddefs.h"
#include "asw_marine_skills.h"

enum ASWGameStatsVersions_t
{
	ASW_GAMESTATS_FILE_VERSION = 001,
	ASW_GAMESTATS_MAGIC = 0xDEADBEEF
};

enum ASWGameStatsLumpIds_t
{
	ASWSTATS_LUMP_VERSION = 1,
	ASWSTATS_LUMP_MAPHEADER,
	ASWSTATS_LUMP_MARINE_KILLED,
	ASWSTATS_LUMP_MARINE_DAMAGED,	
	ASWSTATS_LUMP_BREADCRUMBS,
	ASWSTATS_LUMP_RELOADS,
	ASWSTATS_LUMP_PICKUPS,
	ASWSTATS_LUMP_ALIEN_SPAWNS,
	ASWSTATS_LUMP_ALIEN_DEATHS,
	ASWSTATS_LUMP_MARINES,
	ASWSTATS_LUMP_TEAM,
	ASWSTATS_LUMP_ENDTAG,
	MAX_LUMP_COUNT
};

struct ASW_Gamestats_Version_t
{
	int m_iMagic;			// always ASW_GAMESTATS_MAGIC
	int m_iVersion;
};

//=============================================================================
//
// ASW Game Level Stats Data
//
struct ASW_Gamestats_LevelStats_t
{
public:

	ASW_Gamestats_LevelStats_t();
	~ASW_Gamestats_LevelStats_t();
	ASW_Gamestats_LevelStats_t( const ASW_Gamestats_LevelStats_t &stats );

	// Level start and end
	void Init( const char *pszMapName, int nIPAddr, short nPort, float flStartTime );
	void Shutdown( float flEndTime );

	void Accumulate( ASW_Gamestats_LevelStats_t *pOther )
	{
		m_Header.Accumulate( pOther->m_Header );
		m_aMarineDeaths.AddVectorToTail( pOther->m_aMarineDeaths );
		m_aMarineTookDamage.AddVectorToTail( pOther->m_aMarineTookDamage );
		m_aBreadcrumbs.AddVectorToTail( pOther->m_aBreadcrumbs );
		m_aReloads.AddVectorToTail( pOther->m_aReloads );
		m_aPickups.AddVectorToTail( pOther->m_aPickups );
		m_aAlienSpawns.AddVectorToTail( pOther->m_aAlienSpawns );
		m_aAlienDeaths.AddVectorToTail( pOther->m_aAlienDeaths );
		m_aMarines.AddVectorToTail( pOther->m_aMarines );
		m_aTeam.AddVectorToTail( pOther->m_aTeam );
	}
public:

	// Level header data.
	struct LevelHeader_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_MAPHEADER;	// Lump ids.
		char			m_szMapName[64];							// Name of the map.
		unsigned int	m_nIPAddr;									// IP Address of the server - 4 bytes stored as an int.
		unsigned short	m_nPort;									// Port the server is using.
		int				m_iTotalTime;								// time taken on that map

		void Accumulate( LevelHeader_t &other )
		{
			m_iTotalTime += other.m_iTotalTime;
		}
	};

	// Player deaths.
	struct MarineDeathsLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_MARINE_KILLED;	// Lump ids.
		float			fTime;										// Time of the event
		short			nPosition[3];								// Position of death.
		byte			iAttackerClass;								// class of the attacker
		byte			iMarineProfile;								// which marine this is
		byte			iLightLevel;								// how much light is on the marine
	};

	// Player damage.
	struct MarineTookDamageLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_MARINE_DAMAGED;	// Lump ids.
		float			fTime;										// Time of the event
		short			nMarinePosition[3];
		short			nAttackerPosition[3];						// Position of attacker.
		byte			iAttackerClass;								// class of the attacker
		short			iDamage;									// Total damage.
		byte			iMarineProfile;								// which marine this is
		byte			iLightLevel;								// how much light is on the marine
	};

	// Breadcrumb trail of marine positions over time
	struct BreadcrumbLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_BREADCRUMBS;	// Lump ids.
		float			fTime;										// Time of the event
		short			nMarinePosition[3];
		byte			iMarineProfile;								// which marine this is
	};

	// Reload locations
	struct ReloadLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_RELOADS;	// Lump ids.
		float			fTime;										// Time of the event
		short			nMarinePosition[3];
		byte			iMarineProfile;								// which marine this is
		byte			iWeaponClass;								// which weapon it is
	};

	// Pickup locations
	struct PickupLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_PICKUPS;	// Lump ids.
		float			fTime;										// Time of the event
		short			nMarinePosition[3];
		byte			iMarineProfile;								// which marine this is
		byte			iPickupClass;								// which weapon they picked up
		byte			iDroppedClass;								// which weapon they dropped, if any
	};

	struct AlienSpawnsLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_ALIEN_SPAWNS;	// Lump ids.
		float			fTime;										// Time of the event
		short			nPosition[3];
		byte			iAlienClass;
	};
	
	struct AlienDeathsLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_ALIEN_DEATHS;	// Lump ids.
		float			fTime;										// Time of the event
		short			nPosition[3];
		byte			iAlienClass;
		byte			iAttackerClass;								// class of whoever killed this alien
	};

	// information about the selected marines
	struct MarinesLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_MARINES;	// Lump ids.
		byte			iMarineProfile;								// which marine this is
		byte			iPrimaryEquip;								// stats class of equipment selected in briefing
		byte			iSecondaryEquip;
		byte			iExtraEquip;
		byte			iMarineSkill[ASW_NUM_MARINE_SKILLS];		// marine skill points at start of mission (after briefing)
		bool			bTakenWoundDamage;
		bool			bHealthHalved;

		short			nKills;										// how many aliens he's killed
		byte			iAccuracy;									// from 1-100
		short			nFriendlyFireDamage;
		short			nDamageTaken;
		short			nShotsFired;
		short			nClassSpecific;								// aliens burned/health healed/fast hacks
		byte			iSkillPointsAwarded;
	};

	// stats for the whole team, per attempt
	struct TeamLump_t
	{
		static const unsigned short LumpId = ASWSTATS_LUMP_TEAM;	// Lump ids.
 
		float			fTimeTaken;
		short			nKills;
		short			nRetryNum;
		byte			iNumPlayers;							// at start of mission
		bool			bCampaign;
		byte			iDifficulty;
		byte			iSkill;
		byte			iMaxPlayers;
	};

	// Data.
	LevelHeader_t						m_Header;						// Level header.
	CUtlVector<MarineDeathsLump_t>		m_aMarineDeaths;				// Vector of marine deaths.
	CUtlVector<MarineTookDamageLump_t>	m_aMarineTookDamage;			// Vector of marine damage.	
	CUtlVector<BreadcrumbLump_t>		m_aBreadcrumbs;					// trail of marine movements
	CUtlVector<ReloadLump_t>			m_aReloads;						// weapon reload locations
	CUtlVector<PickupLump_t>			m_aPickups;						// items taken by marines
	CUtlVector<AlienSpawnsLump_t>		m_aAlienSpawns;
	CUtlVector<AlienDeathsLump_t>		m_aAlienDeaths;
	CUtlVector<MarinesLump_t>			m_aMarines;
	CUtlVector<TeamLump_t>				m_aTeam;						// data about the whole team, per attempt

	// Temporary data.
	bool							m_bInitialized;		// Has the map Map Stat Data been initialized.
	float							m_flRoundStartTime;

	// converts entity classnames into a stat index number used by the above lumps
	static int GetStatsClass( const char *szClassname, const char *szTargetname = NULL);
};

//=============================================================================


// reported stats structure that contains all stats data uploaded from Infested server to Steam.  Note that this
// code will be shared between Infested server and processgamestats, which cracks the data file on the back end
struct ASWReportedStats_t
{
	ASWReportedStats_t();
	~ASWReportedStats_t();
	void Clear();
	ASW_Gamestats_LevelStats_t	*FindOrAddMapStats( const char *szMapName );
#ifdef GAME_DLL
	void AppendCustomDataToSaveBuffer( CUtlBuffer &SaveBuffer );
	bool LoadCustomDataFromBuffer( CUtlBuffer &LoadBuffer );
#endif 

	bool													m_bValidData;
	ASW_Gamestats_LevelStats_t								*m_pCurrentGame;
	CUtlDict<ASW_Gamestats_LevelStats_t, unsigned short>		m_dictMapStats;
};

#endif // ASW_GAMESTATS_SHARED_H
