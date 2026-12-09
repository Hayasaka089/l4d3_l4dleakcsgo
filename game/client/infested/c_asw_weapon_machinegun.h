#ifndef _INCLUDED_C_ASW_WEAPON_MACHINEGUN_H
#define _INCLUDED_C_ASW_WEAPON_MACHINEGUN_H
#ifdef _WIN32
#pragma once
#endif

#include "c_asw_weapon.h"

class C_ASW_Weapon_MachineGun : public C_ASW_Weapon
{
	DECLARE_CLASS( C_ASW_Weapon_MachineGun, C_ASW_Weapon );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Weapon_MachineGun();
	virtual			~C_ASW_Weapon_MachineGun();


private:
	C_ASW_Weapon_MachineGun( const C_ASW_Weapon_MachineGun & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_WEAPON_MACHINEGUN_H */


