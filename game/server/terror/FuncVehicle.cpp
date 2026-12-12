// Copyright 2026 Renienawa.

#include "cbase.h"
#include "FuncVehicle.h"
#include "player.h"
#include "in_buttons.h"
#include "trains.h"
#include "soundenvelope.h"
#include "vphysics_interface.h"
#include "filesystem.h"
#include "physics.h"
#include "physics_shared.h"
#include "vcollide_parse.h"
#include "TerrorPlayer.h"
#include "basecombatweapon.h"
#include "MountedWeaponHolster.h"
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( func_vehicle, CFuncVehicle );
LINK_ENTITY_TO_CLASS( func_vehiclecontrols, CFuncVehicleControls );
IMPLEMENT_SERVERCLASS_ST( CFuncVehicle, DT_FuncVehicle )
SendPropEHandle( SENDINFO( m_driver ) ), SendPropVector( SENDINFO( m_driverLocalOrigin ), -1, SPROP_NOSCALE ),
    SendPropInt( SENDINFO( m_physicsMode ), 1, SPROP_UNSIGNED ), SendPropBool( SENDINFO( m_blockWeapons ) ),
    END_SEND_TABLE() BEGIN_DATADESC( CFuncVehicle ) DEFINE_KEYFIELD( m_maxSpeed, FIELD_FLOAT, "speed" ),
    DEFINE_KEYFIELD( m_length, FIELD_FLOAT, "length" ), DEFINE_KEYFIELD( m_width, FIELD_FLOAT, "width" ),
    DEFINE_KEYFIELD( m_height, FIELD_FLOAT, "height" ),
    DEFINE_KEYFIELD( m_startSpeed, FIELD_FLOAT, "startspeed" ),
    DEFINE_KEYFIELD( m_sounds, FIELD_INTEGER, "sounds" ), DEFINE_KEYFIELD( m_volume, FIELD_FLOAT, "volume" ),
    DEFINE_KEYFIELD( m_bank, FIELD_FLOAT, "bank" ),
    DEFINE_KEYFIELD( m_acceleration, FIELD_INTEGER, "acceleration" ),
    DEFINE_KEYFIELD( m_damage, FIELD_FLOAT, "dmg" ),
    DEFINE_KEYFIELD( m_physicsMode, FIELD_INTEGER, "physicsmode" ),
    DEFINE_KEYFIELD( m_physicsMass, FIELD_FLOAT, "mass" ), DEFINE_FIELD( m_nextThrottle, FIELD_TIME ),
    DEFINE_FIELD( m_nextSteer, FIELD_TIME ), DEFINE_FIELD( m_acceleratorDecay, FIELD_TIME ),
    DEFINE_FIELD( m_steeringDecay, FIELD_TIME ), DEFINE_FIELD( m_launchTime, FIELD_TIME ),
    DEFINE_FIELD( m_nextSound, FIELD_TIME ), DEFINE_FIELD( m_turn, FIELD_INTEGER ),
    DEFINE_FIELD( m_soundPlaying, FIELD_BOOLEAN ), DEFINE_FIELD( m_pendingPhysicsMode, FIELD_INTEGER ),
    DEFINE_FIELD( m_pendingReset, FIELD_BOOLEAN ), DEFINE_FIELD( m_modeActivator, FIELD_EHANDLE ),
    DEFINE_FIELD( m_controlMins, FIELD_VECTOR ), DEFINE_FIELD( m_controlMaxs, FIELD_VECTOR ),
    DEFINE_FIELD( m_spawnOrigin, FIELD_POSITION_VECTOR ), DEFINE_FIELD( m_spawnAngles, FIELD_VECTOR ),
    DEFINE_FIELD( m_soundName, FIELD_STRING ), DEFINE_FIELD( m_driver, FIELD_EHANDLE ),
    DEFINE_FIELD( m_driverLocalOrigin, FIELD_VECTOR ), DEFINE_FIELD( m_holsteredWeapon, FIELD_EHANDLE ),
    DEFINE_FIELD( m_driverAttached, FIELD_BOOLEAN ), DEFINE_FIELD( m_driverMoveType, FIELD_INTEGER ),
    DEFINE_FIELD( m_impactEntity, FIELD_EHANDLE ), DEFINE_FIELD( m_impactSpeed, FIELD_FLOAT ),
    DEFINE_FIELD( m_nextImpact, FIELD_TIME ), DEFINE_FIELD( m_fallStart, FIELD_TIME ),
    DEFINE_FIELD( m_airborne, FIELD_BOOLEAN ), DEFINE_FIELD( m_inWater, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_blockWeapons, FIELD_BOOLEAN ), DEFINE_THINKFUNC( Find ), DEFINE_THINKFUNC( Next ),
    DEFINE_USEFUNC( Use ), DEFINE_ENTITYFUNC( Blocked ),
    DEFINE_INPUTFUNC( FIELD_VOID, "StartForward", InputStart ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Stop", InputStop ), DEFINE_INPUTFUNC( FIELD_VOID, "Toggle", InputToggle ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Reverse", InputReverse ),
    DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSpeed", InputSetSpeed ),
    DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSpeedReal", InputSetSpeedReal ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Lock", InputLock ), DEFINE_INPUTFUNC( FIELD_VOID, "Unlock", InputUnlock ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),
    DEFINE_INPUTFUNC( FIELD_INTEGER, "SetPhysicsMode", InputSetPhysicsMode ),
    DEFINE_OUTPUT( m_OnStart, "OnStart" ), DEFINE_OUTPUT( m_OnStop, "OnStop" ),
    DEFINE_OUTPUT( m_OnDriverEnter, "OnDriverEnter" ), DEFINE_OUTPUT( m_OnDriverExit, "OnDriverExit" ),
    DEFINE_OUTPUT( m_OnBlocked, "OnBlocked" ), DEFINE_OUTPUT( m_OnSpeedChanged, "OnSpeedChanged" ),
    DEFINE_OUTPUT( m_OnPhysicsModeChanged, "OnPhysicsModeChanged" ),
    DEFINE_OUTPUT( m_OnCollision, "OnCollision" ), DEFINE_OUTPUT( m_OnImpactSpeed, "OnImpactSpeed" ),
    DEFINE_OUTPUT( m_OnFall, "OnFall" ), DEFINE_OUTPUT( m_OnLand, "OnLand" ),
    DEFINE_OUTPUT( m_OnFallDuration, "OnFallDuration" ), DEFINE_OUTPUT( m_OnEnterWater, "OnEnterWater" ),
    DEFINE_OUTPUT( m_OnExitWater, "OnExitWater" ), DEFINE_OUTPUT( m_OnReset, "OnReset" ),
    END_DATADESC()

        CFuncVehicle::CFuncVehicle()
{
	m_maxSpeed = 165;
	m_acceleration = 5;
	m_sounds = 3;
	m_volume = 10;
	m_launchTime = -1;
	m_damage = 150;
	m_physicsMode = 0;
	m_physicsMass = 1200;
	m_pendingPhysicsMode = -1;
	m_pendingReset = false;
	m_length = m_width = m_height = m_startSpeed = m_bank = 0;
	m_nextThrottle = m_nextSteer = m_acceleratorDecay = m_steeringDecay = m_nextSound = 0;
	m_turn = 0;
	m_soundPlaying = false;
	m_driverLocalOrigin = vec3_origin;
	m_impactSpeed = m_nextImpact = m_fallStart = 0;
	m_airborne = m_inWater = false;
	m_blockWeapons = false;
	m_driverAttached = false;
	m_driverMoveType = MOVETYPE_WALK;
}

