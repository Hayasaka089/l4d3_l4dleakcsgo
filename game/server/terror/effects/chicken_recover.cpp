#include "cbase.h"
#include "chicken_behavior.h"
#include "tier0/memdbgon.h"

ActionResult<CChicken> CChickenRecover::OnStart( CChicken *me, Action<CChicken> *prior )
{
	me->StopMoving();
	m_hasGoal = false;
	m_recoverTimer.Start( 0.8f );
	// Probe backwards and sideways instead of repeatedly pushing the same wall.
	float yaw = me->GetAbsAngles().y + 180.0f;
	for ( int i = 0; i < 8; ++i )
	{
		Vector direction;
		AngleVectors( QAngle( 0, yaw + 45.0f * i, 0 ), &direction );
		Vector goal = me->GetAbsOrigin() + 80.0f * direction;
		if ( ChickenCanMoveDirectly( me, goal ) )
		{
			m_goal = goal;
			m_hasGoal = true;
			break;
		}
	}
	// A small ledge can be hopped; CanJump respects NAV_MESH_NO_JUMP.
	if ( !m_hasGoal && me->CanJump() )
		me->Jump();
	return Continue();
}

ActionResult<CChicken> CChickenRecover::Update( CChicken *me, float interval )
{
	if ( m_recoverTimer.IsElapsed() ||
	     ( m_hasGoal && ( m_goal - me->GetAbsOrigin() ).IsLengthLessThan( 15.0f ) ) )
		return Done( "Resume previous action with a new path" );
	if ( m_hasGoal )
	{
		me->SetMoveActivity( ACT_WALK );
		me->GetLocomotionInterface()->FaceTowards( m_goal );
		me->GetLocomotionInterface()->Approach( m_goal );
	}

	return Continue();
}

void CChickenRecover::OnEnd( CChicken *me, Action<CChicken> *next )
{
	me->StopMoving();
	me->GetLocomotionInterface()->ClearStuckStatus( "Recovery completed" );
}
