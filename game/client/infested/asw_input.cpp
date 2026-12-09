#include "cbase.h"
#include "asw_input.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_alien.h"
#include "c_asw_weapon.h"
#include "asw_util_shared.h"
#include "asw_vgui_info_message.h"
#include "fx.h"
#include "idebugoverlaypanel.h"
#include "engine/ivdebugoverlay.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "asw_shareddefs.h"
#include "tier0/vprof.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>
#include "input.h"
#include "inputsystem/iinputsystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_controls;
ConVar asw_marine_linear_turn_rate("asw_marine_linear_turn_rate", "600", FCVAR_CHEAT, "Linear turning rate of the marine (used as minimum when fractional turning is employed)");
ConVar asw_marine_fraction_turn_scale("asw_marine_fraction_turn_scale", "0", FCVAR_CHEAT, "Scale for the fractional marine turning (large turns)");

ConVar asw_marine_turn_firing_fraction("asw_marine_turn_firing_fraction", "0.6", FCVAR_CHEAT, "Fractional turning value while firing, if using asw_marine_fraction_turn_scale");
ConVar asw_marine_turn_normal_fraction("asw_marine_turn_normal_fraction", "0.9", FCVAR_CHEAT, "Fractional turning value if using asw_marine_fraction_turn_scale");

extern ConVar asw_DebugAutoAim;
extern ConVar in_forceuser;
extern int g_asw_iPlayerListOpen;

EHANDLE g_hMouseOverEntity = NULL;
Vector g_vecWorldCursorPos = Vector(0,0,0);


//-----------------------------------------------------------------------------
// Purpose: ASW Input interface
//-----------------------------------------------------------------------------
static CASWInput g_Input;

// Expose this interface
IInput *input = ( IInput * )&g_Input;

CASWInput *ASWInput() 
{ 
	return &g_Input;
}



void GetVGUICursorPos( int& x, int& y );

#define ASW_NUM_HUMAN_READABLE 5
static char const *s_HumanKeynames[ASW_NUM_HUMAN_READABLE][2]={
	{"MWHEELUP", "#asw_mouse_wheel_up"},
	{"MWHEELDOWN", "#asw_mouse_wheel_down"},
	{"MOUSE1", "#asw_mouse1"},
	{"MOUSE2", "#asw_mouse2"},
	{"MOUSE3", "#asw_mouse3"},
};

// human readable names for xbox 360 controller buttons under windows
#define ASW_NUM_360_READABLE 24
static char const *s_360Keynames[ASW_NUM_360_READABLE][2]={
	{"JOY1", "#asw_360_a"},
	{"JOY2", "#asw_360_b"},
	{"JOY3", "#asw_360_x"},
	{"JOY4", "#asw_360_y"},
	{"AUX5", "#asw_360_left_bumper"},
	{"AUX6", "#asw_360_right_bumper"},
	{"AUX7", "#asw_360_back"},
	{"AUX8", "#asw_360_start"},
	{"AUX9", "#asw_360_left_stick_in"},
	{"AUX10", "#asw_360_right_stick_in"},
	{"AUX29", "#asw_360_dpad_up"},
	{"AUX30", "#asw_360_dpad_right"},
	{"AUX31", "#asw_360_dpad_down"},
	{"AUX32", "#asw_360_dpad_left"},
	{"Z AXIS NEG", "#asw_360_right_trigger"},
	{"Z AXIS POS", "#asw_360_left_trigger"},
	{"X AXIS POS", "#asw_360_left_stick_right"},
	{"X AXIS NEG", "#asw_360_left_stick_left"},
	{"Y AXIS POS", "#asw_360_left_stick_down"},
	{"Y AXIS NEG", "#asw_360_left_stick_up"},
	{"U AXIS POS", "#asw_360_right_stick_right"},
	{"U AXIS NEG", "#asw_360_right_stick_left"},
	{"R AXIS POS", "#asw_360_right_stick_down"},
	{"R AXIS NEG", "#asw_360_right_stick_up"},
};

#define ASW_NUM_STORES 25
static float StoreAlienPosX[ASW_NUM_STORES];
static float StoreAlienPosY[ASW_NUM_STORES];
static float StoreAlienRadius[ASW_NUM_STORES];
static float StoreMarinePosX[ASW_NUM_STORES];
static float StoreMarinePosY[ASW_NUM_STORES];
static Vector2D StoreLineDir[ASW_NUM_STORES];
static int StoreCol[ASW_NUM_STORES];
void ASW_StoreLineCircle(int index, float alien_x, float alien_y, float alien_radius, float marine_x, float marine_y, Vector2D LineDir, int iCol)
{
	if (index >= ASW_NUM_STORES)
		return;

	StoreAlienPosX[index] = alien_x;
	StoreAlienPosY[index] = alien_y;
	StoreAlienRadius[index] = alien_radius;
	StoreMarinePosX[index] = marine_x;
	StoreMarinePosY[index] = marine_y;
	StoreLineDir[index] = LineDir;
	StoreCol[index] = iCol;
}
void ASW_GetLineCircle(int index, float &alien_x, float &alien_y, float &alien_radius, float &marine_x, float &marine_y, Vector2D &LineDir, int &iCol)
{
	if (index >= ASW_NUM_STORES)
		return;

	alien_x = StoreAlienPosX[index];
	alien_y = StoreAlienPosY[index];
	alien_radius = StoreAlienRadius[index];
	marine_x = StoreMarinePosX[index];
	marine_y = StoreMarinePosY[index];
	LineDir = StoreLineDir[index];
	iCol = StoreCol[index];
}
void ASW_StoreClearAll()
{
	for (int index=0;index<ASW_NUM_STORES;index++)
	{
		StoreAlienPosX[index] = 0;
		StoreAlienPosY[index] = 0;
		StoreAlienRadius[index] = 0;
		StoreMarinePosX[index] = 0;
		StoreMarinePosY[index] = 0;
		StoreLineDir[index] = Vector2D(0,0);
	}
}

// asw
bool MarineControllingTurret()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	return (pPlayer && pPlayer->GetMarine() && pPlayer->GetMarine()->IsControllingTurret());
}

