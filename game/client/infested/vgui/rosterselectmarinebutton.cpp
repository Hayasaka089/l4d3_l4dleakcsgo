#include "cbase.h"
#include <keyvalues.h>
#include "rosterselectmarinebutton.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>
#include "c_asw_campaign_save.h"
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

RosterSelectMarineButton::RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const char *text) :
	ImageButton(parent, panelName, text)
{
	m_pMarineProfile = NULL;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_RosterListType = RL_PROFILE_LIST;
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->AddToFocusList(this);	
		*/
}

RosterSelectMarineButton::RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText) :
	ImageButton(parent, panelName, wszText)
{
	m_pMarineProfile = NULL;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->AddToFocusList(this);	
		*/
}


RosterSelectMarineButton::~RosterSelectMarineButton()
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->RemoveFromFocusList(this);
		*/
}


void RosterSelectMarineButton::OnMouseReleased(vgui::MouseCode code)
{
	BaseClass::OnMouseReleased(code);
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if ( !player || !m_pMarineProfile )
		return;

	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	if ( !IsFullyVisible() )
		return;

	if ( m_RosterListType == RL_RECRUITS )
	{
		if ( ASWPersistentMarines()->HireRecruit( m_pMarineProfile ) )
		{
			// HACK: Assume recruit panel is our parent's parent. TODO: Clean this up! (this button should probably be a child of RecruitPanel/RosterPanel and send commands up
			GetParent()->GetParent()->SetVisible( false );
			GetParent()->GetParent()->MarkForDeletion();
		}
		return;
	}

	if ( m_RosterListType == RL_PERSISTENT )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

		ASWPersistentMarines()->UploadAndSelectPersistentMarine( m_pMarineProfile );
		return;
	}

	if ( m_pMarineProfile->m_ProfileIndex == -1 )
		return;

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

	if ( !pGameResource->IsRosterSelected( m_pMarineProfile->m_ProfileIndex ) )
		player->RosterSelectMarine( m_pMarineProfile->m_ProfileIndex );
	else
		player->RosterDeselectMarine( m_pMarineProfile->m_ProfileIndex );
}

void RosterSelectMarineButton::SetMarineProfile(CASW_Marine_Profile* pProfile)
{
	if (!pProfile)
		return;
	m_pMarineProfile = pProfile;

	if (!MarineProfileList())
		return;

	UpdateSelectText();
}

void RosterSelectMarineButton::OnThink()
{
	BaseClass::OnThink();

	UpdateSelectText();
}

void RosterSelectMarineButton::UpdateSelectText()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !m_pMarineProfile)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if ( m_RosterListType == RL_RECRUITS )			// can always recruit
	{
		SetButtonEnabled( true );
		SetText( "#asw_button_recruit" );
		return;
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
			if (pMarineResource->GetProfile() == m_pMarineProfile)
			{
				bSelectedByMe = (pMarineResource->GetCommander() == player);				
			}
			if (pMarineResource->GetCommander() == player)
			{
				iMyMarines++;
			}
		}
	}

	bool bFullSelection = ( (iMyMarines > 0 && pGameResource->m_bOneMarineEach)
							|| (iNumMarines >= pGameResource->m_iMaxMarines) );
	
	if ( m_RosterListType == RL_PERSISTENT )		// can always select from your own persistent marines, unless he's already selected or the mission is full
	{
		if (bSelectedByMe)
		{
			SetText("#asw_button_deselectm");
			SetButtonEnabled(true);
		}
		else if (bFullSelection)
		{
			SetText("#asw_button_missionfull");
			SetButtonEnabled(false);
		}
		else
		{
			SetText("#asw_button_selectm");
			SetButtonEnabled(true);
		}
	}

	if ( m_pMarineProfile->m_ProfileIndex == -1 )
		return;

	// check for dead/wounded/reserved marines
	bool bDead = false;	
	if (pGameResource->IsCampaignGame() && pGameResource->GetCampaignSave())
	{
		bDead = !pGameResource->GetCampaignSave()->IsMarineAlive( m_pMarineProfile->m_ProfileIndex );
	}

	if (bDead)
	{
		SetText("#asw_button_marinedead");
		SetButtonEnabled(false);
	}
	else if (bSelectedByMe)
	{
		SetText("#asw_button_deselectm");
		SetButtonEnabled(true);
	}
	else if (bFullSelection)
	{
		SetText("#asw_button_missionfull");
		SetButtonEnabled(false);
	}
	else if (pGameResource->IsRosterReserved( m_pMarineProfile->m_ProfileIndex ))
	{
		// NOTE: currently clients aren't told who a marine is reserved for, so we better enable the button in case someone wants to select their own marines
		SetText("#asw_button_reserved");
		//SetButtonEnabled(false);
	}
	else if (!pGameResource->IsRosterSelected( m_pMarineProfile->m_ProfileIndex ))
	{
		SetText("#asw_button_selectm");
		SetButtonEnabled(true);
	}		
	else
	{
		SetText("#asw_button_alreadysel");
		SetButtonEnabled(false);
	}
}