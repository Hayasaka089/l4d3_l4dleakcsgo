#include "cbase.h"
#ifndef CLIENT_DLL
#include "siwi_npc.h"
#include "siwi_infected.h"
#include "siwi_manager.h"
#include "weapon_parse.h"
#include "nextbot.h"
#include "nextbotbehavior.h"
#include "NextBotGroundLocomotion.h"
#include "Path/NextBotPathFollow.h"
#include "nav_mesh.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "utldict.h"
#include "terrorplayer.h"
#include "vscript_shared.h"
#include "tier0/memdbgon.h"

namespace
{
    enum { MAX_ABILITIES = 32 };
    struct AbilityDef
    {
        char name[32];
        char sequence[64];
        float range, cooldown, windup, duration;
        bool autoUse, requiresTarget;
    };
    struct ActorDef
    {
        char model[MAX_PATH];
        char idle[64], move[64];
        int health, team, abilityCount;
        float speed, width, height, visionRange, fieldOfView, reactionTime;
        bool autoTarget;
        AbilityDef abilities[MAX_ABILITIES];
    };
    CUtlDict<ActorDef, int> s_actorDefs;

    bool ValidToken( const char *name, int maxLength )
    {
        if ( !name || !name[0] || Q_strlen( name ) >= maxLength ) return false;
        for ( const char *p = name; *p; ++p )
            if ( !(*p >= 'a' && *p <= 'z') && !(*p >= '0' && *p <= '9') && *p != '_' )
                return false;
        return true;
    }

    float ReadFloat( KeyValues *kv, const char *key, float fallback, float low, float high )
    {
        const float value = kv->GetFloat( key, fallback );
        return IsFinite( value ) ? clamp( value, low, high ) : fallback;
    }

    const ActorDef *FindActor( const char *name )
    {
        const int idx = s_actorDefs.Find( name );
        return idx == s_actorDefs.InvalidIndex() ? NULL : &s_actorDefs[idx];
    }
}

bool SIWI_IsActorName( const char *name )
{
    const char *prefix = name && !Q_strncmp( name, "npc_", 4 ) ? "npc_" : "nextbot_";
    return ValidToken( name, MAX_WEAPON_STRING ) &&
        !Q_strncmp( name, prefix, Q_strlen( prefix ) ) && Q_strlen( name ) > Q_strlen( prefix );
}

bool SIWI_LoadActorDefinition( const char *name )
{
    if ( !SIWI_IsActorName( name ) || FindActor( name ) ) return false;
    char path[MAX_PATH];
    Q_snprintf( path, sizeof( path ), "scripts/siwi/%s.txt", name );
    KeyValues *kv = new KeyValues( "ActorData" );
    if ( !kv->LoadFromFile( filesystem, path, "GAME" ) )
    {
        kv->deleteThis();
        Warning( "SIWI: missing actor definition %s\n", path );
        return false;
    }
    ActorDef def;
    Q_memset( &def, 0, sizeof( def ) );
    Q_strncpy( def.model, kv->GetString( "Model" ), sizeof( def.model ) );
    Q_strncpy( def.idle, kv->GetString( "IdleSequence" ), sizeof( def.idle ) );
    Q_strncpy( def.move, kv->GetString( "MoveSequence" ), sizeof( def.move ) );
    def.autoTarget = kv->GetBool( "AutoTarget", false );
    def.health = clamp( kv->GetInt( "Health", 250 ), 1, 100000 );
    def.speed = ReadFloat( kv, "Speed", 180, 1, 600 );
    def.width = ReadFloat( kv, "HullWidth", 32, 8, 128 );
    def.height = ReadFloat( kv, "HullHeight", 72, 16, 200 );
    def.visionRange = ReadFloat( kv, "VisionRange", 1500, 1, 8192 );
    def.fieldOfView = ReadFloat( kv, "FieldOfView", 120, 1, 360 );
    def.reactionTime = ReadFloat( kv, "ReactionTime", 0.25f, 0.1f, 5 );
    def.team = kv->GetInt( "Team", TEAM_UNASSIGNED );
    bool ok = !Q_strncmp( def.model, "models/", 7 ) && !Q_strstr( def.model, ".." ) &&
        filesystem->FileExists( def.model, "GAME" ) &&
        (def.team == TEAM_UNASSIGNED || def.team == TEAM_SURVIVOR || def.team == TEAM_ZOMBIE);
    KeyValues *abilities = kv->FindKey( "Abilities" );
    for ( KeyValues *a = abilities ? abilities->GetFirstTrueSubKey() : NULL; a && ok; a = a->GetNextTrueSubKey() )
    {
        if ( def.abilityCount == MAX_ABILITIES || !ValidToken( a->GetName(), 32 ) )
        { ok = false; break; }
        for ( int i = 0; i < def.abilityCount; ++i )
            if ( !Q_strcmp( def.abilities[i].name, a->GetName() ) ) ok = false;
        if ( !ok ) break;
        AbilityDef &out = def.abilities[def.abilityCount++];
        Q_strncpy( out.name, a->GetName(), sizeof( out.name ) );
        Q_strncpy( out.sequence, a->GetString( "Sequence" ), sizeof( out.sequence ) );
        out.range = ReadFloat( a, "Range", 100, 1, 4096 );
        out.cooldown = ReadFloat( a, "Cooldown", 3, 0.1f, 600 );
        out.windup = ReadFloat( a, "Windup", 0.2f, 0, 30 );
        out.duration = ReadFloat( a, "Duration", 0, 0, 30 );
        out.autoUse = a->GetBool( "AutoUse", false );
        out.requiresTarget = a->GetBool( "RequiresTarget", true );
    }
    kv->deleteThis();
    if ( !ok )
    {
        Warning( "SIWI: invalid actor definition %s\n", path );
        return false;
    }
    s_actorDefs.Insert( name, def );
    return true;
}