void CFuncVehicle::Precache()
{
	BaseClass::Precache();
	static const char *sounds[] = { "plats/vehicle1.wav", "plats/vehicle2.wav", "plats/vehicle3.wav",
	                                "plats/vehicle4.wav", "plats/vehicle6.wav", "plats/vehicle7.wav" };
	m_soundName = AllocPooledString( sounds[clamp( m_sounds, 1, 6 ) - 1] );
	char path[MAX_PATH];
	Q_snprintf( path, sizeof( path ), "sound/%s", STRING( m_soundName ) );
	if ( filesystem->FileExists( path, "GAME" ) )
		PrecacheSound( STRING( m_soundName ) );
	else
		m_soundName = NULL_STRING;
	if ( filesystem->FileExists( "sound/plats/vehicle_brake1.wav", "GAME" ) )
		PrecacheSound( "plats/vehicle_brake1.wav" );
}

void CFuncVehicle::Spawn()
{
	Precache();
	m_blockWeapons = HasSpawnFlags( 16 );
	m_maxSpeed = IsFinite( m_maxSpeed ) && m_maxSpeed > 0 ? clamp( m_maxSpeed, 1.0f, 1600.0f ) : 165;
	m_acceleration = clamp( m_acceleration, 1, 10 );
	m_volume = clamp( m_volume * 0.1f, 0.0f, 1.0f );
	SetMoveType( MOVETYPE_PUSH );
	SetSolid( HasSpawnFlags( SF_TRACKTRAIN_PASSABLE ) ? SOLID_NONE : SOLID_BSP );
	SetModel( STRING( GetModelName() ) );
	if ( !ConfigureMovement( m_physicsMode ) )
		ConfigureMovement( 0 );
	m_spawnOrigin = GetAbsOrigin();
	m_spawnAngles = GetAbsAngles();
	m_controlMins = CollisionProp()->OBBMins();
	m_controlMaxs = CollisionProp()->OBBMaxs();
	m_controlMaxs.z += 72;
	if ( m_length <= 0 )
		m_length = MAX( 1.0f, m_controlMaxs.x - m_controlMins.x );
	if ( m_width <= 0 )
		m_width = MAX( 1.0f, m_controlMaxs.y - m_controlMins.y );
	SetUse( &CFuncVehicle::Use );
	SetBlocked( &CFuncVehicle::Blocked );
	SetThink( &CFuncVehicle::Find );
	SetNextThink( gpGlobals->curtime + 0.1f );
}

