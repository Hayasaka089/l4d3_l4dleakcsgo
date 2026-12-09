#include "cbase.h"
#include "asw_alien.h"
#include "asw_ai_senses.h"
#include "asw_game_resource.h"
#include "asw_gamerules.h"
#include "asw_mission_manager.h"
#include "asw_marine_resource.h"
#include "asw_marine.h"
#include "asw_trace_filter_melee.h"
#include "asw_spawner.h"
#include "ai_waypoint.h"
#include "ai_moveprobe.h"
#include "asw_fx_shared.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "entityflame.h"
#include "asw_util_shared.h"
#include "asw_burning.h"
#include "asw_door.h"
#include "asw_gamestats.h"
#include "asw_pickup_money.h"
#include "asw_director.h"
// t
#include "te_effect_dispatch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_debug_alien_damage;
extern ConVar ai_show_hull_attacks;
extern ConVar ai_efficiency_override;
extern ConVar ai_frametime_limit;
extern ConVar ai_use_think_optimizations;
extern ConVar ai_use_efficiency;
extern ConVar showhitlocation;
extern ConVar asw_stun_grenade_time;
extern ConVar asw_drone_zig_zagging;
extern ConVar asw_draw_awake_ai;
// asw - how much extra damage to do to burning aliens
ConVar asw_fire_alien_damage_scale("asw_fire_alien_damage_scale", "3.0", FCVAR_CHEAT );
ConVar asw_alien_speed_scale_easy("asw_alien_speed_scale_easy", "0.5");
ConVar asw_alien_speed_scale_normal("asw_alien_speed_scale_normal", "0.7");
ConVar asw_alien_speed_scale_hard("asw_alien_speed_scale_hard", "0.9");
ConVar asw_alien_speed_scale_insane("asw_alien_speed_scale_insane", "1.1");
ConVar asw_alien_mining_laser_damage_scale("asw_alien_mining_laser_damage_scale", "0.25f");
ConVar asw_alien_hurt_speed("asw_alien_hurt_speed", "0.5", FCVAR_CHEAT, "Fraction of speed to use when the alien is hurt after being shot");
ConVar asw_drop_money("asw_drop_money", "1", FCVAR_CHEAT, "Do aliens drop money?");
ConVar asw_alien_money_chance("asw_alien_money_chance", "1.0", FCVAR_CHEAT, "Chance of base aliens dropping money");
extern ConVar asw_money;

LINK_ENTITY_TO_CLASS( asw_alien, CASW_Alien );

IMPLEMENT_SERVERCLASS_ST(CASW_Alien, DT_ASW_Alien)
	// test
	//SendPropExclude( "DT_ServerAnimationData" , "m_flCycle" ),
	SendPropBool(SENDINFO(m_bElectroStunned)),
	SendPropBool(SENDINFO(m_bOnFire)),
	SendPropBool(SENDINFO(m_bGibber)),
END_SEND_TABLE()

BEGIN_DATADESC( CASW_Alien )
	DEFINE_KEYFIELD( m_bVisibleWhenAsleep, FIELD_BOOLEAN, "visiblewhenasleep" ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"BreakWaitForScript", InputBreakWaitForScript ),
	DEFINE_FIELD(m_bIgnoreMarines, FIELD_BOOLEAN),
	DEFINE_FIELD(m_bFailedMoveTo, FIELD_BOOLEAN),
	DEFINE_FIELD(m_bElectroStunned, FIELD_BOOLEAN),
	
	//DEFINE_FIELD(m_bPerformingZigZag, FIELD_BOOLEAN),	// don't store this, let the zig zag be cleared each time	
	//DEFINE_FIELD(m_bRunAtChasingPathEnds, FIELD_BOOLEAN), // no need to store currently, it's always true form constructor
	DEFINE_FIELD(m_fNextPainSound, FIELD_FLOAT),
	DEFINE_FIELD(m_fHurtSlowMoveTime, FIELD_TIME),
	//								m_ActBusyBehavior (auto saved by AI)	
	DEFINE_FIELD( m_hSpawner, FIELD_EHANDLE ),
	DEFINE_FIELD( m_AlienOrders, FIELD_INTEGER ),
	DEFINE_FIELD( m_vecAlienOrderSpot, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_AlienOrderObject, FIELD_EHANDLE ),
	DEFINE_FIELD( m_fLastSleepCheckTime, FIELD_FLOAT ),
	DEFINE_FIELD( m_bOnFire, FIELD_BOOLEAN ),	
	DEFINE_FIELD( m_iNumASWOrderRetries, FIELD_INTEGER ),
END_DATADESC()

#define ASW_ALIEN_SLEEP_CHECK_INTERVAL 1.0f

CASW_Alien::CASW_Alien( void )
{
	m_bRunAtChasingPathEnds = true;	
	m_bPerformingZigZag = false;
	m_fNextPainSound = 0;
	m_fHurtSlowMoveTime = 0;
	m_hSpawner = NULL;
	m_AlienOrders = AOT_None;
	m_vecAlienOrderSpot = vec3_origin;
	m_AlienOrderObject = NULL;
	m_bIgnoreMarines = false;
	m_fLastSleepCheckTime = 0;
	m_bVisibleWhenAsleep = false;
	m_fLastMarineCanSeeTime = -100;
	m_bLastMarineCanSee = false;
	m_bGibber = false;
}

CASW_Alien::~CASW_Alien()
{
	
}

void CASW_Alien::Precache()
{
	BaseClass::Precache();

	PrecacheParticleSystem( "drone_death" );	// death
	PrecacheParticleSystem( "drone_shot" );		// shot
}

// Updates our memory about the enemies we Swarm Sensed
// todo: add various swarm sense conditions?
void CASW_Alien::OnSwarmSensed(int iDistance)
{
	AISightIter_t iter;
	CBaseEntity *pSenseEnt;

	pSenseEnt = GetASWSenses()->GetFirstSwarmSenseEntity( &iter );

	while( pSenseEnt )
	{
		if ( pSenseEnt->IsPlayer() )
		{
			// if we see a client, remember that (mostly for scripted AI)
			//SetCondition(COND_SEE_PLAYER);
		}

		Disposition_t relation = IRelationType( pSenseEnt );

		// the looker will want to consider this entity
		// don't check anything else about an entity that can't be seen, or an entity that you don't care about.
		if ( relation != D_NU )
		{
			if ( pSenseEnt == GetEnemy() )
			{
				// we know this ent is visible, so if it also happens to be our enemy, store that now.
				//SetCondition(COND_SEE_ENEMY);
			}

			// don't add the Enemy's relationship to the conditions. We only want to worry about conditions when
			// we see npcs other than the Enemy.
			switch ( relation )
			{
			case D_HT:
				{
					int priority = IRelationPriority( pSenseEnt );
					if (priority < 0)
					{
						//SetCondition(COND_SEE_DISLIKE);
					}
					else if (priority > 10)
					{
						//SetCondition(COND_SEE_NEMESIS);
					}
					else
					{
						//SetCondition(COND_SEE_HATE);
					}
					UpdateEnemyMemory(pSenseEnt,pSenseEnt->GetAbsOrigin());
					break;

				}
			case D_FR:
				UpdateEnemyMemory(pSenseEnt,pSenseEnt->GetAbsOrigin());
				//SetCondition(COND_SEE_FEAR);
				break;
			case D_LI:
			case D_NU:
				break;
			default:
				DevWarning( 2, "%s can't assess %s\n", GetClassname(), pSenseEnt->GetClassname() );
				break;
			}
		}

		pSenseEnt = GetASWSenses()->GetNextSwarmSenseEntity( &iter );
	}
}

