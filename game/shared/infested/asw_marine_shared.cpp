#include "cbase.h"

#ifdef CLIENT_DLL
	#define CASW_Marine C_ASW_Marine
	#define CASW_Weapon C_ASW_Weapon
	#include "c_asw_marine.h"
	#include "c_asw_weapon.h"
	#include "c_asw_player.h"
	#include "c_asw_marine_resource.h"	
	#include "iasw_client_vehicle.h"
	#include "c_te_effect_dispatch.h"
	#include "c_asw_simple_alien.h"
	#include "c_asw_fx.h"
	#include "c_asw_pickup_weapon.h"
	#include "c_asw_shieldbug.h"
	#define CASW_Simple_Alien C_ASW_Simple_Alien
	#define CASW_Pickup_Weapon C_ASW_Pickup_Weapon
	#define CAI_BaseNPC C_AI_BaseNPC
#else
	#include "te_effect_dispatch.h"
	#include "asw_marine.h"
	#include "asw_weapon.h"
	#include "asw_player.h"
	#include "asw_marine_resource.h"
	#include "iasw_vehicle.h"
	#include "iservervehicle.h"
	#include "asw_simple_alien.h"
	#include "asw_pickup_weapon.h"
#endif
#include "asw_gamerules.h"
#include "ai_debug_shared.h"
#include "takedamageinfo.h"
#include "decals.h"
#include "shot_manipulator.h"
#include "effect_dispatch_data.h"
#include "asw_marine_profile.h"
#include "asw_remote_turret_shared.h"
#include "obstacle_pushaway.h"
#include "bone_setup.h"
#include "ammodef.h" 
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "fmtstr.h"
#include "collisionutils.h"
#include "coordsize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// the amount of damage required to make an alien always gib
#define ASW_GIB_DAMAGE_LIMIT 200

extern ConVar	ai_debug_shoot_positions;
ConVar asw_leadership_radius("asw_leadership_radius", "600", FCVAR_REPLICATED, "Radius of the leadership field around NCOs with the leadership skill");
ConVar asw_marine_speed_scale_easy("asw_marine_speed_scale_easy", "0.96", FCVAR_REPLICATED);
ConVar asw_marine_speed_scale_normal("asw_marine_speed_scale_normal", "1.0", FCVAR_REPLICATED);
ConVar asw_marine_speed_scale_hard("asw_marine_speed_scale_hard", "1.0", FCVAR_REPLICATED);
ConVar asw_marine_speed_scale_insane("asw_marine_speed_scale_insane", "1.0", FCVAR_REPLICATED);
ConVar asw_marine_box_collision("asw_marine_box_collision", "1", FCVAR_REPLICATED);
ConVar asw_allow_hull_shots("asw_allow_hull_shots", "1", FCVAR_REPLICATED);

bool CASW_Marine::Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex /*=0*/ ) 
{
	if ( GetHealth() <= 0 )
		return false;

	// check we're actually carrying this weapon in one of our 3 marine slots
	if (GetASWWeapon(0)!= pWeapon && GetASWWeapon(1) != pWeapon && GetASWWeapon(2) != pWeapon)
		return false;

	if (BaseClass::Weapon_Switch( pWeapon, viewmodelindex ))
	{
		if (pWeapon != GetLastWeaponSwitchedTo() && ASWGameRules() && ASWGameRules()->GetGameState() >= ASW_GS_INGAME )
		{
			m_hLastWeaponSwitchedTo = pWeapon;
			DoAnimationEvent( PLAYERANIMEVENT_WEAPON_SWITCH );
		}

		CASW_Weapon* pASWWeapon = dynamic_cast<CASW_Weapon*>(pWeapon);
		if (pASWWeapon)
		{
			pASWWeapon->ApplyWeaponSwitchTime();
		}
		return true;
	}
	
	return false;
}

// allow switching to weapons with no ammo
bool CASW_Marine::Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon )
{
	//if ( !pWeapon->HasAnyAmmo() && !GetAmmoCount( pWeapon->m_iPrimaryAmmoType ) )
		//return false;
	CASW_Weapon* pASWWeapon = dynamic_cast<CASW_Weapon*>(pWeapon);
	if (pASWWeapon && !pASWWeapon->ASWCanBeSelected())
		return false;

	if ( !pWeapon->CanDeploy() )
		return false;
	
	if ( GetActiveWeapon() )
	{
		if ( !GetActiveWeapon()->CanHolster() )
			return false;
	}

	return true;
}

const QAngle& CASW_Marine::ASWEyeAngles( void )
{
	if ( GetCommander() && IsInhabited() )
		return GetCommander()->EyeAngles();

#ifdef CLIENT_DLL
	m_AIEyeAngles = EyeAngles();
	m_AIEyeAngles[PITCH] = m_fAIPitch;
	return m_AIEyeAngles;
#endif

	return EyeAngles();
}

CASW_Weapon* CASW_Marine::GetASWWeapon(int index)
{
	CASW_Weapon* pWeapon = dynamic_cast<CASW_Weapon*>(GetWeapon(index));
	return pWeapon;
}

bool CASW_Marine::IsInfested()
{
	if (!GetMarineResource())
		return false;

	return GetMarineResource()->IsInfested();
}

// forces marine to look towards a certain point
void CASW_Marine::SetFacingPoint(const Vector &vec, float fDuration)
{
#ifdef CLIENT_DLL
	m_vecFacingPoint = vec;
#else
	m_vecFacingPointFromServer = vec;
#endif
	m_fStopFacingPointTime = gpGlobals->curtime + fDuration;
}

// tick emotes, if server sets any emote bool to true, it causes the emote timer
//   to go to 2.0 on all machines and tick down to zero (whereupon it gets set to false again)
void CASW_Marine::TickEmotes(float d)
{
	bEmoteMedic = TickEmote(d, bEmoteMedic, bClientEmoteMedic, fEmoteMedicTime);
	bEmoteAmmo = TickEmote(d, bEmoteAmmo, bClientEmoteAmmo, fEmoteAmmoTime);
	bEmoteSmile = TickEmote(d, bEmoteSmile, bClientEmoteSmile, fEmoteSmileTime);
	bEmoteStop = TickEmote(d, bEmoteStop, bClientEmoteStop, fEmoteStopTime);
	bEmoteGo = TickEmote(d, bEmoteGo, bClientEmoteGo, fEmoteGoTime);
	bEmoteExclaim = TickEmote(d, bEmoteExclaim, bClientEmoteExclaim, fEmoteExclaimTime);
	bEmoteAnimeSmile = TickEmote(d, bEmoteAnimeSmile, bClientEmoteAnimeSmile, fEmoteAnimeSmileTime);
	bEmoteQuestion = TickEmote(d, bEmoteQuestion, bClientEmoteQuestion, fEmoteQuestionTime);	
}

bool CASW_Marine::TickEmote(float d, bool bEmote, bool& bClientEmote, float& fEmoteTime)
{
	if (bEmote != bClientEmote)
	{
		bClientEmote = bEmote;
		if (bEmote)	// started an emote
			fEmoteTime = 2.0;
	}

	if (bEmote)		// if we're doing an emote, tick down the emote timer
	{
		fEmoteTime -= d * 2;
		if (fEmoteTime <= 0)
			bEmote = false;	
	}
	return bEmote;
}

