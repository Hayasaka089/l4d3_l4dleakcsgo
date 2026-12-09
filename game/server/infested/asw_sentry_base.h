#ifndef ASW_SENTRY_BASE_H
#define ASW_SENTRY_BASE_H
#pragma once

#include "asw_shareddefs.h"
#include "iasw_server_usable_entity.h"

class CASW_Player;
class CASW_Marine;
class CASW_Sentry_Top;

class CASW_Sentry_Base : public CBaseAnimating, public IASW_Server_Usable_Entity
{
public:
	DECLARE_CLASS( CASW_Sentry_Base, CBaseAnimating );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	virtual void Precache();

	CASW_Sentry_Base();
	virtual ~CASW_Sentry_Base();
	void	Spawn( void );
	void	AnimThink( void );
	virtual int				ShouldTransmit( const CCheckTransmitInfo *pInfo );
	int UpdateTransmitState();	
	
	void PlayDeploySound();
	CASW_Sentry_Top* GetSentryTop();
	EHANDLE m_hSentryTop;
	CHandle<CASW_Marine> m_hDeployer;
	CNetworkVar(bool, m_bAssembled);
	CNetworkVar(bool, m_bIsInUse);
	CNetworkVar(float, m_fAssembleProgress);
	CNetworkVar(int, m_iAmmo);
	CNetworkVar(bool, m_bSkillMarineHelping);
	float m_fSkillMarineHelping;
	float m_fDamageScale;

	virtual void OnFiredShot();
	int GetAmmo() { return m_iAmmo; }
	void SetAmmo( int iAmmo ) { m_iAmmo = iAmmo; }

	// IASW_Server_Usable_Entity implementation
	virtual CBaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(CBaseEntity *pUser);
	virtual void ActivateUseIcon(CASW_Player* pPlayer);
	virtual void MarineUsing(CASW_Marine* pMarine, float deltatime);
	virtual void MarineStartedUsing(CASW_Marine* pMarine);
	virtual void MarineStoppedUsing(CASW_Marine* pMarine);
	virtual bool NeedsLOSCheck() { return true; }

	virtual int OnTakeDamage( const CTakeDamageInfo &info );
	virtual void Event_Killed( const CTakeDamageInfo &info );
};


#endif /* ASW_SENTRY_BASE_H */