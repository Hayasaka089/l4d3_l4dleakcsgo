#include "cbase.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL
	#define CASW_Weapon C_ASW_Weapon
	#define CASW_Marine C_ASW_Marine
	#define CBasePlayer C_BasePlayer
	#include "c_asw_weapon.h"
	#include "c_asw_marine.h"
	#include "c_asw_player.h"
	#include "c_asw_marine_resource.h"
	#include "c_basecombatcharacter.h"
	#include "c_baseplayer.h"	
	#include "c_asw_fx.h"
	#include "prediction.h"
	#define CASW_Marine_Resource C_ASW_Marine_Resource
	#define CRecipientFilter C_RecipientFilter
#else
	#include "asw_lag_compensation.h"
	#include "asw_weapon.h"
	#include "asw_marine.h"
	#include "asw_marine_resource.h"
	#include "asw_player.h"
	#include "asw_marine_speech.h"
	#include "asw_gamestats.h"
#endif
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_marine_skills.h"
#include "asw_weapon_ammo_bag_shared.h"
#include "asw_gamerules.h"
#include "soundemittersystem/isoundemittersystembase.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar asw_weapon_max_shooting_distance( "asw_weapon_max_shooting_distance", "1500", FCVAR_REPLICATED, "Maximum distance of the hitscan weapons." );
ConVar asw_weapon_force_scale("asw_weapon_force_scale", "1.0f", FCVAR_REPLICATED, "Force of weapon shots");

#ifndef CLIENT_DLL
extern ConVar asw_debug_marine_damage;
extern ConVar asw_DebugAutoAim;
#endif

void CASW_Weapon::Spawn()
{
	InitializeAttributes();

	BaseClass::Spawn();

	SetModel( GetWorldModel() );
}

// get the player owner of this weapon (either the marine's commander if the weapon is
//  being held by marine, or the player directly if a player is holding this weapon)
CASW_Player* CASW_Weapon::GetPlayerOrCommander()
{
	CASW_Player *pOwner = NULL;
	CASW_Marine *pMarine = NULL;

	pMarine = dynamic_cast<CASW_Marine*>(GetOwner());
	if (pMarine)
	{
		if (pMarine->GetCommander() && pMarine->IsInhabited())
			pOwner = pMarine->GetCommander();
	}

	if (!pMarine)
		pOwner = ToASW_Player( dynamic_cast<CBasePlayer*>(GetOwner()));

	return pOwner;
}

CASW_Marine* CASW_Weapon::GetMarine()
{
	return dynamic_cast<CASW_Marine*>(GetOwner());
}

#if PREDICTION_ERROR_CHECK_LEVEL > 0
extern void DiffPrint( bool bServer, int nCommandNumber, char const *fmt, ... );
void CASW_Weapon::DiffPrint(  char const *fmt, ... )
{
	CASW_Player *pPlayer = GetPlayerOrCommander();
	if ( !pPlayer )
		return;

	va_list		argptr;
	char		string[1024];
	va_start (argptr,fmt);
	Q_vsnprintf(string, sizeof( string ), fmt,argptr);
	va_end (argptr);

	::DiffPrint( CBaseEntity::IsServer(), pPlayer->CurrentCommandNumber(), "%s", string );
}
#else
void CASW_Weapon::DiffPrint(char const *fmt, ...)
{
	// nothing
}
#endif

void CASW_Weapon::ItemBusyFrame( void )
{
	bool bAttack1, bAttack2, bReload, bOldReload;
	GetButtons(bAttack1, bAttack2, bReload, bOldReload );

	// check for clearing our firing bool from reloading
	if (m_bInReload && gpGlobals->curtime > m_fReloadClearFiringTime)
	{
		ClearIsFiring();
	}

	/*
	if ( bReload && !bOldReload && UsesClipsForAmmo1())	
	{
		if ( m_bInReload ) 
		{
			// check for a fast reload
			Msg("%f Check for fast reload while busy\n", gpGlobals->curtime);
			if (gpGlobals->curtime >= m_fFastReloadStart && gpGlobals->curtime <= m_fFastReloadEnd)
			{
				// todo: fast reload anim
				//marine->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );

				// todo: reduce next attack time
				m_fFastReloadEnd = 0;
				m_fFastReloadStart = 0;
				
			}
			else if (m_fFastReloadStart != 0)
			{
				// todo: gun jam anim
				// todo: push next attack time forward to account for gun jamming
			}
		}
	}*/
}

