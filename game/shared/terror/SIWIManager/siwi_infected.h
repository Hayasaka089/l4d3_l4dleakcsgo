#ifndef SIWI_INFECTED_H
#define SIWI_INFECTED_H
#ifdef _WIN32
#pragma once
#endif

#include "abilities/baseability.h"
#include "weapon_parse.h"

#ifdef CLIENT_DLL
#define CSIWIInfectedAbility C_SIWIInfectedAbility
#endif

// Native player ability. This is not an NPC ability or an alias of a retail class.
enum { SIWI_MAX_INFECTED_ABILITIES = 32 };
enum SIWIInfectedRole { SIWI_ASSASSIN, SIWI_SUPPORT, SIWI_BOSS, SIWI_PASSIVE_ASSASSIN };
enum SIWICaptureMode { SIWI_CAPTURE_NONE, SIWI_CAPTURE_PIN, SIWI_CAPTURE_PULL, SIWI_CAPTURE_DRAG };
enum SIWIBotMode { SIWI_BOT_AGGRESSIVE, SIWI_BOT_SUPPORT, SIWI_BOT_AMBUSH, SIWI_BOT_GUARD, SIWI_BOT_COWARD, SIWI_BOT_PASSIVE };
enum SIWIBotTargetMode { SIWI_TARGET_CLOSEST, SIWI_TARGET_WEAKEST, SIWI_TARGET_ISOLATED, SIWI_TARGET_REVIVER, SIWI_TARGET_IT, SIWI_TARGET_INCAPACITATED, SIWI_TARGET_RANDOM };
enum SIWIBotIdleMode { SIWI_IDLE_STAY, SIWI_IDLE_WANDER, SIWI_IDLE_SCRIPT };
struct SIWIInfectedPower
{
    char id[32], name[64], icon[MAX_PATH], fill[MAX_PATH];
    float range, cooldown, windup, duration, tickInterval, activeSpeed, friction;
    bool requiresTarget, lockMovement, cancelOnDamage, cancelOnRelease, autoUse;
    SIWICaptureMode captureMode;
    bool captureThirdPersonCamera;
    int captureGlow, targetMaxHealth;
    bool allowStanding, allowIncapacitated, requireLineOfSight;
    char captureActivity[64];
    float captureDamage, captureInterval, captureSpeed, captureBreakDamage;
    char windupActivity[64], activeActivity[64], victimActivity[64];
};
struct SIWIInfectedDefinition
{
    char classname[64];
    char displayName[128];
    char model[MAX_PATH];
    char portrait[MAX_PATH];
    char claw[MAX_WEAPON_STRING];
    int health;
    float speed;
    bool playable;
    bool shoveable;
    SIWIInfectedRole role;
    char idleActivity[64], walkActivity[64], runActivity[64];
    char captureActivity[64];
    char behaviorFile[64];
    float botThinkInterval, botMeleeRange, botKeepDistance, botRepathInterval;
    float botAcquireRange, botLoseRange, botTargetMemory, botRetargetInterval, botTargetSwitchThreshold;
    float botAttackCooldown, botRetreatHealth, botRetreatDistance, botRetreatCooldown;
    float botGuardRadius, botWanderRadius, botWanderInterval, botGoalTolerance;
    SIWIBotMode botMode;
    SIWIBotTargetMode botTargetMode;
    SIWIBotIdleMode botIdleMode;
    bool botAutoAbilities, botMelee, botAvoidCaptured, botRequireLOS, botIgnoreIncapacitated;
    bool botPreferIncapacitated, botPreferRevivers, botPreferIT, botChaseLostTarget;
    bool botUseAbilitiesWhileRetreating, botAttackIncapacitated;
    int botPowerPriority[SIWI_MAX_INFECTED_ABILITIES];
    int powerCount;
    SIWIInfectedPower powers[SIWI_MAX_INFECTED_ABILITIES];
};

