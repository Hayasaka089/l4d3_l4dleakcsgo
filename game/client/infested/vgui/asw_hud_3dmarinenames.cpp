#include "cbase.h"
#include "asw_input.h"
#include "iinput.h"
#include "hud.h"
#include "hud_macros.h"
#include "view.h"

#include "iclientmode.h"

#define PAIN_NAME "sprites/%d_pain.vmt"

#include <keyvalues.h>
#include <vgui/isurface.h>
#include <vgui/isystem.h>
#include <vgui_controls/animationcontroller.h>

#include <vgui/ilocalize.h>

using namespace vgui;

#include <filesystem.h>
#include <keyvalues.h>

#include "asw_hudelement.h"
#include "hud_numericdisplay.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_marine_profile.h"
#include "c_asw_marine_resource.h"

#include "convar.h"
#include "tier0/vprof.h"
#include "idebugoverlaypanel.h"
#include "engine/ivdebugoverlay.h"
#include "vguimatsurface/imatsystemsurface.h"

#include "iasw_client_vehicle.h"
#include "c_playerresource.h"
#include "datacache/imdlcache.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/label.h>
#include "asw_util_shared.h"
#include "asw_weapon_medical_satchel_shared.h"
#include "asw_hud_objective.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;
extern ConVar asw_DebugAutoAim;
ConVar asw_player_names("asw_player_names", "1", 0, "Whether to show player names under marines or not");
ConVar asw_marine_edge_names("asw_marine_edge_names", "1", 0, "Prevent marine names from going off the edge of the screen");
ConVar asw_marine_numbers("asw_marine_numbers", "0", 0, "If set to 1, marines show their number next to their name in the main view.");
ConVar asw_world_healthbars("asw_world_healthbars", "0", FCVAR_NONE, "Shows health bars in the game world");

#define ASW_MAX_MARINE_NAMES 8

//-----------------------------------------------------------------------------
// Purpose: Shows the marines names drawn on top of the 3D view
//-----------------------------------------------------------------------------
class CASWHud3DMarineNames : public vgui::Panel, public CASW_HudElement
{
	DECLARE_CLASS_SIMPLE( CASWHud3DMarineNames, vgui::Panel );

public:
	CASWHud3DMarineNames( const char *pElementName );
	~CASWHud3DMarineNames();
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void Paint();
	virtual void OnThink();
	virtual void PaintMarineNameLabels();
	virtual void PaintAimingDebug();
	virtual void PaintMarineLabel(int index, C_ASW_Marine *pMarine, C_ASW_Marine_Resource *pMR);
	void PaintBoxesAroundUseEntities();
	void PaintBoxAround(C_BaseEntity* pEnt, int padding);
	virtual void ApplySchemeSettings(IScheme *pScheme);
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
	virtual void PaintAutoaimCrosshairOn(C_BaseEntity *pEnt);
	bool PaintHealthBar( C_ASW_Marine *pMarine, float xPos, float yPos );
	void PaintFontTest();
	
	// marine health tooltip stuff	
	void UpdateHealthTooltip();
	void SetHealthMarine(C_ASW_Marine *pMarine);
	float m_fHealthAlpha;
	CHandle<C_ASW_Marine> m_hHealthQueuedMarine;
	CHandle<C_ASW_Marine> m_hHealthMarine;
	bool m_bHealthQueuedMarine;

	CPanelAnimationVar( vgui::HFont, m_hMarineNameFont, "MarineNameFont", "Default" );
	CPanelAnimationVar( vgui::HFont, m_hSmallMarineNameFont, "SmallMarineNameFont", "VerdanaSmall" );
	CPanelAnimationVar( vgui::HFont, m_hPlayerNameFont, "PlayerNameFont", "VerdanaSmall" );
	CPanelAnimationVarAliasType( int, m_nMarinePointerTexture, "MarinePointerTexture", "vgui/swarm/HUD/MarinePointer", "textureid" );
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );	
	CPanelAnimationVarAliasType( int, m_nAutoaimCrosshairTexture, "AutoaimCrosshairTexture", "vgui/swarm/HUD/AutoAimCrosshair", "textureid" );	
	CPanelAnimationVarAliasType( int, m_nWhiteTexture, "WhiteTexture", "vgui/white", "textureid" );
	CPanelAnimationVarAliasType( int, m_nHorizHealthBar, "HealthBarTexture", "vgui/swarm/HUD/HorizHealthBar", "textureid" );
};


