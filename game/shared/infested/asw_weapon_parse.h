#ifndef _INCLUDED_ASW_WEAPON_PARSE_H
#define _INCLUDED_ASW_WEAPON_PARSE_H
#ifdef _WIN32
#pragma once
#endif

#include "weapon_parse.h"
#include "networkvar.h"

//--------------------------------------------------------------------------------------------------------
typedef enum
{

	WEAPONTYPE_KNIFE=0,	
	WEAPONTYPE_PISTOL,
	WEAPONTYPE_SUBMACHINEGUN,
	WEAPONTYPE_RIFLE,
	WEAPONTYPE_SHOTGUN,
	WEAPONTYPE_SNIPER_RIFLE,
	WEAPONTYPE_MACHINEGUN,
	WEAPONTYPE_C4,
	WEAPONTYPE_GRENADE,
	WEAPONTYPE_UNKNOWN

} CSWeaponType;



//--------------------------------------------------------------------------------------------------------
class CASW_WeaponInfo : public FileWeaponInfo_t
{
public:
	DECLARE_CLASS_GAMEROOT( CASW_WeaponInfo, FileWeaponInfo_t );
	
	CASW_WeaponInfo();
	
	virtual void Parse( ::KeyValues *pKeyValuesData, const char *szWeaponName );


public:
	// asw:
	float				flReloadTime;
	char				szEquipIcon[64];
	char				szEquipLongName[64];
	char				szEquipDescription1[256];
	char				szEquipDescription2[256];
	char				szEquipDescription3[256];
	char				szEquipDescription4[256];
	bool				m_bExtra;	// is this an extra item or not
	bool				m_bShowCharges;	//whether this item shows charges on the left side HUD thing or not
	bool				m_bOffhandActivate;	// can you activate this weapon even when it isn't your current
	int					m_iHUDIconOffsetX, m_iHUDIconOffsetY;
	int					m_iHUDNumberOffsetX, m_iHUDNumberOffsetY;
	// skill reqs
	bool		m_bTech;
	bool		m_bFirstAid;
	bool		m_bSpecialWeapons;
	bool		m_bTracker;
	bool		m_bSapper;
	bool		m_bSarge;
	bool		m_bUnique;	// can only hold 1 of this weapon
	float				m_fFlinchChance;		// chance of this weapon putting the drone into a flinch
	float				m_fStoppingPowerFlinchBonus;	// bonus to the flinch chance per stopping power skill point
	int		m_iShowBulletsOnHUD;
	int		m_iShowClipsOnHUD;
	int		m_iShowGrenadesOnHUD;
};


#endif // _INCLUDED_ASW_WEAPON_PARSE_H
