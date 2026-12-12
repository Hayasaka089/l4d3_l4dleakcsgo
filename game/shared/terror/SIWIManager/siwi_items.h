#ifndef SIWI_ITEMS_H
#define SIWI_ITEMS_H
#ifdef _WIN32
#pragma once
#endif
#include "../weapons/basebeltitem.h"
#include "siwi_manager.h"

#ifdef CLIENT_DLL
#define CSIWIItem C_SIWIItem
#endif

class CSIWIItem : public CBaseBeltItem
{
public:
    DECLARE_CLASS( CSIWIItem, CBaseBeltItem );
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
    DECLARE_DATADESC();
#endif

    CSIWIItem();
    const char *GetSIWIScriptName() const OVERRIDE;
    CSWeaponID GetWeaponID() const OVERRIDE { return WEAPON_NONE; }
    int GetSlot() const OVERRIDE { return clamp( GetWpnData().iSlot, 3, 4 ); }
    void Precache() OVERRIDE;
    void Spawn() OVERRIDE;
    bool Deploy() OVERRIDE;
    bool Holster( CBaseCombatWeapon *switchingTo ) OVERRIDE;
#ifdef CLIENT_DLL
    void OnDataChanged( DataUpdateType_t type ) OVERRIDE;
    bool ShouldPredict() OVERRIDE;
#endif

    bool CanUseOnSelf( CTerrorPlayer *player ) OVERRIDE;
    float GetUseTimerDuration() OVERRIDE;
    void OnStartUse( CTerrorPlayer *player ) OVERRIDE;
    void ItemPostFrame() OVERRIDE;
#ifndef CLIENT_DLL
    void CompleteUse( CTerrorPlayer *player ) OVERRIDE;
    bool ShouldConsumeOnUse() const OVERRIDE;
#endif

private:
    CNetworkString( m_szSIWIScriptName, MAX_WEAPON_STRING );
#ifdef CLIENT_DLL
    bool m_bMissingDefinition;
#endif
};
#endif