DECLARE_HUDELEMENT( CASWHud3DMarineNames );

CASWHud3DMarineNames::CASWHud3DMarineNames( const char *pElementName ) : vgui::Panel( GetClientMode()->GetViewport(), "ASWHud3DMarineNames" ), CASW_HudElement( "ASWHud3DMarineNames" )
{
	SetHiddenBits( HIDEHUD_REMOTE_TURRET );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
}

CASWHud3DMarineNames::~CASWHud3DMarineNames()
{

}

void CASWHud3DMarineNames::Init()
{
	Reset();
}

void CASWHud3DMarineNames::Reset()
{	
	SetPaintBackgroundEnabled(false);

	m_hHealthQueuedMarine = NULL;
	m_hHealthMarine = NULL;
	m_bHealthQueuedMarine = false;
	m_fHealthAlpha = 0;
}

void CASWHud3DMarineNames::VidInit()
{
	Reset();
}

void CASWHud3DMarineNames::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(0,0,0,0));
	m_hMarineNameFont = ASW_GetDefaultFont(false);
}

void CASWHud3DMarineNames::OnThink()
{
	BaseClass::OnThink();
	UpdateHealthTooltip();
}

void CASWHud3DMarineNames::Paint()
{
	VPROF_BUDGET( "CASWHud3DMarineNames::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	BaseClass::Paint();
	//PaintFontTest();
	MDLCACHE_CRITICAL_SECTION();
	PaintMarineNameLabels();	
	PaintBoxesAroundUseEntities();
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		// check for drawing autoaim crosshair
		if (pPlayer->m_ASWLocal.m_hAutoAimTarget.Get() && pPlayer->GetMarine())
		{
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			C_ASW_Marine_Resource *pMR = pMarine->GetMarineResource();
			if (pMR && pMR->IsFiring())
			{
				C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
				if (pWeapon->IsOffensiveWeapon())
					PaintAutoaimCrosshairOn(pPlayer->m_ASWLocal.m_hAutoAimTarget.Get());
			}			
		}
		if (pPlayer->GetHighlightEntity())
		{
			PaintBoxAround(pPlayer->GetHighlightEntity(), 6);
		}
	}

	if (asw_DebugAutoAim.GetBool())
		PaintAimingDebug();
}

void CASWHud3DMarineNames::PaintAutoaimCrosshairOn(C_BaseEntity *pEnt)
{
	if (!pEnt)
		return;

	Vector pos = (pEnt->WorldSpaceCenter() - pEnt->GetAbsOrigin()) + pEnt->GetRenderOrigin();
	Vector screenPos;
	debugoverlay->ScreenPosition( pos, screenPos );

	surface()->DrawSetColor(Color(255,255,255,255));
	surface()->DrawSetTexture(m_nAutoaimCrosshairTexture);

	int xhair_size = 26.0f * (ScreenHeight() / 768.0f);

	Vertex_t points[4] = 
	{ 
	Vertex_t( Vector2D(screenPos.x - xhair_size, screenPos.y - xhair_size), Vector2D(0,0) ), 
	Vertex_t( Vector2D(screenPos.x + xhair_size, screenPos.y - xhair_size), Vector2D(1,0) ), 
	Vertex_t( Vector2D(screenPos.x + xhair_size, screenPos.y + xhair_size), Vector2D(1,1) ), 
	Vertex_t( Vector2D(screenPos.x - xhair_size, screenPos.y + xhair_size), Vector2D(0,1) ) 
	}; 
	surface()->DrawTexturedPolygon( 4, points );
}