// check player or marine commander's buttons for firing/reload/etc
void CASW_Weapon::ItemPostFrame( void )
{
	//CBasePlayer *pOwner = GetPlayerOrCommander();
	CASW_Marine* pOwner = GetMarine();
	
	if (!pOwner)
		return;

	bool bAttack1, bAttack2, bReload, bOldReload;
	GetButtons(bAttack1, bAttack2, bReload, bOldReload );

	// check for clearing our firing bool from reloading
	if (m_bInReload && gpGlobals->curtime > m_fReloadClearFiringTime)
	{
		ClearIsFiring();
	}

	if ( m_bShotDelayed && gpGlobals->curtime > m_flDelayedFire )
	{
		DelayedAttack();
	}

	//Track the duration of the fire
	//FIXME: Check for IN_ATTACK2 as well?
	//FIXME: What if we're calling ItemBusyFrame?
	m_fFireDuration = bAttack1 ? ( m_fFireDuration + gpGlobals->frametime ) : 0.0f;

	if ( UsesClipsForAmmo1() )
	{
		CheckReload();
	}

	bool bFired = false;

	if (bAttack2 && (m_flNextSecondaryAttack <= gpGlobals->curtime) && gpGlobals->curtime > pOwner->m_fFFGuardTime)
	{
		if ( UsesSecondaryAmmo() &&  
			(   ( UsesClipsForAmmo2() && m_iClip2 <= 0) ||
			    ( !UsesClipsForAmmo2() && pOwner->GetAmmoCount(m_iSecondaryAmmoType)<=0 )
				) )
		//if (UsesSecondaryAmmo() && pOwner->GetAmmoCount(m_iSecondaryAmmoType)<=0 )		// this is returning 0 even tho we have some grenades, because our m_iAmmo[3] slot is 0
		{
			if (m_flNextEmptySoundTime < gpGlobals->curtime)
			{
				WeaponSound(EMPTY);
				m_flNextSecondaryAttack = m_flNextEmptySoundTime = gpGlobals->curtime + 0.5;
			}
		}		
		else
		{
			bFired = true;
			SecondaryAttack();

			// Secondary ammo doesn't have a reload animation
			// this code makes secondary ammo come from nowhere!
			/*
			if ( UsesClipsForAmmo2() )
			{
				// reload clip2 if empty
				if (m_iClip2 < 1)
				{
					pOwner->RemoveAmmo( 1, m_iSecondaryAmmoType );
					m_iClip2 = m_iClip2 + 1;
				}
			}*/
		}
	}
	
	if ( !bFired && bAttack1 && (m_flNextPrimaryAttack <= gpGlobals->curtime) && gpGlobals->curtime > pOwner->m_fFFGuardTime)
	{
		// Clip empty? Or out of ammo on a no-clip weapon?
		if ( !IsMeleeWeapon() &&  
			(( UsesClipsForAmmo1() && m_iClip1 <= 0) || ( !UsesClipsForAmmo1() && pOwner->GetAmmoCount(m_iPrimaryAmmoType)<=0 )) )
		{
			HandleFireOnEmpty();
		}
		else if (pOwner->GetWaterLevel() == 3 && m_bFiresUnderwater == false)
		{
			// This weapon doesn't fire underwater
			WeaponSound(EMPTY);
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
			return;
		}
		else
		{
			//NOTENOTE: There is a bug with this code with regards to the way machine guns catch the leading edge trigger
			//			on the player hitting the attack key.  It relies on the gun catching that case in the same frame.
			//			However, because the player can also be doing a secondary attack, the edge trigger may be missed.
			//			We really need to hold onto the edge trigger and only clear the condition when the gun has fired its
			//			first shot.  Right now that's too much of an architecture change -- jdw
			
			// If the firing button was just pressed, reset the firing time
			if ( pOwner && bAttack1 )
			{
#ifdef CLIENT_DLL
				//Msg("[Client] setting nextprimaryattack to now %f\n", gpGlobals->curtime);
#else
				//Msg("[Server] setting nextprimaryattack to now %f\n", gpGlobals->curtime);
#endif
				 m_flNextPrimaryAttack = gpGlobals->curtime;
			}
			PrimaryAttack();
		}
	}

	if (!bAttack1)	// clear our firing var if we don't have the attack button held down (not totally accurate since firing could continue for some time after pulling the trigger, but it's good enough for our purposes)
	{
		m_bIsFiring = false;		// NOTE: Only want to clear primary fire IsFiring bool here (i.e. don't call ClearIsFiring as that'll clear secondary fire too, in subclasses that have it)
	}

	// -----------------------
	//  Reload pressed / Clip Empty
	// -----------------------
	if ( bReload && UsesClipsForAmmo1())	
	{
		if ( m_bInReload ) 
		{
			// todo: check for a fast reload
			//Msg("Check for fast reload\n");
		}
		else
		{
			// reload when reload is pressed, or if no buttons are down and weapon is empty.
			Reload();
			m_fFireDuration = 0.0f;
		}
	}

	// -----------------------
	//  No buttons down
	// -----------------------
	if (!(bAttack1 || bAttack2 || bReload))
	{
		// no fire buttons down or reloading
		if ( !ReloadOrSwitchWeapons() && ( m_bInReload == false ) )
		{
			WeaponIdle();
		}
	}
}

