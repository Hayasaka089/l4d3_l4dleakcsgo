#include "cbase.h"
#include "recruitpanel.h"
#include <vgui/vgui.h>
#include <vgui_controls/controls.h>
#include <vgui_controls/label.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\label.h"
#include <vgui/ilocalize.h>
#include "asw_marine_profile.h"
#include "rosterdetailspanel.h"
#include <vgui/isurface.h>
#include "rosterlistpanel.h"
#include "asw_persistent_marines.h"
#include "rosterselectmarinebutton.h"
#include "imagebutton.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

RecruitPanel::RecruitPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{		
	m_pTitle = new vgui::Label( this, "RecruitTitle", "#asw_title_recruiting" );
	m_pRosterListPanel = new RosterListPanel( RL_RECRUITS, this, "RecruitRosterListPanel" );
	m_pRosterDetailsPanel = new RosterDetailsPanel(this, "RecruitDetailsPanel");
	
	m_pRosterListPanel->SetRosterDetailsPanel( m_pRosterDetailsPanel );
	m_pRosterDetailsPanel->m_pSelectMarineButton->m_RosterListType = RL_RECRUITS;

	m_pCancelButton = new ImageButton( this, "Cancel", "#asw_cancel" );
	m_pCancelButton->SetContentAlignment( vgui::Label::a_center );
	m_pCancelButton->AddActionSignalTarget( this );
	m_pCancelButton->SetCommand( new KeyValues( "Command", "command", "Cancel" ) );
}

RecruitPanel::~RecruitPanel()
{

}

void RecruitPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	SetBounds( width * 0.02f, height * 0.04f, width * 0.98f, height * 0.95f );

	m_pTitle->SetBounds( 0, 0, width, height * 0.05f );

	// put the list of available marines on the left
	int list_top = height * 0.09;
	m_pRosterListPanel->SetBounds( 0, list_top, width * 0.20, height - list_top );

	m_pCancelButton->SetBounds( width * 0.5f, height * 0.5f, YRES(100), YRES(20) );
}

void RecruitPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( true );
	SetBgColor( Color( 0, 0, 0, 255 ) );

	m_pTitle->SetFont( pScheme->GetFont( "DefaultMedium", true ) );
	m_pTitle->SetFgColor( Color( 255, 255, 255, 255 ) );
}

void RecruitPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "Cancel" ) )
	{
		SetVisible( false );
		MarkForDeletion();
		return;
	}
	BaseClass::OnCommand( command );
}

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;

void asw_recruits_f()
{
	if ( !g_hBriefingFrame.Get() )
	{
		Msg( "Must be in briefing\n" );
		return;
	}

	if ( !ASWPersistentMarines() )
		return;

	ASWPersistentMarines()->GenerateRecruits();

	RecruitPanel* pPanel = new RecruitPanel( g_hBriefingFrame.Get(), "RecruitsPanel" );
	pPanel->MoveToFront();
}
ConCommand asw_recruits( "asw_recruits", asw_recruits_f, "Show the recruits panel", FCVAR_NONE );