#define PI 3.14159265358979
#define ASW_SIGHT_RANGE_SQR 1048576			// 1024 squared
#define ASW_MARINE_HULL_MINS Vector(-13, -13, 0)
#define ASW_MARINE_HULL_MAXS Vector(13, 13, 72)

bool ValidOrderingSurface(const trace_t &tr)
{
	if (!Q_strcmp("TOOLS/TOOLSNOLIGHT", tr.surface.name))
		return false;

	// check marine hull can fit in this spot
	Ray_t ray;
	trace_t pm;
	ray.Init( tr.endpos, tr.endpos, ASW_MARINE_HULL_MINS, ASW_MARINE_HULL_MAXS );
	UTIL_TraceRay( ray, MASK_PLAYERSOLID, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &pm );
	if ( (pm.contents & MASK_PLAYERSOLID) && pm.m_pEnt )
	{
		return false;
	}

	return true;
};

// trace used by marine ordering - skips over toolsnolight and clip brushes, etc
bool HUDTraceToWorld(float screenx, float screeny, Vector &HitLocation, bool bUseMarineHull)
{
	Vector X, Y, Z, projected;	
	Vector traceEnd;
	Vector CameraLocation;
	Vector CamResult, TraceDirection;
	QAngle CameraAngle;
	HitLocation.Init(0,0,0);

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return false;

	int omx, omy;
	UTIL_ASW_GetCameraLocation(pPlayer, CameraLocation, CameraAngle, omx, omy, false);

	float fRatio = float( ScreenHeight() ) / float( ScreenWidth() );
	AngleVectors(CameraAngle, &X, &Y, &Z);
	float FOVAngle = pPlayer->GetFOV();
	projected = X 
				- tanf(FOVAngle*PI/180*0.5) * 2 * Y * (screenx) * ( 0.75f / fRatio )
		          + tanf(FOVAngle*PI/180*0.5) * 2 * Z * (screeny) * 0.75f;

	TraceDirection = projected;
	TraceDirection.NormalizeInPlace();
	Vector traceStart = CameraLocation;
	traceEnd = traceStart + TraceDirection * 3000;

	if (bUseMarineHull)
	{
		// do a trace into the world to see what we've pointing directly at		
		Ray_t ray2;
		trace_t tr;
		ray2.Init( traceStart, traceEnd, ASW_MARINE_HULL_MINS, ASW_MARINE_HULL_MAXS );
		UTIL_TraceRay( ray2, MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr );
		if ( tr.fraction >= 1.0f )
			return false;

		bool bValidSurface = ValidOrderingSurface(tr);

		HitLocation = tr.endpos;

		if (!bValidSurface)
		{
			// trace down from above the hitlocation with a marine hull
			Ray_t ray;
			trace_t pm;
			ray.Init( HitLocation + Vector(0, 0, 40), HitLocation, ASW_MARINE_HULL_MINS, ASW_MARINE_HULL_MAXS );
			UTIL_TraceRay( ray, MASK_PLAYERSOLID, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &pm );
			if ( pm.startsolid || pm.fraction < 0.01f )
			{
				return false;
			}
			HitLocation = pm.endpos;
			//Msg("Using raised pos\n");
		}
		else
		{
			// trace down in-case this spot is in the air
			Ray_t ray;
			trace_t pm;
			ray.Init( HitLocation, HitLocation - Vector(0, 0, 2200), ASW_MARINE_HULL_MINS, ASW_MARINE_HULL_MAXS );
			UTIL_TraceRay( ray, MASK_PLAYERSOLID, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &pm );		
			if (pm.startsolid)
			{
				return false;
			}
			else
			{
				HitLocation = pm.endpos;
			}
		}
	}
	else
	{
		// do a trace into the world to see what we've pointing directly at
		trace_t tr;
		UTIL_TraceLine(traceStart, traceEnd, MASK_SOLID_BRUSHONLY, pPlayer, COLLISION_GROUP_NONE, &tr);
		if ( tr.fraction >= 1.0f )
			return false;
		// if we hit tools no light texture, retrace through it

		bool bValidSurface = ValidOrderingSurface(tr);
		//int iRetrace = 4;

		HitLocation = CameraLocation + tr.fraction * 3000 * TraceDirection;

		return bValidSurface;
	}

	// Note: disabled this code that repeatedly retraces through bad surfaces
	/*
	while (!bValidSurface && iRetrace > 0)
	{
		traceStart = tr.endpos + TraceDirection * 2;		
		traceEnd = traceStart + TraceDirection * 3000;
		UTIL_TraceLine(traceStart, traceEnd, MASK_SOLID_BRUSHONLY, pPlayer, COLLISION_GROUP_NONE, &tr);
		if ( tr.fraction >= 1.0f )
			return false;
		HitLocation = traceStart + tr.fraction * 3000 * TraceDirection;
		bValidSurface = ValidOrderingSurface(tr);
		iRetrace--;
	}*/
	
	//Msg("trace hit %s flags %d surfaceprops %d\n", tr.surface.name, tr.surface.flags, tr.surface.surfaceProps);

	//FX_MicroExplosion(HitLocation, Vector(0,0,1));
	return true;
}


