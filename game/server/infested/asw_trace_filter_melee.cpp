#include "cbase.h"
#include "asw_trace_filter_melee.h"
#include "asw_alien.h"
#include "asw_marine.h"
#include "asw_colonist.h"
#include "iservervehicle.h"
#include "player_pickup.h"
#include "util.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_marine_melee_kick_lift;
extern ConVar asw_debug_marine_damage;

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pHandleEntity - 
//			contentsMask - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CASW_Trace_Filter_Melee::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( !StandardFilterRules( pHandleEntity, contentsMask ) )
		return false;

	// we're skipping this so we can melee things we own
	//if ( !PassServerEntityFilter( pHandleEntity, m_pPassEnt ) )
		//return false;

	// Don't test if the game code tells us we should ignore this collision...
	CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
	const CBaseEntity *pEntPass = EntityFromEntityHandle( m_pPassEnt );
	
	// don't hurt ourself
	if (pEntPass == pEntity)
		return false;
	
	if ( pEntity )
	{
		//Msg("%f CASW_Trace_Filter_Melee::ShouldHitEntity %s\n", gpGlobals->curtime, pEntity->GetClassname());
		if ( !pEntity->ShouldCollide( m_collisionGroup, contentsMask ) )
			return false;
		
		if ( !g_pGameRules->ShouldCollide( m_collisionGroup, pEntity->GetCollisionGroup() ) )
			return false;

		if ( pEntity->m_takedamage == DAMAGE_NO )
			return false;

		// Translate the vehicle into its driver for damage
		if ( pEntity->GetServerVehicle() != NULL )
		{
			CBaseEntity *pDriver = pEntity->GetServerVehicle()->GetPassenger();

			if ( pDriver != NULL )
			{
				pEntity = pDriver;
			}
		}

		Vector	attackDir = pEntity->WorldSpaceCenter() - m_dmgInfo->GetAttacker()->WorldSpaceCenter();
		VectorNormalize( attackDir );

		CTakeDamageInfo info = (*m_dmgInfo);				
		CalculateMeleeDamageForce( &info, attackDir, info.GetAttacker()->WorldSpaceCenter(), m_flForceScale );

		// store the hit entity most 'in front' of us
		Vector vecFacing;
		AngleVectors(m_dmgInfo->GetAttacker()->GetAbsAngles(), &vecFacing);
		float fDot = vecFacing.Dot(attackDir);
		if (fDot > m_fBestHitDot && !pEntity->IsWorld())
		{
			m_hBestHit = pEntity;
			m_fBestHitDot = fDot;
		}

		CBaseCombatCharacter *pBCC = info.GetAttacker()->MyCombatCharacterPointer();
		// if a marine is kicking, adjust the melee force
		if (pBCC && pBCC->Classify() == CLASS_PLAYER_ALLY_VITAL)
		{			
			Vector vecFacing;
			AngleVectors(pBCC->GetAbsAngles(), &vecFacing);

			// check it's in front
			if (attackDir.Dot(vecFacing) < 0)
				return false;
			// regulate melee damage force for marines, don't base it on the (random) damage
			float flForceScale = ImpulseScale( 75, 4 );
			Vector vecForce = attackDir * 0.1f + vecFacing * 0.9f;
			vecForce.z = 0;
			VectorNormalize( vecForce );
			vecForce.z = asw_marine_melee_kick_lift.GetFloat();
			VectorNormalize( vecForce );
			float fPitch = UTIL_VecToPitch(vecForce);
			if (asw_debug_marine_damage.GetBool())
				Msg("Force z pitch = %f ", fPitch);
			vecForce *= flForceScale;
			vecForce *= m_flForceScale;
			if (asw_debug_marine_damage.GetBool())
				Msg("Force size = %f %s\n", vecForce.Length(), pEntity->GetClassname());
			info.SetDamageForce( vecForce );
		}

		CBaseCombatCharacter *pVictimBCC = pEntity->MyCombatCharacterPointer();

		// Only do these comparisons between NPCs
		if ( pBCC && pVictimBCC )
		{
			// check there's not actually an obstruction between us
			trace_t tr;
			UTIL_TraceLine(info.GetAttacker()->WorldSpaceCenter(), pVictimBCC->WorldSpaceCenter(),	// check center to center
				MASK_SOLID, info.GetAttacker(), COLLISION_GROUP_NONE, &tr);
				// FClassnameIs(tr.m_pEnt, "asw_door")
			if (tr.DidHit() && tr.m_pEnt && tr.m_pEnt != pVictimBCC )
			{
				UTIL_TraceLine(info.GetAttacker()->GetAbsOrigin() + Vector(0,0, 60), pVictimBCC->GetAbsOrigin() + Vector(0,0, 60),	// check top to top
					MASK_SOLID, info.GetAttacker(), COLLISION_GROUP_NONE, &tr);
				if (tr.DidHit() && tr.m_pEnt && tr.m_pEnt != pVictimBCC )
				{
					//Msg("2nd trace hit %s\n", tr.m_pEnt->GetClassName());
					return false;
				}
			}

			// Can only damage other NPCs that we hate
			if ( m_bDamageAnyNPC || pBCC->IRelationType( pEntity ) == D_HT )
			{
				if ( info.GetDamage() )
				{
					CASW_Alien* pAlien = dynamic_cast<CASW_Alien*>(pEntity);
					if (pAlien)
					{
						pAlien->MeleeBleed(&info);
					}
					else
					{
						CASW_Marine* pMarine = dynamic_cast<CASW_Marine*>(pEntity);
						if (pMarine)
						{
							pMarine->MeleeBleed(&info);
						}
						else
						{
							CASW_Colonist *pColonist = dynamic_cast<CASW_Colonist*>(pEntity);
							if (pColonist)
							{
								pColonist->MeleeBleed(&info);
							}
						}
					}
					pEntity->TakeDamage( info );
				}
				m_pHit = pEntity;
				return true;
			}
		}
		else
		{
			//trace_t tr;
			//UTIL_TraceLine(info.GetAttacker()->WorldSpaceCenter(), pEntity->WorldSpaceCenter(),	// check center to center
				//MASK_SOLID, info.GetAttacker(), COLLISION_GROUP_NONE, &tr);
			// Otherwise just damage passive objects in our way
			if ( info.GetDamage() )
			{
				CASW_Alien* pAlien = dynamic_cast<CASW_Alien*>(pEntity);
				if (pAlien)
					pAlien->MeleeBleed(&info);
				CASW_Marine* pMarine = dynamic_cast<CASW_Marine*>(pEntity);
				if (pMarine)
					pMarine->MeleeBleed(&info);
				CASW_Colonist* pColonist = dynamic_cast<CASW_Colonist*>(pEntity);
				if (pColonist)
					pColonist->MeleeBleed(&info);
				//pEntity->DispatchTraceAttack( info, -attackDir, &tr );
				//UTIL_ImpactTrace( &tr, DMG_SLASH );
				//ApplyMultiDamage();
				pEntity->TakeDamage( info );
			}
		}
	}

	return false;
}