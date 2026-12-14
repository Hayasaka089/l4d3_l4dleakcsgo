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
#include "terrornav.h"
#include "nav_pathfind.h"
#include "zombiemanager.h"
#include "terrorgamerules.h"
#include "vscript_server.h"
#include "activitylist.h"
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
    m_captured = NULL;
    m_captureDamageTaken = m_nextCaptureDamage = 0;
    m_role = SIWI_ASSASSIN;
    Q_memset( m_powers, 0, sizeof( m_powers ) );
    Q_memset( m_ready, 0, sizeof( m_ready ) );
#endif
}

// Match the stock special-infected contract: primary attack activates the
// ability; secondary attack remains the melee/claw input.
int CSIWIInfectedAbility::GetButton() const { return IN_ATTACK; }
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
    if ( m_phase == 2 && gpGlobals->curtime < m_phaseEnd && power.captureMode != SIWI_CAPTURE_NONE && !UpdateCapture( power ) )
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
        if ( power.captureMode != SIWI_CAPTURE_NONE )
        {
            CTerrorPlayer *target = ToTerrorPlayer( m_target.Get() );
            if ( !ValidTarget( target ) || !owner->BeginSIWICapture( target, power.captureThirdPersonCamera, power.captureGlow ) )
            { Cancel(); return; }
            m_captured = target;
            m_captureDamageTaken = 0;
            m_nextCaptureDamage = gpGlobals->curtime + power.captureInterval;
            EmitPhase( "OnCaptureStart" );
        }
        EmitPhase( "OnAbility" );
    }
    else
    {
        EmitPhase( "OnAbilityEnd" );
        m_phase = 0;
        ReleaseCapture();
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
    float ReadFloatOption( KeyValues *section, KeyValues *legacy, const char *key, float value, float minValue, float maxValue )
    {
        return section && section->FindKey( key ) ? ReadFloat( section, key, value, minValue, maxValue ) :
            ReadFloat( legacy, key, value, minValue, maxValue );
    }
    bool ReadBoolOption( KeyValues *section, KeyValues *legacy, const char *key, bool value )
    {
        return section && section->FindKey( key ) ? section->GetBool( key, value ) : legacy->GetBool( key, value );
    }
    const char *ReadStringOption( KeyValues *section, KeyValues *legacy, const char *key, const char *value )
    {
        return section && section->FindKey( key ) ? section->GetString( key, value ) : legacy->GetString( key, value );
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
        power.captureMode = SIWI_CAPTURE_NONE;
        const char *capture = kv->GetString( "Capture", "none" );
        if ( !Q_stricmp( capture, "pin" ) ) power.captureMode = SIWI_CAPTURE_PIN;
        else if ( !Q_stricmp( capture, "pull" ) ) power.captureMode = SIWI_CAPTURE_PULL;
        else if ( !Q_stricmp( capture, "drag" ) ) power.captureMode = SIWI_CAPTURE_DRAG;
        else if ( Q_stricmp( capture, "none" ) ) return false;
        power.captureThirdPersonCamera = kv->GetBool( "CaptureCamera", true );
        power.captureGlow = 0;
        const char *glow = kv->GetString( "CaptureGlow", "" );
        if ( !Q_stricmp( glow, "red" ) )
            power.captureGlow = 0x1ff2020;
        else if ( !Q_stricmp( glow, "yellow" ) )
            power.captureGlow = 0x1ffd040;
        else if ( glow[0] && Q_stricmp( glow, "default" ) )
        {
            int red, green, blue;
            char trailing;
            if ( sscanf( glow, "%d %d %d %c", &red, &green, &blue, &trailing ) != 3 ||
                 red < 0 || red > 255 || green < 0 || green > 255 || blue < 0 || blue > 255 )
                return false;
            power.captureGlow = ( 1 << 24 ) | ( red << 16 ) | ( green << 8 ) | blue;
        }
        KeyValues *criteria = kv->FindKey( "TargetCriteria" );
        power.allowStanding = !criteria || criteria->GetBool( "Standing", true );
        power.allowIncapacitated = !criteria || criteria->GetBool( "Incapacitated", true );
        power.requireLineOfSight = !criteria || criteria->GetBool( "LineOfSight", true );
        power.targetMaxHealth = criteria ? clamp( criteria->GetInt( "MaxHealth", 0 ), 0, 10000 ) : 0;
        KeyValues *animations = kv->FindKey( "Animations" );
        power.captureDamage = ReadFloat( kv, "CaptureDamage", 3, 0, 100 );
        power.captureInterval = ReadFloat( kv, "CaptureInterval", 0.75f, 0.15f, 10 );
        power.captureSpeed = ReadFloat( kv, "CaptureSpeed", 110, 0, 250 );
        power.captureBreakDamage = ReadFloat( kv, "CaptureBreakDamage", 0, 0, 10000 );
        const char *windup = kv->GetString( "WindupActivity", "" );
        const char *active = kv->GetString( "ActiveActivity", "" );
        const char *captureActivity = kv->GetString( "CaptureActivity", "" );
        const char *victim = kv->GetString( "VictimActivity", "" );
        Q_strncpy( power.windupActivity, animations ? animations->GetString( "Windup", windup ) : windup, sizeof( power.windupActivity ) );
        Q_strncpy( power.activeActivity, animations ? animations->GetString( "Active", active ) : active, sizeof( power.activeActivity ) );
        Q_strncpy( power.captureActivity, animations ? animations->GetString( "Capture", captureActivity ) : captureActivity, sizeof( power.captureActivity ) );
        Q_strncpy( power.victimActivity, animations ? animations->GetString( "Victim", victim ) : victim, sizeof( power.victimActivity ) );
        if ( power.captureMode != SIWI_CAPTURE_NONE )
        {
            power.requiresTarget = power.lockMovement = true;
            power.duration = MAX( 0.25f, power.duration );
            // A pin is a contact attack; long-range captures must pull or drag.
            if ( power.captureMode == SIWI_CAPTURE_PIN ) power.range = MIN( 100.0f, power.range );
        }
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
    def.shoveable = kv->GetBool( "Shoveable", true );
    const char *role = kv->GetString( "Role", "assassin" );
    if ( !Q_stricmp( role, "support" ) ) def.role = SIWI_SUPPORT;
    else if ( !Q_stricmp( role, "boss" ) ) def.role = SIWI_BOSS;
    else if ( !Q_stricmp( role, "passive_assassin" ) ) def.role = SIWI_PASSIVE_ASSASSIN;
    else if ( Q_stricmp( role, "assassin" ) ) { kv->deleteThis(); return false; }
    KeyValues *ability = kv->FindKey( "Ability" );
    KeyValues *powers = kv->FindKey( "Abilities" );
    KeyValues *animations = kv->FindKey( "Animations" );
    if ( animations )
    {
        Q_strncpy( def.idleActivity, animations->GetString( "Idle", "" ), sizeof( def.idleActivity ) );
        Q_strncpy( def.walkActivity, animations->GetString( "Walk", "" ), sizeof( def.walkActivity ) );
        Q_strncpy( def.runActivity, animations->GetString( "Run", "" ), sizeof( def.runActivity ) );
        Q_strncpy( def.captureActivity, animations->GetString( "Capture", "" ), sizeof( def.captureActivity ) );
    }
    Q_strncpy( def.behaviorFile, kv->GetString( "BotBehavior", "" ), sizeof( def.behaviorFile ) );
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
    def.botThinkInterval = 0.25f;
    def.botMeleeRange = 65.0f;
    def.botKeepDistance = def.role == SIWI_SUPPORT ? 100.0f : 0.0f;
    def.botRepathInterval = 0.4f;
    def.botMode = def.role == SIWI_SUPPORT ? SIWI_BOT_SUPPORT : SIWI_BOT_AGGRESSIVE;
    def.botTargetMode = def.role == SIWI_SUPPORT ? SIWI_TARGET_REVIVER : SIWI_TARGET_CLOSEST;
    def.botIdleMode = SIWI_IDLE_STAY;
    def.botAcquireRange = 4096.0f;
    def.botLoseRange = 6144.0f;
    def.botTargetMemory = 3.0f;
    def.botRetargetInterval = 0.6f;
    def.botTargetSwitchThreshold = 0.15f;
    def.botAttackCooldown = 0.65f;
    def.botRetreatHealth = 0.0f;
    def.botRetreatDistance = 600.0f;
    def.botRetreatCooldown = 1.5f;
    def.botGuardRadius = 0.0f;
    def.botWanderRadius = 0.0f;
    def.botWanderInterval = 3.0f;
    def.botGoalTolerance = 48.0f;
    def.botAutoAbilities = def.botMelee = def.botAvoidCaptured = true;
    def.botRequireLOS = false;
    def.botIgnoreIncapacitated = false;
    def.botPreferIncapacitated = false;
    def.botPreferRevivers = def.role == SIWI_SUPPORT;
    def.botPreferIT = false;
    def.botChaseLostTarget = true;
    def.botUseAbilitiesWhileRetreating = false;
    def.botAttackIncapacitated = true;
    for ( int i = 0; i < def.powerCount; ++i ) def.botPowerPriority[i] = i;
    if ( def.behaviorFile[0] )
    {
        if ( !IsToken( def.behaviorFile ) ) return false;
        Q_snprintf( path, sizeof( path ), "scripts/siwi/behaviors/%s.txt", def.behaviorFile );
        KeyValues *behavior = new KeyValues( "BotBehavior" );
        if ( !behavior->LoadFromFile( filesystem, path, "GAME" ) )
        {
            Warning( "SIWI: cannot load behavior %s for %s\n", path, name );
            behavior->deleteThis();
            return false;
        }
        const char *mode = behavior->GetString( "Mode", def.role == SIWI_SUPPORT ? "support" : "aggressive" );
        if ( !Q_stricmp( mode, "aggressive" ) ) def.botMode = SIWI_BOT_AGGRESSIVE;
        else if ( !Q_stricmp( mode, "support" ) ) def.botMode = SIWI_BOT_SUPPORT;
        else if ( !Q_stricmp( mode, "ambush" ) ) def.botMode = SIWI_BOT_AMBUSH;
        else if ( !Q_stricmp( mode, "guard" ) ) def.botMode = SIWI_BOT_GUARD;
        else if ( !Q_stricmp( mode, "coward" ) ) def.botMode = SIWI_BOT_COWARD;
        else if ( !Q_stricmp( mode, "passive" ) ) def.botMode = SIWI_BOT_PASSIVE;
        else { Warning( "SIWI: invalid BotBehavior Mode '%s' for %s\n", mode, name ); valid = false; }

        // Personality presets supply useful defaults; individual sections override them.
        if ( def.botMode == SIWI_BOT_SUPPORT )
        {
            def.botTargetMode = SIWI_TARGET_REVIVER;
            def.botPreferRevivers = true;
            def.botKeepDistance = 180.0f;
        }
        else if ( def.botMode == SIWI_BOT_AMBUSH )
        {
            def.botRequireLOS = true;
            def.botChaseLostTarget = false;
            def.botKeepDistance = 220.0f;
        }
        else if ( def.botMode == SIWI_BOT_GUARD )
            def.botGuardRadius = 800.0f;
        else if ( def.botMode == SIWI_BOT_COWARD )
        {
            def.botTargetMode = SIWI_TARGET_WEAKEST;
            def.botRetreatHealth = 0.35f;
            def.botKeepDistance = 160.0f;
        }
        else if ( def.botMode == SIWI_BOT_PASSIVE )
        {
            def.botAutoAbilities = false;
            def.botMelee = false;
            def.botChaseLostTarget = false;
        }

        KeyValues *targeting = behavior->FindKey( "Targeting" );
        KeyValues *combat = behavior->FindKey( "Combat" );
        KeyValues *movement = behavior->FindKey( "Movement" );
        const char *targetMode = ReadStringOption( targeting, behavior, "TargetMode",
            def.botMode == SIWI_BOT_SUPPORT ? "reviver" : def.botMode == SIWI_BOT_COWARD ? "weakest" : "closest" );
        if ( !Q_stricmp( targetMode, "closest" ) ) def.botTargetMode = SIWI_TARGET_CLOSEST;
        else if ( !Q_stricmp( targetMode, "weakest" ) ) def.botTargetMode = SIWI_TARGET_WEAKEST;
        else if ( !Q_stricmp( targetMode, "isolated" ) ) def.botTargetMode = SIWI_TARGET_ISOLATED;
        else if ( !Q_stricmp( targetMode, "reviver" ) ) def.botTargetMode = SIWI_TARGET_REVIVER;
        else if ( !Q_stricmp( targetMode, "it" ) ) def.botTargetMode = SIWI_TARGET_IT;
        else if ( !Q_stricmp( targetMode, "incapacitated" ) ) def.botTargetMode = SIWI_TARGET_INCAPACITATED;
        else if ( !Q_stricmp( targetMode, "random" ) ) def.botTargetMode = SIWI_TARGET_RANDOM;
        else { Warning( "SIWI: invalid TargetMode '%s' for %s\n", targetMode, name ); valid = false; }

        const char *idleMode = ReadStringOption( movement, behavior, "IdleMode", "stay" );
        if ( !Q_stricmp( idleMode, "stay" ) ) def.botIdleMode = SIWI_IDLE_STAY;
        else if ( !Q_stricmp( idleMode, "wander" ) ) def.botIdleMode = SIWI_IDLE_WANDER;
        else if ( !Q_stricmp( idleMode, "script" ) ) def.botIdleMode = SIWI_IDLE_SCRIPT;
        else { Warning( "SIWI: invalid IdleMode '%s' for %s\n", idleMode, name ); valid = false; }

        def.botThinkInterval = ReadFloat( behavior, "ThinkInterval", 0.25f, 0.1f, 5 );
        def.botMeleeRange = ReadFloatOption( combat, behavior, "MeleeRange", 65, 32, 512 );
        def.botKeepDistance = ReadFloatOption( combat, behavior, "KeepDistance", def.botKeepDistance, 0, 2000 );
        def.botRepathInterval = ReadFloatOption( movement, behavior, "RepathInterval", 0.4f, 0.15f, 3 );
        def.botAutoAbilities = ReadBoolOption( combat, behavior, "UseAbilities", def.botAutoAbilities );
        def.botMelee = ReadBoolOption( combat, behavior, "UseMelee", def.botMelee );
        def.botAvoidCaptured = ReadBoolOption( targeting, behavior, "AvoidCaptured", true );
        def.botRequireLOS = ReadBoolOption( targeting, behavior, "RequireLineOfSight", def.botRequireLOS );
        def.botIgnoreIncapacitated = ReadBoolOption( targeting, behavior, "IgnoreIncapacitated", false );
        def.botPreferIncapacitated = ReadBoolOption( targeting, behavior, "PreferIncapacitated", false );
        def.botPreferRevivers = ReadBoolOption( targeting, behavior, "PreferRevivers", def.botPreferRevivers );
        def.botPreferIT = ReadBoolOption( targeting, behavior, "PreferIT", false );
        def.botChaseLostTarget = ReadBoolOption( targeting, behavior, "ChaseLostTarget", def.botChaseLostTarget );
        def.botAcquireRange = ReadFloatOption( targeting, behavior, "AcquireRange", 4096, 64, 16384 );
        def.botLoseRange = ReadFloatOption( targeting, behavior, "LoseRange", 6144, 64, 24576 );
        def.botTargetMemory = ReadFloatOption( targeting, behavior, "MemoryTime", 3, 0, 30 );
        def.botRetargetInterval = ReadFloatOption( targeting, behavior, "RetargetInterval", 0.6f, 0.1f, 5 );
        def.botTargetSwitchThreshold = ReadFloatOption( targeting, behavior, "SwitchThreshold", 0.15f, 0, 1 );
        def.botAttackCooldown = ReadFloatOption( combat, behavior, "AttackCooldown", 0.65f, 0.1f, 5 );
        def.botAttackIncapacitated = ReadBoolOption( combat, behavior, "AttackIncapacitated", true );
        def.botRetreatHealth = ReadFloatOption( combat, behavior, "RetreatHealthFraction", def.botRetreatHealth, 0, 0.95f );
        def.botRetreatDistance = ReadFloatOption( combat, behavior, "RetreatDistance", 600, 128, 4096 );
        def.botRetreatCooldown = ReadFloatOption( combat, behavior, "RetreatCooldown", 1.5f, 0.25f, 15 );
        def.botUseAbilitiesWhileRetreating = ReadBoolOption( combat, behavior, "UseAbilitiesWhileRetreating", false );
        def.botGuardRadius = ReadFloatOption( movement, behavior, "GuardRadius", def.botGuardRadius, 0, 8192 );
        def.botWanderRadius = ReadFloatOption( movement, behavior, "WanderRadius", def.botIdleMode == SIWI_IDLE_WANDER ? 600 : 0, 0, 4096 );
        def.botWanderInterval = ReadFloatOption( movement, behavior, "WanderInterval", 3, 0.5f, 30 );
        def.botGoalTolerance = ReadFloatOption( movement, behavior, "GoalTolerance", 48, 16, 256 );

        KeyValues *priority = behavior->FindKey( "PowerPriority" );
        if ( priority )
        {
            bool used[SIWI_MAX_INFECTED_ABILITIES] = {};
            int slot = 0;
            for ( KeyValues *entry = priority->GetFirstValue(); entry; entry = entry->GetNextValue() )
                for ( int i = 0; i < def.powerCount; ++i )
                    if ( !used[i] && !Q_stricmp( entry->GetString(), def.powers[i].id ) )
                    { used[i] = true; def.botPowerPriority[slot++] = i; break; }
            for ( int i = 0; i < def.powerCount; ++i )
                if ( !used[i] ) def.botPowerPriority[slot++] = i;
        }
        behavior->deleteThis();
    }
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
    m_role = def.role;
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
bool CSIWIInfectedAbility::PrepareAutoActivate( CTerrorPlayer *target )
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !target || IsActive() ) return false;
    const int previous = m_selected;
    m_ready[previous] = MAX( m_ready[previous], gpGlobals->curtime + GetActivationTimeRemaining() );
    // Pick a ready, valid power but let CBaseAbility::OnButtonPressed drive the
    // actual activation through this ability's GetButton() contract.
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( m_definition );
    if ( def && !def->botAutoAbilities ) return false;
    for ( int slot = 0; slot < m_powerCount; ++slot )
    {
        const int i = def ? def->botPowerPriority[slot] : slot;
        const SIWIInfectedPower &power = m_powers[i];
        if ( !power.autoUse || m_ready[i] > gpGlobals->curtime ) continue;
        m_selected = i;
        const bool valid = ValidTarget( target );
        m_selected = previous;
        if ( !valid ) continue;
        if ( i != previous ) ApplyPower( i );
        if ( !IsAbilityReadyToFire() )
        {
            if ( i != previous ) ApplyPower( previous );
            continue;
        }
        m_target = target;
        return true;
    }
    if ( m_selected != previous ) ApplyPower( previous );
    return false;
}
float CSIWIInfectedAbility::GetAutoUseRange() const
{
    float range = 65.0f;
    for ( int i = 0; i < m_powerCount; ++i )
        if ( m_powers[i].autoUse ) range = MAX( range, m_powers[i].range );
    return range;
}

