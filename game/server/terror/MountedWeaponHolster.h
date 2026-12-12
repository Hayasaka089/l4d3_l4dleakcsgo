#ifndef TERROR_MOUNTED_WEAPON_HOLSTER_H
#define TERROR_MOUNTED_WEAPON_HOLSTER_H
#pragma once
#include "player.h"
#include "basecombatweapon.h"

// Common mounted-operator lifecycle: Holster owns hiding the weapon/model;
// Deploy restores only the same weapon, never a replacement selected meanwhile.
inline bool HolsterMountedOperatorWeapon( CBasePlayer *player, CHandle<CBaseCombatWeapon> &saved )
{
	CBaseCombatWeapon *weapon = player->GetActiveWeapon();
	if ( weapon && !weapon->Holster() )
		return false;
	saved = weapon;
	return true;
}

inline void RestoreMountedOperatorWeapon( CBasePlayer *player, CHandle<CBaseCombatWeapon> &saved )
{
	if ( player && player->IsAlive() && saved && player->GetActiveWeapon() == saved.Get() )
		saved->Deploy();
	saved = NULL;
}
#endif
