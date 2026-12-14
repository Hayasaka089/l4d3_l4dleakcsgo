// An interactive, shootable chicken, ported from CS:GO's Effects/chicken.
// Improv locomotion and CS hostage paths are replaced by NextBot components.
#ifndef TERROR_CHICKEN_H
#define TERROR_CHICKEN_H
#ifdef _WIN32
#pragma once
#endif

#include "NextBot/NextBot.h"
#include "NextBot/NextBotBehavior.h"
#include "GameEventListener.h"

class CChickenLocomotion;
class CChickenBody;
class CChickenIntention;

class CChicken : public NextBotCombatCharacter, public CGameEventListener
{
  public:
	DECLARE_CLASS( CChicken, NextBotCombatCharacter );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CChicken();
	virtual ~CChicken();
	virtual void Precache();
	virtual void Spawn();
	virtual void OnRestore();
	virtual void Update();
	virtual void Touch( CBaseEntity *other );
	virtual void Event_Killed( const CTakeDamageInfo &info );
	virtual void FireGameEvent( IGameEvent *event );
	virtual int ObjectCaps()
	{
		return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE;
	}

	virtual ILocomotion *GetLocomotionInterface() const;
	virtual IBody *GetBodyInterface() const;
	virtual IIntention *GetIntentionInterface() const;

	bool IsFollowingSomeone() const
	{
		return GetLeader() != NULL;
	}

	bool IsFollowing( const CBaseEntity *entity ) const
	{
		return m_leader.Get() == entity;
	}

	CBasePlayer *GetLeader() const;
	void Follow( CBasePlayer *leader ); // begin following leader, or stop with NULL
	void Jump( float velocity = 250.0f );
	bool CanJump() const;
	bool WantsHeadPerch() const { return m_headPerchTimer.HasStarted() && !m_headPerchTimer.IsElapsed(); }
	void RequestHeadPerch();
	bool IsHeadPerched() const { return m_headPerched; }
	void CancelHeadPerch();
	float GetLastJumpTime() const
	{
		return m_flLastJumpTime;
	}

	Activity GetChickenActivity() const
	{
		return m_activity;
	}

	void SetChickenActivity( Activity activity );
	void SetMoveActivity( Activity activity );
	Activity GetMoveActivity() const
	{
		return m_moveActivity;
	}

	void StopMoving();
	void Vocalize( const char *sound );
	void RequestFlee( CBaseEntity *from, float duration, float delay = 0.0f );
	CBaseEntity *ConsumeThreat( float *duration );

  private:
	void ChickenUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value );
	void UpdateSenses();
	void ListenForPlayerEvents();
	bool UpdateHeadPerch();
	void UpdateAttention();

	CChickenLocomotion *m_locomotor;
	CChickenBody *m_body;
	CChickenIntention *m_intention;
	Activity m_activity;
	Activity m_moveActivity;
	float m_flLastJumpTime;
	float m_flActiveFollowStartTime;
	float m_fleeDuration;
	CHandle<CBaseEntity> m_fleeFrom;
	CountdownTimer m_updateTimer;
	CountdownTimer m_headPerchTimer;
	bool m_headPerched;
	Vector m_lastPerchPosition;
	CountdownTimer m_attentionTimer;
	CountdownTimer m_lookTimer;
	CountdownTimer m_reactionTimer;
	CHandle<CBaseEntity> m_lookTarget;
	CNetworkVar( float, m_headYaw );
	CNetworkVar( float, m_interpolationInterval );
	CNetworkVar( float, m_headPitch );
	float m_idleLookYaw;
	float m_idleLookPitch;
	CountdownTimer m_startleTimer;
	CountdownTimer m_vocalizeTimer;
	CountdownTimer m_reuseTimer;
	CNetworkVar( bool, m_jumpedThisFrame );
	CNetworkHandle( CBasePlayer, m_leader ); // the player we are following
};

#endif
