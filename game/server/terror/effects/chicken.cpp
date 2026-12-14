// Interactive chicken: CS behavior expressed as NextBot Actions and nav paths.
#include "cbase.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "chicken.h"
#include "chicken_behavior.h"
#include "NextBot/NextBotGroundLocomotion.h"
#include "NextBot/NextBotBodyInterface.h"
#include "NextBot/NextBotIntentionInterface.h"
#include "player.h"
#include "filesystem.h"
#include "movevars_shared.h"
#include "physics_prop_ragdoll.h"
#include "TerrorPlayer.h"
#include "tier0/memdbgon.h"

extern ISoundEmitterSystemBase *soundemitterbase;

extern ConVar nb_update_frequency;
extern ConVar nb_update_maxslide;

static float ChickenInterpolationInterval()
{
	const int updateTicks = MAX( 1, TIME_TO_TICKS( nb_update_frequency.GetFloat() ) );
	return TICKS_TO_TIME( updateTicks + MAX( 0, nb_update_maxslide.GetInt() ) + 1 );
}

static const char *CHICKEN_MODEL = "models/sirgibs/ragdolls/chicken.mdl";

// Animation and airborne transitions belong to the body, not the thinking AI.
class CChickenBody : public IBody
{
  public:
	CChickenBody( CChicken *me ) : IBody( me ), m_me( me ), m_wasOnGround( false ) {}
	virtual void Reset()
	{
		IBody::Reset();
		m_wasOnGround = false;
	}

	virtual void Update()
	{
		m_me->SetPlaybackRate( 1.0f );
		m_me->StudioFrameAdvance();
		m_me->DispatchAnimEvents( m_me );
		bool grounded = m_me->GetLocomotionInterface()->IsOnGround();
		if ( grounded && !m_wasOnGround )
		{
			m_me->SetChickenActivity( ACT_LAND );
			m_me->Vocalize( "Chicken.Idle" );
		}

		else if ( !grounded && gpGlobals->curtime - m_me->GetLastJumpTime() > 0.1f )
		{
			if ( m_me->GetChickenActivity() != ACT_GLIDE )
				m_me->Vocalize( "Chicken.Fly" );
			if ( m_me->GetChickenActivity() != ACT_GLIDE || m_me->IsSequenceFinished() )
				m_me->SetChickenActivity( ACT_GLIDE );
		}

		else if ( grounded && m_me->GetChickenActivity() == ACT_LAND && m_me->IsSequenceFinished() )
			m_me->SetChickenActivity( m_me->GetMoveActivity() );
		m_wasOnGround = grounded;
	}

	virtual bool StartActivity( Activity activity, unsigned int flags = 0 )
	{
		m_me->SetChickenActivity( activity == ACT_JUMP ? ACT_RUN : activity );
		return true;
	}

	virtual Activity GetActivity() const
	{
		return m_me->GetChickenActivity();
	}

	virtual bool IsActivity( Activity activity ) const
	{
		return GetActivity() == activity;
	}

	virtual const Vector &GetHullMins() const
	{
		return m_me->CollisionProp()->OBBMins();
	}

	virtual const Vector &GetHullMaxs() const
	{
		return m_me->CollisionProp()->OBBMaxs();
	}

	virtual float GetHullWidth() const
	{
		return MAX( m_me->WorldAlignSize().x, m_me->WorldAlignSize().y );
	}

	virtual float GetHullHeight() const
	{
		return m_me->WorldAlignSize().z;
	}

	virtual float GetStandHullHeight() const
	{
		return GetHullHeight();
	}

	virtual float GetCrouchHullHeight() const
	{
		return GetHullHeight();
	}

	virtual unsigned int GetSolidMask() const
	{
		return MASK_PLAYERSOLID;
	}

	virtual unsigned int GetCollisionGroup() const
	{
		return m_me->WantsHeadPerch() ? COLLISION_GROUP_NONE : COLLISION_GROUP_INTERACTIVE_DEBRIS;
	}

  private:
	CChicken *m_me;
	bool m_wasOnGround;
};

// PathFollower now drives the real Approach/FaceTowards implementation.
// Keep the chicken-sized hull, animation speeds and original jump impulse.
class CChickenLocomotion : public NextBotGroundLocomotion
{
  public:
	CChickenLocomotion( CChicken *me )
	    : NextBotGroundLocomotion( me ), m_me( me ), m_runSpeed( 100.0f ), m_walkSpeed( 35.0f )
	{
	}

