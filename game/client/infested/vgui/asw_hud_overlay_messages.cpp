
#include "cbase.h"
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
#include "c_asw_weapon.h"

#include "convar.h"
#include "tier0/vprof.h"

#include "idebugoverlaypanel.h"
#include "engine/ivdebugoverlay.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui_controls/label.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;

#define ASW_SPECTATING_BAR_HEIGHT 0.06f

// shows various messages overlayed on the screen (e.g. INFESTED, POISONED, etc.)
class CASWHudOverlayMessages : public CASW_HudElement, public CHudNumericDisplay
{
	DECLARE_CLASS_SIMPLE( CASWHudOverlayMessages, CHudNumericDisplay );

public:
	CASWHudOverlayMessages( const char *pElementName );
	~CASWHudOverlayMessages();
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnThink();
	virtual void Paint();
	virtual void PaintOverlays();
	virtual void PaintSpectatingOverlay();
	virtual void DrawMessage(int row, char* buffer, int r, int g, int b);
	virtual void ApplySchemeSettings(IScheme *pScheme);
	virtual void PerformLayout();
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
	void UpdateSpectatingLabel();

	vgui::Label *m_pSpectatingLabel;
	CHandle<C_ASW_Marine> m_hLastSpectatingMarine;

	CPanelAnimationVar( vgui::HFont, m_hOverlayFont, "OverlayFont", "Default" );
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
};	

DECLARE_HUDELEMENT( CASWHudOverlayMessages );

CASWHudOverlayMessages::CASWHudOverlayMessages( const char *pElementName ) : CASW_HudElement( pElementName ), CHudNumericDisplay(NULL, "ASWHudOverlayMessages")
{
	//SetHiddenBits( HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pSpectatingLabel = new vgui::Label( this, "SpectatingLabel", "" );
	m_hLastSpectatingMarine = NULL;
}

CASWHudOverlayMessages::~CASWHudOverlayMessages()
{

}

void CASWHudOverlayMessages::Init()
{
	Reset();
}

void CASWHudOverlayMessages::Reset()
{
	SetLabelText(L" ");

	SetShouldDisplayValue(false);
	SetPaintBackgroundEnabled(false);
}

void CASWHudOverlayMessages::VidInit()
{
	Reset();
}


void CASWHudOverlayMessages::OnThink()
{
	VPROF_BUDGET( "CASWHudOverlayMessages::OnThink", VPROF_BUDGETGROUP_ASW_CLIENT );
	SetPaintEnabled(asw_draw_hud.GetBool());

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	bool bShowSpectating = ( pPlayer && pPlayer->GetSpectatingMarine() );

	m_pSpectatingLabel->SetVisible( bShowSpectating );
	if ( bShowSpectating && pPlayer->GetSpectatingMarine() != m_hLastSpectatingMarine.Get() )
	{
		UpdateSpectatingLabel();
		m_hLastSpectatingMarine = pPlayer->GetSpectatingMarine();
	}
}

void CASWHudOverlayMessages::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(0,0,0,0));
	m_pSpectatingLabel->SetFgColor(Color(255,255,255,255));
	m_pSpectatingLabel->SetContentAlignment(vgui::Label::a_northwest);
}

void CASWHudOverlayMessages::PerformLayout()
{
	BaseClass::PerformLayout();
	int iBorder = ((float) ScreenHeight() / 768.0f) * 8;
	int iBarHeight = ScreenHeight() * ASW_SPECTATING_BAR_HEIGHT;
	m_pSpectatingLabel->SetBounds(iBorder, iBorder, ScreenWidth() - (iBorder * 2), iBarHeight - iBorder*2 );
}