// create our custom senses class
CAI_Senses* CASW_Alien::CreateSenses()
{
	CAI_Senses *pSenses = new CASW_AI_Senses;
	pSenses->SetOuter( this );
	return pSenses;
}

CASW_AI_Senses* CASW_Alien::GetASWSenses()
{
	return dynamic_cast<CASW_AI_Senses*>(GetSenses());
}

// wake the alien up when a marine gets nearby
void CASW_Alien::UpdateSleepState(bool bInPVS)
{
	if ( GetSleepState() > AISS_AWAKE )		// alien is asleep, check for marines getting near to wake us up
	{
		// wake up if we have a script to run
		if (m_hCine != NULL && GetSleepState() > AISS_AWAKE )
			Wake();

		bInPVS = MarineCanSee(384, 0.1f);
		if ( bInPVS )
			SetCondition( COND_IN_PVS );
		else
			ClearCondition( COND_IN_PVS );

		if ( GetSleepState() > AISS_AWAKE && GetSleepState() != AISS_WAITING_FOR_INPUT )
		{
			if (bInPVS)
			{
				if (asw_draw_awake_ai.GetBool())
					NDebugOverlay::EntityText(entindex(), 1, "WAKING", 60, 255,255,0,255);
				Wake();
			}
		}
	}
	else	// alien is awake, check for going back to ZZZ again :)
	{		
		bool bHasOrders = (m_AlienOrders != AOT_None);
					
		// Don't let an NPC sleep if they're running a script!
		if( !ShouldAlwaysThink() && !bHasOrders && !IsInAScript() && m_NPCState != NPC_STATE_SCRIPT )
		{			
			if( m_fLastSleepCheckTime < gpGlobals->curtime + ASW_ALIEN_SLEEP_CHECK_INTERVAL )
			{
				//if (!GetEnemy() && !MarineNearby(1024.0f) )
				if (!GetEnemy() && !MarineCanSee(384, 2.0f) )
				{
					SetSleepState( AISS_WAITING_FOR_PVS );

					if (asw_draw_awake_ai.GetBool())
						NDebugOverlay::EntityText(entindex(), 1, "SLEEPING", 600, 255,255,0,255);

					Sleep();
					if (m_bVisibleWhenAsleep)
						RemoveEffects( EF_NODRAW );
				}
				m_fLastSleepCheckTime = gpGlobals->curtime;
			}
		}
	}
}

void CASW_Alien::SetDistSwarmSense( float flDistSense )
{
	if (!GetASWSenses())
		return;
	GetASWSenses()->SetDistSwarmSense( flDistSense );
}

void CASW_Alien::NPCInit()
{
	BaseClass::NPCInit();

	// set default alien swarm sight/sense distances
	SetDistSwarmSense(576.0f);
	SetDistLook( 768.0f );		
	m_flDistTooFar = 1500.0f;	// seems this is used as an early out for checking attack conditions or not, also for LOS?

	// if flagged, alien can see twice as far
	if ( HasSpawnFlags( SF_NPC_LONG_RANGE ) )
	{		
		SetDistSwarmSense(1152.0f);
		SetDistLook( 1536.0f );
		m_flDistTooFar = 2000.0f;
	}

	CASW_GameStats.Event_AlienSpawned( this );
	
	m_LagCompensation.Init(this);
}

void CASW_Alien::NPCThink( void )
{
	BaseClass::NPCThink();

	// stop electro stunning if we're slowed
	if (m_bElectroStunned && m_fHurtSlowMoveTime < gpGlobals->curtime)
		m_bElectroStunned = false;

	if (gpGlobals->maxClients > 1)
		m_LagCompensation.StorePositionHistory();
}

bool CASW_Alien::MarineNearby(float radius, bool bCheck3D)
{
	// find the closest marine
	CASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;
	
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMarineResource = pGameResource->GetMarineResource(i);
		if (!pMarineResource)
			continue;

		CASW_Marine* pMarine = pMarineResource->GetMarineEntity();
		if (!pMarine)
			continue;
		
		Vector diff = pMarine->GetAbsOrigin() - GetAbsOrigin();
		float dist = bCheck3D ? diff.Length() : diff.Length2D();

		if (dist < radius)
		{
			return true;
		}
	}
	return false;
}

CBaseEntity *CASW_Alien::CheckTraceHullAttack( float flDist, const Vector &mins, const Vector &maxs, int iDamage, int iDmgType, float forceScale, bool bDamageAnyNPC )
{
	// If only a length is given assume we want to trace in our facing direction
	Vector forward;
	AngleVectors( GetAbsAngles(), &forward );
	Vector vStart = GetAbsOrigin();

	// The ideal place to start the trace is in the center of the attacker's bounding box.
	// however, we need to make sure there's enough clearance. Some of the smaller monsters aren't 
	// as big as the hull we try to trace with. (SJB)
	float flVerticalOffset = WorldAlignSize().z * 0.5;

	if( flVerticalOffset < maxs.z )
	{
		// There isn't enough room to trace this hull, it's going to drag the ground.
		// so make the vertical offset just enough to clear the ground.
		flVerticalOffset = maxs.z + 1.0;
	}

	vStart.z += flVerticalOffset;
	Vector vEnd = vStart + (forward * flDist );
	return CheckTraceHullAttack( vStart, vEnd, mins, maxs, iDamage, iDmgType, forceScale, bDamageAnyNPC );
}

// alien has been hit by a melee attack
void CASW_Alien::MeleeBleed(CTakeDamageInfo* info)
{
	if ( info->GetDamage() >= 1.0 && !(info->GetDamageType() & DMG_SHOCK )
		&& !(info->GetDamageType() & DMG_BURN ))
	{
		Vector vecDir = -info->GetDamageForce();
		vecDir.NormalizeInPlace();
		UTIL_ASW_DroneBleed( info->GetDamagePosition() + m_LagCompensation.GetLagCompensationOffset(), vecDir, 4 );
	}
}