	void CacheAnimationSpeeds()
	{
		m_runSpeed = AnimationSpeed( ACT_RUN, 100.0f );
		m_walkSpeed = AnimationSpeed( ACT_WALK, 35.0f );
	}

	virtual float GetStepHeight() const
	{
		return m_me->WorldAlignSize().z * 0.5f;
	}

	virtual float GetGravity() const
	{
		return 400.0f;
	}

	virtual float GetDeathDropHeight() const { return 1200.0f; }

	virtual void Update()
	{
		Vector velocity = GetVelocity();
		if ( !IsOnGround() && velocity.z < -110.0f )
		{
			velocity.z = -110.0f;
			SetVelocity( velocity );
		}
		NextBotGroundLocomotion::Update();
	}

	virtual float GetMaxJumpHeight() const
	{
		return 250.0f * 250.0f / ( 2.0f * MAX( GetGravity(), 1.0f ) );
	}

	virtual float GetMaxYawRate() const
	{
		return 360.0f;
	}

	virtual float GetTraversableSlopeLimit() const
	{
		return 0.7071f;
	}

	virtual float GetRunSpeed() const
	{
		return m_runSpeed;
	}

	virtual float GetWalkSpeed() const
	{
		return m_walkSpeed;
	}

	virtual bool ShouldCollideWith( const CBaseEntity *other ) const
	{
		// CS's chicken traces ignore players and NPCs. Avoid blocking survivors.
		if ( other && m_me->IsFollowing( other ) && m_me->WantsHeadPerch() )
			return true;
		return other && !other->IsPlayer() && !other->IsNPC() &&
		       !( const_cast<CBaseEntity *>( other )->MyNextBotPointer() != NULL );
	}

	virtual bool IsEntityTraversable( CBaseEntity *other, TraverseWhenType when = EVENTUALLY ) const
	{
		// A chicken must never break doors or props like an infected can.
		return other && ( other->IsPlayer() || other->IsNPC() || ( other->MyNextBotPointer() != NULL ) );
	}

	virtual void Jump()
	{
		m_me->Jump();
	}

	void JumpWithVelocity( float velocity )
	{
		NextBotGroundLocomotion::Jump();
		Vector vel = GetVelocity();
		vel.z = velocity;
		SetVelocity( vel );
	}

	virtual bool ClimbUpToLedge( const Vector &goal, const Vector &forward, const CBaseEntity *obstacle )
	{
		if ( goal.z - GetFeet().z > GetMaxJumpHeight() || !m_me->CanJump() || !IsOnGround() )
			return false;
		m_me->Jump();
		return IsClimbingOrJumping();
	}

	virtual void JumpAcrossGap( const Vector &goal, const Vector &forward )
	{
		if ( !m_me->CanJump() )
			return;
		m_me->Jump();
		Vector direction = goal - GetFeet();
		direction.z = 0.0f;
		direction.NormalizeInPlace();
		Vector velocity = GetVelocity();
		velocity.x = GetRunSpeed() * direction.x;
		velocity.y = GetRunSpeed() * direction.y;
		SetVelocity( velocity );
	}

	virtual void ClimbLadder( const CNavLadder *, const CNavArea * ) {}
	virtual void DescendLadder( const CNavLadder *, const CNavArea * ) {}

  private:
	float AnimationSpeed( Activity activity, float fallback ) const
	{
		int sequence = m_me->SelectWeightedSequence( activity );
		float speed = sequence >= 0 ? m_me->GetSequenceGroundSpeed( sequence ) : 0.0f;
		return speed > 0.0f ? speed : fallback;
	}
	CChicken *m_me;
	float m_runSpeed;
	float m_walkSpeed;
};

