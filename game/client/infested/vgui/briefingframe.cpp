#include "cbase.h"
#include "briefingframe.h"
#include "vgui\briefingimagepanel.h"
#include "vgui\briefingpropertysheet.h"
#include "vgui\missionpanel.h"
#include "vgui\rosterpanel.h"
#include "vgui\briefingstartbutton.h"
#include "vgui\briefingoptionspanel.h"
#include "vgui\loadoutpanel.h"
#include "c_asw_player.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>
#include <vgui_controls/button.h>
#include "asw_hud_chat.h"
#include "fadeinpanel.h"
#include "iclientmode.h"
#include "vgui_controls/animationcontroller.h"
#include "c_user_message_register.h"
#include "clientmode_asw.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BriefingFrame::BriefingFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
	vgui::Frame(parent, panelName, showTaskbarIcon)
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetTitle("Briefing", true );
	SetPos(0,0);
	SetMoveable(false);
	SetSizeable(false);
	SetMenuButtonVisible(false);
	SetMaximizeButtonVisible(false);
	SetMinimizeToSysTrayButtonVisible(false);
	SetCloseButtonVisible(false);
	SetTitleBarVisible(false);
	SetAlpha(0.3f);
	SetPaintBackgroundEnabled(false);

	// our backdrop image panel
	m_pBackdrop = new BriefingImagePanel( this, "BriefingBackdrop" );
	m_pBackdrop->SetVisible( true );		

	// our tabbed sheet
	m_pBriefingPropertySheet = new BriefingPropertySheet( m_pBackdrop, "BriefingSheet");
	m_pBriefingPropertySheet->SetPos(0,0);
	m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());
	m_pBriefingPropertySheet->SetVisible(true);
		
	// create our mission panel
	m_pMissionPanel = new MissionPanel(m_pBriefingPropertySheet, "MissionPanel");

	// create roster panel
	m_pRosterPanel = new RosterPanel(m_pBriefingPropertySheet, "RosterPanel");
	
	// equip panel
	m_pLoadoutPanel = new LoadoutPanel(m_pBriefingPropertySheet, "LoadoutPanel");

	m_pOptionsPanel = new BriefingOptionsPanel(m_pBriefingPropertySheet, "OptionsPanel");

	m_pBriefingPropertySheet->SetTabWidth(ScreenWidth()/6.0f);
	m_pBriefingPropertySheet->AddPageCustomButton(m_pMissionPanel, "MISSION", scheme);
	m_pBriefingPropertySheet->AddPageCustomButton(m_pRosterPanel, "ROSTER", scheme);
	m_pBriefingPropertySheet->AddPageCustomButton(m_pLoadoutPanel, "EQUIP", scheme);
	//m_pBriefingPropertySheet->AddPageCustomButton(collection, "MEDALS", scheme);
	m_pBriefingPropertySheet->AddPageCustomButton(m_pOptionsPanel, "OPTIONS", scheme);	
	m_pBriefingPropertySheet->SetActivePage(m_pMissionPanel);
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->SetFocusPanel(m_pBriefingPropertySheet->GetTab(0), false);
		*/

	//start ready button
	m_pStartButton = new BriefingStartButton( m_pBackdrop, "BriefingStartButton", "#asw_button_start");

	RequestFocus();
	SetVisible(true);
	SetEnabled(true);
	// ASWTODO: this causes an assert, but without it, F1 doesn't work
	SetKeyBoardInputEnabled(false);
	SetZPos(200);
	SetAlpha(0);
	m_pBriefingPropertySheet->EnableTabSounds();

	// clear the currently visible part of the chat
	CHudChat *pChat = GET_HUDELEMENT( CHudChat );
	if (pChat)
	{
		pChat->InsertBlankPage();
	}

	if (GetClientModeASW() && GetClientModeASW()->m_bSpectator)
	{
		Msg("BriefingFrame constructor calling cl_spectating\n");
		engine->ServerCmd("cl_spectating");
	}
}

BriefingFrame::~BriefingFrame()
{
	FadeInPanel *pFadeIn = dynamic_cast<FadeInPanel*>(GetClientMode()->GetViewport()->FindChildByName("FadeIn", true));
	if (pFadeIn)
	{
		pFadeIn->AllowFastRemove();
	}
}

void BriefingFrame::OnClose()
{
	BaseClass::OnClose();

	// make the fade out slower
	vgui::GetAnimationController()->RunAnimationCommand(this, "alpha", 0.0f, 0.0f, 1.0f, vgui::AnimationController::INTERPOLATOR_LINEAR);
}

void BriefingFrame::PerformLayout()
{
	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetPos(0,0);

	m_pBriefingPropertySheet->SetPos(0,0);
	m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());

	m_pBriefingPropertySheet->SetTabWidth(ScreenWidth()/6.0f);
	m_pBriefingPropertySheet->InvalidateLayout(true);
	m_pBackdrop->InvalidateLayout(true);
	m_pMissionPanel->InvalidateLayout(true);
	m_pLoadoutPanel->InvalidateLayout(true);
	m_pRosterPanel->InvalidateLayout(true);
	m_pOptionsPanel->InvalidateLayout(true);
	m_pStartButton->MoveToFront();
}

BriefingPreLaunchPanel::BriefingPreLaunchPanel(Panel *parent, const char *panelName) : vgui::Panel(parent, panelName)
{
	m_fFadeAlpha = 0;
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

void BriefingPreLaunchPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	SetBounds(0, 0, ScreenWidth() + 1, ScreenHeight() + 1);
}

void BriefingPreLaunchPanel::OnThink()
{
	m_fFadeAlpha += (gpGlobals->frametime * 255.0f);	// 1 second fade out
	if (m_fFadeAlpha > 255.0f)
		m_fFadeAlpha = 255.0f;
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

void BriefingPreLaunchPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;