// just dry fire by default
void CASW_Weapon::SecondaryAttack( void )
{
	// Only the player fires this way so we can cast
	CASW_Player *pPlayer = GetPlayerOrCommander();
	if (!pPlayer)
		return;

	CASW_Marine *pMarine = GetMarine();
	if (!pMarine)
		return;

	SendWeaponAnim( ACT_VM_DRYFIRE );
	BaseClass::WeaponSound( EMPTY );
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
}

//-----------------------------------------------------------------------------
// Purpose: If the current weapon has more ammo, reload it. Otherwise, switch 
//			to the next best weapon we've got. Returns true if it took any action.
//-----------------------------------------------------------------------------
bool CASW_Weapon::ReloadOrSwitchWeapons( void )
{
	//CBasePlayer *pOwner = GetPlayerOrCommander();
	
//	Assert( pOwner );
	CASW_Player *pPlayer = NULL;
	CASW_Marine *pMarine = NULL;
	bool bAutoReload = true;

	pMarine = dynamic_cast<CASW_Marine*>(GetOwner());
	if (pMarine)
	{
		if (pMarine->GetCommander() && pMarine->IsInhabited())
		{
			pPlayer = pMarine->GetCommander();
			bAutoReload = pPlayer->ShouldAutoReload();
		}
	}

	// if (HasAnyAmmo())    // asw add later!
	m_bFireOnEmpty = false;
	if ( UsesClipsForAmmo1() && 
			 (m_iClip1 == 0) && 
			 (GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD) == false && 
			 bAutoReload && 
			 m_flNextPrimaryAttack < gpGlobals->curtime && 			 
			 m_flNextSecondaryAttack < gpGlobals->curtime && !m_bInReload)
	{
		// if we're successfully reloading, we're done
		if ( Reload() )
		{
			return true;
		}
		else
		{
			ClearIsFiring();
		}
	}

	return false;
}

