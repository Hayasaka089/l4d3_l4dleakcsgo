#include "cbase.h"
#include "missionpanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_objective.h"
#include <vgui/vgui.h>
#include <vgui_controls/controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\label.h"
#include "vgui_controls\panellistpanel.h"
#include "vgui_controls\imagepanel.h"
#include <vgui/ilocalize.h>
#include "objectivepanel.h"
#include "objectivelistbox.h"
#include "objectivedetailspanel.h"
#include "objectivemap.h"
#include "objectiveicons.h"
#include "asw_hud_minimap.h"
#include "asw_gamerules.h"
#include "c_asw_campaign_save.h"
#include <vgui/isurface.h>
#include "vgui_controls/animationcontroller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

MissionPanel::MissionPanel(Panel *parent, const char *name) : Panel(parent, name)
{
	m_pObjectiveList = new ObjectiveListBox(this, "objectivelistbox");
	m_pObjectiveDetails = new ObjectiveDetailsPanel(this, "objectivedetails");
	m_pObjectiveMap = new ObjectiveMap(this, "objectivemap");
	m_pObjectiveIcons = new ObjectiveIcons(this, "ObjectiveIcons");

	m_pObjectiveMap->SetDetailsPanel(m_pObjectiveDetails);
	m_pObjectiveList->SetDetailsPanel(m_pObjectiveDetails);
	m_pObjectiveList->SetMapPanel(m_pObjectiveMap);
	m_pObjectiveList->SetIcons(m_pObjectiveIcons);
	
	m_pMissionTitle = new vgui::Label(this, "MissionTitle", "Mission Name");
	m_pMissionTitle->SetContentAlignment(vgui::Label::a_northwest);
	m_pRetriesLabel = new vgui::Label(this, "RetriesLabel", "Retries");
	m_pRetriesLabel->SetContentAlignment(vgui::Label::a_northwest);
	
	m_ListHeader = new vgui::Label(this, "ListHeaderLabel", "#asw_objectives_list");
	m_ListHeader->SetContentAlignment(vgui::Label::a_north);

	m_hTitleFont = vgui::INVALID_FONT;
	m_hObjectivesHeaderFont = vgui::INVALID_FONT;

	m_bSelectedFirstObjective = false;
}
	
MissionPanel::~MissionPanel()
{

}

void MissionPanel::OnThink()
{
	BaseClass::OnThink();

	if (!m_bSelectedFirstObjective && GetAlpha()>=255)
	{
		m_bSelectedFirstObjective = true;
		m_pObjectiveList->ClickFirstTitle();
	}

	CASWHudMinimap *pMap = GET_HUDELEMENT( CASWHudMinimap );
	if ( pMap )
	{
		m_pMissionTitle->SetText(pMap->m_szMissionTitle);
	}
	if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && ASWGameRules()->GetCampaignSave())
	{
		int iRetries = ASWGameRules()->GetCampaignSave()->GetRetries();
		if (iRetries > 0)
		{
			m_pRetriesLabel->SetVisible(true);
			char buffer[24];
			Q_snprintf(buffer, sizeof(buffer), "Retries: %d", iRetries);
			m_pRetriesLabel->SetText(buffer);
		}
		else
			m_pRetriesLabel->SetVisible(false);
	}
	else
	{	
		m_pRetriesLabel->SetVisible(false);
	}
}


// this is the page for showing the mission, it should take up most of the screen, but leave room for the tabs at the top
void MissionPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	SetSize(width, height * 0.9);

	int iTitleTall = vgui::surface()->GetFontTall(m_hTitleFont);
	int iPadding = 7.0f * (ScreenHeight() / 768.0f);
	int iDefaultTall = vgui::surface()->GetFontTall(m_hObjectivesHeaderFont);		
	
	int iHeaderY = height *0.02f + iTitleTall + iDefaultTall + iPadding * 2;
	if (m_ListHeader)
	{
		m_ListHeader->SetPos(0.02f*width, iHeaderY);
		m_ListHeader->SetSize(width * 0.25f, iDefaultTall);
	}
	
	m_pMissionTitle->SetBounds(0.02f*width, height *0.02f, width * 0.25f, iTitleTall);
	m_pRetriesLabel->SetBounds(0.02f*width, height *0.02f + iTitleTall + iPadding, width * 0.25f, height * 0.05f);

	if (m_pObjectiveList)
	{
		m_pObjectiveList->SetPos(0.01f * width, iHeaderY + iDefaultTall + iPadding);
	}
}

void MissionPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_hTitleFont = pScheme->GetFont("DefaultLarge");
	m_hObjectivesHeaderFont = pScheme->GetFont("Default");

	m_ListHeader->SetFont(m_hObjectivesHeaderFont);
	m_ListHeader->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
	
	m_pMissionTitle->SetFont(m_hTitleFont);
	m_pMissionTitle->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));

	m_pRetriesLabel->SetFont(pScheme->GetFont("Default"));
	m_pRetriesLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));

	SetPaintBackgroundEnabled( true );
	SetBgColor( Color(0,0,0,220) );
}


// ================================== Frame container ==================================================

InGameMissionPanelFrame::InGameMissionPanelFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
vgui::Frame(parent, panelName, showTaskbarIcon)
{
	SetMoveable(false);
	SetSizeable(false);
	SetMenuButtonVisible(false);
	SetMaximizeButtonVisible(false);
	SetMinimizeToSysTrayButtonVisible(false);
	SetCloseButtonVisible(true);
	SetTitleBarVisible(false);
	m_iAnimated = 0;
}

InGameMissionPanelFrame::~InGameMissionPanelFrame()
{
}

void InGameMissionPanelFrame::PerformLayout()
{
	BaseClass::PerformLayout();

	int x = 16 * (ScreenHeight() / 768.0f);
	int y = 16 * (ScreenHeight() / 768.0f);
	int w = ScreenWidth() - x * 2;
	int h = ScreenHeight() - y * 2;

	/*
	if ( m_iAnimated < 1 )
	{
		Msg("Starting animation m_iAnimated=%d\n", m_iAnimated);
		int cx, cy, cw, ct;
		vgui::Panel *pContainer = GetClientMode()->GetViewport()->FindChildByName("MapBackdrop", true);
		pContainer->GetBounds( cx, cy, cw, ct);
		SetBounds( cx, cy, cw, ct );

		float fDuration = 0.5f;
		GetAnimationController()->RunAnimationCommand(this, "xpos", x, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "ypos", y, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "wide", w, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "tall", h, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		m_iAnimated++;
	}
	*/
	
	SetBounds( x, y, w, h );
}

void InGameMissionPanelFrame::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	SetPaintBackgroundEnabled(false);
	SetBgColor(Color(0,0,0,64));
}