void CFuncVehicle::Find()
{
	CPathTrack *track = dynamic_cast<CPathTrack *>( gEntList.FindEntityByName( NULL, m_target ) );
	if ( track )
	{
		Vector position = track->GetAbsOrigin(), look = position;
		track->LookAhead( look, m_length, 0 );
		QAngle angles;
		VectorAngles( look - position, angles );
		angles.y += 180;
		if ( HasSpawnFlags( SF_TRACKTRAIN_NOPITCH ) )
			angles.x = 0;
		SetAbsOrigin( position + Vector( 0, 0, m_height ) );
		SetAbsAngles( angles );
	}

	else if ( m_target != NULL_STRING )
		Warning( "func_vehicle %s: target is not a path_track\n", GetDebugName() );
	if ( m_physicsMode && VPhysicsGetObject() )
		VPhysicsGetObject()->SetPosition( GetAbsOrigin(), GetAbsAngles(), true );
	ChangeSpeed( m_startSpeed );
	SetThink( &CFuncVehicle::Next );
	SetNextThink( gpGlobals->curtime + 0.1f );
}

bool CFuncVehicle::OnControls( CBaseEntity *test )
{
	if ( !test || HasSpawnFlags( SF_TRACKTRAIN_NOCONTROL ) )
		return false;
	CTerrorPlayer *survivor = dynamic_cast<CTerrorPlayer *>( test );
	if ( survivor && survivor->IsIncapacitated() && !HasSpawnFlags( 32 ) )
		return false;
	if ( test == m_driver.Get() && m_driverAttached && test->GetMoveParent() == this )
		return true;
	Vector local;
	VectorITransform( test->GetAbsOrigin(), EntityToWorldTransform(), local );
	Vector mins = m_controlMins;
	// The convex chassis may end just below the decorative cockpit floor
	// (64 vs 68 units in vehicle_baldio). Still allow boarding from its top.
	if ( m_physicsMode )
		mins.z -= 18.0f;
	return local.WithinAABox( mins, m_controlMaxs );
}

void CFuncVehicle::SetControls( CBaseEntity *controls )
{
	// Controls are authored before the vehicle is moved to its initial path_track.
	Vector mins, maxs;
	controls->CollisionProp()->WorldSpaceAABB( &mins, &maxs );
	m_controlMins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
	m_controlMaxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	matrix3x4_t authored;
	AngleMatrix( m_spawnAngles, m_spawnOrigin, authored );
	for ( int i = 0; i < 8; ++i )
	{
		Vector world( ( i & 1 ) ? maxs.x : mins.x, ( i & 2 ) ? maxs.y : mins.y, ( i & 4 ) ? maxs.z : mins.z ),
		    local;
		VectorITransform( world, authored, local );
		VectorMin( m_controlMins, local, m_controlMins );
		VectorMax( m_controlMaxs, local, m_controlMaxs );
	}
}

void CFuncVehicle::ChangeSpeed( float speed )
{
	if ( !IsFinite( speed ) )
		speed = 0;
	speed =
	    clamp( speed, HasSpawnFlags( SF_TRACKTRAIN_FORWARDONLY ) ? 0.0f : -m_maxSpeed * 0.35f, m_maxSpeed );
	if ( speed == m_flSpeed )
		return;
	float old = m_flSpeed;
	m_flSpeed = speed;
	if ( old == 0 && speed != 0 )
		m_OnStart.FireOutput( m_driver.Get(), this );
	if ( old != 0 && speed == 0 )
		m_OnStop.FireOutput( m_driver.Get(), this );
	m_OnSpeedChanged.Set( speed, this, this );
	if ( !speed )
	{
		if ( !m_physicsMode )
		{
			SetAbsVelocity( vec3_origin );
			SetLocalAngularVelocity( vec3_angle );
		}
		StopSound();
	}
}