LINK_ENTITY_TO_CLASS( chicken, CChicken );
PRECACHE_REGISTER( chicken );
IMPLEMENT_SERVERCLASS_ST( CChicken, DT_CChicken )
SendPropBool( SENDINFO( m_jumpedThisFrame ) ), SendPropEHandle( SENDINFO( m_leader ) ),
SendPropFloat( SENDINFO( m_interpolationInterval ), 0, SPROP_NOSCALE ),
SendPropFloat( SENDINFO( m_headYaw ), 10, 0, -60.0f, 60.0f ),
SendPropFloat( SENDINFO( m_headPitch ), 10, 0, -35.0f, 35.0f ),
    END_SEND_TABLE() BEGIN_DATADESC( CChicken ) DEFINE_USEFUNC( ChickenUse ),
    DEFINE_FIELD( m_flLastJumpTime, FIELD_TIME ), DEFINE_FIELD( m_flActiveFollowStartTime, FIELD_TIME ),
    DEFINE_FIELD( m_leader, FIELD_EHANDLE ),
    END_DATADESC()

class CChickenIntention : public IIntention
{
public:
    CChickenIntention( CChicken *chicken ) : IIntention( chicken ), m_chicken( chicken ), m_behavior( NULL ) {}
    virtual ~CChickenIntention() { delete m_behavior; }
    virtual void Reset()
    {
        delete m_behavior;
        m_behavior = new Behavior<CChicken>( new CChickenMain );
    }
    virtual void Update()
    {
        if ( m_behavior )
            m_behavior->Update( m_chicken, GetUpdateInterval() );
    }
    virtual INextBotEventResponder *FirstContainedResponder() const { return m_behavior; }
private:
    CChicken *m_chicken;
    Behavior<CChicken> *m_behavior;
};

        CChicken::CChicken()
{
	m_headPerched = false;
	m_headYaw = m_headPitch = 0.0f;
	m_interpolationInterval = ChickenInterpolationInterval();
	m_idleLookYaw = m_idleLookPitch = 0.0f;
	m_activity = ACT_INVALID;
	m_moveActivity = ACT_IDLE;
	m_flLastJumpTime = 0.0f;
	m_flActiveFollowStartTime = 0.0f;
	m_fleeDuration = 0.0f;
	m_fleeFrom = NULL;
	m_leader = NULL;
	m_jumpedThisFrame = false;
	// Components register in reverse order: intention, locomotion, then body.
	m_body = new CChickenBody( this );
	m_locomotor = new CChickenLocomotion( this );
	m_intention = new CChickenIntention( this );
	m_intention->Reset();
}

CChicken::~CChicken()
{
	// Actions own paths and may access components while being destroyed.
	delete m_intention;
	delete m_locomotor;
	delete m_body;
}

ILocomotion *CChicken::GetLocomotionInterface() const
{
	return m_locomotor;
}

IBody *CChicken::GetBodyInterface() const
{
	return m_body;
}

CBasePlayer *CChicken::GetLeader() const
{
	return m_leader.Get();
}

void CChicken::Precache()
{
	if ( GetModelName() == NULL_STRING )
		SetModelName( AllocPooledString( CHICKEN_MODEL ) );
	if ( filesystem && !filesystem->FileExists( STRING( GetModelName() ), "GAME" ) )
		return;
	PrecacheModel( STRING( GetModelName() ) );
	BaseClass::Precache();
	// Keep the original sound events. Only precache scripts supplied by the mod.
	const char *sounds[] = { "Chicken.Idle", "Chicken.Panic", "Chicken.Fly", "Chicken.FlapWings",
	                         "Chicken.Death" };
	for ( int i = 0; i < ARRAYSIZE( sounds ); ++i )
	{
		if ( soundemitterbase && soundemitterbase->IsValidIndex( soundemitterbase->GetSoundIndex( sounds[i] ) ) )
			PrecacheScriptSound( sounds[i] );
	}
}

void CChicken::Spawn()
{
	Precache();
	if ( filesystem && !filesystem->FileExists( STRING( GetModelName() ), "GAME" ) )
	{
		Warning( "Chicken model missing: %s\n", STRING( GetModelName() ) );
		UTIL_Remove( this );
		return;
	}
	SetModel( STRING( GetModelName() ) );
	BaseClass::Spawn();
	SetSimulatedEveryTick( false );
	SetAnimatedEveryTick( false );
	m_interpolationInterval = ChickenInterpolationInterval();
	// Keep rendering continuous while NextBot schedules its decisions.
	UseClientSideAnimation();
	RemoveEffects( EF_NOINTERP );
	SetCollisionGroup( COLLISION_GROUP_INTERACTIVE_DEBRIS );
	Vector mins, maxs;
	modelinfo->GetModelBounds( modelinfo->GetModel( GetModelIndex() ), mins, maxs );
	mins.z = 0.0f;
	SetCollisionBounds( mins, maxs );
	m_locomotor->CacheAnimationSpeeds();
	SetViewOffset( Vector( 0, 0, maxs.z * 0.75f ) );
	SetHealth( 1 );
	SetMaxHealth( 1 );
	SetBloodColor( DONT_BLEED );
	m_lifeState = LIFE_ALIVE;
	m_takedamage = DAMAGE_YES;
	SetUse( &CChicken::ChickenUse );
	CancelHeadPerch();
	CancelHeadPerch();
	m_leader = NULL;
	m_fleeFrom = NULL;
	m_jumpedThisFrame = false;
	m_flLastJumpTime = gpGlobals->curtime;
	SetChickenActivity( ACT_IDLE );
	StopMoving();
	ListenForPlayerEvents();
}