void CASW_Alien::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	m_fNoDamageDecal = false;
	if ( m_takedamage == DAMAGE_NO )
		return;

	CTakeDamageInfo subInfo = info;

	SetLastHitGroup( ptr->hitgroup );
	m_nForceBone = ptr->physicsbone;		// save this bone for physics forces

	Assert( m_nForceBone > -255 && m_nForceBone < 256 );

	bool bDebug = showhitlocation.GetBool();

	switch ( ptr->hitgroup )
	{
	case HITGROUP_GENERIC:
		if( bDebug ) DevMsg("Hit Location: Generic\n");
		break;

	// hit gear, react but don't bleed
	case HITGROUP_GEAR:
		subInfo.SetDamage( 0.01 );
		ptr->hitgroup = HITGROUP_GENERIC;
		if( bDebug ) DevMsg("Hit Location: Gear\n");
		break;

	case HITGROUP_HEAD:
		subInfo.ScaleDamage( GetHitgroupDamageMultiplier(ptr->hitgroup, info) );
		if( bDebug ) DevMsg("Hit Location: Head\n");
		break;

	case HITGROUP_CHEST:
		subInfo.ScaleDamage( GetHitgroupDamageMultiplier(ptr->hitgroup, info) );
		if( bDebug ) DevMsg("Hit Location: Chest\n");
		break;

	case HITGROUP_STOMACH:
		subInfo.ScaleDamage( GetHitgroupDamageMultiplier(ptr->hitgroup, info) );
		if( bDebug ) DevMsg("Hit Location: Stomach\n");
		break;

	case HITGROUP_LEFTARM:
	case HITGROUP_RIGHTARM:
		subInfo.ScaleDamage( GetHitgroupDamageMultiplier(ptr->hitgroup, info) );
		if( bDebug ) DevMsg("Hit Location: Left/Right Arm\n");
		break
			;
	case HITGROUP_LEFTLEG:
	case HITGROUP_RIGHTLEG:
		subInfo.ScaleDamage( GetHitgroupDamageMultiplier(ptr->hitgroup, info) );
		if( bDebug ) DevMsg("Hit Location: Left/Right Leg\n");
		break;

	default:
		if( bDebug ) DevMsg("Hit Location: UNKNOWN\n");
		break;
	}

	if ( subInfo.GetDamage() >= 1.0 && !(subInfo.GetDamageType() & DMG_SHOCK )
		 && !(subInfo.GetDamageType() & DMG_BURN ))
	{
		
		//UTIL_ASW_BloodDrips( ptr->endpos, vecDir, BloodColor(), 4 );
		UTIL_ASW_DroneBleed( ptr->endpos + m_LagCompensation.GetLagCompensationOffset(), vecDir, 4 );
			
		ASWTraceBleed( subInfo.GetDamage(), vecDir, ptr, subInfo.GetDamageType() );

		if ( ptr->hitgroup == HITGROUP_HEAD && m_iHealth - subInfo.GetDamage() > 0 )
		{
			m_fNoDamageDecal = true;
		}		
	}

	// mining laser does reduced damage
	if ( info.GetDamageType() & DMG_ENERGYBEAM )
	{
		subInfo.ScaleDamage( asw_alien_mining_laser_damage_scale.GetFloat() );
	}

	// Airboat gun will impart major force if it's about to kill him....
	if ( info.GetDamageType() & DMG_AIRBOAT )
	{
		if ( subInfo.GetDamage() >= GetHealth() )
		{
			float flMagnitude = subInfo.GetDamageForce().Length();
			if ( (flMagnitude != 0.0f) && (flMagnitude < 400.0f * 65.0f) )
			{
				subInfo.ScaleDamageForce( 400.0f * 65.0f / flMagnitude );
			}
		}
	}

	if( info.GetInflictor() )
	{
		subInfo.SetInflictor( info.GetInflictor() );
	}
	else
	{
		subInfo.SetInflictor( info.GetAttacker() );
	}

	AddMultiDamage( subInfo, this );
}

//------------------------------------------------------------------------------
// Purpose :	start and end trace position, amount 
//				of damage to do, and damage type. Returns a pointer to
//				the damaged entity in case the NPC wishes to do
//				other stuff to the victim (punchangle, etc)
//
//				Used for many contact-range melee attacks. Bites, claws, etc.
// Input   :
// Output  :
//------------------------------------------------------------------------------
// asw note: same as CBaseCombatCharacter version, but we use our custom melee trace filter so the victim can bleed
CBaseEntity *CASW_Alien::CheckTraceHullAttack( const Vector &vStart, const Vector &vEnd, const Vector &mins, const Vector &maxs, int iDamage, int iDmgType, float flForceScale, bool bDamageAnyNPC )
{
	// Handy debuging tool to visualize HullAttack trace
	if ( ai_show_hull_attacks.GetBool() )
	{
		float length	 = (vEnd - vStart ).Length();
		Vector direction = (vEnd - vStart );
		VectorNormalize( direction );
		Vector hullMaxs = maxs;
		hullMaxs.x = length + hullMaxs.x;
		NDebugOverlay::BoxDirection(vStart, mins, hullMaxs, direction, 100,255,255,20,1.0);
		NDebugOverlay::BoxDirection(vStart, mins, maxs, direction, 255,0,0,20,1.0);
	}

	CTakeDamageInfo	dmgInfo( this, this, iDamage, DMG_SLASH );
	
	CASW_Trace_Filter_Melee traceFilter( this, COLLISION_GROUP_NONE, &dmgInfo, flForceScale, bDamageAnyNPC );

	Ray_t ray;
	ray.Init( vStart, vEnd, mins, maxs );

	trace_t tr;
	enginetrace->TraceRay( ray, MASK_SHOT_HULL, &traceFilter, &tr );

	CBaseEntity *pEntity = traceFilter.m_pHit;
	
	if ( pEntity == NULL )
	{
		// See if perhaps I'm trying to claw/bash someone who is standing on my head.
		Vector vecTopCenter;
		Vector vecEnd;
		Vector vecMins, vecMaxs;

		// Do a tracehull from the top center of my bounding box.
		vecTopCenter = GetAbsOrigin();
		CollisionProp()->WorldSpaceAABB( &vecMins, &vecMaxs );
		vecTopCenter.z = vecMaxs.z + 1.0f;
		vecEnd = vecTopCenter;
		vecEnd.z += 2.0f;
		
		ray.Init( vecTopCenter, vEnd, mins, maxs );
		enginetrace->TraceRay( ray, MASK_SHOT_HULL, &traceFilter, &tr );

		pEntity = traceFilter.m_pHit;
	}

	return pEntity;
}

// disable pouncing for the moment
int CASW_Alien::MeleeAttack2Conditions( float flDot, float flDist )
{
	return 0;
}

// give our aliens 360 degree vision
bool CASW_Alien::FInViewCone( const Vector &vecSpot )
{
	return true;
}

// always gib
bool CASW_Alien::ShouldGib( const CTakeDamageInfo &info )
{
	return true;
}

// player (and player controlled marines) always avoid drones
bool CASW_Alien::ShouldPlayerAvoid( void )
{
	return true;
}

// catching on fire
int CASW_Alien::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	int result = 0;	

	// scale burning damage up
	//if (dynamic_cast<CEntityFlame*>(info.GetAttacker()))
	if (dynamic_cast<CASW_Burning*>(info.GetInflictor()))
	{
		CTakeDamageInfo newDamage = info;		
		newDamage.ScaleDamage(asw_fire_alien_damage_scale.GetFloat());
		if (asw_debug_alien_damage.GetBool())
		{
			Msg("%d %s hurt by %f dmg (scaled up by asw_fire_alien_damage_scale)\n", entindex(), GetClassname(), newDamage.GetDamage());
		}
		result = BaseClass::OnTakeDamage_Alive(newDamage);
	}
	else
	{
		if (asw_debug_alien_damage.GetBool())
		{
			Msg("%d %s hurt by %f dmg\n", entindex(), GetClassname(), info.GetDamage());
		}
		result = BaseClass::OnTakeDamage_Alive(info);
	}

	// if we take fire damage, catch on fire
	if (result > 0 &&
		( (info.GetDamageType() & DMG_BURN) )
		)
		ASW_Ignite(30.0f, 0, info.GetAttacker());

	// make the alien move slower for 0.5 seconds
	if (info.GetDamageType() & DMG_SHOCK)
	{
		ElectroStun( asw_stun_grenade_time.GetFloat() );		

		m_fNoDamageDecal = true;
	}
	else
	{
		if (m_fHurtSlowMoveTime < gpGlobals->curtime + 0.5f)
			m_fHurtSlowMoveTime = gpGlobals->curtime + 0.5f;
	}

	CASW_Marine* pMarine = dynamic_cast<CASW_Marine*>(info.GetAttacker());
	if (pMarine)
		pMarine->HurtAlien(this, info);

	return result;
}