void CFuncVehicle::Throttle( float value )
{
	if ( gpGlobals->curtime < m_nextThrottle )
		return;
	m_nextThrottle = gpGlobals->curtime + 0.05f;
	if ( m_physicsMode )
	{
		// A flat physical chassis has no wheel controller to overcome static
		// friction. Give its velocity motor a usable, time-based speed ramp.
		float step = ( 120.0f + 40.0f * m_acceleration ) * 0.05f;
		if ( value > 0 )
			ChangeSpeed( m_flSpeed + step );
		else if ( value < 0 )
			ChangeSpeed( m_flSpeed - step );
		m_acceleratorDecay = gpGlobals->curtime + .25f;
		return;
	}
	float ratio = m_flSpeed / m_maxSpeed;
	if ( value > 0 )
	{
		const float limits[] = { 0, 10, 20, 30, 45, 60, 80, 100, 150, 225, 300, 400, 550, 800 };
		const float steps[] = { .005f,     .015f / 7, .02f / 6,   .025f / 6, .02f / 5,
		                        .019f / 5, .018f / 4, .017f / 4,  .016f / 6, .016f / 7,
		                        .015f / 8, .013f / 9, .012f / 10, .011f / 12 };
		const float accel[] = { .0005f, .0006f, .0007f, .0007f, .0007f, .0008f, .0008f,
		                        .0009f, .0008f, .0007f, .0006f, .0005f, .0005f, .0005f };
		int i = 0;
		while ( i < 13 && m_flSpeed >= limits[i] )
			++i;
		ratio += steps[i] + m_acceleration * accel[i];
	}

	else if ( value < 0 )
		ratio -= ratio > 0       ? .0125f
		         : ratio > -.05f ? .0075f
		         : ratio > -.1f  ? .01f
		         : ratio > -.15f ? .0125f
		         : ratio > -.22f ? .01375f
		         : ratio > -.3f  ? .0175f
		                         : .0125f;
	ChangeSpeed( ratio * m_maxSpeed );
	m_acceleratorDecay = gpGlobals->curtime + .25f;
}

void CFuncVehicle::Use( CBaseEntity *activator, CBaseEntity *, USE_TYPE type, float value )
{
	if ( type == USE_SET )
	{
		if ( value < 10 )
			Throttle( value );
		else if ( gpGlobals->curtime >= m_nextSteer )
		{
			m_turn = clamp( m_turn + ( value == 20 ? 1 : value == 30 ? -1 : 0 ), -8, 8 );
			m_nextSteer = gpGlobals->curtime + .05f;
			m_steeringDecay = gpGlobals->curtime + .075f;
		}
		return;
	}
	if ( ShouldToggle( type, m_flSpeed != 0 ) )
		ChangeSpeed( m_flSpeed ? 0 : m_maxSpeed );
}

void CFuncVehicle::Drive( CBasePlayer *player )
{
	if ( m_driver.Get() && m_driver.Get() != player )
		return;
	if ( !m_driver )
	{
		if ( !OnControls( player ) )
			return;
		if ( HasSpawnFlags( 16 ) )
		{
			if ( !HolsterMountedOperatorWeapon( player, m_holsteredWeapon ) )
				return;
		}
		m_driver = player;
		Vector anchor;
		VectorITransform( player->GetAbsOrigin(), EntityToWorldTransform(), anchor );
		if ( m_physicsMode )
			anchor.z = MAX( anchor.z, m_controlMins.z );
		m_driverLocalOrigin = anchor;
		AttachDriver();
		m_OnDriverEnter.FireOutput( player, this );
	}
	AttachDriver();
	if ( player->m_nButtons & IN_FORWARD )
		Throttle( 1 );
	else if ( player->m_nButtons & IN_BACK )
		Throttle( -1 );
	if ( player->m_nButtons & ( IN_MOVELEFT | IN_LEFT ) )
		Use( player, player, USE_SET, 20 );
	else if ( player->m_nButtons & ( IN_MOVERIGHT | IN_RIGHT ) )
		Use( player, player, USE_SET, 30 );
}

