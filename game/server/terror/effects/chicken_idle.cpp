#include "cbase.h"
#include "chicken_behavior.h"
#include "tier0/memdbgon.h"

ActionResult<CChicken> CChickenIdle::OnStart( CChicken *me, Action<CChicken> *prior )
{
	me->StopMoving();
	m_waitTimer.Start( RandomFloat( 0.5f, 3.0f ) );
	return Continue();
}

ActionResult<CChicken> CChickenIdle::Update( CChicken *me, float interval )
{
	if ( me->IsFollowingSomeone() )
		return ChangeTo( new CChickenFollow, "Follow our owner" );
	me->StopMoving();
	if ( m_waitTimer.IsElapsed() )
	{
		// The original chicken alternates pecking/idle with short walks.
		if ( RandomInt( 1, 100 ) < 30 )
			return ChangeTo( new CChickenRoam, "Explore nearby nav" );
		m_waitTimer.Start( RandomFloat( 0.5f, 3.0f ) );
	}

	return Continue();
}

ActionResult<CChicken> CChickenIdle::OnResume( CChicken *me, Action<CChicken> *interrupting )
{
	return OnStart( me, interrupting );
}
