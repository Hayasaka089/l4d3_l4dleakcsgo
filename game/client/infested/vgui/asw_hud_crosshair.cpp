#include "cbase.h"
#include "hud.h"
#include "asw_hud_crosshair.h"
#include "iclientmode.h"
#include "view.h"
#include "vgui_controls/controls.h"
#include "vgui/isurface.h"
#include "vgui/cursor.h"
#include "ivrenderview.h"
#include "iinput.h"	  // asw
#include "asw_input.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_hud_minimap.h" // asw
#include "tier0/vprof.h"
#include <vgui/ilocalize.h>
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui/isurface.h>
#include "idebugoverlaypanel.h"
#include "engine/ivdebugoverlay.h"
#include "asw_remote_turret_shared.h"
#include "iasw_client_aim_target.h"
#include "c_asw_alien.h"
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar cl_observercrosshair;

using namespace vgui;

int ScreenTransform( const Vector& point, Vector& screen );

ConVar asw_crosshair( "asw_crosshair", "1", FCVAR_ARCHIVE );

DECLARE_HUDELEMENT( CASWHudCrosshair );

CASWHudCrosshair::CASWHudCrosshair( const char *pElementName ) :
  CASW_HudElement( pElementName ), BaseClass( NULL, "ASWHudCrosshair" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	m_pCrosshair = 0;
	m_iShowGiveAmmoType = -1;
	m_bShowGiveAmmo = m_bShowGiveHealth = false;

	m_clrCrosshair = Color( 0, 0, 0, 0 );

	m_vecCrossHairOffsetAngle.Init();

	SetHiddenBits( HIDEHUD_CROSSHAIR );

	// asw - make sure crosshair is above all the other HUD elements
	SetZPos(5);

	m_nCrosshairTexture = -1;
	m_nMinimapDrawCrosshairTexture = -1;
}

void CASWHudCrosshair::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	m_pDefaultCrosshair = HudIcons().GetIcon("crosshair_default");
	SetPaintBackgroundEnabled( false );
}

