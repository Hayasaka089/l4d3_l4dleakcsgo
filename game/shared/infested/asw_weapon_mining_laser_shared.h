#ifndef _INCLUDED_ASW_WEAPON_MINING_LASER_SHARED_H
#define _INCLUDED_ASW_WEAPON_MINING_LASER_SHARED_H
#ifdef _WIN32
#pragma once
#endif



// Mining Laser
//   "Weapon" that causes heat damage at short range.  Can be used to blast through certain kinds of rocks.

#ifdef CLIENT_DLL
#include "c_asw_weapon.h"
#define CASW_Weapon_Mining_Laser C_ASW_Weapon_Mining_Laser
#define CASW_Weapon C_ASW_Weapon
#else
#include "asw_weapon.h"
#endif

enum MININGLASER_FIRE_STATE { FIRE_OFF, FIRE_STARTUP, FIRE_CHARGE };

class CASW_Weapon_Mining_Laser : public CASW_Weapon
{
public:
	DECLARE_CLASS( CASW_Weapon_Mining_Laser, CASW_Weapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

    CASW_Weapon_Mining_Laser(void);
	virtual ~CASW_Weapon_Mining_Laser();

	virtual bool	Deploy( void );
	void	PrimaryAttack( void );
    virtual void    Precache( void );

#ifdef CLIENT_DLL
	virtual const char* GetPartialReloadSound(int iPart);
#else
	int		CapabilitiesGet( void ) { return bits_CAP_WEAPON_RANGE_ATTACK1; }
	virtual void GetButtons(bool& bAttack1, bool& bAttack2, bool& bReload, bool& bOldReload );
	float m_fLastForcedFireTime;
#endif
    
	void	SecondaryAttack( void )
	{
		PrimaryAttack();
	}

	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	void Drop( const Vector &vecVelocity );
	virtual bool HasAmmo();
	virtual bool ShouldMarineMoveSlow();

	virtual const char* GetPickupClass() { return "asw_pickup_mining_laser"; }

private:
	void	Attack( void );
	void	EndAttack( void );
	void	Fire( const Vector &vecOrigSrc, const Vector &vecDir );
	void	UpdateEffect( const Vector &startPoint, const Vector &endPoint );
	void	CreateEffect( void );
	void	DestroyEffect( void );
	void SetFiringState(MININGLASER_FIRE_STATE state);

	MININGLASER_FIRE_STATE		m_fireState;
	float				m_flAmmoUseTime;	// since we use < 1 point of ammo per update, we subtract ammo on a timer.
	float				m_flShakeTime;
	float				m_flStartFireTime;
	float				m_flDmgTime;
	CHandle<CSprite>	m_hSprite;
	CHandle<CBeam>		m_hBeam;
	CHandle<CBeam>		m_hNoise;
	bool m_bPlayingCuttingSound;
	float m_fLastAttackTime;
};

#endif // _INCLUDED_ASW_WEAPON_MINING_LASER_SHARED_H