void CFuncVehicle::Next()
{
	// Drive at simulation frequency; ten-Hz velocity changes cause visible steps.
	SetNextThink( gpGlobals->curtime + gpGlobals->interval_per_tick );
	if ( m_pendingPhysicsMode >= 0 && !PhysIsInCallback() )
	{
		int requested = m_pendingPhysicsMode;
		m_pendingPhysicsMode = -1;
		int previous = m_physicsMode;
		if ( requested != previous )
			ConfigureMovement( requested );
		AttachDriver();
		if ( previous != m_physicsMode )
			m_OnPhysicsModeChanged.Set( m_physicsMode, m_modeActivator.Get(), this );
		m_modeActivator = NULL;
	}
	if ( m_pendingReset && !PhysIsInCallback() )
	{
		m_pendingReset = false;
		ResetVehicle();
	}
	UpdateTravelEvents();
	// MOVETYPE_PUSH does not integrate velocity unless its move interval is armed.
	if ( !m_physicsMode )
		SetMoveDoneTime( 0.2f );
	if ( m_driver && ( !m_driver->IsAlive() || !OnControls( m_driver ) ||
	                   ( !m_driverAttached && m_driver->GetGroundEntity() != this ) ||
	                   !( m_driver->GetFlags() & FL_ONTRAIN ) ) )
	{
		ReleaseDriver();
	}
	if ( m_driverAttached )
		AttachDriver();
	if ( gpGlobals->curtime > m_steeringDecay )
	{
		m_turn += m_turn < 0 ? 1 : m_turn > 0 ? -1 : 0;
		m_steeringDecay = gpGlobals->curtime + .1f;
	}
	if ( gpGlobals->curtime > m_acceleratorDecay )
	{
		ChangeSpeed( Approach( 0, m_flSpeed, 20 ) );
		m_acceleratorDecay = gpGlobals->curtime + .1f;
	}
	if ( m_physicsMode )
	{
		PhysicsDrive();
		if ( m_flSpeed && gpGlobals->curtime >= m_nextSound )
		{
			UpdateSound();
			m_nextSound = gpGlobals->curtime + 1;
		}
		return;
	}
	if ( !m_flSpeed )
		return;
	Vector forward, right, up;
	AngleVectors( GetAbsAngles(), &forward, &right, &up );
	Vector nose = -forward * ( m_flSpeed > 0 ? 1.0f : -1.0f );
	// Three bumper probes preserve GoldSrc's wall bounce and glancing skid.
	Vector normal = vec3_origin;
	trace_t ground;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() - Vector( 0, 0, m_height + 48 ), MASK_SOLID_BRUSHONLY,
	                this, COLLISION_GROUP_NONE, &ground );
	if ( ground.fraction < 1 && !ground.startsolid )
		normal = ground.plane.normal;
	else if ( UTIL_PointContents( GetAbsOrigin(), MASK_ALL ) & CONTENTS_WATER )
		normal = Vector( 0, 0, 1 );
	for ( int i = -1; i <= 1; ++i )
	{
		Vector start = GetAbsOrigin() + nose * ( m_length * .5f ) + right * ( i * m_width * .5f ) + up * 16;
		trace_t hit;
		UTIL_TraceLine( start, start + nose * 16, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &hit );
		if ( hit.fraction == 1 && !hit.startsolid )
			continue;
		if ( hit.startsolid ||
		     ( hit.plane.normal.z < .65f && fabs( DotProduct( hit.plane.normal, nose ) ) >= .7f ) )
			ChangeSpeed( -m_flSpeed );
		else
		{
			normal = hit.plane.normal;
			if ( normal.z < .1f )
			{
				normal.z = 0;
				ChangeSpeed( m_flSpeed * .99f );
			}
		}
		if ( m_turn )
			m_turn = m_turn > 0 ? -1 : 1;
		break;
	}
	if ( m_flSpeed > 0 && abs( m_turn ) > 2 )
		ChangeSpeed( MIN( m_flSpeed, m_maxSpeed * ( abs( m_turn ) > 4 ? .8f : .9f ) ) );
	if ( normal.LengthSqr() > 0 )
	{
		Vector direction = CrossProduct( normal, CrossProduct( normal, forward ) );
		VectorNormalize( direction );
		QAngle target;
		VectorAngles( direction, target );
		target.y += 180 + m_turn;
		if ( HasSpawnFlags( SF_TRACKTRAIN_NOPITCH ) )
			target.x = 0;
		target.z = -m_turn * m_bank / 8.0f;
		QAngle angular( clamp( AngleDiff( target.x, GetAbsAngles().x ), -10.0f, 10.0f ) * 10,
		                clamp( AngleDiff( target.y, GetAbsAngles().y ), -10.0f, 10.0f ) * 10,
		                clamp( AngleDiff( target.z, GetAbsAngles().z ), -10.0f, 10.0f ) * 10 );
		SetLocalAngularVelocity( angular );
		SetAbsVelocity( direction * m_flSpeed );
		m_launchTime = -1;
	}
	else
	{
		Vector velocity = GetAbsVelocity();
		if ( m_launchTime < 0 )
		{
			m_launchTime = gpGlobals->curtime;
			velocity *= 1.5f;
		}
		else
			velocity.z -= MIN( 400.0f, ( gpGlobals->curtime - m_launchTime ) * 35 ) *
			              ( gpGlobals->interval_per_tick / .1f );
		SetAbsVelocity( velocity );
	}
	if ( gpGlobals->curtime >= m_nextSound )
	{
		UpdateSound();
		m_nextSound = gpGlobals->curtime + 1;
	}
}

void CFuncVehicle::Blocked( CBaseEntity *other )
{
	if ( !other || other->GetGroundEntity() == this )
		return;
	QueueImpact( other, fabs( m_flSpeed ) );
	m_OnBlocked.FireOutput( other, this );
	Vector push = other->GetAbsOrigin() - GetAbsOrigin();
	VectorNormalize( push );
	push *= m_damage;
	push.z += 300;
	other->ApplyAbsVelocityImpulse( push );
	SetAbsVelocity( GetAbsVelocity() * .85f );
	if ( m_damage > 0 )
		other->TakeDamage( CTakeDamageInfo(
		    this, m_driver ? static_cast<CBaseEntity *>( m_driver.Get() ) : this, m_damage, DMG_CRUSH ) );
}

void CFuncVehicle::OnRestore()
{
	BaseClass::OnRestore();
	m_soundPlaying = false;
	m_nextSound = 0;
}