void CASWHudCrosshair::Paint( void )
{
	VPROF_BUDGET( "CASWHudCrosshair::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	if ( !asw_crosshair.GetInt() )
		return;

	if ( !GetClientMode()->ShouldDrawCrosshair() )
		return;

	//if ( !m_pCrosshair )
		//return;

	if ( engine->IsDrawingLoadingImage() || engine->IsPaused() )
		return;
	
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if ( !pPlayer )
		return;
/*
	// draw a crosshair only if alive or spectating in eye
	bool shouldDraw = false;
	if ( pPlayer->IsAlive() )
		shouldDraw = true;

	if ( pPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
		shouldDraw = true;

	if ( pPlayer->GetObserverMode() == OBS_MODE_ROAMING && cl_observercrosshair.GetBool() )
		shouldDraw = true;

    shouldDraw = true; // asw: always draw a crosshair
	if ( !shouldDraw )
		return;
*/
	if ( pPlayer->GetFlags() & FL_FROZEN )
		return;

	if ( pPlayer->entindex() != render->GetViewEntity() )
		return;

	m_curViewAngles = CurrentViewAngles();
	m_curViewOrigin = CurrentViewOrigin();

	float x, y;
	// asw:
	bool bControllingTurret = (pPlayer->GetMarine() && pPlayer->GetMarine()->IsControllingTurret());	
	if (::input->CAM_IsThirdPerson() && !bControllingTurret)
	{
		int mx, my, ux, uy;
		mx = 1;
		my = 1;
		bool bHideCursor = false;
		if (!vgui::surface()->IsCursorVisible())
		{
			vgui::surface()->SetCursor( vgui::dc_arrow );
			bHideCursor = true;
		}
		ASWInput()->GetSimulatedFullscreenMousePos(&mx, &my, &ux, &uy);
		if (bHideCursor)
			vgui::surface()->SetCursor( vgui::dc_none );

		/*
		if (pPlayer->GetSpectatingMarine() && pPlayer->GetSpectatingMarine()->GetCommander() && pPlayer->GetSpectatingMarine()->IsInhabited())
		{
			int cx, cy;
			ASWInput()->GetWindowCenter(cx, cy);
			QAngle angAiming = pPlayer->GetSpectatingMarine()->GetCommander()->EyeAnglesWithCursorRoll();
			Vector vecAiming;
			AngleVectors(angAiming, &vecAiming);
			Vector vecCursorOffset = vecAiming * cy * 0.5f;
			mx = cx + vecCursorOffset.x;
			my = cy + vecCursorOffset.y;
			//Msg("Spectator aiming at yaw %f\n", angAiming[YAW]);
		}
		
		else if (engine->IsPlayingDemo())
		{
			int cx, cy;
			ASWInput()->GetWindowCenter(cx, cy);
			QAngle angAiming = pPlayer->EyeAnglesWithCursorRoll();
			angAiming[YAW] = -angAiming[YAW];	// have to flip it, for some reason?
			Vector vecAiming;
			AngleVectors(angAiming, &vecAiming);			
			Vector vecCursorOffset = vecAiming * cy * 0.5f;
			mx = cx + vecCursorOffset.x;
			my = cy + vecCursorOffset.y;
			Msg("demoplayback crosshair at yaw %f\n", angAiming[YAW]);
		}*/
		
		x = mx;
		y = my;
		//int iLine = 4;
		//engine->Con_NPrintf( iLine++, "mx = %f my = %f width = %d height = %d",
			//mx, my, ScreenWidth(), ScreenHeight());
		//engine->Con_NPrintf( iLine++, "main: %s, cycle: %.2f\n", GetSequenceName( m_pOuter->GetModelPtr(), m_pOuter->GetSequence() ), m_pOuter->GetCycle() );
	}
	else
	{

		x = ScreenWidth()/2;
		y = ScreenHeight()/2;

		// MattB - m_vecCrossHairOffsetAngle is the autoaim angle.
		// if we're not using autoaim, just draw in the middle of the 
		// screen
		/*
		if( m_vecCrossHairOffsetAngle != vec3_angle )
		{
			QAngle angles;
			Vector forward;
			Vector point, screen;

			// this code is wrong
			angles = m_curViewAngles + m_vecCrossHairOffsetAngle;
			AngleVectors( angles, &forward );
			VectorAdd( m_curViewOrigin, forward, point );
			ScreenTransform( point, screen );

			x += 0.5f * screen[0] * ScreenWidth() + 0.5f;
			y += 0.5f * screen[1] * ScreenHeight() + 0.5f;
		}*/
		if (bControllingTurret)
		{
			PaintTurretTextures();
			return;	// don't draw the normal cross hair in addition
		}
	}

	int nCrosshair = m_nCrosshairTexture;
	CASWHudMinimap* pMap= GET_HUDELEMENT( CASWHudMinimap );
	bool bMouseIsOverMinimap =  (pMap && pMap->UseDrawCrosshair(x, y));
	if (bMouseIsOverMinimap)
		nCrosshair = m_nMinimapDrawCrosshairTexture;
	
	if (nCrosshair != -1)
	{
		surface()->DrawSetColor(Color(255,255,255,255));
		surface()->DrawSetTexture(nCrosshair);
		int w = 32;
		int h = 32;
		surface()->DrawTexturedRect(x - w, y - h, x + w, y + h);
	}
	else if (m_pCrosshair)
	{
		m_pCrosshair->DrawSelf( 
				x - 0.5f * m_pCrosshair->Width(), 
				y - 0.5f * m_pCrosshair->Height(),
				m_clrCrosshair );
	}

	// icons attached to the cursor
	x += 32; y+= 16;	// move them down and to the right a bit
	if (m_bShowGiveAmmo)
	{
		// todo: this text should in the ammo report tooltip?
		const wchar_t *ammoName = g_pVGuiLocalize->Find(GetAmmoName(m_iShowGiveAmmoType));
		DrawAttachedIcon(m_nGiveAmmoTexture, x, y, ammoName);
	}
	else if (m_bShowGiveHealth)
	{
		DrawAttachedIcon(m_nGiveHealthTexture, x, y);
	}
}

void CASWHudCrosshair::DrawAttachedIcon(int iTexture, float &x, float &y, const wchar_t *text)
{
	if (iTexture == -1)
		return;
	surface()->DrawSetColor(Color(255,255,255,255));
	surface()->DrawSetTexture(iTexture);
	int w = 32;
	int h = 32;
	surface()->DrawTexturedRect(x - w, y - h, x + w, y + h);	
	x += w;
	if (text != 0)
	{
		char ansi[64];
		g_pVGuiLocalize->ConvertUnicodeToANSI(text, ansi, sizeof(ansi));
		g_pMatSystemSurface->DrawColoredText( m_hGiveAmmoFont, x, y, 255, 255, 255, 255, ansi );
		//surface()->DrawColoredText( m_hGiveAmmoFont, x, y, Color(255,255,255,255), text );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CASWHudCrosshair::SetCrosshairAngle( const QAngle& angle )
{
	VectorCopy( angle, m_vecCrossHairOffsetAngle );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CASWHudCrosshair::SetCrosshair( CHudTexture *texture, Color& clr )
{
	return;	// ignore for now, always draw the default crosshair
	m_pCrosshair = texture;
	m_clrCrosshair = clr;
}

//-----------------------------------------------------------------------------
// Purpose: Resets the crosshair back to the default
//-----------------------------------------------------------------------------
void CASWHudCrosshair::ResetCrosshair()
{
	SetCrosshair( m_pDefaultCrosshair, Color(255, 255, 255, 255) );
}

// find localized name for this ammo type - this must be kept in sync with the ammodefs in gamerules!!!
const char* CASWHudCrosshair::GetAmmoName(int iAmmoType)
{
	//Msg("Finding ammo name for ammo type %d\n", iAmmoType);
	switch (iAmmoType)
	{
		case 2: return "#asw_give_rifle_ammo"; break;
		case 4: return "#asw_give_autogun_ammo"; break;
		case 5: return "#asw_give_shotgun_ammo"; break;
		case 6: return "#asw_give_vindicator_ammo"; break;
		case 7: return "#asw_give_flamer_ammo"; break;
		case 8: return "#asw_give_pistol_ammo"; break;
		case 10: return "#asw_give_railgun_ammo"; break;
		case 21: return "#asw_give_pdw_ammo"; break;
		case 0:
		default: Msg("unknown ammo type: %d\n", iAmmoType); return "#asw_unknown_ammo_type";	break;	
	}
	return "#asw_unknown_ammo_type";
}

extern ConVar asw_weapon_max_shooting_distance;
ConVar asw_turret_cursor_blend("asw_turret_cursor_blend", "5.0f");
void CASWHudCrosshair::PaintTurretTextures()
{
	// draw border in centre of screen
	int h = ScreenHeight();
	int w = h * 1.333333f;
	int x = (ScreenWidth() * 0.5f) - (w * 0.5f);
	int y = 0;

	surface()->DrawSetColor(Color(255,255,255,255));

	if (m_nTurretBorder != -1)
	{		
		surface()->DrawSetTexture(m_nTurretBorder);
		surface()->DrawTexturedRect(x, y, x + w, y + h);
	}

	// draw black boxes either side
	//if (m_nBlackBarTexture != -1)
	//{
		//surface()->DrawSetTexture(m_nBlackBarTexture);
		//surface()->DrawTexturedRect(0, y, x, y + h);
		//surface()->DrawTexturedRect(x + w, y, x, y + h);
	//}

	// draw fancy brackets over all turret targets
	float fScale = (ScreenHeight() / 768.0f);
	int iBSize = fScale * 32.0f;
	for (int i=0;i<ASW_MAX_TURRET_TARGETS;i++)
	{
		C_BaseEntity *pEnt = m_TurretTarget[i];
		if (!pEnt)
			continue;

		// distance of each bracket part from the ent
		float fDist = fScale * 200.0f * (1.0f - m_fTurretTargetLock[i]);
		
		Vector pos = (pEnt->WorldSpaceCenter() - pEnt->GetAbsOrigin()) + pEnt->GetRenderOrigin();
		Vector screenPos;
		debugoverlay->ScreenPosition( pos, screenPos );
		surface()->DrawSetColor(Color(255,255,255,255.0f * m_fTurretTargetLock[i] ));

		surface()->DrawSetTexture(m_nLeftBracketTexture);
		int bx = screenPos[0] - fDist;
		int by = screenPos[1] - fDist;
		surface()->DrawTexturedRect(bx - iBSize, by - iBSize, bx + iBSize, by + iBSize);

		surface()->DrawSetTexture(m_nRightBracketTexture);
		bx = screenPos[0] + fDist;
		by = screenPos[1] - fDist;
		surface()->DrawTexturedRect(bx - iBSize, by - iBSize, bx + iBSize, by + iBSize);

		surface()->DrawSetTexture(m_nLowerBracketTexture);
		bx = screenPos[0];
		by = screenPos[1] + fDist;
		surface()->DrawTexturedRect(bx - iBSize, by - iBSize, bx + iBSize, by + iBSize);
	}

	// draw crosshair
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( pPlayer )
	{
		bool bControllingTurret = (pPlayer->GetMarine() && pPlayer->GetMarine()->IsControllingTurret());	
		if (bControllingTurret)
		{
			C_ASW_Remote_Turret *pTurret = pPlayer->GetMarine()->GetRemoteTurret();
			if (pTurret)
			{
				Vector vecWeaponSrc = pTurret->GetTurretMuzzlePosition();
				QAngle angFacing = pTurret->EyeAngles();
				Vector vecWeaponDir;
				AngleVectors(angFacing, &vecWeaponDir);

				// trace along until we hit something
				trace_t tr;
				UTIL_TraceLine(vecWeaponSrc, vecWeaponSrc + vecWeaponDir * 1200,	// fog range of the turret
					MASK_SHOT, pTurret, COLLISION_GROUP_NONE, &tr);
				//Msg("Tracing from %s ", VecToString(vecWeaponSrc));
				//Msg("at angle %s\n", VecToString(angFacing));
				
				Vector pos = tr.DidHit() ? tr.endpos : vecWeaponSrc + vecWeaponDir * 1200;
				Vector screenPos;
				debugoverlay->ScreenPosition( pos, screenPos );

				// paint a crosshair at that spot
				surface()->DrawSetColor(Color(255,255,255,255));
				surface()->DrawSetTexture(m_nTurretCrosshair);
				surface()->DrawTexturedRect(screenPos[0] - iBSize, screenPos[1] - iBSize,	// shift it up a bit to match where the gun actually fires (not sure why it's not matched already!)
											screenPos[0] + iBSize, screenPos[1] + iBSize);
			}
		}
	}

	// draw interlace/noise overlay
	if (m_nTurretTexture!=-1)
	{
		surface()->DrawSetColor(Color(255,255,255,255));
		surface()->DrawSetTexture(m_nTurretTexture);
		surface()->DrawTexturedRect(0, 0, ScreenWidth(), ScreenHeight());
	}
}

#define ASW_TURRET_TARGET_RANGE 800
ConVar asw_turret_dot("asw_turret_dot", "0.9", FCVAR_CHEAT, "Dot angle above which potential targets are shown in the remote turret view");
void CASWHudCrosshair::OnThink()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;
	bool bControllingTurret = (pPlayer->GetMarine() && pPlayer->GetMarine()->IsControllingTurret());	
	if (!bControllingTurret)
		return;

	C_ASW_Remote_Turret *pTurret = pPlayer->GetMarine()->GetRemoteTurret();
	if (!pTurret)
		return;

	Vector vecWeaponPos = pTurret->GetAbsOrigin();
	QAngle angWeapon = pTurret->EyeAngles();
	Vector vecWeaponDir;
	AngleVectors(angWeapon, &vecWeaponDir);

	// increase lock time of all targets and discard out of range/facing ones
	for (int k=0;k<ASW_MAX_TURRET_TARGETS;k++)
	{
		C_BaseEntity *pEnt = m_TurretTarget[k].Get();
		if (pEnt)
		{
			// validate the target
			bool bValid = true;
			Vector diff = pEnt->GetAbsOrigin() - vecWeaponPos;
			if (diff.Length() > ASW_TURRET_TARGET_RANGE || !pEnt->ShouldDraw())				
			{
				bValid = false;
			}
			else
			{
				diff.NormalizeInPlace();
				float flDot = diff.Dot(vecWeaponDir);
				if (flDot < asw_turret_dot.GetFloat())
					bValid = false;
					
			}
			// fade it in or out appropriately
			if (bValid)
			{
				if (m_fTurretTargetLock[k] < 1.0f)
				{
					m_fTurretTargetLock[k] += gpGlobals->frametime * 2;
					if (m_fTurretTargetLock[k] > 1.0f)
						m_fTurretTargetLock[k] = 1.0f;
				}
			}
			else
			{
				if (m_fTurretTargetLock[k] <= 0)
				{
					m_TurretTarget[k] = NULL;
				}
				else
				{
					m_fTurretTargetLock[k] -= gpGlobals->frametime * 2;
					if (m_fTurretTargetLock[k] < 0.0f)
						m_fTurretTargetLock[k] = 0.0f;
				}
			}
		}
	}

	// check for adding new targets to the array
	for (int i=0;i<g_ClientAimTargets.Count();i++)
	{			
		C_BaseEntity *pEnt = g_ClientAimTargets[i]->GetEntity();
		if (!pEnt || !g_ClientAimTargets[i]->IsAimTarget() || !pEnt->ShouldDraw())
			continue;
		
		// check he's in range
		Vector vecAlienPos = pEnt->WorldSpaceCenter();
		float flAlienDist = vecAlienPos.DistTo(vecWeaponPos);		
		if (flAlienDist > ASW_TURRET_TARGET_RANGE)
			continue;

		// check it's in front of us
		Vector dir = vecAlienPos - vecWeaponPos;
		dir.NormalizeInPlace();
		if (dir.Dot(vecWeaponDir) <= asw_turret_dot.GetFloat())
			continue;

		// we've got a possible target, add him to the list if he's not in there already
		bool bAlreadyInArray = false;
		int iSpace = -1;
		for (int k=0;k<ASW_MAX_TURRET_TARGETS;k++)
		{
			if (m_TurretTarget[k].Get() == pEnt)
			{
				bAlreadyInArray = true;
				break;
			}
			if (iSpace == -1 && m_TurretTarget[k].Get() == NULL)
				iSpace = k;
		}

		if (bAlreadyInArray)
			continue;

		if (iSpace != -1)
		{
			m_TurretTarget[iSpace] = pEnt;
			m_fTurretTargetLock[iSpace] = 0;
		}
	}
}
