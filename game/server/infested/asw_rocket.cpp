#include "cbase.h"
#include "asw_rocket.h"
#include "smoke_trail.h"
#include "te_effect_dispatch.h"
#include "explode.h"
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_ROCKET_MODEL "models/swarm/MiniRocket/MiniRocket.mdl"

PRECACHE_REGISTER( asw_rocket );

IMPLEMENT_SERVERCLASS_ST(CASW_Rocket, DT_ASW_Rocket)
	
END_SEND_TABLE()

BEGIN_DATADESC( CASW_Rocket )

	DEFINE_FIELD( m_hHomingTarget,			FIELD_EHANDLE ),
	DEFINE_FIELD( m_hRocketTrail,			FIELD_EHANDLE ),
	DEFINE_FIELD( m_flAugerTime,			FIELD_TIME ),
	DEFINE_FIELD( m_flMarkDeadTime,			FIELD_TIME ),
	DEFINE_FIELD( m_flGracePeriodEndsAt,	FIELD_TIME ),
	DEFINE_FIELD( m_flDamage,				FIELD_FLOAT ),
	DEFINE_FIELD( m_bCreateDangerSounds,	FIELD_BOOLEAN ),
	
	// Function Pointers
	DEFINE_FUNCTION( MissileTouch ),
	DEFINE_FUNCTION( AccelerateThink ),
	DEFINE_FUNCTION( AugerThink ),
	DEFINE_FUNCTION( IgniteThink ),
	DEFINE_FUNCTION( SeekThink ),

END_DATADESC()
LINK_ENTITY_TO_CLASS( asw_rocket, CASW_Rocket );

ConVar asw_rocket_min_speed("asw_rocket_min_speed", "280", FCVAR_CHEAT);
ConVar asw_rocket_max_speed("asw_rocket_max_speed", "600", FCVAR_CHEAT);
ConVar asw_rocket_acceleration("asw_rocket_acceleration", "60", FCVAR_CHEAT);
ConVar asw_rocket_drag("asw_rocket_drag", "0.90", FCVAR_CHEAT);
ConVar asw_rocket_lifetime("asw_rocket_lifetime", "3.0", FCVAR_CHEAT);
ConVar asw_rocket_homing_range("asw_rocket_homing_range", "160000", FCVAR_CHEAT);
ConVar asw_rocket_debug("asw_rocket_debug", "0", FCVAR_CHEAT);

#define ASW_ROCKET_MIN_SPEED asw_rocket_min_speed.GetFloat()
#define ASW_ROCKET_MAX_SPEED asw_rocket_max_speed.GetFloat()
#define ASW_ROCKET_ACCELERATION asw_rocket_acceleration.GetFloat()
#define ASW_ROCKET_DRAG asw_rocket_drag.GetFloat()
#define ASW_ROCKET_LIFETIME asw_rocket_lifetime.GetFloat();
#define ASW_ROCKET_MAX_HOMING_RANGE asw_rocket_homing_range.GetFloat()

CASW_Rocket::CASW_Rocket()
{
	m_hRocketTrail = NULL;
	m_bCreateDangerSounds = false;
}

CASW_Rocket::~CASW_Rocket()
{
}

void CASW_Rocket::Precache( void )
{
	PrecacheScriptSound("ASWRocket.Ignite");
	PrecacheScriptSound("ASWRocket.Accelerate");
	PrecacheScriptSound("ASWRocket.HitWall");	
	PrecacheModel( ASW_ROCKET_MODEL );
}

void CASW_Rocket::Spawn( void )
{
	Precache();

	SetSolid( SOLID_BBOX );
	SetModel(ASW_ROCKET_MODEL);
	UTIL_SetSize( this, -Vector(4,4,4), Vector(4,4,4) );

	SetTouch( &CASW_Rocket::MissileTouch );

	SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );
	SetThink( &CASW_Rocket::IgniteThink );
	
	SetNextThink( gpGlobals->curtime + 0.3f );
	SetDamage( 200.0f );

	m_takedamage = DAMAGE_NO;
	m_iHealth = m_iMaxHealth = 100;
	m_bloodColor = DONT_BLEED;
	m_flGracePeriodEndsAt = 0;

	m_fSpawnTime = gpGlobals->curtime;
	m_fDieTime = gpGlobals->curtime + ASW_ROCKET_LIFETIME;

	AddFlag( FL_OBJECT );
}