Activity CSIWIInfectedAbility::GetPhaseActivity( bool victim ) const
{
    if ( !IsActive() || !m_powerCount || ( victim && !m_captured.Get() ) ) return ACT_INVALID;
    const SIWIInfectedPower &power = m_powers[m_selected];
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( m_definition );
    const char *name = victim ? power.victimActivity : ( m_phase == 1 ? power.windupActivity : power.activeActivity );
    if ( !victim && m_captured.Get() )
    {
        if ( power.captureActivity[0] )
            name = power.captureActivity;
        else if ( !name[0] && def )
            name = def->captureActivity;
    }
    CTerrorPlayer *actor = victim ? ToTerrorPlayer( m_captured.Get() ) : GetOwner();
    if ( !actor ) return ACT_INVALID;
    if ( !name[0] ) return victim ? ACT_CROUCHIDLE : ACT_INVALID;
    const int activity = ActivityList_IndexForName( name );
    return activity >= 0 && actor->SelectWeightedSequence( (Activity)activity ) >= 0 ? (Activity)activity : ( victim ? ACT_CROUCHIDLE : ACT_INVALID );
}
Activity CSIWIInfectedAbility::GetMovementActivity() const
{
    const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( m_definition );
    CTerrorPlayer *owner = GetOwner();
    if ( !def || !owner || owner->IsGhost() || !owner->GetGroundEntity() || owner->IsDucked() || owner->IsStaggering() ) return ACT_INVALID;
    const float speed = owner->GetAbsVelocity().Length2D();
    const char *name = speed < 15 ? def->idleActivity : speed < 90 ? def->walkActivity : def->runActivity;
    const int activity = name[0] ? ActivityList_IndexForName( name ) : -1;
    return activity >= 0 && owner->SelectWeightedSequence( (Activity)activity ) >= 0 ? (Activity)activity : ACT_INVALID;
}

