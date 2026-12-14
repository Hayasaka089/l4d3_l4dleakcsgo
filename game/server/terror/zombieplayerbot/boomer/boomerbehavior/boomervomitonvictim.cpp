// BoomerVomitOnVictim.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../boomer.h"
#include "boomervomitonvictim.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieVomitRange;
extern ConVar BoomerVomitDelay;


//----------------------------------------------------------------------------------------
BoomerVomitOnVictim::BoomerVomitOnVictim( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerVomitOnVictim::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		// extremely long delay on EASY difficulty
		m_delayTimer.Start( BoomerVomitDelay.GetFloat() * 2.0f );
		break;

	case DIFFICULTY_NORMAL:
		// long delay on NORMAL difficulty
		m_delayTimer.Start( BoomerVomitDelay.GetFloat() );
		break;

	case DIFFICULTY_HARD:
		m_delayTimer.Start( 0.2f );
		break;

	case DIFFICULTY_IMPOSSIBLE:
		m_delayTimer.Start( 0.0f );
		break;
	}

	m_didVomit = false;

	if ( !IsApocalypseDifficulty() )
		me->Vocalize( "BoomerZombie.Warn" );

	// stop moving
	me->GetLocomotionInterface()->Stop();

	// Expert already has zero delay; evaluate the first shot in this same action update.
	return IsApocalypseDifficulty() ? Update( me, 0.0f ) : Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerVomitOnVictim::Update( Boomer *me, float interval )
{
	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Done( "No victim" );
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No vomit ability!" );
	}

	// watch our victim
	// NOTE: This call tries to look at the victim's eye position, but the first call to
	//		 PlayerBody::Upkeep will start trying to look 70% up the midline of the victim.
	//		 Therefore, the IsLookingAt call below asks the body what it's trying to look at
	//		 rather than assuming it's trying to look at the victim's eye position.
	//
	//		 The bug that this fixes is the boomer becoming unresponsive at close range since
	//		 the angular delta between the eyes and 70% up the midline was such that he
	//		 refused to vomit. (Bugbait #45105, 43400)
	//
	//		 FIXME: This disparity between AimHeadTowards and Upkeep is in all nextbots and should be fixed. See IIntention::SelectTargetPoint
	me->GetBodyInterface()->AimHeadTowards( m_victim, IsApocalypseDifficulty() ? IBody::CRITICAL : IBody::IMPORTANT, 1.0f, NULL, "Aiming vomit at victim" );

	// launch our vomit and wait for it to complete
	if ( m_delayTimer.IsElapsed() ) 
	{
		if ( m_didVomit )
		{
			// wait for vomit to finish
			if ( !ability->IsActive() )
			{
				return Done( "Vomit completed" );
			}
		}
		else
		{
			if ( me->IsStaggering() || me->IsStunned() )
				return Done( "Vomit interrupted by stagger" );
			// Hayasaka890

			if ( me->IsRangeGreaterThan( m_victim, ZombieVomitRange.GetFloat() ) ||
				 !me->GetVisionInterface()->IsAbleToSee( m_victim, IVision::DISREGARD_FOV ) )
			{
				return Done( "Lost my vomit target" );
			}

			// start vomiting
			if ( ability->IsAbilityReadyToFire() && me->GetVisionInterface()->IsLookingAt( IsApocalypseDifficulty() ? m_victim->WorldSpaceCenter() : me->GetBodyInterface()->GetLookAtPos(), IsApocalypseDifficulty() ? 0.85f : 0.95f ) )
			{
				me->PressFireButton();
				m_didVomit = true;
			}
		}
	}

	return Continue();
}

