// SurvivorReviveFriend.cpp	
// Revive an incapacitated or ledge-hanging friend
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorrevivefriend.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar sb_revive_friend_distance( "sb_revive_friend_distance", "125.0", FCVAR_CHEAT );

extern ConVar SurvivorIncapacitatedHealth;

//-----------------------------------------------------------------------------------------------------------------
SurvivorReviveFriend::SurvivorReviveFriend( CTerrorPlayer *teammate ) : SurvivorUseObject( teammate )
{
}


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorReviveFriend::InitialContainedAction( SurvivorBot *me )
{
	// attack enemies on the way
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReviveFriend::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	if ( !me || !me->GetIntentionInterface() || !m_object.Get() || m_object->IsMarkedForDeletion() )
		return Done( "Revive target or intention unavailable" );

	// tell our legs to move us to the object
	if ( m_object.Get() != NULL )
	{
		// switch leg behavior to approaching
		// Incapacitated and ledge hanging friends are immobile, and its very important that we approach the use point directly, 
		// not the teammate itself.  This is particularly true for ledge hangers, or we will fall off, too.
		m_pushedUseLegs = me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( GetUsePoint( me, m_object ) ) );
	}

	return m_pushedUseLegs ? Continue() : Done( "Could not push revive approach" );
}


//----------------------------------------------------------------------------------------------
/**
 * Return true when we have finished using the object.
 * In this case, when our friend has been revived.
 */
bool SurvivorReviveFriend::IsUseFinished( SurvivorBot *me ) const
{
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();

	return ( victim && victim->IsAlive() && !victim->IsIncapacitated() && !victim->IsHangingFromLedge() );
}


//-----------------------------------------------------------------------------------------------------------------
float SurvivorReviveFriend::GetUseRange( SurvivorBot *me, CBaseEntity *object ) const
{
	return sb_revive_friend_distance.GetFloat();
}


//----------------------------------------------------------------------------------------------
/**
 * Return position on object where we can use it
 */
const Vector &SurvivorReviveFriend::GetUsePoint( SurvivorBot *me, CBaseEntity *object ) const
{
	CTerrorPlayer *player = ToTerrorPlayer( object );
	if ( player )
	{
		if ( player->IsHangingFromLedge() )
		{
#if 0 // The L4D1 way
			m_usePoint = player->GetHangPosition();
#else // The L4D2 way (sjb)
			// Fixes bugs where bots can't save someone hanging over a high ledge, and all
			// cases of bots falling off of ledges when trying to save another survivor.
			// Make the use point close to the area where the survivor fell from.

			// !!! THIS NEEDS TO MATCH WHAT'S IN CTerrorPlayer::UpdateIncapacitatedAndRevival() !!!
			Vector vHangNormal2D( player->GetHangNormal().x, player->GetHangNormal().y, 0.0f );
			m_usePoint = player->GetHangPosition() + VEC_VIEW - ( vHangNormal2D * 32.0f );
#endif
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				NDebugOverlay::HorzArrow( player->GetHangPosition(), m_usePoint, 5.0, 255, 0, 255, 255, true, 10.0f );
			}
			return m_usePoint;
		}
	}

	return object->WorldSpaceCenter();
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorReviveFriend::OnStartUse( SurvivorBot *me )
{
	BaseClass::OnStartUse( me );
	
	me->OnFavorGiven( (CTerrorPlayer *)m_object.Get() );
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorReviveFriend::ShouldGiveUp( SurvivorBot *me ) const
{
	// is friend still revivable
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();

	if ( victim == NULL )
	{
		// they quit
		return true;
	}

	if ( !victim->IsAlive() )
	{
		// they died
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_object ) );
		me->SpeakIfAllowed( "SurvivorBotMovingToReviveFriendWhoDied", SPEECH_PRIORITY_NORMAL, modifiers );
		return true;
	}

	if ( !victim->IsIncapacitated() && !victim->IsHangingFromLedge() )
		return true; // Someone else already got them back on their feet.

	if ( victim->IsPounceVictim() || victim->IsPummelVictim() || victim->IsJockeyVictim() )
	// Hayasaka890
	{
		// don't try to revive until we have dispatched the attacker
		return true;
	}

	// Smokers can pull victims off of ledges who need to be revived
	if ( victim->IsTongueVictim() && !victim->IsHangingFromLedge() )
	{
		// don't try to revive until we have dispatched the attacker
		return true;
	}