void SIWI_ClearActorDefinitions()
{
    s_actorDefs.Purge();
}

class CSIWIActor;
class CSIWIActorVision : public IVision
{
public:
    CSIWIActorVision( CSIWIActor *actor );
    float GetMaxVisionRange() const OVERRIDE;
    float GetMinRecognizeTime() const OVERRIDE;
    float GetDefaultFieldOfView() const OVERRIDE;
    bool IsIgnored( CBaseEntity *subject ) const OVERRIDE;
private:
    CSIWIActor *m_actor;
};
class CSIWIActorIntention : public IIntention
{
public:
    CSIWIActorIntention( CSIWIActor *actor );
    ~CSIWIActorIntention();
    void Reset() OVERRIDE;
    void Update() OVERRIDE;
    INextBotEventResponder *FirstContainedResponder() const OVERRIDE { return m_behavior; }
private:
    CSIWIActor *m_actor;
    Behavior<CSIWIActor> *m_behavior;
};
class CSIWIActorBody : public IBody
{
public:
    CSIWIActorBody( CSIWIActor *actor );
    void Reset() OVERRIDE;
    void Update() OVERRIDE;
    bool IsPostureMobile() const OVERRIDE { return true; }
    bool IsInDesiredPosture() const OVERRIDE { return true; }
    float GetHullWidth() const OVERRIDE { return m_maxs.x - m_mins.x; }
    float GetHullHeight() const OVERRIDE { return m_maxs.z; }
    float GetStandHullHeight() const OVERRIDE { return m_maxs.z; }
    float GetCrouchHullHeight() const OVERRIDE { return m_maxs.z; }
    const Vector &GetHullMins() const OVERRIDE { return m_mins; }
    const Vector &GetHullMaxs() const OVERRIDE { return m_maxs; }
    unsigned int GetSolidMask() const OVERRIDE { return MASK_NPCSOLID; }
    bool StartActivity( Activity act, unsigned int flags = 0 ) OVERRIDE;
    bool PlayAbilitySequence( const char *name );
    Activity GetActivity() const OVERRIDE { return m_activity; }
    bool IsActivity( Activity act ) const OVERRIDE { return m_activity == act; }
private:
    CSIWIActor *m_actor;
    Vector m_mins, m_maxs;
    Activity m_activity;
};
class CSIWIActorLocomotion : public NextBotGroundLocomotion
{
public:
    CSIWIActorLocomotion( CSIWIActor *actor );
    float GetRunSpeed() const OVERRIDE;
    float GetWalkSpeed() const OVERRIDE { return GetRunSpeed() * 0.5f; }
private:
    CSIWIActor *m_actor;
};