// Finds the world location we should be aiming at, given the XY coords of our mouse cursor
C_BaseEntity* HUDToWorld(float screenx, float screeny,
	Vector &HitLocation, Vector &HitNormal, Vector &TraceDirection, bool &bHit, IASW_Client_Aim_Target* &pAutoAimEnt,
	bool bPreferFlatAiming)
{
	Vector X, Y, Z, projected;	
	Vector traceEnd;
	Vector CameraLocation;
	Vector CamResult;
	QAngle CameraAngle;

	bHit = false;
	HitLocation.Init(0,0,0);

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return NULL;

	int omx, omy;
	UTIL_ASW_GetCameraLocation(pPlayer, CameraLocation, CameraAngle, omx, omy, false);

	float fRatio = float( ScreenHeight() ) / float( ScreenWidth() );
	AngleVectors(CameraAngle, &X, &Y, &Z);
	float FOVAngle = pPlayer->GetFOV();
	projected = X 
				- tanf(FOVAngle*PI/180*0.5) * 2 * Y * (screenx) * ( 0.75f / fRatio )
		          + tanf(FOVAngle*PI/180*0.5) * 2 * Z * (screeny) *  0.75f;
 
	TraceDirection = projected;
	TraceDirection.NormalizeInPlace();
	traceEnd = CameraLocation + TraceDirection * 3000;

	C_ASW_Marine* pMarine = pPlayer->GetMarine();

	// do a trace into the world to see what we've pointing directly at
	trace_t tr;
	UTIL_TraceLine(CameraLocation, traceEnd, MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_NONE, &tr);
	if ( tr.fraction >= 1.0f )
		return NULL;
	bHit = true;
	HitLocation = CameraLocation + tr.fraction * 3000 * TraceDirection;
	HitLocation.z = 0;

	if (!pMarine)
	{
		// no marine, just use the trace spot
		return NULL;
	}
	
	// our source firing point
	//Vector vecMarineForward, vecMarineRight, vecMarineUp, vecWeaponPos;
	//vecWeaponPos = pMarine->GetRenderOrigin();
	//AngleVectors( pMarine->GetAbsAngles(), &vecMarineForward, &vecMarineRight, &vecMarineUp );
	//vecWeaponPos += vecMarineForward * 25			// argh, hardcode the hacked gun pos - make sure it matches the one in asw_marine!
					//+ vecMarineRight * 4 
					//+ vecMarineUp * 55;

	//pMarine->m_vecLastRenderedPos = pMarine->GetNetworkOrigin(); //GetRenderOrigin();

	Vector vecWeaponPos = pMarine->m_vecLastRenderedPos + Vector(0,0,55); // bad hardcoded gun height!
	//Vector vecWeaponPos = pMarine->Weapon_ShootPosition();
	float fFloorZ = vecWeaponPos.z;	// normally aim flat

	// if we're clicking right on something
	IASW_Client_Aim_Target* pBestAlien = NULL;
	Vector MarineScreenPos, AlienScreenPos, BestAlienScreenPos;	
	if (tr.m_pEnt && tr.m_pEnt!=pMarine)
	{
		// store if we're clicking right on an aim target
		IASW_Client_Aim_Target* pPossibleAimEnt = dynamic_cast<IASW_Client_Aim_Target*>(tr.m_pEnt);
		if (pPossibleAimEnt && pPossibleAimEnt->IsAimTarget())
		{
			pBestAlien = pPossibleAimEnt;
			debugoverlay->ScreenPosition( pBestAlien->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming), BestAlienScreenPos );	// tr.m_pEnt->WorldSpaceCenter()			
			if (asw_DebugAutoAim.GetBool())
				debugoverlay->AddLineOverlay(pBestAlien->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming), pBestAlien->GetAimTargetPos(vecWeaponPos) + Vector(0,0,10),
					0, 255, 0, true, 0.01f);
		}
	}

	// go through possible aim targets and see if we're pointing the cursor in the direction of any	
	float best_d = -1;
	debugoverlay->ScreenPosition( vecWeaponPos, MarineScreenPos );	// asw should be hacked gun pos?
	Vector mins, maxs, corner;
	if (asw_DebugAutoAim.GetBool())
		ASW_StoreClearAll();
	if (!pBestAlien)		// if we don't already have an ideal aim target from above, do the loop
	{
		int iStoreNum = 0;		
		for (int i=0;i<g_ClientAimTargets.Count();i++)
		{			
			C_BaseEntity *pEnt = g_ClientAimTargets[i]->GetEntity();
			if (!pEnt || !g_ClientAimTargets[i]->IsAimTarget())
				continue;
			// check it isn't attached to our marine (infesting parasites)
			if (pEnt->GetMoveParent() == pMarine)
				continue;
			// check he's in range
			Vector vecAlienPos = g_ClientAimTargets[i]->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming); //pEnt->WorldSpaceCenter();
			if (vecAlienPos.DistToSqr(vecWeaponPos) > ASW_SIGHT_RANGE_SQR)
				continue;
			debugoverlay->ScreenPosition( vecAlienPos, AlienScreenPos );

			Vector AlienEdgeScreenPos;
			debugoverlay->ScreenPosition( vecAlienPos + Vector(g_ClientAimTargets[i]->GetRadius(), 0, 0), AlienEdgeScreenPos);
			float alien_radius = (AlienScreenPos - AlienEdgeScreenPos).Length2D();
			if (alien_radius <= 0)
				continue;

			float intersect1, intersect2;
			Vector2D LineDir(omx - MarineScreenPos.x, omy - MarineScreenPos.y);
			LineDir.NormalizeInPlace();	
			
			if (asw_DebugAutoAim.GetBool())
			{
				char buffer[255];
				sprintf(buffer, "r=%f aim=%d\n", alien_radius, pEnt->GetFlags() & FL_AIMTARGET);
				debugoverlay->AddTextOverlay(vecAlienPos, 0, 0.01f, buffer);
			}
			
			if (ASW_LineCircleIntersection(Vector2D(AlienScreenPos.x, AlienScreenPos.y),	// center
										alien_radius,									// radius
										Vector2D(MarineScreenPos.x, MarineScreenPos.y),	// line start
										LineDir,										// line direction
										&intersect1, &intersect2))
			{
				if (asw_DebugAutoAim.GetBool())
					ASW_StoreLineCircle(iStoreNum++, AlienScreenPos.x, AlienScreenPos.y, alien_radius, MarineScreenPos.x, MarineScreenPos.y, LineDir, 1);
				// midpoint of intersection is closest to circle center
				float midintersect = (intersect1 + intersect2) * 0.5f;
				if (midintersect > 0)
				{
					Vector2D Midpoint = Vector2D(MarineScreenPos.x, MarineScreenPos.y) + LineDir * midintersect;
					Midpoint -= Vector2D(AlienScreenPos.x, AlienScreenPos.y);
					// use how near we are to the center to prioritise aim target
					float dist = Midpoint.LengthSqr();
					if (dist < best_d || best_d == -1)
					{
						// check we have LOS to the target
						CTraceFilterLOS traceFilter( pMarine, COLLISION_GROUP_NONE );
						trace_t tr2;
						UTIL_TraceLine( vecWeaponPos, g_ClientAimTargets[i]->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming), MASK_OPAQUE, &traceFilter, &tr2 );
						bool bHasLOS = (!tr2.startsolid && (tr2.fraction >= 1.0 || tr2.m_pEnt == pEnt));
						if ( !bHasLOS )
						{
							dist += 50.0f;		// bias against aliens that we don't have LOS to - we'll only aim up/down at them if we have no other valid targets
						}

						if (dist < best_d || best_d == -1)
						{
							best_d = dist;
							pBestAlien = g_ClientAimTargets[i];
							BestAlienScreenPos = AlienScreenPos;
						}
					}
				}
			}
			else
			{
				if (asw_DebugAutoAim.GetBool())
					ASW_StoreLineCircle(iStoreNum++, AlienScreenPos.x, AlienScreenPos.y, alien_radius, MarineScreenPos.x, MarineScreenPos.y, LineDir, 0);
			}
		}
	}
	// we found something to aim at
	if (pBestAlien)
	{
		if (asw_DebugAutoAim.GetBool())
			debugoverlay->AddLineOverlay(pBestAlien->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming), pBestAlien->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming) + Vector(10,10,1),
				0, 0, 255, true, 0.01f);

		// set our floor height appropriately
		Vector2D alien_diff(BestAlienScreenPos.x - MarineScreenPos.x, BestAlienScreenPos.y - MarineScreenPos.y);
		Vector2D crosshair_diff(omx - MarineScreenPos.x, omy - MarineScreenPos.y);
		float alien_distance = alien_diff.Length();
		float crosshair_distance = crosshair_diff.Length();	
		if (alien_distance != 0)
		{			
			float zdiff = (pBestAlien->GetAimTargetPos(vecWeaponPos, bPreferFlatAiming).z - fFloorZ);
			float zchange = zdiff * (crosshair_distance / alien_distance);			
			fFloorZ +=  zchange;
		}
		pAutoAimEnt = pBestAlien;
	}

	// calculate where our trace direction intersects with a simulated floor
	Vector vecFlatAim;
	float trace_dist_to_ground = 0;
	if (TraceDirection.z != 0)
	{
		pPlayer->SmoothAimingFloorZ(fFloorZ);
		trace_dist_to_ground = -(CameraLocation.z - fFloorZ) / TraceDirection.z;
		vecFlatAim = CameraLocation + TraceDirection * trace_dist_to_ground;
		HitLocation = vecFlatAim;
		bHit = true;
		return NULL;
	}
	
	// fall back to a simple trace into the world, reporting the collision point
	UTIL_TraceLine(CameraLocation, traceEnd, MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_NONE, &tr);
	if ( tr.fraction >= 1.0f )
		return NULL;
	bHit = true;
	HitLocation = CameraLocation + tr.fraction * 3000 * TraceDirection;
	HitLocation.z = 0;	

	return NULL;
}