void CASWHudOverlayMessages::Paint()
{
	VPROF_BUDGET( "CASWHudOverlayMessages::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	BaseClass::Paint();
	PaintOverlays();
	PaintSpectatingOverlay();
}

void CASWHudOverlayMessages::UpdateSpectatingLabel()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetSpectatingMarine();
	if ( !pMarine )
		return;

	CASW_Marine_Profile *pProfile = pMarine->GetMarineProfile();
	if ( !pProfile )
		return;

	wchar_t wmarine[24];
	g_pVGuiLocalize->ConvertANSIToUnicode(pProfile->m_ShortName, wmarine, sizeof( wmarine ));	

	wchar_t wbuffer[128];
	if ( pMarine->GetCommander() && pMarine->IsInhabited() )
	{
		wchar_t wplayer[34];
		g_pVGuiLocalize->ConvertANSIToUnicode( pMarine->GetCommander()->GetPlayerName(), wplayer, sizeof( wplayer ));	
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find("#asw_spectating_player"), 2,
			wmarine, wplayer);
	}
	else
	{
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find("#asw_spectating_marine"), 1,
			wmarine );
	}
	
	m_pSpectatingLabel->SetText(wbuffer);
}

void CASWHudOverlayMessages::PaintSpectatingOverlay()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	if ( !pPlayer->GetSpectatingMarine() )
		return;

	// draw black bar
	int iBarHeight = ScreenHeight() * ASW_SPECTATING_BAR_HEIGHT;
	vgui::surface()->DrawSetColor( Color(255,255,255, asw_hud_alpha.GetInt()) );
	vgui::surface()->DrawSetTexture( m_nBlackBarTexture );
	vgui::surface()->DrawTexturedRect( 0, 0, ScreenWidth() + 1, iBarHeight);
}

void CASWHudOverlayMessages::PaintOverlays()
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	C_ASW_Marine *marine = dynamic_cast<C_ASW_Marine*>(local->GetMarine());
	if ( !marine || !marine->GetMarineResource())
		return;
	
	bool bReloading = marine->GetActiveASWWeapon() && marine->GetActiveASWWeapon()->IsReloading();
	bool bInfested = marine->IsInfested();
	bool bPoisoned = marine->m_fPoison > 0;
	bool bLowAmmo = marine->GetMarineResource()->IsLowAmmo();
	bool bFFGuard = marine->m_fFFGuardTime > gpGlobals->curtime;

	char buffer[64];
	int row = 0;

	if (!bReloading && !bInfested && !bPoisoned && !bLowAmmo && !bFFGuard)
		return;
	
	float f=(gpGlobals->curtime - int(gpGlobals->curtime) );
	if (f < 0) f = -f;
	if (f<=0.25 || (f>0.5 && f<=0.75))
	{		
		

		if (bInfested)
		{
			Q_snprintf(buffer, sizeof(buffer), "- INFESTED -");
			DrawMessage(row, buffer, 0, 255, 0);
			row++;
		}
		if (bPoisoned)
		{
			Q_snprintf(buffer, sizeof(buffer),  "- POISONED -");
			DrawMessage(row, buffer, 0, 255, 0);
			row++;
		}
		if (bReloading)
		{
			Q_snprintf(buffer, sizeof(buffer), "- RELOADING -");
			DrawMessage(row, buffer, 255, 0, 0);
			row++;
		}
		if (bFFGuard)
		{
			Q_snprintf(buffer, sizeof(buffer), "- FRIENDLY FIRE GUARD -");
			DrawMessage(row, buffer, 255, 0, 0);
			row++;
		}
		//else if (bLowAmmo)
		//{
			//Q_snprintf(buffer, sizeof(buffer), "- LOW AMMO -");
			//DrawMessage(row, buffer, 255, 255, 255);
			//row++;
		//}
	}	
}

void CASWHudOverlayMessages::DrawMessage(int row, char* buffer, int r, int g, int b)
{
	float xPos = ScreenWidth() * 0.5f;
	float yPos = ScreenHeight() * 0.2f;

	int wide = g_pMatSystemSurface->DrawTextLen(m_hOverlayFont, &buffer[0]);
	int tall = vgui::surface()->GetFontTall(m_hOverlayFont);
		
	// centre it on the x
	xPos -= (0.5f * wide);
	// count down rows
	yPos += tall * 1.5f * row;
	// drop shadow
	g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, xPos+1, yPos+1, 0, 0, 
		0, 200, &buffer[0]);
	// actual text
	g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, xPos, yPos, r, g, 
		b, 200, &buffer[0]);
}