class CSIWIActor : public NextBotCombatCharacter
{
public:
    DECLARE_CLASS( CSIWIActor, NextBotCombatCharacter );
    DECLARE_DATADESC();
    int ObjectCaps() OVERRIDE { return (BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION) | FCAP_DONT_SAVE; }
    CSIWIActor();
    ~CSIWIActor();
    void Precache() OVERRIDE;
    void Spawn() OVERRIDE;
    void Event_Killed( const CTakeDamageInfo &info ) OVERRIDE;
    int OnTakeDamage_Alive( const CTakeDamageInfo &info ) OVERRIDE;
    IIntention *GetIntentionInterface() const OVERRIDE { return m_intention; }
    CSIWIActorLocomotion *GetLocomotionInterface() const OVERRIDE { return m_locomotor; }
    IBody *GetBodyInterface() const OVERRIDE { return m_body; }
    IVision *GetVisionInterface() const OVERRIDE { return m_vision; }
    bool IsEnemy( const CBaseCombatCharacter *them ) const OVERRIDE;
    const ActorDef &Definition() const { return m_def; }
    bool MoveTo( const Vector &goal );
    void StopMoving() { m_hasGoal = false; m_target = NULL; m_explicitTarget = false; m_autoTarget = false; }
    void SetAutoTarget( bool enabled ) { m_autoTarget = enabled; }
    void SetRunSpeed( float speed ) { m_def.speed = clamp( speed, 1.0f, 600.0f ); }
    void CancelPower() { CancelAbility(); }
    bool PlaySequence( const char *name, float duration );
    bool IsScriptAnimating() const { return gpGlobals->curtime < m_scriptAnimationEnd; }
    bool SetTarget( CBaseEntity *target );
    bool UseAbility( const char *name, CBaseEntity *target );
    float Cooldown( const char *name ) const;
    void UpdateAbility();
    bool IsBusy() const { return m_active >= 0; }
    bool GetGoal( Vector &goal, CBaseEntity **target );
    void ReachedGoal() { m_hasGoal = false; }
    void Queue( const char *event, CBaseEntity *target = NULL );
private:
    bool ValidTarget( CBaseEntity *target ) const;
    bool InRange( CBaseEntity *target, float range ) const;
    void AbilityEvent( const char *phase );
    void CancelAbility();
    ActorDef m_def;
    CSIWIActorLocomotion *m_locomotor;
    CSIWIActorBody *m_body;
    CSIWIActorIntention *m_intention;
    CSIWIActorVision *m_vision;
    EHANDLE m_target, m_abilityTarget;
    Vector m_goal;
    bool m_hasGoal, m_committed, m_dead;
    bool m_explicitTarget, m_autoTarget;
    int m_active;
    float m_phaseEnd, m_scriptAnimationEnd, m_ready[MAX_ABILITIES];
};

LINK_ENTITY_TO_CLASS( siwi_actor, CSIWIActor );
BEGIN_DATADESC( CSIWIActor )
END_DATADESC()

CSIWIActorBody::CSIWIActorBody( CSIWIActor *actor ) : IBody( actor ), m_actor( actor ),
    m_mins( -16,-16,0 ), m_maxs(16,16,72), m_activity(ACT_INVALID) {}
void CSIWIActorBody::Reset()
{
    IBody::Reset();
    const ActorDef &def = m_actor->Definition();
    m_mins.Init( -def.width * 0.5f, -def.width * 0.5f, 0 );
    m_maxs.Init( def.width * 0.5f, def.width * 0.5f, def.height );
    m_actor->SetCollisionBounds( m_mins, m_maxs );
    m_activity = ACT_INVALID;
}
bool CSIWIActorBody::StartActivity( Activity act, unsigned int flags )
{
    if ( act == m_activity ) return true;
    const ActorDef &def = m_actor->Definition();
    const char *name = act == ACT_RUN ? def.move : act == ACT_IDLE ? def.idle : "";
    int seq = name[0] ? m_actor->ScriptLookupSequence( name ) : m_actor->SelectWeightedSequence( act );
    if ( seq < 0 ) return false;
    m_actor->ResetSequence( seq );
    m_actor->SetCycle( 0 );
    m_activity = act;
    return true;
}
bool CSIWIActorBody::PlayAbilitySequence( const char *name )
{
    if ( !name || !name[0] ) return false;
    const int seq = m_actor->ScriptLookupSequence( name );
    if ( seq < 0 ) return false;
    m_actor->ResetSequence( seq );
    m_actor->SetCycle( 0 );
    m_activity = ACT_INVALID;
    return true;
}
void CSIWIActorBody::Update()
{
    if ( !m_actor->IsAlive() ) return;
    if ( !m_actor->IsBusy() && !m_actor->IsScriptAnimating() )
    {
        if ( !StartActivity( m_actor->GetLocomotionInterface()->GetSpeed() > 10.0f ? ACT_RUN : ACT_IDLE ) )
            StartActivity( ACT_IDLE );
    }
    m_actor->StudioFrameAdvance();
    m_actor->DispatchAnimEvents( m_actor );
}
CSIWIActorLocomotion::CSIWIActorLocomotion( CSIWIActor *actor ) : NextBotGroundLocomotion( actor ), m_actor(actor) {}
float CSIWIActorLocomotion::GetRunSpeed() const { return m_actor->Definition().speed; }