// rounds world coordinate to a screen pixel
//    works by tracing from the camera to the position as a screen coordinate
void RoundToPixel(Vector &vecPos)
{
	Vector vecScreenPos;
	debugoverlay->ScreenPosition(vecPos, vecScreenPos);
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;

	QAngle CameraAngle;
	Vector CamResult;
	::input->CAM_GetCameraOffset( CamResult );
	CameraAngle[ PITCH ] = CamResult[ PITCH ];
	CameraAngle[ YAW ] = CamResult[ YAW ];
	CameraAngle[ ROLL ] = 0;

	float fRatio = float( ScreenHeight() ) / float( ScreenWidth() );
	Vector CameraLocation = pPlayer->m_vecLastCameraPosition;
	Vector X, Y, Z;
	AngleVectors(CameraAngle, &X, &Y, &Z);
	float FOVAngle = pPlayer->GetFOV();
	Vector projected = X 
				- tanf(FOVAngle*PI/180*0.5) * 2 * Y * (vecScreenPos.x) * ( 0.75f / fRatio )
		          + tanf(FOVAngle*PI/180*0.5) * 2 * Z * (vecScreenPos.y) * 0.75f;

	projected.NormalizeInPlace();
	
	float trace_dist_to_ground = 0;
	if (projected.z != 0)
	{
		trace_dist_to_ground = -(CameraLocation.z - vecPos.z) / projected.z;
		vecPos = CameraLocation + projected * trace_dist_to_ground;
	}
}

// smoothly rotates the current marine's turning yaw to the desired
void SmoothTurningYaw(CASW_Player *pPlayer, float &yaw)
{
	if (!pPlayer || !pPlayer->GetMarine())
		return;

	// no change if we have no marine or just starting out or just changed marine
	if (pPlayer->m_vecLastCameraPosition == vec3_origin)
	{
		pPlayer->GetMarine()->m_fLastTurningYaw = yaw;
		pPlayer->m_hLastTurningMarine = pPlayer->GetMarine();
		return;
	}

	float dt = min( 0.2, gpGlobals->frametime );

	// fraction turning method
	float fFraction = 0.9f;
	float fLinearTurnRate = asw_marine_linear_turn_rate.GetFloat();
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	Assert(pMarine);
	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();	
	if (pWeapon)
	{
		if (pWeapon->m_bIsFiring)
		{
			fFraction *= asw_marine_turn_firing_fraction.GetFloat(); //pWeapon->m_fFiringTurnRateModifier;
		}
		else
		{
			fFraction *= asw_marine_turn_normal_fraction.GetFloat(); //pWeapon->m_fTurnRateModifier;
		}
	}
	if (asw_marine_fraction_turn_scale.GetFloat() == 0)
	{
		yaw = ASW_ClampYaw( fLinearTurnRate, pMarine->m_fLastTurningYaw, yaw, dt );	// linear turning method
	}
	else
	{	
		float old_yaw = yaw;
		yaw = ASW_ClampYaw_Fraction( 1.0f - fFraction, pMarine->m_fLastTurningYaw, yaw, dt * asw_marine_fraction_turn_scale.GetFloat() );
		
		float min_move = fLinearTurnRate * dt;
		// make sure we're moving at least the minimum yaw speed
		if (abs(AngleDiff(yaw, old_yaw)) < min_move)
		{
			yaw = ASW_ClampYaw( fLinearTurnRate, pMarine->m_fLastTurningYaw, old_yaw, dt );	// linear turning method
		}
	}
				
	pMarine->m_fLastTurningYaw = yaw;
	pPlayer->m_hLastTurningMarine = pMarine;
}

