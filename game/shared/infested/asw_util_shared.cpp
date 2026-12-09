#include "cbase.h"
#include "asw_shareddefs.h"
#include "gamestringpool.h"
#ifdef GAME_DLL
	#include "asw_player.h"
	#include "asw_marine.h"
	#include "asw_marine_resource.h"
	#include "asw_gamerules.h"
	#include "asw_game_resource.h"
	#include "props.h"
	#include "vphysics_interface.h"
	#include "physics.h"
	#include "vphysics/friction.h"
	#include "asw_computer_area.h"
	#include "point_camera.h"
	#include "asw_remote_turret_shared.h"
	#include "asw_computer_area.h"
	#include "asw_button_area.h"
	#include "fogcontroller.h"
	#include "asw_point_camera.h"
#else
	#include "asw_gamerules.h"
	#include "c_asw_drone_advanced.h"
	#include "c_asw_fx.h"
	#include "c_asw_marine.h"
	#include "c_asw_game_resource.h"
	#include "c_asw_marine_resource.h"
	#include "c_asw_computer_area.h"
	#include "c_point_camera.h"
	#include "asw_remote_turret_shared.h"
    #include "c_asw_player.h"
	#include "c_playerresource.h"
	#include "c_asw_computer_area.h"
	#include "c_asw_button_area.h"
	#include "vgui/cursor.h"
	#include "iinput.h"
	#include <vgui/isurface.h>
	#include "vguimatsurface/imatsystemsurface.h"
	#include "vgui_controls\controls.h"
	#include <vgui/ivgui.h>
	#include "ivieweffects.h"
	#include "asw_input.h"
	#include "c_asw_point_camera.h"
	#include "baseparticleentity.h"
	#include "vgui/ilocalize.h"
	#define CASW_Marine C_ASW_Marine
	#define CASW_Game_Resource C_ASW_Game_Resource
	#define CASW_Marine_Resource C_ASW_Marine_Resource
	#define CASW_Computer_Area C_ASW_Computer_Area
	#define CPointCamera C_PointCamera
	#define CASW_PointCamera C_ASW_PointCamera
	#define CASW_Remote_Turret C_ASW_Remote_Turret
	#define CASW_Button_Area C_ASW_Button_Area
	#define CASW_Computer_Area C_ASW_Computer_Area
#endif
#include "shake.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifndef CLIENT_DLL
ConVar asw_debug_marine_can_see("asw_debug_marine_can_see", "0", 0, "Display lines for waking up aliens");
#else
extern int g_asw_iGUIWindowsOpen;
#endif

ConVar asw_marine_view_cone_dist("asw_marine_view_cone_dist", "700", FCVAR_REPLICATED, "Distance for marine view cone checks");
ConVar asw_marine_view_cone_dot("asw_marine_view_cone_dot", "0.5", FCVAR_REPLICATED, "Dot for marine view cone checks");
extern ConVar asw_rts_controls;

// rotates one angle towards another, with a fixed turning rate over the time
float ASW_ClampYaw( float yawSpeedPerSec, float current, float target, float time )
{
	if (current != target)
	{
		float speed = yawSpeedPerSec * time;
		float move = target - current;

		if (target > current)
		{
			if (move >= 180)
				move = move - 360;
		}
		else
		{
			if (move <= -180)
				move = move + 360;
		}

		if (move > 0)
		{// turning to the npc's left
			if (move > speed)
				move = speed;
		}
		else
		{// turning to the npc's right
			if (move < -speed)
				move = -speed;
		}
		
		return anglemod(current + move);
	}
	
	return target;
}

float ASW_Linear_Approach( float current, float target, float delta)
{
	if (current < target)
		current = min(current + delta, target);
	else if (current > target)
		current = max(current - delta, target);

	return current;
}

// time independent movement of one angle to a fraction of the desired
float ASW_ClampYaw_Fraction( float fraction, float current, float target, float time )
{
	if (current != target)
	{		
		float move = target - current;

		if (target > current)
		{
			if (move >= 180)
				move = move - 360;
		}
		else
		{
			if (move <= -180)
				move = move + 360;
		}
		move = move * pow(fraction, time);
		float r = anglemod(target - move);
		
		return r;
	}
	
	return target;
}