CSIWIActorVision::CSIWIActorVision( CSIWIActor *actor ) : IVision( actor ), m_actor( actor ) {}
float CSIWIActorVision::GetMaxVisionRange() const { return m_actor->Definition().visionRange; }
float CSIWIActorVision::GetMinRecognizeTime() const { return m_actor->Definition().reactionTime; }
float CSIWIActorVision::GetDefaultFieldOfView() const { return m_actor->Definition().fieldOfView; }
bool CSIWIActorVision::IsIgnored( CBaseEntity *subject ) const
{
    return !subject || !m_actor->IsEnemy( subject->MyCombatCharacterPointer() );
}

CSIWIActor::CSIWIActor() : m_locomotor(NULL), m_body(NULL), m_intention(NULL), m_vision(NULL),
    m_hasGoal(false), m_committed(false), m_dead(false), m_explicitTarget(false), m_autoTarget(false), m_active(-1), m_phaseEnd(0), m_scriptAnimationEnd(0)
{
    Q_memset( &m_def, 0, sizeof( m_def ) );
    m_def.speed = 180; m_def.width = 32; m_def.height = 72;
    Q_memset( m_ready, 0, sizeof( m_ready ) );
    m_goal.Init();
    m_intention = new CSIWIActorIntention( this );
    m_locomotor = new CSIWIActorLocomotion( this );
    m_body = new CSIWIActorBody( this );
    m_vision = new CSIWIActorVision( this );
}
CSIWIActor::~CSIWIActor()
{
    delete m_intention;
    delete m_vision;
    delete m_body;
    delete m_locomotor;
}
void CSIWIActor::Precache()
{
    BaseClass::Precache();
    const ActorDef *def = FindActor( GetClassname() );
    if ( def ) PrecacheModel( def->model );
}
void CSIWIActor::Spawn()
{
    const ActorDef *def = FindActor( GetClassname() );
    if ( !def ) { UTIL_Remove( this ); return; }
    m_def = *def;
    m_autoTarget = m_def.autoTarget;
    Precache();
    SetModel( m_def.model );
    SetHealth( m_def.health );
    ChangeTeam( m_def.team );
    BaseClass::Spawn();
    SetMaxHealth( m_def.health );
    SetHealth( m_def.health );
    SetViewOffset( Vector( 0, 0, m_def.height * 0.85f ) );
    GetBodyInterface()->StartActivity( ACT_IDLE );
    Queue( "OnSpawn" );
}
bool CSIWIActor::IsEnemy( const CBaseCombatCharacter *them ) const
{
    if ( !them || them == this || !them->IsAlive() ) return false;
    const CTerrorPlayer *player = dynamic_cast<const CTerrorPlayer *>( them );
    if ( player && player->IsGhost() ) return false;
    const int team = them->GetTeamNumber();
    if ( m_def.team == TEAM_ZOMBIE ) return IsASurvivorTeam( team );
    if ( IsASurvivorTeam( m_def.team ) ) return team == TEAM_ZOMBIE;
    return false;
}
bool CSIWIActor::ValidTarget( CBaseEntity *target ) const
{
    return target && !target->IsMarkedForDeletion() && IsEnemy( target->MyCombatCharacterPointer() );
}
bool CSIWIActor::InRange( CBaseEntity *target, float range ) const
{
    return ValidTarget( target ) && GetAbsOrigin().DistToSqr( target->GetAbsOrigin() ) <= range * range &&
        GetVisionInterface()->IsAbleToSee( target, IVision::DISREGARD_FOV );
}
void CSIWIActor::Queue( const char *event, CBaseEntity *target )
{
    SIWI_QueueNamedEvent( GetClassname(), event, NULL, this, target, GetAbsOrigin() );
}
bool CSIWIActor::MoveTo( const Vector &goal )
{
    if ( !IsAlive() || !goal.IsValid() || !TheNavMesh || !TheNavMesh->GetNavAreaCount() ) return false;
    m_goal = goal; m_hasGoal = true; m_target = NULL; m_explicitTarget = false;
    return true;
}
bool CSIWIActor::PlaySequence( const char *name, float duration )
{
    if ( !IsAlive() || IsBusy() || !IsFinite( duration ) || duration <= 0 ||
         !m_body->PlayAbilitySequence( name ) ) return false;
    m_scriptAnimationEnd = gpGlobals->curtime + clamp( duration, 0.1f, 30.0f );
    return true;
}
bool CSIWIActor::SetTarget( CBaseEntity *target )
{
    if ( !IsAlive() ) return false;
    if ( target && !ValidTarget( target ) ) return false;
    m_target = target; m_hasGoal = false; m_explicitTarget = target != NULL;
    return true;
}
bool CSIWIActor::GetGoal( Vector &goal, CBaseEntity **target )
{
    if ( m_explicitTarget && !ValidTarget( m_target.Get() ) ) m_explicitTarget = false;
    if ( !m_explicitTarget )
    {
        m_target = NULL;
        if ( !m_hasGoal && m_autoTarget )
            m_target = GetVisionInterface()->GetPrimaryRecognizedThreat();
    }
    *target = ValidTarget( m_target.Get() ) ? m_target.Get() : NULL;
    if ( *target ) { goal = (*target)->GetAbsOrigin(); return true; }
    if ( m_hasGoal ) { goal = m_goal; return true; }
    return false;
}
bool CSIWIActor::UseAbility( const char *name, CBaseEntity *target )
{
    if ( !name || !IsAlive() || IsBusy() || NextBotStop.GetBool() ) return false;
    for ( int i = 0; i < m_def.abilityCount; ++i )
    {
        const AbilityDef &a = m_def.abilities[i];
        if ( Q_strcmp( a.name, name ) ) continue;
        if ( gpGlobals->curtime < m_ready[i] ||
             (a.requiresTarget && !InRange( target, a.range )) ||
             (target && !InRange( target, a.range )) ) return false;
        m_active = i; m_abilityTarget = target; m_committed = false;
        m_phaseEnd = gpGlobals->curtime + a.windup;
        m_body->PlayAbilitySequence( a.sequence );
        AbilityEvent( "OnAbilityStart" );
        return true;
    }
    return false;
}
float CSIWIActor::Cooldown( const char *name ) const
{
    if ( name )
        for ( int i = 0; i < m_def.abilityCount; ++i )
            if ( !Q_strcmp( name, m_def.abilities[i].name ) )
                return MAX( 0.0f, m_ready[i] - gpGlobals->curtime );
    return -1.0f;
}
void CSIWIActor::AbilityEvent( const char *phase )
{
    if ( !IsBusy() ) return;
    char event[64];
    Q_snprintf( event, sizeof( event ), "%s_%s", phase, m_def.abilities[m_active].name );
    Queue( event, m_abilityTarget.Get() );
}
void CSIWIActor::CancelAbility()
{
    if ( !IsBusy() ) return;
    AbilityEvent( "OnAbilityCancel" );
    m_ready[m_active] = MAX( m_ready[m_active], gpGlobals->curtime + 0.25f );
    m_active = -1;
    m_abilityTarget = NULL;
}
void CSIWIActor::UpdateAbility()
{
    if ( IsBusy() )
    {
        const AbilityDef &a = m_def.abilities[m_active];
        if ( !m_committed && a.requiresTarget && !InRange( m_abilityTarget.Get(), a.range ) )
        { CancelAbility(); return; }
        if ( gpGlobals->curtime < m_phaseEnd ) return;
        if ( !m_committed )
        {
            m_committed = true;
            m_ready[m_active] = gpGlobals->curtime + a.cooldown;
            m_phaseEnd = gpGlobals->curtime + a.duration;
            AbilityEvent( "OnAbility" );
        }
        else
        {
            AbilityEvent( "OnAbilityEnd" );
            m_active = -1;
            m_abilityTarget = NULL;
        }
        return;
    }
    if ( !ValidTarget( m_target.Get() ) ) return;
    for ( int i = 0; i < m_def.abilityCount; ++i )
        if ( m_def.abilities[i].autoUse && UseAbility( m_def.abilities[i].name, m_target.Get() ) )
            break;
}
int CSIWIActor::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
    if ( info.GetAttacker() ) Queue( "OnInjured", info.GetAttacker() );
    return info.GetAttacker() ? BaseClass::OnTakeDamage_Alive( info ) :
        CBaseCombatCharacter::OnTakeDamage_Alive( info );
}
void CSIWIActor::Event_Killed( const CTakeDamageInfo &info )
{
    if ( m_dead ) return;
    m_dead = true;
    CancelAbility();
    Queue( "OnDeath", info.GetAttacker() );
    SetThink( NULL );
    if ( m_def.team == TEAM_ZOMBIE )
    {
        BaseClass::Event_Killed( info );
        if ( !BecomeRagdoll( info, info.GetDamageForce() ) ) UTIL_Remove( this );
    }
    else
    {
        OnKilled( info );
        CBaseCombatCharacter::Event_Killed( info );
    }
}