void CASW_Weapon::PrimaryAttack( void )
{
	// If my clip is empty (and I use clips) start reload
	if ( UsesClipsForAmmo1() && !m_iClip1 ) 
	{		
		Reload();
		return;
	}

	CASW_Player *pPlayer = GetPlayerOrCommander();
	CASW_Marine *pMarine = GetMarine();

	if (pMarine)		// firing from a marine
	{
		m_bIsFiring = true;
		// MUST call sound before removing a round from the clip of a CMachineGun
		WeaponSound(SINGLE);

		if (m_iClip1 <= AmmoClickPoint())
			BaseClass::WeaponSound( EMPTY );

		// tell the marine to tell its weapon to draw the muzzle flash
		pMarine->DoMuzzleFlash();

		// sets the animation on the weapon model itself
		SendWeaponAnim( GetPrimaryAttackActivity() );

		// sets the animation on the marine holding this weapon
		//pMarine->SetAnimation( PLAYER_ATTACK1 );

#ifdef GAME_DLL	// check for turning on lag compensation
		if (pPlayer && pMarine->IsInhabited())
		{
			CASW_Lag_Compensation::RequestLagCompensation( pPlayer, pPlayer->GetCurrentUserCommand() );
		}
#endif

		FireBulletsInfo_t info;
		info.m_vecSrc	 = pMarine->Weapon_ShootPosition( );
		if (pPlayer && pMarine->IsInhabited())
			info.m_vecDirShooting = pPlayer->GetAutoaimVectorForMarine(pMarine, GetAutoAimAmount(), GetVerticalAdjustOnlyAutoAimAmount());	// 45 degrees = 0.707106781187
		else
		{
#ifdef CLIENT_DLL
			Msg("Error, clientside firing of a weapon that's being controlled by an AI marine\n");
#else
			info.m_vecDirShooting = pMarine->GetActualShootTrajectory( info.m_vecSrc );
#endif
		}

		// To make the firing framerate independent, we may have to fire more than one bullet here on low-framerate systems, 
		// especially if the weapon we're firing has a really fast rate of fire.
		info.m_iShots = 0;
		float fireRate = GetFireRate();
		while ( m_flNextPrimaryAttack <= gpGlobals->curtime )
		{
			m_flNextPrimaryAttack = m_flNextPrimaryAttack + fireRate;
			info.m_iShots++;
			if ( !fireRate )
				break;
		}

		// Make sure we don't fire more than the amount in the clip
		if ( UsesClipsForAmmo1() )
		{
			info.m_iShots = min( info.m_iShots, m_iClip1 );
			m_iClip1 -= info.m_iShots;

#ifdef GAME_DLL
			CASW_Marine *pMarine = GetMarine();
			if (pMarine && m_iClip1 <= 0 && pMarine->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
			{
				// check he doesn't have ammo in an ammo bay
				CASW_Weapon_Ammo_Bag* pAmmoBag = dynamic_cast<CASW_Weapon_Ammo_Bag*>(pMarine->GetASWWeapon(0));
				if (!pAmmoBag)
					pAmmoBag = dynamic_cast<CASW_Weapon_Ammo_Bag*>(pMarine->GetASWWeapon(1));
				if (!pAmmoBag || !pAmmoBag->CanGiveAmmoToWeapon(this))
					pMarine->OnOutOfAmmo(true);
			}
#endif
		}
		else
		{
			info.m_iShots = min( info.m_iShots, pMarine->GetAmmoCount( m_iPrimaryAmmoType ) );
			pMarine->RemoveAmmo( info.m_iShots, m_iPrimaryAmmoType );
		}

		info.m_flDistance = asw_weapon_max_shooting_distance.GetFloat();
		info.m_iAmmoType = m_iPrimaryAmmoType;
		info.m_iTracerFreq = 1;  // asw tracer test everytime
		info.m_flDamageForceScale = asw_weapon_force_scale.GetFloat();

		info.m_vecSpread = pMarine->GetActiveWeapon()->GetBulletSpread();
		info.m_iDamage = GetWeaponDamage();
#ifndef CLIENT_DLL
		if (asw_debug_marine_damage.GetBool())
			Msg("Weapon dmg = %d\n", info.m_iDamage);
		if (pMarine->GetMarineResource()->OnLeadershipEffect())	// boost damage because of leadership?
		{
			info.m_iDamage *= 2;
			if (asw_debug_marine_damage.GetBool())
				Msg("  doubled from nearby leadership to %d\n", info.m_iDamage);
		}
		if (asw_DebugAutoAim.GetBool())
		{
			NDebugOverlay::Line(info.m_vecSrc, info.m_vecSrc + info.m_vecDirShooting * info.m_flDistance, 64, 0, 64, true, 1.0);
		}
#endif

		pMarine->FireBullets( info );

		// increment shooting stats
#ifndef CLIENT_DLL
		if (pMarine && pMarine->GetMarineResource())
		{
			pMarine->GetMarineResource()->UsedWeapon(this, info.m_iShots);
		}
#endif

		if (!m_iClip1 && pMarine->GetAmmoCount(m_iPrimaryAmmoType) <= 0)
		{
			// HEV suit - indicate out of ammo condition
			if (pPlayer)
				pPlayer->SetSuitUpdate("!HEV_AMO0", FALSE, 0); 
		}
	}	
}

bool CASW_Weapon::IsPredicted(void) const
{
	return true;
}

// ========================
// reloading
// ========================

float CASW_Weapon::GetReloadTime()
{
	// can adjust for marine's weapon skill here
	float fReloadTime = GetWeaponInfo()->flReloadTime;
	if (GetMarine())
	{
		float fSpeedScale = MarineSkills()->GetSkillBasedValueByMarine(GetMarine(), ASW_MARINE_SKILL_RELOADING, ASW_MARINE_SUBSKILL_RELOADING_SPEED_SCALE);
		fReloadTime *= fSpeedScale;
	}

	CALL_ATTRIB_HOOK_FLOAT( fReloadTime, mod_reload_time );

	return fReloadTime;
}

bool CASW_Weapon::Reload( void )
{
	bool bReloaded = ASWReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );

	if (bReloaded)
	{
#ifdef GAME_DLL
		CASW_Marine *pMarine = GetMarine();
		if (pMarine)
		{
			if (pMarine->IsAlienNear())
			{
				pMarine->GetMarineSpeech()->Chatter(CHATTER_RELOADING);
			}
		}
#endif
	}
	return bReloaded;
}

