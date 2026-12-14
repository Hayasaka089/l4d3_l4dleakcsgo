// WitchAttack.cpp	
// The Witch is attacking
// Author: Michael Booth, September 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "obstacle_pushaway.h"	// for isbreakableentity()
#include "award.h"
#include "director.h"
#include "terrorplayer.h"
#include "music.h"
#include "functorutils.h"

#include "ai_speechqueue.h"

#include "zombiebot/infected/infectedstandingactivity.h"
#include "zombiebot/infected/infectedshoved.h"
#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/witch/behavior/witchretreat.h"
#include "zombiebot/witch/behavior/witchkillincapvictim.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieWitchAttackRange;
ConVar ZombieWitchAllowChangeVictim( "z_witch_allow_change_victim", "1", FCVAR_CHEAT );
ConVar z_witch_kill_quota( "z_witch_kill_quota", "1", FCVAR_RELEASE, "Number of survivors a provoked Witch kills before retreating (Apocalypse defaults to 2)", true, 1.0f, true, 8.0f );


//----------------------------------------------------------------------------------------------
/**
 * If a duration is given, give up the attack after that amount of time has passed
 */
WitchAttack::WitchAttack( CBaseEntity *victim )
{
	m_survivorKills = 0;
	SetVictim( victim );
}



