#include "cbase.h"
#include <keyvalues.h>
#include "asw_weapon_parse.h"

FileWeaponInfo_t* CreateWeaponInfo()
{
	return new CASW_WeaponInfo;
}



CASW_WeaponInfo::CASW_WeaponInfo()
{
	flReloadTime = 0;	// asw
	szEquipIcon[0] = 0;
	szEquipLongName[0] = 0;
	szEquipDescription1[0] = 0;
	szEquipDescription2[0] = 0;
	szEquipDescription3[0] = 0;
	szEquipDescription4[0] = 0;
	m_bExtra = false;	
	m_bTech = false;
	m_bFirstAid = false;
	m_bSpecialWeapons = false;
	m_bTracker = false;
	m_bSapper = false;
	m_bSarge = false;
	m_bUnique = false;
	m_bShowCharges = false;

	m_fFlinchChance = 0;
	m_fStoppingPowerFlinchBonus = 0;

	m_iHUDIconOffsetX = m_iHUDIconOffsetY = 0;
	m_iHUDNumberOffsetX = m_iHUDNumberOffsetY = 0;
}


void CASW_WeaponInfo::Parse( KeyValues *pKeyValuesData, const char *szWeaponName )
{
	BaseClass::Parse( pKeyValuesData, szWeaponName );

	// asw: alien swarm specific weapon properties
	flReloadTime = pKeyValuesData->GetFloat( "reload_time", 2.2f );

	Q_strncpy( szEquipIcon, pKeyValuesData->GetString( "equipicon" ), 64 );
	Q_strncpy( szEquipLongName, pKeyValuesData->GetString( "equiplongname" ), 64 );
	Q_strncpy( szEquipDescription1, pKeyValuesData->GetString( "equipdescription1" ), 256 );
	Q_strncpy( szEquipDescription2, pKeyValuesData->GetString( "equipdescription2" ), 256 );
	Q_strncpy( szEquipDescription3, pKeyValuesData->GetString( "equipdescription3" ), 256 );
	Q_strncpy( szEquipDescription4, pKeyValuesData->GetString( "equipdescription4" ), 256 );

	m_bExtra = !!pKeyValuesData->GetInt("ExtraItem", 0);	
	m_bTech = !!pKeyValuesData->GetInt("RequiresTech", 0);	
	m_bFirstAid = !!pKeyValuesData->GetInt("RequiresFirstAid", 0);	
	m_bSpecialWeapons = !!pKeyValuesData->GetInt("RequiresSpecialWeapons", 0);	
	m_bTracker = !!pKeyValuesData->GetInt("RequiresTracker", 0);	
	m_bSapper = !!pKeyValuesData->GetInt("RequiresSapper", 0);	
	m_bSarge = !!pKeyValuesData->GetInt("RequiresSarge", 0);	
	m_bUnique = !!pKeyValuesData->GetInt("Unique", 0);
	m_bOffhandActivate = !!pKeyValuesData->GetInt("OffhandActivate", 0);

	m_fFlinchChance = pKeyValuesData->GetFloat("FlinchChance");
	m_fStoppingPowerFlinchBonus = pKeyValuesData->GetFloat("StoppingPowerFlinchBonus");

	m_bShowCharges = !!pKeyValuesData->GetInt("ShowCharges", 0);

	m_iHUDIconOffsetX = pKeyValuesData->GetInt("HUDIconOffsetX", 0);
	m_iHUDIconOffsetY = pKeyValuesData->GetInt("HUDIconOffsetY", 0);
	m_iHUDNumberOffsetX = pKeyValuesData->GetInt("HUDNumberOffsetX", 0);
	m_iHUDNumberOffsetY = pKeyValuesData->GetInt("HUDNumberOffsetY", 0);

	m_iShowBulletsOnHUD = pKeyValuesData->GetInt("ShowBulletsOnHUD", 0);
	m_iShowClipsOnHUD = pKeyValuesData->GetInt("ShowClipsOnHUD", 0);
	m_iShowGrenadesOnHUD = pKeyValuesData->GetInt("ShowGrenadesOnHUD", 0);	
}


