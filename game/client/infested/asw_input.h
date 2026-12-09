#ifndef _INCLUDED_ASW_INPUT_H
#define _INCLUDED_ASW_INPUT_H
#ifdef _WIN32
#pragma once
#endif

#include "input.h"

extern bool MarineBusy();

class CASW_Player;
class IASW_Client_Aim_Target;

// storing autoaim data for debug visualisation
void ASW_StoreLineCircle(int index, float alien_x, float alien_y, float alien_radius, float marine_x, float marine_y, Vector2D LineDir, int iCol);
void ASW_GetLineCircle(int index, float &alien_x, float &alien_y, float &alien_radius, float &marine_x, float &marine_y, Vector2D &LineDir, int &iCol);
void ASW_StoreClearAll();

bool MarineControllingTurret();

bool HUDTraceToWorld(float screenx, float screeny, Vector &HitLocation, bool bUseMarineHull=false);
C_BaseEntity* HUDToWorld(float screenx, float screeny,
	Vector &HitLocation, Vector &HitNormal, Vector &TraceDirection, bool &bHit, IASW_Client_Aim_Target* &pAutoAimEnt, bool bPreferFlatAiming=false);
void RoundToPixel(Vector &vecPos);
void SmoothTurningYaw(CASW_Player *pPlayer, float &yaw);
void SmoothJoypadYaw(CASW_Player *pPlayer, float &yaw);

bool MarineBusy();
bool PlayerDriving();
void ASW_UpdateJoypadCodes();

// finding key names (uses joypad binds in joypad mode, translates names)
const char* ASW_FindKeyBoundTo(const char *binding);
const char* MakeHumanReadable(const char *key);

bool ASW_TryGroundShooting();
void ASW_AdjustViewAngleForGroundShooting(QAngle &viewangles);

//-----------------------------------------------------------------------------
// Purpose: ASW Input interface
//-----------------------------------------------------------------------------
class CASWInput : public CInput
{
public:
	CASWInput();

	virtual void		ASW_GetWindowCenter( int&x, int& y )	{ GetWindowCenter(x, y); }
	virtual void		GetSimulatedFullscreenMousePos( int *mx, int *my, int *unclampedx = 0, int *unclampedy = 0 );
	void				TurnTowardMouse(QAngle& viewangles);	// asw	
	void				TurnTowardJoypad(QAngle& viewangles);	// asw	
	bool				IsAttacking();
	virtual void		ControllerMove( float frametime, CUserCmd *cmd );

	int m_LastMouseX, m_LastMouseY;
	EHANDLE m_hLastMarine;
	bool m_bDontTurnMarine;	// set when changing marines, so we don't turn them until the cursor moves
	float m_fJoypadPitch;
	float m_fJoypadYaw;

	virtual float		ASW_GetCameraPitch();
	virtual float		ASW_GetCameraYaw();
	virtual float		ASW_GetCameraDist();
	virtual int ASW_GetOrderingMarine() { return m_iOrderingMarine; }	// ent index of the current marine we're ordering around
	virtual void ASW_SetOrderingMarine(int iMarineEntIndex) { m_iOrderingMarine = iMarineEntIndex; }


	// asw_in_camera.cpp:
	virtual void CAM_Think( void );
	virtual void CAM_ToThirdPerson( void );
	virtual void CAM_ToFirstPerson( void );
	virtual void CAM_StartMouseMove( void );
	virtual void CAM_StartDistance( void );
	virtual void Init_Camera( void );

	// asw_in_mouse.cpp:
	virtual void ActivateMouse( void );
	virtual void ResetMouse( void );
	virtual void AccumulateMouse( void );
	virtual void ApplyMouse( QAngle& viewangles, CUserCmd *cmd, float mouse_x, float mouse_y );

	// asw_in_main.cpp:
	virtual int KeyEvent( int down, ButtonCode_t code, const char *pszCurrentBinding );
	virtual void ExtraMouseSample( float frametime, bool active );
	virtual void CreateMove ( int sequence_number, float input_sample_frametime, bool active );
	virtual void Init_All( void );

private:
	float		m_fCurrentCameraPitch;

	virtual bool			ASWWriteVehicleMessage( bf_write *buf );	

	int m_iOrderingMarine;	// entindex of marine we're ordering around
};

extern CASWInput *ASWInput();

#endif // _INCLUDED_ASW_INPUT_H