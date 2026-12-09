// NextBotMovementPhysics.cpp
// Allows NextBot to use player movement physics
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "game.h"
#include "keyvalues.h"
#include "obstacle_pushaway.h"
#include "props_shared.h"
#include "movehelper_server.h"
#include "in_buttons.h"

#include "nextbot.h"
#include "nextbotmovementphysics.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------
extern CMoveData *g_pMoveData;
extern IGameMovement *g_pGameMovement;


//-----------------------------------------------------------------------------------------------------
const Vector NextBotMovementPhysics::GetPlayerMins( void ) const
{
	return Vector( -13, -13, 0 );
}


//-----------------------------------------------------------------------------------------------------
const Vector NextBotMovementPhysics::GetPlayerMaxs( void ) const
{
	if (GetFlags() & FL_DUCKING)
	{
		return Vector( 13,  13, 45 );
	}
	else
	{
		return Vector( 13,  13, 72 );
	}
}


//--------------------------------------------------------------------------------------------------------------
NextBotMovementPhysics::NextBotMovementPhysics( NextBot *owner ) : IPlayerMovement( owner )
{
	m_me = owner;

	m_stuckLast = 0;
	m_flStepSoundTime = 0.0f;
	m_flWaterJumpTime = 0.0f;
	m_vecWaterJumpVel.Init();
	m_flSwimSoundTime = 0.0f;
	m_vecLadderNormal.Init();

	m_ducked = false;
	m_ducking = false;
	m_duckTime = 0.0f;
	m_duckJumpTime = 0.0f;
	m_jumpTime = 0.0f;
	m_inDuckJump = false;
	m_fallVelocity = 0.0f;
	m_stepSide = 0;
}


//-----------------------------------------------------------------------------------------------------
/**
 * Main entry point for movement system - called by physics system.
 * @TODO: Refactor system to omit globally shared code.
 */
void NextBot::PhysicsSimulate( void )
{
	MoveHelperServer()->SetHost( this );

	float verticalSpeed = 0.0f;
	unsigned int buttonFlags = 0;
	
	if (IsJumping())
	{
		buttonFlags |= IN_JUMP;
	}
	
	if (IsCrouching())
	{
		buttonFlags |= IN_DUCK;
	}
	
	if (!IsRunning())
	{
		buttonFlags |= IN_SPEED;
	}
	
	const float epsilon = 1.0f;
	if (m_forwardSpeed > epsilon)
	{
		buttonFlags |= IN_FORWARD;
	}
	else if (m_forwardSpeed < -epsilon)
	{
		buttonFlags |= IN_BACK;
	}

	if (m_sideSpeed > epsilon)
	{
		buttonFlags |= IN_MOVERIGHT;
	}
	else if (m_sideSpeed < -epsilon)
	{
		buttonFlags |= IN_MOVELEFT;
	}


	// build the command
	CUserCmd userCmd;
	Q_memset( &userCmd, 0, sizeof( userCmd ) );

	userCmd.command_number = gpGlobals->tickcount;
	userCmd.forwardmove = m_forwardSpeed;
	userCmd.sidemove = m_sideSpeed;
	userCmd.upmove = verticalSpeed;
	userCmd.buttons = buttonFlags;
	userCmd.impulse = 0;

	VectorCopy( GetAbsAngles(), userCmd.viewangles );
	userCmd.random_seed = random->RandomInt( 0, 0x7fffffff );

	// process the command
	PlayerRunCommand( &userCmd, MoveHelperServer() );
}


//-----------------------------------------------------------------------------------------------------
void NextBot::PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	CheckMovingGround();

//	g_pMoveData->m_vecOldAngles = m_facing;
//	m_facing = ucmd->viewangles;

	PreThink();

	// Call Think if one is set
	{
		int thinktick = GetNextThinkTick();

		if ( thinktick <= 0 )
			return;
			
		//gpGlobals->curtime = thinktime;
		SetNextThink( TICK_NEVER_THINK );

		// Think
		Think();
	}

	// Setup input.
	SetupMove( ucmd, moveHelper, g_pMoveData );
	Assert( g_pGameMovement );
	g_pGameMovement->ProcessMovement( this, g_pMoveData );

	// Copy output
	FinishMove( ucmd, g_pMoveData );

	// Let server invoke any needed impact functions
	moveHelper->ProcessImpacts();

	PostThink();
}