void CFuncVehicle::UpdateSound()
{
	if ( m_soundName == NULL_STRING || m_volume <= 0 )
		return;
	if ( !m_soundPlaying && m_sounds < 5 &&
	     filesystem->FileExists( "sound/plats/vehicle_brake1.wav", "GAME" ) )
	{
		CPASAttenuationFilter brakeFilter( this );
		EmitSound_t brake;
		brake.m_nChannel = CHAN_ITEM;
		brake.m_pSoundName = "plats/vehicle_brake1.wav";
		brake.m_flVolume = m_volume;
		EmitSound( brakeFilter, entindex(), brake );
	}

	CPASAttenuationFilter filter( this );
	EmitSound_t sound;
	sound.m_nChannel = CHAN_STATIC;
	sound.m_pSoundName = STRING( m_soundName );
	sound.m_flVolume = m_volume;
	sound.m_nPitch = clamp( 60 + int( fabs( m_flSpeed ) * 140 / 1500 ), 60, 200 );
	sound.m_nFlags = m_soundPlaying ? SND_CHANGE_PITCH : 0;
	EmitSound( filter, entindex(), sound );
	m_soundPlaying = true;
}

void CFuncVehicle::StopSound()
{
	if ( m_soundPlaying )
		BaseClass::StopSound( entindex(), CHAN_STATIC, STRING( m_soundName ) );
	m_soundPlaying = false;
}

void CFuncVehicle::UpdateOnRemove()
{
	ReleaseDriver();
	StopSound();
	BaseClass::UpdateOnRemove();
}

void CFuncVehicle::InputStart( inputdata_t & )
{
	ChangeSpeed( m_maxSpeed );
}

void CFuncVehicle::InputStop( inputdata_t & )
{
	ChangeSpeed( 0 );
}

void CFuncVehicle::InputToggle( inputdata_t & )
{
	ChangeSpeed( m_flSpeed ? 0 : m_maxSpeed );
}

void CFuncVehicle::InputReverse( inputdata_t & )
{
	ChangeSpeed( m_flSpeed ? -m_flSpeed : -m_maxSpeed * .35f );
}

void CFuncVehicle::InputSetSpeed( inputdata_t &data )
{
	ChangeSpeed( data.value.Float() * m_maxSpeed );
}

void CFuncVehicle::InputSetSpeedReal( inputdata_t &data )
{
	ChangeSpeed( data.value.Float() );
}

void CFuncVehicle::InputLock( inputdata_t & )
{
	AddSpawnFlags( SF_TRACKTRAIN_NOCONTROL );
}

void CFuncVehicle::InputUnlock( inputdata_t & )
{
	RemoveSpawnFlags( SF_TRACKTRAIN_NOCONTROL );
}

bool CFuncVehicle::ConfigureMovement( int mode )
{
	// Destroying/replacing a physics object inside a collision callback is unsafe.
	if ( PhysIsInCallback() || IsMarkedForDeletion() )
		return false;
	mode = clamp( mode, 0, 1 );
	if ( mode && ( HasSpawnFlags( SF_TRACKTRAIN_PASSABLE ) || GetMoveParent() ) )
	{
		Warning( "func_vehicle %s: VPhysics requires a solid unparented brush.\n", GetDebugName() );
		return false;
	}
	VPhysicsDestroyObject();
	m_physicsMode = mode;
	SetAbsVelocity( vec3_origin );
	SetLocalAngularVelocity( vec3_angle );
	if ( mode )
	{
		// Brush BSP collision can contain static concave geometry. Build a cached
		// convex primitive instead; PhysCreateBbox also registers it for save/restore.
		Vector mins = CollisionProp()->OBBMins(), maxs = CollisionProp()->OBBMaxs();
		// Keep the standing cockpit clear: the primitive represents the chassis,
		// not the air between the bonnet, seats and decorative roll bar.
		float hullHeight = IsFinite( m_height ) && m_height >= 24 ? clamp( m_height, 24.0f, 128.0f ) : 64.0f;
		maxs.z = MIN( maxs.z, mins.z + hullHeight );
		Vector size = maxs - mins;
		IPhysicsObject *body = NULL;
		if ( mins.IsValid() && maxs.IsValid() && size.x >= 1 && size.y >= 1 && size.z >= 1 &&
		     size.x <= 4096 && size.y <= 4096 && size.z <= 4096 && GetAbsOrigin().IsValid() &&
		     GetAbsAngles().IsValid() )
		{
			CPhysCollide *shape = PhysCreateBbox( mins, maxs );
			if ( shape )
			{
				SetSolid( SOLID_VPHYSICS );
				solid_t solid;
				PhysGetDefaultAABBSolid( solid );
				solid.params = g_PhysDefaultObjectParams;
				solid.params.mass =
				    IsFinite( m_physicsMass ) ? clamp( m_physicsMass, 100.0f, 20000.0f ) : 1200.0f;
				solid.params.volume = size.x * size.y * size.z;
				Q_strncpy( solid.surfaceprop, "metal", sizeof( solid.surfaceprop ) );
				body = PhysModelCreateCustom( this, shape, GetAbsOrigin(), GetAbsAngles(),
				                              STRING( GetModelName() ), false, &solid );
				if ( body )
				{
					VPhysicsSetObject( body );
					SetMoveType( MOVETYPE_VPHYSICS );
				}
			}
		}
		if ( body )
		{
			body->SetMass( IsFinite( m_physicsMass ) ? clamp( m_physicsMass, 100.0f, 20000.0f ) : 1200.0f );
			float linearDamping = .15f, angularDamping = .8f;
			body->SetDamping( &linearDamping, &angularDamping );
			body->EnableGravity( true );
			body->Wake();
			return true;
		}
		Warning( "func_vehicle %s: VPhysics creation failed; using GoldSrc movement.\n", GetDebugName() );
		m_physicsMode = 0;
	}
	SetMoveType( MOVETYPE_PUSH );
	SetSolid( HasSpawnFlags( SF_TRACKTRAIN_PASSABLE ) ? SOLID_NONE : SOLID_BSP );
	if ( !HasSpawnFlags( SF_TRACKTRAIN_PASSABLE ) )
		VPhysicsInitShadow( false, false );
	SetMoveDoneTime( 0.2f );
	return mode == 0;
}