void CChicken::OnRestore()
{
	BaseClass::OnRestore();
	SetSimulatedEveryTick( false );
	SetAnimatedEveryTick( false );
	m_interpolationInterval = ChickenInterpolationInterval();
	UseClientSideAnimation();
	CancelHeadPerch();
	RemoveEffects( EF_NOINTERP );
	// Rebuild the action stack and its transient paths, retaining the leader.
	m_locomotor->Reset();
	m_locomotor->CacheAnimationSpeeds();
	m_body->Reset();
	m_intention->Reset();
	m_updateTimer.Invalidate();
	m_startleTimer.Invalidate();
	m_vocalizeTimer.Invalidate();
	m_reuseTimer.Invalidate();
	m_fleeFrom = NULL;
	m_jumpedThisFrame = false;
	SetChickenActivity( ACT_IDLE );
	StopMoving();
		// Creation already resets the client's interpolation history. Keeping this
	// effect set disables interpolation on every subsequent network update.
	RemoveEffects( EF_NOINTERP );
	ListenForPlayerEvents();
}

void CChicken::Vocalize( const char *sound )
{
	if ( soundemitterbase && soundemitterbase->IsValidIndex( soundemitterbase->GetSoundIndex( sound ) ) )
		EmitSound( sound );
}

void CChicken::SetChickenActivity( Activity activity )
{
	m_activity = activity;
	int sequence = SelectWeightedSequence( activity );
	if ( sequence < 0 )
		sequence = LookupSequence( "idle01" );
	if ( sequence < 0 )
		sequence = 0;
	ResetSequence( sequence );
	ResetSequenceInfo();
	SetCycle( 0.0f );
}

void CChicken::SetMoveActivity( Activity activity )
{
	m_moveActivity = activity;
	float speed = activity == ACT_RUN    ? m_locomotor->GetRunSpeed()
	              : activity == ACT_WALK ? m_locomotor->GetWalkSpeed()
	                                     : 0.0f;
	m_locomotor->SetDesiredSpeed( speed );
	if ( m_locomotor->IsOnGround() && !m_locomotor->IsClimbingOrJumping() &&
	     ( m_activity != ACT_LAND || IsSequenceFinished() ) && m_activity != activity )
		SetChickenActivity( activity );
}

void CChicken::StopMoving()
{
	SetMoveActivity( ACT_IDLE );
	if ( m_locomotor->IsOnGround() )
		m_locomotor->SetVelocity( vec3_origin );
	m_locomotor->ClearStuckStatus( "Chicken waiting" );
}

void CChicken::Touch( CBaseEntity *other )
{
	BaseClass::Touch( other );
	// World/props are path obstacles, not threats that cause endless panic.
	if ( other && ( other->IsPlayer() || other->IsNPC() || ( other->MyNextBotPointer() != NULL ) ) &&
	     !IsFollowingSomeone() )
		RequestFlee( other, RandomFloat( 2.0f, 3.0f ) );
}

void CChicken::Follow( CBasePlayer *leader )
{
	CancelHeadPerch();
	m_leader = leader;
	m_flActiveFollowStartTime = gpGlobals->curtime;
}

void CChicken::RequestFlee( CBaseEntity *from, float duration, float delay )
{
	if ( !from || !IsAlive() || m_startleTimer.HasStarted() )
		return;
	m_fleeFrom = from;
	CancelHeadPerch();
	m_fleeDuration = duration;
	m_startleTimer.Start( delay );
}

