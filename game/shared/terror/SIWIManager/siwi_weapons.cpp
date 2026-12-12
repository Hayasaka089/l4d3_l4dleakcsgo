#include "cbase.h"
#include "siwi_weapons.h"
#ifdef CLIENT_DLL
#include "ClientTerrorPlayer.h"
#include "weapons_resource.h"
#include "filesystem.h"
#else
#include "TerrorPlayer.h"
#endif

LINK_ENTITY_TO_CLASS( weapon_siwi_gun, CSIWIGun );
IMPLEMENT_NETWORKCLASS_ALIASED( SIWIGun, DT_SIWIGun )
BEGIN_NETWORK_TABLE( CSIWIGun, DT_SIWIGun )
#ifdef CLIENT_DLL
    RecvPropString( RECVINFO( m_szSIWIScriptName ) ),
#else
    SendPropString( SENDINFO( m_szSIWIScriptName ) ),
#endif
END_NETWORK_TABLE()
BEGIN_PREDICTION_DATA( CSIWIGun )
END_PREDICTION_DATA()
#ifndef CLIENT_DLL
BEGIN_DATADESC( CSIWIGun )
    DEFINE_AUTO_ARRAY( m_szSIWIScriptName, FIELD_CHARACTER ),
END_DATADESC()
#endif

CSIWIGun::CSIWIGun()
{
    m_szSIWIScriptName.GetForModify()[0] = 0;
#ifdef CLIENT_DLL
    m_bMissingDefinition = false;
#endif
}

const char *CSIWIGun::GetSIWIScriptName() const
{
#ifdef CLIENT_DLL
    if ( m_bMissingDefinition || !m_szSIWIScriptName[0] )
        return SIWI_GetNativeClassname( SIWI_GUN );
#endif
    if ( m_szSIWIScriptName[0] )
        return m_szSIWIScriptName;
#ifdef CLIENT_DLL
    return SIWI_GetNativeClassname( SIWI_GUN );
#else
    return const_cast<CSIWIGun *>( this )->GetClassname();
#endif
}

void CSIWIGun::Precache()
{
#ifndef CLIENT_DLL
    Q_strncpy( m_szSIWIScriptName.GetForModify(), GetClassname(), MAX_WEAPON_STRING );
#endif
    BaseClass::Precache();
}
#ifdef CLIENT_DLL
bool CSIWIGun::ShouldPredict()
{
    return !m_bMissingDefinition && BaseClass::ShouldPredict();
}

void CSIWIGun::OnDataChanged( DataUpdateType_t type )
{
    if ( type == DATA_UPDATE_CREATED )
    {
        const char *name = m_szSIWIScriptName;
        char path[128];
        Q_snprintf( path, sizeof( path ), "scripts/%s.txt", name );
        m_bMissingDefinition = !SIWI_IsValidName( name ) || !filesystem->FileExists( path, "GAME" ) || !LoadSIWIWeaponData( name );
        if ( m_bMissingDefinition )
            LoadSIWIWeaponData( SIWI_GetNativeClassname( SIWI_GUN ) );
        if ( m_bMissingDefinition )
            Warning( "SIWI: client is missing definition %s; prediction disabled.\n", name );
    }
    BaseClass::OnDataChanged( type );
}
#endif

void CSIWIGun::Spawn()
{
    BaseClass::Spawn();
#ifndef CLIENT_DLL
    SIWI_QueueEvent( this, "OnSpawn", GetOwner() );
#endif
}

bool CSIWIGun::Deploy()
{
    const bool result = BaseClass::Deploy();
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnDeploy", GetOwner() );
#endif
    return result;
}

bool CSIWIGun::Holster( CBaseCombatWeapon *switchingTo )
{
    const bool result = BaseClass::Holster( switchingTo );
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnHolster", GetOwner(), switchingTo );
#endif
    return result;
}

bool CSIWIGun::Reload()
{
    const bool result = BaseClass::Reload();
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnReloadStart", GetOwner() );
#endif
    return result;
}

void CSIWIGun::FinishReload()
{
#ifndef CLIENT_DLL
    const bool wasReloading = IsReloading();
#endif
    BaseClass::FinishReload();
#ifndef CLIENT_DLL
    if ( wasReloading )
        SIWI_QueueEvent( this, "OnReloadEnd", GetOwner() );
#endif
}

void CSIWIGun::AbortReload()
{
#ifndef CLIENT_DLL
    const bool wasReloading = IsReloading();
#endif
    BaseClass::AbortReload();
#ifndef CLIENT_DLL
    if ( wasReloading )
        SIWI_QueueEvent( this, "OnReloadAbort", GetOwner() );
#endif
}