// ===================
// schedule/task stuff
// ====================

void CASW_Alien::StartTask( const Task_t *pTask )
{
	//int task = pTask->iTask;
	switch ( pTask->iTask )
	{
	case TASK_ASW_ORDER_RETRY_WAIT:	
		//Msg("TASK_ASW_ORDER_RETRY_WAIT %d tries. doorblocked=%d\n", m_iNumASWOrderRetries, m_bBlockedByOpeningDoor);		
		m_iNumASWOrderRetries++;
		if (m_iNumASWOrderRetries > 5)
		{
			TaskFail("Failed to find route to order target\n");			
		}
		else
		{			
			SetWait(min(float(m_iNumASWOrderRetries) / 2.0f, 12.0f));	// wait a bit longer in between each try
		}		
		break;
	case TASK_ASW_REPORT_BLOCKING_ENT:
		Msg("Last blocking ent was %d:%s\n",
			GetNavigator()->GetBlockingEntity(),
			GetNavigator()->GetBlockingEntity() ? GetNavigator()->GetBlockingEntity()->GetClassname() : "Unknown");
		TaskComplete();
		break;
	case TASK_ASW_ALIEN_ZIGZAG:
		m_bPerformingZigZag = false;
		break;
	// override the default TASK_GET_PATH_TO_ENEMY to make our alien run at the end of the path
	case TASK_GET_PATH_TO_ENEMY:
		{
			if (IsUnreachable(GetEnemy()))
			{
				TaskFail(FAIL_NO_ROUTE);
				return;
			}

			CBaseEntity *pEnemy = GetEnemy();

			if ( pEnemy == NULL )
			{
				TaskFail(FAIL_NO_ENEMY);
				return;
			}
						
			if ( GetNavigator()->SetGoal( GOALTYPE_ENEMY ) )
			{
				if (m_bRunAtChasingPathEnds)
				{
					//Msg("Setting arrival speed to %f\n", GetIdealSpeed());
					//GetNavigator()->SetArrivalSpeed(GetIdealSpeed()); // asw test
					GetNavigator()->SetArrivalSpeed(300.0f); // asw test
				}
				TaskComplete();
			}
			else
			{
				// no way to get there =( 
				DevWarning( 2, "GetPathToEnemy failed!!\n" );
				RememberUnreachable(GetEnemy());
				TaskFail(FAIL_NO_ROUTE);
			}
			return;
		}
	case TASK_GET_PATH_TO_ENEMY_LKP:
		{
			CBaseEntity *pEnemy = GetEnemy();
			if (!pEnemy || IsUnreachable(pEnemy))
			{
				TaskFail(FAIL_NO_ROUTE);
				return;
			}
			AI_NavGoal_t goal( GetEnemyLKP() );

			TranslateNavGoal( pEnemy, goal.dest );

			if ( GetNavigator()->SetGoal( goal, AIN_CLEAR_TARGET ) )
			{
				if (m_bRunAtChasingPathEnds)
				{
					//Msg("Setting arrival speed to %f\n", GetIdealSpeed());
					//GetNavigator()->SetArrivalSpeed(GetIdealSpeed()); // asw test
					GetNavigator()->SetArrivalSpeed(300.0f); // asw test
				}
				TaskComplete();
			}
			else
			{
				// no way to get there =(
				DevWarning( 2, "GetPathToEnemyLKP failed!!\n" );
				RememberUnreachable(GetEnemy());
				TaskFail(FAIL_NO_ROUTE);
			}
			break;
		}
	case TASK_ASW_SPREAD_THEN_HIBERNATE:
		{
			// This task really uses 2 parameters, so we have to extract
			// them from a single integer. To send both parameters, the
			// formula is MIN_DIST * 10000 + MAX_DIST
			{
				int iMinDist, iMaxDist;

				iMinDist = 90;
				iMaxDist = 200;

				// try to find a simple vector goal
				if ( GetNavigator()->SetWanderGoal( iMinDist, iMaxDist ) )
					TaskComplete();
				else
				{
					// if we couldn't go for a full path
					if ( GetNavigator()->SetRandomGoal( 150.0f ) )
						TaskComplete();
					else
						TaskFail(FAIL_NO_REACHABLE_NODE);
				}
			}
		}
		break;
	case TASK_ASW_BUILD_PATH_TO_ORDER:
		{
			CBaseEntity *pGoalEnt = m_AlienOrderObject;	
			m_bFailedMoveTo = false;
			if (pGoalEnt)
			{
				// if our target is a path corner, do normal AI following of that route
				bool bIsFlying = (GetMoveType() == MOVETYPE_FLY) || (GetMoveType() == MOVETYPE_FLYGRAVITY);
				if (pGoalEnt->ClassMatches("path_corner"))
				{
					SetGoalEnt(pGoalEnt);
					
					AI_NavGoal_t goal( GOALTYPE_PATHCORNER, pGoalEnt->GetAbsOrigin(),
					   bIsFlying ? ACT_FLY : ACT_WALK,
					   AIN_DEF_TOLERANCE, AIN_YAW_TO_DEST);

					SetState( NPC_STATE_IDLE );
					if ( !GetNavigator()->SetGoal( goal ) )
					{
						DevWarning( 2, "Can't Create Route!\n" );
						m_bFailedMoveTo = true;
					}				
					else
					{
						TaskComplete();
					}
				}
				else
				{
					// HACKHACK: Call through TranslateNavGoal to fixup this goal position
					// UNDONE: Remove this and have NPCs that need this functionality fix up paths in the 
					// movement system instead of when they are specified.
					AI_NavGoal_t goal(pGoalEnt->GetAbsOrigin(), bIsFlying ? ACT_FLY : ACT_WALK, AIN_DEF_TOLERANCE, AIN_YAW_TO_DEST);
					TranslateNavGoal( pGoalEnt, goal.dest );
					
					if (!GetNavigator()->SetGoal( goal ))
					{
						DevWarning( 2, "Can't Create Route!\n" );
						m_bFailedMoveTo = true;
					}	
					else
					{
						TaskComplete();
					}
				}
			}
			if (!pGoalEnt || m_bFailedMoveTo)
			{
				//m_AlienOrders = AOT_SpreadThenHibernate;	// make sure our orders are set correctly for this action (may be incorrect if a MoveTo order fails)
				if (pTask->flTaskData <= 0)		// check the taskdata to see if we should do a short spread movement when failing to build a path
				{
					// random nearby position
					if ( GetNavigator()->SetWanderGoal( 90, 200 ) )
					{
						TaskComplete();
					}
					else
					{
						// if we couldn't go for a full path
						if ( GetNavigator()->SetRandomGoal( 150.0f ) )
						{
							TaskComplete();
						}
						TaskFail(FAIL_NO_ROUTE);
					}
				}
				else
				{
					TaskFail(FAIL_NO_ROUTE);
				}
			}
		}
		break;
	default:
		{
			BaseClass::StartTask(pTask);
			break;
		}
	}
}