bool ASW_LineCircleIntersection(
	const Vector2D &center,
	const float radius,
	const Vector2D &vLinePt,
	const Vector2D &vLineDir,
	float *fIntersection1,
	float *fIntersection2)
{
	// Line = P + Vt
	// Sphere = r (assume we've translated to origin)
	// (P + Vt)^2 = r^2
	// VVt^2 + 2PVt + (PP - r^2)
	// Solve as quadratic:  (-b  +/-  sqrt(b^2 - 4ac)) / 2a
	// If (b^2 - 4ac) is < 0 there is no solution.
	// If (b^2 - 4ac) is = 0 there is one solution (a case this function doesn't support).
	// If (b^2 - 4ac) is > 0 there are two solutions.
	Vector2D P;
	float a, b, c, sqr, insideSqr;


	// Translate circle to origin.
	P[0] = vLinePt[0] - center[0];
	P[1] = vLinePt[1] - center[1];
	
	a = vLineDir.Dot(vLineDir);
	b = 2.0f * P.Dot(vLineDir);
	c = P.Dot(P) - (radius * radius);

	insideSqr = b*b - 4*a*c;
	if(insideSqr <= 0.000001f)
		return false;

	// Ok, two solutions.
	sqr = (float)FastSqrt(insideSqr);

	float denom = 1.0 / (2.0f * a);
	
	*fIntersection1 = (-b - sqr) * denom;
	*fIntersection2 = (-b + sqr) * denom;

	return true;
}

//-----------------------------------------------------------------------------
// Transmits the actual shake event
//-----------------------------------------------------------------------------
 void ASW_TransmitShakeEvent( CBasePlayer *pPlayer, float localAmplitude, float frequency, float duration, ShakeCommand_t eCommand )
{
	if (( localAmplitude > 0 ) || ( eCommand == SHAKE_STOP ))
	{
		if ( eCommand == SHAKE_STOP )
			localAmplitude = 0;

#ifdef GAME_DLL
		CSingleUserRecipientFilter user( pPlayer );
		user.MakeReliable();
		UserMessageBegin( user, "Shake" );
			WRITE_BYTE( eCommand );				// shake command (SHAKE_START, STOP, FREQUENCY, AMPLITUDE)
			WRITE_FLOAT( localAmplitude );			// shake magnitude/amplitude
			WRITE_FLOAT( frequency );				// shake noise frequency
			WRITE_FLOAT( duration );				// shake lasts this long
		MessageEnd();
#else
		ScreenShake_t shake;

		shake.command	= eCommand;
		shake.amplitude = localAmplitude;
		shake.frequency = frequency;
		shake.duration	= duration;

		vieweffects->Shake( shake );
#endif
	}
}

#ifdef GAME_DLL
//-----------------------------------------------------------------------------
// Compute shake amplitude
//-----------------------------------------------------------------------------
inline float ASW_ComputeShakeAmplitude( const Vector &center, const Vector &shakePt, float amplitude, float radius ) 
{
	if ( radius <= 0 )
		return amplitude;

	float localAmplitude = -1;
	Vector delta = center - shakePt;
	float distance = delta.Length();

	if ( distance <= radius )
	{
		// Make the amplitude fall off over distance
		float flPerc = 1.0 - (distance / radius);
		localAmplitude = amplitude * flPerc;
	}

	return localAmplitude;
}

//-----------------------------------------------------------------------------
// Purpose: Shake the screen of all clients within radius.
//			radius == 0, shake all clients
// UNDONE: Fix falloff model (disabled)?
// UNDONE: Affect user controls?
// Input  : center - Center of screen shake, radius is measured from here.
//			amplitude - Amplitude of shake
//			frequency - 
//			duration - duration of shake in seconds.
//			radius - Radius of effect, 0 shakes all clients.
//			command - One of the following values:
//				SHAKE_START - starts the screen shake for all players within the radius
//				SHAKE_STOP - stops the screen shake for all players within the radius
//				SHAKE_AMPLITUDE - modifies the amplitude of the screen shake
//									for all players within the radius
//				SHAKE_FREQUENCY - modifies the frequency of the screen shake
//									for all players within the radius
//			bAirShake - if this is false, then it will only shake players standing on the ground.
//-----------------------------------------------------------------------------
const float ASW_MAX_SHAKE_AMPLITUDE = 16.0f;
void UTIL_ASW_ScreenShake( const Vector &center, float amplitude, float frequency, float duration, float radius, ShakeCommand_t eCommand, bool bAirShake )
{
	int			i;
	float		localAmplitude;

	if ( amplitude > ASW_MAX_SHAKE_AMPLITUDE )
	{
		amplitude = ASW_MAX_SHAKE_AMPLITUDE;
	}
	for ( i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );

		//
		// Only start shakes for players that are on the ground unless doing an air shake.
		//
		if ( !pPlayer )
		{
			continue;
		}

		// find the player's marine
		CASW_Player *pASWPlayer = dynamic_cast<CASW_Player*>(pPlayer);
		if (!pASWPlayer || !pASWPlayer->GetMarine())
			continue;

		Vector vecMarinePos = pASWPlayer->GetMarine()->WorldSpaceCenter();
		if (pASWPlayer->GetMarine()->IsControllingTurret() && pASWPlayer->GetMarine()->GetRemoteTurret())
			vecMarinePos = pASWPlayer->GetMarine()->GetRemoteTurret()->GetAbsOrigin();

		localAmplitude = ASW_ComputeShakeAmplitude( center, vecMarinePos, amplitude, radius );

		// This happens if the player is outside the radius, in which case we should ignore 
		// all commands
		if (localAmplitude < 0)
			continue;

		ASW_TransmitShakeEvent( (CBasePlayer *)pPlayer, localAmplitude, frequency, duration, eCommand );
	}
}

