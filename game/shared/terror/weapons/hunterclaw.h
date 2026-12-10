// HunterClaw.h
// Definition of player zombie Claws for Terror, Hunter style
// Author: Graham Smallwood, Sept 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HUNTER_CLAW_H_
#define _HUNTER_CLAW_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CHunterClaw C_HunterClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CHunterClaw : public CClaw
{
public:
	DECLARE_CLASS( CHunterClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CHunterClaw() { m_flClawChargeStart = -1.0f; m_flClawChargeDamageScale = 1.0f; m_flClawNextGrowl = 0.0f; }

	virtual void Spawn( void );
	virtual void SecondaryAttack( void );
	virtual void ItemPostFrame( void );
	virtual void TrySwing( float attackInterval, float swingDuration, float range );	// try to start a swing in PrimaryAttack/SecondaryAttack.  returns true if a swing starts.

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_HUNTER_CLAW; }

	void OnLungedPlayer( void );
	virtual void OnStunned( float duration );
	virtual void OnOwnerTakeDamage( const CTakeDamageInfo &info );

protected:

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
#endif

private:
	CHunterClaw( const CHunterClaw & ) {}

	CountdownTimer m_surpressLungeShoveAnim;
	CNetworkVar( float, m_flClawChargeStart );
	CNetworkVar( float, m_flClawChargeDamageScale );
	float m_flClawNextGrowl;
};

#endif // _HUNTER_CLAW_H_
