#include "cbase.h"
#include "siwi_claw.h"
#include "siwi_manager.h"
#include "abilities/baseability.h"
#ifdef CLIENT_DLL
#include "ClientTerrorPlayer.h"
#include "filesystem.h"
#else
#include "TerrorPlayer.h"
#endif

#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( SIWIClaw, DT_WeaponSIWIClaw )
BEGIN_NETWORK_TABLE( CSIWIClaw, DT_WeaponSIWIClaw )
#ifdef CLIENT_DLL
    RecvPropString( RECVINFO( m_szSIWIScriptName ) ),
#else
    SendPropString( SENDINFO( m_szSIWIScriptName ) ),
#endif
END_NETWORK_TABLE()
BEGIN_PREDICTION_DATA( CSIWIClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_siwi_infected_claw, CSIWIClaw );
PRECACHE_WEAPON_REGISTER( weapon_siwi_infected_claw );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CSIWIClaw )
    DEFINE_AUTO_ARRAY( m_szSIWIScriptName, FIELD_CHARACTER ),
END_DATADESC()
#endif

CSIWIClaw::CSIWIClaw()
{
    m_szSIWIScriptName.GetForModify()[0] = 0;
#ifdef CLIENT_DLL
    m_bMissingDefinition = false;
#endif
}
const char *CSIWIClaw::GetSIWIScriptName() const
{
#ifdef CLIENT_DLL
    if ( m_bMissingDefinition ) return SIWI_GetNativeClassname( SIWI_CLAW );
#endif
    if ( m_szSIWIScriptName[0] ) return m_szSIWIScriptName;
    return SIWI_GetNativeClassname( SIWI_CLAW );
}
bool CSIWIClaw::SendWeaponAnim( int activity )
{
    const Activity translated = TranslateViewmodelActivity( (Activity)activity );
    const bool played = BaseClass::SendWeaponAnim( translated );
    return played || ( translated != activity && BaseClass::SendWeaponAnim( activity ) );
}

void CSIWIClaw::Precache()
{
#ifndef CLIENT_DLL
    Q_strncpy( m_szSIWIScriptName.GetForModify(), GetClassname(), MAX_WEAPON_STRING );
#endif
    BaseClass::Precache();
}
#ifdef CLIENT_DLL
void CSIWIClaw::OnDataChanged( DataUpdateType_t type )
{
    if ( type == DATA_UPDATE_CREATED )
    {
        const char *name = m_szSIWIScriptName;
        char path[128];
        Q_snprintf( path, sizeof( path ), "scripts/%s.txt", name );
        m_bMissingDefinition = !SIWI_IsValidName( name ) || !filesystem->FileExists( path, "GAME" ) || !LoadSIWIWeaponData( name );
        if ( m_bMissingDefinition )
        {
            LoadSIWIWeaponData( SIWI_GetNativeClassname( SIWI_CLAW ) );
            Warning( "SIWI: missing claw script %s; prediction disabled.\n", name );
        }
    }
    BaseClass::OnDataChanged( type );
}
bool CSIWIClaw::ShouldPredict() { return !m_bMissingDefinition && BaseClass::ShouldPredict(); }
#endif

extern ConVar ClawSwingInterval;
extern ConVar ClawSwingDuration;
extern ConVar ClawRange;
extern ConVar ClawRangeDown;

void CSIWIClaw::PrimaryAttack()
{
    CTerrorPlayer *owner = GetPlayerOwner();
    if ( !owner || !owner->IsAlive() || owner->IsGhost() ||
         owner->GetTeamNumber() != TEAM_ZOMBIE || !owner->CanAttack() ||
         owner->IsStunned() || owner->IsStaggering() ||
         owner->GetRunTopSpeed() < 10.0f || IsAttacking() ||
         IsFirePreventedUntilButtonRelease() )
        return;

    CBaseAbility *ability = owner->GetCustomAbility();
    if ( ability && ability->IsActive() )
        return;

    Vector forward;
    AngleVectors( owner->EyeAngles(), &forward );
    const float range = forward.z < -0.95f ? ClawRangeDown.GetFloat() : ClawRange.GetFloat();

    // The stock swing checks the alt-fire release latch because retail
    // claws swing on M2. Here M2 belongs exclusively to CBaseAbility.
    // Keep that latch intact while letting the M1 swing use native traces.
    const bool releasedAlt = m_releasedAltFireButton.Get();
    m_releasedAltFireButton = true;
    TrySwing( ClawSwingInterval.GetFloat(), ClawSwingDuration.GetFloat(), range );
    m_releasedAltFireButton = releasedAlt;

#ifdef GAME_DLL
    if ( ability && IsAttacking() )
        ability->SetSupressionTimer( GetAttackTimer().GetRemainingTime() );
    if ( IsAttacking() )
        SIWI_QueueEvent( this, "OnSwing", owner );
#endif
}

#ifdef GAME_DLL
float CSIWIClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
    // Native CClaw applies damage, impacts, doors and hit deduplication.
    // The script controls player damage only, not the retail breakable rules.
    return static_cast<float>( clamp( GetCSWpnData().m_iDamage, 0, 1000 ) );
}
void CSIWIClaw::OnPlayerHit( CTerrorPlayer *struck )
{
    BaseClass::OnPlayerHit( struck );
    SIWI_QueueEvent( this, "OnHit", GetPlayerOwner(), struck );
}
#endif