//----------------------------------------------------------------------------------------------
ZombieActionResult WitchAttack::OnStart( Infected *me, ZombieAction *priorAction )
{
	Witch *witch = (Witch *)me;

	CBaseEntity *harasser = witch->GetHarasser();
	CTerrorPlayer *harrasserPlayer = NULL;
	if ( harasser == NULL )
	{
		// If we aren't already mad at someone, then record that we blame this guy for setting us off.
		// If he isn't in control of his movement, though, he gets a pass, and we'll blame the person that moved him.
		// We will still attack him; it's just that we'll blame someone else for it when we kill him.
		harasser = GetVictim();
		harrasserPlayer = ToTerrorPlayer( harasser );
		if( harrasserPlayer && harrasserPlayer->GetOtherResponsibleForMovement() )
		{
			harasser = harrasserPlayer->GetOtherResponsibleForMovement();
			harrasserPlayer = ToTerrorPlayer( harasser );
		}

		if( harasser )
			AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch setting harasser to %s(%d).\n", me->entindex(), harrasserPlayer ? harrasserPlayer->GetPlayerName() : "entity", harrasserPlayer ? harrasserPlayer->GetUserID() : harasser->entindex() ) );
		else
			AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch setting harasser to NULL.\n", me->entindex() ) );

		witch->SetHarasser( harasser );
	}
	else
	{
		harrasserPlayer = ToTerrorPlayer( harasser );
	}

	ZombieBotBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	me->EmitSound( "WitchZombie.Scream" );
	m_vocalTimer.Start( 1.0f );
	
	m_attackTimer.Start();

	// rage face
	me->SetFlexWeight( "bite", 1.0f );

	// alert all players
	AI_CriteriaSet context;
	if ( harrasserPlayer ) 
	{
		context.AppendCriteria( "witch_aggro_on", SurvivorCharacterName(harrasserPlayer->GetCharacter()) );
	}
	g_ResponseQueueManager.GetQueue()->Add( "WitchStartAttack", &context, 0.0f, kDRT_ANY, witch );

	if ( me->HasInfectedFlags( INFECTED_FLAG_WITCH_BRIDE ) )
	{
		TheDirector->OnMapInvokedPanicEvent( NULL, PANIC_EVENT_GENERIC_ALWAYS_ALLOW );
	}
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchAttack::Update( Infected *me, float interval )
{
	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	CBaseEntity *victim = GetVictim();
	CTerrorPlayer *playerVictim = ToTerrorPlayer( victim );

	// Count actual kills, not incapacitations or kills by other infected.
	if ( z_witch_kill_quota.GetInt() > 1 )
	{
		if ( m_survivorKills >= z_witch_kill_quota.GetInt() )
			return me->IsOnFire() ? Done( "Witch kill quota reached while burning" ) : ChangeTo( new WitchRetreat, "Witch kill quota reached" );

		if ( !playerVictim || !playerVictim->IsAlive() )
		{
			// Preserve the original provoker (awards/voice); only change the pursuit target.
			if ( SelectNextVictim( me ) )
				return Continue();
		}
	}

	// if we lose our victim, retreat
	if ( victim == NULL || playerVictim == NULL )
	{
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch retreating after target lost.\n", me->entindex() ) );

		if ( me->IsOnFire() )
		{
			// go back to writhing in the fire
			return Done( "Lost our victim" );
		}

		return SuspendFor( new WitchRetreat, "Lost our victim" );
	}


	// look at our victim
	body->AimHeadTowards( victim, IBody::IMPORTANT, 1.0f );
	
	if ( !victim->IsAlive() )
	{
		// our victim is dead
		
		if ( IsASurvivorTeam( victim->GetTeamNumber() ) )
		{
			if ( me->IsOnFire() )
			{
				// keep burning
				AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch flailing on fire after slaying %s(%d).\n", me->entindex(), playerVictim->GetPlayerName(), playerVictim->GetUserID() ) );
				return Done( "Killed our Survivor victim" );
			}
			else
			{			
				// we have slain a Survivor - retreat!
				AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch retreating after slaying %s(%d).\n", me->entindex(), playerVictim->GetPlayerName(), playerVictim->GetUserID() ) );
				return ChangeTo( new WitchRetreat, "Retreating in horror from killing a Survivor" );
			}
		}

		// killed another Infected
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch going back to Angry after killing zombie.\n", me->entindex() ) );
		return Done( "Killed Infected that was harrassing me" );
	}
		
	// stay angry
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );

	// yell and holler
	if ( m_vocalTimer.IsElapsed() )
	{
		me->EmitSound( "WitchZombie.Rage" );
		m_vocalTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	}


	// chase our victim
	const float chaseRange = 30.0f;
	if ( !playerVictim->IsStill() || mover->IsScrambling() || me->IsRangeGreaterThan( playerVictim, chaseRange ) )
	{
		// approach our incap victim at a walk so we don't overrun him
		if ( playerVictim->IsIncapacitated() )
		{
			mover->Walk();
		}
		else
		{
			mover->Run();
		}

		InfectedPathCost cost( me );
		m_chasePath.Update( me, playerVictim, cost );
	}
	else
	{
		// stop
		me->SetAbsVelocity( vec3_origin );

		// make sure our BODY is also facing our victim (exploit fix)
		mover->FaceTowards( playerVictim->GetAbsOrigin() );

		// if we've knocked our victim down, prepare to kill them
		if ( playerVictim->IsIncapacitated() )
		{
			me->EmitSound( "WitchZombie.RageBeforeKillingFrenzy" );

			// suspend for the killing blow, since they are a "kind of" attack and can use the same event handlers
			return SuspendFor( new InfectedStandingActivity( ACT_TERROR_WITCH_KILL_DISPLAY, -1.0f, new WitchKillIncapVictim( victim ) ), "Victim is incapacitated - going in for the kill" );
		}
	}

	if ( !mover->IsScrambling() )
	{
		// start swinging if we get close - overlay claw swing onto running animation
		if ( me->IsRangeLessThan( victim, 1.5f * ZombieWitchAttackRange.GetFloat() ) )
		{
			// if we are close enough, hit our victim
			if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
			{
				// don't swing unless we can actually hit them
				if ( me->GetVisionInterface()->IsLineOfSightClearToEntity( victim ) )
				{
					me->AddGesture( ACT_TERROR_ATTACK );

					// Assume will hit and reset stagger tracking
					m_previousStaggers.RemoveAll();
				}
			}
		}
	
		// set animation state	
		if ( body->IsActualPosture( IBody::STAND ) )
		{
			if ( me->IsOnFire() )
			{
				if ( !body->IsActivity( ACT_TERROR_RUN_ON_FIRE_INTENSE ) )
				{
					body->StartActivity( ACT_TERROR_RUN_ON_FIRE_INTENSE );
				}
			}
			else if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_RUN_INTENSE );
			}
		}
		else if ( !body->IsActivity( ACT_TERROR_CROUCH_RUN_INTENSE ) )
		{
			body->StartActivity( ACT_TERROR_CROUCH_RUN_INTENSE );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void WitchAttack::OnEnd( Infected *me, ZombieAction *nextAction )
{
	// stop any attacks in progress (ie: don't finish our swing as we die)
	me->RemoveGesture( ACT_TERROR_ATTACK );

	// lose rage face
	me->SetFlexWeight( "bite", 0.0f );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT )
	{
		// we can only hit our desired victim (or any non-player entity)
		((Witch *)me)->DoAttack( GetVictim() );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// WitchAttack consumes child-action damage events before WitchBehavior can
	// apply its explosive-stumble response.
	const float damageRatio = info.GetDamage() / ( info.GetMaxDamage() + 0.001f );
	if ( ( info.GetDamageType() & DMG_BLAST ) && damageRatio > 0.5f )
	{
		WitchLocomotion *mover = static_cast< WitchLocomotion * >( me->GetLocomotionInterface() );
		if ( mover )
		{
			mover->SetSpeedLimit( ZombieWitchSpeedInjured.GetFloat() );
		}

		if ( info.GetInflictor() )
		{
			me->GetBodyInterface()->AimHeadTowards( info.GetInflictor(), IBody::IMPORTANT );
		}

		me->EmitSound( "WitchZombie.Rage" );
		return TrySuspendFor( new InfectedShoved( info.GetInflictor() ) );
	}

	// keep on attacking
	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnOtherKilled( Infected *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	if ( victim && IsASurvivorTeam( victim->GetTeamNumber() ) && info.GetAttacker() == me )
	{
		++m_survivorKills;
		m_unreachableVictims.RemoveAll();
	}
	return TryContinue();
}

bool WitchAttack::SelectNextVictim( Infected *me )
{
	CTerrorPlayer *best = NULL;
	float bestDistance = FLT_MAX;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *candidate = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !candidate || !candidate->IsAlive() || !candidate->IsOnASurvivorTeam() || candidate->IsObserver() ||
			 m_unreachableVictims.Find( EHANDLE( candidate ) ) != -1 )
			continue;

		const float distance = ( candidate->GetAbsOrigin() - me->GetAbsOrigin() ).LengthSqr();
		if ( distance < bestDistance )
		{
			bestDistance = distance;
			best = candidate;
		}
	}

	if ( !best )
		return false;

	SetVictim( best );
	m_chasePath.Invalidate();
	m_previousStaggers.RemoveAll();
	m_changeVictimTimer.Start();
	me->RemoveGesture( ACT_TERROR_ATTACK );
	me->SetFlexWeight( "bite", 1.0f );
	return true;
}

bool WitchAttack::IsValidEnemy( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return false;

	if ( !pEntity->IsPlayer() )
		return false;

	if ( !pEntity->IsAlive() )
		return false;

	if ( !IsInfectedTargetTeam( pEntity->GetTeamNumber() ) )
		return false;

	return true;
}

//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other )
	{	
		// smash doors and other breakables
		if ( IsBreakableEntity( other, false, IS_MOB_RUSH ) || 
			  FClassnameIs( other, "prop_door*" ) || 
			  FClassnameIs( other, "func_door*" ) )
		{
			if ( !result || result->plane.normal.z < 0.8f )
			{
				if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
				{
					me->AddGesture( ACT_TERROR_ATTACK );
				}
			}
		}
		else if ( other->IsPlayer() )
		{
			ILocomotion *mover = me->GetLocomotionInterface();
			if ( mover->IsAttemptingToMove() )
			{
				// knock non-victims out of my way!
				CBaseEntity *victim = GetVictim();
				if ( victim != NULL && victim->entindex() != other->entindex() )
				{
					CTerrorPlayer *player = ToTerrorPlayer( other );
					if ( !player->IsStaggering() )
					{
						if ( m_previousStaggers.Find( other ) == -1 )
						{
							player->OnStaggered( me->GetEntity() );
							m_previousStaggers.AddToTail( other );
						}
						else if ( ZombieWitchAllowChangeVictim.GetBool() && m_changeVictimTimer.IsGreaterThen( 5.0 ) && IsValidEnemy( victim ) )
						{
							// A player that blocks the witch twice pisses her off at them
							m_previousStaggers.RemoveAll();
							m_changeVictimTimer.Start();
							SetVictim( other );
							m_chasePath.Invalidate();
						}
					}
				}
			}
		}
		else if ( other->MyCombatCharacterPointer() != NULL && !IsASurvivorTeam( other->GetTeamNumber() ) )
		{
			// attack actors in our way
			if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
			{
				me->AddGesture( ACT_TERROR_ATTACK );
			}			
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnShoved( Infected *me, CBaseEntity *pusher )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when an bot reaches the end of the given Path
 */
ZombieEventDesiredResult WitchAttack::OnMoveToSuccess( Infected *me, const Path *path )
{
	// stop retreating
	IBody *body = me->GetBodyInterface();
	if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
	{
		body->StartActivity( ACT_TERROR_RUN_INTENSE );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchAttack::OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason )
{
	switch( reason )
	{
		case FAIL_NO_PATH_EXISTS:
		{
			// if we're on fire, just keep flailing
			if ( me->IsOnFire() )
			{
				// return to burning
				return TryDone( RESULT_IMPORTANT, "Attack path failed while we're on fire" );
			}
			
			// Try another reachable survivor before giving up when multiple kills are requested.
			if ( z_witch_kill_quota.GetInt() > 1 && m_survivorKills < z_witch_kill_quota.GetInt() )
			{
				if ( CBaseEntity *victim = GetVictim() )
					m_unreachableVictims.AddToTail( EHANDLE( victim ) );
				if ( SelectNextVictim( me ) )
					return TryContinue();
			}

			// can't reach our attacker - retreat
			return TryChangeTo( new WitchRetreat, RESULT_CRITICAL, "Attacker out of reach" );
		}
		
		case FAIL_FELL_OFF:
		{
			// repath immediately
			m_chasePath.Invalidate();
			break;
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Ordered to attack something
 */
ZombieEventDesiredResult WitchAttack::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	// already attacking
	return TryToSustain();
}

ZombieEventDesiredResult WitchAttack::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	// We don't care about the sound, but don't let the event handler fall through.
	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
/**
 * Return our actual victim, handling situations where the actual entity has changed
 * but the Survivor character still exists (ie: bot replacement)
 */
CBaseEntity *WitchAttack::GetVictim( void ) const
{
	if ( m_victimCharacter == INVALID_SURVIVOR_CHARACTER )
	{
		// raw entity
		return m_victimEntity;
	}

	// we hate a particular *character*
	return CTerrorPlayer::GetPlayerByCharacter( m_victimCharacter );
}


//----------------------------------------------------------------------------------------------
void WitchAttack::SetVictim( CBaseEntity *victim )
{
	if ( victim )
	{
		m_victimEntity = victim;

		// remember *who* we hate, to avoid bot-replacement-exploit
		if ( victim->IsPlayer() && IsASurvivorTeam( victim->GetTeamNumber() ) )
		{
			m_victimCharacter = ToTerrorPlayer( victim )->GetCharacter();
		}
		else
		{
			m_victimCharacter = INVALID_SURVIVOR_CHARACTER;
		}
	}
	else
	{
		m_victimEntity = NULL;
		m_victimCharacter = INVALID_SURVIVOR_CHARACTER;
	}
}

