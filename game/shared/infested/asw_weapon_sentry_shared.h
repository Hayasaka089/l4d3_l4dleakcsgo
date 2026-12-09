#ifndef _INCLUDED_ASW_WEAPON_SENTRY_H
#define _INCLUDED_ASW_WEAPON_SENTRY_H
#pragma once

#ifdef CLIENT_DLL
#include "c_asw_weapon.h"
#define CASW_Weapon C_ASW_Weapon
#define CASW_Weapon_Sentry C_ASW_Weapon_Sentry
#define CASW_Marine C_ASW_Marine
#else
#include "asw_weapon.h"
#include "npc_combine.h"
#endif

#include "basegrenade_shared.h"

class CASW_Weapon_Sentry : public CASW_Weapon
{
public:
	DECLARE_CLASS( CASW_Weapon_Sentry, CASW_Weapon );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CASW_Weapon_Sentry();
	virtual ~CASW_Weapon_Sentry();
	void Precache();

	int		GetMinBurst( void ) { return 1; }
	int		GetMaxBurst( void ) { return 1; }
	
	Activity	GetPrimaryAttackActivity( void );

	void	PrimaryAttack();
	void	DeploySentry();

	#ifndef CLIENT_DLL
		DECLARE_DATADESC();

		int		CapabilitiesGet( void ) { return bits_CAP_WEAPON_RANGE_ATTACK1; }

		virtual const char* GetPickupClass() { return "asw_pickup_sentry"; }
	#else
		
	#endif

	virtual bool IsOffensiveWeapon() { return false; }
};


#endif /* _INCLUDED_ASW_WEAPON_SENTRY_H */
