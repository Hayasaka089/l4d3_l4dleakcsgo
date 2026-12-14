//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vcloud.h"
#include "vfooterpanel.h"
#include "vdropdownmenu.h"
#include "vslidercontrol.h"
#include "vhybridbutton.h"
#include "engineinterface.h"
#include "gameui_util.h"
#include "vgui/isurface.h"
#include "vgenericconfirmation.h"
#include "materialsystem/materialsystem_config.h"
#include "configmanager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

//=============================================================================
Cloud::Cloud(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	GameUI().PreventEngineHideGameUI();

	SetDeleteSelfOnClose(true);

	SetProportional( true );
	m_bShouldBeModalInputFocus = true; // This is modal

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);

	m_drpCloud = NULL;

	m_btnCancel = NULL;
}

//=============================================================================
Cloud::~Cloud()
{
	GameUI().AllowEngineHideGameUI();
}

//=============================================================================
void Cloud::Activate()
{
	BaseClass::Activate();

	if ( m_drpCloud )
	{
		CGameUIConVarRef cl_cloud_settings( "cl_cloud_settings" );

		int iCloudSettings = cl_cloud_settings.GetInt();
#ifdef TERROR
		const bool bCloudSupported = cl_cloud_settings.IsValid() && engine && engine->GetAppID() != 480;
		if ( !bCloudSupported )
			iCloudSettings = 0;
		m_drpCloud->SetEnabled( bCloudSupported );
#endif

		if ( iCloudSettings == -1 || iCloudSettings != 0 )
		{
			m_bCloudEnabled = true;
			m_drpCloud->SetCurrentSelection( "SteamCloudEnabled", false );
		}
		else
		{
			m_bCloudEnabled = false;
			m_drpCloud->SetCurrentSelection( "SteamCloudDisabled", false );
		}

		FlyoutMenu *pFlyout = m_drpCloud->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	UpdateFooter();

	if ( m_drpCloud )
	{
		if ( m_ActiveControl )
		{
			m_ActiveControl->NavigateFrom( );
		}

		m_drpCloud->NavigateTo();
		m_ActiveControl = m_drpCloud;
	}
}

void Cloud::UpdateFooter()
{
	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, false );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Controller_Done" );
	}
}

void Cloud::OnThink()
{
	BaseClass::OnThink();

	bool needsActivate = false;

	if( !m_drpCloud )
	{
		m_drpCloud = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpCloud" ) );
		needsActivate |= (m_drpCloud != NULL);
	}

	if( !m_btnCancel )
	{
		m_btnCancel = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnCancel" ) );
		needsActivate |= (m_btnCancel != NULL);
	}

	if( needsActivate )
	{
		Activate();
	}
}

void Cloud::OnKeyCodePressed(KeyCode code)
{
	int joystick = GetJoystickForCode( code );
	int userId = CL4DBasePanel::GetSingleton().GetLastActiveUserId();
	if ( joystick != userId || joystick < 0 )
	{	
		return;
	}

	switch ( GetBaseButtonCode( code ) )
	{
	case KEY_XBUTTON_B:
		// Ready to write that data... go ahead and nav back
		BaseClass::OnKeyCodePressed(code);
		break;

	default:
		BaseClass::OnKeyCodePressed(code);
		break;
	}
}

//=============================================================================
void Cloud::OnCommand(const char *command)
{
	if( Q_stricmp( "SteamCloudEnabled", command ) == 0 )
	{
#ifdef TERROR
		if ( !engine || engine->GetAppID() == 480 )
			return;
#endif
		m_bCloudEnabled = true;
	}
	else if( Q_stricmp( "SteamCloudDisabled", command ) == 0 )
	{
		m_bCloudEnabled = false;
	}
	else if( Q_stricmp( "Back", command ) == 0 )
	{
		OnKeyCodePressed( KEY_XBUTTON_B );
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void Cloud::OnNotifyChildFocus( vgui::Panel* child )
{
}

void Cloud::OnFlyoutMenuClose( vgui::Panel* flyTo )
{
	UpdateFooter();
}

void Cloud::OnFlyoutMenuCancelled()
{
}

//=============================================================================
Panel* Cloud::NavigateBack()
{
	CGameUIConVarRef cl_cloud_settings( "cl_cloud_settings" );
#if defined( TERROR )
	// AppID 480 is shared; keep all Steam Cloud settings disabled for this development branch.
	if ( engine && engine->GetAppID() == 480 )
	{
		cl_cloud_settings.SetValue( 0 );
	}
	else
	{
		cl_cloud_settings.SetValue( m_bCloudEnabled ? ( STEAMREMOTESTORAGE_CLOUD_CONFIG | STEAMREMOTESTORAGE_CLOUD_SPRAY ) : 0 );
	}
#else
	cl_cloud_settings.SetValue( ( ( m_bCloudEnabled ) ? ( STEAMREMOTESTORAGE_CLOUD_CONFIG | STEAMREMOTESTORAGE_CLOUD_SPRAY ) : ( 0 ) ) );
#endif

	return BaseClass::NavigateBack();
}

void Cloud::PaintBackground()
{
	BaseClass::DrawDialogBackground( "#L4D360UI_Cloud_Title", NULL, "#L4D360UI_Cloud_Subtitle", NULL, NULL, true );
}

void Cloud::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// required for new style
	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();
}