void CASW_Rocket::Event_Killed( const CTakeDamageInfo &info )
{
	m_takedamage = DAMAGE_NO;

	ShotDown();
}

unsigned int CASW_Rocket::PhysicsSolidMaskForEntity( void ) const
{ 
	return BaseClass::PhysicsSolidMaskForEntity() | CONTENTS_HITBOX;
}

int CASW_Rocket::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	//if ( ( info.GetDamageType() & (DMG_MISSILEDEFENSE | DMG_AIRBOAT) ) == false )
	return 0;

	bool bIsDamaged;
	if( m_iHealth <= AugerHealth() )
	{
		// This missile is already damaged (i.e., already running AugerThink)
		bIsDamaged = true;
	}
	else
	{
		// This missile isn't damaged enough to wobble in flight yet
		bIsDamaged = false;
	}
	
	int nRetVal = BaseClass::OnTakeDamage_Alive( info );

	if( !bIsDamaged )
	{
		if ( m_iHealth <= AugerHealth() )
		{
			ShotDown();
		}
	}

	return nRetVal;
}

void CASW_Rocket::DumbFire( void )
{
	SetThink( NULL );
	SetMoveType( MOVETYPE_FLY );

	SetModel(ASW_ROCKET_MODEL);
	UTIL_SetSize( this, vec3_origin, vec3_origin );

	//EmitSound( "ASWRocket.Ignite" );

	// Smoke trail.
	//CreateSmokeTrail();
}

void CASW_Rocket::SetGracePeriod( float flGracePeriod )
{
	m_flGracePeriodEndsAt = gpGlobals->curtime + flGracePeriod;

	// Go non-solid until the grace period ends
	AddSolidFlags( FSOLID_NOT_SOLID );
}

void CASW_Rocket::AccelerateThink( void )
{
	Vector vecForward;

	// !!!UNDONE - make this work exactly the same as HL1 RPG, lest we have looping sound bugs again!
	//EmitSound( "ASWRocket.Accelerate" );

	// SetEffects( EF_LIGHT );

	AngleVectors( GetLocalAngles(), &vecForward );
	SetAbsVelocity( vecForward * ASW_ROCKET_MIN_SPEED );

	SetThink( &CASW_Rocket::SeekThink );
	SetNextThink( gpGlobals->curtime + 0.1f );
}

#define AUGER_YDEVIANCE 20.0f
#define AUGER_XDEVIANCEUP 8.0f
#define AUGER_XDEVIANCEDOWN 1.0f

void CASW_Rocket::AugerThink( void )
{
	// If we've augered long enough, then just explode
	if ( m_flAugerTime < gpGlobals->curtime )
	{
		Explode();
		return;
	}

	if ( m_flMarkDeadTime < gpGlobals->curtime )
	{
		m_lifeState = LIFE_DYING;
	}

	QAngle angles = GetLocalAngles();

	angles.y += random->RandomFloat( -AUGER_YDEVIANCE, AUGER_YDEVIANCE );
	angles.x += random->RandomFloat( -AUGER_XDEVIANCEDOWN, AUGER_XDEVIANCEUP );

	SetLocalAngles( angles );

	Vector vecForward;

	AngleVectors( GetLocalAngles(), &vecForward );
	
	SetAbsVelocity( vecForward * 1000.0f );

	SetNextThink( gpGlobals->curtime + 0.05f );
}