// returns the nearest marine to this point
CBaseEntity* UTIL_ASW_NearestMarine( const Vector &pos, float &marine_distance )
{
	// check through all marines, finding the closest that we're aware of
	CASW_Game_Resource* pGameResource = ASWGameResource();
	float distance = 0;
	marine_distance = -1;
	CBaseEntity *pNearest = NULL;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
		if (pMR!=NULL && pMR->GetMarineEntity()!=NULL && pMR->GetMarineEntity()->GetHealth() > 0)
		{
			distance = pMR->GetMarineEntity()->GetAbsOrigin().DistTo(pos);
			if (marine_distance == -1 || distance < marine_distance)
			{
				marine_distance = distance;
				pNearest = pMR->GetMarineEntity();
			}
		}
	}
	return pNearest;
}
#else
	// make a specific clientside entity gib
	bool UTIL_ASW_ClientsideGib(C_BaseAnimating* pEnt)
	{
		if (!pEnt)
			return false;
		C_BaseAnimating* pAnimating = dynamic_cast<C_BaseAnimating*>(pEnt);
		if (!pAnimating)
			return false;
		if (!stricmp(STRING(pAnimating->GetModelName()), SWARM_DRONE_MODEL))
		{
			Vector vMins, vMaxs, vGibOrigin;
			if ( pEnt->m_pRagdoll )
			{
				pEnt->m_pRagdoll->GetRagdollBounds( vMins, vMaxs );
				vGibOrigin =pEnt->m_pRagdoll->GetRagdollOrigin() + ( ( vMins + vMaxs ) / 2.0f );
			}
			else
			{
				vGibOrigin = pEnt->WorldSpaceCenter();
			}

			FX_DroneGib( vGibOrigin, Vector(0,0,1), 0.5f, pAnimating->m_nSkin, pEnt->IsOnFire() );
			return true;
		}
		else if (!stricmp(STRING(pAnimating->GetModelName()), SWARM_HARVESTER_MODEL))
		{
			FX_HarvesterGib( pEnt->WorldSpaceCenter(), Vector(0,0,1), 0.5f, pAnimating->m_nSkin, pEnt->IsOnFire() );
			return true;
		}
		else if (!stricmp(STRING(pAnimating->GetModelName()), SWARM_SHIELDBUG_MODEL))
		{
			FX_HarvesterGib( pEnt->WorldSpaceCenter(), Vector(0,0,1), 0.5f, 1, pEnt->IsOnFire() );
			return true;
		}
		// todo: code to gib other types of things clientside?
		return false;
	}
#endif

//void UTIL_ASW_ValidateSoundName( string_t &name, const char *defaultStr )
void UTIL_ASW_ValidateSoundName( char *szString, int stringlength, const char *defaultStr )
{
	Assert(szString);
	if (szString[0] == '\0')
	{
		Q_snprintf(szString, stringlength, "%s", defaultStr);
	}
}

#ifdef GAME_DLL
void UTIL_ASW_PoisonBlur(CBaseEntity *pEntity, float duration)
{
	if ( !pEntity || !pEntity->IsNetClient() )
		return;

	CSingleUserRecipientFilter user( (CBasePlayer *)pEntity );
	user.MakeReliable();

	UserMessageBegin( user, "ASWBlur" );		// use the magic #1 for "one client"
		WRITE_SHORT( (int) (duration * 10.0f) );		// blur lasts this long / 10
	MessageEnd();
}

// tests if a particular entity is blocking any marines (used by phys props to see if they should leave pushaway mode)
bool UTIL_ASW_BlockingMarine( CBaseEntity *pEntity )
{
	CASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;

	int iCurrentGroup = pEntity->GetCollisionGroup();
	pEntity->SetCollisionGroup(COLLISION_GROUP_NONE);
	
	bool bBlockedMarine = false;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
		if (pMR!=NULL && pMR->GetMarineEntity()!=NULL && pMR->GetMarineEntity()->GetHealth() > 0)
		{
			CASW_Marine *pMarine = pMR->GetMarineEntity();
			// check if this marine's bounding box trace collides with the specified entity
			Ray_t ray;
			trace_t tr;
			ray.Init( pMarine->GetAbsOrigin(), pMarine->GetAbsOrigin() - Vector(0,0,1),
					pMarine->CollisionProp()->OBBMins(), pMarine->CollisionProp()->OBBMaxs() );
			if (pEntity->TestCollision( ray, MASK_PLAYERSOLID, tr ))
			{
				bBlockedMarine = true;
				break;
			}
		}
	}

	pEntity->SetCollisionGroup(iCurrentGroup);

	return bBlockedMarine;
}

