#include "cbase.h"
#include "rosterentry.h"
#include "vgui_controls/imagepanel.h"
#include "vgui_controls/textimage.h"
#include "wrappedlabel.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_campaign_save.h"
#include "rosterpanel.h"
#include "c_asw_player.h"
#include <vgui/isurface.h>
#include "asw_persistent_marines.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>
#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;

RosterEntryPanel::RosterEntryPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	m_MarineImagePanel = new vgui::ImagePanel(this, "RosterEntryImagePanel");
	m_MarineImagePanel->SetShouldScaleImage(true);
	m_MarineImagePanel->SetMouseInputEnabled(false);
		
	m_pPlusImage = new vgui::ImagePanel(this, "RosterEntryPlusImage");
	m_pPlusImage->SetShouldScaleImage(true);
	m_pPlusImage->SetMouseInputEnabled(false);
	m_pPlusImage->SetImage("swarm/SkillButtons/SkillPlus");
	m_pPlusImage->SetAlpha(0);
	m_pPlusImage->SetVisible(false);

	m_pWoundedImage = new vgui::ImagePanel(this, "RosterEntryWoundedImage");
	m_pWoundedImage->SetShouldScaleImage(true);
	m_pWoundedImage->SetMouseInputEnabled(false);

	m_pReservedImage = new vgui::ImagePanel(this, "RosterEntryReservedImage");
	m_pReservedImage->SetShouldScaleImage(true);
	m_pReservedImage->SetMouseInputEnabled(false);

	m_MarineNameLabel = new vgui::Label(this, "RosterEntryPanelLabel", "Marine");
	m_MarineNameLabel->SetMouseInputEnabled(false);

	m_pSkillPointsLabel = new vgui::Label(this, "SkillPointsLabel", "");
	m_pSkillPointsLabel->SetMouseInputEnabled(false);

	m_pClassLabel = new vgui::Label(this, "ClassLabel", "");
	m_pClassLabel->SetMouseInputEnabled(false);

	m_bImageSet = false;
	m_bTextSet = false;
	m_fPlusAlpha = 0;
	
	m_fNextPlaySoundTime = 0;
	m_fPlayViewSoundTime = 0;

	m_bShowingWounded = true;
	
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->AddToFocusList(this, true);	
		*/
}
	
RosterEntryPanel::~RosterEntryPanel()
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->RemoveFromFocusList(this);
		*/
}

void RosterEntryPanel::MarkForDeletion()
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->RemoveFromFocusList(this);
	*/
	BaseClass::MarkForDeletion();
}

// a single panel showing a marine
void RosterEntryPanel::PerformLayout()
{	
	int width = ScreenWidth();
	int portrait_size = ScreenHeight() * 0.07f;
	SetSize(width * 0.21, portrait_size);
	int label_left = portrait_size + width * 0.003;

	if ( asw_persistent_marines.GetBool() )
	{
		int text_tall = portrait_size / 3.0f;
		m_MarineNameLabel->SetBounds( label_left, 0, width * 0.21 - (label_left + 1), text_tall );
		m_pSkillPointsLabel->SetBounds( label_left, text_tall, width * 0.21 - (label_left + 1), text_tall );
		m_pClassLabel->SetBounds( label_left, text_tall * 2, width * 0.21 - (label_left + 1), text_tall );
	}
	else
	{
		m_MarineNameLabel->SetSize(width * 0.21 - (label_left + 1), portrait_size);
		m_MarineNameLabel->SetPos(label_left, 0);
	}
	m_MarineImagePanel->SetSize(portrait_size, portrait_size);
	m_MarineImagePanel->SetPos(0, 0);
	int iWoundedSize = width * 0.04 / 3.0f;
	int inset = width * 0.06 * 0.08f;
	m_pWoundedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pWoundedImage->SetPos(inset, portrait_size - (inset + iWoundedSize));
	m_pReservedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pReservedImage->SetPos(inset + iWoundedSize + inset, portrait_size - (inset + iWoundedSize));

	m_pPlusImage->SetSize(iWoundedSize, iWoundedSize);
	m_pPlusImage->SetPos(inset, inset);
}