void CASW_Alien::RunTask(const Task_t *pTask)
{
	switch (pTask->iTask)
	{
	case TASK_ASW_ORDER_RETRY_WAIT:
		{
			if ( IsWaitFinished() )
			{
				TaskComplete();
			}
			break;
		}
	case TASK_ASW_ALIEN_ZIGZAG:
		{

			if (GetNavigator()->GetGoalType() == GOALTYPE_NONE)
			{
				m_bPerformingZigZag = false;
				TaskComplete();
				GetNavigator()->StopMoving();		// Stop moving
			}
			else if (!GetNavigator()->IsGoalActive())
			{
				SetIdealActivity( GetStoppedActivity() );
			}
			else if (ValidateNavGoal())
			{
				SetIdealActivity( GetNavigator()->GetMovementActivity() );

				// if we've just spotted our enemy, recompute our path, to try and get a single local path to add a zigzag to
				/*
				if (HasCondition( COND_SEE_ENEMY ) && !m_bLastSeeEnemy)
				{
					if ( !GetNavigator()->RefindPathToGoal( false ) )
					{	
						TaskFail( FAIL_NO_ROUTE );
						return;
					}
				}
				m_bLastSeeEnemy = HasCondition( COND_SEE_ENEMY );

				if (GetNavigator()->CurWaypointIsGoal())
				{
					m_bPerformingZigZag = false;
					AddZigZagToPath();
				}*/
			}
			break;
		}
	default:
		{
			BaseClass::RunTask( pTask );
		}
	}
}


#define ZIG_ZAG_SIZE 1500	// was 3600

// don't change our chase goal while we're on a zigzag detour
bool CASW_Alien::ShouldUpdateEnemyPos()
{
	if (GetTask() && GetTask()->iTask == TASK_ASW_ALIEN_ZIGZAG
		//&& (GetNavigator()->GetCurWaypointFlags() & bits_WP_TO_DETOUR) )
		&& m_bPerformingZigZag)
		return false;

	// don't repath if we're heading to a point that shouldn't be simplified
	if (asw_drone_zig_zagging.GetBool() && GetNavigator()->GetCurWaypointFlags() & bits_WP_DONT_SIMPLIFY)
	{
		return false;
	}

	//Msg("updating enemy pos %f\n", gpGlobals->curtime);
	return true;
}



float CASW_Alien::GetGoalRepathTolerance( CBaseEntity *pGoalEnt, GoalType_t type, const Vector &curGoal, const Vector &curTargetPos )
{
	if (!ShouldUpdateEnemyPos())
		return 10000.0f;	// allow huge tolerance to prevent repath

	

	//return BaseClass::GetGoalRepathTolerance(pGoalEnt, type, curGoal, curTargetPos);
	float distToGoal = ( GetAbsOrigin() - curTargetPos ).Length() - GetNavigator()->GetArrivalDistance();
	float distMoved1Sec = GetSmoothedVelocity().Length();
	float result = 120;  // FIXME: why 120?

	if (distToGoal <= 100)
		return GetMotor()->MinStoppingDist(0.0f);
	
	if (distMoved1Sec > 0.0)
	{
		float t = distToGoal / distMoved1Sec;

		result = clamp( 120 * t, 0, 120 );
		// Msg("t %.2f : d %.0f  (%.0f)\n", t, result, distMoved1Sec );
	}
		
	if ( !pGoalEnt->IsPlayer() )
		result *= 1.20;
		
	return result;
}

void CASW_Alien::AddZigZagToPath(void) 
{
	// If already on a detour don't add a zigzag
	if (GetNavigator()->GetCurWaypointFlags() & bits_WP_TO_DETOUR)
	{
		return;
	}
	
	// If enemy isn't facing me or occluded, don't add a zigzag
	//if (HasCondition(COND_ENEMY_OCCLUDED) || !HasCondition ( COND_ENEMY_FACING_ME ))
	//{
		//return;
	//}

	Vector waypointPos = GetNavigator()->GetCurWaypointPos();
	Vector waypointDir = (waypointPos - GetAbsOrigin());

	// If the distance to the next node is greater than ZIG_ZAG_SIZE
	// then add a random zig/zag to the path
	if (waypointDir.LengthSqr() > ZIG_ZAG_SIZE)
	{
		// Pick a random distance for the zigzag (less that sqrt(ZIG_ZAG_SIZE)		
		float fZigZigDistance = random->RandomFloat( 100, 200 ); //30, 60 );
		int iZigZagSide = random->RandomInt(0,1);
		
		
		Msg("adding a zig zag of %f units\n", fZigZigDistance);		

		// Get me a vector orthogonal to the direction of motion
		VectorNormalize( waypointDir );
		Vector vDirUp(0,0,1);
		Vector vDir;
		CrossProduct( waypointDir, vDirUp, vDir);

		// Pick a random direction (left/right) for the zigzag
		if (iZigZagSide)
		{
			vDir = -1 * vDir;
		}

		// Get zigzag position in direction of target waypoint
		Vector zigZagPos = GetAbsOrigin() + waypointDir * 200;

		// Now offset 
		zigZagPos = zigZagPos + (vDir * fZigZigDistance);

		// Now make sure that we can still get to the zigzag position and the waypoint
		AIMoveTrace_t moveTrace1, moveTrace2;
		GetMoveProbe()->MoveLimit( NAV_GROUND, GetAbsOrigin(), zigZagPos, MASK_NPCSOLID, NULL, &moveTrace1);
		GetMoveProbe()->MoveLimit( NAV_GROUND, zigZagPos, waypointPos, MASK_NPCSOLID, NULL, &moveTrace2);
		if ( !IsMoveBlocked( moveTrace1 ) && !IsMoveBlocked( moveTrace2 ) )
		{
			m_bPerformingZigZag = true;
			GetNavigator()->PrependWaypoint( zigZagPos, NAV_GROUND, bits_WP_TO_DETOUR );
		}
	}
}

int CASW_Alien::TranslateSchedule( int scheduleType )
{
	if (scheduleType == SCHED_CHASE_ENEMY)
		return SCHED_ASW_ALIEN_CHASE_ENEMY;

	int i = BaseClass::TranslateSchedule(scheduleType);

	if (i == SCHED_MELEE_ATTACK1)
		return SCHED_ASW_ALIEN_MELEE_ATTACK1;

	return i;
}