CASWInput::CASWInput() : CInput()
{
	m_fJoypadPitch = 0;
	m_fJoypadYaw = 0;
	m_LastMouseX = -1;
	m_LastMouseY = -1;
	m_bDontTurnMarine = true;
	m_hLastMarine = NULL;
}

// asw
void CASWInput::TurnTowardMouse(QAngle& viewangles)
{
	VPROF_BUDGET( "CASWInput::TurnTowardMouse", VPROF_BUDGETGROUP_ASW_CLIENT );
	float mx, my;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();	
	bool bPreferFlatAiming = false;

	int x, y;
	GetWindowCenter( x,  y );

	int current_posx, current_posy;
	GetMousePos(current_posx, current_posy);

	// don't change the marine's yaw if the mouse cursor hasn't moved and marine is still
	//  (this allows the player to switch between his marines without messing up their facing)
	if (pPlayer && pPlayer->GetMarine())
	{
		if (pPlayer->GetMarine() != m_hLastMarine)
		{
			m_bDontTurnMarine = true;
		}
		m_hLastMarine = pPlayer->GetMarine();
		if (current_posx != m_LastMouseX || current_posy != m_LastMouseY || pPlayer->GetMarine()->GetAbsVelocity().LengthSqr() > 10)
		{
			m_bDontTurnMarine = false;
			m_LastMouseX = current_posx;
			m_LastMouseY = current_posy;
		}

		C_ASW_Weapon *pWeapon = pPlayer->GetMarine()->GetActiveASWWeapon();
		if (pWeapon && pWeapon->PrefersFlatAiming())
		{
			bPreferFlatAiming = true;
		}

		pPlayer->GetMarine()->m_bUseLastRenderedEyePosition = true;
	}

	mx = current_posx - x;
	my = current_posy - y;

	Vector v;
	v.x = mx;
	v.y = -my;
	v.z = 0;

	Vector HitLocation, HitNormal, TraceDirection;
	float mx_ratio =((float) mx) / ((float) x);
	float my_ratio =((float) my) / ((float) y);
	
	bool bHit = false;
	IASW_Client_Aim_Target* pAutoAimEnt = NULL;
	C_BaseEntity *pHitEnt = HUDToWorld(-mx_ratio * 0.5f, -my_ratio * 0.5f, HitLocation, HitNormal, TraceDirection, bHit, pAutoAimEnt, bPreferFlatAiming);
	float pitch = 0;
	if ( bHit )
	{		
		if (pPlayer && pPlayer->GetMarine())
		{	
			Vector vecMarinePos = (pPlayer->GetMarine()->m_vecLastRenderedPos + Vector(0,0,55));
			v = HitLocation - vecMarinePos;	// todo: neaten this and the one above to use the right place

			g_vecWorldCursorPos = HitLocation;
			g_hMouseOverEntity = pHitEnt;

			if (v.z != 0)
			{
				// recalc our aiming direction, using the proper gun offset this time (can't do this for x/y components of facing, else it makes the marine whirl)
				Vector vecMarineForward, vecMarineRight, vecMarineUp;
				vecMarinePos = pPlayer->GetMarine()->m_vecLastRenderedPos;
				QAngle ang = pPlayer->EyeAngles();
				ang[PITCH] = 0;
				ang[ROLL] = 0;
				AngleVectors( ang, &vecMarineForward, &vecMarineRight, &vecMarineUp );
				
				vecMarinePos += vecMarineForward * 25			// argh, hardcode the hacked gun pos - make sure it matches the one in asw_marine!
							+ vecMarineRight * 4 
							+ vecMarineUp * 55;
				Vector vecHitPos = HitLocation;
				if (pAutoAimEnt)
				{
					vecHitPos = pAutoAimEnt->GetAimTargetPos(vecMarinePos, bPreferFlatAiming);					
				}
 				if (asw_DebugAutoAim.GetBool())
					FX_MicroExplosion(vecHitPos, Vector(0,0,1));
				Vector zv = vecHitPos - vecMarinePos;

				pitch = UTIL_VecToPitch(zv);
				if (!IsFinite(pitch))
					pitch = 0;
				if (asw_DebugAutoAim.GetInt() == 2)
				{
					Msg("[%s]%f: Setting pitch to %f (marine z:%f hitlocZ:%f\n", pPlayer->IsClient() ? "c" : "s",
  					gpGlobals->curtime, pitch, vecMarinePos.z, vecHitPos.z);
				}
				if (asw_DebugAutoAim.GetBool())
				{
					debugoverlay->AddLineOverlay(vecHitPos, vecMarinePos,
					0, 128, 255, true, 0.01f);
				}
			}
		}	
	}

	float yaw = UTIL_VecToYaw(v);
	if (!IsFinite(yaw))
		yaw = 0;	

	// make our yaw look towards a particular item if we're using it
	if (pPlayer && pPlayer->GetMarine())
	{
		CBaseEntity* pUsing = pPlayer->GetMarine()->m_hUsingEntity;
		if (pUsing)
		{
			v = pUsing->GetAbsOrigin() - pPlayer->GetMarine()->m_vecLastRenderedPos;
			v.z = 0;
			yaw = UTIL_VecToYaw(v);
			if (!IsFinite(yaw))
				yaw = 0;			
		}
		else if (pPlayer->GetMarine()->GetFacingPoint() != vec3_origin)
		{
			v = pPlayer->GetMarine()->GetFacingPoint() - pPlayer->GetMarine()->m_vecLastRenderedPos;
			v.z = 0;
			yaw = UTIL_VecToYaw(v);
			if (!IsFinite(yaw))
				yaw = 0;			
		}

		// if we're not meant to be turning the marine, then just use his current yaw
		if (m_bDontTurnMarine)
		{
			yaw = pPlayer->GetMarine()->GetAbsAngles()[YAW];
			pPlayer->GetMarine()->m_fLastTurningYaw = yaw;			
		}
	}	
	
	// blend our current marine's yaw to the desired, taking into account weapon turn rates, etc	
	if (!m_bDontTurnMarine)
		SmoothTurningYaw(pPlayer, yaw);
			
	viewangles[YAW] = yaw;
	viewangles[PITCH] = pitch;

	// set the roll so the marine is looking at the cursor's location at foot level	
	float dist = sqrt((mx * mx) + (my * my));
	float sx = ScreenWidth() * 0.5f;
	float sy = ScreenHeight() * 0.5f;
	float max_dist = sqrt((sx * sx) + (sy * sy));
	float ground_x = (dist / max_dist) * 500.0f;
	float marine_h = 50.0f;

	viewangles[ROLL] = 90 - RAD2DEG(atan(ground_x/marine_h));

	if (pPlayer->GetMarine())
		pPlayer->GetMarine()->m_bUseLastRenderedEyePosition = false;
}

