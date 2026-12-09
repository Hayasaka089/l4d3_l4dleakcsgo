//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef ASW_GAMESTATS_H
#define ASW_GAMESTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "gamestats.h"
#include "asw_gamestats_shared.h"
#include "gameeventlistener.h"

class CASW_Player;
class CASW_Marine;

//=============================================================================
//
// Infested Game Stats Class
//
class CASWGameStats : public CBaseGameStats, public CGameEventListener, public CAutoGameSystem
{
public:

	// Constructor/Destructor.
	CASWGameStats( void );
	~CASWGameStats( void );

	virtual void Clear( void );

	virtual bool UseOldFormat() { return false; }
	virtual bool AddDataForSend( KeyValues *pKV, StatSendType_t sendType );

	virtual bool Init();

	// Events.
	virtual void Event_LevelInit( void );
	virtual void Event_LevelShutdown( float flElapsed );

	void Event_MarineKilled( CASW_Marine *pMarine, const CTakeDamageInfo &info );
	void Event_MarineTookDamage( CASW_Marine *pMarine, const CTakeDamageInfo &info );
	void Event_MarineBreadcrumb( CASW_Marine *pMarine );
	void Event_MarineReloading( CASW_Marine *pMarine, const char *szWeaponClass );
	void Event_MarineTookPickup( CASW_Marine *pMarine, const char *szPickupClass, const char *szDroppedClass );
	void Event_AlienSpawned( CBaseEntity *pAlien );
	void Event_AlienKilled( CBaseEntity *pAlien, const CTakeDamageInfo &info );
	void Event_MissionStarted();
	void Event_MissionComplete( bool bSuccess );

	virtual void FireGameEvent( IGameEvent * event );

	void AccumulateGameData();
	void ClearCurrentGameData();

	// Utilities.
	ASW_Gamestats_LevelStats_t	*GetCurrentMap( void )			{ return m_reportedStats.m_pCurrentGame; }

private:
	void AddEndOfMissionStats();
	bool m_bAddedEndOfMissionStats;

	int GetStatsClassForEquip( int iEquipIndex, bool bExtra );
	int GetStatsClassForMarine( int iMarineProfileIndex );

public:
	ASWReportedStats_t			m_reportedStats;		// Stats which are uploaded from TF server to Steam
};

extern CASWGameStats CASW_GameStats;

#endif // ASW_GAMESTATS_H