void CFuncVehicle::PhysicsDrive()
{
	IPhysicsObject *body = VPhysicsGetObject();
	if ( !body || !body->IsMoveable() )
		return;
	Vector velocity;
	AngularImpulse angular;
	body->GetVelocity( &velocity, &angular );
	if ( !velocity.IsValid() || !angular.IsValid() || !GetAbsAngles().IsValid() )
	{
		Vector stopped = vec3_origin;
		AngularImpulse spin = vec3_origin;
		body->SetVelocity( &stopped, &spin );
		ChangeSpeed( 0 );
		return;
	}
	Vector forward;
	AngleVectors( GetAbsAngles(), &forward );
	forward.z = 0;
	VectorNormalize( forward );
	// A velocity motor supplies traction; VPhysics retains vertical motion,
	// pitch/roll, gravity, collision response and impulses from other objects.
	Vector desired = -forward * m_flSpeed;
	float dt = clamp( gpGlobals->interval_per_tick, .001f, .1f );
	// Do not blend the longitudinal speed down to sub-friction increments.
	// Steering and acceleration are already ramped independently.
	float longitudinal = DotProduct( velocity, forward );
	Vector lateral = velocity - forward * longitudinal;
	float grip = expf( -8.0f * dt );
	velocity.x = desired.x + lateral.x * grip;
	velocity.y = desired.y + lateral.y * grip;
	float yaw = fabs( m_flSpeed ) > 1 ? m_turn * 10.0f : 0;
	angular.z = Approach( yaw, angular.z, 200.0f * dt );
	velocity.x = clamp( velocity.x, -2000.0f, 2000.0f );
	velocity.y = clamp( velocity.y, -2000.0f, 2000.0f );
	angular.x = clamp( angular.x, -90.0f, 90.0f );
	angular.y = clamp( angular.y, -90.0f, 90.0f );
	angular.z = clamp( angular.z, -90.0f, 90.0f );
	body->SetVelocity( &velocity, &angular );
	if ( m_flSpeed || m_turn )
		body->Wake();
}

void CFuncVehicle::InputSetPhysicsMode( inputdata_t &data )
{
	int mode = clamp( data.value.Int(), 0, 1 );
	m_pendingPhysicsMode = mode;
	m_modeActivator = data.pActivator;
}

void CFuncVehicle::InputReset( inputdata_t & )
{
	m_pendingReset = true;
}

void CFuncVehicle::ResetVehicle()
{
	ChangeSpeed( 0 );
	StopSound();
	ReleaseDriver();
	m_turn = 0;
	m_launchTime = -1;
	m_nextThrottle = m_nextSteer = m_acceleratorDecay = m_steeringDecay = m_nextSound = 0;
	SetAbsOrigin( m_spawnOrigin );
	SetAbsAngles( m_spawnAngles );
	if ( m_physicsMode && VPhysicsGetObject() )
		VPhysicsGetObject()->SetPosition( m_spawnOrigin, m_spawnAngles, true );
	Find();
	m_airborne = false;
	m_fallStart = 0;
	m_OnReset.FireOutput( this, this );
}

// -----------------------------------------------------------------------------
// Driver lifecycle and shared weapon policy
// -----------------------------------------------------------------------------
bool CFuncVehicle::BlocksDriverWeapons( CBasePlayer *player ) const
{
	return HasSpawnFlags( 16 ) && m_driver.Get() == player && ( player->GetFlags() & FL_ONTRAIN );
}

