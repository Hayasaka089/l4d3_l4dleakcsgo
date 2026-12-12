#ifndef SIWI_THROWABLES_H
#define SIWI_THROWABLES_H
#ifdef _WIN32
#pragma once
#endif
#include "weapon_basecsgrenade.h"
#include "siwi_manager.h"

#ifdef CLIENT_DLL
#define CSIWIThrowable C_SIWIThrowable
#endif

class CSIWIThrowable : public CBaseCSGrenade
{
public:
    DECLARE_CLASS( CSIWIThrowable, CBaseCSGrenade );
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
    DECLARE_DATADESC();
#endif

    CSIWIThrowable();
    const char *GetSIWIScriptName() const OVERRIDE;
    CSWeaponID GetWeaponID() const OVERRIDE { return WEAPON_NONE; }
    int GetSlot() const OVERRIDE { return 2; }
    void Precache() OVERRIDE;
    bool SendWeaponAnim( int activity ) OVERRIDE;
    void Spawn() OVERRIDE;
    bool Deploy() OVERRIDE;
    bool Holster( CBaseCombatWeapon *switchingTo ) OVERRIDE;
#ifdef CLIENT_DLL
    void OnDataChanged( DataUpdateType_t type ) OVERRIDE;
    bool ShouldPredict() OVERRIDE;
#endif

    void SecondaryAttack() OVERRIDE;
#ifndef CLIENT_DLL
    void EmitGrenade( Vector source, QAngle angles, Vector velocity,
                      AngularImpulse impulse, CBasePlayer *owner ) OVERRIDE;
#endif

private:
    CNetworkString( m_szSIWIScriptName, MAX_WEAPON_STRING );
#ifdef CLIENT_DLL
    bool m_bMissingDefinition;
#endif
};
#endif