//-----------------------------------------------------------------------------------------------------
/**
 * Checks if the player is standing on a moving entity and adjusts velocity and basevelocity appropriately
 */
void NextBot::CheckMovingGround( void )
{
	CBaseEntity *groundentity;

	if ( GetFlags() & FL_ONGROUND )
	{
		groundentity = GetGroundEntity();
		if ( groundentity && ( groundentity->GetFlags() & FL_CONVEYOR ) )
		{
			Vector vecNewVelocity;
			groundentity->GetGroundVelocityToApply( vecNewVelocity );
			if ( GetFlags() & FL_BASEVELOCITY )
			{
				vecNewVelocity += GetBaseVelocity();
			}
			SetBaseVelocity( vecNewVelocity );
			AddFlag( FL_BASEVELOCITY );
		}
	}

	if ( !( GetFlags() & FL_BASEVELOCITY ) )
	{
		// Apply momentum (add in half of the previous frame of velocity first)
		ApplyAbsVelocityImpulse( (1.0 + ( TICK_INTERVAL * 0.5 )) * GetBaseVelocity() );
		SetBaseVelocity( vec3_origin );
	}

	RemoveFlag( FL_BASEVELOCITY );
}


//-----------------------------------------------------------------------------------------------------
void NextBot::SetupMove( CUserCmd *ucmd, IMoveHelper *pHelper, CMoveData *move )
{
	VPROF( "NextBot::SetupMove" );

	// Allow sound, etc. to be created by movement code
	move->m_bFirstRunOfFunctions = true;

	// Prepare the usercmd fields
	move->m_nImpulseCommand		= ucmd->impulse;	
	move->m_vecViewAngles		= ucmd->viewangles;

	CBaseEntity *pMoveParent = GetMoveParent();
	if (!pMoveParent)
	{
		move->m_vecAbsViewAngles = move->m_vecViewAngles;
	}
	else
	{
		matrix3x4_t viewToParent, viewToWorld;
		AngleMatrix( move->m_vecViewAngles, viewToParent );
		ConcatTransforms( pMoveParent->EntityToWorldTransform(), viewToParent, viewToWorld );
		MatrixAngles( viewToWorld, move->m_vecAbsViewAngles );
	}

	move->m_nButtons			= ucmd->buttons;

	// Ingore buttons for movement if at controls
	if ( GetFlags() & FL_ATCONTROLS )
	{
		move->m_flForwardMove		= 0;
		move->m_flSideMove			= 0;
		move->m_flUpMove			= 0;
	}
	else
	{
		move->m_flForwardMove		= ucmd->forwardmove;
		move->m_flSideMove			= ucmd->sidemove;
		move->m_flUpMove			= ucmd->upmove;
	}

	// Prepare remaining fields
	move->m_flClientMaxSpeed	= GetRunSpeed();
	move->m_nOldButtons			= 0; //m_nOldButtons;
	move->m_vecAngles			= GetAbsAngles();

	move->m_vecVelocity			= GetAbsVelocity();

	move->m_nPlayerHandle		= this;

	move->m_vecAbsOrigin		= GetAbsOrigin();

	// Copy constraint information
	move->m_vecConstraintCenter = vec3_origin;
	move->m_flConstraintRadius = 0.0f;
	move->m_flConstraintWidth = 0.0f;
	move->m_flConstraintSpeedFactor = 0.0f;
	move->m_bConstraintPastRadius = false;
}


//-----------------------------------------------------------------------------------------------------
void NextBot::FinishMove( CUserCmd *ucmd, CMoveData *move )
{
	VPROF( "NextBot::FinishMove" );

	SetAbsOrigin( move->m_vecAbsOrigin );
	SetAbsVelocity( move->m_vecVelocity );

	//m_nOldButtons = move->m_nButtons;

	// Convert final pitch to body pitch
	float pitch = move->m_vecAngles[ PITCH ];
	if ( pitch > 180.0f )
	{
		pitch -= 360.0f;
	}
	pitch = clamp( pitch, -90, 90 );

	move->m_vecAngles[ PITCH ] = pitch;

	int pitch_param = LookupPoseParameter( "body_pitch" );
	if ( pitch_param >= 0 )
	{
		SetPoseParameter( pitch_param, pitch );
	}

	SetLocalAngles( move->m_vecAngles );
}




//-----------------------------------------------------------------------------------------------------
void NextBot::PreThink( void )
{
	//
	// If we're not on the ground, we're falling. Update our falling velocity.
	//
	if ( !( GetFlags() & FL_ONGROUND ) )
	{
		m_playerMovement->SetFallVelocity( -GetAbsVelocity().z );
	}
}


//-----------------------------------------------------------------------------------------------------
void NextBot::PostThink( void )
{
	if ( !g_fGameOver && IsAlive() )
	{
		// set correct collision bounds (may have changed in player movement code)
		float radius = GetHullWidth()/2.0f;
		Vector mins( -radius, -radius, 0 );
		Vector maxs( radius, radius, (GetFlags() & IN_DUCK) ? GetCrouchHullHeight() : GetStandHullHeight() );
		SetCollisionBounds( mins, maxs );

		if ( GetFlags() & FL_ONGROUND )
		{
			m_playerMovement->SetFallVelocity( 0.0f );
		}

		/// @TODO: PostThinkVPhysics();
	}
}

#if 0
//-----------------------------------------------------------------------------------------------------
void NextBot::AvoidPhysicsProps( float flFrameTime, CUserCmd *pCmd )
{
	// Don't avoid if noclipping or in movetype none
	switch ( GetMoveType() )
	{
	case MOVETYPE_NOCLIP:
	case MOVETYPE_NONE:
	case MOVETYPE_OBSERVER:
		return;
	default:
		break;
	}

	if ( !IsAlive() )
		return;

	// Figure out what direction we're moving and the extents of the box we're going to sweep 
	// against physics objects.
	Vector currentdir;
	Vector rightdir;
	AngleVectors( pCmd->viewangles, &currentdir, &rightdir, NULL );

	CBaseEntity *props[512];
	int nEnts = GetPushawayEnts( this, props, ARRAYSIZE( props ), 0.0f, PARTITION_ENGINE_SOLID_EDICTS );

	for ( int i=0; i < nEnts; i++ )
	{
		// Don't respond to this entity on the client unless it has PHYSICS_MULTIPLAYER_FULL set.
		IMultiplayerPhysics *pInterface = dynamic_cast<IMultiplayerPhysics*>( props[i] );
		if ( pInterface && pInterface->GetMultiplayerPhysicsMode() != PHYSICS_MULTIPLAYER_SOLID )
			continue;

		if ( pInterface->IsAsleep() && sv_turbophysics.GetBool() )
			continue;

		const float minMass = 10.0f; // minimum mass that can push a player back
		const float maxMass = 30.0f; // cap at a decently large value
		float mass = maxMass;
		if ( pInterface )
		{
			mass = pInterface->GetMass();
		}
		mass = min( mass, maxMass );
		mass -= minMass;
		mass = max( mass, 0 );
		mass /= (maxMass-minMass); // bring into a 0..1 range

		// Push away from the collision point. The closer our center is to the collision point,
		// the harder we push away.
		Vector vPushAway = (WorldSpaceCenter() - props[i]->WorldSpaceCenter());
		float flDist = VectorNormalize( vPushAway );
		flDist = max( flDist, 1 );

		float flForce = sv_pushaway_player_force.GetFloat() / flDist * mass;
		flForce = min( flForce, sv_pushaway_max_player_force.GetFloat() );
		vPushAway *= flForce;

		pCmd->forwardmove += vPushAway.Dot( currentdir );
		pCmd->sidemove    += vPushAway.Dot( rightdir );
	}
}
#endif