void CFuncVehicle::ReleaseDriver()
{
	CBasePlayer *old = m_driver.Get();
	DetachDriver();
	m_driver = NULL;
	if ( old )
	{
		old->SetPhysicsFlag( PFLAG_DIROVERRIDE, false );
		old->RemoveFlag( FL_ONTRAIN );
	}
	RestoreMountedOperatorWeapon( old, m_holsteredWeapon );
	if ( old )
		m_OnDriverExit.FireOutput( old, this );
}

void CFuncVehicle::AttachDriver()
{
	CBasePlayer *player = m_driver.Get();
	if ( !player )
		return;
	if ( m_driverAttached && player->GetMoveParent() == this )
	{
		player->SetLocalOrigin( m_driverLocalOrigin );
		player->SetLocalVelocity( vec3_origin );
		return;
	}
	if ( m_driverAttached || player->GetMoveParent() )
		return;
	m_driverMoveType = player->GetMoveType();
	player->SetParent( this );
	player->SetLocalOrigin( m_driverLocalOrigin );
	player->SetMoveType( MOVETYPE_NONE );
	player->SetLocalVelocity( vec3_origin );
	player->SetGroundEntity( this );
	m_driverAttached = true;
}

void CFuncVehicle::DetachDriver()
{
	CBasePlayer *player = m_driver.Get();
	if ( m_driverAttached && player && player->GetMoveParent() == this )
	{
		player->SetParent( NULL );
		if ( player->GetMoveType() == MOVETYPE_NONE )
			player->SetMoveType( static_cast<MoveType_t>( m_driverMoveType ) );
		player->SetGroundEntity( NULL );
		player->SetAbsVelocity( vec3_origin );
	}
	m_driverAttached = false;
}

// Callbacks only enqueue: mapper outputs may remove or reset the vehicle.
void CFuncVehicle::QueueImpact( CBaseEntity *other, float speed )
{
	if ( !other || other == m_driver.Get() || speed < 80 || !IsFinite( speed ) )
		return;
	if ( speed > m_impactSpeed )
	{
		m_impactSpeed = speed;
		m_impactEntity = other;
	}
}

void CFuncVehicle::VPhysicsCollision( int index, gamevcollisionevent_t *event )
{
	BaseClass::VPhysicsCollision( index, event );
	if ( event )
		QueueImpact( event->pEntities[1 - index], event->collisionSpeed );
}

void CFuncVehicle::UpdateTravelEvents()
{
	if ( m_impactSpeed > 0 && gpGlobals->curtime >= m_nextImpact )
	{
		CHandle<CBaseEntity> hit = m_impactEntity;
		float speed = m_impactSpeed;
		m_impactSpeed = 0;
		m_impactEntity = NULL;
		m_nextImpact = gpGlobals->curtime + .3f;
		m_OnImpactSpeed.Set( speed, hit.Get(), this );
		m_OnCollision.FireOutput( hit.Get(), this );
	}
	Vector bottom = WorldSpaceCenter();
	bottom.z = WorldAlignMins().z + GetAbsOrigin().z + 8;
	trace_t ground;
	UTIL_TraceLine( bottom, bottom - Vector( 0, 0, 48 ), MASK_SOLID, this, COLLISION_GROUP_NONE, &ground );
	bool falling = ground.fraction == 1 && !ground.startsolid;
	if ( falling && !m_airborne )
	{
		m_airborne = true;
		m_fallStart = gpGlobals->curtime;
		m_OnFall.FireOutput( this, this );
	}

	else if ( !falling && m_airborne )
	{
		m_airborne = false;
		m_OnFallDuration.Set( gpGlobals->curtime - m_fallStart, this, this );
		m_OnLand.FireOutput( this, this );
	}
	bool water = ( UTIL_PointContents( bottom, MASK_ALL ) & CONTENTS_WATER ) != 0;
	if ( water != m_inWater )
	{
		m_inWater = water;
		if ( water )
			m_OnEnterWater.FireOutput( this, this );
		else
			m_OnExitWater.FireOutput( this, this );
	}
}
BEGIN_DATADESC( CFuncVehicleControls )
DEFINE_THINKFUNC( Find ), END_DATADESC() void CFuncVehicleControls::Spawn()
{
	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );
	SetModel( STRING( GetModelName() ) );
	AddEffects( EF_NODRAW );
	SetThink( &CFuncVehicleControls::Find );
	SetNextThink( gpGlobals->curtime + .05f );
}

void CFuncVehicleControls::Find()
{
	CBaseEntity *target = NULL;
	while ( ( target = gEntList.FindEntityByName( target, m_target ) ) != NULL )
	{
		CFuncVehicle *vehicle = dynamic_cast<CFuncVehicle *>( target );
		if ( vehicle )
		{
			vehicle->SetControls( this );
			UTIL_Remove( this );
			return;
		}
	}
	Warning( "func_vehiclecontrols %s: missing func_vehicle target %s\n", GetDebugName(),
	         STRING( m_target ) );
	UTIL_Remove( this );
}
