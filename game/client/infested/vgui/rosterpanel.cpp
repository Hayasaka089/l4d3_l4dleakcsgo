#include "cbase.h"
#include "rosterpanel.h"
#include <vgui/vgui.h>
#include <vgui_controls/controls.h>
#include <vgui_controls/label.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\label.h"
#include "vgui_controls\panellistpanel.h"
#include "vgui_controls\imagepanel.h"
#include <vgui/ilocalize.h>
#include "asw_marine_profile.h"
#include "selectedmarinelistpanel.h"
#include "rosterdetailspanel.h"
#include <vgui/isurface.h>
#include "skillanimpanel.h"
#include "rosterlistpanel.h"
#include "rosterselectmarinebutton.h"
#include "imagebutton.h"
#include "asw_persistent_marines.h"
#include "recruitpanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;

RosterPanel::RosterPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{		
	RosterListType list_type = asw_persistent_marines.GetBool() ? RL_PERSISTENT : RL_PROFILE_LIST;

	m_pRosterListPanel = new RosterListPanel( list_type, this, "RosterListPanel" );
	m_pRosterDetailsPanel = new RosterDetailsPanel(this, "rosterdetailspanel");
	m_pMarineListPanel = new SelectedMarineListPanel(this, "marinelistpanel");	
	m_pSkillAnim = new SkillAnimPanel(this, "SkillAnimPanel");

	m_pMarineListPanel->SetRosterDetailsPanel( m_pRosterDetailsPanel );	
	m_pRosterListPanel->SetRosterDetailsPanel( m_pRosterDetailsPanel );
	m_pRosterDetailsPanel->m_pSelectMarineButton->m_RosterListType = list_type;

	m_pStartRecruitingButton = new ImageButton( this, "StartRecruiting", "#asw_button_recruit_more" );
	m_pStartRecruitingButton->SetCommand( new KeyValues( "Command", "command", "StartRecruiting" ) );
	m_pStartRecruitingButton->AddActionSignalTarget( this );
	m_pStartRecruitingButton->SetContentAlignment( vgui::Label::a_center );
}

RosterPanel::~RosterPanel()
{

}

void RosterPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	// fill the remained of the screen under the briefing tabs
	SetBounds( width * 0.02f, height * 0.04f, width * 0.98f, height * 0.95f );

	// put the list of available marines on the left
	int list_top = height * 0.04;
	m_pRosterListPanel->SetBounds( 0, list_top, width * 0.20, height - list_top );

	m_pSkillAnim->SetBounds(0, 0, GetWide(), GetTall());

	m_pStartRecruitingButton->SetBounds( YRES(10), height - YRES(60), YRES(100), YRES(20) );
}

void RosterPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	RosterListType list_type = asw_persistent_marines.GetBool() ? RL_PERSISTENT : RL_PROFILE_LIST;
	m_pStartRecruitingButton->SetVisible( list_type == RL_PERSISTENT );
	m_pStartRecruitingButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pStartRecruitingButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
}

void RosterPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "StartRecruiting" ) )
	{
		if ( !ASWPersistentMarines() )
			return;

		ASWPersistentMarines()->GenerateRecruits();

		RecruitPanel* pPanel = new RecruitPanel( GetParent(), "RecruitsPanel" );
		pPanel->MoveToFront();
		return;
	}
	BaseClass::OnCommand( command );
}