void CASWHud3DMarineNames::PaintBoxAround(C_BaseEntity* pEnt, int padding)
{
	// find the volume this entity takes up
		Vector mins, maxs;
		//mins = pEnt->WorldAlignMins() + pEnt->GetAbsOrigin();
		//maxs = pEnt->WorldAlignMaxs() + pEnt->GetAbsOrigin();
		pEnt->GetRenderBoundsWorldspace(mins,maxs);


		// pull out all 8 corners of this volume
		Vector worldPos[8];
		Vector screenPos[8];
		worldPos[0] = mins;
		worldPos[1] = mins; worldPos[1].x = maxs.x;
		worldPos[2] = mins; worldPos[2].y = maxs.y;
		worldPos[3] = mins; worldPos[3].z = maxs.z;
		worldPos[4] = mins;
		worldPos[5] = maxs; worldPos[5].x = mins.x;
		worldPos[6] = maxs; worldPos[6].y = mins.y;
		worldPos[7] = maxs; worldPos[7].z = mins.z;

		// convert them to screen space
		for (int k=0;k<8;k++)
		{
			debugoverlay->ScreenPosition( worldPos[k], screenPos[k] );
		}

		// find the rectangle bounding all screen space points
		Vector topLeft = screenPos[0];
		Vector bottomRight = screenPos[0];
		for (int k=0;k<8;k++)
		{
			topLeft.x = min(screenPos[k].x, topLeft.x);
			topLeft.y = min(screenPos[k].y, topLeft.y);
			bottomRight.x = max(screenPos[k].x, bottomRight.x);
			bottomRight.y = max(screenPos[k].y, bottomRight.y);
		}
		int BracketSize = padding;	// todo: set by screen res?

		// pad it a bit
		topLeft.x -= BracketSize * 2;
		topLeft.y -= BracketSize * 2;
		bottomRight.x += BracketSize * 2;
		bottomRight.y += BracketSize * 2;

		// draw it
		vgui::surface()->DrawSetColor(Color(255,255,255,192));
		
		vgui::surface()->DrawLine(topLeft.x, topLeft.y, topLeft.x + BracketSize, topLeft.y);
		vgui::surface()->DrawLine(topLeft.x, topLeft.y, topLeft.x, topLeft.y + BracketSize);
		vgui::surface()->DrawLine(topLeft.x, bottomRight.y, topLeft.x + BracketSize, bottomRight.y);
		vgui::surface()->DrawLine(topLeft.x, bottomRight.y, topLeft.x, bottomRight.y - BracketSize);
		vgui::surface()->DrawLine(bottomRight.x, topLeft.y, bottomRight.x - BracketSize, topLeft.y);
		vgui::surface()->DrawLine(bottomRight.x, topLeft.y, bottomRight.x, topLeft.y + BracketSize);
		vgui::surface()->DrawLine(bottomRight.x, bottomRight.y, bottomRight.x, bottomRight.y - BracketSize);
		vgui::surface()->DrawLine(bottomRight.x, bottomRight.y, bottomRight.x - BracketSize, bottomRight.y);
}

void CASWHud3DMarineNames::PaintBoxesAroundUseEntities()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer || !pPlayer->GetMarine() || pPlayer->GetMarine()->GetHealth() <= 0)
		return;

	//for (int i=0;i<pPlayer->GetNumUseEntities();i++)
	int i = 0;
	if (pPlayer->GetNumUseEntities()>0)
	{
		C_BaseEntity* pEnt = pPlayer->GetUseEntity(i);
		if (!pEnt)
			return;

		IASW_Client_Usable_Entity* pUsable = dynamic_cast<IASW_Client_Usable_Entity*>(pEnt);
		if (pUsable && pUsable->ShouldPaintBoxAround())
		{
			PaintBoxAround(pEnt, 6);
		}
	}	
}

void CASWHud3DMarineNames::PaintMarineNameLabels()
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	int count = 0;
	int my_count = 0;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
		if (pMR && pMR->GetHealthPercent() > 0)
		{
			C_ASW_Marine *pMarine = pMR->GetMarineEntity();
			if (pMarine)
			{
				if (pMarine->GetCommander() == local)
				{
					PaintMarineLabel(my_count, pMarine, pMR);
					my_count++;
				}
				else
					PaintMarineLabel(-1, pMarine, pMR);
				count++;
			}
		}		
	}
}

