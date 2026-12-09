#include "cbase.h"
#include "rosterskilltreepanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui/vgui.h>
#include <vgui_controls/controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\label.h"
#include "vgui_controls\panellistpanel.h"
#include "vgui_controls\imagepanel.h"
#include <vgui/ilocalize.h>
#include "rosterentry.h"
#include "asw_marine_profile.h"
#include "selectedmarinelistpanel.h"
#include "rosterskillbutton.h"
#include "imagebutton.h"
#include "asw_gamerules.h"
#include "briefingtooltip.h"
#include "c_asw_campaign_save.h"
#include "c_asw_marine_resource.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;


vgui::Label* RosterSkillTreePanel::MakeSkillsLabel()
{
	vgui::Label* pLabel = new vgui::Label(this, "RosterSkillTreePanelLabel", "");
	pLabel->SetContentAlignment(vgui::Label::a_northwest);
	pLabel->SetMouseInputEnabled(false);
	return pLabel;	
}

RosterSkillTreePanel::RosterSkillTreePanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	m_pClassLabel = MakeSkillsLabel();
	m_pPointsLabel = MakeSkillsLabel();

	m_pClassLabel->SetText("NCO");
	m_pPointsLabel->SetText("Skill points:");	

	for (int i=0;i<ASW_NUM_SKILL_BUTTONS;i++)
	{
		m_pSkillButtons[i] = new RosterSkillButton(this, "RosterSkillButton");
		m_pSkillButtons[i]->m_iSkillButtonIndex = i;
	}

	m_pMiscDependancyArrow = new vgui::ImagePanel(this, "MiscArrrow");
	m_pMiscDependancyArrow->SetVisible(false);
	m_pMiscDependancyArrow->SetMouseInputEnabled(false);

	m_pUndoButton = new ImageButton(this, "UndoButton", "");
	m_pUndoButton->SetButtonTexture("swarm/Computer/TumblerSwitchDirection");
	m_pUndoButton->SetButtonOverTexture("swarm/Computer/TumblerSwitchDirection_over");
	m_pUndoButton->AddActionSignalTarget(this);
	
	KeyValues *msg = new KeyValues("Command");	
	msg->SetString("command", "SkillUndo");
	m_pUndoButton->SetCommand(msg);
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
	{
		GetJoypadFocus()->AddToFocusList(m_pUndoButton);
	}
	*/

	m_pMarineProfile = NULL;
}

void RosterSkillTreePanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	
	m_pClassLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
	m_pPointsLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
	
	HFont font = pScheme->GetFont("Default");
	m_pClassLabel->SetFont(font);
	m_pPointsLabel->SetFont(font);
	//if (ScreenHeight() <= 600)
		//m_pPointsLabel->SetFont(pScheme->GetFont("VerdanaSmall", true));
	//else
		//m_pPointsLabel->SetFont(pScheme->GetFont("DefaultSmall"));
	
	m_pMiscDependancyArrow->SetImage("swarm/SkillButtons/SelectArrowBigShadow");
	m_pMiscDependancyArrow->SetShouldScaleImage(true);
	
	SetBgColor(Color(0,0,0,128));
}

RosterSkillTreePanel::~RosterSkillTreePanel()
{

}

void RosterSkillTreePanel::ShowMiscDependancyArrow(bool bShow)
{
	if (bShow != m_pMiscDependancyArrow->IsVisible())
	{
		m_pMiscDependancyArrow->SetVisible(bShow);
	}	
}

