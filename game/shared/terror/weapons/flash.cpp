// Flash.cpp
// Implementation of Pain Pills for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/flash.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#if defined( CLIENT_DLL )
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
	#include "eventlog.h"
	#include "fmtstr.h"
	#include "nextbotinterface.h"
	#include "nextbotmanager.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( Flash, DT_WeaponFlash )

BEGIN_NETWORK_TABLE( CFlash, DT_WeaponFlash )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CFlash )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_flash, CFlash );
PRECACHE_WEAPON_REGISTER( weapon_flash );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CFlash )
END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------------
CFlash::CFlash()
{
}


//--------------------------------------------------------------------------------------------------------
void CFlash::Precache( void )
{
	BaseClass::Precache();

	if ( IsPrecacheAllowed() )
	{
		PrecacheScriptSound( "PainPills.Deploy" );
	}
}


//--------------------------------------------------------------------------------------------------------
void CFlash::Spawn( void )
{
#ifdef OLD_CODE
	m_iClip1 = -1;
	m_pillUseTimer.Invalidate();
	BaseClass::Spawn();
#else
	m_pillUseTimer.Invalidate();
	BaseClass::Spawn();
	m_iClip1 = -1;
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CFlash::Deploy( void )
{
#ifdef OLD_CODE
	CCSPlayer *player = GetPlayerOwner();
	if (player)
	{
		player->EmitSound( "PainPills.Deploy" );
	}

	return BaseClass::Deploy();
#else
	if ( !BaseClass::Deploy() )
		return false;

	CTerrorPlayer *player = GetPlayerOwner();
	if ( player )
		player->EmitSound( "PainPills.Deploy" );

	return true;
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CFlash::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	m_pillUseTimer.Invalidate();

	return BaseClass::Holster( pSwitchingTo );
}


//--------------------------------------------------------------------------------------------------------
void CFlash::SecondaryAttack( void )
{
	if ( m_pillUseTimer.HasStarted() )
		return;

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------
bool CFlash::CanExtendHelpingHand( void ) const
{
	return !m_pillUseTimer.HasStarted() && BaseClass::CanExtendHelpingHand();
}

#ifndef CLIENT_DLL
//--------------------------------------------------------------------------------------------------------
class BlindBots
{
public:
	BlindBots( CBaseEntity *blinder )
	{
		m_blinder = blinder;
	}

	bool operator() ( INextBot *bot )
	{
		bot->OnBlinded( m_blinder );
		return true;
	}

	CBaseEntity *m_blinder;
};


#ifdef OLD_CODE
//--------------------------------------------------------------------------------------------------------
class FlashScreen
{
public:
	bool operator() ( CBasePlayer *player )
	{
		color32 white = { 255, 255, 255, 128 };
		UTIL_ScreenFade( player, white, 0.33f, 0.1f, FFADE_IN | FFADE_PURGE );
		return true;
	}
};
#endif
#endif

//--------------------------------------------------------------------------------------------------------
#ifdef OLD_CODE
void CFlash::PrimaryAttack( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( player == NULL )
		return;

	if ( m_pillUseTimer.HasStarted() )
	{
		return;
	}

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	player->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );

	m_pillUseTimer.Start( SequenceDuration() );

#ifndef CLIENT_DLL
	// emit the blinding flash
	BlindBots blinder( player );
	TheNextBots().ForEachBot( blinder );

	FlashScreen flash;
	ForEachPlayer( flash );

	player->EmitSound( "BlindingFlash" );
#endif
}
#else
void CFlash::PrimaryAttack( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player || !player->CanAttack() || !IsWeaponVisible() )
		return;

	if ( m_pillUseTimer.HasStarted() || m_flNextPrimaryAttack > gpGlobals->curtime )
		return;

	if ( HelpingHandPrimaryAttack() )
		return;

	const float useDuration = MAX( SequenceDuration(), 0.1f );
	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	WeaponSound( SINGLE );
	player->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );
	SuppressHelpingHands();

	m_pillUseTimer.Start( useDuration );
	m_flNextPrimaryAttack = gpGlobals->curtime + useDuration;
	m_flNextSecondaryAttack = gpGlobals->curtime + useDuration;
	SetWeaponIdleTime( gpGlobals->curtime + useDuration );