void CASWHud3DMarineNames::PaintMarineLabel(int iMyMarineNum, C_ASW_Marine *pMarine, C_ASW_Marine_Resource *pMR)
{	
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;	

	C_ASW_Marine *pLocalMarine = local->GetMarine();

	if (!pMarine)
		return;
	// get the marine name
	char marinename[16];
	CASW_Marine_Profile* pProfile = pMarine->GetMarineProfile();
	if (!pProfile)
		return;
	
	if (iMyMarineNum >= 0 && asw_marine_numbers.GetBool()
		&& (iMyMarineNum > 0 || (ASWGameResource() && ASWGameResource()->GetNumMarines(local, true) > 1) ) )	// makes sure we have more than one marine (no point drawing numbers if we only have 1)
		Q_snprintf(marinename, sizeof(marinename), "%d. %s", iMyMarineNum+1, pProfile->m_ShortName);
	else
		Q_snprintf(marinename, sizeof(marinename), "%s", pProfile->m_ShortName);

	if (pMarine->entindex() == ASWInput()->ASW_GetOrderingMarine())
	{
		PaintBoxAround(pMarine, 6);
	}
	
	// get the name of the player using this marine, if needed	
	bool bShowPlayerName =  (gpGlobals->maxClients > 1 && asw_player_names.GetBool() && pMR->m_iCommanderIndex != -1 && g_PR->IsConnected(pMR->m_iCommanderIndex));
	char playername[32];
	if (bShowPlayerName)
	{
		Q_snprintf(playername, sizeof(playername), "(%s)", g_PR->GetPlayerName(pMR->m_iCommanderIndex));
		// asw temp for spatial
		//Q_snprintf(playername, sizeof(playername), "(%s) %d", pMarine->IsEFlagSet(EFL_DIRTY_SPATIAL_PARTITION) ? "DIRTY" : "NOT DIRTY", pMarine->GetEFlags());
	}	

	// find the color to use
	int r, g, b;
	r = g = b = 255;
	if (local->GetMarine() == pMarine)	// yellow if currently selected marine
	{
		b = 0;
	}
	else if (pMR->IsInhabited())		// other player's inhabited marines go blue
	{
		r = 0; g = 114; b = 188;
	}

	// if marine is injured and we're controlling a medic pulse it red	
	if (pLocalMarine && pLocalMarine->GetMarineProfile() && pLocalMarine->GetMarineProfile()->m_bFirstAid)
	{
		float diffr = (255.0f - r) * pMarine->m_fRedNamePulse;
		float diffg = (0.0f - g) * pMarine->m_fRedNamePulse;
		float diffb = (0.0f - b) * pMarine->m_fRedNamePulse;
		r += diffr;
		g += diffg;
		b += diffb;
	}	

	// find the position of this marine
	Vector screenPos;
	Vector MarinePos = pMarine->GetRenderOrigin();
	if (pMarine->IsInVehicle() && pMarine->GetASWVehicle() && pMarine->GetASWVehicle()->GetEntity())
	{
		MarinePos = pMarine->GetASWVehicle()->GetEntity()->GetAbsOrigin();
		if (gpGlobals->maxClients>1 && pMarine->GetClientsideVehicle() && pMarine->GetClientsideVehicle()->GetEntity())
			MarinePos = pMarine->GetClientsideVehicle()->GetEntity()->GetAbsOrigin();		
	}
	
	bool bResult = !debugoverlay->ScreenPosition( MarinePos - Vector(0,10,0), screenPos );
	if (!bResult)
	{
		// if marine is behind the player, convert it to a shortened vector, so it doesn't go behind the plane of the camera
		Vector vecCameraFocus;
		QAngle ang;
		int omx, omy;
		UTIL_ASW_GetCameraLocation(local, vecCameraFocus, ang, omx, omy, false);
		 //= local->EyePosition();
		Vector offset;		
		//ang[PITCH] = ::input->ASW_GetCameraPitch();
		//ang[YAW] = cam_idealyaw.GetFloat();
		//ang[ROLL] = 0;
		AngleVectors(ang, &offset);
		if (::input->CAM_IsThirdPerson())
			offset *= ASWInput()->ASW_GetCameraDist();
		vecCameraFocus += offset;
		Vector dir = MarinePos - vecCameraFocus;
		VectorNormalize(dir);
		MarinePos = vecCameraFocus + dir * 500;
		bResult = !debugoverlay->ScreenPosition( MarinePos - Vector(0,10,0), screenPos );
	}

	if (bResult) 
	{
		int xPos		= screenPos[0];
		int yPos		= screenPos[1];
		
		int mx = g_pMatSystemSurface->DrawTextLen(m_hPlayerNameFont, &marinename[0]);
		int my = vgui::surface()->GetFontTall(m_hMarineNameFont);
		
		yPos += my;			// move it down a line

		vgui::HFont font = m_hMarineNameFont;

		bool bOffEdge = false;
		int x_edge = 0;
		int y_edge = 0;
		float fScale = ScreenWidth() / 768.0f;
		int iArrowSize = 10 * fScale;
		if (asw_marine_edge_names.GetBool())
		{
			// stop names from going off the edge of the screen
			int xLimit = ScreenWidth() - mx;
			int yLimit = ScreenHeight() - my * 2 - iArrowSize * 0.25f;;			
			int minx = mx;
			int miny = my + iArrowSize * 0.25f;
			
			bOffEdge = (xPos < minx || xPos > xLimit || yPos < miny || yPos > yLimit);
			if (bOffEdge)
			{

				font = m_hSmallMarineNameFont;
				int screenhalfx = (ScreenWidth() * 0.5f);
				int screenhalfy = (ScreenHeight() * 0.5f);
				// the name is off the edge, calculate a better position to draw at than clipped (which changes direction)
				int diffx = xPos - screenhalfx;	// grab the direction of the marine
				int diffy = yPos - screenhalfy;

				// find intersection point with the right edge of the screen
				bool bFound = false;
				if (diffx != 0)
				{
					float yxratio = float(diffy) / float(diffx);
					int right_x = screenhalfx;
					int right_y = yxratio * right_x;

					if (right_y >= -screenhalfy && right_y <= screenhalfy)
					{
						// we've found a valid side edge to use
						if (diffx > 0)
						{
							xPos = screenhalfx + right_x;
							yPos = screenhalfy + right_y;
							x_edge = 1;
						}
						else
						{
							xPos = screenhalfx - right_x;
							yPos = screenhalfy - right_y;
							x_edge = 1;
						}
						bFound = true;
					}
				}

				if (!bFound)				
				{
					// find the intersection point with the top edge
					if (diffy != 0)
					{
						float xyratio = float(diffx) / float(diffy);						
						int top_y = screenhalfy;
						int top_x = xyratio * top_y;

						if (top_x >= -screenhalfx && top_x <= screenhalfx)
						{
							// we've found a valid top/bottom edge to use
							if (diffy > 0)
							{
								xPos = screenhalfx + top_x;
								yPos = screenhalfy + top_y;
								y_edge = 1;
							}
							else
							{
								xPos = screenhalfx - top_x;
								yPos = screenhalfy - top_y;
								y_edge = -1;
							}
							bFound = true;
						}
					}
				}
			}
					
			if (xPos < minx)
			{
				xPos=minx;
				bOffEdge = true;
			}
			else if (xPos > xLimit)
			{
				xPos = xLimit;
				bOffEdge = true;
			}
			if (yPos < miny)
			{
				yPos = miny;
				bOffEdge = true;
			}
			else if (yPos > yLimit)
			{
				yPos = yLimit;
				bOffEdge = true;
			}
		}		
						
		// draw a red pointing arrow if the marine is off the edge of the screen
		if (bOffEdge)
		{
			Vector vecFacing(xPos - (ScreenWidth() * 0.5f), yPos - (ScreenHeight() * 0.5f), 0);
			float fFacingYaw = -UTIL_VecToYaw(vecFacing);
			Vector2D arrow_center(xPos, yPos);
			
			// adjust the arrow position depending on which edge we're on
			if (y_edge < 0 || x_edge < 0 || x_edge > 0)
			{
				// can just leave it above the writing
				arrow_center.y -= (iArrowSize*0.75f);
			}
			else if (y_edge > 0)
			{
				// put it below the writing
				arrow_center.y += (my + iArrowSize*0.75f);
			}
			
			Vector vecCornerTL(-iArrowSize, -iArrowSize, 0);
			Vector vecCornerTR(iArrowSize, -iArrowSize, 0);
			Vector vecCornerBR(iArrowSize, iArrowSize, 0);
			Vector vecCornerBL(-iArrowSize, iArrowSize, 0);
			Vector vecCornerTL_rotated, vecCornerTR_rotated, vecCornerBL_rotated, vecCornerBR_rotated;

			// rotate it by our facing yaw
			QAngle angFacing(0, -fFacingYaw, 0);
			VectorRotate(vecCornerTL, angFacing, vecCornerTL_rotated);
			VectorRotate(vecCornerTR, angFacing, vecCornerTR_rotated);
			VectorRotate(vecCornerBR, angFacing, vecCornerBR_rotated);
			VectorRotate(vecCornerBL, angFacing, vecCornerBL_rotated);
			
			surface()->DrawSetColor(Color(255,255,255,255));
			surface()->DrawSetTexture(m_nMarinePointerTexture);
			//surface()->DrawTexturedRect(Dest1X,Dest1Y,Dest2X,Dest2Y);
			Vertex_t points[4] = 
			{ 
			Vertex_t( Vector2D(arrow_center.x + vecCornerTL_rotated.x, arrow_center.y + vecCornerTL_rotated.y), Vector2D(0,0) ), 
			Vertex_t( Vector2D(arrow_center.x + vecCornerTR_rotated.x, arrow_center.y + vecCornerTR_rotated.y), Vector2D(1,0) ), 
			Vertex_t( Vector2D(arrow_center.x + vecCornerBR_rotated.x, arrow_center.y + vecCornerBR_rotated.y), Vector2D(1,1) ), 
			Vertex_t( Vector2D(arrow_center.x + vecCornerBL_rotated.x, arrow_center.y + vecCornerBL_rotated.y), Vector2D(0,1) ) 
			}; 
			surface()->DrawTexturedPolygon( 4, points );
		}

		if ( asw_world_healthbars.GetBool() && !bOffEdge )
		{
			if ( PaintHealthBar( pMarine, xPos, yPos ) )
			{
				yPos += my;
			}
		}

		xPos -= 0.5f * mx;	// centre it on the x
						
		// drop shadow
		g_pMatSystemSurface->DrawColoredText(font, xPos+1, yPos+1, 0, 0, 
			0, 200, &marinename[0]);
		// actual text
		g_pMatSystemSurface->DrawColoredText(font, xPos, yPos, r, g, 
			b, 200, &marinename[0]);
				
		if (!bOffEdge)
		{
			if (bShowPlayerName)
			{
				int px = g_pMatSystemSurface->DrawTextLen(m_hPlayerNameFont, &playername[0]);
				//int py = vgui::surface()->GetFontTall(m_hPlayerNameFont);
				int diff = mx - px;
				xPos += diff * 0.5f;
				yPos += my;			// move it down a line	

				//drop shadow
				g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, xPos+1, yPos+1, 0, 0, 
					0, 200, &playername[0]);
				// actual text
				g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, xPos, yPos, r, g, 
					b, 200, &playername[0]);

			}
			bool bShowMarineHealth = (m_fHealthAlpha > 0 && m_hHealthMarine.Get() == pMarine);			
			if (bShowMarineHealth)
			{
				char marinehealth[32];
				int health = 100.0f * pMR->GetHealthPercent();
				Q_snprintf(marinehealth, sizeof(marinehealth), "Health: %d%%", health);

				// color health based on injuries
				int hr = 255;
				int hg = 255;
				int hb = 255;
				
				if (health < 33)
				{
					hg = hb = 0;
				}
				else if (health < 66)
				{
					hg = 255.0f * ((float(health) - 33.0f) / 34.0f);
					hb = 0;
				}
				else
				{
					hb = 255.0f * ((float(health) - 66.0f) / 34.0f);
				}


				int px = g_pMatSystemSurface->DrawTextLen(m_hMarineNameFont, "%s", marinehealth);
				int diff = mx - px;
				int padding = (ScreenHeight() / 768.0f) * 2.0f;
				int xpadding = padding * 2;
				xPos += diff * 0.5f;
				yPos += my;			// move it down a line	

				// black box
				vgui::surface()->DrawSetColor(Color(255,255,255,m_fHealthAlpha * asw_hud_alpha.GetInt()));
				vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
				vgui::Vertex_t points[4] = 
				{ 
				vgui::Vertex_t( Vector2D(xPos-xpadding,		yPos),			Vector2D(0,0) ), 
				vgui::Vertex_t( Vector2D(xPos+xpadding + px,	yPos),			Vector2D(1,0) ), 
				vgui::Vertex_t( Vector2D(xPos+xpadding + px,	yPos + my + padding * 2),		Vector2D(1,1) ),
				vgui::Vertex_t( Vector2D(xPos-xpadding,		yPos + my + padding * 2),		Vector2D(0,1) )
				};
				vgui::surface()->DrawTexturedPolygon( 4, points );

				yPos += padding;

				//drop shadow				
				//g_pMatSystemSurface->DrawColoredText(m_hMarineNameFont, xPos+1, yPos+1, 0, 0, 
					//0, a, &marinehealth[0]);
				// actual text
				int a = 200.0f * m_fHealthAlpha;
				g_pMatSystemSurface->DrawColoredText(m_hMarineNameFont, xPos, yPos, hr, hg, 
					hb, a, "%s", marinehealth);
			}
		}
	}
}

