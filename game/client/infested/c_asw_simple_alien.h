#ifndef _INCLUDED_C_ASW_SIMPLE_ALIEN_H
#define _INCLUDED_C_ASW_SIMPLE_ALIEN_H

#include "iasw_client_aim_target.h"

class C_ASW_Simple_Alien : public C_BaseAnimating, public IASW_Client_Aim_Target
{
public:
	DECLARE_CLASS( C_ASW_Simple_Alien, C_BaseAnimating );
	DECLARE_CLIENTCLASS();

					C_ASW_Simple_Alien();
	virtual			~C_ASW_Simple_Alien();

	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	void MarineStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	surfacedata_t* GetGroundSurface();
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	virtual void DoAlienFootstep( Vector &vecOrigin, float fvol );	

	C_BaseAnimating * BecomeRagdollOnClient( void );
	void PostDataUpdate( DataUpdateType_t updateType );

	bool m_bStepSideLeft;

	// aim target interface
	C_BaseEntity* GetEntity() { return this; }
	virtual float GetRadius() { return 23; }
	virtual bool IsAimTarget() { return true; }
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming);

	// custom shadow
	virtual bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;

	int m_nLastSetModel;
	virtual void ClientThink();
	Vector m_vecLastRenderedPos;
	virtual int DrawModel( int flags );

private:
	C_ASW_Simple_Alien( const C_ASW_Simple_Alien & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_SIMPLE_ALIEN_H */