#if 0 // Disabling this code. It just creates a confusing situation where a bot (seemingly) randomly stops helping you. (sjb:bots)
	if ( victim->GetTimeSinceAttackedByEnemy() < 1.0f )
	{
		// Someone is harming the survivor we are trying to help up. I will press on and finish
		// the job UNLESS:  
		//  -I'm less than 50% done helping them up. 
		//  -The Victim is very low on 'bleeding out' health.
		if ( me->GetProgressBarPercent() < 0.5f && victim->GetHealth() > (SurvivorIncapacitatedHealth.GetFloat() * 0.33f) )
		{
			return true;
		}
	}
#endif

	// Do not abandon a nearly finished revive unless the action itself is interrupted.
	if ( me->IsReviveTooDangerous( victim ) &&
		 ( !me->IsRevivingSpecificFriend( victim ) || me->GetProgressBarPercent() < 0.75f ) )
		return true;
		// Hayasaka890

	if ( victim->IsBeingRevived() && !me->IsRevivingSpecificFriend( victim ) )
	{
		// someone else is reviving them
		CFmtStr modifiers( "Subject:%s,Savior:%s", DescribeSubject( victim ), DescribeSubject( victim->GetRevivingPlayer() ) );
		me->SpeakIfAllowed( "SurvivorBotSomeoneElseReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );
		return true;
	}

	if ( IsUseStarted( me ) && !me->IsRevivingSpecificFriend( victim ) )
	{
		// we missed the use
		return true;
	}

	// don't give up because of threats - attack them!
	return false;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorReviveFriend::Update( SurvivorBot *me, float interval )
{
	if ( !me || !me->GetBodyInterface() )
		return Done( "Revive body unavailable" );
	IBody *body = me->GetBodyInterface();
	
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();

	if ( victim )
	{
		// look at our friend while we revive him
		if ( IsUseStarted( me ) )
		{
			body->AimHeadTowards( victim->WorldSpaceCenter(), IBody::CRITICAL, 0.1f, NULL, "Looking at friend we are rescuing" );
		}

		// walk as we approach so we don't fall
		const float walkRange = 150.0f;
		const Vector &usePoint = GetUsePoint( me, victim );

		if ( me->IsDistanceBetweenLessThan( usePoint, walkRange ) )
		{
			me->PressWalkButton();
		}
	}

	// we are extending a simpler behavior
	return BaseClass::Update( me, interval );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorReviveFriend::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	CTerrorPlayer *victim = ToTerrorPlayer( m_object );
	if ( !victim || !victim->IsAlive() )
		return TryDone( RESULT_IMPORTANT, "Revive target no longer available" );
	if ( me->IsIncapacitated() || me->IsDominatedBySpecialInfected() )
		return TryDone( RESULT_CRITICAL, "No longer able to revive" );
	if ( info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
		return TryToSustain();

	// The generic UseObject handler aborts on every injury. Keep an actual
	// revive going through light damage, especially if the patient is dying.
	if ( me->IsRevivingSpecificFriend( victim ) &&
		 me->GetHealth() + me->GetHealthBuffer() > 25.0f &&
		 !me->IsReviveTooDangerous( victim ) &&
		 ( info.GetDamage() < 15.0f || me->GetProgressBarPercent() >= 0.5f || victim->GetHealth() < 50.0f ) )
		return TryToSustain( RESULT_IMPORTANT );

	if ( info.GetAttacker() && info.GetAttacker()->GetTeamNumber() == TEAM_ZOMBIE )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_object ) );
		me->SpeakIfAllowed( "SurvivorBotAbandonedReviveDueToAttack", SPEECH_PRIORITY_NORMAL, modifiers );
	}
	return BaseClass::OnInjured( me, info );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorReviveFriend::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	// ignore threats
	return TryToSustain( RESULT_IMPORTANT );
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorReviveFriend::ShouldHurry( const INextBot *me ) const
{
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();
	if ( victim )
	{
		// if our friend is in trouble, hurry up
		const float combatTime = 3.0f;
		if ( victim->GetTimeSinceAttackedByEnemy() < combatTime )
		{
			// he's being attacked - hurry to him
			return ANSWER_YES;
		}

		if ( victim->GetHealth() < 50 )
		{
			// he's almost dead - hurry!
			return ANSWER_YES;
		}
	}

	return ANSWER_NO;
}