#define PORTRAIT_SIZE (66.0f * fScale)

bool CASWHud3DMarineNames::PaintHealthBar( C_ASW_Marine *pMarine, float xPos, float yPos )
{
	if ( !pMarine || !pMarine->GetMarineResource() )
		return false;

	float fScale = ( ScreenWidth() / 768.0f ) * 0.6f;
	xPos -= PORTRAIT_SIZE * 0.5f;
	int portrait_size = PORTRAIT_SIZE;
	int portrait_x = xPos;
	int portrait_y = yPos;

	vgui::surface()->DrawSetColor(Color(255,255,255,255));
	// draw black back
	vgui::surface()->DrawSetTexture(m_nBlackBarTexture);

	// draw health bar
	int bar_y = portrait_y + (2 * fScale);
	int bar_height = 7 * fScale;
	int bar_y2 = bar_y + bar_height;
	float fHealth = pMarine->GetMarineResource()->GetHealthPercent();
	if (pMarine->GetMarineResource()->m_bHealthHalved)		// if he was wounded from the last mission, halve the size of his health bar
	{
		fHealth *= 0.5f;
	}
	int health_pixels = (portrait_size * fHealth);

	if (fHealth > 0 && health_pixels <= 0)
		health_pixels = 1;
	int bar_x2 = portrait_x + health_pixels;
	// black part first
	vgui::surface()->DrawTexturedRect(portrait_x, bar_y, portrait_x + portrait_size, bar_y2);

	// if he's wounded, draw a grey part
	if (pMarine->GetMarineResource()->m_bHealthHalved)
	{
		vgui::surface()->DrawSetTexture(m_nWhiteTexture);
		vgui::surface()->DrawSetColor(Color(128,128,128,255));
		vgui::surface()->DrawTexturedRect(portrait_x + (portrait_size * 0.5f), bar_y, portrait_x + portrait_size, bar_y2);
		vgui::surface()->DrawSetColor(Color(255,255,255,255));
	}

	// red part
	vgui::surface()->DrawSetTexture(m_nHorizHealthBar);
	vgui::Vertex_t hpoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),		Vector2D(fHealth,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),		Vector2D(fHealth,1) ), 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y2),	Vector2D(0,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hpoints );


	// draw hurt over the top
	if (m_nWhiteTexture!=-1 && pMarine->GetMarineResource()->GetHurtPulse() > 0)
	{
		vgui::surface()->DrawSetColor(Color(128,0,0,255.0f * pMarine->GetMarineResource()->GetHurtPulse()));
		vgui::surface()->DrawSetTexture(m_nWhiteTexture);
		vgui::surface()->DrawTexturedPolygon( 4, hpoints );
	}

	// draw a green bit at the end of the health bar if he's infested
	if (pMarine->GetMarineResource()->IsInfested())
	{
		float fInfestPercent = pMarine->GetMarineResource()->GetInfestedPercent();
		if (fInfestPercent > fHealth)
			fInfestPercent = fHealth;
		vgui::surface()->DrawSetTexture(m_nWhiteTexture);
		vgui::surface()->DrawSetColor(Color(0,255,0,255));
		int fOffset = (fHealth - fInfestPercent) * portrait_size;			
		vgui::surface()->DrawTexturedRect(portrait_x + fOffset, bar_y, bar_x2, bar_y2);			
		vgui::surface()->DrawSetColor(Color(255,255,255,255));
	}
	return true;
}