CASW_Marine* UTIL_ASW_Marine_Can_Chatter_Spot(CBaseEntity *pEntity, float fDist)
{	
	CASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return NULL;

	// find how many marines can see us
	int iFound = 0;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMarineResource = pGameResource->GetMarineResource(i);
		if (!pMarineResource)
			continue;

		CASW_Marine *pMarine = pMarineResource->GetMarineEntity();
		if (!pMarine)
			continue;

		if (pMarine->GetAbsOrigin().DistTo(pEntity->GetAbsOrigin()) < fDist)
		{
			Vector vecFacing;
			AngleVectors(pMarine->GetAbsAngles(), &vecFacing);
			Vector vecDir = pEntity->GetAbsOrigin() - pMarine->GetAbsOrigin();
			vecDir.NormalizeInPlace();
			if (vecFacing.Dot(vecDir) > 0.5f)
				iFound++;				
		}
	}
	if (iFound <= 0)
		return NULL;

	// randomly pick one
	int iChosen = random->RandomInt(0, iFound-1);
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMarineResource = pGameResource->GetMarineResource(i);
		if (!pMarineResource)
			continue;

		CASW_Marine *pMarine = pMarineResource->GetMarineEntity();
		if (!pMarine)
			continue;

		if (pMarine->GetAbsOrigin().DistTo(pEntity->GetAbsOrigin()) < 600.0f)
		{
			Vector vecFacing;
			AngleVectors(pMarine->GetAbsAngles(), &vecFacing);
			Vector vecDir = pEntity->GetAbsOrigin() - pMarine->GetAbsOrigin();
			vecDir.NormalizeInPlace();
			if (vecFacing.Dot(vecDir) > 0.5f)
			{
				if (iChosen <= 0)
					return pMarine;
				iChosen--;				
			}
		}
	}
	return NULL;
}

#endif

//-----------------------------------------------------------------------------
// Purpose: Trace filter that only hits aliens (all NPCS but the marines, eggs, goo)
//-----------------------------------------------------------------------------
bool CTraceFilterAliensEggsGoo::ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
{
	if ( CTraceFilterSimple::ShouldHitEntity(pServerEntity, contentsMask) )
	{		
#ifndef CLIENT_DLL
		CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );
		if ( pEntity->Classify() == CLASS_PLAYER_ALLY )		// we dont hit marines
			return false; 

		if ( pEntity->Classify() == CLASS_BARNACLE )		// alien goo/eggs
			return true;

		if ( pEntity->Classify() == CLASS_MANHACK ||
			pEntity->Classify() == CLASS_ANTLION ||
			pEntity->Classify() == CLASS_COMBINE_HUNTER ||
			pEntity->Classify() == CLASS_HEADCRAB ||
			pEntity->Classify() == CLASS_ZOMBIE ||
			pEntity->Classify() == CLASS_VORTIGAUNT ||
			pEntity->Classify() == CLASS_EARTH_FAUNA			
			)		// aliens
			return true;
#endif // !CLIENT_DLL
	}
	return false;
}

// NOTE: This function assumes 75 fov and 4:3 ratio (todo: support widescreen all the time?)
bool CanFrustumSee(const Vector &vecCameraCenter, const QAngle &angCameraFacing, 
				   const Vector &pos, const int padding, const int forward_limit, float fov=75.0f)
{	
	Vector vForward, vRight, vUp;
	AngleVectors(angCameraFacing, &vForward, &vRight, &vUp);

	Vector vecTestPos = pos;
	// bring in the x coord by the padding
	if (vecTestPos.x < vecCameraCenter.x)
		vecTestPos.x = min(vecCameraCenter.x, vecTestPos.x + padding);
	else if (vecTestPos.x > vecCameraCenter.x)
		vecTestPos.x = max(vecCameraCenter.x, vecTestPos.x - padding);
	// bring in the y coord by the padding
	if (vecTestPos.y < vecCameraCenter.y)
		vecTestPos.y = min(vecCameraCenter.y, vecTestPos.y + padding);
	else if (vecTestPos.y > vecCameraCenter.y)
		vecTestPos.y = max(vecCameraCenter.y, vecTestPos.y - padding);

	float ratio = 4.0f / 3.0f;	// assume 4:3 res	
	float fov_tangent = tan(DEG2RAD(fov) * 0.5f);

	Vector vDiff = vecTestPos - vecCameraCenter;	// vector from camera to testing position
	
	float forward_diff = vDiff.Dot(vForward);
	if (forward_diff < 0)	// behind the camera
		return false;
	if (forward_limit > 0 && forward_diff > forward_limit)
		return false;	// too far away

	//int padding_at_this_distance = padding * (forward_diff / 405.0f);	// adjust padding by ratio of distance to default camera height
	float up_diff = vDiff.Dot(vUp);	
	float max_up_diff = forward_diff * fov_tangent;

	if (up_diff > max_up_diff || up_diff < -max_up_diff)
		return false;
	
	float right_diff = vDiff.Dot(vRight);	
	float max_right_diff = max_up_diff * ratio;

	if (right_diff > max_right_diff || right_diff < -max_right_diff)
		return false;
			
	return true;
}

