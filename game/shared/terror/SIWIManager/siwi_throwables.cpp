#include "cbase.h"
#include "siwi_throwables.h"
#ifdef CLIENT_DLL
#include "ClientTerrorPlayer.h"
#include "weapons_resource.h"
#include "filesystem.h"
#else
#include "TerrorPlayer.h"
#endif
#include "basecsgrenade_projectile.h"
#include "in_buttons.h"

LINK_ENTITY_TO_CLASS( weapon_siwi_throwable, CSIWIThrowable );
IMPLEMENT_NETWORKCLASS_ALIASED( SIWIThrowable, DT_SIWIThrowable )
BEGIN_NETWORK_TABLE( CSIWIThrowable, DT_SIWIThrowable )
#ifdef CLIENT_DLL
    RecvPropString( RECVINFO( m_szSIWIScriptName ) ),
#else
    SendPropString( SENDINFO( m_szSIWIScriptName ) ),
#endif
END_NETWORK_TABLE()
BEGIN_PREDICTION_DATA( CSIWIThrowable )
END_PREDICTION_DATA()
#ifndef CLIENT_DLL
BEGIN_DATADESC( CSIWIThrowable )
    DEFINE_AUTO_ARRAY( m_szSIWIScriptName, FIELD_CHARACTER ),
END_DATADESC()
#endif

CSIWIThrowable::CSIWIThrowable()
{
    m_szSIWIScriptName.GetForModify()[0] = 0;
#ifdef CLIENT_DLL
    m_bMissingDefinition = false;
#endif
}

const char *CSIWIThrowable::GetSIWIScriptName() const
{
#ifdef CLIENT_DLL
    if ( m_bMissingDefinition || !m_szSIWIScriptName[0] )
        return SIWI_GetNativeClassname( SIWI_THROWABLE );
#endif
    if ( m_szSIWIScriptName[0] )
        return m_szSIWIScriptName;
#ifdef CLIENT_DLL
    return SIWI_GetNativeClassname( SIWI_THROWABLE );
#else
    return const_cast<CSIWIThrowable *>( this )->GetClassname();
#endif
}

bool CSIWIThrowable::SendWeaponAnim( int activity )
{
    const Activity translated = TranslateViewmodelActivity( (Activity)activity );
    const bool played = BaseClass::SendWeaponAnim( translated );
    return played || ( translated != activity && BaseClass::SendWeaponAnim( activity ) );
}

void CSIWIThrowable::Precache()
{
#ifndef CLIENT_DLL
    Q_strncpy( m_szSIWIScriptName.GetForModify(), GetClassname(), MAX_WEAPON_STRING );
#endif
    BaseClass::Precache();

#ifndef CLIENT_DLL
    const SIWIInfo_t &settings = GetTerrorWeaponData().m_SIWI;
    if ( settings.projectileModel[0] )
        PrecacheModel( settings.projectileModel );
#endif
}
#ifdef CLIENT_DLL
bool CSIWIThrowable::ShouldPredict()
{
    return !m_bMissingDefinition && BaseClass::ShouldPredict();
}

void CSIWIThrowable::OnDataChanged( DataUpdateType_t type )
{
    if ( type == DATA_UPDATE_CREATED )
    {
        const char *name = m_szSIWIScriptName;
        char path[128];
        Q_snprintf( path, sizeof( path ), "scripts/%s.txt", name );
        m_bMissingDefinition = !SIWI_IsValidName( name ) || !filesystem->FileExists( path, "GAME" ) || !LoadSIWIWeaponData( name );
        if ( m_bMissingDefinition )
            LoadSIWIWeaponData( SIWI_GetNativeClassname( SIWI_THROWABLE ) );
        if ( m_bMissingDefinition )
            Warning( "SIWI: client is missing definition %s; prediction disabled.\n", name );
    }
    BaseClass::OnDataChanged( type );
}
#endif

void CSIWIThrowable::Spawn()
{
    BaseClass::Spawn();
#ifndef CLIENT_DLL
    SIWI_QueueEvent( this, "OnSpawn", GetOwner() );
#endif
}

bool CSIWIThrowable::Deploy()
{
    const bool result = BaseClass::Deploy();
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnDeploy", GetOwner() );
#endif
    return result;
}