// Swept player hulls prevent captures from dragging survivors through walls.
// Reject steps off ledges and never move either participant vertically by force.
static bool SIWI_CaptureStepClear( CTerrorPlayer *player, CTerrorPlayer *other, const Vector &step )
{
    if ( !player || player->GetMoveType() != MOVETYPE_WALK ) return false;
    CTraceFilterSkipTwoEntities filter( player, other, COLLISION_GROUP_PLAYER_MOVEMENT );
    trace_t tr;
    const Vector start = player->GetAbsOrigin(), end = start + step;
    const Vector mins = player->WorldAlignMins(), maxs = player->WorldAlignMaxs();
    UTIL_TraceHull( start, end, mins, maxs, MASK_PLAYERSOLID, &filter, &tr );
    if ( tr.startsolid || tr.allsolid || tr.fraction < 1.0f ) return false;
    UTIL_TraceHull( end, end - Vector( 0, 0, 18 ), mins, maxs, MASK_PLAYERSOLID, &filter, &tr );
    return !tr.startsolid && !tr.allsolid && tr.fraction < 1.0f && tr.plane.normal.z >= 0.7f;
}

bool CSIWIInfectedAbility::UpdateCapture( const SIWIInfectedPower &power )
{
    CTerrorPlayer *owner = GetOwner(), *victim = ToTerrorPlayer( m_captured.Get() );
    if ( !owner || !victim || !victim->IsAlive() || !victim->IsOnASurvivorTeam() ||
         victim->IsHangingFromLedge() || owner->GetSIWICaptureVictim() != victim || victim->GetSIWICaptureAttacker() != owner ||
         owner->GetMoveType() != MOVETYPE_WALK || victim->GetMoveType() != MOVETYPE_WALK ||
         !owner->GetGroundEntity() || !victim->GetGroundEntity() ) return false;
    if ( owner->GetAbsOrigin().DistToSqr( victim->GetAbsOrigin() ) > Square( power.range + 64.0f ) ) return false;
    trace_t tr;
    UTIL_TraceLine( owner->EyePosition(), victim->WorldSpaceCenter(), MASK_SHOT, owner, COLLISION_GROUP_NONE, &tr );
    if ( tr.fraction < 1.0f && tr.m_pEnt != victim ) return false;
    owner->SetAbsVelocity( vec3_origin );
    victim->SetAbsVelocity( vec3_origin );
    if ( power.captureMode != SIWI_CAPTURE_PIN )
    {
        Vector direction = owner->GetAbsOrigin() - victim->GetAbsOrigin();
        direction.z = 0;
        const float distance = direction.NormalizeInPlace();
        const float step = power.captureSpeed * clamp( gpGlobals->frametime, 0.0f, 0.05f );
        if ( distance > 64.0f )
        {
            const Vector delta = direction * MIN( step, distance - 64.0f );
            if ( SIWI_CaptureStepClear( victim, owner, delta ) )
            {
                const Vector pos = victim->GetAbsOrigin() + delta;
                victim->Teleport( &pos, NULL, &vec3_origin );
            }
        }
        else if ( power.captureMode == SIWI_CAPTURE_DRAG )
        {
            // The infected steers the pair with its view direction, backing away
            // from the target. Check BOTH hulls before translating either player.
            owner->EyeVectors( &direction );
            direction.z = 0;
            direction.NormalizeInPlace();
            const Vector delta = direction * -step;
            if ( SIWI_CaptureStepClear( owner, victim, delta ) && SIWI_CaptureStepClear( victim, owner, delta ) )
            {
                const Vector ownerPos = owner->GetAbsOrigin() + delta, victimPos = victim->GetAbsOrigin() + delta;
                owner->Teleport( &ownerPos, NULL, &vec3_origin );
                victim->Teleport( &victimPos, NULL, &vec3_origin );
            }
        }
    }
    if ( gpGlobals->curtime >= m_nextCaptureDamage )
    {
        m_nextCaptureDamage = gpGlobals->curtime + power.captureInterval;
        EmitPhase( "OnCaptureTick" );
        if ( power.captureDamage > 0 )
        {
            CTakeDamageInfo damage( owner, owner, power.captureDamage, DMG_CLUB );
            victim->TakeDamage( damage );
        }
        if ( !IsActive() || !m_captured.Get() || !victim->IsAlive() ) return false;
    }
    return true;
}

