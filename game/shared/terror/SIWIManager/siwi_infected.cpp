#include "cbase.h"
#include "siwi_infected.h"
#include "in_buttons.h"
#include "utldict.h"
#ifndef CLIENT_DLL
#include "siwi_manager.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "utldict.h"
#include "zombieplayerbot/bosszombieplayerbot.h"
#include "nextbotplayerlocomotion.h"
#include "zombiebot/zombiebotvision.h"
#include "zombiebot/infected/infected.h"
#include "nextbotchasepath.h"
#include "zombiemanager.h"
#include "terrorgamerules.h"
#include "vscript_server.h"
#endif
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( SIWIInfectedAbility, DT_SIWIInfectedAbility )
BEGIN_NETWORK_TABLE( CSIWIInfectedAbility, DT_SIWIInfectedAbility )
#ifdef CLIENT_DLL
    RecvPropString( RECVINFO( m_definition ) ),
    RecvPropString( RECVINFO( m_displayName ) ),
    RecvPropString( RECVINFO( m_portrait ) ),
    RecvPropString( RECVINFO( m_abilityName ) ),
    RecvPropString( RECVINFO( m_icon ) ),
    RecvPropString( RECVINFO( m_fill ) ),
    RecvPropFloat( RECVINFO( m_speed ) ),
    RecvPropFloat( RECVINFO( m_activeSpeed ) ),
    RecvPropFloat( RECVINFO( m_friction ) ),
    RecvPropBool( RECVINFO( m_lockMovement ) ),
    RecvPropInt( RECVINFO( m_phase ) ),
#else
    SendPropString( SENDINFO( m_definition ) ),
    SendPropString( SENDINFO( m_displayName ) ),
    SendPropString( SENDINFO( m_portrait ) ),
    SendPropString( SENDINFO( m_abilityName ) ),
    SendPropString( SENDINFO( m_icon ) ),
    SendPropString( SENDINFO( m_fill ) ),
    SendPropFloat( SENDINFO( m_speed ), 0, SPROP_NOSCALE ),
    SendPropFloat( SENDINFO( m_activeSpeed ), 0, SPROP_NOSCALE ),
    SendPropFloat( SENDINFO( m_friction ), 0, SPROP_NOSCALE ),
    SendPropBool( SENDINFO( m_lockMovement ) ),
    SendPropInt( SENDINFO( m_phase ), 2, SPROP_UNSIGNED ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
// The retail timer caches const char pointers. Keep them immutable and valid
// for the client process, including switches and entity destruction.
static const char *SIWI_StableTimerTexture( const char *path, const char *fallback )
{
    if ( !path || !path[0] ) return fallback;
    static CUtlDict<int, int> cache;
    static char strings[1024][MAX_PATH];
    const int index = cache.Find( path );
    if ( index != cache.InvalidIndex() ) return strings[cache[index]];
    if ( cache.Count() >= ARRAYSIZE( strings ) ) return fallback;
    const int slot = cache.Count();
    Q_strncpy( strings[slot], path, MAX_PATH );
    cache.Insert( path, slot );
    return strings[slot];
}
const char *CSIWIInfectedAbility::GetTimerBaseTexture() const
{
    return SIWI_StableTimerTexture( m_icon, BaseClass::GetTimerBaseTexture() );
}
const char *CSIWIInfectedAbility::GetTimerProgressTexture() const
{
    return SIWI_StableTimerTexture( m_fill, BaseClass::GetTimerProgressTexture() );
}
#endif

#ifndef CLIENT_DLL
LINK_ENTITY_TO_CLASS( ability_siwi_infected, CSIWIInfectedAbility );
BEGIN_DATADESC( CSIWIInfectedAbility )
END_DATADESC()
#endif

CSIWIInfectedAbility::CSIWIInfectedAbility()
{
    SetPredictionEligible( false );
    m_definition.GetForModify()[0] = 0;
    m_displayName.GetForModify()[0] = 0;
    m_portrait.GetForModify()[0] = 0;
    m_abilityName.GetForModify()[0] = 0;
    m_icon.GetForModify()[0] = 0;
    m_fill.GetForModify()[0] = 0;
    m_speed = 200;
    m_activeSpeed = -1;
    m_friction = 1;
    m_lockMovement = false;
    m_phase = 0;
#ifndef CLIENT_DLL
    m_powerCount = 0; m_selected = 0;
    m_phaseEnd = m_nextTick = m_nextTouch = 0;
    Q_memset( m_powers, 0, sizeof( m_powers ) );
    Q_memset( m_ready, 0, sizeof( m_ready ) );
#endif
}

int CSIWIInfectedAbility::GetButton() const { return IN_ATTACK2; }
bool CSIWIInfectedAbility::IsAbilityReadyToFire() const
{
    CTerrorPlayer *owner = GetOwner();
    return m_definition[0] && owner && owner->IsAlive() && !owner->IsGhost() &&
        owner->GetTeamNumber() == TEAM_ZOMBIE && owner->GetClass() == ZOMBIE_SIWI &&
        !owner->IsStunned() && !owner->IsStaggering() && !IsActive() &&
        BaseClass::IsAbilityReadyToFire();
}
bool CSIWIInfectedAbility::HasAbilityTarget() const
{
#ifdef CLIENT_DLL
    return false; // target selection and all script effects are server-authoritative
#else
    return m_powerCount > 0 && (!m_powers[m_selected].requiresTarget || FindTarget() != NULL);
#endif
}
void CSIWIInfectedAbility::ActivateAbility()
{
#ifndef CLIENT_DLL
    TryActivate( FindTarget() );
#endif
}
void CSIWIInfectedAbility::OnButtonReleased()
{
#ifndef CLIENT_DLL
    if ( IsActive() && m_powers[m_selected].cancelOnRelease ) Cancel();
#endif
}
void CSIWIInfectedAbility::UpdateAbility()
{
#ifndef CLIENT_DLL
    if ( !IsActive() ) return;
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !owner->IsAlive() || owner->IsGhost() || owner->IsIncapacitated() ||
         owner->GetTeamNumber() != TEAM_ZOMBIE || IsBeingSuppressed() )
    { Cancel(); return; }
    const SIWIInfectedPower &power = m_powers[m_selected];
    if ( m_phase == 1 && power.requiresTarget && !ValidTarget( ToTerrorPlayer( m_target.Get() ) ) )
    { Cancel(); return; }
    if ( gpGlobals->curtime < m_phaseEnd )
    {
        if ( m_phase == 2 && power.tickInterval > 0 && gpGlobals->curtime >= m_nextTick )
        {
            m_nextTick = gpGlobals->curtime + power.tickInterval;
            EmitPhase( "OnAbilityTick" );
        }
        return;
    }
    if ( m_phase == 1 )
    {
        BaseClass::ActivateAbility();
        StartActivationTimer( power.cooldown );
        m_ready[m_selected] = gpGlobals->curtime + power.cooldown;
        m_phase = 2;
        m_phaseEnd = gpGlobals->curtime + power.duration;
        m_nextTick = gpGlobals->curtime + power.tickInterval;
        EmitPhase( "OnAbility" );
    }
    else
    {
        EmitPhase( "OnAbilityEnd" );
        m_phase = 0;
        m_target = NULL;
    }
#endif
}