// sets this roster entry to show the picture/name of the specified profile
void RosterEntryPanel::InitFor(CASW_Marine_Profile* profile)
{
	m_MarineNameLabel->SetText(profile->m_ShortName);
	char imagename[255];
	Q_snprintf(imagename, sizeof(imagename), "swarm/PortraitsSmall/%s", profile->m_PortraitName);

	m_MarineImagePanel->SetImage(imagename);
	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
	m_bShowingWounded = true;
	m_pReservedImage->SetImage("swarm/Briefing/marinereserved");
	m_Profile = profile;

	m_pSkillPointsLabel->SetText( VarArgs( "%d SP", m_Profile->GetTotalSkillPoints() ) );
	if ( profile->m_bTech )
	{
		m_pClassLabel->SetText( "#asw_short_tech" );
	}
	else if ( profile->m_bFirstAid )
	{
		m_pClassLabel->SetText( "#asw_short_medic" );
	}
	else if ( profile->m_bSapper )
	{
		m_pClassLabel->SetText( "#asw_short_officer" );
	}
	else if ( profile->m_bSpecialWeapons )
	{
		m_pClassLabel->SetText( "#asw_short_weaponspecialist" );
	}
}

void RosterEntryPanel::OnThink()
{
	BaseClass::OnThink();

	if (!ASWGameRules() || !ASWGameResource())
		return;
	
	m_pPlusImage->SetVisible(false);
	
	if (m_fPlayViewSoundTime != 0 && m_fPlayViewSoundTime <= gpGlobals->curtime)
	{
		m_fPlayViewSoundTime = 0;
		if (gpGlobals->curtime > m_fNextPlaySoundTime || m_fNextPlaySoundTime == 0)
		{
			CLocalPlayerFilter filter;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", m_Profile->m_Chatter[CHATTER_SELECTION], random->RandomInt(0, m_Profile->m_iChatterCount[CHATTER_SELECTION] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );

			m_fNextPlaySoundTime = gpGlobals->curtime + 1.5f;
		}
	}

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bDead = false;
	// hide or show the wounded blood drop and check for dead marines
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{
			if (m_pWoundedImage)
			{
				if (pSave->IsMarineAlive(m_Profile->m_ProfileIndex))
				{
					if (pSave->IsMarineWounded(m_Profile->m_ProfileIndex) && !m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(true);
						if (!m_bShowingWounded)
						{
							m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
							m_bShowingWounded = true;
						}
					}
					else if (!pSave->IsMarineWounded(m_Profile->m_ProfileIndex) && m_pWoundedImage->IsVisible())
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
			if (!pSave->IsMarineAlive(m_Profile->m_ProfileIndex))
			{
				bDead = true;
			}
		}
	}

	if (bDead)
	{
		m_MarineImagePanel->SetAlpha(100);
		m_MarineNameLabel->SetFgColor(Color(30,30,30,255));
	}
	else if (pGameResource->IsRosterSelected(m_Profile->m_ProfileIndex) || pGameResource->IsRosterReserved(m_Profile->m_ProfileIndex))
	{
		m_MarineImagePanel->SetAlpha(100);
		m_MarineNameLabel->SetFgColor(Color(120,120,120,255));
	}
	else
	{
		m_MarineImagePanel->SetAlpha(255);

		if (IsCursorOver() || m_MarineImagePanel->IsCursorOver() || m_MarineNameLabel->IsCursorOver())
		{
			m_MarineNameLabel->SetFgColor(Color(255,255,255,255));
		}
		else
		{
			m_MarineNameLabel->SetFgColor(Color(128,128,128,255));
		}
	}

	m_pReservedImage->SetVisible(pGameResource->IsRosterReserved(m_Profile->m_ProfileIndex));

	if ( asw_persistent_marines.GetBool() && m_Profile )
	{
		m_pSkillPointsLabel->SetVisible( true );
		m_pClassLabel->SetVisible( true );
		m_pSkillPointsLabel->SetText( VarArgs( "%d SP", m_Profile->GetTotalSkillPoints() ) );
	}
	else
	{
		m_pSkillPointsLabel->SetVisible( false );
		m_pClassLabel->SetVisible( false );
	}
}

void RosterEntryPanel::OnMouseReleased(vgui::MouseCode code)
{
	BaseClass::OnMouseReleased(code);

	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if ( m_hRosterDetailsPanel.Get() )
		m_hRosterDetailsPanel->ShowMarineProfile(m_Profile);	

	// don't play sound for a dead man
	bool bDead = false;	
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{			
			if (!pSave->IsMarineAlive(m_Profile->m_ProfileIndex))
			{
				bDead = true;
				return;
			}
		}
	}

	m_fPlayViewSoundTime = gpGlobals->curtime + 0.6f;
	// clear play view sound time on all other roster entry panels
	if (GetParent())
	{
		int c = GetParent()->GetChildCount();
		for (int i=0;i<c;i++)
		{
			vgui::Panel *pChild = GetParent()->GetChild(i);
			if (pChild != this)
			{
				RosterEntryPanel *r = dynamic_cast<RosterEntryPanel*>(pChild);
				if (r)
				{
					r->m_fPlayViewSoundTime = 0;
				}
			}
		}
	}
}