CASW_Marine* UTIL_ASW_MarineCanSee(CASW_Marine_Resource* pMarineResource, const Vector &pos, const int padding, bool &bCorpseCanSee, const int forward_limit)
{
	if (!pMarineResource)
		return NULL;

	Vector vecMarinePos;
	CASW_Marine* pMarine = NULL;
#ifndef CLIENT_DLL
	if (pMarineResource->GetHealthPercent() <=0 || !pMarineResource->IsAlive())	// if we're dead, take the corpse position
	{
		vecMarinePos = pMarineResource->m_vecDeathPosition;
	}
	else
#endif
	{
		pMarine = pMarineResource->GetMarineEntity();
		if (!pMarine)
			return NULL;

		vecMarinePos = pMarine->GetAbsOrigin();
	}
	
	// note: assumes 60 degree pitch camera and 405 dist (actual convars for these are on the client...)
	QAngle angCameraFacing(60, 90, 0);
	Vector vForward, vRight, vUp;
	AngleVectors(angCameraFacing, &vForward, &vRight, &vUp);
	Vector vecCameraCenter = vecMarinePos - vForward * 405;

	// see if they're beyond the fog plane	
#ifdef CLIENT_DLL
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{		
		if (pPlayer->m_Local.m_PlayerFog.m_hCtrl->m_fog.enable)
		{
			float dist = (vecCameraCenter - pos).Length();
			if (dist > pPlayer->m_Local.m_PlayerFog.m_hCtrl->m_fog.end)
				return NULL;
		}
	}
#else
	// ASWTODO - no worldfogparams anymore?
	/*
	fogparams_t fog;
	GetWorldFogParams(fog);	
	if (fog.enable.Get())
	{
		float dist = (vecCameraCenter - pos).Length();
		if (dist > fog.end.Get())
			return NULL;
	}
	*/
#endif	

	// check for plain near the marine
	bool bNearby = CanFrustumSee(vecCameraCenter, angCameraFacing, pos, padding, forward_limit);
	// check if he's looking through a remote turret and can possibly see us from that
	if (!bNearby && pMarine && pMarine->IsControllingTurret() && pMarine->GetRemoteTurret())
	{
		// a turret can look in any direction, so let's just do a radius check (would match up with the fog anyways)
		bNearby = (pMarine->GetRemoteTurret()->GetAbsOrigin().DistTo(pos) <= 1024);	// assume fog distance of 1024 when in first person
	}
	// check if he's looking through a security cam
	if (!bNearby && pMarine && pMarine->m_hUsingEntity.Get())
	{
		CASW_Computer_Area *pComputer = dynamic_cast<CASW_Computer_Area*>(pMarine->m_hUsingEntity.Get());
		if (pComputer)
		{
			if (pComputer->m_iActiveCam == 1 && pComputer->m_hSecurityCam1.Get())
			{
				CPointCamera* pCam = dynamic_cast<CPointCamera*>(pComputer->m_hSecurityCam1.Get());
				if (pCam)
				{
					Vector vecCamFacing;
					AngleVectors(pCam->GetAbsAngles(), &vecCamFacing);
					bNearby = (vecCamFacing.Dot(pos - pCam->GetAbsOrigin()) > 0) &&		// check facing
						(pCam->GetAbsOrigin().DistTo(pos) <= 1024);	// assume fog distance of 1024 when in first person
				}
			}
		}
	}
#ifndef CLIENT_DLL
	if (asw_debug_marine_can_see.GetBool())
	{
		if (bNearby)
		{
			NDebugOverlay::Line(pos, vecMarinePos + Vector(0,0,10), 255, 255, 0, true, 0.1f);
		}
		else
		{
			NDebugOverlay::Line(pos, vecMarinePos + Vector(0,0,10), 255, 0, 0, true, 0.1f);
		}
	}
#endif
	if (bNearby)
	{
		if (!pMarine)
			bCorpseCanSee = true;
		return pMarine;
	}

	return NULL;
}

CASW_Marine* UTIL_ASW_AnyMarineCanSee(const Vector &pos, const int padding, bool &bCorpseCanSee, const int forward_limit)
{
	// find the closest marine
	CASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return NULL;

	bCorpseCanSee = false;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMarineResource = pGameResource->GetMarineResource(i);
		bool bCorpse = false;
		CASW_Marine *pMarine = (UTIL_ASW_MarineCanSee(pMarineResource, pos, padding, bCorpse, forward_limit));
		bCorpseCanSee |= bCorpse;
		if (pMarine)
			return pMarine;
	}
	return NULL;
}

