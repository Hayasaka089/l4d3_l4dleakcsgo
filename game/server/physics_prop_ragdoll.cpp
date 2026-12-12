//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#ifdef TERROR
#include "terror/Destructible.h"
#endif
#include "baseanimating.h"
#include "studio.h"
#include "physics.h"
#include "physics_saverestore.h"
#include "ai_basenpc.h"
#include "vphysics/constraints.h"
#include "vphysics/friction.h"
#include "vphysics2_interface.h"
#include "vphysics2/actor_interface.h"
#include "datacache/imdlcache.h"
#include "bone_setup.h"
#include "physics_prop_ragdoll.h"
#include "keyvalues.h"
#include "props.h"
#include "ragdollboogie.h"
#include "ai_criteria.h"
#include "ragdoll_shared.h"
#include "hierarchy.h"
#include "vphysics2/actor_array.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
const char *GetMassEquivalent(float flMass);

#define RAGDOLL_VISUALIZE 0

//-----------------------------------------------------------------------------
// ThinkContext
//-----------------------------------------------------------------------------
const char *s_pFadeOutContext = "RagdollFadeOutContext";
const char *s_pDebrisContext = "DebrisContext";

const float ATTACHED_DAMPING_SCALE = 50.0f;

//-----------------------------------------------------------------------------
// Spawnflags
//-----------------------------------------------------------------------------
#define	SF_RAGDOLLPROP_DEBRIS		0x0004
#define SF_RAGDOLLPROP_USE_LRU_RETIREMENT	0x1000
#define	SF_RAGDOLLPROP_ALLOW_DISSOLVE		0x2000	// Allow this prop to be dissolved
#define	SF_RAGDOLLPROP_MOTIONDISABLED		0x4000
#define	SF_RAGDOLLPROP_ALLOW_STRETCH		0x8000
#define	SF_RAGDOLLPROP_STARTASLEEP			0x10000

//-----------------------------------------------------------------------------
// Networking
//-----------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( physics_prop_ragdoll, CRagdollProp );
LINK_ENTITY_TO_CLASS( prop_ragdoll, CRagdollProp );
EXTERN_SEND_TABLE(DT_Ragdoll)

IMPLEMENT_SERVERCLASS_ST(CRagdollProp, DT_Ragdoll)
	SendPropArray	(SendPropQAngles(SENDINFO_ARRAY(m_ragAngles), 13, 0 ), m_ragAngles),
	SendPropArray	(SendPropVector(SENDINFO_ARRAY(m_ragPos), -1, SPROP_COORD ), m_ragPos),
	SendPropEHandle(SENDINFO( m_hUnragdoll ) ),
	SendPropFloat(SENDINFO(m_flBlendWeight), 8, SPROP_ROUNDDOWN, 0.0f, 1.0f ),
	SendPropInt(SENDINFO(m_nOverlaySequence), 11),
END_SEND_TABLE()

#define DEFINE_RAGDOLL_ELEMENT( i ) \
	DEFINE_FIELD( m_ragdoll.list[i].originParentSpace, FIELD_VECTOR ), \
	DEFINE_PHYSPTR( m_ragdoll.list[i].pObject ), \
	DEFINE_PHYSPTR( m_ragdoll.list[i].pConstraint ), \
	DEFINE_FIELD( m_ragdoll.list[i].parentIndex, FIELD_INTEGER )

BEGIN_DATADESC(CRagdollProp)
//					m_ragdoll (custom handling)
	DEFINE_AUTO_ARRAY	( m_ragdoll.boneIndex,	FIELD_INTEGER	),
	DEFINE_AUTO_ARRAY	( m_ragPos,		FIELD_POSITION_VECTOR	),
	DEFINE_AUTO_ARRAY	( m_ragAngles,	FIELD_VECTOR	),
	DEFINE_KEYFIELD(m_anglesOverrideString,	FIELD_STRING, "angleOverride" ),
	DEFINE_FIELD( m_lastUpdateTickCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_allAsleep, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hDamageEntity, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hKiller, FIELD_EHANDLE ),

	DEFINE_KEYFIELD( m_bStartDisabled, FIELD_BOOLEAN, "StartDisabled" ),

	DEFINE_INPUTFUNC( FIELD_VOID, "StartRagdollBoogie", InputStartRadgollBoogie ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnableMotion", InputEnableMotion ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisableMotion", InputDisableMotion ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable",		InputTurnOn ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable",	InputTurnOff ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "FadeAndRemove", InputFadeAndRemove ),

	DEFINE_FIELD( m_hUnragdoll, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bFirstCollisionAfterLaunch, FIELD_BOOLEAN ),

	DEFINE_FIELD( m_flBlendWeight, FIELD_FLOAT ),
	DEFINE_FIELD( m_nOverlaySequence, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_ragdollMins, FIELD_VECTOR ),
	DEFINE_AUTO_ARRAY( m_ragdollMaxs, FIELD_VECTOR ),

	// Physics Influence
	DEFINE_FIELD( m_hPhysicsAttacker, FIELD_EHANDLE ),
	DEFINE_FIELD( m_flLastPhysicsInfluenceTime, FIELD_TIME ),
	DEFINE_FIELD( m_flFadeOutStartTime, FIELD_TIME ),
	DEFINE_FIELD( m_flFadeTime,	FIELD_FLOAT),
	DEFINE_FIELD( m_strSourceClassName, FIELD_STRING ),
	DEFINE_FIELD( m_bHasBeenPhysgunned, FIELD_BOOLEAN ),

	// think functions
	DEFINE_THINKFUNC( SetDebrisThink ),
	DEFINE_THINKFUNC( ClearFlagsThink ),
	DEFINE_THINKFUNC( FadeOutThink ),

	DEFINE_FIELD( m_ragdoll.listCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_ragdoll.allowStretch, FIELD_BOOLEAN ),
	DEFINE_PHYSPTR( m_ragdoll.pGroup ),
	DEFINE_FIELD( m_flDefaultFadeScale, FIELD_FLOAT ),

	//DEFINE_RAGDOLL_ELEMENT( 0 ),
	DEFINE_RAGDOLL_ELEMENT( 1 ),
	DEFINE_RAGDOLL_ELEMENT( 2 ),
	DEFINE_RAGDOLL_ELEMENT( 3 ),
	DEFINE_RAGDOLL_ELEMENT( 4 ),
	DEFINE_RAGDOLL_ELEMENT( 5 ),
	DEFINE_RAGDOLL_ELEMENT( 6 ),
	DEFINE_RAGDOLL_ELEMENT( 7 ),
	DEFINE_RAGDOLL_ELEMENT( 8 ),
	DEFINE_RAGDOLL_ELEMENT( 9 ),
	DEFINE_RAGDOLL_ELEMENT( 10 ),
	DEFINE_RAGDOLL_ELEMENT( 11 ),
	DEFINE_RAGDOLL_ELEMENT( 12 ),
	DEFINE_RAGDOLL_ELEMENT( 13 ),
	DEFINE_RAGDOLL_ELEMENT( 14 ),
	DEFINE_RAGDOLL_ELEMENT( 15 ),
	DEFINE_RAGDOLL_ELEMENT( 16 ),
	DEFINE_RAGDOLL_ELEMENT( 17 ),
	DEFINE_RAGDOLL_ELEMENT( 18 ),
	DEFINE_RAGDOLL_ELEMENT( 19 ),
	DEFINE_RAGDOLL_ELEMENT( 20 ),
	DEFINE_RAGDOLL_ELEMENT( 21 ),
	DEFINE_RAGDOLL_ELEMENT( 22 ),
	DEFINE_RAGDOLL_ELEMENT( 23 ),

END_DATADESC()

//-----------------------------------------------------------------------------
// Disable auto fading under dx7 or when level fades are specified
//-----------------------------------------------------------------------------
void CRagdollProp::DisableAutoFade()
{
	SetGlobalFadeScale( 0.0f );
	m_flDefaultFadeScale = 0;
}

	
void CRagdollProp::Spawn( void )
{
	// Starts out as the default fade scale value
	m_flDefaultFadeScale = GetGlobalFadeScale();

	// NOTE: If this fires, then the assert or the datadesc is wrong!  (see DEFINE_RAGDOLL_ELEMENT above)
	Assert( RAGDOLL_MAX_ELEMENTS == 24 );
	Precache();
	SetModel( STRING( GetModelName() ) );

	CStudioHdr *pStudioHdr = GetModelPtr( );
	if ( pStudioHdr->flags() & STUDIOHDR_FLAGS_NO_FORCED_FADE )
	{
		DisableAutoFade();
	}
	else
	{
		SetGlobalFadeScale( m_flDefaultFadeScale );
	}

	matrix3x4_t pBoneToWorld[MAXSTUDIOBONES];
	BaseClass::SetupBones( pBoneToWorld, BONE_USED_BY_ANYTHING ); // FIXME: shouldn't this be a subset of the bones
	// this is useless info after the initial conditions are set
	SetAbsAngles( vec3_angle );
	int collisionGroup = (m_spawnflags & SF_RAGDOLLPROP_DEBRIS) ? COLLISION_GROUP_DEBRIS : COLLISION_GROUP_NONE;
	bool bWake = (m_spawnflags & SF_RAGDOLLPROP_STARTASLEEP) ? false : true;
	InitRagdoll( vec3_origin, 0, vec3_origin, pBoneToWorld, pBoneToWorld, 0, collisionGroup, true, bWake );
	m_lastUpdateTickCount = 0;
	m_flBlendWeight = 0.0f;
	m_nOverlaySequence = -1;

	// Unless specified, do not allow this to be dissolved
	if ( HasSpawnFlags( SF_RAGDOLLPROP_ALLOW_DISSOLVE ) == false )
	{
		AddEFlags( EFL_NO_DISSOLVE );
	}

	if ( HasSpawnFlags(SF_RAGDOLLPROP_MOTIONDISABLED) )
	{
		DisableMotion();
	}

	if( m_bStartDisabled )
	{
		AddEffects( EF_NODRAW );
	}
}

void CRagdollProp::SetSourceClassName( const char *pClassname )
{
	m_strSourceClassName = MAKE_STRING( pClassname );
}


void CRagdollProp::OnSave( IEntitySaveUtils *pUtils )
{
	if ( !m_ragdoll.listCount )
		return;

	// Don't save ragdoll element 0, base class saves the pointer in 
	// m_pPhysicsObject
	Assert( m_ragdoll.list[0].parentIndex == -1 );
	Assert( m_ragdoll.list[0].pConstraint == NULL );
	Assert( m_ragdoll.list[0].originParentSpace == vec3_origin );
	Assert( m_ragdoll.list[0].pObject != NULL );
	VPhysicsSetObject( NULL );	// squelch a warning message
	VPhysicsSetObject( m_ragdoll.list[0].pObject );	// make sure object zero is saved by CBaseEntity
	BaseClass::OnSave( pUtils );
}

void CRagdollProp::OnRestore()
{
	// rebuild element 0 since it isn't saved
	// NOTE: This breaks the rules - the pointer needs to get fixed in Restore()
	m_ragdoll.list[0].pObject = VPhysicsGetObject();
	m_ragdoll.list[0].parentIndex = -1;
	m_ragdoll.list[0].originParentSpace.Init();

	BaseClass::OnRestore();
	if ( !m_ragdoll.listCount )
		return;

	// JAY: Reset collision relationships
	RagdollSetupCollisions( m_ragdoll, modelinfo->GetVCollide( GetModelIndex() ), GetModelIndex() );
	if ( m_ragdoll.list[0].pObject )
		VPhysicsUpdate( m_ragdoll.list[0].pObject );
}

void CRagdollProp::CalcRagdollSize( void )
{
	CollisionProp()->SetSurroundingBoundsType( USE_HITBOXES );
	CollisionProp()->RemoveSolidFlags( FSOLID_FORCE_WORLD_ALIGNED );
}

void CRagdollProp::UpdateOnRemove( void )
{
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( m_ragdoll.list[i].pObject )
		{
			g_pPhysSaveRestoreManager->ForgetModel( m_ragdoll.list[i].pObject );
		}
	}

	// Set to null so that the destructor's call to DestroyObject won't destroy
	//  m_pObjects[ 0 ] twice since that's the physics object for the prop
	VPhysicsSetObject( NULL );

	RagdollDestroy( m_ragdoll );
	// Chain to base after doing our own cleanup to mimic
	//  destructor unwind order
	BaseClass::UpdateOnRemove();
}

CRagdollProp::CRagdollProp( void )
{
	m_strSourceClassName = NULL_STRING;
	m_anglesOverrideString = NULL_STRING;
	m_ragdoll.listCount = 0;
	Assert( (1<<RAGDOLL_INDEX_BITS) >=RAGDOLL_MAX_ELEMENTS );
	m_allAsleep = false;
	SetGlobalFadeScale( 1.0f );
	m_flDefaultFadeScale = 1.0f;
}

CRagdollProp::~CRagdollProp( void )
{
}

void CRagdollProp::Precache( void )
{
	PrecacheModel( STRING( GetModelName() ) );
	BaseClass::Precache();
}

