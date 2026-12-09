#ifndef _DEFINED_C_ASW_AMMO_H
#define _DEFINED_C_ASW_AMMO_H

#include "c_asw_pickup.h"

class C_ASW_Ammo : public C_ASW_Pickup
{
public:	
	DECLARE_CLASS( C_ASW_Ammo, C_ASW_Pickup );	
	
	virtual bool AllowedToPickup(C_ASW_Marine *pMarine);	
	
	char m_szAmmoFullText[32];
	char m_szNoGunText[32];
	int m_iAmmoIndex;
};

class C_ASW_Ammo_Rifle : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Rifle, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeRifleAmmo; }
	C_ASW_Ammo_Rifle();
};

class C_ASW_Ammo_Autogun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Autogun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeAutogunAmmo; }
	C_ASW_Ammo_Autogun();
};

class C_ASW_Ammo_Shotgun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Shotgun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeShotgunAmmo; }
	C_ASW_Ammo_Shotgun();
};

class C_ASW_Ammo_Assault_Shotgun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Assault_Shotgun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeVindicatorAmmo; }
	C_ASW_Ammo_Assault_Shotgun();
};

class C_ASW_Ammo_Flamer : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Flamer, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeFlamerAmmo; }
	C_ASW_Ammo_Flamer();
};

class C_ASW_Ammo_Pistol : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Pistol, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakePistolAmmo; }
	C_ASW_Ammo_Pistol();
};

class C_ASW_Ammo_Mining_Laser : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Mining_Laser, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeMiningLaserAmmo; }
	C_ASW_Ammo_Mining_Laser();
};

class C_ASW_Ammo_Railgun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Railgun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeRailgunAmmo; }
	C_ASW_Ammo_Railgun();
};

class C_ASW_Ammo_Chainsaw : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Chainsaw, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTake; }
	C_ASW_Ammo_Chainsaw();
};

class C_ASW_Ammo_PDW : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_PDW, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakePDWAmmo; }
	C_ASW_Ammo_PDW();
};

#endif /* _DEFINED_C_ASW_AMMO_H */