// asw fixme to be + eye height (crouch/no)
Vector CASW_Marine::EyePosition( void ) 
{
	// if we're driving, return the position of our vehicle
	if (IsInVehicle())
	{
#ifdef CLIENT_DLL
		if (GetClientsideVehicle() && GetClientsideVehicle()->GetEntity())
			return GetClientsideVehicle()->GetEntity()->GetAbsOrigin();
#endif
		if (GetASWVehicle() && GetASWVehicle()->GetEntity())
			return GetASWVehicle()->GetEntity()->GetAbsOrigin();
	}
	//if (IsControllingTurret())
	//{
		//return GetRemoteTurret()->GetTurretCamPosition();
	//}
#ifdef CLIENT_DLL
	if (m_bUseLastRenderedEyePosition)
		return m_vecLastRenderedPos + GetViewOffset();
	return GetRenderOrigin() + GetViewOffset();
#else
	return GetAbsOrigin() + GetViewOffset();
#endif
}

void CASW_Marine::AvoidPhysicsProps( CUserCmd *pCmd )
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

	AvoidPushawayProps( this, pCmd );
}

Vector CASW_Marine::Weapon_ShootPosition( )
{
	Vector forward, right, up, v;

	v = GetAbsOrigin();

	if (IsInVehicle() && GetASWVehicle() && GetASWVehicle()->GetEntity())
	{
		v = GetASWVehicle()->GetEntity()->GetAbsOrigin();
#ifdef CLIENT_DLL
		if (gpGlobals->maxClients>1 && GetClientsideVehicle() && GetClientsideVehicle()->GetEntity())
			v = GetClientsideVehicle()->GetEntity()->GetAbsOrigin();		
#endif
	}

	QAngle ang = ASWEyeAngles();
	ang.x = 0;	// clear out pitch, so we're matching the fixes point of our autoaim calcs
	AngleVectors( ang, &forward, &right, &up );
	v = v + up * 55;
	Vector vecSrc = v
					+ forward * 25
					+ right * 4;

	trace_t tr;
	UTIL_TraceLine(v, vecSrc, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr);
	if (tr.fraction < 1.0f)
		return tr.endpos;

	return vecSrc;
}

float CASW_Marine::MaxSpeed()
{
	float speed = 300;
	if (GetMarineResource())
	{
		speed = MarineSkills()->GetSkillBasedValueByMarine(this, ASW_MARINE_SKILL_AGILITY);
	}
	float speedscale = 1.0f;
	// half speed if we're firing or reloading
	if (GetActiveASWWeapon())			
		speedscale = GetActiveASWWeapon()->GetMovementScale();

	// adjust the speed by difficulty level
	switch (ASWGameRules()->GetSkillLevel())
	{
		case 4: speedscale *= asw_marine_speed_scale_insane.GetFloat(); break;
		case 3: speedscale *= asw_marine_speed_scale_hard.GetFloat(); break;
		case 2: speedscale *= asw_marine_speed_scale_normal.GetFloat(); break;
		default: speedscale *= asw_marine_speed_scale_easy.GetFloat(); break;
	}

	// if we're an AI following someone, boost our speed as we get far away
	if (!IsInhabited() && m_hMarineFollowTarget.Get())
	{
		float dist = GetAbsOrigin().DistTo(m_hMarineFollowTarget->GetAbsOrigin());
		dist -= 600;
		float fBoost = clamp<float>(dist / 1200.0f, -0.6f, 1.0f);	// maximum speed boost at 1800 units away
		speedscale *= (1.0f + fBoost * 0.3);	// maximum of + 30% speed
	}
	
	return speed * speedscale;
}

// ammo in weapons this marine is carrying
int CASW_Marine::GetWeaponAmmoCount( int iAmmoIndex )
{
	// find how much is in guns we're carrying
	int iWeapons = WeaponCount();
	int iWeaponAmmo = 0;
	for (int i=0;i<iWeapons;i++)
	{
		CASW_Weapon* pWeapon = GetASWWeapon(i);
		if (pWeapon && pWeapon->GetPrimaryAmmoType() == iAmmoIndex)
			iWeaponAmmo += pWeapon->Clip1();
		if (pWeapon && pWeapon->GetSecondaryAmmoType() == iAmmoIndex)
			iWeaponAmmo += pWeapon->Clip2();
	}

	return iWeaponAmmo;
}

// include ammo in weapons this marine is carrying
int	CASW_Marine::GetWeaponAmmoCount( char *szName )
{
	return GetWeaponAmmoCount( GetAmmoDef()->Index(szName) );
}

// include ammo in weapons this marine is carrying
int CASW_Marine::GetTotalAmmoCount( int iAmmoIndex )
{
	// find how much is in held ammo
	int iSpareAmmo = GetAmmoCount(iAmmoIndex);
	
	// find how much is in guns we're carrying
	int iWeaponAmmo = GetWeaponAmmoCount(iAmmoIndex);;
	
	return iSpareAmmo + iWeaponAmmo;
}

// include ammo in weapons this marine is carrying
int	CASW_Marine::GetTotalAmmoCount( char *szName )
{
	return GetTotalAmmoCount( GetAmmoDef()->Index(szName) );
}

// controlling a turret
bool CASW_Marine::IsControllingTurret()
{
	return (m_hRemoteTurret.Get()!=NULL);
}

CASW_Remote_Turret* CASW_Marine::GetRemoteTurret()
{
	return m_hRemoteTurret.Get();
}

bool CASW_Marine::IsInhabited()
{
	if (!GetMarineResource())
		return false;
	return GetMarineResource()->IsInhabited();
}

void CASW_Marine::FireBullets( const FireBulletsInfo_t &info )
{
	float fPiercingChance = 0;
	if (GetMarineResource() && GetMarineProfile() && GetMarineProfile()->m_bSpecialWeapons)
		fPiercingChance = MarineSkills()->GetSkillBasedValueByMarine(this, ASW_MARINE_SKILL_PIERCING);

	if ( GetActiveWeapon() )
	{
		CALL_ATTRIB_HOOK_FLOAT_ON_OTHER( GetActiveWeapon(), fPiercingChance, mod_piercing );
	}

	if (fPiercingChance > 0)
	{
		FirePenetratingBullets(info, 5, fPiercingChance, 0);
	}
	else
	{
		FireRegularBullets(info);
	}	
}