void CSIWIInfectedAbility::ReleaseCapture()
{
    CTerrorPlayer *owner = GetOwner(), *victim = ToTerrorPlayer( m_captured.Get() );
    if ( owner && victim )
        EmitPhase( "OnCaptureEnd" );
    m_captured = NULL;
    if ( owner && owner->GetSIWICaptureVictim() && owner->GetSIWICaptureVictim() == victim )
        owner->EndSIWICapture();
}
bool CSIWIInfectedAbility::ValidTarget( CTerrorPlayer *target ) const
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !target || !target->IsAlive() || !IsASurvivorTeam( target->GetTeamNumber() ) )
        return false;
    if ( m_powerCount && m_powers[m_selected].captureMode != SIWI_CAPTURE_NONE &&
         ( target->IsDominatedBySpecialInfected() || target->IsHangingFromLedge() || target->IsInvulnerable() ) ) return false;
    if ( !m_powerCount )
        return false;
    const SIWIInfectedPower &power = m_powers[m_selected];
    if ( target->IsIncapacitated() ? !power.allowIncapacitated : !power.allowStanding )
        return false;
    if ( power.targetMaxHealth && target->GetHealth() > power.targetMaxHealth )
        return false;
    if ( owner->EyePosition().DistToSqr( target->WorldSpaceCenter() ) > Square( power.range ) )
        return false;
    if ( !power.requireLineOfSight && power.captureMode == SIWI_CAPTURE_NONE )
        return true;
    trace_t tr;
    UTIL_TraceLine( owner->EyePosition(), target->WorldSpaceCenter(), MASK_SHOT, owner, COLLISION_GROUP_NONE, &tr );
    return tr.m_pEnt == target || tr.fraction == 1.0f;
}
CTerrorPlayer *CSIWIInfectedAbility::FindTarget() const
{
    CTerrorPlayer *owner = GetOwner();
    if ( !owner || !m_powerCount ) return NULL;
    // NextBot selected the target tactically and is aiming at it. Reuse that
    // handle rather than relying on a player-style center-screen trace.
    if ( owner->IsBot() )
    {
        CTerrorPlayer *botTarget = ToTerrorPlayer( m_target.Get() );
        return ValidTarget( botTarget ) ? botTarget : NULL;
    }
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
    if ( !IsActive() ) { ReleaseCapture(); return; }
    EmitPhase( "OnAbilityCancel" );
    if ( m_phase == 1 )
    {
        m_ready[m_selected] = gpGlobals->curtime + 0.25f;
        StartActivationTimer( 0.25f );
    }
    m_phase = 0;
    ReleaseCapture();
    m_target = NULL;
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
    if ( !IsActive() || info.GetDamage() <= 0 ) return;
    const SIWIInfectedPower &power = m_powers[m_selected];
    if ( power.cancelOnDamage ) { Cancel(); return; }
    if ( m_captured.Get() && power.captureBreakDamage > 0 )
    {
        m_captureDamageTaken += info.GetDamage();
        if ( m_captureDamageTaken >= power.captureBreakDamage ) Cancel();
    }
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
    const Vector &GetSpawnPosition() const { return m_spawnPosition; }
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
    Vector m_spawnPosition;
    CHandle<CTerrorPlayer> m_target;
    bool m_hasGoal, m_autoTarget;
};
extern ConVar ZombieAllowAIToUseAbilities;
class CSIWIInfectedAction : public Action<CSIWIInfectedBot>
{
public:
    CSIWIInfectedAction() : m_path( ChasePath::LEAD_SUBJECT ), m_retreating( false ),
        m_hasLastKnownPosition( false ), m_lastKnownPosition( vec3_origin ),
        m_retreatGoal( vec3_origin ), m_wanderGoal( vec3_origin ) {}
    const char *GetName() const OVERRIDE { return "SIWIInfected"; }
    ActionResult<CSIWIInfectedBot> Update( CSIWIInfectedBot *me, float interval ) OVERRIDE
    {
        if ( !me->IsAlive() || me->IsGhost() || me->IsIncapacitated() ) return Continue();
        const SIWIInfectedDefinition *def = SIWI_FindInfectedDefinition( me->GetSIWIInfectedName() );
        if ( !def ) return Continue();
        if ( m_think.IsElapsed() )
        {
            me->Queue( "OnThink" );
            m_think.Start( def->botThinkInterval );
        }
        if ( me->HasGoal() )
        {
            const Vector goal = me->GetGoal();
            if ( me->GetAbsOrigin().DistToSqr( goal ) <= Square( def->botGoalTolerance ) )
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
                m_repath.Start( def->botRepathInterval );
            }
            if ( me->HasGoal() && m_movePath.IsValid() )
            { me->GetLocomotionInterface()->Run(); m_movePath.Update( me ); }
            return Continue();
        }

