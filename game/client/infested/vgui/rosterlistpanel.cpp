#include "cbase.h"
#include "rosterlistpanel.h"
#include <vgui_controls/panellistpanel.h>
#include <vgui_controls/label.h>
#include <vgui_controls/frame.h>
#include "rosterdetailspanel.h"
#include "rosterentry.h"
#include "c_asw_game_resource.h"
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;

RosterListPanel::RosterListPanel( RosterListType ListType, vgui::Panel *parent, const char *name ) : vgui::Panel( parent, name )
{	
	m_RosterListType = ListType;

	// roster list
	m_ListPanel = new vgui::PanelListPanel( this, "listpanel_roster" );
	m_ListPanel->SetShowScrollBar( false );
	m_ListHeader = new vgui::Label( this, "ListHeaderLabel", m_RosterListType == RL_RECRUITS ? "#asw_label_recruits" : "#asw_roster_avail" );
	m_ListHeader->SetContentAlignment( vgui::Label::a_north );

	m_bSelectedInitial = false;
	m_iClassHeader = 0;

	m_pClassLabel[0] = new vgui::Label(this, "Officers", "#asw_label_officers");
	m_pClassLabel[1] = new vgui::Label(this, "Weapon Specialists", "#asw_label_weaponspecialists");
	m_pClassLabel[2] = new vgui::Label(this, "Medics", "#asw_label_medics");
	m_pClassLabel[3] = new vgui::Label(this, "Technical Engineers", "#asw_label_techs");
}

RosterListPanel::~RosterListPanel()
{

}

void RosterListPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_ListHeader->SetFont(pScheme->GetFont("Default"));
	m_ListHeader->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));

	for (int i=0;i<4;i++)
	{
		m_pClassLabel[i]->SetFont(pScheme->GetFont("Default"));
		m_pClassLabel[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));

		if ( m_RosterListType != RL_PROFILE_LIST )
		{
			m_pClassLabel[i]->SetVisible( false );
		}
	}
}

void RosterListPanel::OnThink()
{
	BaseClass::OnThink();

	switch ( m_RosterListType )
	{
		case RL_PROFILE_LIST:	PopulateFromMarineProfileList(); break;
		case RL_RECRUITS:		PopulateFromRecruits(); break;
		case RL_PERSISTENT:		PopulateFromPersistentMarines(); break;
	}
	
}

void RosterListPanel::AddProfile( int iListPosition, CASW_Marine_Profile *pProfile )
{
	if ( !pProfile )
		return;

	// add class headers at appropriate spots.  NOTE:  This relies on marine profiles being listed in class order (NCO, SW, Medic, Tech)
	if ( m_RosterListType == RL_PROFILE_LIST )
	{
		switch ( m_iClassHeader )
		{
		case 0:	
			m_ListPanel->AddItem( NULL, m_pClassLabel[m_iClassHeader] );
			m_iClassHeader++;
			break;

		case 1:		
			if ( !pProfile->m_bSapper )
			{
				m_ListPanel->AddItem( NULL, m_pClassLabel[m_iClassHeader] );
				m_iClassHeader++;
			}
			break;
		case 2:		
			if ( !pProfile->m_bSpecialWeapons )
			{
				m_ListPanel->AddItem( NULL, m_pClassLabel[m_iClassHeader] );
				m_iClassHeader++;
			}
			break;
		case 3:		
			if ( !pProfile->m_bFirstAid )
			{
				m_ListPanel->AddItem( NULL, m_pClassLabel[m_iClassHeader] );
				m_iClassHeader++;
			}
			break;
		}
	}

	if (m_ListPanel->GetItemCount() < iListPosition + 1 + m_iClassHeader )
	{
		// list has too few items in, need to make a new one
		RosterEntryPanel *entry = new RosterEntryPanel( this, "RosterEntryPanel" );
		entry->SetRosterDetailsPanel( m_hRosterDetailsPanel );
		entry->InitFor( pProfile );
		entry->InvalidateLayout( true );
		m_ListPanel->AddItem( NULL, entry );
		if (iListPosition >= 9)
		{
			m_ListPanel->SetShowScrollBar( true );
		}
	}
	else
	{
		int iClassHeaders = 0;
		for ( int i=0;i<iListPosition && iClassHeaders < 4;i++ )
		{
			if ( m_ListPanel->GetItemPanel( i ) == m_pClassLabel[iClassHeaders] )
			{
				iClassHeaders++;
				iListPosition++;
			}
		}
		RosterEntryPanel *entry = dynamic_cast<RosterEntryPanel*>( m_ListPanel->GetItemPanel( iListPosition ) );
		if ( entry && entry->m_Profile != pProfile )
		{
			entry->InitFor( pProfile );
			entry->InvalidateLayout( true );
		}
	}
	if ( !m_bSelectedInitial )
	{
		if ( m_hRosterDetailsPanel )
		{
			m_hRosterDetailsPanel->ShowMarineProfile( pProfile );
			m_bSelectedInitial = true;
		}
	}
}

void RosterListPanel::PopulateFromMarineProfileList()
{
	if ( MarineProfileList() == NULL )
		return;

	// go through the marine profile list, creating panels for each
	for ( int i=0; i<MarineProfileList()->m_NumProfiles; i++ )
	{
		AddProfile( i, MarineProfileList()->m_Profiles[i] );
	}
}

void RosterListPanel::PopulateFromRecruits()
{
	if ( !ASWPersistentMarines() )
		return;

	for ( int i=0; i<ASWPersistentMarines()->GetNumRecruits(); i++ )
	{
		AddProfile( i, ASWPersistentMarines()->GetRecruit( i ) );
	}
}

void RosterListPanel::PopulateFromPersistentMarines()
{
	if ( !ASWPersistentMarines() )
		return;

	for ( int i=0; i<ASWPersistentMarines()->GetNumPersistentMarines(); i++ )
	{
		AddProfile( i, ASWPersistentMarines()->GetPersistentMarine( i ) );
	}
}

// this is the page for showing the roster, a column on the left
void RosterListPanel::PerformLayout()
{
	m_ListHeader->SetPos( 0, 0 );
	m_ListHeader->SetSize( GetWide(), ScreenHeight() * 0.05 );	

	int list_y = ScreenHeight() * 0.04;
	m_ListPanel->SetFirstColumnWidth( 0 );
	m_ListPanel->SetSize( GetWide(), GetTall() - list_y );
	m_ListPanel->SetPos( 0, list_y );
	
	// should call resize on all child panels
	int num_panels = m_ListPanel->GetItemCount();
	for (int i=0; i<num_panels; i++)
	{		
		RosterEntryPanel *pRosterEntry = dynamic_cast<RosterEntryPanel*>( m_ListPanel->GetItemPanel( i ) );
		if ( pRosterEntry )
		{
			pRosterEntry->InvalidateLayout( true );
		}
	}
}

void RosterListPanel::SetRosterDetailsPanel( RosterDetailsPanel* pPanel )
{
	m_hRosterDetailsPanel = pPanel;

	// notify all the RosterEntrys of the new details panel
	int num_panels = m_ListPanel->GetItemCount();
	for (int i=0; i<num_panels; i++)
	{		
		RosterEntryPanel *pRosterEntry = dynamic_cast<RosterEntryPanel*>( m_ListPanel->GetItemPanel( i ) );
		if ( pRosterEntry )
		{
			pRosterEntry->SetRosterDetailsPanel( pPanel );
		}
	}
}