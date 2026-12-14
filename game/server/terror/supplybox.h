//========= Copyright (c) 2026 Hayasaka890, All rights reserved. ============//
//
// Purpose: Survivors vs Survivors supply purchases and timed interaction.
//
//=============================================================================//
#ifndef TERROR_SUPPLYBOX_H
#define TERROR_SUPPLYBOX_H
#ifdef _WIN32
#pragma once
#endif

#include "baseanimating.h"

class CTerrorPlayer;

// Hammer-authored candidate position; the Director chooses a subset each round.
class CSupplyBoxSpawn : public CPointEntity
{
public:
 DECLARE_CLASS( CSupplyBoxSpawn, CPointEntity );
 DECLARE_DATADESC();
 CSupplyBoxSpawn() : m_iVisibleTeam(0), m_iWeight(1) {}
 void Spawn() OVERRIDE;
 void Precache() OVERRIDE;
 int m_iVisibleTeam;
 int m_iWeight;
};

class CSupplyBox : public CBaseAnimating
{
public:
	DECLARE_CLASS( CSupplyBox, CBaseAnimating );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CSupplyBox();
	void Precache() OVERRIDE;
	void Spawn() OVERRIDE;
	 int ObjectCaps() OVERRIDE;
 int UpdateTransmitState() OVERRIDE;
 int ShouldTransmit( const CCheckTransmitInfo *pInfo ) OVERRIDE;
 bool IsVisibleToTeam( int team ) const;
	void UpdateOnRemove() OVERRIDE;
	void SupplyUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value );
	void SupplyThink();
	static bool PrepareRound();
private:
	bool CanPurchase( CTerrorPlayer *player ) const;
	void CancelPurchase();
	void RollPrice();
	bool SpawnReward();
	int m_iMinPrice;
	int m_iMaxPrice;
	CNetworkVar( int, m_iPrice );
	float m_flOpenTime;
	float m_flCooldown;
	float m_flFinish;
	CNetworkVar( float, m_flReady );
	CNetworkVar( int, m_iVisibleTeam );
	int m_iStartHealth;
	EHANDLE m_hBuyer;
	EHANDLE m_hSpawnPoint;
	COutputEvent m_OnOpened;
	COutputEvent m_OnCancelled;
};
#endif