AI_BEGIN_CUSTOM_NPC( asw_alien, CASW_Alien )

	DECLARE_TASK(TASK_ASW_ALIEN_ZIGZAG)
	DECLARE_TASK(TASK_ASW_SPREAD_THEN_HIBERNATE)
	DECLARE_TASK(TASK_ASW_BUILD_PATH_TO_ORDER)
	DECLARE_TASK(TASK_ASW_ORDER_RETRY_WAIT)
	DECLARE_TASK(TASK_ASW_REPORT_BLOCKING_ENT)

	//=========================================================
	// > SCHED_ASW_ALIEN_CHASE_ENEMY
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_ASW_ALIEN_CHASE_ENEMY,

		"	Tasks"
		"		TASK_SET_FAIL_SCHEDULE			SCHEDULE:SCHED_CHASE_ENEMY_FAILED"
		//"		TASK_SET_TOLERANCE_DISTANCE		24"
		"		TASK_GET_PATH_TO_ENEMY			300"
		"		TASK_RUN_PATH					0"
		//"		TASK_ASW_ALIEN_ZIGZAG			0"
		"		TASK_WAIT_FOR_MOVEMENT			0"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_ENEMY_DEAD"
		"		COND_CAN_RANGE_ATTACK1"
		"		COND_CAN_MELEE_ATTACK1"
		"		COND_CAN_RANGE_ATTACK2"
		"		COND_CAN_MELEE_ATTACK2"
		"		COND_TOO_CLOSE_TO_ATTACK"
		"		COND_TASK_FAILED"
		"		COND_HEAR_DANGER"
	)

	// Same as base melee attack1, minus the TASK_STOP_MOVING
	DEFINE_SCHEDULE
	(
		SCHED_ASW_ALIEN_MELEE_ATTACK1,

		"	Tasks"

		"		TASK_FACE_ENEMY			0"
		"		TASK_ANNOUNCE_ATTACK	1"	// 1 = primary attack
		"		TASK_MELEE_ATTACK1		0"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_ENEMY_DEAD"
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
		"		COND_ENEMY_OCCLUDED"
	);

	DEFINE_SCHEDULE
	(
		SCHED_ASW_SPREAD_THEN_HIBERNATE,

		"	Tasks"
		"		TASK_STOP_MOVING				0"
		"		TASK_ASW_SPREAD_THEN_HIBERNATE	0"
		"		TASK_WALK_PATH					0"
		"		TASK_WAIT_FOR_MOVEMENT			0"
		"		TASK_STOP_MOVING				0"
		"		TASK_SET_SCHEDULE				SCHEDULE:SCHED_IDLE_STAND"
		"	"
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_SEE_ENEMY"
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
	)

	DEFINE_SCHEDULE
	(
		SCHED_ASW_ORDER_MOVE,

		"	Tasks"
		"		TASK_SET_FAIL_SCHEDULE			SCHEDULE:SCHED_ASW_RETRY_ORDERS"
		"		TASK_ASW_BUILD_PATH_TO_ORDER	0"
		"		TASK_WALK_PATH			9999"
		"		TASK_WAIT_FOR_MOVEMENT	0"		// 0 is spread if fail to build path
		"		TASK_WAIT_PVS			0"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_SEE_ENEMY"	// in deference to scripted schedule where the enemy was slammed, thus no COND_NEW_ENEMY
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
		"		COND_SMELL"
		"		COND_PROVOKED"
		"		COND_HEAR_COMBAT"
		"		COND_HEAR_BULLET_IMPACT"
	)

	DEFINE_SCHEDULE
	(
		SCHED_ASW_RETRY_ORDERS,

		"	Tasks"
		//"		TASK_ASW_REPORT_BLOCKING_ENT	0"
		"		TASK_SET_FAIL_SCHEDULE			SCHEDULE:SCHED_ASW_SPREAD_THEN_HIBERNATE"
		"		TASK_ASW_ORDER_RETRY_WAIT		1"	// this will fail the schedule if we've retried too many times
		"		TASK_SET_FAIL_SCHEDULE			SCHEDULE:SCHED_ASW_RETRY_ORDERS"
		"		TASK_ASW_BUILD_PATH_TO_ORDER	1"		// 1 is no spread if fail to build path
		"		TASK_WALK_PATH			9999"
		"		TASK_WAIT_FOR_MOVEMENT	0"		// 0 is spread if fail to build path
		"		TASK_WAIT_PVS			0"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_SEE_ENEMY"	// in deference to scripted schedule where the enemy was slammed, thus no COND_NEW_ENEMY
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
		"		COND_SMELL"
		"		COND_PROVOKED"
		"		COND_HEAR_COMBAT"
		"		COND_HEAR_BULLET_IMPACT"
	)

AI_END_CUSTOM_NPC()



// Behaviour stuff to support act busy
bool CASW_Alien::CreateBehaviors()
{
	AddBehavior( &m_ActBusyBehavior );
	
	return BaseClass::CreateBehaviors();
}

int CASW_Alien::SelectAlienOrdersSchedule()
{
	int schedule = 0;
	// check if we have any alien orders to follow
	switch (m_AlienOrders)
	{
	case AOT_MoveToIgnoringMarines:
		{
			IgnoreMarines(true);
			schedule = SCHED_ASW_ORDER_MOVE;			
		}
		break;
	case AOT_SpreadThenHibernate:
	case AOT_MoveTo:
		{
			IgnoreMarines(false);
			schedule = SCHED_ASW_ORDER_MOVE;			
		}
		break;
	case AOT_MoveToNearestMarine:
		{
			float marine_distance;
			// refresh our order target, in case the one passed in by the orders is no longer the nearest
			m_AlienOrderObject = UTIL_ASW_NearestMarine( GetAbsOrigin(), marine_distance );
			IgnoreMarines(false);
			schedule = SCHED_ASW_ORDER_MOVE;			
		}
		break;
	case AOT_None:
	default:
		{
			// nothing
		}
	}
	return schedule;
}

int CASW_Alien::SelectSchedule( void )
{
	// see if our alien orders want to schedule something
	int order_schedule = SelectAlienOrdersSchedule();
	if (order_schedule > 0)
	{
		//Msg("SelectSchedule picked alien orders\n");
		return order_schedule;
	}

	if ( !BehaviorSelectSchedule() )
	{
	}

	return BaseClass::SelectSchedule();
}

void CASW_Alien::Event_Killed( const CTakeDamageInfo &info )
{
	if (asw_debug_alien_damage.GetBool())
		Msg("%f alien killed\n", gpGlobals->curtime);
	if (ASWGameRules())
	{
		ASWGameRules()->AlienKilled(this, info);
	}

	CASW_GameStats.Event_AlienKilled( this, info );

	if ( ASWDirector() )
		ASWDirector()->Event_AlienKilled( this, info );

	if (m_hSpawner.Get())
		m_hSpawner->AlienKilled(this);

	//bool bRagdollCreated = Dissolve( NULL, gpGlobals->curtime, false, ENTITY_DISSOLVE_ELECTRICAL );

	BaseClass::Event_Killed(info);

	if (!ShouldGib(info))
	{
		SetCollisionGroup(ASW_COLLISION_GROUP_PASSABLE);	// don't block marines by dead bodies
	}
	
	DropMoney( info );
}

void CASW_Alien::SetSpawner(CASW_Spawner* spawner)
{
	m_hSpawner = spawner;
}

void CASW_Alien::InputBreakWaitForScript(inputdata_t &inputdata)
{
	if (IsCurSchedule( SCHED_WAIT_FOR_SCRIPT ))
	{
		SetSchedule(SCHED_IDLE_STAND);
	}
}

// set orders for our alien
//   select schedule should activate the appropriate orders
void CASW_Alien::SetAlienOrders(AlienOrder_t Orders, Vector vecOrderSpot, CBaseEntity* pOrderObject)
{
	m_AlienOrders = Orders;
	m_vecAlienOrderSpot = vecOrderSpot;	// unused currently
	m_AlienOrderObject = pOrderObject;

	if (Orders == AOT_None)
	{
		ClearAlienOrders();
		return;
	}

	ForceDecisionThink();	// todo: stagger the decision time if at start of mission?

	//Msg("Drone recieved orders\n");
}

AlienOrder_t CASW_Alien::GetAlienOrders()
{
	return m_AlienOrders;
}

