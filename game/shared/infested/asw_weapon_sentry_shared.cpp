#include "cbase.h"
#include "asw_weapon_sentry_shared.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL
#include "c_asw_player.h"
#include "c_asw_weapon.h"
#include "c_asw_marine.h"
#else
#include "asw_marine.h"
#include "asw_player.h"
#include "asw_weapon.h"
#include "npcevent.h"
#include "asw_sentry_base.h"
#include "func_movelinear.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Weapon_Sentry, DT_ASW_Weapon_Sentry )

BEGIN_NETWORK_TABLE( CASW_Weapon_Sentry, DT_ASW_Weapon_Sentry )
#ifdef CLIENT_DLL
	// recvprops
#else
	// sendprops
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CASW_Weapon_Sentry )
	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_weapon_sentry, CASW_Weapon_Sentry );
PRECACHE_WEAPON_REGISTER(asw_weapon_sentry);

#ifndef CLIENT_DLL

//---------------------------------------------------------
// Save/Restore
//---------------------------------------------------------
BEGIN_DATADESC( CASW_Weapon_Sentry )
	
END_DATADESC()
#endif /* not client */

CASW_Weapon_Sentry::CASW_Weapon_Sentry()
{
	m_fMinRange1	= 0;
	m_fMaxRange1	= 2048;

	m_fMinRange2	= 256;
	m_fMaxRange2	= 1024;
}


CASW_Weapon_Sentry::~CASW_Weapon_Sentry()
{

}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Activity
//-----------------------------------------------------------------------------
Activity CASW_Weapon_Sentry::GetPrimaryAttackActivity( void )
{
	return ACT_VM_PRIMARYATTACK;
}

void CASW_Weapon_Sentry::PrimaryAttack( void )
{
	DeploySentry();
}

void CASW_Weapon_Sentry::DeploySentry()
{
	CASW_Marine *pMarine = GetMarine();

	if (pMarine)		// firing from a marine
	{
		QAngle ang = pMarine->GetAbsAngles();
		ang.x = 0;
		matrix3x4_t matrix;
		AngleMatrix( ang, matrix );
		Vector vecSpawnPos;
		VectorTransform(Vector(70, 0, 0), matrix, vecSpawnPos);

		// check we have room for the sentry
		vecSpawnPos += pMarine->GetAbsOrigin();

		Vector vecSentryMins = Vector(-26,-26,0);
		Vector vecSentryMaxs = Vector(26,26,60);

		trace_t tr;
		UTIL_TraceHull( vecSpawnPos + Vector(0, 0, 50),
					vecSpawnPos - Vector( 0, 0, 50 ),
					vecSentryMins,
					vecSentryMaxs,
					MASK_SOLID,
					pMarine,
					COLLISION_GROUP_NONE,
					&tr );

#ifdef GAME_DLL
		CFuncMoveLinear *pElevator = NULL;
#endif

		// so we don't put the sentry on something that might move/disappear
		if ( tr.DidHitNonWorldEntity() )
		{
#ifdef GAME_DLL		// todo: allow clients to predict spawning on top of elevator too?
			pElevator = dynamic_cast<CFuncMoveLinear*>(tr.m_pEnt);
			if ( !pElevator )
#endif
				return;
		}

		if ( tr.startsolid || tr.allsolid || ( tr.DidHit() && tr.fraction <= 0 ) || tr.fraction >= 1.0f ) // if there's something in the way, or no floor, don't deploy
			return;

		vecSpawnPos = tr.endpos;

		// check the feet have ground to stand on
		trace_t trace;
		Vector vecTest = vecSpawnPos + Vector(0,9,5);
		Vector vecTestMins = Vector(-3, -3, -3);
		Vector vecTestMaxs = Vector(3, 3, 3);
		UTIL_TraceHull( vecTest, vecTest - Vector(0,0,20), vecTestMins, vecTestMaxs, MASK_SOLID, pMarine, COLLISION_GROUP_NONE, &trace );
		if (trace.fraction == 1.0)
			return;

		vecTest = vecSpawnPos + Vector(0,-9,6);
		UTIL_TraceHull( vecTest, vecTest - Vector(0,0,20), vecTestMins, vecTestMaxs, MASK_SOLID, pMarine, COLLISION_GROUP_NONE, &trace );
		if (trace.fraction == 1.0)
			return;

		vecTest = vecSpawnPos + Vector(9,0,6);
		UTIL_TraceHull( vecTest, vecTest - Vector(0,0,20), vecTestMins, vecTestMaxs, MASK_SOLID, pMarine, COLLISION_GROUP_NONE, &trace );
		if (trace.fraction == 1.0)
			return;

		vecTest = vecSpawnPos + Vector(-9,0,6);
		UTIL_TraceHull( vecTest, vecTest - Vector(0,0,20), vecTestMins, vecTestMaxs, MASK_SOLID, pMarine, COLLISION_GROUP_NONE, &trace );
		if (trace.fraction == 1.0)
			return;

		// MUST call sound before removing a round from the clip of a CMachineGun
		WeaponSound(SINGLE);

		// sets the animation on the marine holding this weapon
		bool bSentryActive = (pMarine->GetActiveASWWeapon() == this);

#ifndef CLIENT_DLL
		CASW_Sentry_Base* pBase = (CASW_Sentry_Base *)CreateEntityByName( "asw_sentry_base" );	
		
		pBase->SetAbsAngles( ang );
		pBase->Spawn();
		UTIL_SetOrigin( pBase, vecSpawnPos );
		pBase->SetAbsVelocity( vec3_origin );
		pBase->m_hDeployer = pMarine;
		pBase->PlayDeploySound();
		
		float flAmmo = pBase->GetAmmo();
		CALL_ATTRIB_HOOK_FLOAT( flAmmo, mod_extra_ammo );
		pBase->SetAmmo( flAmmo );

		float flDamageScale = pBase->m_fDamageScale;
		CALL_ATTRIB_HOOK_FLOAT( flDamageScale , mod_damage_done );
		pBase->m_fDamageScale = flDamageScale;

		if ( pElevator )
		{
			pBase->SetParent( pElevator );
		}
	
		pMarine->Weapon_Detach(this);
		Kill();
#endif				
		if (bSentryActive)
			pMarine->SwitchToNextBestWeapon(NULL);
	}
}

void CASW_Weapon_Sentry::Precache()
{
	BaseClass::Precache();
}