#ifndef CLIENT_DLL
namespace
{
    CUtlDict<SIWIInfectedDefinition, int> s_definitions;
    bool IsToken( const char *name )
    {
        if ( !name || !name[0] || Q_strlen( name ) >= 64 ) return false;
        for ( const char *p = name; *p; ++p )
            if ( !(*p >= 'a' && *p <= 'z') && !(*p >= '0' && *p <= '9') && *p != '_' ) return false;
        return true;
    }
    bool IsAsset( const char *path, const char *prefix )
    {
        return path && path[0] && !Q_strncmp( path, prefix, Q_strlen( prefix ) ) &&
            !Q_strstr( path, ".." ) && !Q_strstr( path, "\\" ) && !Q_strstr( path, ":" );
    }
    bool HasMaterial( const char *path )
    {
        if ( !IsAsset( path, "" ) ) return false;
        char file[MAX_PATH];
        Q_snprintf( file, sizeof( file ), "materials/vgui/%s.vmt", path );
        return filesystem->FileExists( file, "GAME" );
    }
    float ReadFloat( KeyValues *kv, const char *key, float value, float minValue, float maxValue )
    {
        const float result = kv->GetFloat( key, value );
        return IsFinite( result ) ? clamp( result, minValue, maxValue ) : value;
    }
    bool ParsePower( KeyValues *kv, const char *id, SIWIInfectedPower &power )
    {
        if ( !IsToken( id ) || Q_strlen( id ) >= sizeof( power.id ) ) return false;
        Q_strncpy( power.id, id, sizeof( power.id ) );
        Q_strncpy( power.name, kv->GetString( "Name", id ), sizeof( power.name ) );
        Q_strncpy( power.icon, kv->GetString( "Icon", "" ), sizeof( power.icon ) );
        Q_strncpy( power.fill, kv->GetString( "Fill", "" ), sizeof( power.fill ) );
        power.range = ReadFloat( kv, "Range", 150, 1, 4096 );
        power.cooldown = ReadFloat( kv, "Cooldown", 8, 0.1f, 600 );
        power.windup = ReadFloat( kv, "Windup", 0.2f, 0, 30 );
        power.duration = ReadFloat( kv, "Duration", 0, 0, 30 );
        power.tickInterval = ReadFloat( kv, "TickInterval", 0, 0, 30 );
        if ( power.tickInterval > 0 ) power.tickInterval = MAX( 0.1f, power.tickInterval );
        power.activeSpeed = ReadFloat( kv, "ActiveSpeed", -1, -1, 1500 );
        power.friction = ReadFloat( kv, "FrictionMultiplier", 1, 0.05f, 4 );
        power.requiresTarget = kv->GetBool( "RequiresTarget", true );
        power.lockMovement = kv->GetBool( "LockMovement", false );
        power.cancelOnDamage = kv->GetBool( "CancelOnDamage", false );
        power.cancelOnRelease = kv->GetBool( "CancelOnRelease", false );
        power.autoUse = kv->GetBool( "AutoUse", true );
        return power.name[0] && (!power.icon[0] || HasMaterial( power.icon )) &&
            (!power.fill[0] || HasMaterial( power.fill ));
    }
}
bool SIWI_IsInfectedName( const char *name )
{
    return IsToken( name ) && !Q_strncmp( name, "infected_", 9 ) && Q_strlen( name ) > 9;
}
const SIWIInfectedDefinition *SIWI_FindInfectedDefinition( const char *name )
{
    if ( !name ) return NULL;
    const int idx = s_definitions.Find( name );
    return idx == s_definitions.InvalidIndex() ? NULL : &s_definitions[idx];
}
const SIWIInfectedDefinition *SIWI_ResolveInfectedSpawnName( const char *name, bool &ambiguous )
{
    ambiguous = false;
    if ( !name || !name[0] ) return NULL;
    const SIWIInfectedDefinition *match = SIWI_FindInfectedDefinition( name );
    if ( match ) return match;
    FOR_EACH_DICT( s_definitions, i )
    {
        const SIWIInfectedDefinition &def = s_definitions[i];
        if ( Q_stricmp( name, def.classname + 9 ) && Q_stricmp( name, def.displayName ) )
            continue;
        if ( match )
        {
            ambiguous = true;
            return NULL;
        }
        match = &def;
    }
    return match;
}
int SIWI_CompleteInfectedSpawn( const char *command, const char *partial,
    char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count )
{
    const int len = Q_strlen( partial );
    FOR_EACH_DICT( s_definitions, i )
    {
        if ( count >= COMMAND_COMPLETION_MAXITEMS ) break;
        const SIWIInfectedDefinition &def = s_definitions[i];
        if ( Q_strnicmp( partial, def.classname, len ) &&
             Q_strnicmp( partial, def.classname + 9, len ) &&
             Q_strnicmp( partial, def.displayName, len ) )
            continue;
        // The engine completion buffer is smaller than some legal classnames.
        if ( Q_strlen( command ) + 1 + Q_strlen( def.classname ) >= COMMAND_COMPLETION_ITEM_LENGTH )
            continue;
        Q_snprintf( commands[count++], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", command, def.classname );
    }
    return count;
}
bool SIWI_LoadInfectedDefinition( const char *name, const char *claw )
{
    if ( !SIWI_IsInfectedName( name ) || SIWI_FindInfectedDefinition( name ) ||
         !CBaseEntity::IsPrecacheAllowed() ) return false;
    if ( !claw || !claw[0] || !SIWI_IsRegisteredClaw( claw ) )
    {
        Warning( "SIWI: %s requires a claw registered in VScript, got %s\n", name, claw ? claw : "" );
        return false;
    }
    char path[MAX_PATH];
    Q_snprintf( path, sizeof( path ), "scripts/siwi/%s.txt", name );
    KeyValues *kv = new KeyValues( "InfectedData" );
    if ( !kv->LoadFromFile( filesystem, path, "GAME" ) )
    { kv->deleteThis(); return false; }
    SIWIInfectedDefinition def;
    Q_memset( &def, 0, sizeof( def ) );
    Q_strncpy( def.classname, name, sizeof( def.classname ) );
    Q_strncpy( def.claw, claw, sizeof( def.claw ) );
    Q_strncpy( def.displayName, kv->GetString( "Name" ), sizeof( def.displayName ) );
    Q_strncpy( def.model, kv->GetString( "Model" ), sizeof( def.model ) );
    Q_strncpy( def.portrait, kv->GetString( "Portrait" ), sizeof( def.portrait ) );
    def.health = clamp( kv->GetInt( "Health", 250 ), 1, 10000 );
    def.speed = ReadFloat( kv, "Speed", 200, 1, 600 );
    def.playable = kv->GetBool( "Playable", true );
    KeyValues *ability = kv->FindKey( "Ability" );
    KeyValues *powers = kv->FindKey( "Abilities" );
    bool valid = def.displayName[0] && IsAsset( def.model, "models/" ) &&
        filesystem->FileExists( def.model, "GAME" ) && (!def.portrait[0] || HasMaterial( def.portrait ));
    if ( powers )
    {
        for ( KeyValues *power = powers->GetFirstTrueSubKey(); power && valid; power = power->GetNextTrueSubKey() )
        {
            if ( def.powerCount == SIWI_MAX_INFECTED_ABILITIES ) { valid = false; break; }
            for ( int i = 0; i < def.powerCount; ++i )
                if ( !Q_strcmp( def.powers[i].id, power->GetName() ) ) valid = false;
            if ( !valid || !ParsePower( power, power->GetName(), def.powers[def.powerCount] ) )
            { valid = false; break; }
            ++def.powerCount;
        }
    }
    else if ( ability && ParsePower( ability, "primary", def.powers[0] ) )
        def.powerCount = 1;
    valid = valid && def.powerCount > 0;
    kv->deleteThis();
    if ( !valid ) { Warning( "SIWI: invalid infected definition %s\n", path ); return false; }
    CBaseEntity::PrecacheModel( def.model );
    s_definitions.Insert( name, def );
    return true;
}
void SIWI_ClearInfectedDefinitions() { s_definitions.Purge(); }
void CSIWIInfectedAbility::Configure( const SIWIInfectedDefinition &def, CTerrorPlayer *owner )
{
    Q_strncpy( m_definition.GetForModify(), def.classname, 64 );
    Q_strncpy( m_displayName.GetForModify(), def.displayName, 128 );
    Q_strncpy( m_portrait.GetForModify(), def.portrait, MAX_PATH );
    m_speed = def.speed;
    m_powerCount = def.powerCount;
    Q_memcpy( m_powers, def.powers, sizeof( m_powers ) );
    Q_memset( m_ready, 0, sizeof( m_ready ) );
    ApplyPower( 0 );
    OnCreate( owner );
    SetOwnerEntity( owner );
}
void CSIWIInfectedAbility::ApplyPower( int index )
{
    m_selected = index;
    const SIWIInfectedPower &power = m_powers[index];
    Q_strncpy( m_abilityName.GetForModify(), power.name, 64 );
    Q_strncpy( m_icon.GetForModify(), power.icon, MAX_PATH );
    Q_strncpy( m_fill.GetForModify(), power.fill, MAX_PATH );
    m_activeSpeed = power.activeSpeed;
    m_friction = power.friction;
    m_lockMovement = power.lockMovement;
    StartActivationTimer( MAX( 0.0f, m_ready[index] - gpGlobals->curtime ), power.cooldown );
}
bool CSIWIInfectedAbility::SelectPower( const char *id )
{
    if ( !id || IsActive() ) return false;
    for ( int i = 0; i < m_powerCount; ++i )
        if ( !Q_strcmp( id, m_powers[i].id ) )
        {
            if ( i != m_selected )
            {
                m_ready[m_selected] = MAX( m_ready[m_selected], gpGlobals->curtime + GetActivationTimeRemaining() );
                ApplyPower( i );
            }
            return true;
        }
    return false;
}
float CSIWIInfectedAbility::PowerCooldown( const char *id ) const
{
    if ( !id ) return -1;
    for ( int i = 0; i < m_powerCount; ++i )
        if ( !Q_strcmp( id, m_powers[i].id ) )
            return MAX( 0.0f, i == m_selected ? GetActivationTimeRemaining() : m_ready[i] - gpGlobals->curtime );
    return -1;
}
bool CSIWIInfectedAbility::TryActivate( CTerrorPlayer *target )
{
    if ( !m_powerCount || !IsAbilityReadyToFire() ) return false;
    const SIWIInfectedPower &power = m_powers[m_selected];
    if ( (power.requiresTarget || target) && !ValidTarget( target ) ) return false;
    m_target = target;
    m_phase = 1;
    m_phaseEnd = gpGlobals->curtime + power.windup;
    m_nextTouch = gpGlobals->curtime;
    EmitPhase( "OnAbilityStart" );
    return true;
}
bool CSIWIInfectedAbility::ValidTarget( CTerrorPlayer *target ) const
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !target || !target->IsAlive() || !IsASurvivorTeam( target->GetTeamNumber() ) )
        return false;
    if ( !m_powerCount || owner->EyePosition().DistToSqr( target->WorldSpaceCenter() ) > Square( m_powers[m_selected].range ) ) return false;
    trace_t tr;
    UTIL_TraceLine( owner->EyePosition(), target->WorldSpaceCenter(), MASK_SHOT, owner, COLLISION_GROUP_NONE, &tr );
    return tr.m_pEnt == target || tr.fraction == 1.0f;
}
CTerrorPlayer *CSIWIInfectedAbility::FindTarget() const
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !m_powerCount ) return NULL;
    Vector forward;
    owner->EyeVectors( &forward );
    trace_t tr;
    UTIL_TraceLine( owner->EyePosition(), owner->EyePosition() + forward*m_powers[m_selected].range, MASK_SHOT, owner, COLLISION_GROUP_NONE, &tr );
    CTerrorPlayer *target = ToTerrorPlayer( tr.m_pEnt );
    return ValidTarget( target ) ? target : NULL;
}
void CSIWIInfectedAbility::EmitPhase( const char *event )
{
    CTerrorPlayer *owner = GetOwner();
    if ( owner && m_powerCount )
    {
        char qualified[64];
        Q_snprintf( qualified, sizeof( qualified ), "%s_%s", event, m_powers[m_selected].id );
        SIWI_QueueNamedEvent( m_definition, qualified, this, owner, m_target.Get(), owner->GetAbsOrigin() );
    }
}
void CSIWIInfectedAbility::Cancel()
{
    if ( !IsActive() ) return;
    EmitPhase( "OnAbilityCancel" );
    if ( m_phase == 1 )
    {
        m_ready[m_selected] = gpGlobals->curtime + 0.25f;
        StartActivationTimer( 0.25f );
    }
    m_phase = 0; m_target = NULL;
}
void CSIWIInfectedAbility::OnStunned( float duration )
{
    SetSupressionTimer( duration );
    Cancel();
}
void CSIWIInfectedAbility::OnDestroy() { Cancel(); }
void CSIWIInfectedAbility::OnOwnerLeaveActiveState()
{
    Cancel();
    BaseClass::OnOwnerLeaveActiveState();
}
void CSIWIInfectedAbility::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
    if ( IsActive() && info.GetDamage() > 0 && m_powers[m_selected].cancelOnDamage ) Cancel();
}
void CSIWIInfectedAbility::OnTouch( CBaseEntity *other )
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !other || other == owner || m_phase != 2 || gpGlobals->curtime < m_nextTouch ) return;
    m_nextTouch = gpGlobals->curtime + 0.1f;
    char event[64];
    Q_snprintf( event, sizeof( event ), "OnAbilityTouch_%s", m_powers[m_selected].id );
    SIWI_QueueNamedEvent( m_definition, event, this, owner, other, other->GetAbsOrigin() );
}
void CSIWIInfectedAbility::OnOwnerChanged( CTerrorPlayer *owner )
{
    Cancel();
    BaseClass::OnOwnerChanged( owner );
    SetOwnerEntity( owner );
}
CSIWIInfectedAbility *SIWI_CreateInfectedAbility( CTerrorPlayer *owner, const char *name )
{
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( name );
    if ( !def || !owner || owner->GetTeamNumber() != TEAM_ZOMBIE || owner->GetClass() != ZOMBIE_SIWI ) return NULL;
    CSIWIInfectedAbility *ability = dynamic_cast<CSIWIInfectedAbility *>(
        CBaseEntity::Create( "ability_siwi_infected", owner->EyePosition(), owner->GetAbsAngles(), owner ) );
    if ( ability ) ability->Configure( *def, owner );
    return ability;
}

