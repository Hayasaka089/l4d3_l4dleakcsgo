#ifndef _INCLUDED_ASW_WEAPON_RIFLE_H
#define _INCLUDED_ASW_WEAPON_RIFLE_H
#pragma once

#include "asw_weapon_machinegun.h"
#include "basegrenade_shared.h"
#include "npc_combine.h"

class CASW_Weapon_Rifle : public CASW_Weapon_MachineGun
{
public:
	DECLARE_CLASS( CASW_Weapon_Rifle, CASW_Weapon_MachineGun );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CASW_Weapon_Rifle();
	virtual ~CASW_Weapon_Rifle();	

// from ar2:
	void	ItemPostFrame( void );
	void	Precache( void );
	
	void	SecondaryAttack( void );
	void	DelayedAttack( void );
	virtual bool SupportsBayonet();

	const char *GetTracerType( void ) { return "ASWTracer"; }

	void	AddViewKick( void );

	int		GetMinBurst( void ) { return 1; }
	int		GetMaxBurst( void ) { return 1; }
	float	GetFireRate( void );

	bool	CanHolster( void );
	bool	Reload( void );

	int		CapabilitiesGet( void ) { return bits_CAP_WEAPON_RANGE_ATTACK1; }

	Activity	GetPrimaryAttackActivity( void );
	
	void	DoImpactEffect( trace_t &tr, int nDamageType );

	virtual const Vector& GetBulletSpread( void )
	{
		static Vector cone = VECTOR_CONE_3DEGREES;
		return cone;
	}

	virtual const float GetAutoAimAmount() { return AUTOAIM_2DEGREES * 0.3f; }
	virtual bool ShouldFlareAutoaim() { return true; }
	
	const WeaponProficiencyInfo_t *GetProficiencyValues();
};


#endif /* _INCLUDED_ASW_WEAPON_RIFLE_H */