// Purpose: Causes the missile to spiral to the ground and explode, due to damage
void CASW_Rocket::ShotDown( void )
{
	CEffectData	data;
	data.m_vOrigin = GetAbsOrigin();

	DispatchEffect( "RPGShotDown", data );

	if ( m_hRocketTrail != NULL )
	{
		m_hRocketTrail->m_bDamaged = true;
	}

	SetThink( &CASW_Rocket::AugerThink );
	SetNextThink( gpGlobals->curtime );
	m_flAugerTime = gpGlobals->curtime + 1.5f;
	m_flMarkDeadTime = gpGlobals->curtime + 0.75;	
}

void CASW_Rocket::DoExplosion( bool bHitWall )
{
	Vector vecExplosionPos = GetAbsOrigin();
	CPASFilter filter( vecExplosionPos );
	UserMessageBegin( filter, "ASWFlechetteExplosion" );
		WRITE_FLOAT( vecExplosionPos.x );
		WRITE_FLOAT( vecExplosionPos.y );
		WRITE_FLOAT( vecExplosionPos.z );
		WRITE_BOOL( false );	// bHitWall
		//WRITE_VEC3COORD( tr.endpos );
	MessageEnd();

	RadiusDamage ( CTakeDamageInfo( this, GetOwnerEntity(), GetDamage(), DMG_BLAST ), GetAbsOrigin(), 50, CLASS_NONE, NULL );
}

void CASW_Rocket::Explode( void )
{
	// Don't explode against the skybox. Just pretend that 
	// the missile flies off into the distance.
	Vector forward;

	GetVectors( &forward, NULL, NULL );

	trace_t tr;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + forward * 16, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

	m_takedamage = DAMAGE_NO;
	SetSolid( SOLID_NONE );
	if( tr.fraction == 1.0 || !(tr.surface.flags & SURF_SKY) )
	{
		bool bHitCreature = tr.m_pEnt && tr.m_pEnt->IsNPC();
		DoExplosion(!bHitCreature);
	}

	if( m_hRocketTrail )
	{
		m_hRocketTrail->SetLifetime(0.1f);
		m_hRocketTrail = NULL;
	}

	StopSound( "ASWRocket.Ignite" );
	UTIL_Remove( this );
}

void CASW_Rocket::MissileTouch( CBaseEntity *pOther )
{
	Assert( pOther );
	
	// Don't touch triggers (but DO hit weapons)
	if ( pOther->IsSolidFlagSet(FSOLID_TRIGGER|FSOLID_VOLUME_CONTENTS) && pOther->GetCollisionGroup() != COLLISION_GROUP_WEAPON )
		return;

	if (pOther == GetOwnerEntity())
		return;

	// don't hit other rockets
	if ( dynamic_cast<CASW_Rocket*>(pOther) )
		return;

	if (asw_rocket_debug.GetBool())
		Msg("Rocket exploding on %d:%s\n", pOther->entindex(), pOther->GetClassname());
	//Msg("owner is %d:%s\n", GetOwnerEntity() ? GetOwnerEntity()->entindex() : -1,
		//GetOwnerEntity() ? GetOwnerEntity()->GetClassname() : "unknown");

	Explode();
}

void CASW_Rocket::CreateSmokeTrail( void )
{
	if ( m_hRocketTrail )
		return;

	// Smoke trail.
	if ( (m_hRocketTrail = RocketTrail::CreateRocketTrail()) != NULL )
	{
		m_hRocketTrail->m_Opacity = 0.2f;
		m_hRocketTrail->m_SpawnRate = 100;
		m_hRocketTrail->m_ParticleLifetime = 0.5f;
		m_hRocketTrail->m_StartColor.Init( 0.65f, 0.65f , 0.65f );
		m_hRocketTrail->m_EndColor.Init( 0.0, 0.0, 0.0 );
		m_hRocketTrail->m_StartSize = 4;
		m_hRocketTrail->m_EndSize = 16;
		m_hRocketTrail->m_SpawnRadius = 2;
		m_hRocketTrail->m_MinSpeed = 2;
		m_hRocketTrail->m_MaxSpeed = 16;
		
		m_hRocketTrail->SetLifetime( 999 );
		m_hRocketTrail->FollowEntity( this, "0" );
	}
}

