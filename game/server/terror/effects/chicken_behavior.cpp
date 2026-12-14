#include "cbase.h"
#include "chicken_behavior.h"
#include "nav_pathfind.h"
#include "player.h"
#include "tier0/memdbgon.h"

float CChickenPathCost::operator()( CNavArea *area, CNavArea *from, const CNavLadder *ladder,
                                    const CFuncElevator *elevator, float length ) const
{
	if ( !from )
		return 0.0f;
	if ( ladder || elevator || !m_me->IsAreaTraversable( area ) )
		return -1.0f;
	ILocomotion *mover = m_me->GetLocomotionInterface();
	float height = from->ComputeHeightChange( area );
	if ( height >= mover->GetMaxJumpHeight() || height < -mover->GetDeathDropHeight() )
		return -1.0f;
	if ( height > mover->GetStepHeight() &&
	     ( from->HasAttributes( NAV_MESH_NO_JUMP ) || area->HasAttributes( NAV_MESH_NO_JUMP ) ) )
		return -1.0f;
	float distance = length > 0.0f ? length : ( area->GetCenter() - from->GetCenter() ).Length();
	float cost = from->GetCostSoFar() + distance;
	if ( area->HasAttributes( NAV_MESH_AVOID ) )
		cost += 4.0f * distance;
	if ( area->HasAttributes( NAV_MESH_JUMP ) || height > mover->GetStepHeight() )
		cost += 5.0f * distance;
	// Human crouch areas are usable by a 23-unit-tall chicken standing up.
	return cost;
}

bool ChickenCanMoveDirectly( CChicken *me, const Vector &goal )
{
	ILocomotion *mover = me->GetLocomotionInterface();
	return mover->IsPotentiallyTraversable( me->GetAbsOrigin(), goal, ILocomotion::IMMEDIATELY ) &&
	       !mover->HasPotentialGap( me->GetAbsOrigin(), goal );
}

bool ChickenBuildNearbyPath( CChicken *me, PathFollower &path, float range, CBaseEntity *threat )
{
	path.Invalidate();
	CNavArea *start = me->GetLastKnownArea();
	if ( !start )
		start = TheNavMesh->GetNearestNavArea( me->GetAbsOrigin(), false, 100.0f, true );
	if ( !start )
		return false;
	ILocomotion *mover = me->GetLocomotionInterface();
	CUtlVector<CNavArea *> nearby;
	// Search connected areas, never random rooms across a wall or on another floor.
	// Bounded connected-area search using this branch's native nav links.
    nearby.AddToTail( start );
    for ( int i = 0; i < nearby.Count() && nearby.Count() < 512; ++i )
    {
        CNavArea *from = nearby[i];
        for ( int dir = 0; dir < NUM_DIRECTIONS && nearby.Count() < 512; ++dir )
        {
            for ( int j = 0; j < from->GetAdjacentCount( (NavDirType)dir ) && nearby.Count() < 512; ++j )
            {
                CNavArea *area = from->GetAdjacentArea( (NavDirType)dir, j );
                if ( !area || nearby.Find( area ) != nearby.InvalidIndex() ||
                     !me->IsAreaTraversable( area ) ||
                     ( area->GetCenter() - me->GetAbsOrigin() ).Length() > range )
                    continue;
                const float height = from->ComputeHeightChange( area );
                if ( height > ( threat ? mover->GetMaxJumpHeight() : mover->GetStepHeight() ) ||
                     height < -mover->GetDeathDropHeight() )
                    continue;
                nearby.AddToTail( area );
            }
        }
    }
	CChickenPathCost cost( me );
	for ( int attempt = 0; attempt < 12 && nearby.Count(); ++attempt )
	{
		int pick = RandomInt( 0, nearby.Count() - 1 );
		if ( threat )
		{
			float best = -FLT_MAX;
			for ( int i = 0; i < nearby.Count(); ++i )
			{
				float travel = ( nearby[i]->GetCenter() - me->GetAbsOrigin() ).Length();
				float score = ( nearby[i]->GetCenter() - threat->GetAbsOrigin() ).Length() - 0.25f * travel;
				if ( score > best )
				{
					best = score;
					pick = i;
				}
			}
		}
		CNavArea *area = nearby[pick];
		nearby.FastRemove( pick );
		if ( !me->IsAreaTraversable( area ) )
			continue;
		Vector goal = area->GetCenter();
		goal.x += RandomFloat( -0.4f, 0.4f ) * area->GetSizeX();
		goal.y += RandomFloat( -0.4f, 0.4f ) * area->GetSizeY();
		goal.z = area->GetZ( goal );
		if ( threat )
			area->GetClosestPointOnArea(
			    me->GetAbsOrigin() + range * ( area->GetCenter() - threat->GetAbsOrigin() ).Normalized(),
			    &goal );
		if ( ( goal - me->GetAbsOrigin() ).Length2D() < 40.0f )
			continue;
		if ( threat && ( goal - threat->GetAbsOrigin() ).Length2D() <
		                   ( me->GetAbsOrigin() - threat->GetAbsOrigin() ).Length2D() + 50.0f )
			continue;
		// Full routes only: don't commit to unreachable partial-path endpoints.
		if ( path.Compute( me, goal, cost, range * 2.0f ) )
			return true;
		path.Invalidate();
	}
	return false;
}

