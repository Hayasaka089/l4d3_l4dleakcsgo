#ifndef _INCLUDED_C_ASW_ALIEN_H
#define _INCLUDED_C_ASW_ALIEN_H

#include "c_ai_basenpc.h"
#include "iasw_client_aim_target.h"

class CNewParticleEffect;

class C_ASW_Alien : public C_AI_BaseNPC, public IASW_Client_Aim_Target
{
public:
	DECLARE_CLASS( C_ASW_Alien, C_AI_BaseNPC );
	DECLARE_CLIENTCLASS();

					C_ASW_Alien();
	virtual			~C_ASW_Alien();
		
	virtual void PostDataUpdate( DataUpdateType_t updateType );

	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	bool m_bGibber;

	// footsteps
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	void MarineStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	surfacedata_t* GetGroundSurface();
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	virtual void DoAlienFootstep( Vector &vecOrigin, float fvol );	
	bool m_bStepSideLeft;

	// stun
	CNetworkVar(bool, m_bElectroStunned);
	float m_fLastElectroStunEffect;

	// fire
	CNetworkVar(bool, m_bOnFire);
	bool m_bClientOnFire;
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	virtual void UpdateFireEmitters();
	virtual void UpdateOnRemove();

	// aim target interface
	C_BaseEntity* GetEntity() { return this; }
	virtual float GetRadius() { return 23; }
	virtual bool IsAimTarget() { return true; }
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming) { return m_vecLastRenderedPos; }

	// custom shadow
	virtual bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;
	ShadowType_t ShadowCastType();
	void GetShadowFromFlashlight(Vector &vecDir, float &fContribution) const;
	float m_fLastCustomContribution;
	Vector m_vecLastCustomDir;
	int m_iLastCustomFrame;

	int m_nLastSetModel;
	virtual void ASWUpdateClientSideAnimation();
	virtual void ClientThink();

	// storing our location for autoaim
	virtual int DrawModel( int flags );
	Vector m_vecLastRenderedPos;

private:
	C_ASW_Alien( const C_ASW_Alien & ); // not defined, not accessible
};

extern CUtlVector<IASW_Client_Aim_Target*> g_ClientAimTargets;

#endif /* _INCLUDED_C_ASW_ALIEN_H */