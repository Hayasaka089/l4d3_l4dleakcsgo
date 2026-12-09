#ifndef _INCLUDED_C_ASW_EGG_H
#define _INCLUDED_C_ASW_EGG_H

#include "iasw_client_aim_target.h"

class CNewParticleEffect;

class C_ASW_Egg : public C_BaseAnimating, public IASW_Client_Aim_Target
{
public:
	DECLARE_CLASS( C_ASW_Egg, C_BaseAnimating );
	DECLARE_CLIENTCLASS();

					C_ASW_Egg();
	virtual			~C_ASW_Egg();

	// aim target interface
	C_BaseEntity* GetEntity() { return this; }
	virtual float GetRadius() { return 20; }
	virtual bool IsAimTarget() { return true; }
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming) { return WorldSpaceCenter(); }

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void UpdateFireEmitters();
	virtual void UpdateOnRemove();
	bool m_bClientOnFire;
	CNetworkVar(bool, m_bOnFire);
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	float m_fEggAwake;	// controls green lines on the outside

private:
	C_ASW_Egg( const C_ASW_Egg & ); // not defined, not accessible
};

extern CUtlVector<IASW_Client_Aim_Target*> g_ClientAimTargets;

#endif // _INCLUDED_C_ASW_EGG_H