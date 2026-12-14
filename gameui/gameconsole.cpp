#include <cctype>
//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//


#include <stdio.h>

#include "gameconsole.h"
#include "gameconsoledialog.h"
#include "loadingdialog.h"
#include "vgui/isurface.h"

#include "keyvalues.h"
#include "vgui/vgui.h"
#include "vgui/ivgui.h"
#include "vgui_controls/panel.h"
#include "convar.h"
#include "vgui/IInput.h"
#include "vgui/IPanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static CGameConsole g_GameConsole;
//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
CGameConsole &GameConsole()
{
	return g_GameConsole;
}
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CGameConsole, IGameConsole, GAMECONSOLE_INTERFACE_VERSION, g_GameConsole);

IGameConsole *IGameConsole()
{
	return &g_GameConsole;
}

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGameConsole::CGameConsole()
{
	m_bInitialized = false;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGameConsole::~CGameConsole()
{
	m_bInitialized = false;
}

//-----------------------------------------------------------------------------
// Purpose: sets up the console for use
//-----------------------------------------------------------------------------
void CGameConsole::Initialize()
{
	m_pConsole = vgui::SETUP_PANEL( new CGameConsoleDialog() ); // we add text before displaying this so set it up now!

	// set the console to taking up most of the right-half of the screen
	int swide, stall;
	vgui::surface()->GetScreenSize(swide, stall);
	int offset = vgui::scheme()->GetProportionalScaledValue(16);

	m_pConsole->SetBounds(
		swide / 2 - (offset * 4),
		offset,
		(swide / 2) + (offset * 3),
		stall - (offset * 8));

	m_bInitialized = true;
}

//-----------------------------------------------------------------------------
// Purpose: activates the console, makes it visible and brings it to the foreground
//-----------------------------------------------------------------------------
void CGameConsole::Activate()
{
	if (!m_bInitialized)
		return;

	vgui::surface()->RestrictPaintToSinglePanel(NULL);
#ifdef TERROR
	m_pConsole->SetMouseInputEnabled( true );
	m_pConsole->SetKeyBoardInputEnabled( true );
#endif
	m_pConsole->Activate();
}

//-----------------------------------------------------------------------------
// Purpose: hides the console
//-----------------------------------------------------------------------------
void CGameConsole::Hide()
{
	if (!m_bInitialized)
		return;

#ifdef TERROR
	// Console closing is an input handoff, not a visual fade.
	const vgui::VPANEL root = m_pConsole->GetVPanel();
	const vgui::VPANEL capture = vgui::input()->GetMouseCapture();
	if ( capture && ( capture == root || vgui::ipanel()->HasParent( capture, root ) ) )
		vgui::input()->SetMouseCapture( 0 );
	const vgui::VPANEL subtree = vgui::input()->GetModalSubTree();
	if ( subtree && ( subtree == root || vgui::ipanel()->HasParent( subtree, root ) ) )
		vgui::input()->ReleaseModalSubTree();
	const vgui::VPANEL modal = vgui::input()->GetAppModalSurface();
	if ( modal && ( modal == root || vgui::ipanel()->HasParent( modal, root ) ) )
		vgui::surface()->RestrictPaintToSinglePanel( 0 );
	m_pConsole->SetFadeEffectDisableOverride( true );
#endif
	m_pConsole->Hide();
#ifdef TERROR
	m_pConsole->SetVisible( false );
	m_pConsole->SetMouseInputEnabled( false );
	m_pConsole->SetKeyBoardInputEnabled( false );
	m_pConsole->SetFadeEffectDisableOverride( false );
	vgui::surface()->CalculateMouseVisible();
#endif
}

//-----------------------------------------------------------------------------
// Purpose: clears the console
//-----------------------------------------------------------------------------
void CGameConsole::Clear()
{
	if (!m_bInitialized)
		return;

	m_pConsole->Clear();
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the console is currently in focus
//-----------------------------------------------------------------------------
bool CGameConsole::IsConsoleVisible()
{
	if (!m_bInitialized)
		return false;
	
	return m_pConsole->IsVisible();
}

//-----------------------------------------------------------------------------
// Purpose: activates the console after a delay
//-----------------------------------------------------------------------------
void CGameConsole::ActivateDelayed(float time)
{
	if (!m_bInitialized)
		return;

	m_pConsole->PostMessage(m_pConsole, new KeyValues("Activate"), time);
}

void CGameConsole::SetParent( GameConsolePanelHandle parent )
{	
	if (!m_bInitialized)
		return;

	m_pConsole->SetParent( static_cast<vgui::VPANEL>( parent ));
}

//-----------------------------------------------------------------------------
// Purpose: static command handler
//-----------------------------------------------------------------------------
void CGameConsole::OnCmdCondump()
{
	g_GameConsole.m_pConsole->DumpConsoleTextToFile();
}

CON_COMMAND( condump, "dump the text currently in the console to condumpXX.log" )
{
	g_GameConsole.OnCmdCondump();
}

void CGameConsole::Shutdown()
{
	if ( m_pConsole )
	{
		m_pConsole->SetVisible( false );
		m_pConsole->MarkForDeletion();
		m_pConsole = NULL;
	}
	 m_bInitialized = false;
}
