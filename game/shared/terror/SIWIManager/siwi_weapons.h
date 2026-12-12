#ifndef SIWI_WEAPONS_H
#define SIWI_WEAPONS_H
#ifdef _WIN32
#pragma once
#endif
#include "weapons/terrorgun.h"
#include "siwi_manager.h"

#ifdef CLIENT_DLL
#define CSIWIGun C_SIWIGun
#endif

class CSIWIGun : public CTerrorGun
{
public:
    DECLARE_CLASS( CSIWIGun, CTerrorGun );
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
    DECLARE_DATADESC();
#endif

    CSIWIGun();
    const char *GetSIWIScriptName() const OVERRIDE;
    CSWeaponID GetWeaponID() const OVERRIDE { return WEAPON_NONE; }
    int GetSlot() const OVERRIDE { return clamp( GetWpnData().iSlot, 0, 1 ); }
    void Precache() OVERRIDE;
    void Spawn() OVERRIDE;
    bool Deploy() OVERRIDE;
    bool Holster( CBaseCombatWeapon *switchingTo ) OVERRIDE;
#ifdef CLIENT_DLL
    void OnDataChanged( DataUpdateType_t type ) OVERRIDE;
    bool ShouldPredict() OVERRIDE;
#endif

    bool IsFullyAutomatic() const OVERRIDE { return GetTerrorWeaponData().m_SIWI.fullAuto; }
    bool Reload() OVERRIDE;
    void FinishReload() OVERRIDE;
    void AbortReload() OVERRIDE;

private:
    CNetworkString( m_szSIWIScriptName, MAX_WEAPON_STRING );
#ifdef CLIENT_DLL
    bool m_bMissingDefinition;
#endif
};
#endif