        // Guard mode keeps its anchor instead of following a survivor across
        // the whole navigation mesh.
        if ( def->botMode == SIWI_BOT_GUARD && def->botGuardRadius > 0.0f &&
             me->GetAbsOrigin().DistToSqr( me->GetSpawnPosition() ) > Square( def->botGuardRadius ) )
        {
            if ( m_repath.IsElapsed() )
            {
                InfectedPathCost cost( me );
                if ( !m_movePath.Compute( me, me->GetSpawnPosition(), cost ) )
                    me->Queue( "OnGuardReturnFailed" );
                m_repath.Start( def->botRepathInterval );
            }
            if ( m_movePath.IsValid() )
            {
                me->GetLocomotionInterface()->Run();
                m_movePath.Update( me );
            }
            me->Queue( "OnGuardReturn" );
            return Continue();
        }

        m_movePath.Invalidate();

        CTerrorPlayer *forcedTarget = me->GetForcedTarget();
        if ( forcedTarget && !IsValidTarget( me, forcedTarget, def ) )
        {
            me->SetTarget( NULL );
            forcedTarget = NULL;
        }
        if ( forcedTarget )
        {
            if ( m_target.Get() != forcedTarget ) SetTarget( me, forcedTarget );
        }
        else if ( !me->AutoTarget() || def->botMode == SIWI_BOT_PASSIVE )
        {
            if ( m_target.Get() ) SetTarget( me, NULL );
        }
        else if ( m_retarget.IsElapsed() || ( m_target.Get() && !IsValidTarget( me, m_target.Get(), def ) ) )
        {
            CTerrorPlayer *selected = SelectTarget( me, def );
            if ( selected != m_target.Get() ) SetTarget( me, selected );
            m_retarget.Start( def->botRetargetInterval );
        }