bool CASW_Weapon::ASWReload( int iClipSize1, int iClipSize2, int iActivity )
{
	if (m_bInReload)	// we're already reloading!
	{
		Msg("ASWReload already reloading\n");
		Assert(false);
		return true;
	}

	CBaseCombatCharacter *pOwner = GetOwner();
	if (!pOwner)
		return false;
	
	// If I don't have any spare ammo, I can't reload
	//if ( pOwner->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
		//return false;	

	bool bReload = false;

	// If you don't have clips, then don't try to reload them.
	if ( UsesClipsForAmmo1() )
	{
		// need to reload primary clip?
		int primary	= min(iClipSize1 - m_iClip1, pOwner->GetAmmoCount(m_iPrimaryAmmoType));
		if ( primary != 0 )
		{
			bReload = true;
		}
		else
		{
			// check if we have an ammo bag we can take a clip from instead
			CASW_Marine *pMarine = dynamic_cast<CASW_Marine*>(pOwner);
			if (pMarine)
			{
				CASW_Weapon_Ammo_Bag* pAmmoBag = dynamic_cast<CASW_Weapon_Ammo_Bag*>(pMarine->GetASWWeapon(0));
				if (!pAmmoBag)
					pAmmoBag = dynamic_cast<CASW_Weapon_Ammo_Bag*>(pMarine->GetASWWeapon(1));
				if (pAmmoBag && pAmmoBag->CanGiveAmmoToWeapon(this))
				{
#ifdef CLIENT_DLL
					bReload = true;
#else
					pAmmoBag->GiveClipTo(pMarine, m_iPrimaryAmmoType, true);

					// now we've given a clip, check if we can reload
					primary	= min(iClipSize1 - m_iClip1, pOwner->GetAmmoCount(m_iPrimaryAmmoType));
					if ( primary != 0 )
					{
						bReload = true;
					}
#endif
				}				
			}
		}
	}

	if ( UsesClipsForAmmo2() )
	{
		// need to reload secondary clip?
		int secondary = min(iClipSize2 - m_iClip2, pOwner->GetAmmoCount(m_iSecondaryAmmoType));
		if ( secondary != 0 )
		{
			bReload = true;
		}
	}

	if ( !bReload )
		return false;

	m_fReloadClearFiringTime = gpGlobals->curtime + GetFireRate();

	float fReloadTime = GetReloadTime();
	float flSequenceEndTime = gpGlobals->curtime + fReloadTime;
	pOwner->SetNextAttack( flSequenceEndTime );
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = flSequenceEndTime;
	//Msg("  Setting nextprimary attack time to %f from aswreload\n", m_flNextPrimaryAttack);

	m_bInReload = true;	

	// set fast reload timings
	//  assuming 2.8 base reload time
	//    ~0.29 
	RandomSeed( CBaseEntity::GetPredictionRandomSeed() & 255 );	
	m_fReloadStart = gpGlobals->curtime;
	m_fFastReloadStart = gpGlobals->curtime + random->RandomFloat(0.29f, 0.35f) * fReloadTime;
	m_fFastReloadEnd = m_fFastReloadStart + random->RandomFloat(0.10f, 0.14f) * fReloadTime;

	SendReloadEvents();
	return true;
}


void CASW_Weapon::SendReloadEvents()
{
	CASW_Marine *marine = dynamic_cast<CASW_Marine*>(GetOwner());
	if (!marine)
		return;
	
#ifdef CLIENT_DLL
	if (marine->IsAnimatingReload())	// don't play the anim twice
		return;
#else
	CASW_GameStats.Event_MarineReloading( marine, GetClassname() );
#endif

	// Make the player play his reload animation. (and send to clients)
	marine->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
}

// function unused (done by CASW_Marine::Weapon_Switch instead?)
void CASW_Weapon::SendWeaponSwitchEvents()
{
	CASW_Marine *marine = dynamic_cast<CASW_Marine*>(GetOwner());
	if (!marine)
		return;

	// Make the player play his reload animation. (and send to clients)
	marine->DoAnimationEvent( PLAYERANIMEVENT_WEAPON_SWITCH );
}

bool CASW_Weapon::IsReloading() const
{
	return m_bInReload;
}

// fixme: technically this returns if we're firing or anything else that stops firing (except reloading, which is checked for)
bool CASW_Weapon::IsFiring()// const
{
	return m_bIsFiring;
}