void RosterEntryPanel::OnMouseDoublePressed(vgui::MouseCode code)
{
	BaseClass::OnMouseDoublePressed(code);

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if ( code != MOUSE_LEFT )
		return;

	if ( asw_persistent_marines.GetBool() )
	{
		ASWPersistentMarines()->UploadAndSelectPersistentMarine( m_Profile );

		if (gpGlobals->curtime > m_fNextPlaySoundTime || m_fNextPlaySoundTime == 0)
		{
			CLocalPlayerFilter filter;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", m_Profile->m_Chatter[CHATTER_USE], random->RandomInt(0, m_Profile->m_iChatterCount[CHATTER_USE] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );
			m_fNextPlaySoundTime = gpGlobals->curtime + 1.5f;
		}

		return;
	}

	// don't select a dead man
	bool bDead = false;	
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{			
			if (!pSave->IsMarineAlive(m_Profile->m_ProfileIndex))
			{
				bDead = true;
				return;
			}
		}
	}

	bool bSelectedByMe = false;
	int iMyMarines = 0;
	int iNumMarines = 0;
	for (int i=0; i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMarineResource = pGameResource->GetMarineResource(i);
		if (pMarineResource)
		{
			iNumMarines++;
			if (pMarineResource->GetProfileIndex() == m_Profile->m_ProfileIndex)
			{
				bSelectedByMe = (pMarineResource->GetCommander() == player);				
			}
			if (pMarineResource->GetCommander() == player)
			{
				iMyMarines++;
			}
		}
	}

	if (!pGameResource->IsRosterSelected(m_Profile->m_ProfileIndex))
	{
		bool bFullSelection = ( (iMyMarines > 0 && pGameResource->m_bOneMarineEach)
						|| (iNumMarines >= pGameResource->m_iMaxMarines) );

		if (bFullSelection)
			return;

		player->RosterSelectMarine(m_Profile->m_ProfileIndex);

		if (gpGlobals->curtime > m_fNextPlaySoundTime || m_fNextPlaySoundTime == 0)
		{
			CLocalPlayerFilter filter;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", m_Profile->m_Chatter[CHATTER_USE], random->RandomInt(0, m_Profile->m_iChatterCount[CHATTER_USE] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );
			m_fNextPlaySoundTime = gpGlobals->curtime + 1.5f;
		}
	}
	else if (bSelectedByMe)
	{
		player->RosterDeselectMarine(m_Profile->m_ProfileIndex);
	}
}

void RosterEntryPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetZPos(21);
	m_MarineNameLabel->SetZPos(22);
	m_pSkillPointsLabel->SetZPos(22);
	m_pClassLabel->SetZPos(22);
	m_MarineImagePanel->SetZPos(22);
	m_pWoundedImage->SetZPos(23);
	m_pWoundedImage->SetVisible(false);	
	m_pReservedImage->SetZPos(23);
	m_pReservedImage->SetVisible(false);
	m_pPlusImage->SetZPos(23);
	m_pPlusImage->SetDrawColor(Color(255,255,255,255));
	m_pPlusImage->SetAlpha(0);

	m_pSkillPointsLabel->SetVisible( false );
	m_pClassLabel->SetVisible( false );
}