Action<CChicken> *CChickenMain::InitialContainedAction( CChicken *me )
{
	if ( me->IsFollowingSomeone() )
		return new CChickenFollow;
	return new CChickenIdle;
}

ActionResult<CChicken> CChickenMain::Update( CChicken *me, float interval )
{
	if ( !me->IsAlive() )
		return Done( "Chicken died" );
	// Let the existing escape action refresh its threat instead of stacking
	// another escape action on every shot of an automatic weapon.
	if ( IsSuspended() || ( GetActiveChildAction() && FStrEq( GetActiveChildAction()->GetName(), "ChickenRecover" ) ) )
		return Continue();
	float duration;
	CBaseEntity *threat = me->ConsumeThreat( &duration );
	if ( threat )
		return SuspendFor( new CChickenFlee( threat, duration ), "Startled: escape along nav" );
	return Continue();
}

EventDesiredResult<CChicken> CChickenMain::OnKilled( CChicken *me, const CTakeDamageInfo &info )
{
	return TryDone( RESULT_CRITICAL, "Killed" );
}

QueryResultType CChickenMain::IsHindrance( const INextBot *, CBaseEntity *blocker ) const
{
	// PathFollower first asks whether actor hindrances are possible, using
	// this sentinel (0xFFFFFFFF), not an entity pointer. The chicken's
	// locomotor ignores actors, so it never needs to wait for one.
	if ( blocker == IS_ANY_HINDRANCE_POSSIBLE )
		return ANSWER_NO;
	return blocker && ( blocker->IsPlayer() || blocker->IsNPC() || blocker->MyNextBotPointer() != NULL )
	           ? ANSWER_NO
	           : ANSWER_UNDEFINED;
}

CChickenMove::CChickenMove() : m_arrived( false )
{
	m_path.SetMinLookAheadDistance( 40.0f );
}

void CChickenMove::ResetPath()
{
	m_path.Invalidate();
	m_repathTimer.Invalidate();
	m_arrived = false;
}

void CChickenMove::FollowPath( CChicken *me, Activity activity )
{
	me->SetMoveActivity( activity );
	m_path.Update( me );
	if ( me->IsDebugging( NEXTBOT_PATH ) )
		m_path.Draw();
}

ActionResult<CChicken> CChickenMove::OnSuspend( CChicken *me, Action<CChicken> *interrupting )
{
	me->CancelHeadPerch();
	ResetPath();
	me->StopMoving();
	return Continue();
}

ActionResult<CChicken> CChickenMove::OnResume( CChicken *me, Action<CChicken> *interrupting )
{
	ResetPath();
	me->GetLocomotionInterface()->ClearStuckStatus( "Repath after interruption" );
	return Continue();
}

void CChickenMove::OnEnd( CChicken *me, Action<CChicken> *next )
{
	me->CancelHeadPerch();
	ResetPath();
	me->StopMoving();
}

EventDesiredResult<CChicken> CChickenMove::OnMoveToSuccess( CChicken *me, const Path *path )
{
	if ( path == &m_path )
		m_arrived = true;
	return TryContinue();
}

EventDesiredResult<CChicken> CChickenMove::OnMoveToFailure( CChicken *me, const Path *path,
                                                            MoveToFailureType reason )
{
	ResetPath();
	return TrySuspendFor( new CChickenRecover, RESULT_IMPORTANT, "Route obstructed" );
}

EventDesiredResult<CChicken> CChickenMove::OnStuck( CChicken *me )
{
	ResetPath();
	return TrySuspendFor( new CChickenRecover, RESULT_IMPORTANT, "Stuck: step aside and repath" );
}