bool UTIL_ASW_MarineViewCone(const Vector &pos)
{
	// find the closest marine
	CASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;

	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMarineResource = pGameResource->GetMarineResource(i);
		if (!pMarineResource)
			continue;

		Vector vecMarinePos;
		CASW_Marine* pMarine = pMarineResource->GetMarineEntity();
		if (!pMarine)
			continue;

		// check it's not too far away
		Vector vecDiff = pos - pMarine->GetAbsOrigin();
		if (vecDiff.LengthSqr() > asw_marine_view_cone_dist.GetFloat())		
			continue;

		// check dot
		Vector vecFacing;
		AngleVectors(pMarine->EyeAngles(), &vecFacing);
		float dot = vecDiff.Dot(vecFacing);
		if (dot < asw_marine_view_cone_dot.GetFloat())
			continue;

		return true;
	}
	return false;
}

#ifdef CLIENT_DLL
extern ConVar asw_camshiftx;
extern ConVar asw_camshiftysouth;
extern ConVar asw_camshifty;
extern ConVar asw_cam_mode;
extern ConVar joy_pan_camera;
extern ConVar asw_cam_blend;
void UTIL_ASW_GetCameraLocation(C_ASW_Player *pPlayer, Vector &CameraLocation, QAngle &CameraAngle, int &mousex, int &mousey, bool bApplySmoothing)
{
	if (!pPlayer)
		return;
	
	CASW_Marine *pMarine = pPlayer->GetMarine();
	// don't shift the camera up and around if we're controlling a turret
	if (pMarine && pMarine->IsControllingTurret())
	{
		CameraLocation = pPlayer->EyePosition();
		CameraAngle = pPlayer->EyeAngles();
		return;
	}
	
	// if we've already calculated the camera position on this frame, then just return the previous result
	if (pPlayer->m_LastCameraLocationFrame == gpGlobals->framecount)
	{
		//CameraLocation = pPlayer->m_vecLastCameraPosition;
		//CameraAngle = pPlayer->m_angLastCameraAngle;
		//return;
	}

	Vector X, Y, Z, projected;	
	Vector traceEnd;
	Vector CameraDirection;

	CameraLocation = pPlayer->EyePosition();
	::input->CAM_GetCameraOffset( CameraDirection );
	CameraAngle[PITCH] = CameraDirection[PITCH];
	CameraAngle[YAW] = CameraDirection[YAW];
	CameraAngle[ROLL] = 0;

	Vector camForward, camRight, camUp;
	AngleVectors( CameraAngle, &camForward, &camRight, &camUp );
	
	// asw camera
	int mx, my, ux, uy, cx, cy;
	
	bool bHideCursor = false;
	ASWInput()->ASW_GetWindowCenter(cx, cy);
	if (!vgui::surface()->IsCursorVisible())
	{
		vgui::surface()->SetCursor( vgui::dc_arrow );
		bHideCursor = true;
	}
	// JOYPAD REMOVED
	//if (!engine->ASW_IsJoypadMode() || joy_pan_camera.GetBool())
	if (true)
	{
		ASWInput()->GetSimulatedFullscreenMousePos(&mousex, &mousey, &ux, &uy);
	}
	else
	{
		mousex = cx;
		mousey = cy;
		ux = cx;
		uy = cy;
	}
	
	if (bHideCursor)
		vgui::surface()->SetCursor( vgui::dc_none );
	mx = mousex - cx;
	my = mousey - cy;

	// if we're spectating another marine, try to make up a cursor coord for the commanding player, so the camera follows him
	//  Commented: cursor estimation was too jerky (made the camera move around too much)
	/*
	if (pPlayer->GetSpectatingMarine() && pPlayer->GetSpectatingMarine()->GetCommander() && pPlayer->GetSpectatingMarine()->IsInhabited())
	{
		QAngle angAiming = pPlayer->GetSpectatingMarine()->GetCommander()->EyeAnglesWithCursorRoll();
		Vector vecAiming;
		angAiming[YAW] = -angAiming[YAW];
		AngleVectors(angAiming, &vecAiming);
		Vector vecCursorOffset = vecAiming * cy * 0.5f;
		mx = cx + vecCursorOffset.x;
		my = cy + vecCursorOffset.y;
	}	
	else if (engine->IsPlayingDemo())
	{
		QAngle angAiming = pPlayer->EyeAnglesWithCursorRoll();
		Vector vecAiming;
		angAiming[YAW] = -angAiming[YAW];
		AngleVectors(angAiming, &vecAiming);		
		Vector vecCursorOffset = vecAiming * cy * 0.5f;
		mx = vecCursorOffset.x;
		my = vecCursorOffset.y;
	}*/

	float fShiftFraction = pPlayer->GetMarine() ? pPlayer->GetMarine()->m_fCameraShiftFraction : 1.0f;
	float shiftx = (((float) mx) / (cx * 2.0f)) * asw_camshiftx.GetFloat() * fShiftFraction;
	float camshifty = (my < 0) ? asw_camshifty.GetFloat() : asw_camshiftysouth.GetFloat();
	float shifty = (((float) my) / (cy * 2.0f)) * camshifty * fShiftFraction;
	if (asw_cam_mode.GetInt() == 2)	// reduce camera pan distance when in the zoomed in camera mode.
	{
		shiftx *= 0.3f;
		shifty *= 0.3f;
	}
	if ( asw_rts_controls.GetBool() )
	{
		shiftx = shifty = 0;
	}
	VectorMA( CameraLocation, shiftx, camRight, CameraLocation );
	camUp.z = 0;	// don't want the camera changing z
	camUp.NormalizeInPlace();
	VectorMA( CameraLocation, -shifty, camUp, CameraLocation );

	if (bApplySmoothing && asw_cam_blend.GetBool())
	{
		// apply smoothing from the previous position if we did change marine
		if (!pPlayer->SmoothMarineChangeCamera(CameraLocation))
		{
			// apply Z smoothing to the camera if we didn't change marine
			pPlayer->SmoothCameraZ(CameraLocation);
		}
		
		// smooth camera shift fraction when we're using/not using a computer
		if (pMarine)
		{
			float fTarget = 1.0f;
			if (pMarine->m_hUsingEntity.Get())
			{
				CASW_Computer_Area *pComputer = dynamic_cast<CASW_Computer_Area*>(pMarine->m_hUsingEntity.Get());
				CASW_Button_Area *pButton = dynamic_cast<CASW_Button_Area*>(pMarine->m_hUsingEntity.Get());
				if (pButton || pComputer)
					fTarget = 0.0f;
			}
#ifdef CLIENT_DLL	// check if there are any other gui type things open that want the mouse pan removed
			if (g_asw_iGUIWindowsOpen > 0)
			{
				fTarget = 0.0f;
			}
#endif
			float fAmountToMove = abs(fTarget - pMarine->m_fCameraShiftFraction) / 10.0f;
			fAmountToMove *= gpGlobals->frametime * 50.0f;
			if (fTarget > pMarine->m_fCameraShiftFraction)
			{
				pMarine->m_fCameraShiftFraction = min(pMarine->m_fCameraShiftFraction + fAmountToMove, fTarget);
			}
			else if (fTarget < pMarine->m_fCameraShiftFraction)
			{
				pMarine->m_fCameraShiftFraction = max(pMarine->m_fCameraShiftFraction - fAmountToMove, fTarget);
			}
		}

		pPlayer->m_vecLastCameraPosition = CameraLocation;
		pPlayer->m_angLastCameraAngle = CameraAngle;
		pPlayer->m_LastCameraLocationFrame = gpGlobals->framecount;
		pPlayer->m_hLastMarine = pPlayer->GetMarine();
	}
	// make sure to grab the simulated mouse cursor position if we didn't earlier
	// JOYPAD REMOVED
	/*
	if (engine->ASW_IsJoypadMode() && !joy_pan_camera.GetBool())
	{
		ASWInput()->GetSimulatedFullscreenMousePos(&mousex, &mousey, &ux, &uy);
	}
	*/
}
#else
extern ConVar asw_debug_medals;
extern ConVar asw_wire_full_random;
#endif