extern void ASW_GetLineCircle(int index, float &alien_x, float &alien_y, float &alien_radius, float &marine_x, float &marine_y, Vector2D &LineDir, int &iCol);
void CASWHud3DMarineNames::PaintAimingDebug()
{
	vgui::surface()->DrawSetColor(Color(255,255,255,192));
	for (int i=0;i<25;i++)
	{
		float alien_x, alien_y, alien_radius, marine_x, marine_y;
		int col;
		Vector2D Line;
		ASW_GetLineCircle(i, alien_x, alien_y, alien_radius, marine_x, marine_y, Line, col);
		if (alien_radius != 0)
		{
			if (col == 0)
				g_pMatSystemSurface->DrawColoredCircle(alien_x, alien_y, alien_radius, 255, 0, 0, 255);
			else
				g_pMatSystemSurface->DrawColoredCircle(alien_x, alien_y, alien_radius, 255, 255, 255, 255);
			//g_pMatSystemSurface->DrawColoredCircle(marine_x, marine_y, alien_radius, 255, 0, 0, 255);
			vgui::surface()->DrawLine(marine_x, marine_y, marine_x + Line.x * 100, marine_y + Line.y * 100);
		}	
	}
}


void CASWHud3DMarineNames::UpdateHealthTooltip()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		if (pPlayer->GetMarine() && dynamic_cast<C_ASW_Weapon_Medical_Satchel*>(pPlayer->GetMarine()->GetActiveASWWeapon()))
		{			
			C_ASW_Marine* pHealMarine = dynamic_cast<C_ASW_Marine*>(pPlayer->GetHighlightEntity());
			SetHealthMarine(pHealMarine);
		}
		else
		{
			SetHealthMarine(NULL);
		}		
	}
	// fade in/out as the marine changes
	if (m_bHealthQueuedMarine)
	{
		// if we have a marine queued up, we better fade out
		m_fHealthAlpha -= gpGlobals->frametime * 5;

		if (m_fHealthAlpha <= 0)
		{
			// finished fading out, set our new marine and clear the queued
			//Msg("Put queued marine over: %d\n", m_hHealthQueuedMarine.Get() ? m_hHealthQueuedMarine.Get()->entindex() : 0);
			m_hHealthMarine = m_hHealthQueuedMarine;			
			m_hHealthQueuedMarine = NULL;
			m_bHealthQueuedMarine = false;			
			m_fHealthAlpha = 0;
		}
	}
	else if (m_hHealthMarine.Get())
	{
		// no queue and a valid current, make sure it's shown
		m_fHealthAlpha += gpGlobals->frametime * 5;
		if (m_fHealthAlpha > 1.0f)
			m_fHealthAlpha = 1.0f;
	}
	//Msg("htt: a:%f m:%d q:%d\n", m_fHealthAlpha, m_hHealthMarine.Get() ? m_hHealthMarine.Get()->entindex() : 0,
		//m_hHealthQueuedMarine.Get() ? m_hHealthQueuedMarine.Get()->entindex() : 0);
	
	// check for updating health
	C_ASW_Marine* pMarine = m_hHealthMarine.Get();
	
	// hide the panel if we have no marine to report on
	if (!pMarine && m_fHealthAlpha > 0)
	{
		if (!m_bHealthQueuedMarine)
		{
			m_hHealthQueuedMarine = NULL;
			m_bHealthQueuedMarine = true;	
		}		
	}
}

