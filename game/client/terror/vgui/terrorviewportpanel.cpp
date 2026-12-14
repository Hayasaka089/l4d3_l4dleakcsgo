//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorviewportpanel.h"
#include "hud_basechat.h"
#include "iclientmode.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;


//--------------------------------------------------------------------------------------------------------
CTerrorViewportPanel::CTerrorViewportPanel( IViewPort *pViewPort, const char *panelName ) : Frame( NULL, panelName )
{
	// initialize dialog
	SetTitle( "", true );

	// load the new scheme early!!
	SetScheme( "ClientScheme" );
	SetMoveable( false );
	SetSizeable( false );

	// hide the system buttons
	SetTitleBarVisible( false );
	SetProportional(true);

	InvalidateLayout();

	m_pViewPort = pViewPort;
	m_isChatWindowOpen = false;

	MakePopup();
	// MakePopup enables mouse and keyboard by default. A constructor also
	// cannot dispatch HasInputElements() to a derived passive HUD panel.
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );
	SetVisible( false );
}


//--------------------------------------------------------------------------------------------------------
CTerrorViewportPanel::~CTerrorViewportPanel()
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::ShowPanel(bool bShow)
{
	if ( BaseClass::IsVisible() == bShow && bShow )
		return;

	if ( bShow )
	{
		engine->CheckPoint( GetName() );
	}

	if ( HasInputElements() )
	{
		if ( bShow )
		{
			Activate();
			SetMouseInputEnabled( true );
			SetKeyBoardInputEnabled( !IsInputMouseOnly() );
		}
		else
		{
			SetVisible( false );
			SetMouseInputEnabled( false );
			SetKeyBoardInputEnabled( false );
		}
	}
	else
	{
		SetVisible( bShow );
		SetKeyBoardInputEnabled( false );
		SetMouseInputEnabled( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::OnThink( void )
{
	// Resource reloads and derived ShowPanel overrides may re-enable input
	// on a non-interactive viewport panel. It must never own the cursor.
	if ( !HasInputElements() )
	{
		SetMouseInputEnabled( false );
		SetKeyBoardInputEnabled( false );
		return;
	}
	CBaseHudChat *pChatElement = CBaseHudChat::GetHudChat();

	if ( !pChatElement || !IsVisible() || !HasInputElements() )
	{
		return;
	}

	bool isOpen = ( pChatElement->GetMessageMode() != MM_NONE );
	if ( isOpen != m_isChatWindowOpen )
	{
		UpdateControlFocus();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::UpdateControlFocus( void )
{
	CBaseHudChat *pChatElement = CBaseHudChat::GetHudChat();

	m_isChatWindowOpen = ( pChatElement->GetMessageMode() != MM_NONE );

	SetMouseInputEnabled( !m_isChatWindowOpen );
	SetKeyBoardInputEnabled( !IsInputMouseOnly() && !m_isChatWindowOpen );

	if ( m_isChatWindowOpen )
	{
		pChatElement->MoveToFront();
	}
	else
	{
		MoveToFront();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::Update( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::OnCommand( const char *command )
{
	if ( Q_stricmp( command, "close" ) == 0 )
	{
		Close();
		return;
	}

	BaseClass::OnCommand(command);
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewportPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBorder( NULL );
	SetPaintBackgroundEnabled( false );
	SetCloseButtonVisible( false );
}


//--------------------------------------------------------------------------------------------------------