void CASW_Rocket::IgniteThink( void )
{
	SetMoveType( MOVETYPE_FLY );
	SetModel(ASW_ROCKET_MODEL);
	UTIL_SetSize( this, vec3_origin, vec3_origin );
 	RemoveSolidFlags( FSOLID_NOT_SOLID );

	//TODO: Play opening sound

	Vector vecForward;

	//EmitSound( "ASWRocket.Ignite" );

	AngleVectors( GetLocalAngles(), &vecForward );
	SetAbsVelocity( vecForward * ASW_ROCKET_MIN_SPEED );

	SetThink( &CASW_Rocket::SeekThink );
	SetNextThink( gpGlobals->curtime );
}

void CASW_Rocket::FindHomingPosition( Vector *pTarget )
{	
	if (!m_hHomingTarget.Get())
	{
		float		bestdist = 0;		
		CBaseEntity	*bestent = NULL;

		Vector v_forward, v_right, v_up;
		AngleVectors( GetAbsAngles(), &v_forward, &v_right, &v_up );

		// find the aimtarget nearest us
		int count = AimTarget_ListCount();		
		if ( count )
		{
			CBaseEntity **pList = (CBaseEntity **)stackalloc( sizeof(CBaseEntity *) * count );
			AimTarget_ListCopy( pList, count );

			CTraceFilterSkipTwoEntities filter(this, GetOwnerEntity(), COLLISION_GROUP_NONE);

			for ( int i = 0; i < count; i++ )
			{
				CBaseEntity *pEntity = pList[i];

				if (!pEntity || !pEntity->IsAlive() || !pEntity->edict() || !pEntity->IsNPC() )
				{
					//Msg("not alive or not an edict, skipping\n");
					continue;
				}
		
				// don't autoaim onto marines
				if (pEntity->Classify() == CLASS_PLAYER_ALLY_VITAL)
					continue;

				Vector center = pEntity->BodyTarget( GetAbsOrigin() );
				Vector center_flat = center;
				center_flat.z = GetAbsOrigin().z;

				Vector dir = (center - GetAbsOrigin());
				VectorNormalize( dir );

				Vector dir_flat = (center_flat - GetAbsOrigin());
				VectorNormalize( dir_flat );

				// make sure it's in front of the rocket
				float dot = DotProduct (dir, v_forward );
				//if (dot < 0)
				//{					
					//continue;
				//}
				
				float dist = (pEntity->GetAbsOrigin() - GetAbsOrigin()).LengthSqr();
				if (dist > ASW_ROCKET_MAX_HOMING_RANGE)
					continue;

				// check another marine isn't between us and the target to reduce FF
				trace_t tr;
				UTIL_TraceLine(GetAbsOrigin(), pEntity->WorldSpaceCenter(), MASK_SHOT, &filter, &tr);
				if (tr.fraction < 1.0f && tr.m_pEnt != pEntity && tr.m_pEnt && tr.m_pEnt->Classify() == CLASS_PLAYER_ALLY_VITAL)
					continue;

				// increase distance if dot isn't towards us
				dist += (1.0f - dot) * 150;	// bias of x units when object is 90 degrees to the side
				if (bestdist == 0 || dist < bestdist)
				{
					bestdist = dist;
					bestent = pEntity;
				}
			}
			m_hHomingTarget = bestent;
		}
	}

	if (m_hHomingTarget.Get())
	{
		*pTarget = m_hHomingTarget->WorldSpaceCenter();
		return;
	}
	// just fly straight if there's nothing to home in on
	Vector vecDir = GetAbsVelocity();
	vecDir.z = 0;
	*pTarget = GetAbsOrigin() + vecDir * 200.0f;
}