void CASW_Weapon::GetButtons(bool& bAttack1, bool& bAttack2, bool& bReload, bool& bOldReload )
{
	CASW_Marine *pMarine = GetMarine();

	if (!pMarine)
	{
		CBasePlayer *pOwner = dynamic_cast<CBasePlayer*>(GetOwner());
		if (pOwner)
		{
			bAttack1 = !!(pOwner->m_nButtons & IN_ATTACK);
			bAttack2 = !!(pOwner->m_nButtons & IN_ATTACK2);
			bReload = !!(pOwner->m_nButtons & IN_RELOAD);
			bOldReload = false;
			return;
		}
		bAttack1 = false;
		bAttack2 = false;
		bReload = false;
		bOldReload = false;
		return;
	}

	if (pMarine->IsControllingTurret() || (pMarine->GetFlags() & FL_FROZEN)
			|| (gpGlobals->curtime < pMarine->GetStopTime()) )	// don't allow firing when frozen/stopped from a pickup/kick
	{
		bAttack1 = false;
		bAttack2 = false;
		bReload = false;
		bOldReload = false;
		return;
	}

	if (pMarine->IsInhabited() && pMarine->GetCommander())
	{
		bAttack1 = !!(pMarine->GetCommander()->m_nButtons & IN_ATTACK);
		bAttack2 = !!(pMarine->GetCommander()->m_nButtons & IN_ATTACK2);
		bReload = !!(pMarine->GetCommander()->m_nButtons & IN_RELOAD);
		bOldReload = !!(pMarine->m_nOldButtons & IN_RELOAD);
		return;
	}
	// does our uninhabited marine want to fire?
#ifdef GAME_DLL
	bAttack1 = pMarine->AIWantsToFire();
	bAttack2 = pMarine->AIWantsToFire2();
	bReload = pMarine->AIWantsToReload();
	bOldReload = false;
	return;
#endif

	bAttack1 = false;
	bAttack2 = false;
	bReload = false;
	bOldReload = false;
	return;
}

bool CASW_Weapon::ShouldMarineMoveSlow()
{
	return (IsReloading() || IsFiring());
}

void CASW_Weapon::ClearIsFiring()
{
	m_bIsFiring = false;
}


bool CASW_Weapon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	ClearIsFiring();

	CASW_Marine* pMarine = dynamic_cast<CASW_Marine*>(GetOwner());

	// check if our offhand item is doing an offhand delayed attack, cancel it if so
	if (pMarine && pMarine->GetASWWeapon(2) && pMarine->GetASWWeapon(2)->m_bShotDelayed)	// cancel throwing if we're switching out
	{
		pMarine->GetASWWeapon(2)->m_bShotDelayed = false;
	}

	return BaseClass::Holster( pSwitchingTo );	
}

void CASW_Weapon::FinishReload( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if (pOwner)
	{
		// If I use primary clips, reload primary
		if ( UsesClipsForAmmo1() )
		{
			// asw: throw away what's in the clip currently
			m_iClip1 = 0;
			int primary	= min( GetMaxClip1() - m_iClip1, pOwner->GetAmmoCount(m_iPrimaryAmmoType));	
			m_iClip1 += primary;
			pOwner->RemoveAmmo( primary, m_iPrimaryAmmoType);
		}

		// If I use secondary clips, reload secondary
		if ( UsesClipsForAmmo2() )
		{
			int secondary = min( GetMaxClip2() - m_iClip2, pOwner->GetAmmoCount(m_iSecondaryAmmoType));
			m_iClip2 += secondary;
			pOwner->RemoveAmmo( secondary, m_iSecondaryAmmoType );
		}

		if ( m_bReloadsSingly )
		{
			m_bInReload = false;
		}
	}
}

void CASW_Weapon::SetWeaponVisible( bool visible )
{
#ifdef CLIENT_DLL
//	Msg("[C] %s SetWeaponVisible %d\n", GetClassname(), visible);
#else
	//Msg("[S] %s SetWeaponVisible %d\n", GetClassname(), visible);
#endif
	BaseClass::SetWeaponVisible(visible);
	/*
	if ( visible )
	{
		RemoveEffects( EF_NODRAW );
	}
	else
	{
		AddEffects( EF_NODRAW );
	}*/
}

