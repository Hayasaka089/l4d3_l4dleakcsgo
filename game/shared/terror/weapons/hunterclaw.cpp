// HunterClaw.cpp
// Definition of player zombie Claws for Terror, Hunter style
// Author: Graham Smallwood, Sept 2006
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/hunterclaw.h"

#if !defined( CLIENT_DLL )
	#include "terrorgamerules.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( HunterClaw, DT_WeaponHunterClaw )

BEGIN_NETWORK_TABLE( CHunterClaw, DT_WeaponHunterClaw )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flClawChargeStart ) ),
	RecvPropFloat( RECVINFO( m_flClawChargeDamageScale ) ),
#else
	SendPropFloat( SENDINFO( m_flClawChargeStart ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flClawChargeDamageScale ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CHunterClaw )
#ifdef CLIENT_DLL
	DEFINE_PRED_FIELD( m_flClawChargeStart, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flClawChargeDamageScale, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
#endif
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_hunter_claw, CHunterClaw );
PRECACHE_WEAPON_REGISTER( weapon_hunter_claw );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CHunterClaw )
	END_DATADESC()
#endif

ConVar z_hunter_claw_allow_charge( "z_hunter_claw_allow_charge", "0", FCVAR_REPLICATED | FCVAR_RELEASE, "Enable charged Hunter melee with hold and release of +attack2." );
ConVar z_hunter_claw_start_buildup_time( "z_hunter_claw_start_buildup_time", "0.5", FCVAR_REPLICATED | FCVAR_RELEASE, "Minimum hold time for charge bonus.", true, 0.0f, true, 10.0f );
ConVar z_hunter_claw_max_buildup_time( "z_hunter_claw_max_buildup_time", "3", FCVAR_REPLICATED | FCVAR_RELEASE, "Maximum useful charge time.", true, 0.1f, true, 10.0f );
ConVar z_hunter_claw_buildup_growl_percent( "z_hunter_claw_buildup_growl_percent", "0.5", FCVAR_REPLICATED | FCVAR_RELEASE, "Charge fraction where the hunter starts growling.", true, 0.0f, true, 1.0f );
ConVar z_hunter_claw_charge_damage_multiplier( "z_hunter_claw_charge_damage_multiplier", "2", FCVAR_REPLICATED | FCVAR_RELEASE, "Experimental full-charge damage multiplier.", true, 1.0f, true, 4.0f );
ConVar hunter_pz_claw_dmg("hunter_pz_claw_dmg", "6", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ hunter's regular melee attack");


//--------------------------------------------------------------------------------------------------
void CHunterClaw::Spawn( void )
{
	Precache();

	m_surpressLungeShoveAnim.Invalidate();
	m_flClawChargeStart = -1.0f;
	m_flClawChargeDamageScale = 1.0f;
	m_flClawNextGrowl = 0.0f;

	m_iClip1 = -1;
	BaseClass::Spawn();
}

//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnLungedPlayer( void )
{
#ifdef GAME_DLL
	if ( GetPlayerOwner() && (GetPlayerOwner()->IsAttemptingToPounce() || GetPlayerOwner()->GetPounceVictim()) )
		return;
#endif
	if ( m_surpressLungeShoveAnim.IsElapsed() )
	{
		m_surpressLungeShoveAnim.Start( 1.0f );	// don't keep restarting the shove anim if we hit multiple players
		SendWeaponAnim( ACT_VM_LUNGE_PUSH );
	}
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::SecondaryAttack( void )
{
	CTerrorPlayer *owner = GetPlayerOwner();
	if ( !z_hunter_claw_allow_charge.GetBool() || !owner || owner->IsBot() )
	{
		BaseClass::SecondaryAttack();
		return;
	}
	if ( m_flClawChargeStart < 0.0f && owner->IsAlive() && !owner->IsGhost() &&
		!owner->IsStunned() && !owner->IsStaggering() && !owner->IsLunging() &&
		!owner->GetPounceVictim() && !IsAttacking() && owner->IsReadyToShove() )
	{
		m_flClawChargeStart = gpGlobals->curtime;
		m_flClawNextGrowl = gpGlobals->curtime;
	}
}

void CHunterClaw::ItemPostFrame( void )
{
	CTerrorPlayer *owner = GetPlayerOwner();
	const bool enabled = z_hunter_claw_allow_charge.GetBool() && owner && !owner->IsBot();
	if ( !enabled || !owner->IsAlive() || owner->IsGhost() || owner->IsStunned() ||
		owner->IsStaggering() || owner->IsLunging() || owner->GetPounceVictim() )
	{
		m_flClawChargeStart = -1.0f;
		if ( !enabled )
			m_flClawChargeDamageScale = 1.0f;
	}
	BaseClass::ItemPostFrame();
	if ( !enabled || m_flClawChargeStart < 0.0f )
		return;
	if ( owner->IsLunging() || owner->GetPounceVictim() || owner->IsStunned() || owner->IsStaggering() )
	{
		m_flClawChargeStart = -1.0f;
		return;
	}
	const float held = MAX( 0.0f, gpGlobals->curtime - m_flClawChargeStart.Get() );
	const float maxCharge = MAX( 0.1f, z_hunter_claw_max_buildup_time.GetFloat() );
	if ( owner->m_nButtons & IN_ATTACK2 )
	{
#ifdef GAME_DLL
		if ( held >= maxCharge * z_hunter_claw_buildup_growl_percent.GetFloat() &&
			gpGlobals->curtime >= m_flClawNextGrowl )
		{
			owner->Vocalize( "HunterZombie.Growl", 1.0f );
			m_flClawNextGrowl = gpGlobals->curtime + 1.0f;
		}
#endif
		return;
	}
	m_flClawChargeStart = -1.0f;
	const float minCharge = MIN( z_hunter_claw_start_buildup_time.GetFloat(), maxCharge );
	const float fraction = held < minCharge ? 0.0f : clamp( held / maxCharge, 0.0f, 1.0f );
	m_flClawChargeDamageScale = 1.0f + fraction * ( z_hunter_claw_charge_damage_multiplier.GetFloat() - 1.0f );
	BaseClass::SecondaryAttack();
}

void CHunterClaw::TrySwing( float attackInterval, float swingDuration, float range )
{
	CTerrorPlayer *me = GetPlayerOwner();
	if( me == NULL )
		return;

	if ( me->GetPounceVictim() != NULL )
	{
		return;
	}

	BaseClass::TrySwing( attackInterval, swingDuration, range );
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnStunned( float duration )
{
	m_flClawChargeStart = -1.0f;
	m_flClawChargeDamageScale = 1.0f;
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CHunterClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return hunter_pz_claw_dmg.GetFloat() * ( z_hunter_claw_allow_charge.GetBool() && !pAttacker->IsBot() ? m_flClawChargeDamageScale.Get() : 1.0f );
		}
		else
		{
			return TheDirector->GetHunterAttackDamage() * ( z_hunter_claw_allow_charge.GetBool() && !pAttacker->IsBot() ? m_flClawChargeDamageScale.Get() : 1.0f );
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif
