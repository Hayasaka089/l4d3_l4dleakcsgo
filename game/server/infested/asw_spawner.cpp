#include "cbase.h"
#include "baseentity.h"
#include "asw_spawner.h"
//#include "asw_simpleai_senses.h"
#include "asw_marine.h"
#include "asw_gamerules.h"
#include "asw_marine_resource.h"
#include "asw_game_resource.h"
#include "entityapi.h"
#include "entityoutput.h"
#include "props.h"
#include "asw_alien.h"
#include "asw_buzzer.h"
#include "asw_director.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( asw_spawner, CASW_Spawner );

ConVar asw_debug_spawners("asw_debug_spawners", "0", FCVAR_CHEAT, "Displays debug messages for the asw_spawners");
ConVar asw_uber_drone_chance("asw_uber_drone_chance", "0.25f", FCVAR_CHEAT, "Chance of an uber drone spawning when playing in uber mode");
extern ConVar asw_drone_health;
extern ConVar asw_director_controls_spawns;

BEGIN_DATADESC( CASW_Spawner )
	DEFINE_KEYFIELD( m_nMaxLiveAliens,			FIELD_INTEGER,	"MaxLiveAliens" ),
	DEFINE_KEYFIELD( m_nNumAliens,				FIELD_INTEGER,	"NumAliens" ),	
	DEFINE_KEYFIELD( m_bInfiniteAliens,			FIELD_BOOLEAN,	"InfiniteAliens" ),
	DEFINE_KEYFIELD( m_flSpawnInterval,			FIELD_FLOAT,	"SpawnInterval" ),
	DEFINE_KEYFIELD( m_flSpawnIntervalJitter,	FIELD_FLOAT,	"SpawnIntervalJitter" ),	
	DEFINE_KEYFIELD( m_bSpawnIfMarinesAreNear,	FIELD_BOOLEAN,	"SpawnIfMarinesAreNear" ),
	DEFINE_KEYFIELD( m_flNearDistance,			FIELD_FLOAT,	"NearDistance" ),
	DEFINE_KEYFIELD( m_AlienClassNum,			FIELD_INTEGER,	"AlienClass" ),
	DEFINE_KEYFIELD( m_AlienOrders,				FIELD_INTEGER,	"AlienOrders" ),	
	DEFINE_KEYFIELD( m_AlienOrderTargetName,	FIELD_STRING,	"AlienOrderTargetName" ),
	DEFINE_KEYFIELD( m_AlienName,				FIELD_STRING,	"AlienNameTag" ),
	DEFINE_KEYFIELD( m_SpawnerState,			FIELD_INTEGER,	"SpawnerState" ),
	DEFINE_KEYFIELD( m_bStartBurrowed,			FIELD_BOOLEAN,	"StartBurrowed" ),
	DEFINE_KEYFIELD( m_bCheckSpawnIsClear,		FIELD_BOOLEAN,	"ClearCheck" ),
	DEFINE_KEYFIELD( m_bLongRangeNPC,			FIELD_BOOLEAN,  "LongRange" ),
	DEFINE_KEYFIELD( m_iMinSkillLevel,	FIELD_INTEGER,	"MinSkillLevel" ),
	DEFINE_KEYFIELD( m_iMaxSkillLevel,	FIELD_INTEGER,	"MaxSkillLevel" ),	

	DEFINE_INPUTFUNC( FIELD_VOID,	"SpawnOneAlien",	InputSpawnAlien ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"StartSpawning",	InputStartSpawning ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"StopSpawning",	InputStopSpawning ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"ToggleSpawning",	InputToggleSpawning ),

	DEFINE_OUTPUT( m_OnAllSpawned,		"OnAllSpawned" ),
	DEFINE_OUTPUT( m_OnAllSpawnedDead,	"OnAllSpawnedDead" ),
	DEFINE_OUTPUT( m_OnSpawned,			"OnSpawned" ),

	DEFINE_FIELD( m_iMoveAsideCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_hAlienOrderTarget, FIELD_EHANDLE ),
	DEFINE_FIELD( m_nCurrentLiveAliens, FIELD_INTEGER ),
	DEFINE_FIELD( m_AlienClassName, FIELD_STRING ),

	DEFINE_THINKFUNC( SpawnerThink ),
END_DATADESC()

// some stats tracking for uber spawns
int CASW_Spawner::s_iFailedUberSpawns = 0;
int CASW_Spawner::s_iUberDronesSpawned = 0;
int CASW_Spawner::s_iNormalDronesSpawned = 0;

CASW_Spawner::CASW_Spawner()
{
	m_hAlienOrderTarget = NULL;
}

CASW_Spawner::~CASW_Spawner()
{

}

void CASW_Spawner::InitAlienClassName()
{
	switch (m_AlienClassNum)
	{
		case 7: m_AlienClassName = MAKE_STRING("asw_simple_drone"); break;
		case 6: m_AlienClassName = MAKE_STRING("asw_harvester"); break;
		case 5: m_AlienClassName = MAKE_STRING("asw_drone_jumper"); break;
		case 4: m_AlienClassName = MAKE_STRING("asw_grub"); break;
		case 3: m_AlienClassName = MAKE_STRING("asw_shieldbug"); break;
		case 2: m_AlienClassName = MAKE_STRING("asw_parasite"); break;
		case 1: m_AlienClassName = MAKE_STRING("asw_buzzer"); break;
		default:
		case 0: m_AlienClassName = MAKE_STRING("asw_drone"); break;
	}
}

void CASW_Spawner::Spawn()
{
	InitAlienClassName();
	
	m_flSpawnIntervalJitter /= 100.0f;
	m_flSpawnIntervalJitter = clamp<float>(m_flSpawnIntervalJitter, 0, 100);

	SetSolid( SOLID_NONE );
	m_nCurrentLiveAliens = 0;
	m_iMoveAsideCount = 0;
	Precache();

	// trigger any begin state stuff
	SetSpawnerState(m_SpawnerState);
}

void CASW_Spawner::Precache()
{
	BaseClass::Precache();

	PrecacheScriptSound( "Spawner.Horde" );
	PrecacheScriptSound( "Spawner.AreaClear" );
	InitAlienClassName();
	const char *pszNPCName = STRING( m_AlienClassName );
	if ( !pszNPCName || !pszNPCName[0] )
	{
		Warning("asw_spawner %s has no specified alien-to-spawn classname.\n", STRING(GetEntityName()) );
	}
	else
	{
		UTIL_PrecacheOther( pszNPCName );
	}
}

bool CASW_Spawner::CanSpawn()
{
	// too many alive already?
	if (m_nMaxLiveAliens>0 && m_nCurrentLiveAliens>=m_nMaxLiveAliens)
		return false;

	// have we run out?
	if (!m_bInfiniteAliens && m_nNumAliens<=0)
		return false;

	// is a marine too near?
	if (!m_bSpawnIfMarinesAreNear)
	{		
		CASW_Game_Resource* pGameResource = ASWGameResource();
		float distance = 0.0f;
		for (int i=0;i<12;i++)
		{
			CASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
			if (pMR!=NULL && pMR->GetMarineEntity()!=NULL && pMR->GetMarineEntity()->GetHealth() > 0)
			{
				distance = pMR->GetMarineEntity()->GetAbsOrigin().DistTo(GetAbsOrigin());
				if (distance < m_flNearDistance)
				{
					if (asw_debug_spawners.GetBool())
						Msg("asw_spawner(%s): Alien can't spawn because a marine (%d) is %f away\n", GetEntityName(), i, distance);
					return false;
				}
			}
		}
	}

	if (m_iMoveAsideCount > 5)
	{
		// we've tried to move aliens aside 5 times, don't do it anymore, else they'll never go to sleep and save CPU
		return false;
	}

	Vector mins = GetAbsOrigin() - Vector( 23, 23, 0 );
	Vector maxs = GetAbsOrigin() + Vector( 23, 23, 0 );
	CBaseEntity *pList[128];
	int count = UTIL_EntitiesInBox( pList, 128, mins, maxs, FL_CLIENT|FL_NPC );
	if ( count )
	{
		//Iterate through the list and check the results
		for ( int i = 0; i < count; i++ )
		{
			//Don't build on top of another entity
			if ( pList[i] == NULL )
				continue;

			//If one of the entities is solid, then we may not be able to spawn now
			if ( ( pList[i]->GetSolidFlags() & FSOLID_NOT_SOLID ) == false )
			{
				// Since the outer method doesn't work well around striders on account of their huge bounding box.
				// Find the ground under me and see if a human hull would fit there.
				trace_t tr;
				UTIL_TraceHull( GetAbsOrigin() + Vector( 0, 0, 1 ),
								GetAbsOrigin() - Vector( 0, 0, 1 ),
								NAI_Hull::Mins(HULL_MEDIUMBIG),	// drone's hull (todo: should check the alien class to vary this?)
								NAI_Hull::Maxs(HULL_MEDIUMBIG),
								MASK_NPCSOLID,
								NULL,
								COLLISION_GROUP_NONE,
								&tr );

				if (tr.fraction < 1.0f && tr.DidHitNonWorldEntity())
				{
					bool bMovedSomethingAside = false;
					// some non-world entity is blocking the spawn point, so don't spawn
					if (tr.m_pEnt)
					{
						IASW_Spawnable_NPC *pSpawnable = dynamic_cast<IASW_Spawnable_NPC*>(tr.m_pEnt);
						if (pSpawnable)
						{
							pSpawnable->MoveAside();		// try and make him move aside
							bMovedSomethingAside = true;
						}
						if (asw_debug_spawners.GetBool())
							Msg("asw_spawner(%s): Alien can't spawn because a non-world entity is blocking the spawn point: %s\n", GetEntityName(), tr.m_pEnt->GetClassname());
					}
					else
					{
						if (asw_debug_spawners.GetBool())
							Msg("asw_spawner(%s): Alien can't spawn because a non-world entity is blocking the spawn point.\n", GetEntityName());
					}
					
					if (bMovedSomethingAside)
						m_iMoveAsideCount++;
					return false;
				}
			}
		}
	}

	// is there something blocking the spawn point?
	if (m_bCheckSpawnIsClear)
	{
		if (asw_debug_spawners.GetBool())
		{
			Msg("Checking spawn is clear...\n");
		}

		trace_t tr;
		UTIL_TraceHull( GetAbsOrigin(),
					GetAbsOrigin() + Vector( 0, 0, 1 ),
					GetAlienMins(),
					GetAlienMaxs(),
					MASK_NPCSOLID,
					this,
					COLLISION_GROUP_NONE,
					&tr );

		if( tr.fraction != 1.0 )
		{
			if (asw_debug_spawners.GetBool())
					Msg("asw_spawner(%s): Alien can't spawn because he wouldn't fit in the spawn point.\n", GetEntityName());
			// if we're trying to spawn a big drone, and there's no room, switch to spawning a small one instead
			if (m_bCurrentlySpawningUber)
			{
				m_bCurrentlySpawningUber = false;
				s_iFailedUberSpawns++;
				return CanSpawn();
			}
			return false;
		}
	}

	m_iMoveAsideCount = 0;
	return true;
}

// called when we've spawned all the aliens we can,
//  spawner should go to sleep
void CASW_Spawner::SpawnedAllAliens()
{
	m_OnAllSpawned.FireOutput( this, this );

	SetSpawnerState(SST_Finished); // disables think functions and so on
}

void CASW_Spawner::RemoveObstructingProps( CBaseEntity *pChild )
{
	// If I'm stuck inside any props, remove them
	bool bFound = true;
	while ( bFound )
	{
		trace_t tr;
		UTIL_TraceHull( pChild->GetAbsOrigin(), pChild->GetAbsOrigin(), pChild->WorldAlignMins(), pChild->WorldAlignMaxs(), MASK_NPCSOLID, pChild, COLLISION_GROUP_NONE, &tr );
		if (asw_debug_spawners.GetBool())
		{
			NDebugOverlay::Box( pChild->GetAbsOrigin(), pChild->WorldAlignMins(), pChild->WorldAlignMaxs(), 0, 255, 0, 32, 5.0 );
		}
		if ( tr.fraction != 1.0 && tr.m_pEnt )
		{
			if ( dynamic_cast<CBaseProp*>(tr.m_pEnt) )
			{
				// Set to non-solid so this loop doesn't keep finding it
				tr.m_pEnt->AddSolidFlags( FSOLID_NOT_SOLID );
				UTIL_RemoveImmediate( tr.m_pEnt );
				continue;
			}
		}

		bFound = false;
	}
}

CBaseEntity* CASW_Spawner::GetOrderTarget()
{
	// find entity with name m_AlienOrderTargetName
	if (GetAlienOrderTarget() == NULL &&
		(m_AlienOrders == AOT_MoveTo || m_AlienOrders == AOT_MoveToIgnoringMarines )
		)
	{
		m_hAlienOrderTarget = gEntList.FindEntityByName( NULL, m_AlienOrderTargetName, NULL );

		if( !GetAlienOrderTarget() )
		{
			DevWarning("%s: asw_spawner can't find order object: %s\n", GetDebugName(), STRING(m_AlienOrderTargetName) );
			return NULL;
		}
	}
	return GetAlienOrderTarget();
}


void CASW_Spawner::AlienKilled( CBaseEntity *pVictim )
{
	m_nCurrentLiveAliens--;

	// If we're here, we're getting erroneous death messages from children we haven't created
	AssertMsg( m_nCurrentLiveAliens >= 0, "asw_spawner receiving child death notice but thinks has no children\n" );

	if ( m_nCurrentLiveAliens <= 0 )
	{
		// See if we've exhausted our supply of NPCs
		if (!m_bInfiniteAliens && m_nNumAliens <= 0 )
		{
			if (asw_debug_spawners.GetBool())
				Msg("%d OnAllSpawnedDead (%s)\n", entindex(), STRING(GetEntityName()));
			// Signal that all our children have been spawned and are now dead
			m_OnAllSpawnedDead.FireOutput( this, this );
		}
	}
}

// mission started
void CASW_Spawner::MissionStart()
{
	if (asw_debug_spawners.GetBool())
		Msg("Spawner mission start, always inf=%d infinitealiens=%d\n", HasSpawnFlags( ASW_SF_ALWAYS_INFINITE ), m_bInfiniteAliens );
	// remove infinite spawns on easy mode
	if ( !HasSpawnFlags( ASW_SF_ALWAYS_INFINITE ) && ASWGameRules() && ASWGameRules()->GetSkillLevel() == 1
			&& m_bInfiniteAliens)
	{
		m_bInfiniteAliens = false;
		if (m_nNumAliens < 8)
			m_nNumAliens = 8;

		if (asw_debug_spawners.GetBool())
			Msg("  removed infinite and set num aliens to %d\n", m_nNumAliens);
	}

	if (m_SpawnerState == SST_StartSpawningWhenMissionStart)
		SetSpawnerState(SST_Spawning);
}

void CASW_Spawner::SetSpawnerState(SpawnerState_t newState)
{
	m_SpawnerState = newState;

	// begin state stuff
	if (m_SpawnerState == SST_Spawning)
	{
		SetThink ( &CASW_Spawner::SpawnerThink );
		SetNextThink( gpGlobals->curtime );
	}
	else if (m_SpawnerState == SST_Finished)
	{
		// Disable this forever.  Don't kill it because it still gets death notices
		SetThink( NULL );
		SetUse( NULL );
	}
	else if (m_SpawnerState == SST_WaitForInputs)
	{
		SetThink( NULL );	// stop thinking
	}
}

void CASW_Spawner::SpawnerThink()
{	
	// calculate jitter
	float fInterval = random->RandomFloat(1.0f - m_flSpawnIntervalJitter, 1.0f + m_flSpawnIntervalJitter) * m_flSpawnInterval;
	SetNextThink( gpGlobals->curtime + fInterval );

	if ( !asw_director_controls_spawns.GetBool() || ( ASWDirector() && ASWDirector()->CanSpawnAlien( this ) ) )
	{
		SpawnAlien();
	}
}

// =====================
// Inputs
// =====================

void CASW_Spawner::InputSpawnAlien( inputdata_t &inputdata )
{
	if (m_SpawnerState == SST_WaitForInputs)
	{
		if ( !asw_director_controls_spawns.GetBool() || ( ASWDirector() && ASWDirector()->CanSpawnAlien( this ) ) )
		{
			SpawnAlien();
		}
	}
}

void CASW_Spawner::InputStartSpawning( inputdata_t &inputdata )
{
	if (m_SpawnerState == SST_WaitForInputs)
		SetSpawnerState(SST_Spawning);
}

void CASW_Spawner::InputStopSpawning( inputdata_t &inputdata )
{
	if (m_SpawnerState == SST_Spawning)
		SetSpawnerState(SST_WaitForInputs);
}

void CASW_Spawner::InputToggleSpawning( inputdata_t &inputdata )
{
	if (m_SpawnerState == SST_Spawning)
		SetSpawnerState(SST_WaitForInputs);
	else if (m_SpawnerState == SST_WaitForInputs)
		SetSpawnerState(SST_Spawning);
}


CBaseEntity* CASW_Spawner::SpawnAlien()
{
	if (!IsValidOnThisSkillLevel())
	{
		UTIL_Remove(this);		// delete ourself if this spawner isn't valid on this difficulty level
		return NULL;
	}

	// check for making an uber alien if we're in that mode and this spawner makes the right type of alien
	const char *szAlienClassName = STRING(m_AlienClassName);
	bool bDrone = (!Q_strcmp(szAlienClassName, "asw_drone") || !Q_strcmp(szAlienClassName, "asw_drone_jumper"));
	float f = random->RandomFloat();
	m_bCurrentlySpawningUber = (ASWGameRules() && ASWGameRules()->IsUberMode()
								&& !HasSpawnFlags( ASW_SF_NO_UBER )
								&& (f < asw_uber_drone_chance.GetFloat()));

	// debug message for checking when ubers spawn
	if (asw_debug_spawners.GetInt() == 2)
		Msg("SpawnAlien. drone=%d currentlyspawninguber=%d ubermode=%d uberpreventflag=%d float=%f chance=%f\n",
		bDrone, m_bCurrentlySpawningUber, (ASWGameRules() && ASWGameRules()->IsUberMode()),
			HasSpawnFlags( ASW_SF_NO_UBER ), f, asw_uber_drone_chance.GetFloat());

	if (m_bCurrentlySpawningUber && 
		!bDrone)
	{
		m_bCurrentlySpawningUber = false;
		Msg("cancelling uber spawn as this isn't a drone spawn\n");
	}

	if (!CanSpawn())	// this may turn off m_bCurrentlySpawningUber if there's no room
		return NULL;

	CBaseEntity	*pEntity = NULL;
	if (m_bCurrentlySpawningUber)
	{
		pEntity = CreateEntityByName( "asw_drone_uber" );
		s_iUberDronesSpawned++;
	}
	else
	{	
		pEntity = CreateEntityByName( STRING(m_AlienClassName) );
		if (bDrone)
			s_iNormalDronesSpawned++;
	}

	CAI_BaseNPC	*pNPC = dynamic_cast<CAI_BaseNPC*>(pEntity);
	
	if ( pNPC )
	{
		pNPC->AddSpawnFlags( SF_NPC_FALL_TO_GROUND );		
	}

	// check if he can see far
	if (m_bLongRangeNPC)
		pEntity->AddSpawnFlags( SF_NPC_LONG_RANGE );

	if ( HasSpawnFlags( ASW_SF_NEVER_SLEEP ) )
		pEntity->AddSpawnFlags( SF_NPC_ALWAYSTHINK );

	// Strip pitch and roll from the spawner's angles. Pass only yaw to the spawned NPC.
	QAngle angles = GetAbsAngles();
	angles.x = 0.0;
	angles.z = 0.0;	
	pEntity->SetAbsOrigin( GetAbsOrigin() );	
	pEntity->SetAbsAngles( angles );

	IASW_Spawnable_NPC* pSpawnable = dynamic_cast<IASW_Spawnable_NPC*>(pEntity);
	ASSERT(pSpawnable);	
	if ( !pSpawnable )
	{
		Warning("NULL Spawnable Ent in asw_spawner! AlienClass = %s\n", STRING(m_AlienClassName));
		UTIL_Remove(pEntity);
		return NULL;
	}
	if (m_bStartBurrowed)
		pSpawnable->StartBurrowed();

	DispatchSpawn( pEntity );		

	pEntity->SetOwnerEntity( this );
	pEntity->Activate();

	if ( m_AlienName != NULL_STRING )
	{
		pEntity->SetName( m_AlienName );
	}
	
	pSpawnable->SetSpawner( this );

	RemoveObstructingProps( pEntity );	
	
	// give our aliens the orders
	pSpawnable->SetAlienOrders(m_AlienOrders, vec3_origin, GetOrderTarget());

	m_OnSpawned.FireOutput(pEntity, this);

	m_nCurrentLiveAliens++;

	if (!m_bInfiniteAliens)
	{
		m_nNumAliens--;
		if (m_nNumAliens <= 0)
		{
			SpawnedAllAliens();
		}
	}

	return pEntity;
}

CBaseEntity* CASW_Spawner::FindNearestMarine(CBaseEntity* pFrom, float &marine_distance)
{
	// check through all marines, finding the closest that we're aware of
	//   give better weighting to those we have LOS to
	CASW_Game_Resource* pGameResource = ASWGameResource();
	float distance = 0;
	marine_distance = -1;
	CBaseEntity *pNearest = NULL;
	for (int i=0;i<12;i++)
	{
		CASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
		if (pMR!=NULL && pMR->GetMarineEntity()!=NULL && pMR->GetMarineEntity()->GetHealth() > 0)
		{
			distance = pMR->GetMarineEntity()->GetAbsOrigin().DistTo(pFrom->GetAbsOrigin());
			if (marine_distance == -1 || distance < marine_distance)
			{
				marine_distance = distance;
				pNearest = pMR->GetMarineEntity();
			}
		}
	}
	return pNearest;
}

Vector CASW_Spawner::GetAlienMins()
{
	if (m_bCurrentlySpawningUber)
	{
		static Vector vecUberHull(-40,-40,0);
		return vecUberHull;
	}
	switch (m_AlienClassNum)
	{
		case 7: return NAI_Hull::Mins(HULL_MEDIUMBIG); break;
		case 6: return NAI_Hull::Mins(HULL_HUMAN); break;
		case 5: return NAI_Hull::Mins(HULL_MEDIUMBIG); break;
		case 4: return NAI_Hull::Mins(HULL_TINY); break;
		case 3: return NAI_Hull::Mins(HULL_LARGE); break;
		case 2: return NAI_Hull::Mins(HULL_TINY); break;
		case 1: return NAI_Hull::Mins(HULL_TINY_CENTERED); break;
		default:
		case 0: return NAI_Hull::Mins(HULL_MEDIUMBIG); break;
	}
	return NAI_Hull::Mins(HULL_HUMAN);
}

Vector CASW_Spawner::GetAlienMaxs()
{
	if (m_bCurrentlySpawningUber)
	{
		static Vector vecUberHull(40,40,130);
		return vecUberHull;
	}
	switch (m_AlienClassNum)
	{
		case 7: return NAI_Hull::Maxs(HULL_MEDIUMBIG); break;
		case 6: return NAI_Hull::Maxs(HULL_HUMAN); break;
		case 5: return NAI_Hull::Maxs(HULL_MEDIUMBIG); break;
		case 4: return NAI_Hull::Maxs(HULL_TINY); break;
		case 3: return NAI_Hull::Maxs(HULL_LARGE); break;
		case 2: return NAI_Hull::Maxs(HULL_TINY); break;
		case 1: return NAI_Hull::Maxs(HULL_TINY_CENTERED); break;
		default:
		case 0: return NAI_Hull::Maxs(HULL_MEDIUMBIG); break;
	}
	return NAI_Hull::Maxs(HULL_HUMAN);
}

CBaseEntity* CASW_Spawner::GetAlienOrderTarget()
{
	return m_hAlienOrderTarget.Get();
}

bool CASW_Spawner::IsValidOnThisSkillLevel()
{
	if (m_iMinSkillLevel > 0 && ASWGameRules()->GetSkillLevel() < m_iMinSkillLevel)
		return false;
	if (m_iMaxSkillLevel > 0 && m_iMaxSkillLevel < 10
			&& ASWGameRules()->GetSkillLevel() > m_iMaxSkillLevel)
		return false;
	return true;
}

void ASW_ApplyCarnage_f(float fScaler)
{
	if (fScaler <= 0)
		fScaler = 1.0f;

	//char text[256];
	//Q_snprintf( text,sizeof(text), "Applying Carnage %f\n", fScaler );
	//UTIL_ClientPrintAll( HUD_PRINTTALK, text );

	float fInvScaler = 1.0f / fScaler;

	int iNewHealth = fInvScaler * 80.0f;	// note: boosted health a bit here so this mode is harder than normal
	asw_drone_health.SetValue(iNewHealth);

	CBaseEntity* pEntity = NULL;
	int iSpawnersChanged = 0;
	while ((pEntity = gEntList.FindEntityByClassname( pEntity, "asw_spawner" )) != NULL)
	{
		CASW_Spawner* pSpawner = dynamic_cast<CASW_Spawner*>(pEntity);			
		if (pSpawner)
		{
			//Msg("[%d] Found a spawner classnum is %d classname is %s\n", pSpawner->entindex(), pSpawner->m_AlienClassNum,
					//STRING(pSpawner->m_AlienClassName) );
			if (pSpawner->m_AlienClassNum == 5 || pSpawner->m_AlienClassNum == 0 || pSpawner->m_AlienClassNum == 7)
			{
				Msg("[%d] Found a spawner set to spawn drones or drone jumpers\n", pSpawner->entindex());
				Msg("  previous numaliens is %d max live is %d interval %f\n", pSpawner->m_nNumAliens, pSpawner->m_nMaxLiveAliens, pSpawner->m_flSpawnInterval);
				pSpawner->m_nNumAliens *= fScaler;
				pSpawner->m_nMaxLiveAliens *= fScaler;
				pSpawner->m_flSpawnInterval *= fInvScaler;
				Msg("  Set its numaliens to %d max live to %d interval %f\n", pSpawner->m_nNumAliens, pSpawner->m_nMaxLiveAliens, pSpawner->m_flSpawnInterval);
				iSpawnersChanged++;
			}	
			else
			{
				Msg("[%d] Found a spawner but it's not set to spawn drones or drone jumpers\n", pSpawner->entindex());
			}
		}
	}
}

void asw_carnage_f(const CCommand &args)
{
	if ( args.ArgC() < 2 )
	{
		Msg( "Please supply a scale\n" );
	}
	ASW_ApplyCarnage_f( atof( args[1] ) );
}

ConCommand asw_carnage( "asw_carnage", asw_carnage_f, "Scales the number of aliens each spawner will put out", FCVAR_CHEAT );