float UTIL_ASW_CalcFastDoorHackTime(int iNumRows, int iNumColumns, int iNumWires, int iHackLevel, float fSpeedScale)
{		
	float ideal_time = 1.0f;
	// assume 0.5 seconds per row
	float seconds_per_column = 0.5f;
	if (iNumRows == 2)
		seconds_per_column = 1.0f;
	else if (iNumRows == 3)
		seconds_per_column = 1.5f;
	
	float time_to_assemble_wire = seconds_per_column * iNumColumns;		
#ifndef CLIENT_DLL
	if (!asw_wire_full_random.GetBool())
	{
		time_to_assemble_wire = 3.0f;	// assumes 5 mistakes per wire
	}
	if (asw_debug_medals.GetBool())
		Msg("time_to_assemble_wire = %f\n", time_to_assemble_wire);
#endif
	// ok so after this amount of time, the wire would be charging	
	if (iNumWires <= 0)
		iNumWires = 1;
	float speed_per_wire = 1.0f / iNumWires;
	speed_per_wire *= fSpeedScale;
	
	float charge_before_assembling_wire_2 = speed_per_wire * time_to_assemble_wire;
	if (charge_before_assembling_wire_2 >= iHackLevel || iNumWires < 2)
	{
		// if we're here, it means we would have finished the hack before wire two was assembled
		// so the ideal time is just how long it takes to charge up with 1 wire, plus the time it took us to assemble
		ideal_time = (float(iHackLevel) / speed_per_wire) + time_to_assemble_wire;
	}
	else
	{
		// if we're in here, then wire 1 and 2 will be charging
		float charge_before_assembling_wire_3 = charge_before_assembling_wire_2
												+ speed_per_wire * time_to_assemble_wire * 2;	// wire 2's contribution
		if (charge_before_assembling_wire_3 >= iHackLevel || iNumWires < 3)
		{
			// if we're here, it means we would have finished the hack before wire three was assembled
			float first_wire_time = time_to_assemble_wire + time_to_assemble_wire;
			float duo_charge = float(iHackLevel) - charge_before_assembling_wire_2;	// how much charge up to do with both wires
			ideal_time = (duo_charge / (speed_per_wire * 2)) + first_wire_time;
		}
		else
		{
			// if we're in here, then wires 1, 2 and 3 will be charging
			float charge_before_assembling_wire_4 = charge_before_assembling_wire_3
												+ speed_per_wire * time_to_assemble_wire * 3;	// wire 3's contribution
			if (charge_before_assembling_wire_3 >= iHackLevel || iNumWires < 4)
			{
				// if we're here, it means we would have finished the hack before wire 4 was assembled
				float first_wire_time = time_to_assemble_wire + time_to_assemble_wire;
				float two_wire_time = time_to_assemble_wire + first_wire_time;
				float triple_charge = float(iHackLevel) - charge_before_assembling_wire_3;	// how much charge do we with 3 wires
				ideal_time = (triple_charge / (speed_per_wire * 3)) + two_wire_time;
			}
			else
			{
				// if we're in here, then wires 1,2,3 and 4 will be charging
				float first_wire_time = time_to_assemble_wire + time_to_assemble_wire;
				float two_wire_time = time_to_assemble_wire + first_wire_time;
				float three_wire_time = time_to_assemble_wire + two_wire_time;
				float quad_charge = float(iHackLevel) - charge_before_assembling_wire_4;	// how much charge do we with 3 wires
				ideal_time = (quad_charge / (speed_per_wire * 4)) + three_wire_time;
			}
		}
	}

	int iSkill = ASWGameRules() ? ASWGameRules()->GetSkillLevel() : 2;
	if (iSkill == 1)
		ideal_time *= 1.05f;	// 5% slower on easy mode
	else if (iSkill == 3)
		ideal_time *= 0.95f;	// 5% faster on hard mode
	else if (iSkill == 4)
		ideal_time *= 0.90f;	// 10% faster on insane mode
	
	return ideal_time;
}

