// LawRocketLauncher.cpp
// Implementation of the LAW rocket launcher for Terror
// Author: Michael Booth, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/lawrocketlauncher.h"
#include "cs_gamerules.h"
#include "terror/terrorshared.h"
#include "effect_dispatch_data.h"

#if defined( CLIENT_DLL )

#include "clientterrorplayer.h"

#else

#include "terrorplayer.h"
#include "lawrocket.h"

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( LawRocketLauncher, DT_WeaponLawRocketLauncher )

BEGIN_NETWORK_TABLE( CLawRocketLauncher, DT_WeaponLawRocketLauncher )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CLawRocketLauncher )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_law_rocket, CLawRocketLauncher );
PRECACHE_WEAPON_REGISTER( weapon_law_rocket );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CLawRocketLauncher )
END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------
CLawRocketLauncher::CLawRocketLauncher()
{
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::Precache( void )
{
#ifdef OLD_CODE
	BaseClass::Precache();
	PrecacheModel( "models/weapons/w_missile.mdl" );
	PrecacheScriptSound( "LawRocketLauncher.Deploy" );
#else
	BaseClass::Precache();

	PrecacheModel( "models/weapons/w_missile.mdl" );
	PrecacheScriptSound( "LawRocket.Launch" );
	PrecacheScriptSound( "LawRocketLauncher.Deploy" );

#ifndef CLIENT_DLL
	UTIL_PrecacheOther( "law_rocket" );
#endif
#endif
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::Spawn( void )
{
#ifdef OLD_CODE
	Precache();
	m_iClip1 = -1;
	BaseClass::Spawn();
#else
	BaseClass::Spawn();
	m_iClip1 = -1;
#endif
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::PrimaryAttack( void )
{
#ifdef OLD_CODE
	#ifndef CLIENT_DLL
		CTerrorPlayer *player = GetPlayerOwner();
		if ( player )
		{
			player->EmitSound( "LawRocket.Launch" );
			player->SetPunchAngle( QAngle( -15.0f, 0, 0 ) );

			Vector forward;
			player->EyeVectors( &forward );
			const float emitRange = 20.0f;
			trace_t result;
			UTIL_TraceLine( player->EyePosition(), player->EyePosition() + emitRange * forward, MASK_PLAYERSOLID, player, COLLISION_GROUP_NONE, &result );
			if ( !result.DidHit() )
				CLawRocket::Create( player->EyePosition() + emitRange * forward, player->EyeAngles(), player );

			player->Weapon_Drop( this, NULL, NULL );
			UTIL_Remove( this );
		}
	#endif
#else
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player || !player->CanAttack() || !IsWeaponVisible() || m_flNextPrimaryAttack > gpGlobals->curtime )
		return;

	if ( HelpingHandPrimaryAttack() )
		return;

	Vector forward;
	player->EyeVectors( &forward );
	const float emitRange = 20.0f;
	const Vector launchPosition = player->EyePosition() + emitRange * forward;
	trace_t result;
	UTIL_TraceLine( player->EyePosition(), launchPosition, MASK_PLAYERSOLID, player, COLLISION_GROUP_NONE, &result );

#ifndef CLIENT_DLL
	if ( !result.DidHit() )
		CLawRocket::Create( launchPosition, player->EyeAngles(), player );
#endif

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	WeaponSound( SINGLE );
	player->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );
	player->SetPunchAngle( QAngle( -15.0f, 0.0f, 0.0f ) );
	player->OnWeaponFired();
	player->DoMuzzleFlash();
	SuppressHelpingHands();
	MarkAsHoldingFireButton();

	const float nextAttack = gpGlobals->curtime + 0.5f;
	m_flNextPrimaryAttack = nextAttack;
	m_flNextSecondaryAttack = nextAttack;
	SetWeaponIdleTime( gpGlobals->curtime + 1.0f );

#ifndef CLIENT_DLL
	player->Weapon_Drop( this, NULL, NULL );
	UTIL_Remove( this );
#endif
#endif
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::SecondaryAttack( void )
{
	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------
bool CLawRocketLauncher::Deploy( void )
{
#ifdef OLD_CODE
	EmitSound( "LawRocketLauncher.Deploy" );
	return BaseClass::Deploy();
#else
	if ( !BaseClass::Deploy() )
		return false;

	EmitSound( "LawRocketLauncher.Deploy" );
	return true;
#endif
}


//--------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CLawRocketLauncher::WeaponIdle( void )
{
#ifdef OLD_CODE
#else
	BaseClass::WeaponIdle();
#endif
}



