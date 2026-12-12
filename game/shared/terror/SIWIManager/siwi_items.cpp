#include "cbase.h"
#include "siwi_items.h"
#ifdef CLIENT_DLL
#include "ClientTerrorPlayer.h"
#include "weapons_resource.h"
#include "filesystem.h"
#else
#include "TerrorPlayer.h"
#endif
#include "in_buttons.h"

LINK_ENTITY_TO_CLASS( weapon_siwi_item, CSIWIItem );
IMPLEMENT_NETWORKCLASS_ALIASED( SIWIItem, DT_SIWIItem )
BEGIN_NETWORK_TABLE( CSIWIItem, DT_SIWIItem )
#ifdef CLIENT_DLL
    RecvPropString( RECVINFO( m_szSIWIScriptName ) ),
#else
    SendPropString( SENDINFO( m_szSIWIScriptName ) ),
#endif
END_NETWORK_TABLE()
BEGIN_PREDICTION_DATA( CSIWIItem )
END_PREDICTION_DATA()
#ifndef CLIENT_DLL
BEGIN_DATADESC( CSIWIItem )
    DEFINE_AUTO_ARRAY( m_szSIWIScriptName, FIELD_CHARACTER ),
END_DATADESC()
#endif

CSIWIItem::CSIWIItem()
{
    m_szSIWIScriptName.GetForModify()[0] = 0;
#ifdef CLIENT_DLL
    m_bMissingDefinition = false;
#endif
}

const char *CSIWIItem::GetSIWIScriptName() const
{
#ifdef CLIENT_DLL
    if ( m_bMissingDefinition || !m_szSIWIScriptName[0] )
        return SIWI_GetNativeClassname( SIWI_ITEM );
#endif
    if ( m_szSIWIScriptName[0] )
        return m_szSIWIScriptName;
#ifdef CLIENT_DLL
    return SIWI_GetNativeClassname( SIWI_ITEM );
#else
    return const_cast<CSIWIItem *>( this )->GetClassname();
#endif
}

void CSIWIItem::Precache()
{
#ifndef CLIENT_DLL
    Q_strncpy( m_szSIWIScriptName.GetForModify(), GetClassname(), MAX_WEAPON_STRING );
#endif
    BaseClass::Precache();
}
#ifdef CLIENT_DLL
bool CSIWIItem::ShouldPredict()
{
    return !m_bMissingDefinition && BaseClass::ShouldPredict();
}

void CSIWIItem::OnDataChanged( DataUpdateType_t type )
{
    if ( type == DATA_UPDATE_CREATED )
    {
        const char *name = m_szSIWIScriptName;
        char path[128];
        Q_snprintf( path, sizeof( path ), "scripts/%s.txt", name );
        m_bMissingDefinition = !SIWI_IsValidName( name ) || !filesystem->FileExists( path, "GAME" ) || !LoadSIWIWeaponData( name );
        if ( m_bMissingDefinition )
            LoadSIWIWeaponData( SIWI_GetNativeClassname( SIWI_ITEM ) );
        if ( m_bMissingDefinition )
            Warning( "SIWI: client is missing definition %s; prediction disabled.\n", name );
    }
    BaseClass::OnDataChanged( type );
}
#endif

void CSIWIItem::Spawn()
{
    BaseClass::Spawn();
#ifndef CLIENT_DLL
    SIWI_QueueEvent( this, "OnSpawn", GetOwner() );
#endif
}

bool CSIWIItem::Deploy()
{
    const bool result = BaseClass::Deploy();
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnDeploy", GetOwner() );
#endif
    return result;
}

bool CSIWIItem::Holster( CBaseCombatWeapon *switchingTo )
{
#ifndef CLIENT_DLL
    const bool wasUsing = IsBeltUseActive();
#endif
    const bool result = BaseClass::Holster( switchingTo );
#ifndef CLIENT_DLL
    if ( wasUsing && !IsBeltUseActive() )
        SIWI_QueueEvent( this, "OnUseCancel", GetOwner() );
    if ( result )
        SIWI_QueueEvent( this, "OnHolster", GetOwner(), switchingTo );
#endif
    return result;
}

bool CSIWIItem::CanUseOnSelf( CTerrorPlayer *player )
{
    return player && player->IsAlive() && !player->IsIncapacitated() && player->CanAttack();
}

float CSIWIItem::GetUseTimerDuration()
{
    return GetTerrorWeaponData().m_SIWI.useDuration;
}

void CSIWIItem::OnStartUse( CTerrorPlayer *player )
{
#ifndef CLIENT_DLL
    SIWI_QueueEvent( this, "OnUseStart", player, player );
#endif
}

void CSIWIItem::ItemPostFrame()
{
    CTerrorPlayer *owner = GetPlayerOwner();
    if ( IsBeltUseActive() &&
         ( !owner || !owner->IsAlive() || owner->IsIncapacitated() ||
           ( GetTerrorWeaponData().m_SIWI.holdToUse && !( owner->m_nButtons & IN_ATTACK ) ) ) )
    {
        CancelBeltUse();
#ifndef CLIENT_DLL
        SIWI_QueueEvent( this, "OnUseCancel", owner );
#endif
        return;
    }
    BaseClass::ItemPostFrame();
}

#ifndef CLIENT_DLL
void CSIWIItem::CompleteUse( CTerrorPlayer *owner )
{
    if ( !owner || !owner->IsAlive() )
        return;
    const SIWIInfo_t &settings = GetTerrorWeaponData().m_SIWI;
    if ( settings.healAmount > 0.0f )
        owner->TakeHealth( settings.healAmount, DMG_GENERIC );
    SIWI_QueueEvent( this, "OnUse", owner, owner );
}

bool CSIWIItem::ShouldConsumeOnUse() const
{
    return GetTerrorWeaponData().m_SIWI.consume;
}
#endif
