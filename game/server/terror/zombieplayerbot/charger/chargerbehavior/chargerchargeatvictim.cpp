//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "../charger.h"
#include "chargerchargeatvictim.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar z_charge_max_speed;
extern ConVar z_charge_duration;
// Hayasaka890

//----------------------------------------------------------------------------------------
ChargerChargeAtVictim::ChargerChargeAtVictim( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
ActionResult< Charger > ChargerChargeAtVictim::OnStart( Charger *me, Action< Charger > *priorAction )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "No victim" );
	}

	// reaction time can be super-human, because PZ's can see through walls and anticipate
	switch ( GetSelectedDifficulty() )
	{
	case DIFFICULTY_EASY:
		m_chargeTimer.Start( RandomFloat( 0.2f, 0.66f ) );
		break;

	case DIFFICULTY_NORMAL:
		m_chargeTimer.Start( RandomFloat( 0.1f, 0.33f ) );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_chargeTimer.Start( 0.1f );
		break;
	case DIFFICULTY_APOCALYPSE:
		m_chargeTimer.Start( 0.03f );
		break;
	}

	m_didCharge = false;

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Charger > ChargerChargeAtVictim::Update( Charger *me, float interval )
{
	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Done( "Lost our victim" );
		// Hayasaka890
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability exists!" );
	}

	// Figure out how to figure out that we're done charging.
	if( m_didCharge && !(me->GetFlags() & FL_FROZEN) )
	{
		return Done("Finished Charge");
	}

	if( UTIL_IsFacingWithinTolerance( me, m_victim, 0.6f ) )
	{
		// If my enemy is not behind me, turn to look at them.
		me->GetBodyInterface()->AimHeadTowards( m_victim );
	}

	if ( m_chargeTimer.IsElapsed() && !me->IsCustomAbilityActive() )
	{
		if ( !m_didCharge )
		{
			// The target may have moved during the reaction delay. Re-evaluate before committing.
			if ( me->IsStaggering() || me->IsStunned() || !ability->IsAbilityReadyToFire() ||
				 !UTIL_IsFacingWithinTolerance( me, m_victim, 0.9f ) ||
				 fabsf( me->GetAbsOrigin().z - m_victim->GetAbsOrigin().z ) > 120.0f ||
				 !me->GetVisionInterface()->IsLineOfSightClearToEntity( m_victim ) ||
				 me->IsChargeBlocked( me->WorldSpaceCenter(), m_victim->WorldSpaceCenter() ) )
				return Done( "Charge opportunity lost" );
			// Hayasaka890
			const float range = z_charge_max_speed.GetFloat() * z_charge_duration.GetFloat() * 0.75f;
			if ( me->IsRangeGreaterThan( m_victim, range ) || me->IsRangeLessThan( m_victim, 72.0f ) )
				return Done( "Target left charge range" );
			trace_t trace;
			UTIL_TraceHull( me->WorldSpaceCenter(), m_victim->WorldSpaceCenter(), Vector( -20, -20, -20 ), Vector( 20, 20, 20 ), MASK_NPCSOLID, me, COLLISION_GROUP_NONE, &trace );
			if ( trace.startsolid || trace.allsolid )
				return Done( "Charge starts in solid" );
			if ( trace.fraction < 1.0f && trace.m_pEnt != m_victim.Get() )
			{
				IPhysicsObject *prop = trace.m_pEnt ? trace.m_pEnt->VPhysicsGetObject() : NULL;
				if ( !prop || prop->GetMass() > 250.0f )
					return Done( "Charge path blocked" );
			}
			// Hayasaka890
			// time to charge!!!
			me->PressFireButton();
			m_didCharge = true;
			m_chargeTimer.Invalidate();
			return Continue();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnContact( Charger *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnInjured( Charger *me, const CTakeDamageInfo &info )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnShoved( Charger *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL );
}