bool CSIWIThrowable::Holster( CBaseCombatWeapon *switchingTo )
{
    const bool result = BaseClass::Holster( switchingTo );
#ifndef CLIENT_DLL
    if ( result )
        SIWI_QueueEvent( this, "OnHolster", GetOwner(), switchingTo );
#endif
    return result;
}

void CSIWIThrowable::SecondaryAttack()
{
    CTerrorWeapon::SecondaryAttack();
}

// One networked projectile class for every registered throwable definition.
#ifdef CLIENT_DLL
#define CSIWIProjectile C_SIWIProjectile
#endif
class CSIWIProjectile : public CBaseCSGrenadeProjectile
{
public:
    DECLARE_CLASS( CSIWIProjectile, CBaseCSGrenadeProjectile );
    DECLARE_NETWORKCLASS();
#ifndef CLIENT_DLL
    DECLARE_DATADESC();
    CSIWIProjectile() { m_szDefinition[0] = 0; }
    void Launch( const char *name, const CTerrorWeaponInfo &info,
                 const Vector &velocity, const AngularImpulse &impulse,
                 CBaseCombatCharacter *owner );
    void Spawn() OVERRIDE { UTIL_Remove( this ); }
    void Detonate() OVERRIDE;
private:
    char m_szDefinition[MAX_WEAPON_STRING];
#endif
};
LINK_ENTITY_TO_CLASS( siwi_projectile, CSIWIProjectile );
IMPLEMENT_NETWORKCLASS_ALIASED( SIWIProjectile, DT_SIWIProjectile )
BEGIN_NETWORK_TABLE( CSIWIProjectile, DT_SIWIProjectile )
END_NETWORK_TABLE()

#ifndef CLIENT_DLL
BEGIN_DATADESC( CSIWIProjectile )
    DEFINE_AUTO_ARRAY( m_szDefinition, FIELD_CHARACTER ),
    DEFINE_THINKFUNC( Detonate ),
END_DATADESC()

void CSIWIProjectile::Launch( const char *name, const CTerrorWeaponInfo &info,
                              const Vector &velocity, const AngularImpulse &impulse,
                              CBaseCombatCharacter *owner )
{
    Q_strncpy( m_szDefinition, name, sizeof( m_szDefinition ) );
    const SIWIInfo_t &settings = info.m_SIWI;
    SetModel( settings.projectileModel[0] ? settings.projectileModel : info.GetWorldModel() );
    BaseClass::Spawn();
    SetGravity( 0.4f );
    SetFriction( 0.2f );
    SetElasticity( 0.45f );
    SetCollisionGroup( COLLISION_GROUP_PROJECTILE );
    SetThrower( owner );
    SetOwnerEntity( owner );
    SetupInitialTransmittedGrenadeVelocity( velocity );
    SetAbsVelocity( velocity );
    ApplyLocalAngularVelocityImpulse( impulse );
    ChangeTeam( owner ? owner->GetTeamNumber() : TEAM_SURVIVOR );
    SetThink( &CSIWIProjectile::Detonate );
    SetNextThink( gpGlobals->curtime + settings.fuseTime );
}

void CSIWIProjectile::Detonate()
{
    SetThink( NULL );
    SetSolid( SOLID_NONE );
    const Vector position = GetAbsOrigin();
    SIWI_QueueNamedEvent( m_szDefinition, "OnDetonate", NULL,
                          GetThrower(), this, position );
    // The callback gets the captured position even if the entity is removed.
    UTIL_Remove( this );
}

void CSIWIThrowable::EmitGrenade( Vector source, QAngle angles, Vector velocity,
                                  AngularImpulse impulse, CBasePlayer *owner )
{
    CSIWIProjectile *projectile = static_cast<CSIWIProjectile *>(
        CreateEntityByName( "siwi_projectile" ) );
    if ( !projectile )
        return;
    projectile->SetAbsOrigin( source );
    projectile->SetAbsAngles( angles );
    projectile->Launch( GetSIWIScriptName(), GetTerrorWeaponData(), velocity, impulse, owner );
    SIWI_QueueEvent( this, "OnThrow", owner, projectile );
}
#endif
