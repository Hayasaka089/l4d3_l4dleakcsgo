#ifndef _INCLUDED_ASW_TRACE_FILTER_MELEE
#define _INCLUDED_ASW_TRACE_FILTER_MELEE
#pragma once

#include "basecombatcharacter.h"

class CASW_Trace_Filter_Melee : public CTraceFilterEntitiesOnly
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CASW_Trace_Filter_Melee );
	
	CASW_Trace_Filter_Melee( const IHandleEntity *passentity, int collisionGroup, CTakeDamageInfo *dmgInfo, float flForceScale, bool bDamageAnyNPC )
		: m_pPassEnt(passentity), m_collisionGroup(collisionGroup), m_dmgInfo(dmgInfo), m_pHit(NULL),
			m_flForceScale(flForceScale), m_bDamageAnyNPC(bDamageAnyNPC),
			m_fBestHitDot(-1), m_hBestHit(NULL)
	{		
	}
	
	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );

public:
	const IHandleEntity *m_pPassEnt;
	int					m_collisionGroup;
	CTakeDamageInfo		*m_dmgInfo;
	CBaseEntity			*m_pHit;
	float				m_flForceScale;
	bool				m_bDamageAnyNPC;

	CHandle<CBaseEntity> m_hBestHit;
	float m_fBestHitDot;
};

#endif // _INCLUDED_ASW_TRACE_FILTER_MELEE