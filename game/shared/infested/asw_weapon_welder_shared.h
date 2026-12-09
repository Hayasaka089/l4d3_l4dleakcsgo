#ifndef _INCLUDED_ASW_WEAPON_WELDER_H
#define _INCLUDED_ASW_WEAPON_WELDER_H
#pragma once

#ifdef CLIENT_DLL
	#define CASW_Weapon_Welder C_ASW_Weapon_Welder
	#define CASW_Weapon_Rifle C_ASW_Weapon_Rifle
	#include "c_asw_weapon_rifle.h"
#else
	#include "npc_combine.h"
	#include "asw_weapon_rifle.h"
#endif

class CASW_Door;
class CSoundPatch;

class CASW_Weapon_Welder : public CASW_Weapon_Rifle
{
public:
	DECLARE_CLASS( CASW_Weapon_Welder, CASW_Weapon_Rifle );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CASW_Weapon_Welder();
	virtual ~CASW_Weapon_Welder();
	void Precache();

	virtual float GetFireRate( void );
	virtual const float GetAutoAimAmount() { return 0.3f; }
	virtual void PrimaryAttack();
	virtual void SecondaryAttack();
	virtual void WeldDoor(bool bSeal);

	#ifndef CLIENT_DLL
		DECLARE_DATADESC();

		virtual const char* GetPickupClass() { return "asw_pickup_welder"; }
	#else
		void ProcessMuzzleFlashEvent();		
	#endif	
	virtual bool IsOffensiveWeapon() { return false; }
	virtual bool OffhandActivate();

	virtual void ItemPostFrame();
	virtual void BaseItemPostFrame();

	// aiming grenades at the ground
	virtual bool SupportsGroundShooting() { return false; }

	float m_fWeldTime;
	bool m_bWeldSeal;
	CASW_Door* m_pWeldDoor;

	void StartWelderSound();
	void StopWelderSound();
	CSoundPatch* GetWelderSound();
	CSoundPatch* m_pWeldingSound;
	bool m_bPlayingWelderSound;

	int m_iAutomaticWeldDirection;	// -1 = cut  +1 = seal
};


#endif /* _INCLUDED_ASW_WEAPON_WELDER_H */