int UTIL_ASW_GetNumPlayers()
{
	int count = 0;
	for (int i=0;i<MAX_PLAYERS;i++)
	{
		// found a connected player who isn't ready?
#ifdef CLIENT_DLL
		if (g_PR->IsConnected(i+1))
			count++;
#else
		CBasePlayer *pPlayer = UTIL_PlayerByIndex(i + 1);
		// if they're not connected, skip them
		if (pPlayer && pPlayer->IsConnected())
			count++;
#endif
	}

	return count;
}

bool UTIL_ASW_MissionHasBriefing(const char* mapname)
{
	bool bSpecialMap = (!Q_strnicmp(mapname, "intro_", 6) ||
			!Q_strnicmp(mapname, "outro_", 6) ||
			!Q_strnicmp(mapname, "tutorial", 8) ||
			!Q_strnicmp(mapname, "swarmselectionscreen", 20));

	return !bSpecialMap;
}

bool ASW_IsSecurityCam(CPointCamera *pCameraEnt)
{
	CASW_PointCamera *pASW_Cam = dynamic_cast<CASW_PointCamera*>(pCameraEnt);
	return pASW_Cam && pASW_Cam->m_bSecurityCam;
}


#ifdef CLIENT_DLL
CNewParticleEffect *UTIL_ASW_CreateFireEffect( C_BaseEntity *pEntity )
{
	CNewParticleEffect	*pBurningEffect = pEntity->ParticleProp()->Create( "burning_character", PATTACH_ABSORIGIN_FOLLOW );
	if (pBurningEffect)
	{
		pEntity->ParticleProp()->AddControlPoint( pBurningEffect, 1, pEntity, PATTACH_ABSORIGIN_FOLLOW );
		pBurningEffect->SetControlPoint( 0, pEntity->GetAbsOrigin() );
		pBurningEffect->SetControlPoint( 1, pEntity->GetAbsOrigin() );
		pBurningEffect->SetControlPointEntity( 0, pEntity );
		pBurningEffect->SetControlPointEntity( 1, pEntity );
	}
	return pBurningEffect;
}

// attempts to localize a string
//  if it fails, it just fills the destination with the token name
void TryLocalize(const char *token, wchar_t *unicode, int unicodeBufferSizeInBytes)
{
	if ( token[0] == '#' )
	{
		wchar_t *pLocalized = g_pVGuiLocalize->Find( token );
		if ( pLocalized )
		{
			_snwprintf( unicode, unicodeBufferSizeInBytes, L"%s", pLocalized );
			return;
		}
	}
	g_pVGuiLocalize->ConvertANSIToUnicode( token, unicode, unicodeBufferSizeInBytes);
}
#endif