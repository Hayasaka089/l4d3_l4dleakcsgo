// Chicken intention and actions. Each movement action owns its navigation path.
#ifndef TERROR_CHICKEN_BEHAVIOR_H
#define TERROR_CHICKEN_BEHAVIOR_H
#include "chicken.h"
#include "NextBot/Path/NextBotPathFollow.h"
#include "NextBot/NextBotLocomotionInterface.h"

class CChickenPathCost : public IPathCost
{
  public:
	CChickenPathCost( CChicken *me ) : m_me( me ) {}
	virtual float operator()( CNavArea *area, CNavArea *from, const CNavLadder *ladder,
	                          const CFuncElevator *elevator, float length ) const;

  private:
	CChicken *m_me;
};

bool ChickenBuildNearbyPath( CChicken *me, PathFollower &path, float range, CBaseEntity *threat = NULL );
bool ChickenCanMoveDirectly( CChicken *me, const Vector &goal );

class CChickenMain : public Action<CChicken>
{
  public:
	virtual const char *GetName() const
	{
		return "ChickenMain";
	}

	virtual Action<CChicken> *InitialContainedAction( CChicken *me );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );
	virtual EventDesiredResult<CChicken> OnKilled( CChicken *me, const CTakeDamageInfo &info );
	virtual QueryResultType ShouldPickUp( const INextBot *, CBaseEntity * ) const
	{
		return ANSWER_NO;
	}

	virtual QueryResultType IsHindrance( const INextBot *, CBaseEntity *blocker ) const;
};

// Common path events: arrival, failure, suspension and recovery from being stuck.
class CChickenMove : public Action<CChicken>
{
  public:
	CChickenMove();
	virtual ActionResult<CChicken> OnResume( CChicken *me, Action<CChicken> *interrupting );
	virtual ActionResult<CChicken> OnSuspend( CChicken *me, Action<CChicken> *interrupting );
	virtual void OnEnd( CChicken *me, Action<CChicken> *next );
	virtual EventDesiredResult<CChicken> OnMoveToSuccess( CChicken *me, const Path *path );
	virtual EventDesiredResult<CChicken> OnMoveToFailure( CChicken *me, const Path *path,
	                                                      MoveToFailureType reason );
	virtual EventDesiredResult<CChicken> OnStuck( CChicken *me );

  protected:
	void FollowPath( CChicken *me, Activity activity );
	void ResetPath();
	PathFollower m_path;
	CountdownTimer m_repathTimer;
	bool m_arrived;
};

class CChickenIdle : public Action<CChicken>
{
  public:
	virtual const char *GetName() const
	{
		return "ChickenIdle";
	}

	virtual ActionResult<CChicken> OnStart( CChicken *me, Action<CChicken> *prior );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );
	virtual ActionResult<CChicken> OnResume( CChicken *me, Action<CChicken> *interrupting );

  private:
	CountdownTimer m_waitTimer;
};

class CChickenRoam : public CChickenMove
{
  public:
	virtual const char *GetName() const
	{
		return "ChickenRoam";
	}

	virtual ActionResult<CChicken> OnStart( CChicken *me, Action<CChicken> *prior );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );

  private:
	CountdownTimer m_roamTimer;
};

class CChickenFollow : public CChickenMove
{
  public:
	virtual const char *GetName() const
	{
		return "ChickenFollow";
	}

	virtual ActionResult<CChicken> OnStart( CChicken *me, Action<CChicken> *prior );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );

  private:
	Activity m_speed;
	CountdownTimer m_playTimer;
	CountdownTimer m_trailTimer;
	CUtlVector<Vector> m_ownerTrail;
	bool m_waiting;
	bool m_goalSet;
	Vector m_lastLeaderPosition;
	CHandle<CBasePlayer> m_leader;
};

class CChickenFlee : public CChickenMove
{
  public:
	CChickenFlee( CBaseEntity *threat, float duration );
	virtual const char *GetName() const
	{
		return "ChickenFlee";
	}

	virtual ActionResult<CChicken> OnStart( CChicken *me, Action<CChicken> *prior );
	virtual ActionResult<CChicken> OnSuspend( CChicken *me, Action<CChicken> *interrupting );
	virtual ActionResult<CChicken> OnResume( CChicken *me, Action<CChicken> *interrupting );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );
	virtual QueryResultType ShouldHurry( const INextBot * ) const
	{
		return ANSWER_YES;
	}

	virtual QueryResultType ShouldRetreat( const INextBot * ) const
	{
		return ANSWER_YES;
	}

  private:
	CHandle<CBaseEntity> m_threat;
	Vector m_lastThreatPosition;
	float m_duration;
	CountdownTimer m_fleeTimer;
};

class CChickenRecover : public Action<CChicken>
{
  public:
	virtual const char *GetName() const
	{
		return "ChickenRecover";
	}

	virtual ActionResult<CChicken> OnStart( CChicken *me, Action<CChicken> *prior );
	virtual ActionResult<CChicken> Update( CChicken *me, float interval );
	virtual void OnEnd( CChicken *me, Action<CChicken> *next );
	virtual EventDesiredResult<CChicken> OnStuck( CChicken *me )
	{
		return TryContinue( RESULT_IMPORTANT );
	}

  private:
	Vector m_goal;
	bool m_hasGoal;
	CountdownTimer m_recoverTimer;
};
#endif