void CASW_Marine::FireRegularBullets( const FireBulletsInfo_t &info )
{
	static int	tracerCount;
	trace_t		tr;
	CAmmoDef*	pAmmoDef	= GetAmmoDef();
	int			nDamageType	= pAmmoDef->DamageType(info.m_iAmmoType);
	int			nAmmoFlags	= pAmmoDef->Flags(info.m_iAmmoType);

#ifdef GAME_DLL
	if (ASWGameRules())
		ASWGameRules()->m_fLastFireTime = gpGlobals->curtime;
#endif

	bool bDoServerEffects = true;

	int iPlayerDamage = info.m_iPlayerDamage;
	if ( iPlayerDamage == 0 )
	{
		if ( nAmmoFlags & AMMO_INTERPRET_PLRDAMAGE_AS_DAMAGE_TO_PLAYER )
		{
			iPlayerDamage = pAmmoDef->PlrDamage( info.m_iAmmoType );
		}
	}

	// the default attacker is ourselves
	CBaseEntity *pAttacker = info.m_pAttacker ? info.m_pAttacker : this;

	// Make sure we don't have a dangling damage target from a recursive call
	if ( g_MultiDamage.GetTarget() != NULL )
	{
		ApplyMultiDamage();
	}
	  
	ClearMultiDamage();
	g_MultiDamage.SetDamageType( nDamageType | DMG_NEVERGIB );

	Vector vecDir;
	Vector vecEnd;
	Vector vecFinalDir;	// bullet's final direction can be changed by passing through a portal
	
	CTraceFilterSkipTwoEntities traceFilter( this, info.m_pAdditionalIgnoreEnt, COLLISION_GROUP_NONE );

	int iSeed = CBaseEntity::GetPredictionRandomSeed() & 255;

	CShotManipulator Manipulator( info.m_vecDirShooting );

	bool bDoImpacts = false;
	bool bDoTracers = false;
	
	for (int iShot = 0; iShot < info.m_iShots; iShot++)
	{
		bool bHitWater = false;
		bool bHitGlass = false;

		// Prediction is only usable on players
		RandomSeed( iSeed + iShot );	// init random system with this seed

		if (info.m_vecSpread[0] < 0)	// weapon wants simple random spread, not gaussian
		{
			QAngle angChange(info.m_vecSpread[0] * random->RandomFloat(-0.5f, 0.5f),
							info.m_vecSpread[1] * random->RandomFloat(-0.5f, 0.5f),
							info.m_vecSpread[2] * random->RandomFloat(-0.5f, 0.5f));
			matrix3x4_t matrix;
			AngleMatrix( angChange, matrix );
			VectorTransform(info.m_vecDirShooting, matrix, vecDir);
		}
		else
		{
			// If we're firing multiple shots, and the first shot has to be bang on target, ignore spread
			if ( iShot == 0 && info.m_iShots > 1 && (info.m_nFlags & FIRE_BULLETS_FIRST_SHOT_ACCURATE) )
			{
				vecDir = Manipulator.GetShotDirection();
			}
			else
			{
				if (info.m_nFlags & FIRE_BULLETS_ANGULAR_SPREAD)
					vecDir = Manipulator.ApplyAngularSpread( info.m_vecSpread );
				else
					vecDir = Manipulator.ApplySpread( info.m_vecSpread );
			}
		}

		vecEnd = info.m_vecSrc + vecDir * info.m_flDistance;

		if( (info.m_nFlags & FIRE_BULLETS_HULL) != 0 && asw_allow_hull_shots.GetBool())
		{
			// hulls that make it easier to hit targets with the shotgun.
			AI_TraceHull( info.m_vecSrc, vecEnd, Vector( -3, -3, -3 ), Vector( 3, 3, 3 ), MASK_SHOT, &traceFilter, &tr );
		}
		else
		{
			AI_TraceLine(info.m_vecSrc, vecEnd, MASK_SHOT, &traceFilter, &tr);
		}		

		vecFinalDir = tr.endpos - tr.startpos;
		if (vecFinalDir == vec3_origin)
		{
			vecFinalDir = info.m_vecDirShooting;
		}
		VectorNormalize( vecFinalDir );

#ifdef GAME_DLL
		if ( ai_debug_shoot_positions.GetBool() )
			NDebugOverlay::Line(info.m_vecSrc, vecEnd, 255, 255, 255, false, .1 );
#endif

		// Now hit all triggers along the ray that respond to shots...
		// Clip the ray to the first collided solid returned from traceline
		CTakeDamageInfo triggerInfo( pAttacker, pAttacker, info.m_iDamage, nDamageType );
		CalculateBulletDamageForce( &triggerInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
		triggerInfo.ScaleDamageForce( info.m_flDamageForceScale );
		triggerInfo.SetAmmoType( info.m_iAmmoType );
#ifdef GAME_DLL
		TraceAttackToTriggers( triggerInfo, tr.startpos, tr.endpos, vecFinalDir );
#endif

		// Make sure given a valid bullet type
		if (info.m_iAmmoType == -1)
		{
			DevMsg("ERROR: Undefined ammo type!\n");
			return;
		}

		Vector vecTracerDest = tr.endpos;

		// do damage, paint decals
		if (tr.fraction != 1.0)
		{
#ifdef GAME_DLL
			// For shots that don't need persistance
			int soundEntChannel = ( info.m_nFlags&FIRE_BULLETS_TEMPORARY_DANGER_SOUND ) ? SOUNDENT_CHANNEL_BULLET_IMPACT : SOUNDENT_CHANNEL_UNSPECIFIED;

			CSoundEnt::InsertSound( SOUND_BULLET_IMPACT, tr.endpos, 200, 0.5, this, soundEntChannel );
#endif

			// See if the bullet ended up underwater + started out of the water
			if ( !bHitWater && ( enginetrace->GetPointContents( tr.endpos ) & (CONTENTS_WATER|CONTENTS_SLIME) ) )
			{
				bHitWater = HandleShotImpactingWater( info, vecEnd, &traceFilter, &vecTracerDest );
			}

			float flActualDamage = info.m_iDamage;

			// If we hit a player, and we have player damage specified, use that instead
			// Adrian: Make sure to use the currect value if we hit a vehicle the player is currently driving.
			if ( iPlayerDamage )
			{
				if ( tr.m_pEnt->IsPlayer() )
				{
					flActualDamage = iPlayerDamage;
				}
#ifdef GAME_DLL
				else if ( tr.m_pEnt->GetServerVehicle() )
				{
					if ( tr.m_pEnt->GetServerVehicle()->GetPassenger() && tr.m_pEnt->GetServerVehicle()->GetPassenger()->IsPlayer() )
					{
						flActualDamage = iPlayerDamage;
					}
				}
#endif
			}

			int nActualDamageType = nDamageType;
			if ( flActualDamage == 0.0 )
			{
				flActualDamage = g_pGameRules->GetAmmoDamage( pAttacker, tr.m_pEnt, info.m_iAmmoType );
			}
			else
			{
				nActualDamageType = nDamageType | ((flActualDamage > ASW_GIB_DAMAGE_LIMIT) ? DMG_ALWAYSGIB : DMG_NEVERGIB );
			}

			if ( !bHitWater || ((info.m_nFlags & FIRE_BULLETS_DONT_HIT_UNDERWATER) == 0) )
			{
				// Damage specified by function parameter
				CTakeDamageInfo dmgInfo( this, pAttacker, flActualDamage, nActualDamageType );
				CalculateBulletDamageForce( &dmgInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
				dmgInfo.ScaleDamageForce( info.m_flDamageForceScale );
				dmgInfo.SetAmmoType( info.m_iAmmoType );
				tr.m_pEnt->DispatchTraceAttack( dmgInfo, vecFinalDir, &tr );
			
				if ( !bHitWater || (info.m_nFlags & FIRE_BULLETS_ALLOW_WATER_SURFACE_IMPACTS) )
				{
					if ( bDoServerEffects == true )
					{
						DoImpactEffect( tr, nDamageType );
					}
					else
					{
						bDoImpacts = true;
					}
				}
				else
				{
					// We may not impact, but we DO need to affect ragdolls on the client
					CEffectData data;
					data.m_vStart = tr.startpos;
					data.m_vOrigin = tr.endpos;
					data.m_nDamageType = nDamageType;
					
					DispatchEffect( "RagdollImpact", data );
				}
	
#ifdef GAME_DLL
				if ( nAmmoFlags & AMMO_FORCE_DROP_IF_CARRIED )
				{
					// Make sure if the player is holding this, he drops it
					Pickup_ForcePlayerToDropThisObject( tr.m_pEnt );		
				}
#endif
			}
		}

		// See if we hit glass
		if ( tr.m_pEnt != NULL )
		{
#ifdef GAME_DLL
			surfacedata_t *psurf = physprops->GetSurfaceData( tr.surface.surfaceProps );
			if ( ( psurf != NULL ) && ( psurf->game.material == CHAR_TEX_GLASS ) && ( tr.m_pEnt->ClassMatches( "func_breakable" ) ) )
			{
				bHitGlass = true;
			}
#endif
		}

		if ( ( info.m_iTracerFreq != 0 ) && ( tracerCount++ % info.m_iTracerFreq ) == 0 && ( bHitGlass == false ) )
		{
			if ( bDoServerEffects == true )
			{
				Vector vecTracerSrc = vec3_origin;
				ComputeTracerStartPosition( info.m_vecSrc, &vecTracerSrc );

				trace_t Tracer;
				Tracer = tr;
				Tracer.endpos = vecTracerDest;

				MakeTracer( vecTracerSrc, Tracer, pAmmoDef->TracerType(info.m_iAmmoType) );
			}
			else
			{
				bDoTracers = true;
			}
		}
		// See if we should pass through glass
#ifdef GAME_DLL
		if ( bHitGlass )
		{
			HandleShotImpactingGlass( info, tr, vecFinalDir, &traceFilter );
		}
#endif

		//iSeed++;
	}

#ifdef GAME_DLL
	ApplyMultiDamage();
#endif
}

// fire bullets that will pass through NPCs, potentially hurting a whole bunch in a row
void CASW_Marine::FirePenetratingBullets( const FireBulletsInfo_t &info, int iMaxPenetrate, float fPenetrateChance, int iSeedPlus, bool bAllowChange, Vector *pPiercingTracerEnd )
{
	if (iMaxPenetrate < 0)
		return;

#ifdef GAME_DLL
	if (ASWGameRules())
		ASWGameRules()->m_fLastFireTime = gpGlobals->curtime;
#endif

	static int	tracerCount;
	trace_t		tr;
	CAmmoDef*	pAmmoDef	= GetAmmoDef();
	int			nDamageType	= pAmmoDef->DamageType(info.m_iAmmoType);
	int			nAmmoFlags	= pAmmoDef->Flags(info.m_iAmmoType);
	
	Vector vecPiercingTracerEnd(0,0,0);

	bool bDoServerEffects = true;

#if defined( HL2MP ) && defined( GAME_DLL )
	bDoServerEffects = false;
#endif

	int iPlayerDamage = info.m_iPlayerDamage;
	if ( iPlayerDamage == 0 )
	{
		if ( nAmmoFlags & AMMO_INTERPRET_PLRDAMAGE_AS_DAMAGE_TO_PLAYER )
		{
			iPlayerDamage = pAmmoDef->PlrDamage( info.m_iAmmoType );
		}
	}

	// the default attacker is ourselves
	CBaseEntity *pAttacker = info.m_pAttacker ? info.m_pAttacker : this;

	// Make sure we don't have a dangling damage target from a recursive call
	if ( g_MultiDamage.GetTarget() != NULL )
	{
		ApplyMultiDamage();
	}
	  
	ClearMultiDamage();
	g_MultiDamage.SetDamageType( nDamageType | DMG_NEVERGIB );

	Vector vecDir;
	Vector vecEnd;
	Vector vecFinalDir;	// bullet's final direction can be changed by passing through a portal
	
	CTraceFilterSkipTwoEntities traceFilter( this, info.m_pAdditionalIgnoreEnt, COLLISION_GROUP_NONE );

	// Prediction is only usable on players
	int iSeed = (CBaseEntity::GetPredictionRandomSeed() + iSeedPlus ) & 255;

#if defined( HL2MP ) && defined( GAME_DLL )
	int iEffectSeed = iSeed;
#endif
	CShotManipulator Manipulator( info.m_vecDirShooting );

	bool bDoImpacts = false;
	
	for (int iShot = 0; iShot < info.m_iShots; iShot++)
	{
		bool bHitWater = false;
		bool bHitGlass = false;

		// Prediction is only usable on players		
		RandomSeed( iSeed + iShot );	// init random system with this seed

		if (pPiercingTracerEnd != NULL)	// if this is a refire, don't alter trajectory randomly again
		{
			vecDir = Manipulator.GetShotDirection();
		}
		else
		{
			// If we're firing multiple shots, and the first shot has to be bang on target, ignore spread
			if ( iShot == 0 && info.m_iShots > 1 && (info.m_nFlags & FIRE_BULLETS_FIRST_SHOT_ACCURATE) )
			{
				vecDir = Manipulator.GetShotDirection();
			}
			else
			{
				if (info.m_nFlags & FIRE_BULLETS_ANGULAR_SPREAD)
					vecDir = Manipulator.ApplyAngularSpread( info.m_vecSpread );
				else
					vecDir = Manipulator.ApplySpread( info.m_vecSpread );
			}
		}

		vecEnd = info.m_vecSrc + vecDir * info.m_flDistance;

		if( (info.m_nFlags & FIRE_BULLETS_HULL) != 0 && asw_allow_hull_shots.GetBool())
		{
			if (pPiercingTracerEnd == NULL)	// if this is the first trace from a shotgun, do a short wide hull search first, to catch those annoying cases where an alien is just sitting underneath our gun
			{
				AI_TraceHull( info.m_vecSrc, info.m_vecSrc + vecDir * 30, Vector( -10, -10, -10 ), Vector( 10, 10, 10 ), MASK_SHOT, &traceFilter, &tr );
#ifdef GAME_DLL
				if ( ai_debug_shoot_positions.GetBool() )
				{
					NDebugOverlay::SweptBox(info.m_vecSrc, info.m_vecSrc + vecDir * 30, Vector( -10, -10, -10 ), Vector( 10, 10, 10 ), QAngle(0,0,0), 255, 255, 0, 255, 10);
				}
#endif

				// if we didn't hit anything, then do a normal thin trace
				if (!tr.DidHit() || tr.DidHitWorld())
				{
					// hulls that make it easier to hit targets with the shotgun.
					AI_TraceHull( info.m_vecSrc, vecEnd, Vector( -3, -3, -3 ), Vector( 3, 3, 3 ), MASK_SHOT, &traceFilter, &tr );
				}
			}
			else
			{
				// hulls that make it easier to hit targets with the shotgun.
				AI_TraceHull( info.m_vecSrc, vecEnd, Vector( -3, -3, -3 ), Vector( 3, 3, 3 ), MASK_SHOT, &traceFilter, &tr );
			}
		}
		else
		{
			AI_TraceLine(info.m_vecSrc, vecEnd, MASK_SHOT, &traceFilter, &tr);
		}

		vecFinalDir = tr.endpos - tr.startpos;
		if (vecFinalDir == vec3_origin)
		{
			vecFinalDir = info.m_vecDirShooting;
		}
		VectorNormalize( vecFinalDir );

#ifdef GAME_DLL
		if ( ai_debug_shoot_positions.GetBool() )
		{
			if( (info.m_nFlags & FIRE_BULLETS_HULL) != 0 && asw_allow_hull_shots.GetBool())
			{
				NDebugOverlay::SweptBox(info.m_vecSrc, vecEnd, Vector( -3, -3, -3 ), Vector( 3, 3, 3 ), QAngle(0,0,0), 255, 255, 0, 255, 10);
			}
			else
			{
				NDebugOverlay::Line(info.m_vecSrc, vecEnd, 255, 255, 255, false, .1 );
			}
		}
#endif

		// Now hit all triggers along the ray that respond to shots...
		// Clip the ray to the first collided solid returned from traceline
		CTakeDamageInfo triggerInfo( pAttacker, pAttacker, info.m_iDamage, nDamageType );
		CalculateBulletDamageForce( &triggerInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
		triggerInfo.ScaleDamageForce( info.m_flDamageForceScale );
		triggerInfo.SetAmmoType( info.m_iAmmoType );
#ifdef GAME_DLL
		TraceAttackToTriggers( triggerInfo, tr.startpos, tr.endpos, vecFinalDir );
#endif

		// Make sure given a valid bullet type
		if (info.m_iAmmoType == -1)
		{
			DevMsg("ERROR: Undefined ammo type!\n");
			return;
		}

		Vector vecTracerDest = tr.endpos;

		vecPiercingTracerEnd = vecTracerDest;	// set to the end point of our trace.  If we recurse, then this gets filled in by a child call

		// do damage, paint decals
		if (tr.fraction != 1.0)
		{
#ifdef GAME_DLL
		
			// For shots that don't need persistance
			int soundEntChannel = ( info.m_nFlags&FIRE_BULLETS_TEMPORARY_DANGER_SOUND ) ? SOUNDENT_CHANNEL_BULLET_IMPACT : SOUNDENT_CHANNEL_UNSPECIFIED;

			CSoundEnt::InsertSound( SOUND_BULLET_IMPACT, tr.endpos, 200, 0.5, this, soundEntChannel );
#endif

			// See if the bullet ended up underwater + started out of the water
			if ( !bHitWater && ( enginetrace->GetPointContents( tr.endpos ) & (CONTENTS_WATER|CONTENTS_SLIME) ) )
			{
				bHitWater = HandleShotImpactingWater( info, vecEnd, &traceFilter, &vecTracerDest );
			}

			float flActualDamage = info.m_iDamage;

			// If we hit a player, and we have player damage specified, use that instead
			// Adrian: Make sure to use the currect value if we hit a vehicle the player is currently driving.
			if ( iPlayerDamage )
			{
				if ( tr.m_pEnt->IsPlayer() )
				{
					flActualDamage = iPlayerDamage;
				}
#ifdef GAME_DLL
				else if ( tr.m_pEnt->GetServerVehicle() )
				{
					if ( tr.m_pEnt->GetServerVehicle()->GetPassenger() && tr.m_pEnt->GetServerVehicle()->GetPassenger()->IsPlayer() )
					{
						flActualDamage = iPlayerDamage;
					}
				}
#endif
			}

			int nActualDamageType = nDamageType;
			if ( flActualDamage == 0.0 )
			{
				flActualDamage = g_pGameRules->GetAmmoDamage( pAttacker, tr.m_pEnt, info.m_iAmmoType );
			}
			else
			{
				// asw - upped the number on this  so the railgun doesn't always gib things
				nActualDamageType = nDamageType | ((flActualDamage > ASW_GIB_DAMAGE_LIMIT ) ? DMG_ALWAYSGIB : DMG_NEVERGIB );
			}

			if ( !bHitWater || ((info.m_nFlags & FIRE_BULLETS_DONT_HIT_UNDERWATER) == 0) )
			{
				// Damage specified by function parameter
				CTakeDamageInfo dmgInfo( this, pAttacker, flActualDamage, nActualDamageType );
				CalculateBulletDamageForce( &dmgInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
				dmgInfo.ScaleDamageForce( info.m_flDamageForceScale );
				dmgInfo.SetAmmoType( info.m_iAmmoType );
				tr.m_pEnt->DispatchTraceAttack( dmgInfo, vecFinalDir, &tr );
			
				if ( !bHitWater || (info.m_nFlags & FIRE_BULLETS_ALLOW_WATER_SURFACE_IMPACTS) )
				{
					if ( bDoServerEffects == true )
					{
						DoImpactEffect( tr, nDamageType );
					}
					else
					{
						bDoImpacts = true;
					}
				}
				else
				{
					// We may not impact, but we DO need to affect ragdolls on the client
					CEffectData data;
					data.m_vStart = tr.startpos;
					data.m_vOrigin = tr.endpos;
					data.m_nDamageType = nDamageType;
					
					DispatchEffect( "RagdollImpact", data );
				}
	
#ifdef GAME_DLL
				if ( nAmmoFlags & AMMO_FORCE_DROP_IF_CARRIED )
				{
					// Make sure if the player is holding this, he drops it
					Pickup_ForcePlayerToDropThisObject( tr.m_pEnt );		
				}
#endif
			}
		}

		// See if we hit glass
		if ( tr.m_pEnt != NULL )
		{
#ifdef GAME_DLL
			surfacedata_t *psurf = physprops->GetSurfaceData( tr.surface.surfaceProps );
			if ( ( psurf != NULL ) && ( psurf->game.material == CHAR_TEX_GLASS ) && ( tr.m_pEnt->ClassMatches( "func_breakable" ) ) )
			{
				bHitGlass = true;
			}
#endif
		}
		float fDiceRoll = 0;
		if ( CBaseEntity::GetPredictionRandomSeed() != -1 )
		{
			// if we're predicting, use a shared float
			fDiceRoll = SharedRandomFloat("Piercing", 0.0f, 1.0f);
		}
		else
		{
			fDiceRoll = RandomFloat( 0.0f, 1.0f );
		}
		bool bPierce = ( fDiceRoll < fPenetrateChance) && !bHitGlass && !tr.DidHitWorld();
		if (bPierce)
		{
			CAI_BaseNPC *pNPC = dynamic_cast<CAI_BaseNPC*>(tr.m_pEnt);
			CASW_Simple_Alien *pAlien = dynamic_cast<CASW_Simple_Alien*>(tr.m_pEnt);
			if (pNPC || pAlien)
			{
#ifdef GAME_DLL
				if ( tr.m_pEnt->Classify() == CLASS_COMBINE_HUNTER )		// don't let bullets pass through shieldbugs
#else
				if ( dynamic_cast<C_ASW_Shieldbug*>( tr.m_pEnt ) )
#endif
				{
					bPierce = false;
				}
				else if ((info.m_nFlags & FIRE_BULLETS_NO_PIERCING_SPARK) == 0)
				{
					CEffectData	data;
					data.m_vOrigin = tr.endpos;
					data.m_vNormal = vecDir;
					CPASFilter filter( data.m_vOrigin );
					//filter.SetIgnorePredictionCull(true);
					DispatchEffect( filter, 0.0, "PierceSpark", data );
				}
			}
			else
			{
				bPierce = false;	// don't pierce non-aliens
			}
		}

		// See if we should pass through glass
#ifdef GAME_DLL
		if ( bHitGlass )
		{
			HandleShotImpactingGlass( info, tr, vecFinalDir, &traceFilter );
		}

		// if we hit an entity and aren't at shot end, then see about firing another bullet
		else
#endif
		{
			{			
#ifdef GAME_DLL
				ApplyMultiDamage();		// apply the previous damage, since it'll get cleared when we refire
#endif
				if (bPierce)
				{					
					// Refire the round, as if starting from behind the NPC
					FireBulletsInfo_t behindNPCInfo(info);
					behindNPCInfo.m_iShots = 1;
					behindNPCInfo.m_vecSrc = tr.endpos;
					behindNPCInfo.m_vecDirShooting = vecDir;
					behindNPCInfo.m_vecSpread = vec3_origin;
					behindNPCInfo.m_flDistance = info.m_flDistance*( 1.0f - tr.fraction );
					behindNPCInfo.m_pAdditionalIgnoreEnt = tr.m_pEnt;	

					// alter the angle so we're more likely to hit another enemy
					float zdiff = tr.m_pEnt->GetAbsOrigin().z - GetAbsOrigin().z;
					if (fabs(zdiff) < 70 && bAllowChange)	// alien and marine are roughly on the same floor, let's flatten our penetrated shot, so it's more likely to hit another
					{
						behindNPCInfo.m_vecDirShooting.z = 0;
						behindNPCInfo.m_vecDirShooting.NormalizeInPlace();
					}
					FirePenetratingBullets( behindNPCInfo, --iMaxPenetrate, fPenetrateChance, iSeedPlus, bAllowChange, &vecPiercingTracerEnd);
						// this function returns with vecPiercingTracerEnd set to the end of the tracer
				}
			}
		}

		if ( ( info.m_iTracerFreq != 0 ) && ( tracerCount++ % info.m_iTracerFreq ) == 0 && ( bHitGlass == false ) )
		{
			if ( bDoServerEffects == true && pPiercingTracerEnd == NULL)	// only the very first call in a firepene chain actually makes a tracer
			{
				Vector vecTracerSrc = vec3_origin;
				ComputeTracerStartPosition( info.m_vecSrc, &vecTracerSrc );

				trace_t Tracer;
				Tracer = tr;
				Tracer.endpos = vecPiercingTracerEnd;

				// if we were a hull, move our endpoint nearer the wall so impact effects work 
				if( (info.m_nFlags & FIRE_BULLETS_HULL) != 0 && asw_allow_hull_shots.GetBool())
				{
					Tracer.endpos += vecFinalDir * 2.9f;
				}
				MakeTracer( vecTracerSrc, Tracer, pAmmoDef->TracerType(info.m_iAmmoType) );
			}
		}
		// if we're a child call, then let our parent know where our tracer ended
		if (pPiercingTracerEnd != NULL)
		{
			*pPiercingTracerEnd = vecPiercingTracerEnd;
		}
	}

#ifdef GAME_DLL
	ApplyMultiDamage();
#endif
}

void CASW_Marine::FireBouncingBullets( const FireBulletsInfo_t &info, int iMaxBounce, int iSeedPlus )
{
	if (iMaxBounce < 0)
		return;

#ifdef GAME_DLL
	if (ASWGameRules())
		ASWGameRules()->m_fLastFireTime = gpGlobals->curtime;
#endif

	static int	tracerCount;
	trace_t		tr;
	CAmmoDef*	pAmmoDef	= GetAmmoDef();
	int			nDamageType	= pAmmoDef->DamageType(info.m_iAmmoType);
	int			nAmmoFlags	= pAmmoDef->Flags(info.m_iAmmoType);
	
	bool bDoServerEffects = true;

	int iPlayerDamage = info.m_iPlayerDamage;
	if ( iPlayerDamage == 0 )
	{
		if ( nAmmoFlags & AMMO_INTERPRET_PLRDAMAGE_AS_DAMAGE_TO_PLAYER )
		{
			iPlayerDamage = pAmmoDef->PlrDamage( info.m_iAmmoType );
		}
	}

	// the default attacker is ourselves
	CBaseEntity *pAttacker = info.m_pAttacker ? info.m_pAttacker : this;

	// Make sure we don't have a dangling damage target from a recursive call
	if ( g_MultiDamage.GetTarget() != NULL )
	{
		ApplyMultiDamage();
	}
	  
	ClearMultiDamage();
	g_MultiDamage.SetDamageType( nDamageType | DMG_NEVERGIB );

	Vector vecDir;
	Vector vecEnd;
	Vector vecFinalDir;	// bullet's final direction can be changed by passing through a portal
	
	CTraceFilterSkipTwoEntities traceFilter( this, info.m_pAdditionalIgnoreEnt, COLLISION_GROUP_NONE );

	int iSeed = (CBaseEntity::GetPredictionRandomSeed() + iSeedPlus ) & 255;

	CShotManipulator Manipulator( info.m_vecDirShooting );

	bool bDoImpacts = false;
	bool bDoTracers = false;
	
	for (int iShot = 0; iShot < info.m_iShots; iShot++)
	{
		bool bHitWater = false;
		bool bHitGlass = false;

		// Prediction is only usable on players
		RandomSeed( iSeed + iShot );	// init random system with this seed

		if (info.m_vecSpread[0] < 0)	// weapon wants simple random spread, not gaussian
		{
			QAngle angChange(info.m_vecSpread[0] * random->RandomFloat(-0.5f, 0.5f),
							info.m_vecSpread[1] * random->RandomFloat(-0.5f, 0.5f),
							info.m_vecSpread[2] * random->RandomFloat(-0.5f, 0.5f));
			matrix3x4_t matrix;
			AngleMatrix( angChange, matrix );
			VectorTransform(info.m_vecDirShooting, matrix, vecDir);
		}
		else
		{
			// If we're firing multiple shots, and the first shot has to be bang on target, ignore spread
			if ( iShot == 0 && info.m_iShots > 1 && (info.m_nFlags & FIRE_BULLETS_FIRST_SHOT_ACCURATE) )
			{
				vecDir = Manipulator.GetShotDirection();
			}
			else
			{
				if (info.m_nFlags & FIRE_BULLETS_ANGULAR_SPREAD)
					vecDir = Manipulator.ApplyAngularSpread( info.m_vecSpread );
				else
					vecDir = Manipulator.ApplySpread( info.m_vecSpread );
			}
		}

		vecEnd = info.m_vecSrc + vecDir * info.m_flDistance;

		if( (info.m_nFlags & FIRE_BULLETS_HULL) != 0 && asw_allow_hull_shots.GetBool())
		{
			// hulls that make it easier to hit targets with the shotgun.
			AI_TraceHull( info.m_vecSrc, vecEnd, Vector( -3, -3, -3 ), Vector( 3, 3, 3 ), MASK_SHOT, &traceFilter, &tr );
		}
		else
		{
			AI_TraceLine(info.m_vecSrc, vecEnd, MASK_SHOT, &traceFilter, &tr);
		}		

		vecFinalDir = tr.endpos - tr.startpos;
		if (vecFinalDir == vec3_origin)
		{
			vecFinalDir = info.m_vecDirShooting;
		}
		VectorNormalize( vecFinalDir );

#ifdef GAME_DLL
		if ( ai_debug_shoot_positions.GetBool() )
			NDebugOverlay::Line(info.m_vecSrc, vecEnd, 255, 255, 255, false, .1 );
#endif

		// Now hit all triggers along the ray that respond to shots...
		// Clip the ray to the first collided solid returned from traceline
		CTakeDamageInfo triggerInfo( pAttacker, pAttacker, info.m_iDamage, nDamageType );
		CalculateBulletDamageForce( &triggerInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
		triggerInfo.ScaleDamageForce( info.m_flDamageForceScale );
		triggerInfo.SetAmmoType( info.m_iAmmoType );
#ifdef GAME_DLL
		TraceAttackToTriggers( triggerInfo, tr.startpos, tr.endpos, vecFinalDir );
#endif

		// Make sure given a valid bullet type
		if (info.m_iAmmoType == -1)
		{
			DevMsg("ERROR: Undefined ammo type!\n");
			return;
		}

		Vector vecTracerDest = tr.endpos;

		// do damage, paint decals
		if (tr.fraction != 1.0)
		{
#ifdef GAME_DLL
			// For shots that don't need persistance
			int soundEntChannel = ( info.m_nFlags&FIRE_BULLETS_TEMPORARY_DANGER_SOUND ) ? SOUNDENT_CHANNEL_BULLET_IMPACT : SOUNDENT_CHANNEL_UNSPECIFIED;

			CSoundEnt::InsertSound( SOUND_BULLET_IMPACT, tr.endpos, 200, 0.5, this, soundEntChannel );
#endif

			// See if the bullet ended up underwater + started out of the water
			if ( !bHitWater && ( enginetrace->GetPointContents( tr.endpos ) & (CONTENTS_WATER|CONTENTS_SLIME) ) )
			{
				bHitWater = HandleShotImpactingWater( info, vecEnd, &traceFilter, &vecTracerDest );
			}

			float flActualDamage = info.m_iDamage;

			// If we hit a player, and we have player damage specified, use that instead
			// Adrian: Make sure to use the currect value if we hit a vehicle the player is currently driving.
			if ( iPlayerDamage )
			{
				if ( tr.m_pEnt->IsPlayer() )
				{
					flActualDamage = iPlayerDamage;
				}
#ifdef GAME_DLL
				else if ( tr.m_pEnt->GetServerVehicle() )
				{
					if ( tr.m_pEnt->GetServerVehicle()->GetPassenger() && tr.m_pEnt->GetServerVehicle()->GetPassenger()->IsPlayer() )
					{
						flActualDamage = iPlayerDamage;
					}
				}
#endif
			}

			int nActualDamageType = nDamageType;
			if ( flActualDamage == 0.0 )
			{
				flActualDamage = g_pGameRules->GetAmmoDamage( pAttacker, tr.m_pEnt, info.m_iAmmoType );
			}
			else
			{
				nActualDamageType = nDamageType | ((flActualDamage > ASW_GIB_DAMAGE_LIMIT) ? DMG_ALWAYSGIB : DMG_NEVERGIB );
			}

			if ( !bHitWater || ((info.m_nFlags & FIRE_BULLETS_DONT_HIT_UNDERWATER) == 0) )
			{
				// Damage specified by function parameter
				CTakeDamageInfo dmgInfo( this, pAttacker, flActualDamage, nActualDamageType );
				CalculateBulletDamageForce( &dmgInfo, info.m_iAmmoType, vecFinalDir, tr.endpos );
				dmgInfo.ScaleDamageForce( info.m_flDamageForceScale );
				dmgInfo.SetAmmoType( info.m_iAmmoType );
				tr.m_pEnt->DispatchTraceAttack( dmgInfo, vecFinalDir, &tr );
			
				if ( !bHitWater || (info.m_nFlags & FIRE_BULLETS_ALLOW_WATER_SURFACE_IMPACTS) )
				{
					if ( bDoServerEffects == true )
					{
						DoImpactEffect( tr, nDamageType );
					}
					else
					{
						bDoImpacts = true;
					}
				}
				else
				{
					// We may not impact, but we DO need to affect ragdolls on the client
					CEffectData data;
					data.m_vStart = tr.startpos;
					data.m_vOrigin = tr.endpos;
					data.m_nDamageType = nDamageType;
					
					DispatchEffect( "RagdollImpact", data );
				}
	
#ifdef GAME_DLL
				if ( nAmmoFlags & AMMO_FORCE_DROP_IF_CARRIED )
				{
					// Make sure if the player is holding this, he drops it
					Pickup_ForcePlayerToDropThisObject( tr.m_pEnt );		
				}
#endif
			}
		}

		// See if we hit glass
		if ( tr.m_pEnt != NULL )
		{
#ifdef GAME_DLL
			surfacedata_t *psurf = physprops->GetSurfaceData( tr.surface.surfaceProps );
			if ( ( psurf != NULL ) && ( psurf->game.material == CHAR_TEX_GLASS ) && ( tr.m_pEnt->ClassMatches( "func_breakable" ) ) )
			{
				bHitGlass = true;
			}
#endif
		}

		if ( ( info.m_iTracerFreq != 0 ) && ( tracerCount++ % info.m_iTracerFreq ) == 0 && ( bHitGlass == false ) )
		{
			if ( bDoServerEffects == true )
			{
				if (iMaxBounce == 5) // bad hardcoded number for ricochet gun
				{
					Vector vecTracerSrc = vec3_origin;
					ComputeTracerStartPosition( info.m_vecSrc, &vecTracerSrc );

					trace_t Tracer;
					Tracer = tr;
					Tracer.endpos = vecTracerDest;

					MakeTracer( vecTracerSrc, Tracer, pAmmoDef->TracerType(info.m_iAmmoType) );
				}
				else
				{
					Vector vecTracerSrc = info.m_vecSrc;
					trace_t Tracer;
					Tracer = tr;
					Tracer.endpos = vecTracerDest;

					MakeUnattachedTracer( vecTracerSrc, Tracer, pAmmoDef->TracerType(info.m_iAmmoType) );
				}
			}
			else
			{
				bDoTracers = true;
			}
		}
		// See if we should pass through glass
#ifdef GAME_DLL
		if ( bHitGlass )
		{
			HandleShotImpactingGlass( info, tr, vecFinalDir, &traceFilter );
		}
#endif

		if ( tr.DidHitWorld() )
		{
			// Refire the round, bouncing off the surface
			FireBulletsInfo_t BouncingShotInfo(info);
			BouncingShotInfo.m_iShots = 1;
			BouncingShotInfo.m_vecSrc = tr.endpos;
			BouncingShotInfo.m_vecDirShooting = vecDir;
			// reflect the X+Y off the surface (leave Z intact so the shot is more likely to stay flat and hit enemies)
			float proj = (BouncingShotInfo.m_vecDirShooting).Dot( tr.plane.normal );
			VectorMA( BouncingShotInfo.m_vecDirShooting, -proj*2, tr.plane.normal, BouncingShotInfo.m_vecDirShooting );
			BouncingShotInfo.m_vecDirShooting.z = vecDir.z;

			BouncingShotInfo.m_vecSpread = vec3_origin;
			BouncingShotInfo.m_flDistance = info.m_flDistance*( 1.0f - tr.fraction );
			BouncingShotInfo.m_pAdditionalIgnoreEnt = NULL;			

#ifdef GAME_DLL
			ApplyMultiDamage();		// apply the previous damage, since it'll get cleared when we refire
			int iAliensKilledBeforeBounce = GetMarineResource() ? GetMarineResource()->m_iAliensKilled.Get() : 0;
#endif			
			FireBouncingBullets( BouncingShotInfo, --iMaxBounce );

#ifdef GAME_DLL
			if (GetMarineResource())
			{
				int iAliensKilledByBounce = GetMarineResource()->m_iAliensKilled.Get() - iAliensKilledBeforeBounce;
				GetMarineResource()->m_iAliensKilledByBouncingBullets += iAliensKilledByBounce;
			}
#endif
		}

		//iSeed++;
	}

#ifdef GAME_DLL
	ApplyMultiDamage();
#endif
}

CBaseCombatWeapon* CASW_Marine::GetLastWeaponSwitchedTo()
{
	return dynamic_cast<CBaseCombatWeapon*>(m_hLastWeaponSwitchedTo.Get());
}

void CASW_Marine::SetKickTime(float fTime)
{
#ifndef CLIENT_DLL
	m_fKickTime = fTime;
#endif
	// make sure our primary weapon can't fire while we do the kick
	if (GetActiveASWWeapon())
	{
		// if we're offhan activating, make sure our primary weapon can't fire until we're done
		GetActiveASWWeapon()->m_flNextPrimaryAttack = gpGlobals->curtime + 1.0f;
		GetActiveASWWeapon()->ClearIsFiring();
	}
}

bool CASW_Marine::TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	if (asw_marine_box_collision.GetBool())	// forces simple box collision on the marines (feels better for friendly fire)
	{
		if ( IntersectRayWithBox( ray, WorldAlignMins() + GetAbsOrigin(), WorldAlignMaxs() + GetAbsOrigin(), DIST_EPSILON, &tr ) )
		{
			tr.hitbox = 0;
			tr.hitgroup = HITGROUP_HEAD;
			return true;
		}
	}

	return BaseClass::TestHitboxes(ray, fContentsMask, tr);
}

void CASW_Marine::MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType )
{
	const char* tracer = "ASWUTracer";
	if (GetActiveASWWeapon())
		tracer = GetActiveASWWeapon()->GetUTracerType();
#ifdef CLIENT_DLL
	CEffectData data;
	data.m_vOrigin = tr.endpos;
	data.m_hEntity = this;

	DispatchEffect( tracer, data );
#else
	CRecipientFilter filter;
	filter.AddAllPlayers();
	if (gpGlobals->maxClients > 1 && IsInhabited() && GetCommander())
	{ 
		filter.RemoveRecipient(GetCommander());
	}

	UserMessageBegin( filter, tracer );
		WRITE_SHORT( entindex() );
		WRITE_FLOAT( tr.endpos.x );
		WRITE_FLOAT( tr.endpos.y );
		WRITE_FLOAT( tr.endpos.z );
	MessageEnd();
#endif
}

void CASW_Marine::MakeUnattachedTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType )
{
	const char* tracer = "ASWUTracerUnattached";	
#ifdef CLIENT_DLL

	CEffectData data;
	data.m_vOrigin = tr.endpos;
	data.m_hEntity = this;
	data.m_vStart = vecTracerSrc;

	DispatchEffect( tracer, data );
#else
	CRecipientFilter filter;
	filter.AddAllPlayers();
	if (gpGlobals->maxClients > 1 && IsInhabited() && GetCommander())
	{ 
		filter.RemoveRecipient(GetCommander());
	}

	UserMessageBegin( filter, tracer );
		WRITE_FLOAT( tr.endpos.x );
		WRITE_FLOAT( tr.endpos.y );
		WRITE_FLOAT( tr.endpos.z );
		WRITE_FLOAT( vecTracerSrc.x );
		WRITE_FLOAT( vecTracerSrc.y );
		WRITE_FLOAT( vecTracerSrc.z );
	MessageEnd();
#endif
}

// returns which slot in the m_hWeapons array this pickup should go in
int CASW_Marine::GetWeaponPositionForPickup( const char* szWeaponClass )
{	
	if (!szWeaponClass || !ASWEquipmentList())
	{
		Assert(0);
		return 0;
	}
	// if it's an extra type item, return the 3rd slot as that's the only place it'll fit
	CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(szWeaponClass);
	if (pWeaponData && pWeaponData->m_bExtra)
		return 2;

	// if item is unique, then check if we're already carrying one
	if (pWeaponData->m_bUnique)
	{
		CBaseCombatWeapon *pWeapon = GetWeapon(0);
		if (pWeapon && !Q_strcmp(szWeaponClass, pWeapon->GetClassname()))
			return 0;

		pWeapon = GetWeapon(1);
		if (pWeapon && !Q_strcmp(szWeaponClass, pWeapon->GetClassname()))
			return 1;
	}

	if (GetWeapon(0) == NULL)		// primary slot is free
		return 0;
	else if (GetWeapon(1) == NULL)	// secondary slot is free
		return 1;
	// all slots are full
	else if (GetActiveWeapon() == GetWeapon(0))		// we have primary currently selected, so exchange with that
		return 0;
	else if (GetActiveWeapon() == GetWeapon(1))		// we have primary currently selected, so exchange with that
		return 1;
	
	return 0;		// otherwise, swap with the primary slot

		/*
	Potential better system?

	for a weapon:  put in primary slot if free
			if not, put in secondary slot, if free
			if not, drop current weapon and put in that slot

	for a pickup:  put in secondary slot, if free
			if not, put in primary slot, if free
			if not, drop secondary and put in secondary
			*/
}

int CASW_Marine::GetNumberOfWeaponsUsingAmmo(int iAmmoIndex)
{	
	int count = 0;
	for (int i=0;i<3;i++)
	{
		CBaseCombatWeapon* pWeapon = GetWeapon(i);
		if (!pWeapon)
			continue;
		if (pWeapon->GetPrimaryAmmoType() == iAmmoIndex
			|| pWeapon->GetSecondaryAmmoType() == iAmmoIndex)
			count++;
	}
	return count;
}