void CASW_Alien::ClearAlienOrders()
{
	//Msg("Drone orders cleared\n");
	m_AlienOrders = AOT_None;
	m_vecAlienOrderSpot = vec3_origin;
	m_AlienOrderObject = NULL;
	m_bIgnoreMarines = false;
	m_bFailedMoveTo = false;
}

void CASW_Alien::GatherConditions()
{
	BaseClass::GatherConditions();

	if (m_bIgnoreMarines)	// todo: 'proper' way to ignore conditions?  (using SetIgnoreConditions on receiving orders doesn't work)
	{
		ClearCondition(COND_CAN_MELEE_ATTACK1);
		ClearCondition(COND_CAN_MELEE_ATTACK2);
		ClearCondition(COND_CAN_RANGE_ATTACK1);
		ClearCondition(COND_CAN_RANGE_ATTACK2);
		ClearCondition(COND_ENEMY_DEAD);
		ClearCondition(COND_HEAR_BULLET_IMPACT);
		ClearCondition(COND_HEAR_COMBAT);
		ClearCondition(COND_HEAR_DANGER);
		ClearCondition(COND_HEAR_PHYSICS_DANGER);
		ClearCondition(COND_NEW_ENEMY);
		ClearCondition(COND_PROVOKED);
		ClearCondition(COND_SEE_ENEMY);
		ClearCondition(COND_SEE_FEAR);
		ClearCondition(COND_SMELL);
		ClearCondition(COND_HEAVY_DAMAGE);
		ClearCondition(COND_LIGHT_DAMAGE);
		ClearCondition(COND_RECEIVED_ORDERS);
	}

	if (HasCondition(COND_NEW_ENEMY)
		&& m_AlienOrders != AOT_MoveToIgnoringMarines)	// if we're not ignoring marines, finish our orders once we spot an enemy
	{
		ClearAlienOrders();
	}
}

// if we arrive at our destination, clear our orders
void CASW_Alien::OnMovementComplete()
{
	if ( ShouldClearOrdersOnMovementComplete() )
	{
		ClearAlienOrders();
	}

	BaseClass::OnMovementComplete();
}

bool CASW_Alien::ShouldClearOrdersOnMovementComplete()
{
	if (m_AlienOrders != AOT_None)
	{
		if (m_AlienOrders == AOT_SpreadThenHibernate && m_bFailedMoveTo)
		{
			// should try to repath?
			// or go to a schedule where we wait X seconds, then try to repath?
		}
		// check if we finished trying to chase a marine, but don't have an enemy yet
		//		this means the marine probably moved somewhere else and we need to chase after him again
		if (m_AlienOrders == AOT_MoveToNearestMarine && !GetEnemy())
		{
			float marine_distance;
			CBaseEntity *pMarine = UTIL_ASW_NearestMarine(GetAbsOrigin(), marine_distance);
			if (pMarine)
			{
				// don't clear orders, this'll make the alien's selectschedule do the marine chase again
				return false;
			}
		}
	}

	return true;
};

void CASW_Alien::IgnoreMarines(bool bIgnoreMarines)
{
	static int g_GeneralConditions[] = 
	{
		COND_CAN_MELEE_ATTACK1,
		COND_CAN_MELEE_ATTACK2,
		COND_CAN_RANGE_ATTACK1,
		COND_CAN_RANGE_ATTACK2,
		COND_ENEMY_DEAD,
		COND_HEAR_BULLET_IMPACT,
		COND_HEAR_COMBAT,
		COND_HEAR_DANGER,
		COND_HEAR_PHYSICS_DANGER,
		COND_NEW_ENEMY,
		COND_PROVOKED,
		COND_SEE_ENEMY,
		COND_SEE_FEAR,
		COND_SMELL,
	};

	static int g_DamageConditions[] = 
	{
		COND_HEAVY_DAMAGE,
		COND_LIGHT_DAMAGE,
		COND_RECEIVED_ORDERS,
	};

	ClearIgnoreConditions( g_GeneralConditions, ARRAYSIZE(g_GeneralConditions) );
	ClearIgnoreConditions( g_DamageConditions, ARRAYSIZE(g_DamageConditions) );

	if (bIgnoreMarines)
	{
		SetIgnoreConditions( g_GeneralConditions, ARRAYSIZE(g_GeneralConditions) );
		SetIgnoreConditions( g_DamageConditions, ARRAYSIZE(g_DamageConditions) );	
		m_bIgnoreMarines = true;
	}
}

// we're blocking a fellow alien from spawning, let's move a short distance
void CASW_Alien::MoveAside()
{
	if (!GetEnemy() && !IsMoving())
	{
		// random nearby position
		if ( !GetNavigator()->SetWanderGoal( 90, 200 ) )
		{
			if ( !GetNavigator()->SetRandomGoal( 150.0f ) )
			{
				return;	// couldn't find a wander spot
			}
		}
		//SetSchedule(SCHED_IDLE_WALK);
	}
}

void CASW_Alien::ASW_Ignite( float flFlameLifetime, float flSize, CBaseEntity *pAttacker )
{
	if (AllowedToIgnite())
	{
		if( IsOnFire() )
			return;

		AddFlag( FL_ONFIRE );
		m_bOnFire = true;
		if (ASWBurning())
			ASWBurning()->BurnEntity(this, pAttacker, flFlameLifetime, 0.4f, 5.0f * 0.4f);	// 5 dps, applied every 0.4 seconds

		m_OnIgnite.FireOutput( this, this );
	}
}

void CASW_Alien::Extinguish()
{
	m_bOnFire = false;
	if (ASWBurning())
		ASWBurning()->Extinguish(this);
	RemoveFlag( FL_ONFIRE );
}

bool CASW_Alien::IsMeleeAttacking()
{
	return (GetTask() && (GetTask()->iTask == TASK_MELEE_ATTACK1));
}

bool CASW_Alien::Knockback(Vector vecForce)
{
	/*
	Vector end = GetAbsOrigin() + vecForce;	// todo: divide by mass, etc
	trace_t tr;
	UTIL_TraceEntity( this, GetAbsOrigin(), end, MASK_NPCSOLID, &tr );
	if (tr.allsolid)
		return false;

	if( tr.fraction > 0 )
	{	
		SetAbsOrigin(tr.endpos);
		return true;
	}
	return false;*/
	Vector newVel = GetAbsVelocity();
	SetAbsVelocity(newVel + vecForce);
	return true;
}