class CSIWIInfectedAbility : public CBaseAbility
{
public:
    DECLARE_CLASS( CSIWIInfectedAbility, CBaseAbility );
    DECLARE_NETWORKCLASS();
    CSIWIInfectedAbility();
    bool IsPredicted() const OVERRIDE { return false; }
    bool IsAbilityReadyToFire() const OVERRIDE;
    bool IsActive() const OVERRIDE { return m_phase != 0; }
    int GetButton() const OVERRIDE;
    void ActivateAbility() OVERRIDE;
    void UpdateAbility() OVERRIDE;
    bool HasAbilityTarget() const OVERRIDE;
    float GetSpeedOverride() const OVERRIDE { return m_phase == 2 && !m_lockMovement.Get() ? m_activeSpeed.Get() : -1.0f; }
    float GetMaxSpeedOverride() const OVERRIDE { return GetSpeedOverride() >= 0.0f ? GetSpeedOverride() : m_speed.Get(); }
    float GetBaseSpeed() const { return m_speed.Get(); }
    float GetFrictionMultiplier() const OVERRIDE { return IsActive() ? m_friction.Get() : 1.0f; }
    bool CanPlayerMove() const OVERRIDE { return !IsActive() || !m_lockMovement.Get(); }
    const char *GetDefinitionName() const { return m_definition; }
    const char *GetDisplayName() const { return m_displayName; }
    const char *GetPortrait() const { return m_portrait; }
    const char *GetAbilityName() const { return m_abilityName; }
#ifdef CLIENT_DLL
    const char *GetTimerBaseTexture() const OVERRIDE;
    const char *GetTimerProgressTexture() const OVERRIDE;
#else
    DECLARE_DATADESC();
    void Configure( const SIWIInfectedDefinition &definition, CTerrorPlayer *owner );
    void OnStunned( float duration ) OVERRIDE;
    void OnDestroy() OVERRIDE;
    void OnOwnerChanged( CTerrorPlayer *owner ) OVERRIDE;
    void OnOwnerLeaveActiveState() OVERRIDE;
    void OnOwnerTakeDamage( const CTakeDamageInfo &info ) OVERRIDE;
    void OnTouch( CBaseEntity *other ) OVERRIDE;
    bool SelectPower( const char *id );
    float PowerCooldown( const char *id ) const;
    bool TryActivate( CTerrorPlayer *target );
    bool PrepareAutoActivate( CTerrorPlayer *target );
    Activity GetPhaseActivity( bool victim ) const;
    Activity GetMovementActivity() const;
    SIWIInfectedRole GetRole() const { return m_role; }
    float GetAutoUseRange() const;
    bool ShouldHoldActivationButton() const { return IsActive() && m_powerCount > 0 && m_powers[m_selected].cancelOnRelease; }
    void CancelPower() { Cancel(); }
    bool IsAutoUseEnabled() const { return m_powerCount > 0 && m_powers[m_selected].autoUse; }
    int ObjectCaps() OVERRIDE { return (BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION) | FCAP_DONT_SAVE; }
private:
    CTerrorPlayer *FindTarget() const;
    bool ValidTarget( CTerrorPlayer *target ) const;
    void EmitPhase( const char *event );
    void Cancel();
    void ReleaseCapture();
    bool UpdateCapture( const SIWIInfectedPower &power );
    EHANDLE m_captured;
    float m_captureDamageTaken, m_nextCaptureDamage;
    SIWIInfectedRole m_role;
    EHANDLE m_target;
    void ApplyPower( int index );
    SIWIInfectedPower m_powers[SIWI_MAX_INFECTED_ABILITIES];
    float m_ready[SIWI_MAX_INFECTED_ABILITIES];
    int m_powerCount, m_selected;
    float m_phaseEnd, m_nextTick, m_nextTouch;
#endif
public:
    void OnButtonReleased() OVERRIDE;
private:
    CNetworkString( m_definition, 64 );
    CNetworkString( m_displayName, 128 );
    CNetworkString( m_portrait, MAX_PATH );
    CNetworkString( m_abilityName, 64 );
    CNetworkString( m_icon, MAX_PATH );
    CNetworkString( m_fill, MAX_PATH );
    CNetworkVar( float, m_speed );
    CNetworkVar( float, m_activeSpeed );
    CNetworkVar( float, m_friction );
    CNetworkVar( bool, m_lockMovement );
    CNetworkVar( int, m_phase );
};

#ifndef CLIENT_DLL
bool SIWI_IsInfectedName( const char *name );
bool SIWI_LoadInfectedDefinition( const char *name, const char *claw );
const SIWIInfectedDefinition *SIWI_FindInfectedDefinition( const char *name );
const SIWIInfectedDefinition *SIWI_ResolveInfectedSpawnName( const char *name, bool &ambiguous );
int SIWI_CompleteInfectedSpawn( const char *command, const char *partial,
    char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count );
void SIWI_ClearInfectedDefinitions();
void SIWI_RegisterInfectedScriptFunctions();
CTerrorPlayer *SIWI_CreateInfectedBot( const char *name );
CTerrorPlayer *SIWI_SpawnInfectedBot( const char *name, const Vector &pos, const QAngle &angles );
bool SIWI_InfectedMoveTo( CBaseEntity *entity, const Vector &goal );
bool SIWI_InfectedSetTarget( CBaseEntity *entity, CBaseEntity *target );
bool SIWI_InfectedSetAutoTarget( CBaseEntity *entity, bool enabled );
bool SIWI_InfectedStop( CBaseEntity *entity );
INextBot *SIWI_InfectedNextBot( CBaseEntity *entity );
// Intended for the native CTerrorPlayer class/ability factory, not a retail class override.
CSIWIInfectedAbility *SIWI_CreateInfectedAbility( CTerrorPlayer *owner, const char *definition );
#endif
#endif
