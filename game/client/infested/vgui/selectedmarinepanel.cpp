#include "cbase.h"
#include "rosterentry.h"

#include "vgui_controls/imagepanel.h"
#include "vgui_controls/textimage.h"
#include "wrappedlabel.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_campaign_save.h"
#include "selectedmarinepanel.h"
#include "rosterdetailspanel.h"
#include "c_asw_player.h"
#include <vgui/isurface.h>
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

extern ConVar asw_debug_roster_selected;

SelectedMarinePanel::SelectedMarinePanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	// create a blank imagepanel for the marine pic
	m_MarineImagePanel = new vgui::ImagePanel(this, "RosterEntryImagePanel");
	m_MarineImagePanel->SetShouldScaleImage(true);
	m_MarineImagePanel->SetMouseInputEnabled(false);

	m_pWoundedImage = new vgui::ImagePanel(this, "RosterEntryWoundedImage");
	m_pWoundedImage->SetShouldScaleImage(true);
	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
	m_pWoundedImage->SetMouseInputEnabled(false);
	m_pWoundedImage->SetZPos(23);

	m_pPlusImage = new vgui::ImagePanel(this, "RosterEntryPlusImage");
	m_pPlusImage->SetShouldScaleImage(true);
	m_pPlusImage->SetMouseInputEnabled(false);
	m_pPlusImage->SetImage("swarm/SkillButtons/SkillPlus");
	m_pPlusImage->SetAlpha(0);
	m_pPlusImage->SetZPos(23);

	m_bShowingWounded = true;

	m_fPlusAlpha = 0;
}
	
SelectedMarinePanel::~SelectedMarinePanel()
{

}

// a single panel showing objectives, should take up the width of the screen, and some portion of the height
void SelectedMarinePanel::PerformLayout()
{	
	int portrait_size = ScreenHeight() * 0.08;
	SetSize(portrait_size, portrait_size);
	m_MarineImagePanel->SetSize(portrait_size, portrait_size);
	m_MarineImagePanel->SetPos(0, 0);

	int iWoundedSize = ScreenWidth() * 0.04 / 3.0f;
	int inset = ScreenWidth() * 0.06 * 0.08f;
	m_pWoundedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pWoundedImage->SetPos(inset, (ScreenHeight() * 0.08) - (inset + iWoundedSize));

	m_pPlusImage->SetSize(iWoundedSize, iWoundedSize);
	m_pPlusImage->SetPos(portrait_size - (inset+iWoundedSize), portrait_size - (inset+iWoundedSize));
}


// sets this roster entry to show the picture/name of the specified profile
void SelectedMarinePanel::InitFor(CASW_Marine_Profile* profile)
{
	if (profile == NULL)	// m_Profile == profile
		return;

	// NOTE: we have a bug where the marine portraits aren't showing up sometimes
	// so we're going to do all this work once per frame!

	char imagename[255];
	Q_snprintf(imagename, sizeof(imagename), "swarm/PortraitsSmall/%s", profile->m_PortraitName);

	if (asw_debug_roster_selected.GetBool()) Msg("[calling SetImage %s] ", imagename);
	m_MarineImagePanel->SetImage(imagename);
	m_Profile = profile;
	SetVisible(true);

	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");	
	m_bShowingWounded = true;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource || !profile)
		return;

	int ProfileIndex = profile->m_ProfileIndex;
	int iSpare = pGameResource->GetMarineSkill(ProfileIndex, ASW_NUM_MARINE_SKILLS-1);	
	if (iSpare > 0)
	{
		m_fPlusAlpha = 1.0f;
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
	else
	{
		m_fPlusAlpha = 0;
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
}

void SelectedMarinePanel::OnMouseReleased(MouseCode code)
{

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if ( m_hRosterDetailsPanel.Get() )
	{
		if ( m_Profile->m_iPersistentMarineID != -1 && ASWPersistentMarines() && code == MOUSE_LEFT )
		{
			CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetPersistentMarineByID( m_Profile->m_iPersistentMarineID );
			m_hRosterDetailsPanel->ShowMarineProfile( pProfile );
			return;
		}

		if ( m_Profile->m_iPersistentMarineID == -1 && code != MOUSE_LEFT )		// right clicking a persistent marine profile selects the dynamic networked profile rather than the locally stored persistent profile (for debugging)
			return;

		m_hRosterDetailsPanel->ShowMarineProfile(m_Profile);
	}
}

void SelectedMarinePanel::OnMouseDoublePressed(MouseCode code)
{
	BaseClass::OnMouseDoublePressed(code);

	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	player->RosterDeselectMarine(m_Profile->m_ProfileIndex);
}

void SelectedMarinePanel::OnThink()
{
	BaseClass::OnThink();

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource || !m_Profile)
		return;

	int ProfileIndex = m_Profile->m_ProfileIndex;
	int iSpare = pGameResource->GetMarineSkill(ProfileIndex, ASW_NUM_MARINE_SKILLS-1);	
	if (iSpare > 0)
	{
		if (m_fPlusAlpha < 1.0f)
		{
			m_fPlusAlpha += gpGlobals->frametime;
			if (m_fPlusAlpha > 1.0f)
				m_fPlusAlpha = 1.0f;			
		}
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
	else
	{
		if (m_fPlusAlpha > 0)
		{
			m_fPlusAlpha -= gpGlobals->frametime;
			if (m_fPlusAlpha < 0)
				m_fPlusAlpha = 0;			
		}
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}

	// hide or show the wounded blood drop and check for dead marines
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{
			int ProfileIndex = m_Profile->m_ProfileIndex;
			if (m_pWoundedImage)
			{
				if (pSave->IsMarineAlive(ProfileIndex))
				{
					if (pSave->IsMarineWounded(ProfileIndex) && !m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(true);
						if (!m_bShowingWounded)
						{
							m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
							m_bShowingWounded = true;
						}
					}
					else if (!pSave->IsMarineWounded(ProfileIndex) && m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(false);
					}
				}
				else
				{
					if (m_bShowingWounded)
					{
						m_pWoundedImage->SetImage("swarm/Briefing/deadmarine");
						m_bShowingWounded = false;
					}
					m_pWoundedImage->SetVisible(true);
				}
			}
		}
		else
		{
			m_pWoundedImage->SetVisible(false);
		}
	}
	else
	{
		m_pWoundedImage->SetVisible(false);
	}
}