class CSIWIActorPathCost : public IPathCost
{
public:
    CSIWIActorPathCost( CSIWIActor *actor ) : m_actor(actor) {}
    float operator()( CNavArea *area, CNavArea *from, const CNavLadder *ladder,
        const CFuncElevator *elevator, float length ) const OVERRIDE
    {
        if ( !from ) return 0.0f;
        ILocomotion *loc = m_actor->GetLocomotionInterface();
        if ( !loc->IsAreaTraversable( area ) ) return -1.0f;
        const float dist = ladder ? ladder->m_length : length > 0 ? length :
            (area->GetCenter() - from->GetCenter()).Length();
        if ( ladder ) return from->GetCostSoFar() + dist;
        const float dz = from->ComputeHeightChange( area );
        if ( dz >= loc->GetMaxJumpHeight() || dz < -loc->GetDeathDropHeight() ) return -1.0f;
        return from->GetCostSoFar() + dist * (dz >= loc->GetStepHeight() ? 6.0f : 1.0f);
    }
private:
    CSIWIActor *m_actor;
};
class CSIWIActorAction : public Action<CSIWIActor>
{
public:
    const char *GetName() const OVERRIDE { return "SIWIActor"; }
    ActionResult<CSIWIActor> OnStart( CSIWIActor *me, Action<CSIWIActor> *previous ) OVERRIDE
    {
        m_path.SetMinLookAheadDistance( 100.0f );
        m_repath.Invalidate();
        return Continue();
    }
    ActionResult<CSIWIActor> Update( CSIWIActor *me, float interval ) OVERRIDE
    {
        if ( !me->IsAlive() ) return Done();
        if ( m_think.IsElapsed() )
        {
            me->Queue( "OnThink" );
            m_think.Start( 0.25f );
        }
        Vector goal;
        CBaseEntity *target = NULL;
        const bool hasGoal = me->GetGoal( goal, &target );
        me->UpdateAbility();
        if ( me->IsBusy() || !hasGoal || !TheNavMesh || !TheNavMesh->GetNavAreaCount() )
        {
            m_path.Invalidate();
            me->GetLocomotionInterface()->Stop();
            if ( target ) me->GetLocomotionInterface()->FaceTowards( target->GetAbsOrigin() );
            return Continue();
        }
        if ( me->GetAbsOrigin().DistToSqr( goal ) < 32.0f * 32.0f )
        {
            m_path.Invalidate();
            me->GetLocomotionInterface()->Stop();
            if ( !target ) { me->ReachedGoal(); me->Queue( "OnMoveSuccess" ); }
            return Continue();
        }
        if ( m_repath.IsElapsed() )
        {
            CSIWIActorPathCost cost(me);
            const bool found = m_path.Compute( me, goal, cost );
            m_repath.Start( 0.4f );
            if ( !found && !target ) { me->ReachedGoal(); me->Queue( "OnMoveFailure" ); }
        }
        if ( m_path.IsValid() )
        {
            me->GetLocomotionInterface()->Run();
            m_path.Update( me );
        }
        else me->GetLocomotionInterface()->Stop();
        return Continue();
    }
    EventDesiredResult<CSIWIActor> OnStuck( CSIWIActor *me ) OVERRIDE
    {
        m_path.Invalidate();
        m_repath.Invalidate();
        me->Queue( "OnStuck" );
        return TryContinue();
    }
    EventDesiredResult<CSIWIActor> OnSight( CSIWIActor *me, CBaseEntity *subject ) OVERRIDE
    {
        me->Queue( "OnSight", subject );
        return TryContinue();
    }
    EventDesiredResult<CSIWIActor> OnLostSight( CSIWIActor *me, CBaseEntity *subject ) OVERRIDE
    {
        me->Queue( "OnLostSight", subject );
        return TryContinue();
    }
    EventDesiredResult<CSIWIActor> OnThreatChanged( CSIWIActor *me, CBaseEntity *subject ) OVERRIDE
    {
        me->Queue( "OnThreatChanged", subject );
        return TryContinue();
    }
private:
    PathFollower m_path;
    CountdownTimer m_repath;
    CountdownTimer m_think;
};
CSIWIActorIntention::CSIWIActorIntention( CSIWIActor *actor ) : IIntention( actor ),
    m_actor( actor ), m_behavior( NULL ) {}
