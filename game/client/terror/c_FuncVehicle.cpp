#include "cbase.h"
#include "c_FuncVehicle.h"
#include "c_baseplayer.h"
#include "in_buttons.h"
#include "tier0/memdbgon.h"

static ConVar cl_func_vehicle_stableview(
    "cl_func_vehicle_stableview", "1", FCVAR_ARCHIVE,
    "Anchor the local func_vehicle driver view to the interpolated platform." );
static CHandle<C_FuncVehicle> s_localDrivenVehicle;

IMPLEMENT_CLIENTCLASS_DT( C_FuncVehicle, DT_FuncVehicle, CFuncVehicle )
RecvPropEHandle( RECVINFO( m_driver ) ), RecvPropVector( RECVINFO( m_driverLocalOrigin ) ),
    RecvPropInt( RECVINFO( m_physicsMode ) ), RecvPropBool( RECVINFO( m_blockWeapons ) ),
    END_RECV_TABLE()

        C_FuncVehicle::C_FuncVehicle()
{
	m_driverLocalOrigin.Init();
	m_physicsMode = 0;
	m_blockWeapons = false;
}

void C_FuncVehicle::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );
	C_BasePlayer *local = C_BasePlayer::GetLocalPlayer();
	if ( local && m_driver.Get() == local )
		s_localDrivenVehicle = this;
	else if ( s_localDrivenVehicle.Get() == this )
		s_localDrivenVehicle = NULL;
}

C_FuncVehicle *C_FuncVehicle::GetLocalDrivenVehicle( C_BasePlayer *player )
{
	if ( !player || !C_BasePlayer::IsLocalPlayer( player ) )
		return NULL;
	C_FuncVehicle *ground = dynamic_cast<C_FuncVehicle *>( player->GetGroundEntity() );
	if ( !ground )
		ground = dynamic_cast<C_FuncVehicle *>( player->GetMoveParent() );
	if ( ground && ground->m_driver.Get() == player )
		s_localDrivenVehicle = ground;
	C_FuncVehicle *vehicle = s_localDrivenVehicle.Get();
	return vehicle && vehicle->m_driver.Get() == player ? vehicle : NULL;
}

bool C_FuncVehicle::BlocksDriverWeapons( C_BasePlayer *player ) const
{
	return m_blockWeapons && m_driver.Get() == player && ( player->GetFlags() & FL_ONTRAIN );
}

bool C_FuncVehicle::GetDriverEyeOrigin( C_BasePlayer *player, Vector &origin )
{
	if ( !cl_func_vehicle_stableview.GetBool() || !player || !C_BasePlayer::IsLocalPlayer( player ) || !player->IsAlive() ||
	     IsDormant() || m_driver.Get() != player || !( player->GetFlags() & FL_ONTRAIN ) ||
	     player->GetObserverMode() != OBS_MODE_NONE || !m_driverLocalOrigin.IsValid() ||
	     m_driverLocalOrigin.LengthSqr() > 2048.0f * 2048.0f )
		return false;
	// The server captures feet in platform space only when control starts. Reuse
	// the interpolated brush transform instead of the corrected predicted feet.
	Vector feet;
	VectorTransform( m_driverLocalOrigin, EntityToWorldTransform(), feet );
	Vector target = feet + player->GetViewOffset();
	if ( !target.IsValid() )
		return false;
	origin = target;
	return true;
}