        CTerrorPlayer *target = m_target.Get();
        if ( !IsValidTarget( me, target, def ) )
        {
            if ( target ) SetTarget( me, NULL );
            m_path.Invalidate();
            m_memoryPath.Invalidate();
            if ( def->botIdleMode == SIWI_IDLE_WANDER && def->botWanderRadius > 0.0f )
                UpdateWander( me, def );
            else if ( def->botIdleMode == SIWI_IDLE_SCRIPT && m_idleEvent.IsElapsed() )
            {
                me->Queue( "OnIdle" );
                m_idleEvent.Start( def->botThinkInterval );
            }
            else if ( m_idleEvent.IsElapsed() )
            {
                me->Queue( "OnNoTarget" );
                m_idleEvent.Start( def->botThinkInterval );
            }
            return Continue();
        }

        const bool targetVisible = me->GetVisionInterface()->IsAbleToSee( target, IVision::DISREGARD_FOV );
        if ( targetVisible )
        {
            m_lastKnownPosition = target->GetAbsOrigin();
            m_hasLastKnownPosition = true;
            m_lostTarget.Invalidate();
            m_memoryPath.Invalidate();
        }
        else
        {
            if ( !m_lostTarget.HasStarted() ) m_lostTarget.Start( def->botTargetMemory );
            if ( !def->botChaseLostTarget || def->botTargetMemory <= 0.0f || m_lostTarget.IsElapsed() )
            {
                SetTarget( me, NULL );
                m_path.Invalidate();
                m_memoryPath.Invalidate();
                return Continue();
            }
        }

        if ( targetVisible )
            me->GetBodyInterface()->AimHeadTowards( target, IBody::IMPORTANT, 0.5f );
        else if ( m_hasLastKnownPosition )
            me->GetBodyInterface()->AimHeadTowards( m_lastKnownPosition, IBody::IMPORTANT, 0.5f );

        CSIWIInfectedAbility *ability = dynamic_cast<CSIWIInfectedAbility *>( me->GetCustomAbility() );
        if ( ability && ability->IsActive() )
        {
            if ( ability->ShouldHoldActivationButton() )
                me->PressFireButton( 0.1f );
            return Continue();
        }

        if ( !targetVisible )
        {
            m_path.Invalidate();
            if ( m_repath.IsElapsed() && m_hasLastKnownPosition )
            {
                InfectedPathCost cost( me );
                m_memoryPath.Compute( me, m_lastKnownPosition, cost );
                m_repath.Start( def->botRepathInterval );
            }
            if ( m_memoryPath.IsValid() )
            {
                me->GetLocomotionInterface()->Run();
                m_memoryPath.Update( me );
            }
            return Continue();
        }

        if ( UpdateRetreat( me, target, def ) )
        {
            if ( def->botUseAbilitiesWhileRetreating && ZombieAllowAIToUseAbilities.GetBool() &&
                 ability && ability->PrepareAutoActivate( target ) )
                me->PressFireButton( 0.1f );
            return Continue();
        }

        if ( ZombieAllowAIToUseAbilities.GetBool() && def->botAutoAbilities && ability &&
             ability->PrepareAutoActivate( target ) )
        {
            // IN_ATTACK is the ability button (GetButton); IN_ATTACK2 is
            // reserved for the infected claw/melee attack below.
            me->PressFireButton( 0.1f );
            return Continue();
        }