CSIWIActorIntention::~CSIWIActorIntention() { delete m_behavior; }
void CSIWIActorIntention::Reset()
{
    IIntention::Reset();
    delete m_behavior;
    m_behavior = new Behavior<CSIWIActor>( new CSIWIActorAction );
}
void CSIWIActorIntention::Update()
{
    if ( m_behavior ) m_behavior->Update( m_actor, GetUpdateInterval() );
}

static CSIWIActor *ScriptActor( HSCRIPT ent )
{
    return dynamic_cast<CSIWIActor *>( ToEnt( ent ) );
}
static INextBot *ScriptNextBot( HSCRIPT ent )
{
    CSIWIActor *actor = ScriptActor( ent );
    if ( actor ) return actor->IsAlive() ? actor : NULL;
    return SIWI_InfectedNextBot( ToEnt( ent ) );
}
static bool ScriptMoveTo( HSCRIPT ent, const Vector &goal )
{
    CSIWIActor *actor = ScriptActor( ent );
    return actor ? actor->MoveTo( goal ) : SIWI_InfectedMoveTo( ToEnt( ent ), goal );
}
static bool ScriptSetTarget( HSCRIPT ent, HSCRIPT target )
{
    CSIWIActor *actor = ScriptActor( ent );
    return actor ? actor->SetTarget( ToEnt( target ) ) : SIWI_InfectedSetTarget( ToEnt( ent ), ToEnt( target ) );
}
static bool ScriptUseAbility( HSCRIPT ent, const char *name, HSCRIPT target )
{
    CSIWIActor *actor = ScriptActor( ent );
    return actor && actor->UseAbility( name, ToEnt( target ) );
}
static float ScriptCooldown( HSCRIPT ent, const char *name )
{
    CSIWIActor *actor = ScriptActor( ent );
    return actor ? actor->Cooldown( name ) : -1.0f;
}
static bool ScriptStop( HSCRIPT ent )
{
    CSIWIActor *actor = ScriptActor( ent );
    if ( !actor ) return SIWI_InfectedStop( ToEnt( ent ) );
    if ( !actor || !actor->IsAlive() ) return false;
    actor->StopMoving();
    actor->GetLocomotionInterface()->Stop();
    return true;
}
static bool ScriptAutoTarget( HSCRIPT ent, bool enabled )
{
    CSIWIActor *actor = ScriptActor( ent );
    if ( !actor ) return SIWI_InfectedSetAutoTarget( ToEnt( ent ), enabled );
    if ( !actor || !actor->IsAlive() ) return false;
    actor->SetAutoTarget( enabled );
    return true;
}
static bool ScriptSetSpeed( HSCRIPT ent, float speed )
{
    CSIWIActor *actor = ScriptActor( ent );
    if ( !actor || !actor->IsAlive() || !IsFinite( speed ) || speed <= 0 ) return false;
    actor->SetRunSpeed( speed );
    return true;
}
static HSCRIPT ScriptThreat( HSCRIPT ent )
{
    INextBot *bot = ScriptNextBot( ent );
    return bot ? ToHScript( bot->GetVisionInterface()->GetPrimaryRecognizedThreat() ) : NULL;
}
static bool ScriptCanSee( HSCRIPT ent, HSCRIPT target, bool useFOV )
{
    INextBot *actor = ScriptNextBot( ent );
    CBaseEntity *subject = ToEnt( target );
    return actor && subject &&
        actor->GetVisionInterface()->IsAbleToSee( subject, useFOV ? IVision::USE_FOV : IVision::DISREGARD_FOV );
}
static bool ScriptJump( HSCRIPT ent )
{
    INextBot *actor = ScriptNextBot( ent );
    if ( !actor || !actor->GetLocomotionInterface()->IsOnGround() ) return false;
    actor->GetLocomotionInterface()->Jump();
    return true;
}
static bool ScriptFace( HSCRIPT ent, const Vector &pos )
{
    INextBot *actor = ScriptNextBot( ent );
    if ( !actor || !pos.IsValid() ) return false;
    actor->GetLocomotionInterface()->FaceTowards( pos );
    return true;
}
static bool ScriptOnGround( HSCRIPT ent )
{
    INextBot *actor = ScriptNextBot( ent );
    return actor && actor->GetLocomotionInterface()->IsOnGround();
}
static bool ScriptPlaySequence( HSCRIPT ent, const char *name, float duration )
{
    CSIWIActor *actor = ScriptActor( ent );
    return actor && actor->PlaySequence( name, duration );
}
static bool ScriptCancelNPCPower( HSCRIPT ent )
{
    CSIWIActor *actor = ScriptActor( ent );
    if ( !actor || !actor->IsBusy() ) return false;
    actor->CancelPower();
    return true;
}
static bool ScriptSetFOV( HSCRIPT ent, float fov )
{
    INextBot *bot = ScriptNextBot( ent );
    if ( !bot || !IsFinite( fov ) || fov < 1 || fov > 360 ) return false;
    bot->GetVisionInterface()->SetFieldOfView( fov );
    return true;
}
static HSCRIPT ScriptClosestRecognized( HSCRIPT ent, int team )
{
    INextBot *bot = ScriptNextBot( ent );
    if ( !bot || team < TEAM_ANY || team >= MAX_TEAMS ) return NULL;
    return ToHScript( bot->GetVisionInterface()->GetClosestRecognized( team ) );
}
static int ScriptRecognizedCount( HSCRIPT ent, int team, float range )
{
    INextBot *bot = ScriptNextBot( ent );
    if ( !bot || team < TEAM_ANY || team >= MAX_TEAMS || !IsFinite( range ) ) return 0;
    return bot->GetVisionInterface()->GetRecognizedCount( team, range < 0 ? -1.0f : MIN( range, 8192.0f ) );
}
static bool ScriptAimAt( HSCRIPT ent, const Vector &position, float duration )
{
    INextBot *bot = ScriptNextBot( ent );
    if ( !bot || !position.IsValid() || !IsFinite( duration ) ) return false;
    bot->GetBodyInterface()->AimHeadTowards( position, IBody::IMPORTANT, clamp( duration, 0.1f, 10.0f ) );
    bot->GetLocomotionInterface()->FaceTowards( position );
    return true;
}
static bool ScriptIsStuck( HSCRIPT ent )
{
    INextBot *bot = ScriptNextBot( ent );
    return bot && bot->GetLocomotionInterface()->IsStuck();
}
static Vector ScriptVelocity( HSCRIPT ent )
{
    INextBot *bot = ScriptNextBot( ent );
    return bot ? bot->GetLocomotionInterface()->GetVelocity() : vec3_origin;
}
void SIWI_RegisterActorScriptFunctions()
{
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptMoveTo, "__SIWI_MoveTo", "Pathfind to a position." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSetTarget, "__SIWI_SetTarget", "Assign a hostile actor." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptUseAbility, "__SIWI_UseAbility", "Begin a configured ability." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptCooldown, "__SIWI_AbilityCooldown", "Remaining cooldown." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptStop, "__SIWI_Stop", "Stop NPC movement and automatic pursuit." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptAutoTarget, "__SIWI_AutoTarget", "Enable automatic pursuit." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSetSpeed, "__SIWI_SetSpeed", "Set NPC run speed." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptThreat, "__SIWI_Threat", "Get recognized threat." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptCanSee, "__SIWI_CanSee", "Perform a native vision query." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptJump, "__SIWI_Jump", "Request a grounded jump." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptFace, "__SIWI_Face", "Face a position." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptOnGround, "__SIWI_OnGround", "Check ground contact." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptPlaySequence, "__SIWI_PlaySequence", "Play a model sequence on a generic NPC for a bounded duration." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptCancelNPCPower, "__SIWI_CancelNPCPower", "Cancel a generic NPC power." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptSetFOV, "__SIWI_SetFOV", "Change the native bot field of view." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptClosestRecognized, "__SIWI_ClosestRecognized", "Get closest recognized actor by team." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRecognizedCount, "__SIWI_RecognizedCount", "Count recognized actors by team and range." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptAimAt, "__SIWI_AimAt", "Request native body aiming and facing." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptIsStuck, "__SIWI_IsStuck", "Check locomotion stuck state." );
    ScriptRegisterFunctionNamed( g_pScriptVM, ScriptVelocity, "__SIWI_Velocity", "Read native locomotion velocity." );
}
#endif
