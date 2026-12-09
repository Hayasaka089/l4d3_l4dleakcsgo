#ifndef _INCLUDED_ASW_CLIENT_AIM_TARGET_H
#define _INCLUDED_ASW_CLIENT_AIM_TARGET_H

abstract_class IASW_Client_Aim_Target
{
public:	
	virtual C_BaseEntity* GetEntity() = 0;
	virtual float GetRadius() = 0;
	virtual bool IsAimTarget() = 0;
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming=false) = 0;
};

#endif // _INCLUDED_ASW_CLIENT_AIM_TARGET_H