void RosterSkillTreePanel::UpdateSkills(CASW_Marine_Profile* pProfile)
{
	m_pMarineProfile = pProfile;

	if (!pProfile || !ASWGameResource())
	{
		// todo: blank everything
		return;	
	}

	char buffer[255];
	// set our class text from the profile
	if (pProfile->m_bSapper)
		Q_snprintf(buffer, sizeof(buffer), "NCO");	
	else if (pProfile->m_bSpecialWeapons)
		Q_snprintf(buffer, sizeof(buffer), "Special Weapons");	
	else if (pProfile->m_bFirstAid)
		Q_snprintf(buffer, sizeof(buffer), "Medic");	
	else if (pProfile->m_bTech)
		Q_snprintf(buffer, sizeof(buffer), "Technical Engineer");	

	ShowMiscDependancyArrow( pProfile->m_bFirstAid || pProfile->m_bSpecialWeapons );
	
	m_pClassLabel->SetText(buffer);
	
	// set our points from the savegame for this marine
	UpdateSparePointsLabel();		

	// update our skills array
	for (int i=0;i<ASW_NUM_SKILL_BUTTONS;i++)
	{
		if (m_pSkillButtons[i])
			m_pSkillButtons[i]->SetMarineProfile(pProfile);
	}
}

bool RosterSkillTreePanel::CanUndo()
{
	if (!m_pMarineProfile)
		return false;

	if (!ASWGameRules() || !ASWGameRules()->IsCampaignGame() || !ASWGameRules()->GetCampaignSave())
		return false;

	if (!ASWGameRules()->GetCampaignSave()->IsMarineAlive(m_pMarineProfile->m_ProfileIndex))
		return false;

	if (gpGlobals->maxClients == 1)	// in singleplayer, allow undoing for everyone
		return true;
	
	if (!ASWGameResource())
		return false;

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
			if (!pPlayer)
				return false;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMR = (pGameResource->GetMarineResource(i));
		if (pMR && pMR->GetProfile() == m_pMarineProfile)
		{			
			return (pMR->GetCommanderIndex() == pPlayer->entindex());
		}
	}

	return false;
}

void RosterSkillTreePanel::OnThink()
{
	BaseClass::OnThink();

	UpdateSparePointsLabel();

	m_pUndoButton->SetVisible(CanUndo());
	if (m_pUndoButton->IsCursorOver() && m_pUndoButton->IsFullyVisible())
	{
		int tx, ty, w, h;
		tx = ty = 0;
		m_pUndoButton->LocalToScreen(tx, ty);
		m_pUndoButton->GetSize(w, h);
		tx += w * 0.5f;
		ty -= h * 0.01f;
		if (g_hBriefingTooltip.Get())
			g_hBriefingTooltip->SetTooltip(m_pUndoButton, "#asw_undo_tooltip", "#asw_undo_tooltip_desc",
				tx, ty);
	}
	else if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && m_pPointsLabel->IsCursorOver()
		&& m_pPointsLabel->IsFullyVisible()
		&& ASWGameRules()->GetCampaignSave()
		&& m_pMarineProfile
		&& ASWGameRules()->GetCampaignSave()->IsMarineAlive(m_pMarineProfile->m_ProfileIndex))
	{
		int tx, ty, w, h;
		tx = ty = 0;
		m_pPointsLabel->LocalToScreen(tx, ty);
		m_pPointsLabel->GetSize(w, h);
		tx += w * 0.5f;
		ty -= h * 0.01f;

		int iSpent = 0;
		for (int i=0;i<ASW_NUM_MARINE_SKILLS-1;i++)
		{
			iSpent += ASWGameResource()->GetMarineSkill(m_pMarineProfile->m_ProfileIndex, i);
		}

		char buffer[8];
		Q_snprintf(buffer, sizeof(buffer), "%d", iSpent);

		wchar_t wnumber[8];
		g_pVGuiLocalize->ConvertANSIToUnicode(buffer, wnumber, sizeof( wnumber ));

		wchar_t wbuffer[128];		
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find("#asw_points_tooltip_desc"), 1,
				wnumber);

		if (g_hBriefingTooltip.Get())
			g_hBriefingTooltip->SetTooltip(m_pPointsLabel, g_pVGuiLocalize->Find("#asw_points_tooltip"), wbuffer,
				tx, ty);
	}
}