CBaseEntity *CChicken::ConsumeThreat( float *duration )
{
	if ( !m_startleTimer.HasStarted() || !m_startleTimer.IsElapsed() )
		return NULL;
	CBaseEntity *threat = m_fleeFrom.Get();
	*duration = m_fleeDuration;
	m_startleTimer.Invalidate();
	m_fleeFrom = NULL;
	return threat;
}

void CChicken::ListenForPlayerEvents()
{
	const char *events[] = { "weapon_fire", "weapon_reload", "player_footstep", "player_jump",
	                         "player_hurt", "player_death", "player_use", "heal_success", "player_shoved" };
	for ( int i = 0; i < ARRAYSIZE( events ); ++i ) ListenForGameEvent( events[i] );
}

void CChicken::FireGameEvent( IGameEvent *event )
{
	if ( !IsAlive() || !event ) return;
	CBasePlayer *player = UTIL_PlayerByUserId( event->GetInt( "userid" ) );
	if ( !player ) return;
	const char *name = event->GetName();
	bool shot = FStrEq( name, "weapon_fire" );
	bool danger = shot || FStrEq( name, "player_hurt" ) || FStrEq( name, "player_death" ) || FStrEq( name, "player_shoved" );
	float hearing = shot ? ( event->GetBool( "silenced" ) ? 220.0f : 1100.0f ) : ( danger ? 500.0f : 300.0f );
	float distance = ( player->GetAbsOrigin() - GetAbsOrigin() ).Length();
	if ( distance > hearing ) return;
	// Walls muffle sounds; they do not make a nearby gun inaudible.
	if ( distance > hearing * 0.4f && !player->IsLineOfSightClear( this ) ) return;
	m_lookTarget = player;
	m_lookTimer.Start( danger ? 3.0f : 2.0f );
	if ( danger )
	{
		RequestFlee( player, RandomFloat( 2.0f, 4.0f ), RandomFloat( 0.05f, 0.2f ) );
		if ( m_reactionTimer.IsElapsed() )
		{
			Vocalize( "Chicken.Panic" );
			m_reactionTimer.Start( 1.5f );
		}
	}
	else if ( m_reactionTimer.IsElapsed() )
	{
		m_reactionTimer.Start( RandomFloat( 2.0f, 4.0f ) );
		if ( IsFollowing( player ) && FStrEq( name, "player_jump" ) && !m_headPerched && CanJump() ) Jump( 120.0f );
		if ( IsFollowing( player ) && ( FStrEq( name, "heal_success" ) || FStrEq( name, "player_use" ) ) ) Vocalize( "Chicken.Idle" );
		if ( !IsFollowingSomeone() && FStrEq( name, "player_footstep" ) && distance < 100.0f ) RequestFlee( player, 1.0f );
	}
}

void CChicken::RequestHeadPerch()
{
	m_headPerchTimer.Start( 3.0f ); // Deadline for physically reaching the head.
}

void CChicken::CancelHeadPerch()
{
	m_headPerchTimer.Invalidate();
	if ( !m_headPerched && !GetMoveParent() ) return;
	bool wasPerched = m_headPerched || GetMoveParent() == GetLeader();
	if ( GetMoveParent() == GetLeader() ) SetParent( NULL );
	m_headPerched = false;
	if ( wasPerched )
	{
		m_locomotor->Reset();
		SetGroundEntity( NULL );
		Vector forward;
		AngleVectors( QAngle( 0, GetAbsAngles().y, 0 ), &forward );
		Vector velocity = forward * 90.0f + Vector( 0, 0, 80.0f );
		m_locomotor->SetVelocity( velocity );
		Vocalize( "Chicken.FlapWings" );
	}
}