class CSIWIInfectedBot : public BossZombiePlayerBot
{
public:
    DECLARE_CLASS( CSIWIInfectedBot, BossZombiePlayerBot );
    DECLARE_DATADESC();
    DECLARE_NETWORKCLASS();
    CSIWIInfectedBot();
    ~CSIWIInfectedBot();
    static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *name );
    bool CanBeA( ZombieClassType type ) const OVERRIDE { return type == ZOMBIE_SIWI; }
    void Spawn() OVERRIDE;
    CSIWIInfectedBot *GetEntity() const OVERRIDE { return const_cast<CSIWIInfectedBot *>( this ); }
    PlayerBody *GetBodyInterface() const OVERRIDE { return m_body; }
    PlayerLocomotion *GetLocomotionInterface() const OVERRIDE { return m_locomotion; }
    ZombieBotVision *GetVisionInterface() const OVERRIDE { return m_vision; }
    IIntention *GetIntentionInterface() const OVERRIDE { return m_intention; }
    bool MoveTo( const Vector &goal ) { if ( !goal.IsValid() ) return false; m_goal = goal; m_hasGoal = true; m_target = NULL; return true; }
    bool SetTarget( CTerrorPlayer *target ) { if ( target && (!target->IsAlive() || !target->IsOnASurvivorTeam()) ) return false; m_target = target; m_hasGoal = false; return true; }
    void SetAutoTarget( bool enabled ) { m_autoTarget = enabled; }
    void StopMoving() { m_hasGoal = false; m_target = NULL; m_autoTarget = false; }
    bool HasGoal() const { return m_hasGoal; }
    Vector GetGoal() const { return m_goal; }
    void ClearGoal() { m_hasGoal = false; }
    CTerrorPlayer *GetForcedTarget() const { return m_target.Get(); }
    bool AutoTarget() const { return m_autoTarget; }
    void Queue( const char *event, CBaseEntity *subject = NULL ) {
        SIWI_QueueNamedEvent( GetSIWIInfectedName(), event, NULL, this, subject, GetAbsOrigin() );
    }