void CASW_Alien::UpdateEfficiency( bool bInPVS )
{
	// Sleeping NPCs always dormant
	if ( GetSleepState() != AISS_AWAKE )
	{
		SetEfficiency( AIE_DORMANT );
		return;
	}

	m_bInChoreo = ( GetState() == NPC_STATE_SCRIPT || IsCurSchedule( SCHED_SCENE_GENERIC, false ) );

#ifndef _RETAIL
	if ( !(ai_use_think_optimizations.GetBool() && ai_use_efficiency.GetBool()) )
	{
		SetEfficiency( AIE_NORMAL );
		SetMoveEfficiency( AIME_NORMAL );
		return;
	}
#endif		

	bool bInVisibilityPVS = ( UTIL_FindClientInVisibilityPVS( edict() ) != NULL );

	//if ( bInPVS && MarineNearby(1024) ) 
	if ( bInPVS && MarineCanSee(384, 1.0f) ) 
	{
		SetMoveEfficiency( AIME_NORMAL );
	}
	else
	{
		SetMoveEfficiency( AIME_EFFICIENT );
	}

	//---------------------------------

	if ( !IsRetail() && ai_efficiency_override.GetInt() > AIE_NORMAL && ai_efficiency_override.GetInt() <= AIE_DORMANT )
	{
		SetEfficiency( (AI_Efficiency_t)ai_efficiency_override.GetInt() );
		return;
	}

	// Some conditions will always force normal
	if ( gpGlobals->curtime - GetLastAttackTime() < .15 )
	{
		SetEfficiency( AIE_NORMAL );
		return;
	}

	bool bFramerateOk = ( gpGlobals->frametime < ai_frametime_limit.GetFloat() );

	if ( IsForceGatherConditionsSet() || 
		 gpGlobals->curtime - GetLastAttackTime() < .2 ||
		 gpGlobals->curtime - m_flLastDamageTime < .2 ||
		 ( GetState() < NPC_STATE_IDLE || GetState() > NPC_STATE_SCRIPT ) ||
		 ( ( bInPVS || bInVisibilityPVS ) && 
		   ( ( GetTask() && !TaskIsRunning() ) ||
			 GetTaskInterrupt() > 0 ||
			 m_bInChoreo ) ) )
	{
		SetEfficiency( ( bFramerateOk ) ? AIE_NORMAL : AIE_EFFICIENT );
		return;
	}

	SetEfficiency( ( bFramerateOk ) ? AIE_EFFICIENT : AIE_VERY_EFFICIENT );
}

void CASW_Alien::OnRestore()
{
	BaseClass::OnRestore();
	m_LagCompensation.Init(this);
}

void CASW_Alien::ASWTraceBleed( float flDamage, const Vector &vecDir, trace_t *ptr, int bitsDamageType )
{
	if ((BloodColor() == DONT_BLEED) || (BloodColor() == BLOOD_COLOR_MECH))
	{
		return;
	}

	if (flDamage == 0)
		return;

	if (! (bitsDamageType & (DMG_CRUSH | DMG_BULLET | DMG_SLASH | DMG_BLAST | DMG_CLUB | DMG_AIRBOAT)))
		return;

	// make blood decal on the wall!
	trace_t Bloodtr;
	Vector vecTraceDir;
	float flNoise;
	int cCount;
	int i;

#ifdef GAME_DLL
	if ( !IsAlive() )
	{
		// dealing with a dead npc.
		if ( GetMaxHealth() <= 0 )
		{
			// no blood decal for a npc that has already decalled its limit.
			return;
		}
		else
		{
			m_iMaxHealth -= 1;
		}
	}
#endif

	if (flDamage < 10)
	{
		flNoise = 0.1;
		cCount = 1;
	}
	else if (flDamage < 25)
	{
		flNoise = 0.2;
		cCount = 2;
	}
	else
	{
		flNoise = 0.3;
		cCount = 4;
	}

	float flTraceDist = (bitsDamageType & DMG_AIRBOAT) ? 384 : 172;
	for ( i = 0 ; i < cCount ; i++ )
	{
		vecTraceDir = vecDir * -1;// trace in the opposite direction the shot came from (the direction the shot is going)

		vecTraceDir.x += random->RandomFloat( -flNoise, flNoise );
		vecTraceDir.y += random->RandomFloat( -flNoise, flNoise );
		vecTraceDir.z += random->RandomFloat( -flNoise, flNoise );

		// Don't bleed on grates.
		Vector vecEndPos = ptr->endpos + m_LagCompensation.GetLagCompensationOffset();
		AI_TraceLine( vecEndPos, vecEndPos + vecTraceDir * -flTraceDist, MASK_SOLID_BRUSHONLY & ~CONTENTS_GRATE, this, COLLISION_GROUP_NONE, &Bloodtr);

		if ( Bloodtr.fraction != 1.0 )
		{
			UTIL_BloodDecalTrace( &Bloodtr, BloodColor() );
		}
	}
}

// checks if a marine can see us
//  caches the results and won't recheck unless the specified interval has passed since the last check
bool CASW_Alien::MarineCanSee(int padding, float interval)
{
	if (gpGlobals->curtime >= m_fLastMarineCanSeeTime + interval)
	{
		bool bCorpseCanSee = false;
		m_bLastMarineCanSee = (UTIL_ASW_AnyMarineCanSee(GetAbsOrigin(), padding, bCorpseCanSee) != NULL) || bCorpseCanSee;
		m_fLastMarineCanSeeTime = gpGlobals->curtime;
	}
	return m_bLastMarineCanSee;
}

void CASW_Alien::SetHealthByDifficultyLevel()
{
	// filled in by subclasses
}

void CASW_Alien::Ignite( float flFlameLifetime, bool bNPCOnly, float flSize, bool bCalledByLevelDesigner )
{
	return;	// use ASW_Ignite instead
}

bool CASW_Alien::ShouldMoveSlow() const
{
	return (gpGlobals->curtime < m_fHurtSlowMoveTime);
}

bool CASW_Alien::ModifyAutoMovement( Vector &vecNewPos )
{
	// melee auto movement on the drones seems way too fast
	float fFactor = 1.0f;
	if (ShouldMoveSlow())
	{
		fFactor *= asw_alien_hurt_speed.GetFloat() * 0.1f;
		Vector vecRelPos = vecNewPos - GetAbsOrigin();
		vecRelPos *= fFactor;
		vecNewPos = GetAbsOrigin() + vecRelPos;
		return true;
	}
	return false;
}

float CASW_Alien::GetIdealSpeed() const
{
	// if the alien is hurt, move slower	
	if (ShouldMoveSlow())
		return BaseClass::GetIdealSpeed() * asw_alien_hurt_speed.GetFloat();

	return BaseClass::GetIdealSpeed();
}

void CASW_Alien::DropMoney( const CTakeDamageInfo &info )
{
	if ( !asw_drop_money.GetBool() || !asw_money.GetBool() )
		return;

	int iMoneyCount = GetMoneyCount( info );
	for (int i=0;i<iMoneyCount;i++)
	{
		CASW_Pickup_Money* pMoney = (CASW_Pickup_Money *)CreateEntityByName( "asw_pickup_money" );		
		UTIL_SetOrigin( pMoney, WorldSpaceCenter() );
		pMoney->Spawn();
		Vector vel = -info.GetDamageForce();
		vel.NormalizeInPlace();
		vel *= RandomFloat( 30, 50 );
		vel += RandomVector( -20, 20 );
		vel.z = RandomFloat( 30, 50 );
		if ( iMoneyCount >= 3 )	// if we're dropping a lot of money, make it fly up in the air more
		{
			vel.z += RandomFloat( 60, 80 );
		}
		pMoney->SetAbsVelocity( vel );
	}
}

int CASW_Alien::GetMoneyCount( const CTakeDamageInfo &info )
{
	if ( RandomFloat() < asw_alien_money_chance.GetFloat() )
	{
		return 1;
	}
	return 0;
}

void CASW_Alien::ElectroStun( float flStunTime )
{
	if (m_fHurtSlowMoveTime < gpGlobals->curtime + flStunTime)
		m_fHurtSlowMoveTime = gpGlobals->curtime + flStunTime;

	m_bElectroStunned = true;

	// can't jump after being elecrostunned
	CapabilitiesRemove( bits_CAP_MOVE_JUMP );
}
