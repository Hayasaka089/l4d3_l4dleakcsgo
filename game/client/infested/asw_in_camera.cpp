#include "cbase.h"
#include "asw_util_shared.h"
#include "c_asw_camera_volume.h"
#include "c_asw_marine.h"
#include "c_asw_player.h"
#include "asw_input.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// asw camera settings (removed static)
ConVar asw_cam_override("asw_cam_override", "0", FCVAR_CHEAT );
ConVar asw_cam_mode("asw_cam_mode", "0", FCVAR_ARCHIVE );		// 0 = normal   1 = top down  2 = close up
ConVar asw_vehicle_cam_height( "asw_vehicle_cam_height", "0", FCVAR_ARCHIVE );
ConVar asw_vehicle_cam_pitch( "asw_vehicle_cam_pitch", "45", FCVAR_ARCHIVE );
ConVar asw_vehicle_cam_dist( "asw_vehicle_cam_dist", "412", FCVAR_ARCHIVE );

static ConVar asw_cam_pitch_rate( "asw_cam_pitch_rate", "1000", FCVAR_ARCHIVE ); // asw setting

// ASWTODO - allow thirdperson but cheat protect first person
//static ConCommand thirdperson( "thirdperson", ::CAM_ToThirdPerson, "Switch to thirdperson camera." );
//static ConCommand firstperson( "firstperson", ::CAM_ToFirstPerson, "Switch to firstperson camera.", FCVAR_CHEAT );


extern kbutton_t in_zoom;
extern ConVar asw_hide_local_marine;
extern ConVar cam_idealyaw;
extern ConVar cam_idealpitch;
extern ConVar cam_idealdist;
extern ConVar cam_command;
extern ConVar sv_cheats;

#define	DIST	 2

float CASWInput::ASW_GetCameraPitch()
{
	return m_fCurrentCameraPitch;
}

float CASWInput::ASW_GetCameraYaw()
{
	if (asw_cam_override.GetBool())
		return cam_idealyaw.GetFloat();
	return 90.0f;
}

float CASWInput::ASW_GetCameraDist()
{
	if (asw_cam_override.GetBool())
		return cam_idealdist.GetFloat();

	if (in_zoom.GetPerUser().state& 1)
		return 100.0f;

	return 412.0f;
}

extern void UpdateOrderArrow();

void CASWInput::CAM_Think( void )
{
	Assert( engine->IsLocalPlayerResolvable() );

	UpdateOrderArrow();	// update the arrow direction if we're in the middle of ordering a marine (see in_main.cpp)

	switch( GetPerUser().m_nCamCommand )
	{
	case CAM_COMMAND_TOTHIRDPERSON:
		CAM_ToThirdPerson();
		break;

	case CAM_COMMAND_TOFIRSTPERSON:
		CAM_ToFirstPerson();
		break;

	case CAM_COMMAND_NONE:
	default:
		break;
	}

	if( !GetPerUser().m_fCameraInThirdPerson )
		return;

	// smoothly blend the current camera pitch to the desired
	float fDesiredPitch = cam_idealpitch.GetFloat();
	if (!asw_cam_override.GetBool())
	{
		if (asw_cam_mode.GetInt() == 0)
			fDesiredPitch = 60;
		else if (asw_cam_mode.GetInt() == 1)
			fDesiredPitch = 90;
		else
			fDesiredPitch = 60;
	}
	// make the camera top down if the marine is inside a camera control volume
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		float fCameraVolumePitch = C_ASW_Camera_Volume::IsPointInCameraVolume(pPlayer->GetMarine()->GetAbsOrigin());
		if (fCameraVolumePitch != -1)
			fDesiredPitch = fCameraVolumePitch;
	}
	if (m_fCurrentCameraPitch != fDesiredPitch)
	{
		float dt = min( 0.2, gpGlobals->frametime );

		m_fCurrentCameraPitch = ASW_ClampYaw( asw_cam_pitch_rate.GetFloat(), m_fCurrentCameraPitch, fDesiredPitch, dt );
	}

	GetPerUser().m_vecCameraOffset[ PITCH ] = ASW_GetCameraPitch();
	GetPerUser().m_vecCameraOffset[ YAW ]   = ASW_GetCameraYaw();
	GetPerUser().m_vecCameraOffset[ DIST ]  = 0;
}

void CASWInput::CAM_ToThirdPerson(void)
{
	asw_hide_local_marine.SetValue(0);
	CInput::CAM_ToThirdPerson();
}

void CASWInput::CAM_ToFirstPerson(void)
{
	asw_hide_local_marine.SetValue(1);
	CInput::CAM_ToFirstPerson();
}

/*
==============================
CAM_StartMouseMove

==============================
*/
void CASWInput::CAM_StartMouseMove(void)
{
	GetPerUser().m_fCameraMovingWithMouse=false;
	GetPerUser().m_fCameraInterceptingMouse=false;
}

/*
==============================
CAM_StartDistance

routines to start the process of moving the cam in or out 
using the mouse
==============================
*/
void CASWInput::CAM_StartDistance(void)
{
	// asw
	GetPerUser().m_fCameraDistanceMove=false;
	GetPerUser().m_fCameraMovingWithMouse=false;
	GetPerUser().m_fCameraInterceptingMouse=false;
}


/*
==============================
Init_Camera

==============================
*/
void CASWInput::Init_Camera( void )
{
	for ( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		m_PerUser[ i ].m_fCameraInThirdPerson = true;
		m_PerUser[ i ].m_CameraIsOrthographic = false;
		// TODO: make this part of the per user data
		m_fCurrentCameraPitch = false;
	}
}

// asw - sets us up for moving the camera around in demos
void ASWDemoCamera_f()
{
	if (!engine->IsPlayingDemo())
		return;

	engine->ClientCmd("firstperson");
	engine->ClientCmd("asw_hl2_camera 1");
	engine->ClientCmd("asw_controls 0");
}
ConCommand asw_demo_camera("asw_demo_camera", ASWDemoCamera_f);