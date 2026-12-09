#ifndef _INCLUDED_ASW_WEAPON_MACHINEGUN_H
#define _INCLUDED_ASW_WEAPON_MACHINEGUN_H
#pragma once

#include "asw_weapon.h"

class CASW_Weapon_MachineGun : public CASW_Weapon
{
public:
	DECLARE_CLASS( CASW_Weapon_MachineGun, CASW_Weapon );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CASW_Weapon_MachineGun();
	virtual ~CASW_Weapon_MachineGun();	

	//virtual void	PrimaryAttack( void );

	// Default calls through to m_hOwner, but plasma weapons can override and shoot projectiles here.
	virtual void	ItemPostFrame( void );
	virtual void	FireBullets( const FireBulletsInfo_t &info );
	virtual float	GetFireRate( void );
	//virtual int		WeaponRangeAttack1Condition( float flDot, float flDist );
	virtual bool	Deploy( void );

	virtual const Vector &GetBulletSpread( void );

	int				WeaponSoundRealtime( WeaponSound_t shoot_type );

	// utility function
	static void DoMachineGunKick( CBasePlayer *pPlayer, float dampEasy, float maxVerticleKickAngle, float fireDurationTime, float slideLimitTime );

protected:

	int	m_nShotsFired;	// Number of consecutive shots fired

	float	m_flNextSoundTime;	// real-time clock of when to make next sound
};


#endif /* _INCLUDED_ASW_WEAPON_MACHINEGUN_H */