void CASW_Rocket::SeekThink( void )
{
	//CBaseEntity	*pBestDot	= NULL;

	// If we have a grace period, go solid when it ends
	if ( m_flGracePeriodEndsAt )
	{
		if ( m_flGracePeriodEndsAt < gpGlobals->curtime )
		{
			RemoveSolidFlags( FSOLID_NOT_SOLID );
			m_flGracePeriodEndsAt = 0;
		}
	}

	Vector	targetPos;

	//float flTurningSpeed = 1500.0f;
	FindHomingPosition( &targetPos );

	float flSimulateScale = 1.0f;
	if ( IsSimulatingOnAlternateTicks() )
		flSimulateScale *= 2;

	// find target direction
	Vector	vTargetDir;
	VectorSubtract( targetPos, GetAbsOrigin(), vTargetDir );
	float flDist = VectorNormalize( vTargetDir );

	// find current direction
	Vector	vDir	= GetAbsVelocity();
	//float	flSpeed	= VectorNormalize( vDir );
	
	// apply thrust in our desired direction
	Vector vNewVelocity = GetAbsVelocity();
	Vector vecThrust = vTargetDir * ASW_ROCKET_ACCELERATION * flSimulateScale;
	if (asw_rocket_debug.GetInt() == 2)
	{
		Msg("vecThrust = %s\n", VecToString(vecThrust));
	}
	vNewVelocity += vecThrust;

	// apply drag
	float fDrag = ASW_ROCKET_DRAG - (0.1f * GetLifeFraction());	// increase drag as lifetime goes on (to help stop rockets spinning around their target)
	if (flDist < 300.0f && flDist > 0)
		fDrag -= (1.0f - (flDist / 300.0f)) * 0.1f;	// reduce drag further as we get close
	vNewVelocity *= ASW_ROCKET_DRAG;

	// cap velocity to our min/max
	float speed = vNewVelocity.Length();
	if ((speed > ASW_ROCKET_MAX_SPEED || speed < ASW_ROCKET_MIN_SPEED)
		&& speed > 0)
	{
		vNewVelocity *= (ASW_ROCKET_MAX_SPEED / speed);
	}

	// face direction of movement
	QAngle	finalAngles;
	VectorAngles( vNewVelocity, finalAngles );
	SetAbsAngles( finalAngles );

	// set to the new calculated velocity
	SetAbsVelocity( vNewVelocity );

	// blow us up after our lifetime
	if (GetLifeFraction() >= 1.0f)
	{
		Explode();
	}
	else
	{
		// Think as soon as possible
		SetNextThink( gpGlobals->curtime );
	}
}

CASW_Rocket *CASW_Rocket::Create( float fDamage, const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pentOwner = NULL )
{
	CASW_Rocket *pMissile = (CASW_Rocket *) CBaseEntity::Create( "asw_rocket", vecOrigin, vecAngles, pentOwner );
	pMissile->SetOwnerEntity( pentOwner );
	pMissile->Spawn();
	pMissile->AddEffects( EF_NOSHADOW );
	//pMissile->SetGracePeriod( 0.5 );
	pMissile->SetDamage(fDamage);
	
	if (asw_rocket_debug.GetBool())
	{
		Msg("Rocket ang=%s\n", VecToString(vecAngles));
		pMissile->m_debugOverlays |= OVERLAY_TEXT_BIT;
	}
	
	Vector vecForward;
	AngleVectors( vecAngles, &vecForward );

	pMissile->SetAbsVelocity( vecForward * ASW_ROCKET_MIN_SPEED );	//  + Vector( 0,0, 128 )

	return pMissile;
}

float CASW_Rocket::GetLifeFraction()
{
	if (m_fDieTime <= m_fSpawnTime)
		return 0;
	return clamp<float>( (gpGlobals->curtime - m_fSpawnTime) / (m_fDieTime - m_fSpawnTime), 0, 1.0f);
}

void CASW_Rocket::DrawDebugGeometryOverlays()
{
	if (m_hHomingTarget.Get())
	{
		NDebugOverlay::Line(GetAbsOrigin(), m_hHomingTarget->WorldSpaceCenter(), 255, 0, 0, true, 0.1f);
	}
	Vector vecTarget;
	FindHomingPosition(&vecTarget);
	NDebugOverlay::Line(GetAbsOrigin(), vecTarget, 0, 255, 0, true, 0.1f);
	BaseClass::DrawDebugGeometryOverlays();
}