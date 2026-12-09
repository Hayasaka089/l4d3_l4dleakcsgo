#ifndef _DEFINED_ASW_AMMO_H
#define _DEFINED_ASW_AMMO_H

#include "asw_pickup.h"

class CASW_Player;
class CASW_Marine;


class CASW_Ammo : public CASW_Pickup
{
public:	
	DECLARE_CLASS( CASW_Ammo, CASW_Pickup );	
	
	virtual bool AllowedToPickup(CASW_Marine *pMarine);

	int m_iAmmoIndex;
};

class CASW_Ammo_Rifle : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Rifle, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Autogun : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Autogun, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Shotgun : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Shotgun, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Assault_Shotgun : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Assault_Shotgun, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Flamer : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Flamer, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Pistol : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Pistol, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Mining_Laser : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Mining_Laser, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Railgun : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Railgun, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_Chainsaw : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_Chainsaw, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

class CASW_Ammo_PDW : public CASW_Ammo
{
public:
	DECLARE_CLASS( CASW_Ammo_PDW, CASW_Ammo );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void ActivateUseIcon(CASW_Player* pPlayer);	// player has used this item
};

#endif /* _DEFINED_ASW_AMMO_H */