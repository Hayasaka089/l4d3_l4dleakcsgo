// Reconstructed against the recovered CChickenFlee declaration and NextBot actions.
#include "cbase.h"
#include "chicken_behavior.h"
#include "tier0/memdbgon.h"

CChickenFlee::CChickenFlee( CBaseEntity *threat, float duration )
    : m_threat( threat ), m_duration( duration )
{
    m_lastThreatPosition.Init();
}

ActionResult<CChicken> CChickenFlee::OnStart( CChicken *me, Action<CChicken> *prior )
{
    ResetPath();
    me->CancelHeadPerch();
    m_fleeTimer.Start( MAX( 0.1f, m_duration ) );
    if ( m_threat.Get() )
        m_lastThreatPosition = m_threat->GetAbsOrigin();
    return Continue();
}

ActionResult<CChicken> CChickenFlee::OnSuspend( CChicken *me, Action<CChicken> *interrupting )
{
    return CChickenMove::OnSuspend( me, interrupting );
}

ActionResult<CChicken> CChickenFlee::OnResume( CChicken *me, Action<CChicken> *interrupting )
{
    return CChickenMove::OnResume( me, interrupting );
}

ActionResult<CChicken> CChickenFlee::Update( CChicken *me, float interval )
{
    float duration = 0.0f;
    if ( CBaseEntity *threat = me->ConsumeThreat( &duration ) )
    {
        if ( m_threat.Get() != threat )
            ResetPath();
        m_threat = threat;
        m_fleeTimer.Start( MAX( m_fleeTimer.GetRemainingTime(), duration ) );
    }
    if ( m_fleeTimer.IsElapsed() || !m_threat.Get() )
        return Done( "Safe again" );
    if ( m_repathTimer.IsElapsed() &&
         ( !m_path.IsValid() || m_arrived ||
           ( m_lastThreatPosition - m_threat->GetAbsOrigin() ).Length2D() > 100.0f ) )
    {
        ResetPath();
        m_lastThreatPosition = m_threat->GetAbsOrigin();
        m_repathTimer.Start( 0.5f );
        ChickenBuildNearbyPath( me, m_path, 450.0f, m_threat.Get() );
    }
    if ( m_path.IsValid() )
        FollowPath( me, ACT_RUN );
    else
        me->StopMoving();
    return Continue();
}