bool CChicken::UpdateHeadPerch()
{
	CBasePlayer *owner = GetLeader();
	if ( !WantsHeadPerch() || !owner || !owner->IsAlive() || m_startleTimer.HasStarted() )
	{
		CancelHeadPerch();
		return false;
	}
	Vector head = owner->EyePosition() + Vector( 0, 0, 10.0f );
	Vector delta = head - GetAbsOrigin();
	if ( !m_headPerched && !( delta.Length2D() < 24.0f && fabsf( delta.z ) < 16.0f && m_locomotor->GetVelocity().z <= 0.0f ) ) return false;
	trace_t tr;
	CTraceFilterSkipTwoEntities filter( this, owner, COLLISION_GROUP_NONE );
	UTIL_TraceHull( m_headPerched ? m_lastPerchPosition : GetAbsOrigin(), head,
	                CollisionProp()->OBBMins(), CollisionProp()->OBBMaxs(), MASK_PLAYERSOLID, &filter, &tr );
	if ( tr.startsolid || tr.fraction < 1.0f || owner->GetWaterLevel() > 1 )
	{
		bool wasPerched = m_headPerched;
		CancelHeadPerch();
		// Leave at the last unobstructed point rather than inside a ceiling.
		if ( wasPerched && !tr.startsolid ) SetAbsOrigin( tr.endpos );
		return false;
	}
	if ( !m_headPerched )
	{
		m_headPerched = true;
		m_headPerchTimer.Start( RandomFloat( 15.0f, 40.0f ) );
		SetParent( owner ); // Networked parent carries the chicken smoothly with its owner.
		m_locomotor->Reset();
		Vocalize( "Chicken.Idle" );
	}
	m_lastPerchPosition = head;
	SetAbsOrigin( head );
	SetLocalVelocity( vec3_origin );
	SetGroundEntity( NULL );
	if ( m_activity != ACT_IDLE ) SetChickenActivity( ACT_IDLE );
	StudioFrameAdvance();
	DispatchAnimEvents( this );
	return true; // Do not integrate ground locomotion while attached.
}

void CChicken::UpdateAttention()
{
	if ( m_attentionTimer.IsElapsed() )
	{
		m_attentionTimer.Start( RandomFloat( 0.5f, 1.2f ) );
		if ( m_lookTimer.IsElapsed() )
		{
			CBaseEntity *target = NULL;
			m_idleLookYaw = RandomFloat( -35.0f, 35.0f );
			m_idleLookPitch = RandomFloat( -12.0f, 12.0f );
			float best = 500.0f * 500.0f;
			for ( int i = 1; i <= gpGlobals->maxClients; ++i )
			{
				CBasePlayer *player = UTIL_PlayerByIndex( i );
				if ( !player || !player->IsAlive() || ( m_headPerched && player == GetLeader() ) ) continue;
				float distance = ( player->GetAbsOrigin() - GetAbsOrigin() ).LengthSqr();
				if ( distance < best && player->IsLineOfSightClear( this ) ) { target = player; best = distance; }
			}
			m_lookTarget = target;
		}
	}
	float yaw = m_idleLookYaw, pitch = m_idleLookPitch;
	if ( m_lookTarget.Get() )
	{
		QAngle angles;
		VectorAngles( m_lookTarget->EyePosition() - EyePosition(), angles );
		yaw = clamp( AngleDiff( angles.y, GetAbsAngles().y ), -55.0f, 55.0f );
		pitch = clamp( AngleNormalize( angles.x ), -30.0f, 30.0f );
	}
	m_headYaw = Approach( yaw, m_headYaw, 120.0f * gpGlobals->frametime );
	m_headPitch = Approach( pitch, m_headPitch, 90.0f * gpGlobals->frametime );
	// Custom chicken models may omit these controllers: never write index -1.
	int headYaw = LookupPoseParameter( "head_yaw" );
	int headPitch = LookupPoseParameter( "head_pitch" );
	if ( headYaw >= 0 ) SetPoseParameter( headYaw, m_headYaw );
	if ( headPitch >= 0 ) SetPoseParameter( headPitch, m_headPitch );
	if ( !m_headPerched && m_moveActivity == ACT_IDLE && m_lookTarget.Get() ) m_locomotor->FaceTowards( m_lookTarget->WorldSpaceCenter() );
}

void CChicken::UpdateSenses()
{
	if ( IsFollowingSomeone() || !m_updateTimer.IsElapsed() )
		return;
	m_updateTimer.Start( RandomFloat( 0.5f, 1.0f ) );
	float closestRangeSq = 200.0f * 200.0f;
	CBasePlayer *closest = NULL;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );
		if ( !player || !player->IsAlive() )
			continue;
		float rangeSq = ( player->GetAbsOrigin() - GetAbsOrigin() ).LengthSqr();
		Vector velocity;
		player->GetVelocity( &velocity, NULL );
		if ( rangeSq < closestRangeSq && velocity.Length() > 126.0f && player->IsLineOfSightClear( this ) )
		{
			closestRangeSq = rangeSq;
			closest = player;
		}
	}
	if ( closest )
		RequestFlee( closest, RandomFloat( 0.5f, 1.0f ) );
}