#define ASW_WEAPON_SWITCH_TIME 0.5
void CASW_Weapon::ApplyWeaponSwitchTime()
{
	// play weaponswitch sound
	if (ASWGameRules() && ASWGameRules()->GetGameState() >= ASW_GS_INGAME)
	{
		WeaponSound(SPECIAL3);	
	}
	float flSequenceEndTime = gpGlobals->curtime + ASW_WEAPON_SWITCH_TIME;
	CBaseCombatCharacter *pOwner = GetOwner();
	if (pOwner)
		pOwner->SetNextAttack( flSequenceEndTime );
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = flSequenceEndTime;
}

const float CASW_Weapon::GetAutoAimAmount()
{
	return AUTOAIM_2DEGREES;
}

// dot has to be lower than this to count
const float CASW_Weapon::GetVerticalAdjustOnlyAutoAimAmount()
{
	return 0.66f;
}

void CASW_Weapon::Precache()
{
	BaseClass::Precache();	

	PrecacheModel( "models/swarm/Bayonet/bayonet.mdl" );
	PrecacheScriptSound("ASW_Rifle.ReloadA");
	PrecacheScriptSound("ASW_Rifle.ReloadB");
	PrecacheScriptSound("ASW_Rifle.ReloadC");

	// find equipment list index
	if (ASWEquipmentList())
	{
		if (GetWeaponInfo()->m_bExtra)
			m_iEquipmentListIndex = ASWEquipmentList()->GetExtraIndex(GetClassname());	
		else
			m_iEquipmentListIndex = ASWEquipmentList()->GetRegularIndex(GetClassname());
	}
}

const CASW_WeaponInfo* CASW_Weapon::GetWeaponInfo() const
{
	return dynamic_cast<const CASW_WeaponInfo*>(&GetWpnData());
}

bool CASW_Weapon::SendWeaponAnim(int iActivity)
{
	// no animations in 3rd person unless subclasses decide to have them
	return false;
}

void CASW_Weapon::Equip(CBaseCombatCharacter *pOwner)
{
	BaseClass::Equip(pOwner);

	SetModel( GetViewModel() );

	IHasAttributes *pOwnerAttribInterface = dynamic_cast<IHasAttributes *>( pOwner );
	if ( pOwnerAttribInterface )
	{
		pOwnerAttribInterface->GetAttributeManager()->AddProvider( this );
	}
}


float CASW_Weapon::GetTurnRateModifier()
{
	if (IsFiring())
		return 0.5f;

	return 1.0f;
}

int CASW_Weapon::ASW_SelectWeaponActivity(int idealActivity)
{
	switch( idealActivity )
	{
		//case ACT_IDLE:			idealActivity = ACT_DOD_STAND_IDLE; break;
		//case ACT_CROUCHIDLE:	idealActivity = ACT_DOD_CROUCH_IDLE; break;
		//case ACT_RUN_CROUCH:	idealActivity = ACT_DOD_CROUCHWALK_IDLE; break;
		case ACT_WALK:			idealActivity = ACT_WALK_AIM_RIFLE; break;
		case ACT_RUN:			idealActivity = ACT_RUN_AIM_RIFLE; break;
		case ACT_IDLE:			idealActivity = ACT_IDLE_RIFLE; break;
		default: break;
	}
	return idealActivity;
}

bool CASW_Weapon::SupportsBayonet()
{
	return false;
}

float CASW_Weapon::GetMovementScale()
{
	return ShouldMarineMoveSlow() ? 0.5f : 1.0f;
}

int CASW_Weapon::GetWeaponDamage()
{
	float flDamage = 7.0f;
	if (GetMarine())
		flDamage = MarineSkills()->GetSkillBasedValueByMarine(GetMarine(), ASW_MARINE_SKILL_ACCURACY, ASW_MARINE_SUBSKILL_ACCURACY_RIFLE_DMG);

	CALL_ATTRIB_HOOK_FLOAT( flDamage, mod_damage_done );

	return flDamage;
}

const char *CASW_Weapon::GetASWShootSound( int iIndex, int &iPitch )
{
	if (iIndex == RELOAD || iIndex == RELOAD_NPC)
	{
		// play the weapon sound according to marine skill
		int iSkill = MarineSkills()->GetSkillBasedValueByMarine(GetMarine(), ASW_MARINE_SKILL_RELOADING, ASW_MARINE_SUBSKILL_RELOADING_SOUND);
		switch (iSkill)
		{
		case 5: return GetWpnData().aShootSounds[ FAST_RELOAD ]; break;
		case 4: iPitch = 120; return GetWpnData().aShootSounds[ iIndex ]; break;
		case 3: iPitch = 115; return GetWpnData().aShootSounds[ iIndex ]; break;
		case 2: iPitch = 110; return GetWpnData().aShootSounds[ iIndex ]; break;
		case 1: iPitch = 105; return GetWpnData().aShootSounds[ iIndex ]; break;
		default: return GetWpnData().aShootSounds[ iIndex ]; break;
		};
	}
	return GetShootSound(iIndex);
}