#ifndef CLIENT_DLL
	// Blind NextBots and all connected players using the current player-index API.
	BlindBots blinder( player );
	TheNextBots().ForEachBot( blinder );

	const color32 white = { 255, 255, 255, 128 };
	for ( int playerIndex = 1; playerIndex <= gpGlobals->maxClients; ++playerIndex )
	{
		CBasePlayer *target = UTIL_PlayerByIndex( playerIndex );
		if ( target )
			UTIL_ScreenFade( target, white, 0.33f, 0.1f, FFADE_IN | FFADE_PURGE );
	}

#endif
}
#endif


//--------------------------------------------------------------------------------------------------------
/**
 * Called when no buttons are pressed
 */
void CFlash::WeaponIdle( void )
{
#ifdef OLD_CODE
#else
	BaseClass::WeaponIdle();
#endif
}


//--------------------------------------------------------------------------------------------------------
/**
 * Called each frame by the player PostThink
 */
void CFlash::ItemPostFrame( void )
{
	BaseClass::ItemPostFrame();

#ifndef CLIENT_DLL
	if ( m_pillUseTimer.HasStarted() && m_pillUseTimer.IsElapsed() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
		if ( player )
		{
			player->Weapon_Drop( this, NULL, NULL );
		}
		UTIL_Remove(this);
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
bool CFlash::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CFlash::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_PAINPILLS;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_PAINPILLS;
	case ACT_VM_DEPLOY_PAINPILLS:
		return ACT_VM_DEPLOY_PAINPILLS_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_PAINPILLS;
	case ACT_VM_MELEE_PAINPILLS:
		return ACT_VM_MELEE_PAINPILLS_LAYER;

	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_USE_PAINPILLS;
	case ACT_VM_USE_PAINPILLS:
		return ACT_VM_USE_PAINPILLS_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_PAINPILLS;
	case ACT_VM_HELPINGHAND_EXTEND_PAINPILLS:
		return ACT_VM_HELPINGHAND_EXTEND_PAINPILLS_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_PAINPILLS;
	case ACT_VM_HELPINGHAND_LOOP_PAINPILLS:
		return ACT_VM_HELPINGHAND_LOOP_PAINPILLS_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_PAINPILLS;
	case ACT_VM_HELPINGHAND_RETRACT_PAINPILLS:
		return ACT_VM_HELPINGHAND_RETRACT_PAINPILLS_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS;
	case ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS:
		return ACT_VM_ITEMPICKUP_EXTEND_PAINPILLS_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_PAINPILLS;
	case ACT_VM_ITEMPICKUP_LOOP_PAINPILLS:
		return ACT_VM_ITEMPICKUP_LOOP_PAINPILLS_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS;
	case ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS:
		return ACT_VM_ITEMPICKUP_RETRACT_PAINPILLS_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CFlash::WeaponTranslateMainActivity( Activity actDesired )
{
	switch( actDesired )
	{
	case ACT_IDLE:
		return ACT_IDLE_GREN;
	case ACT_WALK:
		return ACT_WALK_GREN;
	case ACT_RUN:
		return ACT_RUN_GREN;
	case ACT_CROUCHIDLE:
		return ACT_CROUCHIDLE_GREN;
	case ACT_RUN_CROUCH:
		return ACT_RUN_CROUCH_GREN;
	case ACT_IDLE_INJURED:
		return ACT_IDLE_INJURED_GREN;
	case ACT_WALK_INJURED:
		return ACT_WALK_INJURED_GREN;
	case ACT_RUN_INJURED:
		return ACT_RUN_INJURED_GREN;
	case ACT_IDLE_CALM:
		return ACT_IDLE_GREN;
	case ACT_WALK_CALM:
		return ACT_WALK_GREN;
	case ACT_RUN_CALM:
		return ACT_RUN_GREN;
	#ifdef OLD_CODE
	case ACT_RUN_PULLED:
		return ACT_TERROR_PULLED_RUN_RIFLE;
	#endif

	case ACT_JUMP:
		return ACT_JUMP_ITEM;
	}

	return actDesired;
}


//--------------------------------------------------------------------------------------------------------
Activity CFlash::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_TERROR_USE_PILLS;
	}
}


//--------------------------------------------------------------------------------------------------------
Activity CFlash::GetViewmodelMeleeActivity( void )
{
	return ACT_VM_MELEE;
}


//--------------------------------------------------------------------------------------------------------
Activity CFlash::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY;
}


//--------------------------------------------------------------------------------------------------------
bool CFlash::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
