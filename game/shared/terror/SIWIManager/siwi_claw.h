#ifndef SIWI_CLAW_H
#define SIWI_CLAW_H
#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"

#ifdef CLIENT_DLL
#define CSIWIClaw C_SIWIClaw
#endif

// One native network class for independently registered claw scripts.
class CSIWIClaw : public CClaw
{
public:
    DECLARE_CLASS( CSIWIClaw, CClaw );
    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
    DECLARE_DATADESC();
#endif

    CSWeaponID GetWeaponID() const OVERRIDE { return WEAPON_NONE; }
    CSIWIClaw();
    const char *GetSIWIScriptName() const OVERRIDE;
    void Precache() OVERRIDE;
    bool SendWeaponAnim( int activity ) OVERRIDE;
#ifdef CLIENT_DLL
    void OnDataChanged( DataUpdateType_t type ) OVERRIDE;
    bool ShouldPredict() OVERRIDE;
#endif
    void PrimaryAttack() OVERRIDE;
    void SecondaryAttack() OVERRIDE {}
    bool HasSecondaryAttack() OVERRIDE { return false; }

protected:
#ifdef GAME_DLL
    float GetPlayerDamage( CTerrorPlayer *struck ) const OVERRIDE;
    void OnPlayerHit( CTerrorPlayer *struck ) OVERRIDE;
#endif
private:
    CNetworkString( m_szSIWIScriptName, MAX_WEAPON_STRING );
#ifdef CLIENT_DLL
    bool m_bMissingDefinition;
#endif
};

#endif
