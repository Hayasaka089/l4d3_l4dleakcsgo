//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vingamekickplayerlist.h"
#include "vfooterpanel.h"
#include "engineinterface.h"
#include "gameui_util.h"
#include "vhybridbutton.h"
#include "vgui/ilocalize.h"
#include "game/client/igameclientexports.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

#define KICK_PLAYER_LIST_MAX_PLAYERS 3

//=============================================================================
InGameKickPlayerList::InGameKickPlayerList(Panel *parent, const char *panelName):
BaseClass(parent, panelName), m_iPlayerPage( 0 )
{
	SetDeleteSelfOnClose(true);
	SetProportional( true );

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);


	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( 0, FF_NONE, true );
	}
}

//=============================================================================
void InGameKickPlayerList::PaintBackground()
{
	BaseClass::DrawGenericBackground();
}

//=============================================================================
void InGameKickPlayerList::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( true );
}


//=============================================================================
void InGameKickPlayerList::LoadLayout()
{
	BaseClass::LoadLayout();

	m_KickablePlayersUserIDs.Purge();
	m_iPlayerPage = 0;
	int iLocalPlayerTeam;
	if ( !GameClientExports()->GetPlayerTeamIdByUserId( -1, iLocalPlayerTeam ) )
	{
		UpdatePlayerPage();
		return;
	}

	// The client exports enforce the server's kick eligibility policy.

	for( int i = 1; i <= engine->GetMaxClients(); ++i)
	{
		player_info_t playerInfo;
		if( engine->GetPlayerInfo(i, &playerInfo) && !playerInfo.fakeplayer && !playerInfo.ishltv )
		{
			if ( GameClientExports()->IsPlayerKickableByLocalPlayer( i ) )
			{
				m_KickablePlayersUserIDs.AddToTail( playerInfo.userID );
			}
		}
	}

	UpdatePlayerPage();
}

void InGameKickPlayerList::UpdatePlayerPage()
{
	const int iKickablePlayers = m_KickablePlayersUserIDs.Count();
	const int lastPage = MAX( 0, iKickablePlayers - 1 ) / KICK_PLAYER_LIST_MAX_PLAYERS;
	m_iPlayerPage = clamp( m_iPlayerPage, 0, lastPage );
	const int firstPlayer = m_iPlayerPage * KICK_PLAYER_LIST_MAX_PLAYERS;
	SetControlVisible( "BtnPrevPage", m_iPlayerPage > 0 );
	SetControlVisible( "BtnNextPage", m_iPlayerPage < lastPage );
	CUtlVector< Panel * > navigation;

	// If there are no players to be kicked, hide the description and show the label explaining why 
	// there are no players to choose

	SetControlVisible( "LblDescription", iKickablePlayers > 0 );
	SetControlVisible( "LblNoPlayers", iKickablePlayers == 0 );

	for ( int i=0;i<KICK_PLAYER_LIST_MAX_PLAYERS; i++ )
	{
		L4D360HybridButton *pButton = dynamic_cast< L4D360HybridButton* >( FindChildByName( VarArgs( "BtnPlayer%d", i+1 ) ) );
		if ( pButton )
		{
			if ( firstPlayer + i < iKickablePlayers )
			{
				int userID = m_KickablePlayersUserIDs.Element( firstPlayer + i );

				player_info_t playerInfo;
				if( engine->GetPlayerInfo( engine->GetPlayerForUserID(userID), &playerInfo ) )
				{
					pButton->SetVisible( true );
					pButton->SetText( playerInfo.name );
					pButton->SetCommand( VarArgs( "KickPlayer%d", userID ) );
					navigation.AddToTail( pButton );
				}
				else
				{
					pButton->SetVisible( false );
				}
			}
			else
			{
				pButton->SetVisible( false );
			}
		}
	}
	Panel *previous = FindChildByName( "BtnPrevPage" );
	Panel *next = FindChildByName( "BtnNextPage" );
	Panel *cancel = FindChildByName( "BtnCancel" );
	if ( previous && previous->IsVisible() )
		navigation.AddToTail( previous );
	if ( next && next->IsVisible() )
		navigation.AddToTail( next );
	if ( cancel )
		navigation.AddToTail( cancel );
	FOR_EACH_VEC( navigation, i )
	{
		navigation[i]->SetNavUp( navigation[( i + navigation.Count() - 1 ) % navigation.Count()] );
		navigation[i]->SetNavDown( navigation[( i + 1 ) % navigation.Count()] );
	}
}

//=============================================================================
void InGameKickPlayerList::OnCommand(const char *command)
{
	if ( !Q_stricmp( command, "PrevPage" ) || !Q_stricmp( command, "NextPage" ) )
	{
		m_iPlayerPage += !Q_stricmp( command, "NextPage" ) ? 1 : -1;
		UpdatePlayerPage();
		Panel *first = FindChildByName( "BtnPlayer1" );
		if ( first && first->IsVisible() )
			first->NavigateTo();
		return;
	}
	if ( !Q_strncmp( command, "KickPlayer", 10 ) && Q_strlen(command) > 10 )
	{
		int iUserID = atoi( command+10 );

		// make sure it's a real userid
		const int entIndex = engine->GetPlayerForUserID( iUserID );
		if ( entIndex > 0 && GameClientExports()->IsPlayerKickableByLocalPlayer( entIndex ) )
		{
			engine->ClientCmd( VarArgs( "callvote Kick %d", iUserID ) );
		}
		
		engine->ClientCmd_Unrestricted("gameui_hide");		
		Close();
	}
	else if ( !Q_strcmp( command, "Cancel" ) )
	{
		engine->ClientCmd_Unrestricted("gameui_hide");		
		Close();
	}
}