private:
    PlayerBody *m_body;
    PlayerLocomotion *m_locomotion;
    ZombieBotVision *m_vision;
    IIntention *m_intention;
    Vector m_goal;
    CHandle<CTerrorPlayer> m_target;
    bool m_hasGoal, m_autoTarget;
};
extern ConVar ZombieAllowAIToUseAbilities;
class CSIWIInfectedAction : public Action<CSIWIInfectedBot>
{
public:
    CSIWIInfectedAction() : m_path( ChasePath::LEAD_SUBJECT ) {}
    const char *GetName() const OVERRIDE { return "SIWIInfected"; }
    ActionResult<CSIWIInfectedBot> Update( CSIWIInfectedBot *me, float interval ) OVERRIDE
    {
        if ( !me->IsAlive() || me->IsGhost() || me->IsIncapacitated() ) return Continue();
        if ( m_think.IsElapsed() ) { me->Queue( "OnThink" ); m_think.Start( 0.25f ); }
        if ( me->HasGoal() )
        {
            const Vector goal = me->GetGoal();
            if ( me->GetAbsOrigin().DistToSqr( goal ) <= Square( 32.0f ) )
            {
                me->ClearGoal();
                m_movePath.Invalidate();
                me->Queue( "OnMoveSuccess" );
            }
            else if ( m_repath.IsElapsed() )
            {
                InfectedPathCost cost( me );
                if ( !m_movePath.Compute( me, goal, cost ) )
                { me->ClearGoal(); me->Queue( "OnMoveFailure" ); }
                m_repath.Start( 0.4f );
            }
            if ( me->HasGoal() && m_movePath.IsValid() )
            { me->GetLocomotionInterface()->Run(); m_movePath.Update( me ); }
            return Continue();
        }
        m_movePath.Invalidate();
        m_target = me->GetForcedTarget();
        if ( !m_target.Get() && me->AutoTarget() ) m_target = me->ChooseVictim( NULL );
        if ( !m_target.Get() || !m_target->IsAlive() )
        {
            m_path.Invalidate();
            return Continue();
        }
        me->GetBodyInterface()->AimHeadTowards( m_target.Get(), IBody::IMPORTANT, 0.5f );
        CSIWIInfectedAbility *ability = dynamic_cast<CSIWIInfectedAbility *>( me->GetCustomAbility() );
        if ( ability && ability->IsActive() ) return Continue();
        if ( ZombieAllowAIToUseAbilities.GetBool() && ability && ability->IsAutoUseEnabled() && ability->IsAbilityReadyToFire() &&
             ability->HasAbilityTarget() )
        {
            me->PressMeleeButton();
            return Continue();
        }
        if ( me->IsRangeLessThan( m_target.Get(), 65.0f ) &&
             me->GetVisionInterface()->IsAbleToSee( m_target.Get(), IVision::DISREGARD_FOV ) )
            me->PressFireButton();
        else
        {
            InfectedPathCost cost( me );
            m_path.Update( me, m_target.Get(), cost );
        }
        return Continue();
    }
    EventDesiredResult<CSIWIInfectedBot> OnStuck( CSIWIInfectedBot *me ) OVERRIDE
    {
        m_path.Invalidate();
        m_movePath.Invalidate();
        m_repath.Invalidate();
        me->Queue( "OnStuck" );
        return TryContinue();
    }
    EventDesiredResult<CSIWIInfectedBot> OnSight( CSIWIInfectedBot *me, CBaseEntity *subject ) OVERRIDE
    { me->Queue( "OnSight", subject ); return TryContinue(); }
    EventDesiredResult<CSIWIInfectedBot> OnLostSight( CSIWIInfectedBot *me, CBaseEntity *subject ) OVERRIDE
    { me->Queue( "OnLostSight", subject ); return TryContinue(); }
    EventDesiredResult<CSIWIInfectedBot> OnThreatChanged( CSIWIInfectedBot *me, CBaseEntity *subject ) OVERRIDE
    { me->Queue( "OnThreatChanged", subject ); return TryContinue(); }
private:
    CHandle<CTerrorPlayer> m_target;
    ChasePath m_path;
    PathFollower m_movePath;
    CountdownTimer m_think, m_repath;
};
class CSIWIInfectedIntention : public IIntention
{
public:
    CSIWIInfectedIntention( CSIWIInfectedBot *bot ) : IIntention( bot ), m_bot( bot ), m_behavior( NULL ) {}
    ~CSIWIInfectedIntention() { delete m_behavior; }
    void Reset() OVERRIDE
    {
        IIntention::Reset();
        delete m_behavior;
        m_behavior = new Behavior<CSIWIInfectedBot>( new CSIWIInfectedAction );
    }
    void Update() OVERRIDE { if ( m_behavior ) m_behavior->Update( m_bot, GetUpdateInterval() ); }
    INextBotEventResponder *FirstContainedResponder() const OVERRIDE { return m_behavior; }
private:
    CSIWIInfectedBot *m_bot;
    Behavior<CSIWIInfectedBot> *m_behavior;
};
LINK_ENTITY_TO_CLASS( siwi_infected_bot, CSIWIInfectedBot );
BEGIN_DATADESC( CSIWIInfectedBot )
END_DATADESC()
IMPLEMENT_SERVERCLASS_ST( CSIWIInfectedBot, DT_SIWIInfectedBot )
END_SEND_TABLE()
CSIWIInfectedBot::CSIWIInfectedBot()
{
    m_goal.Init(); m_hasGoal = false; m_autoTarget = true;
    m_body = new PlayerBody( this );
    m_locomotion = new PlayerLocomotion( this );
    m_vision = new ZombieBotVision( this );
    m_intention = new CSIWIInfectedIntention( this );
}
CSIWIInfectedBot::~CSIWIInfectedBot()
{
    delete m_intention;
    delete m_vision;
    delete m_locomotion;
    delete m_body;
}
CBasePlayer *CSIWIInfectedBot::AllocatePlayerEntity( edict_t *edict, const char *name )
{
    CBasePlayer::s_PlayerEdict = edict;
    return static_cast<CBasePlayer *>( CreateEntityByName( "siwi_infected_bot" ) );
}
void CSIWIInfectedBot::Spawn()
{
    m_hasGoal = false; m_autoTarget = true; m_target = NULL;
    if ( GetTeamNumber() == TEAM_ZOMBIE ) g_ZombieClass = ZOMBIE_SIWI;
    BaseClass::Spawn();
    GetBodyInterface()->SetArousal( IBody::INTENSE );
    if ( GetClass() == ZOMBIE_SIWI ) Queue( "OnSpawn" );
}
static CSIWIInfectedBot *LiveSIWIBot( CBaseEntity *entity )
{
    CSIWIInfectedBot *bot = dynamic_cast<CSIWIInfectedBot *>( entity );
    return bot && bot->IsAlive() && !bot->IsGhost() && bot->GetClass() == ZOMBIE_SIWI ? bot : NULL;
}
INextBot *SIWI_InfectedNextBot( CBaseEntity *entity ) { return LiveSIWIBot( entity ); }
bool SIWI_InfectedMoveTo( CBaseEntity *entity, const Vector &goal )
{ CSIWIInfectedBot *bot = LiveSIWIBot( entity ); return bot && bot->MoveTo( goal ); }
bool SIWI_InfectedSetTarget( CBaseEntity *entity, CBaseEntity *target )
{ CSIWIInfectedBot *bot = LiveSIWIBot( entity ); CTerrorPlayer *player = ToTerrorPlayer( target ); return bot && (!target || player) && bot->SetTarget( player ); }
bool SIWI_InfectedSetAutoTarget( CBaseEntity *entity, bool enabled )
{ CSIWIInfectedBot *bot = LiveSIWIBot( entity ); if ( !bot ) return false; bot->SetAutoTarget( enabled ); return true; }
bool SIWI_InfectedStop( CBaseEntity *entity )
{ CSIWIInfectedBot *bot = LiveSIWIBot( entity ); if ( !bot ) return false; bot->StopMoving(); bot->GetLocomotionInterface()->Stop(); return true; }
CTerrorPlayer *SIWI_CreateInfectedBot( const char *name )
{
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( name );
    if ( !def ) return NULL;
    CSIWIInfectedBot *bot = NextBotCreatePlayerBot<CSIWIInfectedBot>( def->displayName );
    if ( bot ) bot->SetSIWIInfectedForSpawn( name );
    return bot;
}
static bool ScriptSelectInfected( HSCRIPT handle, const char *name )
{
    CTerrorPlayer *player = ToTerrorPlayer( ToEnt( handle ) );
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( name );
    return player && !player->IsBot() && !player->IsAlive() &&
        player->GetTeamNumber() == TEAM_ZOMBIE && CTerrorGameRules::HasPlayerControlledZombies() &&
        def && def->playable && player->SetSIWIInfectedForSpawn( name );
}
static CSIWIInfectedAbility *ScriptPower( HSCRIPT handle )
{
    CTerrorPlayer *player = ToTerrorPlayer( ToEnt( handle ) );
    return player && player->GetTeamNumber() == TEAM_ZOMBIE && player->GetClass() == ZOMBIE_SIWI ?
        dynamic_cast<CSIWIInfectedAbility *>( player->GetCustomAbility() ) : NULL;
}
static bool ScriptSelectPower( HSCRIPT handle, const char *id )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    return ability && ability->GetOwner()->IsAlive() && ability->SelectPower( id );
}
static float ScriptPowerCooldown( HSCRIPT handle, const char *id )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    return ability ? ability->PowerCooldown( id ) : -1;
}
static bool ScriptActivatePower( HSCRIPT handle, const char *id, HSCRIPT target )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    CTerrorPlayer *victim = ToTerrorPlayer( ToEnt( target ) );
    return ability && (!target || victim) && ability->SelectPower( id ) && ability->TryActivate( victim );
}
static bool ScriptCancelPower( HSCRIPT handle )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    if ( !ability || !ability->IsActive() ) return false;
    ability->CancelPower();
    return true;
}
static const char *ScriptInfectedName( HSCRIPT handle )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    return ability ? ability->GetDefinitionName() : "";
}
static const char *ScriptInfectedPortrait( HSCRIPT handle )
{
    CSIWIInfectedAbility *ability = ScriptPower( handle );
    return ability ? ability->GetPortrait() : "";
}
CTerrorPlayer *SIWI_SpawnInfectedBot( const char *name, const Vector &pos, const QAngle &angles )
{
    if ( !SIWI_FindInfectedDefinition( name ) || !pos.IsValid() || !TheZombieManager || !TheTerrorNavMesh() )
        return NULL;
    TerrorNavArea *area = static_cast<TerrorNavArea *>( TheTerrorNavMesh()->GetNavArea( pos ) );
    if ( !area || TheZombieManager->IsZombieSpawnPosValid() ) return NULL;
    const ZombieClassType oldClass = g_ZombieClass;
    const bool oldRush = g_IsZombieSpawnMobRush;
    const bool valid = TheZombieManager->CanZombieSpawnHere( pos, area, ZOMBIE_SIWI, false, NULL );
    g_ZombieClass = oldClass;
    g_IsZombieSpawnMobRush = oldRush;
    if ( !valid ) return NULL;
    CTerrorPlayer *bot = SIWI_CreateInfectedBot( name );
    if ( !bot )
    {
        g_ZombieClass = oldClass;
        g_IsZombieSpawnMobRush = oldRush;
        return NULL;
    }
    bot->HandleCommand_JoinTeam( TEAM_ZOMBIE );
    if ( bot->GetTeamNumber() == TEAM_ZOMBIE )
    {
        bot->SetSIWIInfectedForSpawn( name );
        bot->State_Transition( STATE_ACTIVE );
        bot->SetAbsOrigin( pos );
        bot->SetAbsAngles( angles );
        g_ZombieClass = ZOMBIE_SIWI;
        g_IsZombieSpawnMobRush = false;
        TheZombieManager->SetZombieSpawnPos( pos );
        DispatchSpawn( bot );
        TheZombieManager->ClearZombieSpawnPos();
    }
    g_ZombieClass = oldClass;
    g_IsZombieSpawnMobRush = oldRush;
    if ( bot->GetTeamNumber() != TEAM_ZOMBIE || !bot->IsAlive() || bot->GetClass() != ZOMBIE_SIWI || !bot->GetCustomAbility() )
    {
        engine->ServerCommand( UTIL_VarArgs( "kickid %d\n", bot->GetUserID() ) );
        return NULL;
    }
    return bot;
}
static HSCRIPT ScriptSpawnInfected( const char *name, const Vector &pos )
{
    CTerrorPlayer *bot = SIWI_SpawnInfectedBot( name, pos, vec3_angle );
    return bot ? ToHScript( bot ) : NULL;
}
void SIWI_RegisterInfectedScriptFunctions()
{
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSelectPower, "__SIWI_SelectPower", "Choose a registered power while inactive." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptPowerCooldown, "__SIWI_PowerCooldown", "Remaining cooldown of a named infected power." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptActivatePower, "__SIWI_ActivatePower", "Activate a named power with an optional validated survivor target." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptCancelPower, "__SIWI_CancelPower", "Cancel an active infected power." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptInfectedName, "__SIWI_InfectedName", "Get the registered infected definition." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptInfectedPortrait, "__SIWI_InfectedPortrait", "Get the configured portrait material." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSelectInfected, "__SIWI_SelectInfected", "Select a registered class for the next normal Versus spawn." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSpawnInfected, "__SIWI_SpawnInfected", "Spawn a native special infected bot at a valid nav position." );
}
#else
class C_SIWIInfectedBot : public C_TerrorPlayer
{
public:
    DECLARE_CLASS( C_SIWIInfectedBot, C_TerrorPlayer );
    DECLARE_NETWORKCLASS();
};
IMPLEMENT_CLIENTCLASS_DT( C_SIWIInfectedBot, DT_SIWIInfectedBot, CSIWIInfectedBot )
END_RECV_TABLE()
#endif