        // Support/ambush personalities can hold their preferred distance.
        if ( def && def->botKeepDistance > 0 &&
             !me->IsRangeLessThan( target, def->botMeleeRange ) &&
             me->IsRangeLessThan( target, def->botKeepDistance ) )
        {
            m_path.Invalidate();
            return Continue();
        }

        if ( me->IsRangeLessThan( target, def->botMeleeRange ) )
        {
            m_path.Invalidate();
            if ( def->botMelee && ( def->botAttackIncapacitated || !target->IsIncapacitated() ) &&
                 m_meleeCooldown.IsElapsed() )
            {
                me->PressMeleeButton( 0.1f );
                me->Queue( "OnMelee", target );
                m_meleeCooldown.Start( def->botAttackCooldown );
            }
        }
        else
        {
            InfectedPathCost cost( me );
            m_path.Update( me, target, cost );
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
    bool IsValidTarget( CSIWIInfectedBot *me, CTerrorPlayer *target, const SIWIInfectedDefinition *def ) const
    {
        if ( !me || !target || !target->IsAlive() || !target->IsOnASurvivorTeam() )
            return false;
        if ( def->botAvoidCaptured && target->IsDominatedBySpecialInfected() )
            return false;
        if ( def->botIgnoreIncapacitated && ( target->IsIncapacitated() || target->IsHangingFromLedge() ) )
            return false;
        if ( def->botLoseRange > 0.0f &&
             me->GetAbsOrigin().DistToSqr( target->GetAbsOrigin() ) > Square( def->botLoseRange ) )
            return false;
        if ( def->botMode == SIWI_BOT_GUARD && def->botGuardRadius > 0.0f &&
             target->GetAbsOrigin().DistToSqr( me->GetSpawnPosition() ) > Square( def->botGuardRadius ) )
            return false;
        return true;
    }

    float ScoreTarget( CSIWIInfectedBot *me, CTerrorPlayer *candidate,
                       const SIWIInfectedDefinition *def ) const
    {
        const float distance = me->GetAbsOrigin().DistTo( candidate->GetAbsOrigin() );
        const float normalizedDistance = distance / MAX( def->botAcquireRange, 1.0f );
        const bool helpless = candidate->IsIncapacitated() || candidate->IsHangingFromLedge();
        float score = normalizedDistance;
        switch ( def->botTargetMode )
        {
        case SIWI_TARGET_WEAKEST:
            score = clamp( (float)candidate->GetHealth() / (float)MAX( candidate->GetMaxHealth(), 1 ),
                           0.0f, 1.5f ) + normalizedDistance * 0.15f;
            break;
        case SIWI_TARGET_ISOLATED:
        {
            int nearbyAllies = 0;
            for ( int i = 1; i <= gpGlobals->maxClients; ++i )
            {
                CTerrorPlayer *ally = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
                if ( ally && ally != candidate && ally->IsAlive() && ally->IsOnASurvivorTeam() &&
                     ally->GetAbsOrigin().DistToSqr( candidate->GetAbsOrigin() ) < Square( 400.0f ) )
                    ++nearbyAllies;
            }
            score = nearbyAllies * 1.5f + normalizedDistance * 0.2f;
            break;
        }
        case SIWI_TARGET_REVIVER:
            score = ( candidate->IsRevivingSomeone() || candidate->IsRevivingSelf() ? -1.0f : 0.35f ) +
                    normalizedDistance * 0.2f;
            break;
        case SIWI_TARGET_IT:
            score = ( candidate->IsIT() ? -1.0f : 0.35f ) + normalizedDistance * 0.2f;
            break;
        case SIWI_TARGET_INCAPACITATED:
            score = ( helpless ? -1.0f : 0.35f ) + normalizedDistance * 0.2f;
            break;
        case SIWI_TARGET_RANDOM:
            score = RandomFloat( 0.0f, 1.0f ) + normalizedDistance * 0.1f;
            break;
        default:
            break;
        }
        if ( def->botPreferRevivers && ( candidate->IsRevivingSomeone() || candidate->IsRevivingSelf() ) ) score -= 0.4f;
        if ( def->botPreferIT && candidate->IsIT() ) score -= 0.4f;
        if ( def->botPreferIncapacitated && helpless ) score -= 0.4f;
        return score;
    }

    CTerrorPlayer *SelectTarget( CSIWIInfectedBot *me, const SIWIInfectedDefinition *def ) const
    {
        if ( def->botTargetMode == SIWI_TARGET_CLOSEST )
        {
            int flags = CHOOSE_VICTIM_DEFAULT;
            if ( def->botIgnoreIncapacitated ) flags |= CHOOSE_VICTIM_IGNORE_INCAP;
            if ( def->botPreferIncapacitated ) flags |= CHOOSE_VICTIM_PREFER_HELPLESS;
            if ( def->botRequireLOS ) flags |= CHOOSE_VICTIM_MUST_SEE_VICTIM;
            CTerrorPlayer *chosen = me->ChooseVictim( m_target.Get(), flags );
            if ( IsValidTarget( me, chosen, def ) &&
                 me->GetAbsOrigin().DistToSqr( chosen->GetAbsOrigin() ) <= Square( def->botAcquireRange ) &&
                 ( !def->botRequireLOS || me->GetVisionInterface()->IsAbleToSee( chosen, IVision::DISREGARD_FOV ) ) )
                return chosen;
        }

        CTerrorPlayer *best = NULL;
        CTerrorPlayer *current = m_target.Get();
        float bestScore = FLT_MAX, currentScore = FLT_MAX;
        for ( int i = 1; i <= gpGlobals->maxClients; ++i )
        {
            CTerrorPlayer *candidate = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
            if ( !IsValidTarget( me, candidate, def ) ||
                 me->GetAbsOrigin().DistToSqr( candidate->GetAbsOrigin() ) > Square( def->botAcquireRange ) )
                continue;
            if ( def->botRequireLOS && !me->GetVisionInterface()->IsAbleToSee( candidate, IVision::DISREGARD_FOV ) )
                continue;
            const float score = ScoreTarget( me, candidate, def );
            if ( candidate == current ) currentScore = score;
            if ( score < bestScore ) { bestScore = score; best = candidate; }
        }
        if ( current && currentScore < FLT_MAX && best && best != current &&
             currentScore <= bestScore + def->botTargetSwitchThreshold )
            return current;
        return best;
    }

    void SetTarget( CSIWIInfectedBot *me, CTerrorPlayer *target )
    {
        CTerrorPlayer *old = m_target.Get();
        if ( old == target ) return;
        if ( old ) me->Queue( "OnTargetLost", old );
        m_target = target;
        m_path.Invalidate();
        m_memoryPath.Invalidate();
        m_lostTarget.Invalidate();
        m_hasLastKnownPosition = false;
        if ( target )
        {
            m_lastKnownPosition = target->GetAbsOrigin();
            m_hasLastKnownPosition = true;
            me->Queue( "OnTargetAcquired", target );
        }
    }

    bool UpdateRetreat( CSIWIInfectedBot *me, CTerrorPlayer *target,
                        const SIWIInfectedDefinition *def )
    {
        if ( def->botRetreatHealth <= 0.0f || !target )
            return false;
        const float healthFraction = (float)me->GetHealth() / (float)MAX( me->GetMaxHealth(), 1 );
        if ( healthFraction > def->botRetreatHealth )
        {
            if ( m_retreating )
            {
                m_retreating = false;
                m_retreatPath.Invalidate();
                m_retreatCooldown.Start( def->botRetreatCooldown );
                me->Queue( "OnRetreatEnd" );
            }
            return false;
        }
        if ( m_retreatCooldown.HasStarted() && !m_retreatCooldown.IsElapsed() )
            return true;
        if ( !m_retreating || m_retreatRepath.IsElapsed() )
        {
            Vector away = me->GetAbsOrigin() - target->GetAbsOrigin();
            away.z = 0.0f;
            if ( VectorNormalize( away ) < 0.001f )
            {
                me->EyeVectors( &away );
                away.z = 0.0f;
                VectorNormalize( away );
                away *= -1.0f;
            }
            m_retreatGoal = me->GetAbsOrigin() + away * def->botRetreatDistance;
            InfectedPathCost cost( me );
            if ( m_retreatPath.Compute( me, m_retreatGoal, cost ) )
            {
                if ( !m_retreating ) me->Queue( "OnRetreatStart", target );
                m_retreating = true;
                m_retreatRepath.Start( def->botRepathInterval );
            }
            else
            {
                m_retreating = false;
                m_retreatCooldown.Start( def->botRetreatCooldown );
                me->Queue( "OnRetreatFailed", target );
                return false;
            }
        }
        if ( m_retreating )
        {
            m_retreatPath.Update( me );
            if ( me->GetAbsOrigin().DistToSqr( m_retreatGoal ) <= Square( def->botGoalTolerance ) )
            {
                m_retreating = false;
                m_retreatPath.Invalidate();
                m_retreatCooldown.Start( def->botRetreatCooldown );
                me->Queue( "OnRetreatEnd" );
            }
            return true;
        }
        return false;
    }

    void UpdateWander( CSIWIInfectedBot *me, const SIWIInfectedDefinition *def )
    {
        if ( m_idlePath.IsValid() )
        {
            m_idlePath.Update( me );
            if ( me->GetAbsOrigin().DistToSqr( m_wanderGoal ) <= Square( def->botGoalTolerance ) )
            {
                m_idlePath.Invalidate();
                m_wanderTimer.Start( def->botWanderInterval );
            }
            return;
        }
        if ( m_wanderTimer.HasStarted() && !m_wanderTimer.IsElapsed() )
            return;
        CNavArea *startArea = me->GetLastKnownArea();
        if ( !startArea )
        {
            m_wanderTimer.Start( def->botWanderInterval );
            return;
        }
        NavAreaCollector collector( true );
        SearchSurroundingAreas( startArea, me->GetAbsOrigin(), collector, def->botWanderRadius );
        if ( collector.m_area.Count() <= 1 )
        {
            m_wanderTimer.Start( def->botWanderInterval );
            return;
        }
        const int first = RandomInt( 0, collector.m_area.Count() - 1 );
        for ( int n = 0; n < collector.m_area.Count(); ++n )
        {
            CNavArea *area = collector.m_area[( first + n ) % collector.m_area.Count()];
            if ( !area || area == startArea || area->IsBlocked( TEAM_ZOMBIE ) || area->IsDamaging() ||
                 area->HasAvoidanceObstacle() || area->GetSizeX() < 36.0f || area->GetSizeY() < 36.0f ||
                 fabs( area->GetCenter().z - me->GetAbsOrigin().z ) > 120.0f )
                continue;
            InfectedPathCost cost( me );
            if ( m_idlePath.Compute( me, area->GetCenter(), cost ) )
            {
                m_wanderGoal = area->GetCenter();
                me->Queue( "OnWander" );
                m_idlePath.Update( me );
                m_wanderTimer.Start( def->botWanderInterval );
                return;
            }
        }
        m_wanderTimer.Start( def->botWanderInterval );
    }

    CHandle<CTerrorPlayer> m_target;
    ChasePath m_path;
    PathFollower m_movePath, m_memoryPath, m_retreatPath, m_idlePath;
    CountdownTimer m_think, m_repath, m_retarget, m_lostTarget, m_meleeCooldown;
    CountdownTimer m_retreatRepath, m_retreatCooldown, m_wanderTimer, m_idleEvent;
    bool m_retreating, m_hasLastKnownPosition;
    Vector m_lastKnownPosition, m_retreatGoal, m_wanderGoal;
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
    m_spawnPosition = GetAbsOrigin();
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