void CASWInput::TurnTowardJoypad(QAngle& viewangles)
{
	VPROF_BUDGET( "CASWInput::TurnTowardMouse", VPROF_BUDGETGROUP_ASW_CLIENT );
	float mx, my;

	int x, y;
	GetWindowCenter( x,  y );

	int current_posx = 0;
	int current_posy = 0;
	GetSimulatedFullscreenMousePos(&current_posx, &current_posy);
	
	mx = current_posx - x;
	my = current_posy - y;

	//Msg("Cursor at %f,%f ", mx, my);

	Vector v;
	v.x = mx;
	v.y = -my;
	v.z = 0;

	Vector HitLocation, HitNormal, TraceDirection;
	float mx_ratio =((float) mx) / ((float) x);
	float my_ratio =((float) my) / ((float) y);
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();	
	bool bPreferFlatAiming = false;
	if (pPlayer && pPlayer->GetMarine())
	{
		C_ASW_Weapon *pWeapon = pPlayer->GetMarine()->GetActiveASWWeapon();
		if (pWeapon && pWeapon->PrefersFlatAiming())
		{
			bPreferFlatAiming = true;
		}
		//pPlayer->GetMarine()->m_vecLastRenderedPos = pPlayer->GetMarine()->GetNetworkOrigin(); //GetRenderOrigin();
		pPlayer->GetMarine()->m_bUseLastRenderedEyePosition = true;
	}
	bool bHit = false;
	IASW_Client_Aim_Target* pAutoAimEnt = NULL;
	C_BaseEntity *pHitEnt = HUDToWorld(-mx_ratio * 0.5f, -my_ratio * 0.5f, HitLocation, HitNormal, TraceDirection, bHit, pAutoAimEnt, bPreferFlatAiming);
	float pitch = 0;
	if ( bHit )
	{
		if (asw_DebugAutoAim.GetBool())
			FX_MicroExplosion(HitLocation, Vector(0,0,1));
		if (pPlayer && pPlayer->GetMarine())
		{
			Vector vecMarinePos = (pPlayer->GetMarine()->m_vecLastRenderedPos + Vector(0,0,55));
			v = HitLocation - vecMarinePos;	// todo: neaten this and the one above to use the right place
			//v.z = 0;

			g_vecWorldCursorPos = HitLocation;
			g_hMouseOverEntity = pHitEnt;

			if (v.z != 0)
			{
				// recalc our aiming direction, using the proper gun offset this time (can't do this for x/y components of facing, else it makes the marine whirl)
				Vector vecMarineForward, vecMarineRight, vecMarineUp;
				vecMarinePos = pPlayer->GetMarine()->m_vecLastRenderedPos;
				//AngleVectors( pPlayer->GetMarine()->GetAbsAngles(), &vecMarineForward, &vecMarineRight, &vecMarineUp );
				QAngle ang = pPlayer->EyeAngles();
				ang[PITCH] = 0;
				ang[ROLL] = 0;
				AngleVectors( ang, &vecMarineForward, &vecMarineRight, &vecMarineUp );
				
				vecMarinePos += vecMarineForward * 25			// argh, hardcode the hacked gun pos - make sure it matches the one in asw_marine!
							+ vecMarineRight * 4 
							+ vecMarineUp * 55;
				Vector vecHitPos = HitLocation;
				if (pAutoAimEnt)
				{
					vecHitPos = pAutoAimEnt->GetAimTargetPos(vecMarinePos, bPreferFlatAiming);
				}
				if (asw_DebugAutoAim.GetBool())
					FX_MicroExplosion(vecHitPos, Vector(0,0,1));

				Vector zv = vecHitPos - vecMarinePos;

				pitch = UTIL_VecToPitch(zv);
				if (!IsFinite(pitch))
					pitch = 0;
				if (asw_DebugAutoAim.GetInt() == 2)
					Msg("Setting pitch to %f\n", pitch);
			}
		}	
	}

	float yaw = UTIL_VecToYaw(v);
	if (!IsFinite(yaw))
		yaw = 0;	

	// make our yaw look towards a particular item if we're using it
	if (pPlayer && pPlayer->GetMarine())
	{
		CBaseEntity* pUsing = pPlayer->GetMarine()->m_hUsingEntity;
		if (pUsing)
		{
			v = pUsing->GetAbsOrigin() - pPlayer->GetMarine()->m_vecLastRenderedPos;
			v.z = 0;
			yaw = UTIL_VecToYaw(v);
			if (!IsFinite(yaw))
				yaw = 0;			
		}
		else if (pPlayer->GetMarine()->GetFacingPoint() != vec3_origin)
		{
			v = pPlayer->GetMarine()->GetFacingPoint() - pPlayer->GetMarine()->m_vecLastRenderedPos;
			v.z = 0;
			yaw = UTIL_VecToYaw(v);
			if (!IsFinite(yaw))
				yaw = 0;			
		}
	}
	//Msg("Turning to yaw %f ", yaw);
	// blend our current marine's yaw to the desired, taking into account weapon turn rates, etc
	SmoothTurningYaw(pPlayer, yaw);
	//Msg("Smoothed to yaw %f\n", yaw);

	//Msg("Pitch = %f vdiff = %f\n", pitch, v.z);
	viewangles[YAW] = yaw; //-= m_yaw.GetFloat() * mouse_x;
	viewangles[PITCH] = pitch;

	// set the roll so the marine is looking at the cursor's location at foot level	
	float dist = sqrt((mx * mx) + (my * my));
	float sx = ScreenWidth() * 0.5f;
	float sy = ScreenHeight() * 0.5f;
	float max_dist = sqrt((sx * sx) + (sy * sy));
	float ground_x = (dist / max_dist) * 500.0f;
	float marine_h = 50.f;
	viewangles[ROLL] = 90 - RAD2DEG(atan(ground_x/marine_h));

	if (pPlayer->GetMarine())
		pPlayer->GetMarine()->m_bUseLastRenderedEyePosition = false;
}

void SmoothJoypadYaw(CASW_Player *pPlayer, float &yaw)
{
	if (!pPlayer || !pPlayer->GetMarine())
		return;
	// no change if we have no marine or just starting out or just changed marine
	static C_ASW_Marine *s_pLastJoypadMarine = NULL;
	static float s_fLastJoypadYaw = 0;
	if (pPlayer->GetMarine()!=s_pLastJoypadMarine || pPlayer->m_vecLastCameraPosition == vec3_origin)
	{
		s_fLastJoypadYaw = yaw;
		s_pLastJoypadMarine = pPlayer->GetMarine();
		return;
	}

	float dt = min( 0.2, gpGlobals->frametime );
#if 0
	
#endif

	// fraction turning method
	float fFraction = 0.9f;
	float fLinearTurnRate = asw_marine_linear_turn_rate.GetFloat();
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	Assert(pMarine);
	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();	
	if (pWeapon)
	{
		if (pWeapon->m_bIsFiring)
		{
			fFraction *= asw_marine_turn_firing_fraction.GetFloat(); //pWeapon->m_fFiringTurnRateModifier;
		}
		else
		{
			fFraction *= asw_marine_turn_normal_fraction.GetFloat(); //pWeapon->m_fTurnRateModifier;
		}
	}
	if (asw_marine_fraction_turn_scale.GetFloat() == 0)
	{
		yaw = ASW_ClampYaw( fLinearTurnRate, s_fLastJoypadYaw, yaw, dt );	// linear turning method
	}
	else
	{	
		float old_yaw = yaw;
		yaw = ASW_ClampYaw_Fraction( 1.0f - fFraction, s_fLastJoypadYaw, yaw, dt * asw_marine_fraction_turn_scale.GetFloat() );
		
		float min_move = fLinearTurnRate * dt;
		// make sure we're moving at least the minimum yaw speed
		if (abs(AngleDiff(yaw, old_yaw)) < min_move)
		{
			yaw = ASW_ClampYaw( fLinearTurnRate, s_fLastJoypadYaw, old_yaw, dt );	// linear turning method
		}
	}
				
	s_fLastJoypadYaw = yaw;
	s_pLastJoypadMarine = pMarine;
}

// Returns the mouse cursor location.  If in joypad mode we simulate a cursor position based on the analogue stick.
void CASWInput::GetSimulatedFullscreenMousePos( int *mx, int *my, int *unclampedx /*=NULL*/, int *unclampedy /*=NULL*/ )
{
	// JOYPAD REMOVED
	// if (engine->ASW_IsJoypadMode())
	if ( 0 )
	{
		int x, y;
		GetWindowCenter( x,  y );

		// simulate a mouse position based on the direction the analogue stick was pushed last
		static float last_joy_yaw = 0;
		Vector vecJoyLook(m_fJoypadPitch, m_fJoypadYaw, 0);
		float length = vecJoyLook.Length();
		float joy_yaw = UTIL_VecToYaw(vecJoyLook);
		if (!IsFinite(joy_yaw) || length < 0.3f)	// if the player isn't really pushing the right stick in any direction, look the same way we looked last
			joy_yaw = last_joy_yaw;
		last_joy_yaw = joy_yaw;
		joy_yaw = (360.0f - joy_yaw) + 90.0f;
		if (joy_yaw > 360)
			joy_yaw -= 360.0f;
		SmoothJoypadYaw(C_ASW_Player::GetLocalASWPlayer(), joy_yaw);
		if (asw_DebugAutoAim.GetBool())
		{
			Msg("joy yaw %f len %f p %f y %f last %f ", joy_yaw, length, m_fJoypadPitch, m_fJoypadYaw, last_joy_yaw);	
			Msg("cos %f sin %f\n", cos(DEG2RAD(joy_yaw)), sin(DEG2RAD(joy_yaw)));
		}
		float dist_fraction = length;
		if (dist_fraction < 0.2f)
			dist_fraction = 0.2f;
		*mx = x + ((ScreenHeight() * 0.4f * dist_fraction) * cos(DEG2RAD(joy_yaw)));
		*my = y + ((ScreenHeight() * 0.4f * dist_fraction) * sin(DEG2RAD(joy_yaw)));
	}
	else
	{
		GetFullscreenMousePos(mx, my, unclampedx, unclampedy);
	}
}

bool MarineBusy()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())	
	{
		if (g_asw_iPlayerListOpen > 0 || CASW_VGUI_Info_Message::HasInfoMessageOpen() || pPlayer->GetMarine()->IsUsingComputerOrButtonPanel())
			return true;
	}
	return false;
}

// asw - check if we're driving or not, since this changes controls
bool PlayerDriving()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	return (pPlayer && pPlayer->GetMarine() && pPlayer->GetMarine()->IsDriving());
}

// asw - make sure our vgui joypad focus panel knows which buttons we're using for up/down/left/right
void ASW_UpdateJoypadCodes()
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
	{
		// find joystick convars
		ConVar* axes[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
		axes[0] = cvar->FindVar("joy_advaxisx");
		axes[1] = cvar->FindVar("joy_advaxisy");
		axes[2] = cvar->FindVar("joy_advaxisz");
		axes[3] = cvar->FindVar("joy_advaxisr");
		axes[4] = cvar->FindVar("joy_advaxisu");
		axes[5] = cvar->FindVar("joy_advaxisv");
		// find up/down/left/right axes
		int iForward = 1;
		int iSide = 0;
		for (int i=0;i<6;i++)
		{
			if (axes[i])
			{
				if (axes[i]->GetInt() == 1)
				{
					iForward = i;				
				}
				else if (axes[i]->GetInt() == 3)
				{
					iSide = i;
				}
			}
		}
		// notify vgui
		// JOYPAD REMOVED
		//GetJoypadFocus()->SetJoypadCodes(
		//	K_AXISX_POS + (iForward*2) + 1, K_AXISX_POS + (iForward*2),	// up/down
		//	K_AXISX_POS + (iSide*2) + 1, K_AXISX_POS + (iSide*2),		// left/right
		//	K_JOY1, K_JOY2);	// confirm/cancel (assume is always joy1/2)
		GetJoypadFocus()->SetJoypadCodes(
			JOYSTICK_FIRST_AXIS_BUTTON + (iForward*2) + 1, JOYSTICK_FIRST_AXIS_BUTTON + (iForward*2),	// up/down
			JOYSTICK_FIRST_AXIS_BUTTON + (iSide*2) + 1, JOYSTICK_FIRST_AXIS_BUTTON + (iSide*2),		// left/right
			JOYSTICK_FIRST_BUTTON, JOYSTICK_FIRST_BUTTON+1);	// confirm/cancel (assume is always joy1/2)
	}
	*/
}


const char* ASW_FindKeyBoundTo(const char *binding)
{
	// JOYPAD REMOVED
	//const char* pKeyText = engine->Key_LookupBindingEx(binding, engine->ASW_IsJoypadMode());
	const char *pKeyText = engine->Key_LookupBinding( binding );
	if ( !pKeyText )
	{
		return "<NOT BOUND>";
	}
	return MakeHumanReadable(pKeyText);
}

const char* MakeHumanReadable(const char *key)
{
	// JOYPAD REMOVED
	// if (engine->ASW_IsJoypadMode() && inputsystem->Is360WindowsPad(0))	// NOTE: assumes they're using joypad 0
	if ( 0 )
	{
		for (int i=0;i<ASW_NUM_360_READABLE;i++)
		{
			if (!Q_stricmp(s_360Keynames[i][0], key))
			{
				return s_360Keynames[i][1];
			}
		}
	}	
	for (int i=0;i<ASW_NUM_HUMAN_READABLE;i++)
	{
		if (!Q_stricmp(s_HumanKeynames[i][0], key))
		{
			return s_HumanKeynames[i][1];
		}
	}
	char friendlyName[64];
	Q_snprintf( friendlyName, sizeof(friendlyName), "#%s", key );
	Q_strupr( friendlyName );
	return key;
}

// this alters the viewangle to aim at the ground (normally weapons aim parallel to the ground, rather than shooting into it)
//   used when player is firing grenades with the 'shoot at ground' option turned on (so they can make use of splash damage, etc.)
void ASW_AdjustViewAngleForGroundShooting(QAngle &viewangles)
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;
	// first check if we're using a weapon that supports ground alt-shooting
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return;
	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();	
	if (!pWeapon || !pWeapon->SupportsGroundShooting() || gpGlobals->curtime < pWeapon->m_flNextSecondaryAttack )
		return;
	
	// now find a spot to aim at
	int mousex, mousey;
	mousex = mousey = 0;
	// JOYPAD REMOVED
	//if (engine->ASW_IsJoypadMode())
	//	::input->GetSimulatedFullscreenMousePos(&mousex, &mousey);
	//else
		GetVGUICursorPos( mousex, mousey );
	
	int x, y;
	engine->GetScreenSize( x, y );
	x = x >> 1;
	y = y >> 1;

	float mx, my;
	mx = mousex - x;
	my = mousey - y;
	float mx_ratio =((float) mx) / ((float) x);
	float my_ratio =((float) my) / ((float) y);
	Vector vecGrenadePos = vec3_origin;
	HUDTraceToWorld(-mx_ratio * 0.5f, -my_ratio * 0.5f, vecGrenadePos);	// store the spot we'll send a marine to

	if (vecGrenadePos != vec3_origin)
	{
		Vector dir = vecGrenadePos - pMarine->Weapon_ShootPosition();
		dir.NormalizeInPlace();
		VectorAngles(dir, viewangles);
	}
}


/*
===========
ControllerMove
===========
*/
void CASWInput::ControllerMove( float frametime, CUserCmd *cmd )
{
	Assert( engine->IsLocalPlayerResolvable() );
	if ( engine->GetActiveSplitScreenPlayerSlot() == in_forceuser.GetInt() )
	{
		if ( IsPC() )
		{
			if ( !GetPerUser().m_fCameraInterceptingMouse && m_fMouseActive )
			{
				MouseMove( cmd);
			}
			// JOYPAD REMOVED
			/*
			static float joypad_start_mouse_x = 0;
			static float joypad_start_mouse_y = 0;

			int current_posx, current_posy;
			GetMousePos(current_posx, current_posy);
			if (engine->ASW_IsJoypadMode())
			{				
				// accumulate mouse movements and if we go over a certain threshold, switch out of joypad mode
				float mouse_x_diff = current_posx - joypad_start_mouse_x;
				float mouse_y_diff = current_posy - joypad_start_mouse_y;
				float total_mouse_move = mouse_x_diff * mouse_x_diff + mouse_y_diff * mouse_y_diff;
				//Msg("total_mouse_move = %f\n", total_mouse_move);
				if (total_mouse_move > 1000)
				{
					Msg("leaving joypad mode\n");
					engine->ASW_SetJoypadMode(false);
					if (GetJoypadFocus())
						GetJoypadFocus()->SetJoypadMode(false);
				}
			}
			else
			{
				joypad_start_mouse_x = current_posx;
				joypad_start_mouse_y = current_posy;
			}
			*/
		}
	}

	JoyStickMove( frametime, cmd);

	if ( engine->GetActiveSplitScreenPlayerSlot() == in_forceuser.GetInt() )
	{
		// TrackIR
		TrackIRMove(frametime, cmd);
		// TrackIR
	}
}