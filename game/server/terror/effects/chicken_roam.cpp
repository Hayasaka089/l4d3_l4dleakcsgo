#include "cbase.h"
#include "chicken_behavior.h"
#include "tier0/memdbgon.h"

ActionResult<CChicken> CChickenRoam::OnStart( CChicken *me, Action<CChicken> *prior )
{
	m_roamTimer.Start( RandomFloat( 3.0f, 8.0f ) );
	return Continue();
}

ActionResult<CChicken> CChickenRoam::Update( CChicken *me, float interval )
{
	if ( me->IsFollowingSomeone() )
		return ChangeTo( new CChickenFollow, "Owner adopted us" );
	if ( m_arrived || m_roamTimer.IsElapsed() )
		return ChangeTo( new CChickenIdle, "Rest and peck" );
	if ( !m_path.IsValid() )
	{
		if ( !ChickenBuildNearbyPath( me, m_path, 250.0f ) )
			return ChangeTo( new CChickenIdle, "No reachable place to roam" );
	}
	FollowPath( me, ACT_WALK );
	return Continue();
}
