// SurvivorHealSelf.cpp	
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorhealself.h"

#include "survivorbot/survivorlegs/survivorlegswait.h"
#include "weapons/terrorweapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorHealSelf::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_waitTimer.Start( 10.0f );
	m_pushedWaitLegs = false;
	if ( !me || !me->GetIntentionInterface() )
		return Done( "Cannot access survivor intention" );

	// Stop moving only if this action successfully owns a legs-stack entry.
	m_pushedWaitLegs = me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );
	return m_pushedWaitLegs ? Continue() : Done( "Could not push heal wait behavior" );
}


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorHealSelf::Update( SurvivorBot *me, float interval )
{
	if ( me->GetHealth() + me->GetHealthBuffer() > 15 && me->GetProgressBarPercent() < 0.5f &&
		 me->GetTeamSituation().HasNearbyPinnedFriend( 400.0f ) )
		return Done( "A nearby pinned teammate needs help" );
		// Hayasaka890

	CTerrorWeapon *pKit = me->GetTerrorWeapon( WEAPON_FIRST_AID_KIT );
	if ( !pKit )
	{
		return Done( "I don't have a first aid kit" );
	}

	if ( m_waitTimer.IsElapsed() )
	{
		// heal finished
		return Done( "Done waiting" );
	}

	const bool finishingHeal = me->IsPerformingActionOnSelf( USE_ACTION_HEALING ) &&
		me->GetHealth() + me->GetHealthBuffer() > 25.0f && me->GetProgressBarPercent() >= 0.25f;
	if ( !me->IsAlive() ||
		 me->IsIncapacitated() ||
		 me->IsDominatedBySpecialInfected() ||
		 ( !finishingHeal && ( me->IsIT() || me->GetTimeSinceAttackedByEnemy() < 3.0f ) ) )
	{
		return Done( "I am dead, dying, or at the mercy of the infected" );
	}

	// this must be 75 to match healing self in a checkpoint, dont look at temp health
	if ( me->GetHealth() > 75 )
	{
		return Done( "I've been healed already" );
	}

	if ( me->IsActionBeingPerformedOnMe() && !me->IsPerformingActionOnSelf() )
	{
		return Done( "Someone is healing me or giving me ammo" );
	}

	// switch to and consume healing item
	if ( me->GetActiveWeapon() == pKit )
	{
		me->PressFireButton();
	}
	else
	{
		me->Weapon_Switch( pKit );
	}
	
	return Continue();
}


//------------------------------------------------------------------------------
void SurvivorHealSelf::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->ReleaseFireButton();
	if ( m_pushedWaitLegs )
	{
		m_pushedWaitLegs = false;
		if ( me->GetIntentionInterface() )
			me->GetIntentionInterface()->PopLegsStack();
	}
	me->EquipWeapon();
	// Hayasaka890
}


//------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorHealSelf::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
	{
		// ignore friendly fire
		return TryContinue();
	}

	if ( me->IsPerformingActionOnSelf( USE_ACTION_HEALING ) && !me->IsIncapacitated() &&
		 me->GetHealth() + me->GetHealthBuffer() > 25.0f &&
		 me->GetProgressBarPercent() >= 0.25f && info.GetDamage() < 15.0f )
		return TryToSustain();
	return TryDone( RESULT_CRITICAL, "Injured while healing myself" );
}


//------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorHealSelf::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL, "Shoved while healing myself" );
}





//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
SurvivorActionResult SurvivorTakePills::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_waitTimer.Start( 4.0f );

	// Pills/adrenaline do not require us to stop following the team.
	return Continue();
}


//------------------------------------------------------------------------------
SurvivorActionResult SurvivorTakePills::Update( SurvivorBot *me, float interval )
{
	if ( !me->IsAlive() || me->IsIncapacitated() || me->IsDominatedBySpecialInfected() ||
		 ( me->IsActionBeingPerformedOnMe() && !me->IsPerformingActionOnSelf() ) )
	{
		return Done( "Cannot use medication right now" );
	}
	// Hayasaka890

	CBaseCombatWeapon *pHealingItem = me->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS );
	CTerrorWeapon *pills = ToTerrorWeapon( pHealingItem );
	if ( !pills )
	{
		return Done( "I don't have any pills or adrenaline" );
	}

	if ( m_waitTimer.IsElapsed() )
	{
		return Done( "Done waiting" );
	}

	// switch to and consume healing item					
	if ( me->GetActiveWeapon() == pills )
	{
		me->PressFireButton();
	}
	else
	{
		me->Weapon_Switch( pills );
	}

	return Continue();
}


//------------------------------------------------------------------------------
void SurvivorTakePills::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->ReleaseFireButton();
	me->EquipWeapon();
	// Hayasaka890
}