void CASWHud3DMarineNames::SetHealthMarine(C_ASW_Marine *pMarine)
{
	if (m_hHealthMarine.Get() != pMarine && !(m_bHealthQueuedMarine && pMarine == m_hHealthQueuedMarine.Get()))
	{
		m_hHealthQueuedMarine = pMarine;
		m_bHealthQueuedMarine = true;		
	}
}

static const char* s_FontTestNames[]={
	"Sansman8",
	"Sansman9",
	"Sansman10",
	"Sansman11",
	"Sansman12",
	"Sansman13",
	"Sansman14",
	"Sansman16",
	"Sansman17",
	"Sansman18",
	"Sansman19",
	"Sansman20"
};

void CASWHud3DMarineNames::PaintFontTest()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	if (!pScheme)
		return;
	
	int num_fonts = NELEMS(s_FontTestNames);
	int y = ScreenHeight() * 0.1f;
	int x = ScreenHeight() * 0.3f;
	for (int i=0;i<num_fonts;i++)
	{
		vgui::HFont hFont = pScheme->GetFont(s_FontTestNames[i], false);
		g_pMatSystemSurface->DrawColoredText(hFont, x, y, 255, 255, 
					255, 255, "%s Bastille", s_FontTestNames[i]);
		y += vgui::surface()->GetFontTall(hFont);
	}

	vgui::HFont hFont = pScheme->GetFont("Default");
	g_pMatSystemSurface->DrawColoredText(hFont, x, y, 255, 255, 
				255, 255, "Default Bastille");
	y += vgui::surface()->GetFontTall(hFont);
}