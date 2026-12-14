// Client-side interactive, shootable chicken, adapted from CS:GO c_chicken.
#ifndef TERROR_C_CHICKEN_H
#define TERROR_C_CHICKEN_H
#ifdef _WIN32
#pragma once
#endif

#include "NextBot/C_NextBot.h"

class C_CChicken : public C_NextBotCombatCharacter
{
  public:
	DECLARE_CLASS( C_CChicken, C_NextBotCombatCharacter );
	DECLARE_CLIENTCLASS();
	C_CChicken();
	virtual void Spawn();
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void ClientThink();
	float GetInterpolationAmount( int flags );
	virtual void BuildTransformations( CStudioHdr *hdr, BoneVector *pos, BoneQuaternion q[],
	                                   const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed );
	C_BasePlayer *GetLeader() const
	{
		return m_leader.Get();
	}

	bool IsFollowing( const C_BaseEntity *entity ) const
	{
		return m_leader.Get() == entity;
	}

  private:
	C_CChicken( const C_CChicken & );
	float m_headYaw;
	float m_interpolationInterval;
	float m_appliedInterpolationInterval;
	float m_headPitch;
	float m_renderHeadYaw;
	float m_renderHeadPitch;
	bool m_jumpedThisFrame;
	bool m_lastJumpState;
	Activity m_lastActivity;
	CHandle<C_BasePlayer> m_leader;
};

#endif