void CChicken::Update()
{
	m_interpolationInterval = ChickenInterpolationInterval();
	if ( !IsAlive() )
		return;
	UpdateSenses();
	UpdateAttention();
	if ( UpdateHeadPerch() ) return;
	BaseClass::Update(); // Behavior/Actions decide; locomotion moves; body animates.
	if ( ( m_activity == ACT_IDLE || m_activity == ACT_WALK ) && m_vocalizeTimer.IsElapsed() )
	{
		m_vocalizeTimer.Start( RandomFloat( 1.5f, 4.5f ) );
		Vocalize( "Chicken.Idle" );
	}
}

IIntention *CChicken::GetIntentionInterface() const { return m_intention; }

bool CChicken::CanJump() const
{
	CNavArea *area = GetLastKnownArea();
	return m_locomotor->IsOnGround() && !m_locomotor->IsClimbingOrJumping() &&
	       gpGlobals->curtime - m_flLastJumpTime > 1.0f &&
	       ( !area || !area->HasAttributes( NAV_MESH_NO_JUMP ) );
}

void CChicken::Jump( float velocity )
{
	if ( !CanJump() )
		return;
	m_locomotor->JumpWithVelocity( velocity );
	m_flLastJumpTime = gpGlobals->curtime;
	// Toggle the replicated bit: consecutive jumps always reach the client.
	m_jumpedThisFrame = !m_jumpedThisFrame;
}

void CChicken::ChickenUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value )
{
	CBasePlayer *player = ToBasePlayer( activator );
	if ( !player || !player->IsAlive() || !IsAlive() || !m_reuseTimer.IsElapsed() ||
	     ( player->GetAbsOrigin() - GetAbsOrigin() ).IsLengthGreaterThan( 1000.0f ) )
		return;
	if ( IsFollowing( player ) )
	{
		Follow( NULL );
		StopMoving();
		Vocalize( "Chicken.Idle" );
	}
	else
	{
		// Already adopted: another player cannot steal this chicken.
		if ( IsFollowingSomeone() )
			return;
		Follow( player );
		Vocalize( "Chicken.FlapWings" );
		Jump( 50.0f );
	}
	m_reuseTimer.Start( 1.0f );
}

void CChicken::Event_Killed( const CTakeDamageInfo &info )
{
	if ( !IsAlive() )
		return;
	Vocalize( "Chicken.Death" );
	Follow( NULL );
	BaseClass::Event_Killed( info );
	m_lifeState = LIFE_DEAD;
	m_takedamage = DAMAGE_NO;
	SetUse( NULL );
	StopListeningForAllEvents();
	// Replicated physical corpse: preserve skin, pose, velocity and hit impulse.
	// Retire old corpses through the normal ragdoll limit instead of accumulating.
	CBaseEntity *ragdoll = CreateServerRagdoll( this, m_nForceBone, info, COLLISION_GROUP_DEBRIS, true );
	if ( ragdoll )	
	{
		ragdoll->SetOwnerEntity( NULL );
		AddEffects( EF_NODRAW );
		AddSolidFlags( FSOLID_NOT_SOLID );
		UTIL_Remove( this );
	}

	else if ( !BecomeRagdoll( info, info.GetDamageForce() ) )
		UTIL_Remove( this );
}

CON_COMMAND_F( chicken_add, "Spawn a chicken where you are aiming.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;
	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
		player = UTIL_GetListenServerHost();
	if ( !player )
		return;
	Vector forward;
	player->EyeVectors( &forward );
	trace_t trace;
	UTIL_TraceLine( player->EyePosition(), player->EyePosition() + forward * 8192.0f, MASK_NPCSOLID, player,
	                COLLISION_GROUP_NONE, &trace );
	if ( !trace.DidHit() || trace.startsolid )
		return;
	CBaseEntity *chicken = CreateEntityByName( "chicken" );
	if ( !chicken )
		return;
	chicken->SetAbsOrigin( trace.endpos + trace.plane.normal * 16.0f );
	chicken->SetAbsAngles( QAngle( 0, player->GetAbsAngles().y, 0 ) );
	DispatchSpawn( chicken );
}