int CRagdollProp::ObjectCaps()
{
	return BaseClass::ObjectCaps() | FCAP_WCEDIT_POSITION;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::InitRagdollAnimation()
{
	m_flAnimTime = gpGlobals->curtime;
	m_flPlaybackRate = 0.0;
	SetCycle( 0 );
	
	// put into ACT_DIERAGDOLL if it exists, otherwise use sequence 0
	int nSequence = SelectWeightedSequence( ACT_DIERAGDOLL );
	if ( nSequence < 0 )
	{
		ResetSequence( 0 );
	}
	else
	{
		ResetSequence( nSequence );
	}
}


//-----------------------------------------------------------------------------
// Response system stuff
//-----------------------------------------------------------------------------
IResponseSystem *CRagdollProp::GetResponseSystem()
{
	extern IResponseSystem *g_pResponseSystem;

	// Just use the general NPC response system; we often come from NPCs after all
	return g_pResponseSystem;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::ModifyOrAppendCriteria( AI_CriteriaSet& set )
{
	BaseClass::ModifyOrAppendCriteria( set );

	if ( m_strSourceClassName != NULL_STRING )
	{
		set.RemoveCriteria( "classname" );
		set.AppendCriteria( "classname", STRING(m_strSourceClassName) );
		set.AppendCriteria( "ragdoll", "1" );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::OnPhysGunPickup( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason )
{
	m_hPhysicsAttacker = pPhysGunUser;
	m_flLastPhysicsInfluenceTime = gpGlobals->curtime;

	// Clear out the classname if we've been physgunned before
	// so that the screams, etc. don't happen. Simulate that the first
	// major punt or throw has been enough to kill him.
	if ( m_bHasBeenPhysgunned )
	{
		m_strSourceClassName = NULL_STRING;
	}
	m_bHasBeenPhysgunned = true;

	if( HasPhysgunInteraction( "onpickup", "boogie" ) )
	{
		if ( reason == PUNTED_BY_CANNON )
		{
			CRagdollBoogie::Create( this, 150, gpGlobals->curtime, 3.0f, SF_RAGDOLL_BOOGIE_ELECTRICAL );
		}
		else
		{
			CRagdollBoogie::Create( this, 150, gpGlobals->curtime, 2.0f, 0.0f );
		}
	}

	if ( HasSpawnFlags( SF_RAGDOLLPROP_USE_LRU_RETIREMENT ) )
	{
		s_RagdollLRU.MoveToTopOfLRU( this );
	}

	if ( !HasSpawnFlags( SF_PHYSPROP_ENABLE_ON_PHYSCANNON ) )
		return;

	ragdoll_t *pRagdollPhys = GetRagdoll( );
	for ( int j = 0; j < pRagdollPhys->listCount; ++j )
	{
		pRagdollPhys->list[j].pObject->Wake();
		pRagdollPhys->list[j].pObject->EnableMotion( true );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::OnPhysGunDrop( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason )
{
	CDefaultPlayerPickupVPhysics::OnPhysGunDrop( pPhysGunUser, Reason );
	m_hPhysicsAttacker = pPhysGunUser;
	m_flLastPhysicsInfluenceTime = gpGlobals->curtime;

	if( HasPhysgunInteraction( "onpickup", "boogie" ) )
	{
		CRagdollBoogie::Create( this, 150, gpGlobals->curtime, 3.0f, SF_RAGDOLL_BOOGIE_ELECTRICAL );
	}

	if ( HasSpawnFlags( SF_RAGDOLLPROP_USE_LRU_RETIREMENT ) )
	{
		s_RagdollLRU.MoveToTopOfLRU( this );
	}

	// Make sure it's interactive debris for at most 5 seconds
	if ( GetCollisionGroup() == COLLISION_GROUP_INTERACTIVE_DEBRIS )
	{
		SetContextThink( &CRagdollProp::SetDebrisThink, gpGlobals->curtime + 5, s_pDebrisContext );
	}

	if ( Reason != LAUNCHED_BY_CANNON )
		return;

	if( HasPhysgunInteraction( "onlaunch", "spin_zaxis" ) )
	{
		Vector vecAverageCenter( 0, 0, 0 );

		// Get the average position, apply forces to produce a spin
		int j;
		ragdoll_t *pRagdollPhys = GetRagdoll( );
		for ( j = 0; j < pRagdollPhys->listCount; ++j )
		{
			Vector vecCenter;
			pRagdollPhys->list[j].pObject->GetPosition( &vecCenter, NULL );
			vecAverageCenter += vecCenter;
		}

		vecAverageCenter /= pRagdollPhys->listCount;

		Vector vecZAxis( 0, 0, 1 );
		for ( j = 0; j < pRagdollPhys->listCount; ++j )
		{
			Vector vecDelta;
			pRagdollPhys->list[j].pObject->GetPosition( &vecDelta, NULL );
			vecDelta -= vecAverageCenter;

			Vector vecDir;
			CrossProduct( vecZAxis, vecDelta, vecDir );
			vecDir *= 100;
			pRagdollPhys->list[j].pObject->AddVelocity( &vecDir, NULL );
		}
	}

	PhysSetGameFlags( VPhysicsGetObject(), FVPHYSICS_WAS_THROWN );
	m_bFirstCollisionAfterLaunch = true;
}


//-----------------------------------------------------------------------------
// Physics attacker
//-----------------------------------------------------------------------------
CBasePlayer *CRagdollProp::HasPhysicsAttacker( float dt )
{
	if (gpGlobals->curtime - dt <= m_flLastPhysicsInfluenceTime)
	{
		return m_hPhysicsAttacker;
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::VPhysicsCollision( int index, gamevcollisionevent_t *pEvent )
{
	BaseClass::VPhysicsCollision( index, pEvent );

	CBaseEntity *pHitEntity = pEvent->pEntities[!index];
	if ( pHitEntity == this )
		return;

	// Don't take physics damage from whoever's holding him with the physcannon.
	if ( VPhysicsGetObject() && (VPhysicsGetObject()->GetGameFlags() & FVPHYSICS_PLAYER_HELD) )
	{
		if ( pHitEntity && (pHitEntity == HasPhysicsAttacker( FLT_MAX )) )
			return;
	}

	// Don't bother taking damage from the physics attacker
	if ( pHitEntity && HasPhysicsAttacker( 0.5f ) == pHitEntity )
		return;

	if( m_bFirstCollisionAfterLaunch )
	{
		HandleFirstCollisionInteractions( index, pEvent );
	}
	
	if ( m_takedamage != DAMAGE_NO )
	{
		int damageType = 0;
		float damage = CalculateDefaultPhysicsDamage( index, pEvent, 1.0f, true, damageType );
		if ( damage > 0 )
		{
			// Take extra damage after we're punted by the physcannon
			if ( m_bFirstCollisionAfterLaunch )
			{
				damage *= 10;
			}

			CBaseEntity *pHitEntity = pEvent->pEntities[!index];
			if ( !pHitEntity )
			{
				// hit world
				pHitEntity = GetContainingEntity( INDEXENT(0) );
			}
			Vector damagePos;
			pEvent->pInternalData->GetContactPoint( damagePos );
			Vector damageForce = pEvent->postVelocity[index] * pEvent->pObjects[index]->GetMass();
			if ( damageForce == vec3_origin )
			{
				// This can happen if this entity is motion disabled, and can't move.
				// Use the velocity of the entity that hit us instead.
				damageForce = pEvent->postVelocity[!index] * pEvent->pObjects[!index]->GetMass();
			}

			// FIXME: this doesn't pass in who is responsible if some other entity "caused" this collision
			PhysCallbackDamage( this, CTakeDamageInfo( pHitEntity, pHitEntity, damageForce, damagePos, damage, damageType ), *pEvent, index );
		}
	}

	if ( m_bFirstCollisionAfterLaunch )
	{
		// Setup the think function to remove the flags
		SetThink( &CRagdollProp::ClearFlagsThink );
		SetNextThink( gpGlobals->curtime );
	}
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool CRagdollProp::HasPhysgunInteraction( const char *pszKeyName, const char *pszValue )
{
	KeyValues *modelKeyValues = new KeyValues("");
	if ( modelKeyValues->LoadFromBuffer( modelinfo->GetModelName( GetModel() ), modelinfo->GetModelKeyValueText( GetModel() ) ) )
	{
		KeyValues *pkvPropData = modelKeyValues->FindKey("physgun_interactions");
		if ( pkvPropData )
		{
			char const *pszBase = pkvPropData->GetString( pszKeyName );

			if ( pszBase && pszBase[0] && !stricmp( pszBase, pszValue ) )
			{
				modelKeyValues->deleteThis();
				return true;
			}
		}
	}

	modelKeyValues->deleteThis();
	return false;
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CRagdollProp::HandleFirstCollisionInteractions( int index, gamevcollisionevent_t *pEvent )
{
	IPhysicsObject *pObj = VPhysicsGetObject();
	if ( !pObj)
		return;

	if( HasPhysgunInteraction( "onfirstimpact", "break" ) )
	{
		// Looks like it's best to break by having the object damage itself. 
		CTakeDamageInfo info;

		info.SetDamage( m_iHealth );
		info.SetAttacker( this );
		info.SetInflictor( this );
		info.SetDamageType( DMG_GENERIC );

		Vector vecPosition;
		Vector vecVelocity;

		VPhysicsGetObject()->GetVelocity( &vecVelocity, NULL );
		VPhysicsGetObject()->GetPosition( &vecPosition, NULL );

		info.SetDamageForce( vecVelocity );
		info.SetDamagePosition( vecPosition );

		TakeDamage( info );
		return;
	}

	if( HasPhysgunInteraction( "onfirstimpact", "paintsplat" ) )
	{
		IPhysicsObject *pObj = VPhysicsGetObject();
 
		Vector vecPos;
		pObj->GetPosition( &vecPos, NULL );
 
		trace_t tr;
		UTIL_TraceLine( vecPos, vecPos + pEvent->preVelocity[0] * 1.5, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

		switch( random->RandomInt( 1, 3 ) )
		{
		case 1:
			UTIL_DecalTrace( &tr, "PaintSplatBlue" );
			break;

		case 2:
			UTIL_DecalTrace( &tr, "PaintSplatGreen" );
			break;

		case 3:
			UTIL_DecalTrace( &tr, "PaintSplatPink" );
			break;
		}
	}

	bool bAlienBloodSplat = HasPhysgunInteraction( "onfirstimpact", "alienbloodsplat" );
	if( bAlienBloodSplat || HasPhysgunInteraction( "onfirstimpact", "bloodsplat" ) )
	{
		IPhysicsObject *pObj = VPhysicsGetObject();
 
		Vector vecPos;
		pObj->GetPosition( &vecPos, NULL );
 
		trace_t tr;
		UTIL_TraceLine( vecPos, vecPos + pEvent->preVelocity[0] * 1.5, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

		UTIL_BloodDecalTrace( &tr, bAlienBloodSplat ? BLOOD_COLOR_GREEN : BLOOD_COLOR_RED );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CRagdollProp::ClearFlagsThink( void )
{
	PhysClearGameFlags( VPhysicsGetObject(), FVPHYSICS_WAS_THROWN );
	m_bFirstCollisionAfterLaunch = false;
	SetThink( NULL );
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
AngularImpulse CRagdollProp::PhysGunLaunchAngularImpulse()
{
	if( HasPhysgunInteraction( "onlaunch", "spin_zaxis" ) )
	{
		// Don't add in random angular impulse if this object is supposed to spin in a specific way.
		AngularImpulse ang( 0, 0, 0 );
		return ang;
	}

	return CDefaultPlayerPickupVPhysics::PhysGunLaunchAngularImpulse();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : activity - 
//-----------------------------------------------------------------------------
void CRagdollProp::SetOverlaySequence( Activity activity )
{
	int seq = SelectWeightedSequence( activity );
	if ( seq < 0 )
	{
		m_nOverlaySequence = -1;
	}
	else
	{
		m_nOverlaySequence = seq;
	}
}

void CRagdollProp::InitRagdoll( const Vector &forceVector, int forceBone, const Vector &forcePos, matrix3x4_t *pPrevBones, matrix3x4_t *pBoneToWorld, float dt, int collisionGroup, bool activateRagdoll, bool bWakeRagdoll )
{
	SetCollisionGroup( collisionGroup );

	// Make sure it's interactive debris for at most 5 seconds
	if ( collisionGroup == COLLISION_GROUP_INTERACTIVE_DEBRIS )
	{
		SetContextThink( &CRagdollProp::SetDebrisThink, gpGlobals->curtime + 5, s_pDebrisContext );
	}

	SetMoveType( MOVETYPE_VPHYSICS );
	SetSolid( SOLID_VPHYSICS );
	AddSolidFlags( FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
	m_takedamage = DAMAGE_EVENTS_ONLY;

	ragdollparams_t params;
	params.pGameData = static_cast<void *>( static_cast<CBaseEntity *>(this) );
	params.modelIndex = GetModelIndex();
	params.pCollide = modelinfo->GetVCollide( params.modelIndex );
	params.pStudioHdr = GetModelPtr();
	params.forceVector = forceVector;
	params.forceBoneIndex = forceBone;
	params.forcePosition = forcePos;
	params.pCurrentBones = pBoneToWorld;
	#ifdef TERROR
    params.jointFrictionScale = ( IsSurvivorFallRagdoll( this ) || FClassnameIs( this, "survivor_corpse_ragdoll" ) ) ? 0.36f : 1.0f;
#else
    params.jointFrictionScale = 1.0;
#endif
	params.allowStretch = HasSpawnFlags(SF_RAGDOLLPROP_ALLOW_STRETCH);
#ifdef TERROR
	if ( !RagdollCreate( m_ragdoll, params, physenv ) || !m_ragdoll.list[0].pObject )
		return;
#else
	RagdollCreate( m_ragdoll, params, physenv );
#endif
	RagdollApplyAnimationAsVelocity( m_ragdoll, pPrevBones, pBoneToWorld, dt );
	if ( m_anglesOverrideString != NULL_STRING && Q_strlen(m_anglesOverrideString.ToCStr()) > 0 )
	{
		char szToken[2048];
		const char *pStr = nexttoken(szToken, STRING(m_anglesOverrideString), ',');
		// anglesOverride is index,angles,index,angles (e.g. "1, 22.5 123.0 0.0, 2, 0 0 0, 3, 0 0 180.0")
		while ( szToken[0] != 0 )
		{
			int objectIndex = atoi(szToken);
			// sanity check to make sure this token is an integer
			Assert( atof(szToken) == ((float)objectIndex) );
			pStr = nexttoken(szToken, pStr, ',');
			Assert( szToken[0] );
			if ( objectIndex >= m_ragdoll.listCount )
			{
				Warning("Bad ragdoll pose in entity %s, model (%s) at %s, model changed?\n", GetDebugName(), GetModelName().ToCStr(), VecToString(GetAbsOrigin()) );
			}
			else if ( szToken[0] != 0 )
			{
				QAngle angles;
				Assert( objectIndex >= 0 && objectIndex < RAGDOLL_MAX_ELEMENTS );
				UTIL_StringToVector( angles.Base(), szToken );
				int boneIndex = m_ragdoll.boneIndex[objectIndex];
				AngleMatrix( angles, pBoneToWorld[boneIndex] );
				const ragdollelement_t &element = m_ragdoll.list[objectIndex];
				Vector out;
				if ( element.parentIndex >= 0 )
				{
					int parentBoneIndex = m_ragdoll.boneIndex[element.parentIndex];
					VectorTransform( element.originParentSpace, pBoneToWorld[parentBoneIndex], out );
				}
				else
				{
					out = GetAbsOrigin();
				}
				MatrixSetColumn( out, 3, pBoneToWorld[boneIndex] );
				element.pObject->SetPositionMatrix( pBoneToWorld[boneIndex], true );
			}
			pStr = nexttoken(szToken, pStr, ',');
		}
	}

	if ( activateRagdoll )
	{
		MEM_ALLOC_CREDIT();
		RagdollActivate( m_ragdoll, params.pCollide, GetModelIndex(), NULL, bWakeRagdoll );
	}

	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if( m_ragdoll.list[i].pObject )
		{
			UpdateNetworkDataFromVPhysics( m_ragdoll.list[i].pObject, i );
			g_pPhysSaveRestoreManager->AssociateModel( m_ragdoll.list[i].pObject, GetModelIndex() );
			if( m_ragdoll.list[i].pActor )
			{
				Physics2::Bbox_t bbox;
				m_ragdoll.list[i].pActor->GetLocalBbox( bbox );
				m_ragdollMins[i] = bbox.mins.AsVector3D();
				m_ragdollMaxs[i] = bbox.maxs.AsVector3D();
			}
			else
			{
				physcollision->CollideGetAABB( &m_ragdollMins[i], &m_ragdollMaxs[i], m_ragdoll.list[i].pObject->GetCollide(), vec3_origin, vec3_angle );
			}
		}
	}
	VPhysicsSetObject( m_ragdoll.list[0].pObject );

	CalcRagdollSize();
}

void CRagdollProp::SetDebrisThink()
{
	SetCollisionGroup( COLLISION_GROUP_DEBRIS );
	RecheckCollisionFilter();
}

void CRagdollProp::SetDamageEntity( CBaseEntity *pEntity )
{
	// Damage passing
	m_hDamageEntity = pEntity;

	// Set our takedamage to match it
	if ( pEntity )
	{
		m_takedamage = pEntity->m_takedamage;
	}
	else
	{
		m_takedamage = DAMAGE_EVENTS_ONLY;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int	CRagdollProp::OnTakeDamage( const CTakeDamageInfo &info )
{
	// If we have a damage entity, we want to pass damage to it. Add the
	// Never Ragdoll flag, on the assumption that if the entity dies, we'll
	// actually be taking the role of its ragdoll.
	if ( m_hDamageEntity.Get() )
	{
		CTakeDamageInfo subInfo = info;
		subInfo.AddDamageType( DMG_REMOVENORAGDOLL );
		return m_hDamageEntity->OnTakeDamage( subInfo );
	}

	return BaseClass::OnTakeDamage( info );
}

//-----------------------------------------------------------------------------
// Purpose: Force all the ragdoll's bone's physics objects to recheck their collision filters
//-----------------------------------------------------------------------------
void CRagdollProp::RecheckCollisionFilter( void )
{
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( m_ragdoll.list[i].pObject )
			m_ragdoll.list[i].pObject->RecheckCollisionFilter();
	}
}


void CRagdollProp::TraceAttack( const CTakeDamageInfo &info, const Vector &dir, trace_t *ptr )
{
	if ( ptr->physicsbone >= 0 && ptr->physicsbone < m_ragdoll.listCount )
	{
		VPhysicsSwapObject( m_ragdoll.list[ptr->physicsbone].pObject );
	}
	BaseClass::TraceAttack( info, dir, ptr );
}

void CRagdollProp::SetupBones( matrix3x4_t *pBoneToWorld, int boneMask )
{
	// no ragdoll, fall through to base class 
	if ( !m_ragdoll.listCount )
	{
		BaseClass::SetupBones( pBoneToWorld, boneMask );
		return;
	}

	// Not really ideal, but it'll work for now
	UpdateModelScale();

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pStudioHdr = GetModelPtr( );
	if ( !pStudioHdr || !pBoneToWorld || pStudioHdr->numbones() > MAXSTUDIOBONES )
		return;
	bool sim[MAXSTUDIOBONES];
	memset( sim, 0, sizeof( sim ) );

	int i;

	// CBoneAccessor requires aligned matrices; the caller's output need not be aligned.
	matrix3x4a_t alignedBones[MAXSTUDIOBONES];
	CBoneAccessor boneaccessor( alignedBones );
	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		// during restore this may be NULL
		if ( !m_ragdoll.list[i].pObject || m_ragdoll.boneIndex[i] < 0 || m_ragdoll.boneIndex[i] >= pStudioHdr->numbones() )
			continue;

		if ( RagdollGetBoneMatrix( m_ragdoll, boneaccessor, i, pStudioHdr->numbones() ) )
		{
			pBoneToWorld[m_ragdoll.boneIndex[i]] = alignedBones[m_ragdoll.boneIndex[i]];
			sim[m_ragdoll.boneIndex[i]] = true;
		}
	}

	const mstudiobone_t *pbones = pStudioHdr->pBone( 0 );
	for ( i = 0; i < pStudioHdr->numbones(); i++ )
	{
		if ( sim[i] )
			continue;
		
		// Build the whole parent chain in scratch storage even if a parent is
		// outside the requested mask. A root (parent == -1) uses entity space.
		matrix3x4_t matBoneLocal;
		AngleMatrix( pbones[i].rot, pbones[i].pos, matBoneLocal );
		const int parent = pbones[i].parent;
		if ( parent >= 0 && parent < i )
			ConcatTransforms( alignedBones[parent], matBoneLocal, alignedBones[i] );
		else
			ConcatTransforms( EntityToWorldTransform(), matBoneLocal, alignedBones[i] );
		if ( pStudioHdr->boneFlags(i) & boneMask )
			pBoneToWorld[i] = alignedBones[i];
	}
}


class CPhysics2SingleActor: public IPhysics2ActorArray
{
public:
	CPhysics2SingleActor(IPhysics2Actor *pActor) : m_pActor(pActor){}
	IPhysics2Actor *m_pActor;

	virtual const IPhysics2Actor *GetPhysics2Actor( uint nActor )const
	{
		return nActor == 0 ? m_pActor : NULL ;
	}
	
	virtual uint GetPhysics2ActorCount() const
	{
		return 1;
	}

	virtual float GetBoundingRadius() const  { return m_pActor->GetBoundingRadius(); }
	virtual int GetDebugIndex()const {return 0;}
};


bool CRagdollProp::TestCollision( const Ray_t &ray, unsigned int mask, trace_t& trace )
{
#if 0
	// PERFORMANCE: Use hitboxes for rays instead of vcollides if this is a performance problem
	if ( ray.m_IsRay )
	{
		return BaseClass::TestCollision( ray, mask, trace );
	}
#endif

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pStudioHdr = GetModelPtr( );
	if (!pStudioHdr)
		return false;

	// Just iterate all of the elements and trace the box against each one.
	// NOTE: This is pretty expensive for small/dense characters
	trace_t tr;
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		Vector position;
		QAngle angles;

		if( m_ragdoll.list[i].pObject )
		{
			m_ragdoll.list[i].pObject->GetPosition( &position, &angles );
#if defined( TERROR ) && defined( TERROR_PHYSICS2_NATIVE )
			if( m_ragdoll.list[i].pActor )
			{
				CPhysics2SingleActor singleActor( m_ragdoll.list[i].pActor );
				physcollision->TraceBox( ray, &singleActor, position, angles, &tr );
			}
			else
#endif
			{
				const CPhysCollide *pCollide = m_ragdoll.list[i].pObject->GetCollide();
				if ( !pCollide )
					continue;
				physcollision->TraceBox( ray, pCollide, position, angles, &tr );
			}

			if ( tr.fraction < trace.fraction )
			{
				tr.physicsbone = i;
				tr.surface.surfaceProps = m_ragdoll.list[i].pObject->GetMaterialIndex();
				trace = tr;
			}
		}
		else
		{
			DevWarning("Bogus object in Ragdoll Prop's ragdoll list!\n");
		}
	}

	if ( trace.fraction >= 1 )
	{
		return false;
	}

	return true;
}


void CRagdollProp::Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity )
{
	if( !m_ragdoll.list[0].pObject )
	{
		ExecuteOnce( Warning("CRagdollProp::Teleport( ) for ragdoll without root object\n" ) );
		return;
	}
	// newAngles is a relative transform for the entity
	// But a ragdoll entity has identity orientation by design
	// so we compute a relative transform here based on the previous transform
	matrix3x4_t startMatrixInv;
	MatrixInvert( EntityToWorldTransform(), startMatrixInv );
	matrix3x4_t endMatrix;
	MatrixCopy( EntityToWorldTransform(), endMatrix );
	if ( newAngles )
	{
		AngleMatrix( *newAngles, endMatrix );
	}
	if ( newPosition )
	{
		PositionMatrix( *newPosition, endMatrix );
	}
	// now endMatrix is the refernce matrix for the entity at the target position
	matrix3x4_t xform;
	ConcatTransforms( endMatrix, startMatrixInv, xform );
	// now xform is the relative transform the entity must undergo

	// we need to call the base class and it will teleport our vphysics object, 
	// so set object 0 up and compute the origin/angles for its new position (base implementation has side effects)
	VPhysicsSwapObject( m_ragdoll.list[0].pObject );
	matrix3x4_t obj0source, obj0Target;
	m_ragdoll.list[0].pObject->GetPositionMatrix( &obj0source );
	ConcatTransforms( xform, obj0source, obj0Target );
	Vector obj0Pos;
	QAngle obj0Angles;
	MatrixAngles( obj0Target, obj0Angles, obj0Pos );
	BaseClass::Teleport( &obj0Pos, &obj0Angles, newVelocity );
	
	for ( int i = 1; i < m_ragdoll.listCount; i++ )
	{
		matrix3x4_t matrix, newMatrix;
		if( m_ragdoll.list[i].pObject )
		{
			m_ragdoll.list[i].pObject->GetPositionMatrix( &matrix );
			ConcatTransforms( xform, matrix, newMatrix );
			m_ragdoll.list[i].pObject->SetPositionMatrix( newMatrix, true );
			UpdateNetworkDataFromVPhysics( m_ragdoll.list[i].pObject, i );
		}
	}
	// fixup/relink object 0
	UpdateNetworkDataFromVPhysics( m_ragdoll.list[0].pObject, 0 );
}

void CRagdollProp::VPhysicsUpdate( IPhysicsObject *pPhysics )
{
	if ( !m_ragdoll.listCount || !m_ragdoll.list[0].pObject )
		return;
	if ( m_lastUpdateTickCount == (unsigned int)gpGlobals->tickcount )
		return;
	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr || pStudioHdr->numbones() > MAXSTUDIOBONES )
		return;

	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( m_ragdoll.list[i].pObject )
			m_ragdoll.list[i].pObject->GetPositionMatrix( &m_ragdoll.list[i].m_xform );
	}
	m_lastUpdateTickCount = gpGlobals->tickcount;
	//NetworkStateChanged();

	matrix3x4a_t boneToWorld[MAXSTUDIOBONES];
	QAngle angles;
	Vector surroundingMins, surroundingMaxs;

	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		CBoneAccessor boneaccessor( boneToWorld );
		if ( RagdollGetBoneMatrix( m_ragdoll, boneaccessor, i, pStudioHdr->numbones() ) )
		{
			Vector vNewPos;
			MatrixAngles( boneToWorld[m_ragdoll.boneIndex[i]], angles, vNewPos );
			m_ragPos.Set( i, vNewPos );
			m_ragAngles.Set( i, angles );
		}
		else
		{
			m_ragPos.GetForModify(i).Init();
			m_ragAngles.GetForModify(i).Init();
		}
	}

	// BUGBUG: Use the ragdollmins/maxs to do this instead of the collides
	m_allAsleep = RagdollIsAsleep( m_ragdoll );

	// Don't scream after you've come to rest
	if ( m_allAsleep )
	{
		m_strSourceClassName = NULL_STRING;
	}
	else
	{
		if ( m_ragdoll.pGroup && m_ragdoll.pGroup->IsInErrorState() )
		{
			RagdollSolveSeparation( m_ragdoll, this );
		}
	}
	
	// Interactive debris converts back to debris when it comes to rest
	if ( m_allAsleep && GetCollisionGroup() == COLLISION_GROUP_INTERACTIVE_DEBRIS )
	{
		SetCollisionGroup( COLLISION_GROUP_DEBRIS );
		RecheckCollisionFilter();
		SetContextThink( NULL, gpGlobals->curtime, s_pDebrisContext );
	}

	Vector vecFullMins, vecFullMaxs;
	vecFullMins = m_ragPos[0];
	vecFullMaxs = m_ragPos[0];
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		Vector mins, maxs;
		matrix3x4_t update;
		if ( !m_ragdoll.list[i].pObject )
		{
			m_ragdollMins[i].Init();
			m_ragdollMaxs[i].Init();
			continue;
		}
		TransformAABB( m_ragdoll.list[i].m_xform, m_ragdollMins[i], m_ragdollMaxs[i], mins, maxs );
		for ( int j = 0; j < 3; j++ )
		{
			if ( mins[j] < vecFullMins[j] )
			{
				vecFullMins[j] = mins[j];
			}
			if ( maxs[j] > vecFullMaxs[j] )
			{
				vecFullMaxs[j] = maxs[j];
			}
		}
	}

	SetAbsOrigin( m_ragPos[0] );
	SetAbsAngles( vec3_angle );
	const Vector &vecOrigin = CollisionProp()->GetCollisionOrigin();
	CollisionProp()->AddSolidFlags( FSOLID_FORCE_WORLD_ALIGNED );
	CollisionProp()->SetSurroundingBoundsType( USE_COLLISION_BOUNDS_NEVER_VPHYSICS );
	SetCollisionBounds( vecFullMins - vecOrigin, vecFullMaxs - vecOrigin );
	CollisionProp()->MarkSurroundingBoundsDirty();

	PhysicsTouchTriggers();
}

int CRagdollProp::VPhysicsGetObjectList( IPhysicsObject **pList, int listMax )
{
	int nCount = MIN( listMax, m_ragdoll.listCount ), nTotal = 0;
	for ( int i = 0; i < nCount; i++ )
	{
		if( IPhysicsObject *pObject = m_ragdoll.list[i].pObject )		
		{
			pList[nTotal++] = pObject;
		}
	}

	return nTotal;
}

void CRagdollProp::UpdateNetworkDataFromVPhysics( IPhysicsObject *pPhysics, int index )
{
	Assert(index < m_ragdoll.listCount);

	QAngle angles;
	Vector vPos;
	if( m_ragdoll.list[index].pObject )
	{
		m_ragdoll.list[index].pObject->GetPosition( &vPos, &angles );
		m_ragPos.Set( index, vPos );
		m_ragAngles.Set( index, angles );

		// move/relink if root moved
		if ( index == 0 )
		{
			SetAbsOrigin( m_ragPos[0] );
			PhysicsTouchTriggers();
		}
	}
}


//-----------------------------------------------------------------------------
// Fade out due to the LRU telling it do
//-----------------------------------------------------------------------------
#define FADE_OUT_LENGTH 0.5f

void CRagdollProp::FadeOut( float flDelay, float fadeTime ) 
{
	if ( IsFading() )
		return;

	m_flFadeTime = ( fadeTime == -1 ) ? FADE_OUT_LENGTH : fadeTime;

	m_flFadeOutStartTime = gpGlobals->curtime + flDelay;
	SetGlobalFadeScale( 0 );
	SetContextThink( &CRagdollProp::FadeOutThink, gpGlobals->curtime + flDelay + 0.01f, s_pFadeOutContext );
}

bool CRagdollProp::IsFading()
{
	return ( GetNextThink( s_pFadeOutContext ) >= gpGlobals->curtime );
}

void CRagdollProp::FadeOutThink(void) 
{
	float dt = gpGlobals->curtime - m_flFadeOutStartTime;
	if ( dt < 0 )
	{
		SetContextThink( &CRagdollProp::FadeOutThink, gpGlobals->curtime + 0.1, s_pFadeOutContext );
	}
	else if ( dt < m_flFadeTime )
	{
		float alpha = 1.0f - dt / m_flFadeTime;
		int nFade = (int)(alpha * 255.0f);
		m_nRenderMode = kRenderTransTexture;
		SetRenderAlpha( nFade );
		NetworkStateChanged();
		SetContextThink( &CRagdollProp::FadeOutThink, gpGlobals->curtime + TICK_INTERVAL, s_pFadeOutContext );
	}
	else
	{
		// Necessary to cause it to do the appropriate death cleanup
		// Yeah, the player may have nothing to do with it, but
		// passing NULL to TakeDamage causes bad things to happen
		CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
		CTakeDamageInfo info( pPlayer, pPlayer, 10000.0, DMG_GENERIC );
		TakeDamage( info );
		UTIL_Remove( this );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Draw any debug text overlays
// Output : Current text offset from the top
//-----------------------------------------------------------------------------
int CRagdollProp::DrawDebugTextOverlays(void) 
{
	int text_offset = BaseClass::DrawDebugTextOverlays();

	if (m_debugOverlays & OVERLAY_TEXT_BIT) 
	{
		if (m_ragdoll.listCount)
		{
			float mass = 0;
			for ( int i = 0; i < m_ragdoll.listCount; i++ )
			{
				if ( m_ragdoll.list[i].pObject != NULL )
				{
					mass += m_ragdoll.list[i].pObject->GetMass();
				}
			}

			char tempstr[512];
			Q_snprintf(tempstr, sizeof(tempstr),"Mass: %.2f kg / %.2f lb (%s)", mass, kg2lbs(mass), GetMassEquivalent(mass) );
			EntityText( text_offset, tempstr, 0);
			text_offset++;
		}
	}

	return text_offset;
}

void CRagdollProp::DrawDebugGeometryOverlays() 
{
	if (m_debugOverlays & OVERLAY_BBOX_BIT) 
	{
		DrawServerHitboxes();
	}
	if (m_debugOverlays & OVERLAY_PIVOT_BIT)
	{
		for ( int i = 0; i < m_ragdoll.listCount; i++ )
		{
			if ( m_ragdoll.list[i].pObject )
			{
				float mass = m_ragdoll.list[i].pObject->GetMass();
				Vector pos;
				m_ragdoll.list[i].pObject->GetPosition( &pos, NULL );
				CFmtStr str("mass %.1f", mass );
				NDebugOverlay::EntityTextAtPosition( pos, 0, str.Access(), 0, 0, 255, 0, 255 );
			}
		}
	} 
	BaseClass::DrawDebugGeometryOverlays();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pOther - 
//-----------------------------------------------------------------------------
void CRagdollProp::SetUnragdoll( CBaseAnimating *pOther )
{
	m_hUnragdoll = pOther;
}

//===============================================================================================================
// RagdollPropAttached
//===============================================================================================================
class CRagdollPropAttached : public CRagdollProp
{
	DECLARE_CLASS( CRagdollPropAttached, CRagdollProp );
public:

	CRagdollPropAttached()
	{
		m_bShouldDetach = false;
	}

	~CRagdollPropAttached()
	{
		physenv->DestroyConstraint( m_pAttachConstraint );
		m_pAttachConstraint = NULL;
	}

	void InitRagdollAttached( IPhysicsObject *pAttached, const Vector &forceVector, int forceBone, matrix3x4_t *pPrevBones, matrix3x4_t *pBoneToWorld, float dt, int collisionGroup, CBaseAnimating *pFollow, int boneIndexRoot, const Vector &boneLocalOrigin, int parentBoneAttach, const Vector &worldAttachOrigin );
	void DetachOnNextUpdate();
	void VPhysicsUpdate( IPhysicsObject *pPhysics );

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:
	void Detach();
	CNetworkVar( int, m_boneIndexAttached );
	CNetworkVar( int, m_ragdollAttachedObjectIndex );
	CNetworkVector( m_attachmentPointBoneSpace );
	CNetworkVector( m_attachmentPointRagdollSpace );
	bool		m_bShouldDetach;
	IPhysicsConstraint	*m_pAttachConstraint;
};

LINK_ENTITY_TO_CLASS( prop_ragdoll_attached, CRagdollPropAttached );
EXTERN_SEND_TABLE(DT_Ragdoll_Attached)

IMPLEMENT_SERVERCLASS_ST(CRagdollPropAttached, DT_Ragdoll_Attached)
	SendPropInt( SENDINFO( m_boneIndexAttached ), MAXSTUDIOBONEBITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_ragdollAttachedObjectIndex ), RAGDOLL_INDEX_BITS, SPROP_UNSIGNED ),
	SendPropVector(SENDINFO(m_attachmentPointBoneSpace), -1,  SPROP_COORD ),
	SendPropVector(SENDINFO(m_attachmentPointRagdollSpace), -1,  SPROP_COORD ),
END_SEND_TABLE()

BEGIN_DATADESC(CRagdollPropAttached)
	DEFINE_FIELD( m_boneIndexAttached,	FIELD_INTEGER ),
	DEFINE_FIELD( m_ragdollAttachedObjectIndex, FIELD_INTEGER ),
	DEFINE_FIELD( m_attachmentPointBoneSpace,	FIELD_VECTOR ),
	DEFINE_FIELD( m_attachmentPointRagdollSpace, FIELD_VECTOR ),
	DEFINE_FIELD( m_bShouldDetach, FIELD_BOOLEAN ),
	DEFINE_PHYSPTR( m_pAttachConstraint ),
END_DATADESC()


static void SyncAnimatingWithPhysics( CBaseAnimating *pAnimating )
{
	IPhysicsObject *pPhysics = pAnimating->VPhysicsGetObject();
	if ( pPhysics )
	{
		Vector pos;
		pPhysics->GetShadowPosition( &pos, NULL );
		pAnimating->SetAbsOrigin( pos );
	}
}

	
CBaseAnimating *CreateServerRagdollSubmodel( CBaseAnimating *pOwner, const char *pModelName, const Vector &position, const QAngle &angles, int collisionGroup )
{
	CRagdollProp *pRagdoll = (CRagdollProp *)CBaseEntity::CreateNoSpawn( "prop_ragdoll", position, angles, pOwner );
	pRagdoll->SetModelName( AllocPooledString( pModelName ) );
	pRagdoll->SetModel( STRING(pRagdoll->GetModelName()) );
	matrix3x4_t pBoneToWorld[MAXSTUDIOBONES], pBoneToWorldNext[MAXSTUDIOBONES];
	pRagdoll->ResetSequence( 0 );

	// let bone merging do the work of copying everything over for us
	pRagdoll->SetParent( pOwner );
	pRagdoll->SetupBones( pBoneToWorld, BONE_USED_BY_ANYTHING );
	// HACKHACK: don't want this parent anymore
	pRagdoll->SetParent( NULL );

	memcpy( pBoneToWorldNext, pBoneToWorld, sizeof(pBoneToWorld) );

	pRagdoll->InitRagdoll( vec3_origin, -1, vec3_origin, pBoneToWorld, pBoneToWorldNext, 0.1, collisionGroup, true );
	return pRagdoll;
}


#ifdef TERROR
namespace
{
Quaternion SurvivorFallRotation( IPhysicsObject *object )
{
	matrix3x4_t matrix;
	object->GetPositionMatrix( &matrix );
	Quaternion orientation;
	MatrixQuaternion( matrix, orientation );
	return orientation;
}

struct SurvivorFallReflex
{
	const char *bone;
	const char *fallbackBone;
	float reach;
	float spread;
	float brace;
	float phase;
};

static const SurvivorFallReflex survivorFallReflexes[] = {
	{ "ValveBiped.Bip01_L_UpperArm", NULL, 56.0f, -32.0f, 58.0f, 0.2f },
	{ "ValveBiped.Bip01_R_UpperArm", NULL, 54.0f,  30.0f, 55.0f, 2.2f },
	{ "ValveBiped.Bip01_L_Forearm",  NULL, 32.0f,  -7.0f, -34.0f, 0.9f },
	{ "ValveBiped.Bip01_R_Forearm",  NULL, 32.0f,   7.0f, -34.0f, 2.9f },
	{ "ValveBiped.Bip01_L_Thigh",    NULL, 34.0f, -14.0f, -32.0f, 2.6f },
	{ "ValveBiped.Bip01_R_Thigh",    NULL, 36.0f,  14.0f, -32.0f, 0.5f },
	{ "ValveBiped.Bip01_L_Calf",     NULL, 30.0f,  -4.0f,  38.0f, 3.3f },
	{ "ValveBiped.Bip01_R_Calf",     NULL, 29.0f,   4.0f,  38.0f, 1.2f },
	{ "ValveBiped.Bip01_Spine2", "ValveBiped.Bip01_Spine1", 16.0f, 12.0f, 18.0f, 0.6f },
};

constexpr int SURVIVOR_FALL_JOINT_COUNT = ARRAYSIZE( survivorFallReflexes );

struct SurvivorFallJoint
{
	int objectIndex = -1;
	Quaternion rest;
	Vector bendAxis;
	Vector spreadAxis;
	Vector segmentLocal;
};

class CSurvivorFallBody : public CRagdollProp
{
	DECLARE_CLASS( CSurvivorFallBody, CRagdollProp );
public:
	int ObjectCaps() override { return FCAP_DONT_SAVE; }
	int UpdateTransmitState() override { return SetTransmitState( FL_EDICT_ALWAYS ); }
	bool Initialize( CBaseAnimating *player );
	bool UpdateFall( float &impactSpeed, float &contactDamage );
	bool UpdateLedgeGrip( Vector &hangPos, Vector &standPos, Vector &normal, Vector &gripPos, CBaseEntity *&support );
	bool HasPendingDamage() const
	{
		return ( m_impactTime >= 0.0f && !m_impactApplied ) || m_contactDamage > 0.0f || m_scrapeDamage >= 1.0f;
	}
	void ApplyLaunch( const Vector &velocity );
	void VPhysicsCollision( int index, gamevcollisionevent_t *event ) override;
	void VPhysicsUpdate( IPhysicsObject *object ) override
	{
		BaseClass::VPhysicsUpdate( object );
		SetSimulationTime( gpGlobals->curtime );
	}

private:
	void RegisterSupport( float speed );
	void SweepFloor( CTraceFilterSkipTwoEntities &filter, float elapsed );
	bool SampleSupportingContacts( float &scrapeSpeed );
	void DriveJoints( float interval, float effort, float age, bool landed );

	SurvivorFallJoint m_joints[SURVIVOR_FALL_JOINT_COUNT];
	Vector m_fallUpLocal;
	Vector m_fallForwardLocal;
	Vector m_previousPositions[RAGDOLL_MAX_ELEMENTS];
	float m_startTime = 0.0f;
	float m_lastUpdateTime = 0.0f;
	int m_updateTick = -1;
	float m_brace = 0.0f;
	float m_groundTime = -1.0f;
	float m_lastSupport = -1.0f;
	float m_impactTime = -1.0f;
	float m_impactSpeed = 0.0f;
	bool m_impactApplied = false;
	float m_contactDamage = 0.0f;
	float m_bodyMass = 0.0f;
	float m_scrapeDamage = 0.0f;
	float m_nextContactDamage = 0.0f;
	float m_gripStart = -1.0f;
	float m_gripStable = -1.0f;
	int m_gripTick = -1;
	int m_gripHand = -1;
	Vector m_gripPoint;
	Vector m_gripLocal;
	int m_wristObjects[2] = { -1, -1 };
	Vector m_wristLocal[2];
	Vector m_gripNormal;
	bool m_gripSpent = false;
};

bool CSurvivorFallBody::Initialize( CBaseAnimating *player )
{
	CStudioHdr *hdr = player->GetModelPtr();
	const vcollide_t *collide = modelinfo->GetVCollide( player->GetModelIndex() );
	if ( !hdr || hdr->numbones() <= 0 || hdr->numbones() > MAXSTUDIOBONES || !collide ||
	     !collide->pKeyValues || collide->solidCount <= 0 || collide->solidCount > RAGDOLL_MAX_ELEMENTS )
		return false;

	matrix3x4a_t pose[MAXSTUDIOBONES], previous[MAXSTUDIOBONES];
	const unsigned short oldFlags = player->GetBoneCacheFlags();
	player->SetBoneCacheFlags( BCF_NO_ANIMATION_SKIP );
	player->SetupBones( pose, BONE_USED_BY_ANYTHING );
	player->ClearBoneCacheFlags( BCF_NO_ANIMATION_SKIP );
	player->SetBoneCacheFlags( oldFlags );
	const float interval = TICK_INTERVAL;
	const Vector velocity = player->GetAbsVelocity();
	for ( int i = 0; i < hdr->numbones(); ++i )
	{
		previous[i] = pose[i];
		previous[i].SetOrigin( pose[i].GetOrigin() - velocity * interval );
	}
	CopyAnimationDataFrom( player );
	RemoveEffects( EF_NODRAW | EF_NOINTERP );
	SetOwnerEntity( player );
	ChangeTeam( player->GetTeamNumber() );
	AddEFlags( EFL_NO_DISSOLVE );
	InitRagdollAnimation();
	InitRagdoll( vec3_origin, -1, vec3_origin, previous, pose, interval, COLLISION_GROUP_DEBRIS, true );
	m_takedamage = DAMAGE_NO;
	DisableAutoFade();

	const ragdoll_t *body = GetRagdoll();
	if ( body->listCount <= 0 )
		return false;

	Vector spreadAxis, bendAxis;
	AngleVectors( QAngle( 0, player->GetAbsAngles().y, 0 ), &spreadAxis, &bendAxis, NULL );
	body->list[0].pObject->WorldToLocalVector( &m_fallUpLocal, Vector( 0, 0, 1 ) );
	body->list[0].pObject->WorldToLocalVector( &m_fallForwardLocal, spreadAxis );
	const float linearDamping = 0.0f, angularDamping = 0.6f;
	for ( int i = 0; i < body->listCount; ++i )
	{
		IPhysicsObject *piece = body->list[i].pObject;
		m_bodyMass += piece->GetMass();
		piece->GetPosition( &m_previousPositions[i], NULL );
		piece->EnableDrag( false );
		piece->SetDamping( &linearDamping, &angularDamping );
		PhysSetGameFlags( piece, FVPHYSICS_NO_IMPACT_DMG );
		piece->SetCallbackFlags( piece->GetCallbackFlags() & ~CALLBACK_GLOBAL_FRICTION );
	}
	for ( int i = 0; i < SURVIVOR_FALL_JOINT_COUNT; ++i )
	{
		SurvivorFallJoint &joint = m_joints[i];
		const SurvivorFallReflex &reflex = survivorFallReflexes[i];
		const int bone = LookupBone( reflex.bone );
		const int fallback = reflex.fallbackBone ? LookupBone( reflex.fallbackBone ) : -1;
		int index = -1;
		for ( int j = 0; j < body->listCount; ++j )
		{
			if ( body->boneIndex[j] == bone && bone >= 0 )
			{
				index = j;
				break;
			}
			if ( body->boneIndex[j] == fallback && fallback >= 0 )
				index = j;
		}
		if ( index < 0 )
			continue;
		const int parent = body->list[index].parentIndex;
		if ( parent < 0 || parent >= body->listCount )
			continue;
		IPhysicsObject *proximal = body->list[parent].pObject;
		const Quaternion parentOrientation = SurvivorFallRotation( proximal );
		const Quaternion jointOrientation = SurvivorFallRotation( body->list[index].pObject );
		QuaternionMult( QuaternionConjugate( parentOrientation ), jointOrientation, joint.rest );
		proximal->WorldToLocalVector( &joint.bendAxis, bendAxis );
		proximal->WorldToLocalVector( &joint.spreadAxis, spreadAxis );
		// Measure the anatomical segment in its collision object's coordinates.
		// This remains valid regardless of the animation at fall initiation.
		static const char *ends[] = {
		    "ValveBiped.Bip01_L_Forearm", "ValveBiped.Bip01_R_Forearm",
		    "ValveBiped.Bip01_L_Hand", "ValveBiped.Bip01_R_Hand",
		    "ValveBiped.Bip01_L_Calf", "ValveBiped.Bip01_R_Calf",
		    "ValveBiped.Bip01_L_Foot", "ValveBiped.Bip01_R_Foot",
		    "ValveBiped.Bip01_Neck1"
		};
		const int endBone = LookupBone( ends[i] );
		Vector segment = endBone >= 0 && endBone < hdr->numbones()
		    ? pose[endBone].GetOrigin() - pose[body->boneIndex[index]].GetOrigin()
		    : vec3_origin;
		if ( VectorNormalize( segment ) < 0.001f )
			continue;
		body->list[index].pObject->WorldToLocalVector( &joint.segmentLocal, segment );
		joint.objectIndex = index;
	}
	// Cache actual wrist offsets from the captured pose, including forearm-only collision models.
	const char *wristNames[2][2] = { { "ValveBiped.Bip01_L_Hand", "bip_hand_L" }, { "ValveBiped.Bip01_R_Hand", "bip_hand_R" } };
	for ( int side = 0; side < 2; ++side )
	{
		int wrist = LookupBone( wristNames[side][0] );
		if ( wrist < 0 ) wrist = LookupBone( wristNames[side][1] );
		if ( wrist < 0 || wrist >= hdr->numbones() ) continue;
		int ancestor = wrist;
		for ( int depth = 0; depth < 3 && ancestor >= 0 && ancestor < hdr->numbones() && m_wristObjects[side] < 0; ++depth )
		{
			for ( int i = 0; i < body->listCount; ++i )
			{
				if ( body->boneIndex[i] != ancestor ) continue;
				Vector local;
				body->list[i].pObject->WorldToLocal( &local, pose[wrist].GetOrigin() );
				if ( local.LengthSqr() <= Square( 24.0f ) )
				{
					m_wristObjects[side] = i;
					m_wristLocal[side] = local;
				}
				break;
			}
			ancestor = hdr->pBone( ancestor )->parent;
		}
	}
	m_startTime = m_lastUpdateTime = gpGlobals->curtime;
	SetSimulationTime( m_startTime );
	return true;
}

void CSurvivorFallBody::RegisterSupport( float speed )
{
	m_lastSupport = gpGlobals->curtime;
	ConVarRef fallSafe( "fall_speed_safe", true );
	if ( m_impactApplied || speed <= ( fallSafe.IsValid() ? fallSafe.GetFloat() : 560.0f ) )
		return;
	if ( m_impactTime < 0.0f )
		m_impactTime = gpGlobals->curtime;
	m_impactSpeed = MAX( m_impactSpeed, speed );
}

void CSurvivorFallBody::VPhysicsCollision( int index, gamevcollisionevent_t *event )
{
	// The living player handles damage. This callback only observes support
	// and the pre-impact velocity of the piece that actually hit the ground.
	CBaseEntity *other = event->pEntities[!index];
	if ( !event->pInternalData || other == this || other == GetOwnerEntity() ||
	     ( other && ( other->IsPlayer() || other->IsNPC() ) ) )
		return;
	Vector normal, contact, position;
	event->pInternalData->GetSurfaceNormal( normal );
	event->pInternalData->GetContactPoint( contact );
	event->pObjects[index]->GetPosition( &position, NULL );
	const bool floorContact = fabsf( normal.z ) >= 0.55f && contact.z <= position.z;
	if ( floorContact )
	{
		const Vector relativeVelocity = event->preVelocity[index] - event->preVelocity[!index];
		const float normalSpeed = MAX( 0.0f, -relativeVelocity.z ) * fabsf( normal.z );
		RegisterSupport( normalSpeed );
		if ( CDestructible *brush = dynamic_cast<CDestructible *>( other ) )
		{
			const Vector outward = DotProduct( normal, position - contact ) < 0.0f ? -normal : normal;
			const float closingSpeed = MAX( 0.0f, -DotProduct( relativeVelocity, outward ) );
			brush->QueuePhysicsImpact( this, GetOwnerEntity(), contact, relativeVelocity, closingSpeed, m_bodyMass );
		}
	}
	// Major landings belong to the normal fall damage curve. Other impacts
	// include clipping a curb, hitting a wall or colliding with a moving prop.
	const bool pendingFallDamage = m_impactTime >= 0.0f && !m_impactApplied;
	if ( !floorContact && !pendingFallDamage && event->collisionSpeed > 240.0f && gpGlobals->curtime >= m_nextContactDamage )
		m_contactDamage = MAX( m_contactDamage,
		                       RemapValClamped( event->collisionSpeed, 240.0f, 760.0f, 1.0f, 16.0f ) );
}

void CSurvivorFallBody::SweepFloor( CTraceFilterSkipTwoEntities &filter, float elapsed )
{
	const ragdoll_t *body = GetRagdoll();
	float lift = 0.0f;
	for ( int i = 0; i < body->listCount; ++i )
	{
		Vector position;
		body->list[i].pObject->GetPosition( &position, NULL );
		const Vector previous = m_previousPositions[i];
		m_previousPositions[i] = position;
		if ( previous.z - position.z < 3.0f )
			continue;

		trace_t trace;
		UTIL_TraceHull( previous, position, Vector( -2, -2, -2 ), Vector( 2, 2, 2 ),
		                MASK_SOLID_BRUSHONLY, &filter, &trace );
		// A limb resting within the hull padding can still have a clear
		// center at the start of a crossing.
		if ( trace.startsolid )
			UTIL_TraceLine( previous, position, MASK_SOLID_BRUSHONLY, &filter, &trace );
		if ( !trace.startsolid && trace.DidHit() && trace.plane.normal.z >= 0.55f )
		{
			const float correction = trace.endpos.z - position.z;
			if ( correction > lift )
				lift = correction;
			// Keep the first crossing even if the physics solver missed a
			// thin brush/displacement during a high-speed tick.
			const Vector velocity = ( position - previous ) / elapsed;
			const float normalSpeed = -velocity.z * trace.plane.normal.z;
			RegisterSupport( normalSpeed );
			if ( CDestructible *brush = dynamic_cast<CDestructible *>( trace.m_pEnt ) )
			{
				const Vector &normal = trace.plane.normal;
				const float planeDistance = DotProduct( trace.endpos, normal ) - trace.plane.dist;
				const Vector contact = trace.endpos - normal * planeDistance;
				const float closingSpeed = MAX( 0.0f, -DotProduct( velocity, normal ) );
				brush->QueuePhysicsImpact( this, GetOwnerEntity(), contact, velocity, closingSpeed, m_bodyMass );
			}
		}
	}
	if ( lift <= 0.0f )
		return;
	for ( int i = 0; i < body->listCount; ++i )
	{
		IPhysicsObject *piece = body->list[i].pObject;
		Vector velocity;
		QAngle angles;
		Vector position;
		piece->GetPosition( &position, &angles );
		position.z += lift + 0.5f;
		piece->SetPosition( position, angles, true );
		piece->GetVelocity( &velocity, NULL );
		if ( velocity.z < 0.0f )
		{
			velocity.z = 0.0f;
			piece->SetVelocityInstantaneous( &velocity, NULL );
		}
		m_previousPositions[i] = position;
	}
}

bool CSurvivorFallBody::SampleSupportingContacts( float &scrapeSpeed )
{
	scrapeSpeed = 0.0f;
	bool supported = false;
	const ragdoll_t *body = GetRagdoll();
	for ( int i = 0; i < body->listCount; ++i )
	{
		IPhysicsObject *piece = body->list[i].pObject;
		IPhysicsFrictionSnapshot *contacts = piece->CreateFrictionSnapshot();
		if ( !contacts )
			continue;
		Vector position;
		piece->GetPosition( &position, NULL );
		for ( ; contacts->IsValid(); contacts->NextFrictionData() )
		{
			IPhysicsObject *other = contacts->GetObject( 1 );
			CBaseEntity *entity = other ? static_cast<CBaseEntity *>( other->GetGameData() ) : NULL;
			if ( entity == this || entity == GetOwnerEntity() || ( entity && ( entity->IsPlayer() || entity->IsNPC() ) ) )
				continue;
			Vector normal, contact;
			contacts->GetSurfaceNormal( normal );
			contacts->GetContactPoint( contact );
			if ( fabsf( normal.z ) >= 0.55f && contact.z <= position.z )
			{
				supported = true;
				if ( !other || contacts->GetNormalForce() <= 0.0f )
					continue;
				Vector velocity, surfaceVelocity;
				piece->GetVelocityAtPoint( contact, &velocity );
				other->GetVelocityAtPoint( contact, &surfaceVelocity );
				const Vector slip = velocity - surfaceVelocity;
				const Vector tangent = slip - normal * DotProduct( slip, normal );
				const float roughness = clamp( contacts->GetFrictionCoefficient(), 0.0f, 1.0f );
				scrapeSpeed = MAX( scrapeSpeed, tangent.Length() * roughness );
			}
		}
		piece->DestroyFrictionSnapshot( contacts );
	}
	return supported;
}

void CSurvivorFallBody::DriveJoints( float interval, float effort, float age, bool landed )
{
	const ragdoll_t *body = GetRagdoll();
	// Derive the body frame from the physical pelvis. Use its captured local
	// anatomical axes, not the frozen world orientation or a weapon pose.
	IPhysicsObject *root = body->list[0].pObject;
	Vector up, forward, right;
	root->LocalToWorldVector( &up, m_fallUpLocal );
	root->LocalToWorldVector( &forward, m_fallForwardLocal );
	CrossProduct( forward, up, right );
	VectorNormalize( right );
	VectorNormalize( up );
	VectorNormalize( forward );
	const float brace = landed ? 1.0f : m_brace;
	const bool gripping = m_gripStart >= 0.0f && !m_gripSpent && gpGlobals->curtime - m_gripStart <= 0.65f;
	for ( int i = 0; i < SURVIVOR_FALL_JOINT_COUNT; ++i )
	{
		const SurvivorFallJoint &joint = m_joints[i];
		if ( joint.objectIndex < 0 )
			continue;
		const ragdollelement_t &limb = body->list[joint.objectIndex];
		IPhysicsObject *proximal = body->list[limb.parentIndex].pObject;
		const float side = ( i & 1 ) ? 1.0f : -1.0f;
		const float phase = age * ( i < 4 ? 8.0f : 10.0f ) + ( i & 1 ? 2.8f : 0.0f );
		const float wave = sinf( phase );
		const float swing = sinf( phase + 1.25f );
		Vector desired;
		if ( i < 2 )
		{
			// Broad shoulder reach, alternating upward and outward.
			desired = right * side * ( 0.72f + 0.22f * swing ) +
			          up * ( 0.22f + 0.75f * wave ) + forward * ( 0.35f + 0.34f * swing );
		}
		else if ( i < 4 )
		{
			// Forearm follows the moving upper arm, with a variable bend.
			Vector parentDirection;
			const SurvivorFallJoint &upper = m_joints[i - 2];
			if ( upper.objectIndex < 0 )
				continue;
			body->list[upper.objectIndex].pObject->LocalToWorldVector( &parentDirection, upper.segmentLocal );
			desired = parentDirection * ( 0.8f + 0.35f * wave ) + forward * ( 0.35f + 0.30f * swing ) + up * 0.18f;
		}
		else if ( i < 6 )
			desired = -up * 0.9f + forward * ( 0.20f + 0.85f * wave ) + right * side * 0.23f;
		else if ( i < 8 )
		{
			Vector parentDirection;
			const SurvivorFallJoint &thigh = m_joints[i - 2];
			if ( thigh.objectIndex < 0 )
				continue;
			body->list[thigh.objectIndex].pObject->LocalToWorldVector( &parentDirection, thigh.segmentLocal );
			desired = parentDirection * ( 0.65f + 0.25f * wave ) - forward * ( 0.45f + 0.35f * swing );
		}
		else
			desired = up + forward * ( 0.20f * wave ) + right * ( 0.17f * swing );
		if ( brace > 0.0f )
		{
			const Vector protective = i < 4 ? forward + right * side * 0.55f + up * 0.45f :
			                          i < 8 ? -up + forward * 0.35f : up + forward * 0.20f;
			desired = desired * ( 1.0f - brace * 0.85f ) + protective * ( brace * 0.85f );
		}
		if ( VectorNormalize( desired ) < 0.001f )
			continue;
		Vector actual, axis;
		limb.pObject->LocalToWorldVector( &actual, joint.segmentLocal );
		VectorNormalize( actual );
		CrossProduct( actual, desired, axis );
		const float sine = VectorNormalize( axis );
		const float cosine = clamp( DotProduct( actual, desired ), -1.0f, 1.0f );
		if ( sine < 0.001f && cosine < 0.0f )
		{
			CrossProduct( actual, up, axis );
			if ( VectorNormalize( axis ) < 0.001f )
			{
				CrossProduct( actual, right, axis );
				VectorNormalize( axis );
			}
		}
		const float angle = RAD2DEG( atan2f( sine, cosine ) );
		AngularImpulse spin, parentSpin;
		Vector worldSpin, parentWorldSpin;
		limb.pObject->GetVelocity( NULL, &spin );
		proximal->GetVelocity( NULL, &parentSpin );
		limb.pObject->LocalToWorldVector( &worldSpin, spin );
		proximal->LocalToWorldVector( &parentWorldSpin, parentSpin );
		// Velocity servo: a continuously changing directional target, with
		// damping and bounded impulses. VPhysics retains joint limits.
		const Vector relativeSpin = worldSpin - parentWorldSpin;
		const Vector targetSpin = axis * MIN( angle * 7.0f, 440.0f );
		Vector step = ( targetSpin - relativeSpin ) * MIN( interval * 12.0f, 0.7f );
		const float magnitude = step.Length();
		if ( magnitude > 115.0f )
			step *= 115.0f / magnitude;
		IPhysicsObject *contact = NULL;
		const bool touching = limb.pObject->GetContactPoint( NULL, &contact ) &&
		                      ( !contact || contact->GetGameData() != this );
		const float strength = effort * ( touching ? 0.42f : 1.0f ) * ( gripping && i < 4 ? 0.12f : 1.0f );
		step *= strength;
		AngularImpulse limbStep, parentStep;
		limb.pObject->WorldToLocalVector( &limbStep, step );
		proximal->WorldToLocalVector( &parentStep, step * -0.14f );
		limb.pObject->AddVelocity( NULL, &limbStep );
		proximal->AddVelocity( NULL, &parentStep );
	}
	// Arms pulling against gravity turn the shoulders and pelvis in opposite
	// directions. Keep this reaction below an angular-speed limit and disable
	// freefall tumbling while a wrist is physically holding a ledge.
	IPhysicsObject *pelvis = body->list[0].pObject;
	const bool holding = m_gripStart >= 0.0f && !m_gripSpent && gpGlobals->curtime - m_gripStart < 0.65f;
	if ( !landed && !holding && effort > 0.0f )
	{
		Vector movement;
		AngularImpulse rotation;
		pelvis->GetVelocity( &movement, &rotation );
		const float speed = MAX( -movement.z, movement.Length2D() );
		if ( speed > 180.0f && rotation.Length() < 160.0f )
		{
			Vector forward( movement.x, movement.y, 0.0f );
			if ( VectorNormalize( forward ) < 0.01f )
				AngleVectors( GetOwnerEntity()->GetAbsAngles(), &forward );
			forward.z = 0.0f;
			VectorNormalize( forward );
			const Vector pitchAxis( -forward.y, forward.x, 0.0f );
			const Vector angularReaction = pitchAxis * ( 80.0f * interval * effort *
			    RemapValClamped( speed, 180.0f, 800.0f, 0.0f, 1.0f ) );
			AngularImpulse pelvisReaction;
			pelvis->WorldToLocalVector( &pelvisReaction, angularReaction );
			pelvis->AddVelocity( NULL, &pelvisReaction );
			const int torso = m_joints[SURVIVOR_FALL_JOINT_COUNT - 1].objectIndex;
			if ( torso > 0 && torso < body->listCount )
			{
				IPhysicsObject *chest = body->list[torso].pObject;
				AngularImpulse chestReaction;
				chest->WorldToLocalVector( &chestReaction, angularReaction * -0.6f );
				chest->AddVelocity( NULL, &chestReaction );
			}
		}
	}
}

bool CSurvivorFallBody::UpdateFall( float &impactSpeed, float &contactDamage )
{
	impactSpeed = contactDamage = 0.0f;
	if ( m_updateTick == gpGlobals->tickcount )
		return m_groundTime >= 0.0f;
	m_updateTick = gpGlobals->tickcount;
	const float interval = TICK_INTERVAL;
	const float now = gpGlobals->curtime;
	CTraceFilterSkipTwoEntities filter( this, GetOwnerEntity(), COLLISION_GROUP_DEBRIS );
	SweepFloor( filter, MAX( interval, now - m_lastUpdateTime ) );
	m_lastUpdateTime = now;
	ragdoll_t *body = GetRagdoll();
	IPhysicsObject *root = body->list[0].pObject;
	Vector position, velocity;
	root->GetPosition( &position, NULL );
	root->GetVelocity( &velocity, NULL );

	// Aim arms and legs at the approaching floor or wall before contact.
	trace_t obstacle;
	UTIL_TraceLine( position, position + velocity * 0.26f - Vector( 0, 0, 16 ),
	                MASK_SOLID & ~CONTENTS_MONSTER, &filter, &obstacle );
	const bool blocked = obstacle.DidHit() && !obstacle.startsolid;
	const float closing = blocked ? -DotProduct( velocity, obstacle.plane.normal ) : 0.0f;
	const float brace = closing > 120.0f ? SimpleSpline( clamp( 1.4f * ( 1.0f - obstacle.fraction ), 0.0f, 1.0f ) ) : 0.0f;
	m_brace = Approach( brace, m_brace, interval * 6.0f );

	float scrapeSpeed;
	const bool sliding = velocity.Length2DSqr() > Square( 145.0f );
	if ( velocity.z > -110.0f && ( sliding || now - m_lastSupport > 0.10f ) &&
	     SampleSupportingContacts( scrapeSpeed ) )
	{
		RegisterSupport( 0.0f );
		if ( sliding )
		{
			const float damagePerSecond = RemapValClamped( scrapeSpeed, 95.0f, 460.0f, 0.0f, 20.0f );
			m_scrapeDamage = MIN( 6.0f, m_scrapeDamage + damagePerSecond * interval );
		}
	}
	const bool landed = m_lastSupport >= 0.0f && now - m_lastSupport <= 0.14f;
	if ( landed != ( m_groundTime >= 0.0f ) )
	{
		m_groundTime = landed ? now : -1.0f;
		const float damping = landed ? 1.8f : 0.28f;
		for ( int i = 0; i < body->listCount; ++i )
			body->list[i].pObject->SetDamping( NULL, &damping );
		if ( !landed && m_impactApplied )
		{
			m_impactApplied = false;
			m_impactTime = -1.0f;
			m_impactSpeed = 0.0f;
		}
	}
	// Let the impact pose replicate and allow several limbs to make contact
	// before the single damage event uses the strongest downward impact.
	if ( !m_impactApplied && m_impactTime >= 0.0f && now - m_impactTime >= 0.12f )
	{
		m_impactApplied = true;
		impactSpeed = m_impactSpeed;
		m_nextContactDamage = now + 0.23f;
	}
	else if ( ( m_impactTime < 0.0f || m_impactApplied ) && now >= m_nextContactDamage &&
	          ( m_contactDamage > 0.0f || m_scrapeDamage >= 1.0f ) )
	{
		const float scrape = floorf( m_scrapeDamage );
		contactDamage = m_contactDamage + scrape;
		m_contactDamage = 0.0f;
		m_scrapeDamage -= scrape;
		m_nextContactDamage = now + 0.23f;
	}

	const float age = now - m_startTime;
	const float alarm = RemapValClamped( MAX( -velocity.z, velocity.Length2D() ), 160.0f, 800.0f, 0.7f, 1.0f );
	const float effort = landed ? 0.72f * ( 1.0f - SimpleSpline( clamp( ( now - m_groundTime ) / 0.50f, 0.0f, 1.0f ) ) )
	                            : alarm * Lerp( SimpleSpline( clamp( age / 0.08f, 0.0f, 1.0f ) ), 0.70f, 1.0f );
	if ( effort > 0.0f )
		DriveJoints( interval, effort, age, landed );
	return landed;
}


bool CSurvivorFallBody::UpdateLedgeGrip( Vector &hangPos, Vector &standPos, Vector &normal, Vector &gripPos, CBaseEntity *&support )
{
    support = NULL;
    const float now = gpGlobals->curtime;
    if ( m_gripSpent || m_groundTime >= 0.0f || HasPendingDamage() )
        return false;
    const ragdoll_t *body = GetRagdoll();
    if ( !body || body->listCount <= 0 )
        return false;
    Vector root, rootVelocity;
    body->list[0].pObject->GetPosition( &root, NULL );
    body->list[0].pObject->GetVelocity( &rootVelocity, NULL );
    CTraceFilterSkipTwoEntities filter( this, GetOwnerEntity(), COLLISION_GROUP_DEBRIS );
    const unsigned int mask = MASK_SOLID_BRUSHONLY;
    if ( m_gripStart < 0.0f )
    {
        if ( rootVelocity.z >= -40.0f )
            return false;
        for ( int h = 0; h < 2 && m_gripHand < 0; ++h )
        {
            const int i = m_wristObjects[h];
            if ( i < 0 || i >= body->listCount ) continue;
            {
                Vector hand;
                body->list[i].pObject->LocalToWorld( &hand, m_wristLocal[h] );
                for ( int d = 0; d < 8; ++d )
                {
                    Vector direction;
                    AngleVectors( QAngle( 0, d * 45.0f, 0 ), &direction );
                    trace_t wall, top, outside;
                    UTIL_TraceLine( hand, hand + direction * 14.0f, mask, &filter, &wall );
                    if ( wall.startsolid || !wall.DidHit() || !wall.m_pEnt || !wall.m_pEnt->IsWorld() || fabsf( wall.plane.normal.z ) > 0.2f )
                        continue;
                    const Vector n = wall.plane.normal;
                    const Vector inner = wall.endpos - n * 3.0f;
                    UTIL_TraceLine( inner + Vector( 0, 0, 18 ), inner, mask, &filter, &top );
                    if ( top.startsolid || !top.DidHit() || top.m_pEnt != wall.m_pEnt || top.plane.normal.z < 0.7f )
                        continue;
                    const Vector point = top.endpos + n * 6.0f + Vector( 0, 0, 2 );
                    UTIL_TraceLine( point, point - Vector( 0, 0, 64 ), mask, &filter, &outside );
                    if ( outside.startsolid || outside.DidHit() || ( point - hand ).LengthSqr() > Square( 20.0f ) )
                        continue;
                    m_gripPoint = point;
                    m_gripNormal = n;
                    m_gripHand = i;
                    m_gripLocal = m_wristLocal[h];
                    m_gripStart = now;
                    break;
                }
            }
        }
    }
    if ( m_gripHand < 0 || m_gripHand >= body->listCount )
        return false;
    IPhysicsObject *hand = body->list[m_gripHand].pObject;
    Vector pos, velocity;
    hand->LocalToWorld( &pos, m_gripLocal );
    hand->GetVelocityAtPoint( pos, &velocity );
    const Vector error = m_gripPoint - pos;
    if ( now - m_gripStart > 0.65f || error.LengthSqr() > Square( 28.0f ) || ( root - m_gripPoint ).LengthSqr() > Square( 80.0f ) )
    {
        m_gripSpent = true;
        return false;
    }
    if ( m_gripTick != gpGlobals->tickcount )
    {
        m_gripTick = gpGlobals->tickcount;
        // Apply a bounded external reaction at the wrist, scaled to the whole body.
        // Only assist the downward velocity while the wrist is close to its verified anchor.
        Vector acceleration = error * 90.0f - velocity * 15.0f;
        if ( error.LengthSqr() < Square( 16.0f ) )
            acceleration.z += clamp( -rootVelocity.z * 6.0f + 600.0f, 0.0f, 1500.0f );
        const float magnitude = acceleration.Length();
        if ( magnitude > 2400.0f ) acceleration *= 2400.0f / magnitude;
        // The wrist has a small mass. A whole-body impulse applied only to
        // it would overstretch a ragdoll joint; cap its direct load and
        // distribute temporary gravity support across the articulated body.
        Vector wristForce = acceleration * hand->GetMass();
        const float wristLimit = hand->GetMass() * 2200.0f;
        const float wristMagnitude = wristForce.Length();
        if ( wristMagnitude > wristLimit && wristMagnitude > 0.0f )
            wristForce *= wristLimit / wristMagnitude;
        hand->ApplyForceOffset( wristForce, pos );
        if ( error.LengthSqr() < Square( 16.0f ) )
        {
            Vector gravity;
            physenv->GetGravity( &gravity );
            const float gravityStrength = MAX( 0.0f, -gravity.z );
            const float braking = clamp( -rootVelocity.z * 7.0f + gravityStrength,
                                         0.0f, gravityStrength * 2.5f );
            const float strength = clamp( ( 28.0f - error.Length() ) / 28.0f, 0.0f, 1.0f );
            const Vector supportAcceleration( 0.0f, 0.0f, braking * strength );
            for ( int i = 0; i < body->listCount; ++i )
                body->list[i].pObject->ApplyForceCenter( supportAcceleration * body->list[i].pObject->GetMass() );
        }
        if ( error.LengthSqr() > Square( 9.0f ) || velocity.LengthSqr() > Square( 90.0f ) || rootVelocity.LengthSqr() > Square( 180.0f ) )
            m_gripStable = -1.0f;
        else if ( m_gripStable < 0.0f )
            m_gripStable = now;
    }
    if ( m_gripStable < 0.0f || now - m_gripStable < 0.2f )
        return false;
    trace_t floor;
    const Vector inner = m_gripPoint - m_gripNormal * 36.0f;
    UTIL_TraceLine( inner + Vector( 0, 0, 16 ), inner - Vector( 0, 0, 12 ), mask, &filter, &floor );
    if ( floor.startsolid || !floor.DidHit() || !floor.m_pEnt || !floor.m_pEnt->IsWorld() || floor.plane.normal.z < 0.7f )
        return false;
    support = floor.m_pEnt;
    standPos = floor.endpos;
    normal = m_gripNormal;
    gripPos = m_gripPoint - normal * 3.0f - Vector( 0, 0, 2 );
    hangPos = gripPos + normal * 20.0f - Vector( 0, 0, 72 );
    return true;
}

void CSurvivorFallBody::ApplyLaunch( const Vector &velocity )
{
	const ragdoll_t *body = GetRagdoll();
	const float angularDamping = 0.28f;
	for ( int i = 0; i < body->listCount; ++i )
	{
		body->list[i].pObject->AddVelocity( &velocity, NULL );
		body->list[i].pObject->SetDamping( NULL, &angularDamping );
	}
	m_startTime = gpGlobals->curtime;
	m_lastSupport = m_groundTime = -1.0f;
	if ( m_impactApplied )
	{
		m_impactTime = -1.0f;
		m_impactSpeed = 0.0f;
		m_impactApplied = false;
	}
}
}
LINK_ENTITY_TO_CLASS( survivor_fall_body, CSurvivorFallBody );

CBaseEntity *CreateSurvivorFallRagdoll( CBaseAnimating *player )
{
	CSurvivorFallBody *body = static_cast<CSurvivorFallBody *>(
	    CBaseEntity::CreateNoSpawn( "survivor_fall_body", player->GetAbsOrigin(), vec3_angle, NULL ) );
	if ( body && !body->Initialize( player ) )
	{
		UTIL_Remove( body );
		return NULL;
	}
	return body;
}

bool UpdateSurvivorFallRagdoll( CBaseEntity *entity, float &impactSpeed, float &contactDamage, bool &pendingDamage )
{
	impactSpeed = contactDamage = 0.0f;
	CSurvivorFallBody *body = dynamic_cast<CSurvivorFallBody *>( entity );
	const bool supported = body && body->UpdateFall( impactSpeed, contactDamage );
	pendingDamage = body && body->HasPendingDamage();
	return supported;
}


bool UpdateSurvivorFallLedgeGrip( CBaseEntity *entity, Vector &hangPos, Vector &standPos, Vector &normal, Vector &gripPos, CBaseEntity *&support )
{
    support = NULL;
    CSurvivorFallBody *body = dynamic_cast<CSurvivorFallBody *>( entity );
    return body && body->UpdateLedgeGrip( hangPos, standPos, normal, gripPos, support );
}

bool IsSurvivorFallRagdoll( const CBaseEntity *entity )
{
	return dynamic_cast<const CSurvivorFallBody *>( entity ) != NULL;
}

CBaseEntity *GetSurvivorFallRagdollOwner( CBaseEntity *entity )
{
	CSurvivorFallBody *body = dynamic_cast<CSurvivorFallBody *>( entity );
	return body && !body->IsMarkedForDeletion() ? body->GetOwnerEntity() : NULL;
}

void LaunchSurvivorFallRagdoll( CBaseEntity *entity, const Vector &velocity )
{
	if ( CSurvivorFallBody *body = dynamic_cast<CSurvivorFallBody *>( entity ) )
		body->ApplyLaunch( velocity );
}
#endif

#ifdef TERROR
// Uses the existing DT_Ragdoll representation, while remaining visible to
// clients outside the PVS for the survivor corpse's defibrillator glow.
class CSurvivorCorpseRagdoll : public CRagdollProp
{
	DECLARE_CLASS( CSurvivorCorpseRagdoll, CRagdollProp );
public:
	int ObjectCaps() override { return BaseClass::ObjectCaps() | FCAP_DONT_SAVE; }
	int UpdateTransmitState() override { return SetTransmitState( FL_EDICT_ALWAYS ); }
};
LINK_ENTITY_TO_CLASS( survivor_corpse_ragdoll, CSurvivorCorpseRagdoll );

CRagdollProp *CreateSurvivorCorpseRagdoll( CBaseAnimating *pAnimating, int forceBone, const CTakeDamageInfo &info, bool bRealistic )
{
	if ( !pAnimating )
		return NULL;

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pHdr = pAnimating->GetModelPtr();
	const vcollide_t *pCollide = modelinfo->GetVCollide( pAnimating->GetModelIndex() );
	if ( !pHdr || pHdr->numbones() <= 0 || pHdr->numbones() > MAXSTUDIOBONES ||
		 !pCollide || !pCollide->pKeyValues || pCollide->solidCount <= 0 || pCollide->solidCount > RAGDOLL_MAX_ELEMENTS )
		return NULL;

	CRagdollProp *pBody = static_cast<CRagdollProp *>( CBaseEntity::CreateNoSpawn( "survivor_corpse_ragdoll", pAnimating->GetAbsOrigin(), vec3_angle, NULL ) );
	if ( !pBody )
		return NULL;

	// Sample two animation poses like CreateServerRagdoll to transfer angular
	// as well as linear momentum to the articulated survivor corpse.
	matrix3x4a_t pose[MAXSTUDIOBONES], previous[MAXSTUDIOBONES];
	const unsigned short oldFlags = pAnimating->GetBoneCacheFlags();
	pAnimating->SetBoneCacheFlags( BCF_NO_ANIMATION_SKIP );
	pAnimating->SetupBones( pose, BONE_USED_BY_ANYTHING );
	float interval = TICK_INTERVAL;
	const float cycle = pAnimating->GetCycle();
	const int sequence = pAnimating->GetSequence();
	float rate = 0.0f;
	if ( sequence >= 0 && sequence < pHdr->GetNumSeq() )
		rate = pAnimating->GetSequenceCycleRate( pHdr, sequence ) * pAnimating->GetPlaybackRate();
	const float previousCycle = clamp( cycle - interval * rate, 0.0f, 1.0f );
	const bool sampleAnimation = IsFinite( rate ) && fabsf( rate ) > 0.0001f &&
		fabsf( cycle - previousCycle ) >= fabsf( rate ) * interval * 0.5f;
	if ( sampleAnimation )
	{
		interval = fabsf( ( cycle - previousCycle ) / rate );
		pAnimating->SetCycle( previousCycle );
		pAnimating->SetupBones( previous, BONE_USED_BY_ANYTHING );
		pAnimating->SetCycle( cycle );
		pAnimating->InvalidateBoneCache();
	}
	pAnimating->ClearBoneCacheFlags( BCF_NO_ANIMATION_SKIP );
	pAnimating->SetBoneCacheFlags( oldFlags );
	Vector velocity = pAnimating->GetAbsVelocity();
	if ( !velocity.IsValid() )
		velocity.Init();
	for ( int i = 0; i < pHdr->numbones(); ++i )
	{
		if ( !sampleAnimation )
			previous[i] = pose[i];
		previous[i].SetOrigin( previous[i].GetOrigin() - velocity * interval );
	}

	pBody->CopyAnimationDataFrom( pAnimating );
	pBody->RemoveEffects( EF_NODRAW | EF_NOINTERP );
	pBody->ChangeTeam( pAnimating->GetTeamNumber() );
	pBody->AddEFlags( EFL_NO_DISSOLVE );
	pBody->InitRagdollAnimation();
	const Vector force = bRealistic && info.GetDamageForce().IsValid() ? info.GetDamageForce() : vec3_origin;
	const Vector position = info.GetDamagePosition().IsValid() ? info.GetDamagePosition() : pAnimating->GetAbsOrigin();
	pBody->InitRagdoll( force, bRealistic ? forceBone : -1, position, previous, pose, interval, COLLISION_GROUP_DEBRIS, true );
	if ( !pBody->GetRagdoll()->listCount || !pBody->VPhysicsGetObject() )
	{
		UTIL_Remove( pBody );
		return NULL;
	}
	pBody->DisableAutoFade();
	// Use the existing fall-body damping profile without its active reflexes.
	const float linearDamping = 0.0f, angularDamping = 0.6f;
	const ragdoll_t *ragdoll = pBody->GetRagdoll();
	for ( int i = 0; i < ragdoll->listCount; ++i )
	{
		IPhysicsObject *piece = ragdoll->list[i].pObject;
		if ( piece )
		{
			piece->EnableDrag( false );
			piece->SetDamping( &linearDamping, &angularDamping );
		}
	}
	return pBody;
}
#endif

CBaseEntity *CreateServerRagdoll( CBaseAnimating *pAnimating, int forceBone, const CTakeDamageInfo &info, int collisionGroup, bool bUseLRURetirement )
{
	if ( info.GetDamageType() & (DMG_VEHICLE|DMG_CRUSH) )
	{
		// if the entity was killed by physics or a vehicle, move to the vphysics shadow position before creating the ragdoll.
		SyncAnimatingWithPhysics( pAnimating );
	}
	CRagdollProp *pRagdoll = (CRagdollProp *)CBaseEntity::CreateNoSpawn( "prop_ragdoll", pAnimating->GetAbsOrigin(), vec3_angle, NULL );
	pRagdoll->CopyAnimationDataFrom( pAnimating );
	pRagdoll->SetOwnerEntity( pAnimating );

	pRagdoll->InitRagdollAnimation();
	matrix3x4_t pBoneToWorld[MAXSTUDIOBONES], pBoneToWorldNext[MAXSTUDIOBONES];
	
	float dt = 0.1f;

	// Copy over dissolve state...
	if ( pAnimating->IsEFlagSet( EFL_NO_DISSOLVE ) )
	{
		pRagdoll->AddEFlags( EFL_NO_DISSOLVE );
	}

	// NOTE: This currently is only necessary to prevent manhacks from
	// colliding with server ragdolls they kill
	pRagdoll->SetKiller( info.GetInflictor() );
	pRagdoll->SetSourceClassName( pAnimating->GetClassname() );

	// NPC_STATE_DEAD npc's will have their COND_IN_PVS cleared, so this needs to force SetupBones to happen
	unsigned short fPrevFlags = pAnimating->GetBoneCacheFlags();
	pAnimating->SetBoneCacheFlags( BCF_NO_ANIMATION_SKIP );

	// UNDONE: Extract velocity from bones via animation (like we do on the client)
	// UNDONE: For now, just move each bone by the total entity velocity if set.
	// Get Bones positions before
	// Store current cycle
	float fSequenceDuration = pAnimating->SequenceDuration( pAnimating->GetSequence() );
	float fSequenceTime = pAnimating->GetCycle() * fSequenceDuration;		

	if( fSequenceTime <= dt && fSequenceTime > 0.0f )
	{
		// Avoid having negative cycle
		dt = fSequenceTime;
	}

	float fPreviousCycle = clamp(pAnimating->GetCycle()-( dt * ( 1 / fSequenceDuration ) ),0.f,1.f);
	float fCurCycle = pAnimating->GetCycle();
	// Get current bones positions
	pAnimating->SetupBones( pBoneToWorldNext, BONE_USED_BY_ANYTHING );
	// Get previous bones positions
	pAnimating->SetCycle( fPreviousCycle );
	pAnimating->SetupBones( pBoneToWorld, BONE_USED_BY_ANYTHING );		
	// Restore current cycle
	pAnimating->SetCycle( fCurCycle );

	// Reset previous bone flags
	pAnimating->ClearBoneCacheFlags( BCF_NO_ANIMATION_SKIP );
	pAnimating->SetBoneCacheFlags( fPrevFlags );

	Vector vel = pAnimating->GetAbsVelocity();
	if( ( vel.Length() == 0 ) && ( dt > 0 ) )
	{
		// Compute animation velocity
		CStudioHdr *pstudiohdr = pAnimating->GetModelPtr();
		if ( pstudiohdr )
		{
			Vector deltaPos;
			QAngle deltaAngles;
			if (Studio_SeqMovement( pstudiohdr, 
				pAnimating->GetSequence(), 
				fPreviousCycle, 
				pAnimating->GetCycle(), 
				pAnimating->GetPoseParameterArray(), 
				deltaPos, 
				deltaAngles ))
			{
				VectorRotate( deltaPos, pAnimating->EntityToWorldTransform(), vel );
				vel /= dt;
			}
		}
	}

	if ( vel.LengthSqr() > 0 )
	{
		int numbones = pAnimating->GetModelPtr()->numbones();
		vel *= dt;
		for ( int i = 0; i < numbones; i++ )
		{
			Vector pos;
			MatrixGetColumn( pBoneToWorld[i], 3, pos );
			pos -= vel;
			MatrixSetColumn( pos, 3, pBoneToWorld[i] );
		}
	}

#if RAGDOLL_VISUALIZE
	pAnimating->DrawRawSkeleton( pBoneToWorld, BONE_USED_BY_ANYTHING, true, 20, false );
	pAnimating->DrawRawSkeleton( pBoneToWorldNext, BONE_USED_BY_ANYTHING, true, 20, true );
#endif
	// Is this a vehicle / NPC collision?
	if ( (info.GetDamageType() & DMG_VEHICLE) && pAnimating->MyNPCPointer() )
	{
		// init the ragdoll with no forces
		pRagdoll->InitRagdoll( vec3_origin, -1, vec3_origin, pBoneToWorld, pBoneToWorldNext, dt, collisionGroup, true );

		// apply vehicle forces
		// Get a list of bones with hitboxes below the plane of impact
		int boxList[128];
		Vector normal(0,0,-1);
		int count = pAnimating->GetHitboxesFrontside( boxList, ARRAYSIZE(boxList), normal, DotProduct( normal, info.GetDamagePosition() ) );
		
		// distribute force over mass of entire character
		float massScale = Studio_GetMass(pAnimating->GetModelPtr());
		massScale = clamp( massScale, 1, 1e4 );
		massScale = 1 / massScale;

		// distribute the force
		// BUGBUG: This will hit the same bone twice if it has two hitboxes!!!!
		ragdoll_t *pRagInfo = pRagdoll->GetRagdoll();
		for ( int i = 0; i < count; i++ )
		{
			int physBone = pAnimating->GetPhysicsBone( pAnimating->GetHitboxBone( boxList[i] ) );
			IPhysicsObject *pPhysics = pRagInfo->list[physBone].pObject;
			pPhysics->ApplyForceCenter( info.GetDamageForce() * pPhysics->GetMass() * massScale );
		}
	}
	else
	{
		pRagdoll->InitRagdoll( info.GetDamageForce(), forceBone, info.GetDamagePosition(), pBoneToWorld, pBoneToWorldNext, dt, collisionGroup, true );
	}

	// Are we dissolving?
	if ( pAnimating->IsDissolving() )
	{
		pRagdoll->TransferDissolveFrom( pAnimating );
	}
	else if ( bUseLRURetirement )
	{
		pRagdoll->AddSpawnFlags( SF_RAGDOLLPROP_USE_LRU_RETIREMENT );
		s_RagdollLRU.MoveToTopOfLRU( pRagdoll );
	}

	// Tracker 22598:  If we don't set the OBB mins/maxs to something valid here, then the client will have a zero sized hull
	//  for the ragdoll for one frame until Vphysics updates the real obb bounds after the first simulation frame.  Having
	//  a zero sized hull makes the ragdoll think it should be faded/alpha'd to zero for a frame, so you get a blink where
	//  the ragdoll doesn't draw initially.
	Vector mins, maxs;
	mins = pAnimating->CollisionProp()->OBBMins();
	maxs = pAnimating->CollisionProp()->OBBMaxs();
	pRagdoll->CollisionProp()->SetCollisionBounds( mins, maxs );

	return pRagdoll;
}

void CRagdollPropAttached::DetachOnNextUpdate()
{
	m_bShouldDetach = true;
}

void CRagdollPropAttached::VPhysicsUpdate( IPhysicsObject *pPhysics )
{
	if ( m_bShouldDetach )
	{
		Detach();
		m_bShouldDetach = false;
	}
	BaseClass::VPhysicsUpdate( pPhysics );
}

void CRagdollPropAttached::Detach()
{
	SetParent(NULL);
	SetOwnerEntity( NULL );
	SetAbsAngles( vec3_angle );
	SetMoveType( MOVETYPE_VPHYSICS );
	RemoveSolidFlags( FSOLID_NOT_SOLID );
	physenv->DestroyConstraint( m_pAttachConstraint );
	m_pAttachConstraint = NULL;
	const float dampingScale = 1.0f / ATTACHED_DAMPING_SCALE;
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		float damping, rotdamping;
		m_ragdoll.list[i].pObject->GetDamping( &damping, &rotdamping );
		damping *= dampingScale;
		rotdamping *= dampingScale;
		m_ragdoll.list[i].pObject->SetDamping( &damping, &damping );
	}

	// Go non-solid
	SetCollisionGroup( COLLISION_GROUP_DEBRIS );
	RecheckCollisionFilter();
}

void CRagdollPropAttached::InitRagdollAttached( 
	IPhysicsObject *pAttached, 
	const Vector &forceVector, 
	int forceBone, 
	matrix3x4_t *pPrevBones, 
	matrix3x4_t *pBoneToWorld, 
	float dt, 
	int collisionGroup, 
	CBaseAnimating *pFollow, 
	int boneIndexRoot, 
	const Vector &boneLocalOrigin, 
	int parentBoneAttach, 
	const Vector &worldAttachOrigin )
{
	int ragdollAttachedIndex = 0;
	if ( parentBoneAttach > 0 )
	{
		CStudioHdr *pStudioHdr = GetModelPtr();
		const mstudiobone_t *pBone = pStudioHdr->pBone( parentBoneAttach );
		ragdollAttachedIndex = pBone->physicsbone;
	}

	InitRagdoll( forceVector, forceBone, vec3_origin, pPrevBones, pBoneToWorld, dt, collisionGroup, false );
	
	IPhysicsObject *pRefObject = m_ragdoll.list[ragdollAttachedIndex].pObject;

	Vector attachmentPointRagdollSpace;
	pRefObject->WorldToLocal( &attachmentPointRagdollSpace, worldAttachOrigin );

	constraint_ragdollparams_t constraint;
	constraint.Defaults();
	matrix3x4_t tmp, worldToAttached, worldToReference, constraintToWorld;

	Vector offsetWS;
	pAttached->LocalToWorld( &offsetWS, boneLocalOrigin );

	QAngle followAng = QAngle(0, pFollow->GetAbsAngles().y, 0 );
	AngleMatrix( followAng, offsetWS, constraintToWorld );

	constraint.axes[0].SetAxisFriction( -2, 2, 20 );
	constraint.axes[1].SetAxisFriction( 0, 0, 0 );
	constraint.axes[2].SetAxisFriction( -15, 15, 20 );

	// Exaggerate the bone's ability to pull the mass of the ragdoll around
	constraint.constraint.bodyMassScale[1] = 50.0f;

	pAttached->GetPositionMatrix( &tmp );
	MatrixInvert( tmp, worldToAttached );

	pRefObject->GetPositionMatrix( &tmp );
	MatrixInvert( tmp, worldToReference );

	ConcatTransforms( worldToReference, constraintToWorld, constraint.constraintToReference );
	ConcatTransforms( worldToAttached, constraintToWorld, constraint.constraintToAttached );

	// for now, just slam this to be the passed in value
	MatrixSetColumn( attachmentPointRagdollSpace, 3, constraint.constraintToReference );

	PhysDisableEntityCollisions( pAttached, m_ragdoll.list[0].pObject );
	m_pAttachConstraint = physenv->CreateRagdollConstraint( pRefObject, pAttached, m_ragdoll.pGroup, constraint );

	SetParent( pFollow );
	SetOwnerEntity( pFollow );

	RagdollActivate( m_ragdoll, modelinfo->GetVCollide( GetModelIndex() ), GetModelIndex(), NULL );

	// add a bunch of dampening to the ragdoll
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		float damping, rotdamping;
		m_ragdoll.list[i].pObject->GetDamping( &damping, &rotdamping );
		damping *= ATTACHED_DAMPING_SCALE;
		rotdamping *= ATTACHED_DAMPING_SCALE;
		m_ragdoll.list[i].pObject->SetDamping( &damping, &rotdamping );
	}

	m_boneIndexAttached = boneIndexRoot;
	m_ragdollAttachedObjectIndex = ragdollAttachedIndex;
	m_attachmentPointBoneSpace = boneLocalOrigin;
	
	Vector vTemp;
	MatrixGetColumn( constraint.constraintToReference, 3, vTemp );
	m_attachmentPointRagdollSpace = vTemp;
}

CRagdollProp *CreateServerRagdollAttached( CBaseAnimating *pAnimating, const Vector &vecForce, int forceBone, int collisionGroup, IPhysicsObject *pAttached, CBaseAnimating *pParentEntity, int boneAttach, const Vector &originAttached, int parentBoneAttach, const Vector &boneOrigin )
{
	// Return immediately if the model doesn't have a vcollide
	if ( modelinfo->GetVCollide( pAnimating->GetModelIndex() ) == NULL )
		return NULL;

	CRagdollPropAttached *pRagdoll = (CRagdollPropAttached *)CBaseEntity::CreateNoSpawn( "prop_ragdoll_attached", pAnimating->GetAbsOrigin(), vec3_angle, NULL );
	pRagdoll->CopyAnimationDataFrom( pAnimating );

	pRagdoll->InitRagdollAnimation();
	matrix3x4_t pBoneToWorld[MAXSTUDIOBONES];
	pAnimating->SetupBones( pBoneToWorld, BONE_USED_BY_ANYTHING );
	pRagdoll->InitRagdollAttached( pAttached, vecForce, forceBone, pBoneToWorld, pBoneToWorld, 0.1, collisionGroup, pParentEntity, boneAttach, boneOrigin, parentBoneAttach, originAttached );
	
	return pRagdoll;
}

void DetachAttachedRagdoll( CBaseEntity *pRagdollIn )
{
	CRagdollPropAttached *pRagdoll = dynamic_cast<CRagdollPropAttached *>(pRagdollIn);

	if ( pRagdoll )
	{
		pRagdoll->DetachOnNextUpdate();
	}
}

void DetachAttachedRagdollsForEntity( CBaseEntity *pRagdollParent )
{
	CUtlVector<CBaseEntity *> list;
	GetAllChildren( pRagdollParent, list );
	for ( int i = list.Count()-1; i >= 0; --i )
	{
		DetachAttachedRagdoll( list[i] );
	}
}

bool Ragdoll_IsPropRagdoll( CBaseEntity *pEntity )
{
	if ( dynamic_cast<CRagdollProp *>(pEntity) != NULL )
		return true;
	return false;
}

ragdoll_t *Ragdoll_GetRagdoll( CBaseEntity *pEntity )
{
	CRagdollProp *pProp = dynamic_cast<CRagdollProp *>(pEntity);
	if ( pProp )
		return pProp->GetRagdoll();
	return NULL;
}

void CRagdollProp::GetAngleOverrideFromCurrentState( char *pOut, int size )
{
	pOut[0] = 0;
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( i != 0 )
		{
			Q_strncat( pOut, ",", size, COPY_ALL_CHARACTERS );

		}
		CFmtStr str("%d,%.2f %.2f %.2f", i, m_ragAngles[i].x, m_ragAngles[i].y, m_ragAngles[i].z );
		Q_strncat( pOut, str, size, COPY_ALL_CHARACTERS );
	}
}

void CRagdollProp::DisableMotion( void )
{
	for ( int iRagdoll = 0; iRagdoll < m_ragdoll.listCount; ++iRagdoll )
	{
		IPhysicsObject *pPhysicsObject = m_ragdoll.list[ iRagdoll ].pObject;
		if ( pPhysicsObject != NULL )
		{
			pPhysicsObject->EnableMotion( false );
		}
	}
}

void CRagdollProp::InputStartRadgollBoogie( inputdata_t &inputdata )
{
	float duration = inputdata.value.Float();

	if( duration <= 0.0f )
	{
		duration = 5.0f;
	}

	CRagdollBoogie::Create( this, 100, gpGlobals->curtime, duration, 0 );
}

//-----------------------------------------------------------------------------
// Purpose: Enable physics motion and collision response (on by default)
//-----------------------------------------------------------------------------
void CRagdollProp::InputEnableMotion( inputdata_t &inputdata )
{
	for ( int iRagdoll = 0; iRagdoll < m_ragdoll.listCount; ++iRagdoll )
	{
		IPhysicsObject *pPhysicsObject = m_ragdoll.list[ iRagdoll ].pObject;
		if ( pPhysicsObject != NULL )
		{
			pPhysicsObject->EnableMotion( true );
			pPhysicsObject->Wake();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Disable any physics motion or collision response
//-----------------------------------------------------------------------------
void CRagdollProp::InputDisableMotion( inputdata_t &inputdata )
{
	DisableMotion();
}

void CRagdollProp::InputTurnOn( inputdata_t &inputdata )
{
	RemoveEffects( EF_NODRAW );
}

void CRagdollProp::InputTurnOff( inputdata_t &inputdata )
{
	AddEffects( EF_NODRAW );
}

void CRagdollProp::InputFadeAndRemove( inputdata_t &inputdata )
{
	float flFadeDuration = inputdata.value.Float();
	
	if( flFadeDuration == 0.0f )
		flFadeDuration = 1.0f;

	FadeOut( 0.0f, flFadeDuration );
}

void Ragdoll_GetAngleOverrideString( char *pOut, int size, CBaseEntity *pEntity )
{
	CRagdollProp *pRagdoll = dynamic_cast<CRagdollProp *>(pEntity);
	if ( pRagdoll )
	{
		pRagdoll->GetAngleOverrideFromCurrentState( pOut, size );
	}
}
