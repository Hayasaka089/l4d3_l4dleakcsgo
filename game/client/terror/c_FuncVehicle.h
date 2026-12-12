#ifndef TERROR_CLIENT_FUNCVEHICLE_H
#define TERROR_CLIENT_FUNCVEHICLE_H
#pragma once
#include "c_baseentity.h"

class C_BasePlayer;
class C_FuncVehicle : public C_BaseEntity
{
  public:
	DECLARE_CLASS( C_FuncVehicle, C_BaseEntity );
	DECLARE_CLIENTCLASS();
	C_FuncVehicle();
	void OnDataChanged( DataUpdateType_t updateType );
	static C_FuncVehicle *GetLocalDrivenVehicle( C_BasePlayer *player );
	bool BlocksDriverWeapons( C_BasePlayer *player ) const;
	bool IsDriver( C_BasePlayer *player ) const { return m_driver.Get() == player; }
	bool IsBaseTrain() const
	{
		return true;
	}

	bool GetDriverEyeOrigin( C_BasePlayer *player, Vector &origin );

  private:
	CHandle<C_BasePlayer> m_driver;
	Vector m_driverLocalOrigin;
	int m_physicsMode;
	bool m_blockWeapons;
};
#endif
