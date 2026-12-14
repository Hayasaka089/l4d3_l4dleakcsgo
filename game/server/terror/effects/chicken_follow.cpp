#include "cbase.h"
#include "chicken_behavior.h"
#include "player.h"
#include "tier0/memdbgon.h"

ActionResult<CChicken> CChickenFollow::OnStart( CChicken *me, Action<CChicken> *prior )
{
	m_speed = ACT_WALK;
	m_playTimer.Start( RandomFloat( 8.0f, 16.0f ) );
	m_waiting = false;
	m_goalSet = false;
	m_leader = me->GetLeader();
	m_lastLeaderPosition = vec3_origin;
	m_ownerTrail.RemoveAll();
	m_trailTimer.Invalidate();
	return Continue();
}

ActionResult<CChicken> CChickenFollow::Update( CChicken *me, float interval )
{
	CBasePlayer *leader = me->GetLeader();
	if ( !leader || !leader->IsAlive() )
	{
		me->Follow( NULL );
		return ChangeTo( new CChickenIdle, "Owner left or died" );
	}
	if ( m_leader.Get() != leader )
	{
		m_ownerTrail.RemoveAll();
		m_leader = leader;
		m_goalSet = false;
		ResetPath();
	}
	Vector goal = leader->GetAbsOrigin();
	if ( m_trailTimer.IsElapsed() && ( leader->GetFlags() & FL_ONGROUND ) )
	{
		m_trailTimer.Start( 0.4f );
		if ( !m_ownerTrail.Count() || ( goal - m_ownerTrail.Tail() ).Length() > 48.0f )
		{
			if ( m_ownerTrail.Count() >= 24 ) m_ownerTrail.Remove( 0 );
			m_ownerTrail.AddToTail( goal );
		}
	}
	float range = ( goal - me->GetAbsOrigin() ).Length();
	if ( range > 12000.0f )
	{
		ResetPath();
		me->StopMoving();
		return Continue();
	}
	ILocomotion *mover = me->GetLocomotionInterface();
	if ( me->WantsHeadPerch() )
	{
		if ( leader->GetAbsVelocity().Length2D() > 160.0f )
			me->CancelHeadPerch();
		else
		{
			ResetPath();
			if ( mover->IsOnGround() && me->GetGroundEntity() == leader )
				me->StopMoving();
			else
			{
				me->SetMoveActivity( ACT_RUN );
				mover->Approach( leader->EyePosition() );
			}
			return Continue();
		}
	}
	// A window shortcut must have both a clear crossing and a clear descent.
	// Never steer diagonally through the building towards the owner's feet.
	if ( goal.z < me->GetAbsOrigin().z - 60.0f && range < 1200.0f )
	{
		trace_t tr;
		CTraceFilterSkipTwoEntities filter( me, leader, COLLISION_GROUP_INTERACTIVE_DEBRIS );
		UTIL_TraceHull( goal + Vector( 0, 0, 24 ), goal - Vector( 0, 0, 64 ),
		                me->CollisionProp()->OBBMins(), me->CollisionProp()->OBBMaxs(), MASK_PLAYERSOLID, &filter, &tr );
		bool safe = !tr.startsolid && tr.DidHit() && tr.plane.normal.z > 0.7f;
		Vector landing = tr.endpos + Vector( 0, 0, 2 );
		Vector across( landing.x, landing.y, me->GetAbsOrigin().z + 12.0f );
		if ( safe && me->GetAbsOrigin().z - landing.z < mover->GetDeathDropHeight() &&
		     !( UTIL_PointContents( landing + Vector( 0, 0, 8 ), MASK_WATER ) & CONTENTS_WATER ) )
		{
			UTIL_TraceHull( me->GetAbsOrigin(), across, me->CollisionProp()->OBBMins(), me->CollisionProp()->OBBMaxs(),
			                MASK_PLAYERSOLID, &filter, &tr );
			safe = !tr.startsolid && tr.fraction == 1.0f;
			if ( safe )
			{
				UTIL_TraceHull( across, landing, me->CollisionProp()->OBBMins(), me->CollisionProp()->OBBMaxs(),
				                MASK_PLAYERSOLID, &filter, &tr );
				safe = !tr.startsolid && tr.fraction == 1.0f;
			}
			if ( safe )
			{
				ResetPath();
				me->SetMoveActivity( ACT_RUN );
				mover->FaceTowards( landing );
				mover->Approach( across );
				if ( me->CanJump() ) me->Jump( 120.0f );
				return Continue();
			}
		}
	}
	bool direct = ChickenCanMoveDirectly( me, goal );
	// Don't stop just because the owner is close through a wall or upstairs.
	if ( direct && ( range < 90.0f || ( m_waiting && range < 110.0f ) ) )
	{
		m_waiting = true;
		ResetPath();
		me->StopMoving();
		mover->FaceTowards( leader->EyePosition() );
		if ( m_playTimer.IsElapsed() && me->CanJump() )
		{
			m_playTimer.Start( RandomFloat( 12.0f, 24.0f ) );
			Vector head = leader->EyePosition() + Vector( 0, 0, 10.0f );
			Vector top = me->GetAbsOrigin() + Vector( 0, 0, mover->GetMaxJumpHeight() + 4.0f );
			trace_t tr;
			CTraceFilterSkipTwoEntities filter( me, leader, COLLISION_GROUP_INTERACTIVE_DEBRIS );
			UTIL_TraceHull( me->GetAbsOrigin(), top, me->CollisionProp()->OBBMins(), me->CollisionProp()->OBBMaxs(),
			                MASK_PLAYERSOLID, &filter, &tr );
			bool clear = !tr.startsolid && tr.fraction == 1.0f;
			UTIL_TraceHull( top, head, me->CollisionProp()->OBBMins(), me->CollisionProp()->OBBMaxs(),
			                MASK_PLAYERSOLID, &filter, &tr );
			if ( clear && !tr.startsolid && tr.fraction == 1.0f &&
			     leader->GetAbsVelocity().Length2D() < 15.0f && ( leader->GetFlags() & FL_ONGROUND ) &&
			     head.z - me->GetAbsOrigin().z < mover->GetMaxJumpHeight() - 10.0f )
			{
				me->RequestHeadPerch();
				me->Jump();
				me->Vocalize( "Chicken.FlapWings" );
			}
			else if ( clear ) me->Jump( 120.0f );
		}
		return Continue();
	}
	m_waiting = false;
	if ( range > 220.0f )
		m_speed = ACT_RUN;
	else if ( range < 180.0f )
		m_speed = ACT_WALK;
	bool moved = m_arrived || !m_goalSet || ( goal - m_lastLeaderPosition ).IsLengthGreaterThan( 75.0f );
	if ( m_repathTimer.IsElapsed() && ( moved || !m_path.IsValid() ) )
	{
		m_repathTimer.Start( range > 300.0f ? 0.3f : 0.6f );
		CChickenPathCost cost( me );
		// Never follow an incomplete route across an unreachable door or floor.
		if ( !m_path.Compute( me, goal, cost, 16000.0f ) )
		{
			m_path.Invalidate();
			// Retrace recent grounded positions around doors and corners.
			// Bound search work and only accept complete nav routes.
			int attempts = 0;
			for ( int i = m_ownerTrail.Count() - 1; i >= 0 && attempts < 6; --i )
			{
				if ( ( m_ownerTrail[i] - me->GetAbsOrigin() ).Length() < 60.0f ) continue;
				++attempts;
				if ( m_path.Compute( me, m_ownerTrail[i], cost, 16000.0f ) )
				{
					m_ownerTrail.RemoveMultiple( 0, i + 1 );
					break;
				}
				m_path.Invalidate();
			}
		}
		m_lastLeaderPosition = goal;
		m_goalSet = true;
		m_arrived = false;
	}
	if ( m_path.IsValid() )
	{
		// Curved routes can be long even when Euclidean distance is short.
		Activity speed = m_path.GetLength() > 220.0f ? ACT_RUN : m_speed;
		FollowPath( me, speed );
	}

	else if ( direct )
	{
		// Safe fallback on maps without nav; never drive into a blocked trace.
		me->SetMoveActivity( m_speed );
		me->GetLocomotionInterface()->FaceTowards( goal );
		me->GetLocomotionInterface()->Approach( goal );
	}
	else
		me->StopMoving();
	return Continue();
}