void RosterSkillTreePanel::UpdateSparePointsLabel()
{
	if ( !ASWGameRules() || !ASWGameResource() || !m_pMarineProfile )
		return;

	int iSpare = ASWGameResource()->GetMarineSkill(m_pMarineProfile->m_ProfileIndex, ASW_NUM_MARINE_SKILLS-1);
	if ( m_pMarineProfile->m_iPersistentMarineID != -1 )
	{
		iSpare = m_pMarineProfile->m_iSkills[ASW_MARINE_SKILL_SPARE];
	}

	wchar_t buffer[128];		
	wchar_t cbuffer[128];

	if ( (ASWGameRules()->IsCampaignGame() && ASWGameRules()->GetCampaignSave()
		&& ASWGameRules()->GetCampaignSave()->IsMarineAlive(m_pMarineProfile->m_ProfileIndex) ) 
			|| m_pMarineProfile->m_iPersistentMarineID != -1 )
	{
		char sparebuffer[8];
		Q_snprintf(sparebuffer, sizeof(sparebuffer), "%d", iSpare);
		wchar_t wsparebuffer[8];
		g_pVGuiLocalize->ConvertANSIToUnicode(sparebuffer, wsparebuffer, sizeof( wsparebuffer ));

		g_pVGuiLocalize->ConstructString( buffer, sizeof(buffer),
			g_pVGuiLocalize->Find("#asw_unspent_points"), 1,
				wsparebuffer);
	}
	else
	{
		buffer[0] = 0;
	}

	m_pPointsLabel->GetText(cbuffer, 128);
	if (wcscmp(buffer, cbuffer))
	{			
		m_pPointsLabel->SetText(buffer);
	}
}


void RosterSkillTreePanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();
	float panel_width = 0.275 * height;
	float panel_height = 0.4 * height;
	int bigpic_size = 0.375f * height;
	float bigpicbottom = height * 0.13f + bigpic_size;
	SetSize(panel_width, panel_height);
	SetPos(width * 0.31, bigpicbottom - panel_height);	
	
	int cx, cy;
	m_pClassLabel->GetContentSize(cx, cy);
	float header_x = 0.01875f;
	float title_height = cy; //0.03 * height;
	float border = height * 0.0125f;
	
	// position these corectly at top and bottom
	m_pClassLabel->SetPos(header_x * height, border);
	m_pPointsLabel->SetPos(header_x * height, panel_height - (border + title_height));
	
	m_pClassLabel->SetSize(width*0.5, title_height);
	m_pClassLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_pPointsLabel->SetSize(panel_width, title_height);	
	m_pPointsLabel->SetContentAlignment(vgui::Label::a_northwest);

	// position and size all the skill buttons	
	float skill_padding = border;
	float skill_width = (panel_width - 2 * border - 2 * skill_padding) / 3.0f;
	float skill_height = skill_width * 1.2f;	
	

	for (int i=0;i<ASW_NUM_SKILL_BUTTONS;i++)
	{
		int column = i % 3;
		int row = i / 3;		
		m_pSkillButtons[i]->SetPos(column * (skill_width + skill_padding) + border, row * (skill_height + skill_padding) + title_height + border);
		m_pSkillButtons[i]->SetSize(skill_width, skill_height);
		m_pSkillButtons[i]->InvalidateLayout(true);
	}

	// position dependancy arrows
	float column = 0.72f;
	int row = 0;
	m_pMiscDependancyArrow->SetPos(column * (skill_width + skill_padding) + border, row * (skill_height + skill_padding) + title_height + border);
	m_pMiscDependancyArrow->SetSize(skill_width * 0.5f, skill_width);
	row = 2;

	// position undo button
	m_pUndoButton->SetBounds(panel_width - (border + title_height), panel_height - (border + title_height), title_height, title_height);
}

void RosterSkillTreePanel::OnCommand(char const* command)
{
	if (!strnicmp(command, "SkillUndo", 9) && m_pMarineProfile)
	{
		char buffer[16];
		Q_snprintf(buffer, sizeof(buffer), "cl_undoskill %d", m_pMarineProfile->m_ProfileIndex);
		engine->ClientCmd(buffer);
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button4" );
		return;
	}
	BaseClass::OnCommand(command);
}