#ifndef _DEFINED_ASW_GRENADE_CLUSTER_H
#define _DEFINED_ASW_GRENADE_CLUSTER_H
#pragma once

#include "asw_grenade_vindicator.h"

class CASW_Grenade_Cluster : public CASW_Grenade_Vindicator
{
public:
	DECLARE_CLASS( CASW_Grenade_Cluster, CASW_Grenade_Vindicator );

#if !defined( CLIENT_DLL )
	DECLARE_DATADESC();
#endif
				
	virtual void Spawn();
	virtual void Detonate();
	virtual void Precache();
	virtual void CheckNearbyDrones();
	virtual void SetFuseLength(float fSeconds);
	static CASW_Grenade_Cluster *Cluster_Grenade_Create( int iDamage, float fRadius, int iClusters, const Vector &position, const QAngle &angles, const Vector &velocity, const AngularImpulse &angVelocity, CBaseEntity *pOwner );	
	virtual float GetEarliestAOEDetonationTime();
	virtual void SetClusters(int iClusters, bool bMaster = false);

	float m_fDetonateTime;
	float m_fEarliestAOEDetonationTime;
};


#endif // _DEFINED_ASW_GRENADE_VINDICATOR_H
