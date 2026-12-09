#include "cbase.h"
#include "../mod/CTerrorMissionChooser.h"
#include "nb_select_mission_panel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Button.h"
#include "nb_select_mission_entry.h"
#include "nb_horiz_list.h"
#include "nb_header_footer.h"
#include "nb_button.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Select_Mission_Panel::CNB_Select_Mission_Panel( vgui::Panel *parent, const char *name )
    : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pHeaderFooter = new CNB_Header_Footer( this, "HeaderFooter" );
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pHorizList = new CNB_Horiz_List( this, "HorizList" );
	// == MANAGED_MEMBER_CREATION_END ==
	m_pBackButton = new CNB_Button( this, "BackButton", "", this, "BackButton" );

	m_pHeaderFooter->SetTitle( "" );
	m_pHeaderFooter->SetHeaderEnabled( false );
	m_pHeaderFooter->SetFooterEnabled( false );
	m_szCampaignFilter[0] = 0;
	m_nLastCount = -1;
}

CNB_Select_Mission_Panel::~CNB_Select_Mission_Panel() {}

void CNB_Select_Mission_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/ui/nb_select_mission_panel.res" );

	m_pHorizList->m_pBackgroundImage->SetImage( "briefing/select_marine_list_bg" );
	m_pHorizList->m_pForegroundImage->SetImage( "briefing/horiz_list_fg" );
}

void CNB_Select_Mission_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
}

static int GetMissionIndex( CTerrorMissionChooserSource *pSource, const char *szMapName )
{
	int nMissions = pSource->GetNumMissions();
	for ( int i = 0; i < nMissions; i++ )
	{
		const char *pMission = pSource->GetMissionName( i );
		if ( !pMission ) continue;
		char pTemp[MAX_PATH];
		Q_StripExtension( pMission, pTemp, sizeof( pTemp ) );
		if ( !Q_stricmp( pTemp, szMapName ) )
		{
			return i;
		}
	}
	return -1;
}

void CNB_Select_Mission_Panel::OnThink()
{
	BaseClass::OnThink();

	CTerrorMissionChooserSource *pSource = GetTerrorMissionSource();

	if ( !pSource )
	{
		return;
	}

	KeyValues *pCampaignDetails = NULL;
	if ( m_szCampaignFilter[0] )
	{
		pCampaignDetails = pSource->GetCampaignDetails( m_szCampaignFilter );
	}
	int nCount = 0;
	if ( pCampaignDetails )
	{
		for ( KeyValues *pMission = pCampaignDetails->GetFirstSubKey(); pMission;
		      pMission = pMission->GetNextKey() )
		{
			if ( !Q_stricmp( pMission->GetName(), "MISSION" ) )
			{
				const char *szMapName = pMission->GetString( "MapName", "" );
				int nMissionIndex = GetMissionIndex( pSource, szMapName );
				if ( nMissionIndex == -1 )
					continue;

				if ( m_pHorizList->m_Entries.Count() < nCount + 1 )
				{
					CNB_Select_Mission_Entry *pEntry =
					    new CNB_Select_Mission_Entry( NULL, "Select_Mission_Entry" );
					m_pHorizList->AddEntry( pEntry );
				}
				CNB_Select_Mission_Entry *pEntry =
				    dynamic_cast<CNB_Select_Mission_Entry *>( m_pHorizList->m_Entries[nCount].Get() );
				if ( pEntry )
				{
					pEntry->m_nMissionIndex = nMissionIndex;
				}
				nCount++;
			}
		}
	}
	else if ( !m_szCampaignFilter[0] )
	{
		int nMissions = pSource->GetNumMissions();
		for ( int i = 0; i < nMissions; i++ )
		{
			if ( m_pHorizList->m_Entries.Count() < nCount + 1 )
			{
				CNB_Select_Mission_Entry *pEntry =
				    new CNB_Select_Mission_Entry( NULL, "Select_Mission_Entry" );
				m_pHorizList->AddEntry( pEntry );
			}
			CNB_Select_Mission_Entry *pEntry =
			    dynamic_cast<CNB_Select_Mission_Entry *>( m_pHorizList->m_Entries[nCount].Get() );
			if ( pEntry )
			{
				pEntry->m_nMissionIndex = i;
			}
			nCount++;
		}
	}

	// empty out remaining slots
	for ( int i = nCount; i < m_pHorizList->m_Entries.Count(); i++ )
	{
		CNB_Select_Mission_Entry *pEntry =
		    dynamic_cast<CNB_Select_Mission_Entry *>( m_pHorizList->m_Entries[i].Get() );
		if ( pEntry )
		{
			pEntry->m_nMissionIndex = -1;
		}
	}
	if ( nCount != m_nLastCount )
	{
		m_nLastCount = nCount;
		InvalidateLayout( true, true );
	}
}

void CNB_Select_Mission_Panel::InitList()
{
	if ( m_szCampaignFilter[0] )
	{
		m_pTitle->SetText( "#nb_select_starting_mission" );
	}
	else
	{
		m_pTitle->SetText( "#nb_select_mission" );
	}
}

void CNB_Select_Mission_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "BackButton" ) )
	{
		MarkForDeletion();
		return;
	}

	else if ( !Q_stricmp( command, "AcceptButton" ) )
	{

		GetParent()->OnCommand( command );
		return;
	}
	BaseClass::OnCommand( command );
}

void CNB_Select_Mission_Panel::MissionSelected( const char *pMission )
{
	if ( !pMission || !*pMission )
		return;

	// pass selected mission name up to vgamesettings
	char buffer[256];
	Q_snprintf( buffer, sizeof( buffer ), "cmd_mission_selected_%s", pMission );
	GetParent()->OnCommand( buffer );

	MarkForDeletion();
}

void CNB_Select_Mission_Panel::SelectMissionsFromCampaign( const char *szCampaignName )
{
	if ( !szCampaignName )
		return;

	Q_snprintf( m_szCampaignFilter, sizeof( m_szCampaignFilter ), "%s", szCampaignName );
}