void CASW_Weapon::WeaponSound( WeaponSound_t sound_type, float soundtime /* = 0.0f */ )
{
	//asw hack - don't allow normal reloading sounds to be triggered, since we fire them from the marine's reloading animation anim event
	if (sound_type == RELOAD)
		return;

	if (sound_type == SPECIAL2)
		sound_type = RELOAD;
	// If we have some sounds from the weapon classname.txt file, play a random one of them
	int iPitch = 100;
	const char *shootsound = GetASWShootSound( sound_type, iPitch );
	//Msg("%s:%f WeaponSound %d %s\n", IsServer() ? "S" : "C", gpGlobals->curtime, sound_type, shootsound);
	if ( !shootsound || !shootsound[0] )
		return;	

	CSoundParameters params;
	if ( !GetParametersForSound( shootsound, params, NULL ) )
		return;

	EmitSound_t playparams(params);
	if (soundtime != 0)
		playparams.m_flSoundTime = soundtime;
	playparams.m_nPitch = iPitch;

	if ( params.play_to_owner_only )
	{
		// Am I only to play to my owner?
		if ( GetOwner() && GetOwner()->IsPlayer() )
		{
			CSingleUserRecipientFilter filter( ToBasePlayer( GetOwner() ) );
			if ( IsPredicted() && CBaseEntity::GetPredictionPlayer() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);
			//EmitSound( filter, GetOwner()->entindex(), shootsound, NULL, soundtime );
		}
	}
	else
	{
		// Play weapon sound from the owner
		if ( GetOwner() )
		{
			CPASAttenuationFilter filter( GetOwner(), params.soundlevel );
			if ( IsPredicted() && CBaseEntity::GetPredictionPlayer() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);

#if !defined( CLIENT_DLL )
			if( sound_type == EMPTY )
			{
				CSoundEnt::InsertSound( SOUND_COMBAT, GetOwner()->GetAbsOrigin(), SOUNDENT_VOLUME_EMPTY, 0.2, GetOwner() );
			}
#endif
		}
		// If no owner play from the weapon (this is used for thrown items)
		else
		{
			CPASAttenuationFilter filter( this, params.soundlevel );
			if ( IsPredicted() && CBaseEntity::GetPredictionPlayer() )
			{
				filter.UsePredictionRules();
			}
			EmitSound( filter, entindex(), shootsound, NULL, soundtime ); 
		}
	}
}

// no autoswitching our weapons
bool CASW_Weapon::AllowsAutoSwitchFrom( void ) const
{
	return false;
}

int CASW_Weapon::AmmoClickPoint()
{
	return 6;
}

// user message based tracer type
const char* CASW_Weapon::GetUTracerType()
{
	return "ASWUTracer";
}

void CASW_Weapon::UpdateOnRemove( void )
{
#ifdef CLIENT_DLL
	if (m_hLaserSight.Get())
		UTIL_Remove( m_hLaserSight );
#endif
	IHasAttributes *pOwnerAttribInterface = dynamic_cast<IHasAttributes *>( GetOwnerEntity() );
	if ( pOwnerAttribInterface )
	{
		pOwnerAttribInterface->GetAttributeManager()->RemoveProvider( this );
	}

	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
// Dropped weapon functions
//-----------------------------------------------------------------------------

bool CASW_Weapon::AllowedToPickup(CASW_Marine *pMarine)
{
	if (!pMarine || !ASWGameRules() || !pMarine->GetMarineResource())
		return false;

	// check if we're swapping for an existing item
	int index = pMarine->GetWeaponPositionForPickup(GetClassname());
	CASW_Weapon* pWeapon = pMarine->GetASWWeapon(index);
	const char* szSwappingClass = pWeapon ? pWeapon->GetClassname() : "";

	// first check if the gamerules will allow it
	bool bAllowed = ASWGameRules()->MarineCanPickup(pMarine->GetMarineResource(), GetClassname(), szSwappingClass);

	return bAllowed;
}

bool CASW_Weapon::IsUsable(CBaseEntity *pUser)
{
	return (!IsBeingCarried() && pUser && pUser->GetAbsOrigin().DistTo(GetAbsOrigin()) < ASW_MARINE_USE_RADIUS);	// near enough?
}

