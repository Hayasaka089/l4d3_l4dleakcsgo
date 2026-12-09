//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vflyoutmenu.h"
#include "vgenericpanellist.h"
#include "vfooterpanel.h"
#include "vhybridbutton.h"

#include "tier1/keyvalues.h"
#include "vgui/isurface.h"
#include "vgui/ischeme.h"

#include "filesystem.h"
#include "fmtstr.h"
#include "vstdlib/random.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace L4D360UI;
using namespace vgui;

DECLARE_BUILD_FACTORY( FlyoutMenu );


// Keep the authored row spacing aligned with each button's full hitbox.
// The old PC-only 0.7 scale moved the buttons without shrinking their bounds.
#define FLYOUTMENU_TALL_SCALE ( 1.0f )


//=============================================================================
// FlyoutMenu
//=============================================================================
FlyoutMenu::FlyoutMenu( vgui::Panel *parent, const char* panelName )
: BaseClass( parent, panelName )
{
	SetProportional( true );

	m_offsetX = 0;
	m_offsetY = 0;
	m_navFrom = NULL;
	m_lastChildNotified = NULL;
	m_listener = NULL;
	m_resFile[0] = '\0';
	m_defaultControl = NULL;

	m_szInitialSelection[0] = 0;
	m_FromOriginalTall = 0;

	m_bOnlyActiveUser = false;
	m_bExpandUp = false;
	m_bUsingWideAtOpen = false;
	m_bStandalonePositioning = false;
	m_bDirectCommandTarget = false;
	m_bNoBlindNavigation = false;
	m_bSolidFill = false;
}

FlyoutMenu::~FlyoutMenu()
{
	if ( sm_pActiveMenu == this )
	{
		sm_pActiveMenu = NULL;
	}
}

void FlyoutMenu::PaintBackground()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	Color borderColor = pScheme->GetColor( "HybridButton.BorderColor", Color( 0, 0, 0, 255 ) );

	int wide, tall;
	GetSize( wide, tall );

	int iHalfWide = wide/2;
	int iFourthWide = wide/4;

	int fadePoint = 220;
	if ( m_bUsingWideAtOpen )
	{
		// wide at open is hack that pulls the flyout back
		// but this generally then overlaps text underneath the flyout
		// so push the opaque region closer to far right edge to obscure overlap
		iFourthWide = 0.70f * iHalfWide;
		fadePoint = 245;
	}

	surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	surface()->DrawFilledRect( 0, 0, iHalfWide, tall );
	if ( m_bSolidFill )
	{
		surface()->DrawFilledRect( iHalfWide, 0, wide, tall );
	}
	else
	{
		surface()->DrawFilledRectFade( iHalfWide, 0, iHalfWide + iFourthWide, tall, 255, fadePoint, true );
		surface()->DrawFilledRectFade( iHalfWide + iFourthWide, 0, wide, tall, fadePoint, 0, true );
	}

	// draw border lines
	surface()->DrawSetColor( borderColor );
	surface()->DrawFilledRectFade( 0, 0, wide, 2, 255, 0, true );
	surface()->DrawFilledRectFade( 0, tall-2, wide, tall, 255, 0, true );

	if ( m_bExpandUp )
	{
		surface()->DrawFilledRect( 0, 0, 2, tall-m_FromOriginalTall+2 );
	}
	else
	{
		surface()->DrawFilledRect( 0, m_FromOriginalTall-2, 2, tall );
	}
}

void FlyoutMenu::SetInitialSelection( const char *szInitialSelection )
{
	m_szInitialSelection[0] = 0;
	if ( szInitialSelection )
	{
		Q_strncpy( m_szInitialSelection, szInitialSelection, sizeof( m_szInitialSelection ) );
		if ( vgui::Panel *pNewDefault = dynamic_cast< vgui::Panel* >( FindChildByName( m_szInitialSelection ) ) )
		{
			m_defaultControl = pNewDefault;
		}
	}
}

void FlyoutMenu::SetBGTall( int iTall )
{
	Panel *bgPanel = FindChildByName( "PnlBackground" );
	if ( bgPanel )
	{
		bgPanel->SetTall( vgui::scheme()->GetProportionalScaledValue( iTall ) );
	}
}

void FlyoutMenu::OpenMenu( vgui::Panel * flyFrom, vgui::Panel* initialSelection, bool reloadRes, vgui::Panel *pPositionAnchor )
{
	if ( GetActiveMenu() == this )
	{
		CloseMenu( NULL );
		return;
	}

	// If another flyout menu is currently open, close it.
	CloseActiveMenu( this );

	if ( reloadRes && m_resFile[0] != '\0' )
	{
		LoadControlSettings( m_resFile );
	}

	m_navFrom = flyFrom;
	if ( !pPositionAnchor )
		pPositionAnchor = flyFrom;
	if ( pPositionAnchor )
	{
		int x = 0, y = 0, wide = 0, tall = 0;
		if ( m_bStandalonePositioning )
		{
			// Retail treats standalone anchors as already being in the flyout's
			// parent coordinate space. Preserve that contract, then move to
			// screen space for viewport clipping below.
			pPositionAnchor->GetBounds( x, y, wide, tall );
			if ( GetParent() )
				GetParent()->LocalToScreen( x, y );
		}
		else
		{
			// Anchors may be nested inside dropdowns or other panels. Convert
			// through screen space rather than assuming a single parent offset.
			pPositionAnchor->GetSize( wide, tall );
			pPositionAnchor->LocalToScreen( x, y );
		}

		int yButtonCompensate = 0;
		L4D360HybridButton *button = dynamic_cast< L4D360HybridButton* >( pPositionAnchor );
		if ( button )
		{
			button->SetOpen();
			// If the parent button's bounds have increased due to drawing a texture that extends outside its button bounds,
			// take that into account.  Shift the flyout menu down by half of the increase so the flyout menu aligns with
			// the authored size of the button.
			if ( button->GetStyle() != L4D360HybridButton::BUTTON_GAMEMODE )
			{
				yButtonCompensate = ( tall - button->GetOriginalTall() ) / 2;
			}
			if ( button->GetStyle() == L4D360HybridButton::BUTTON_DROPDOWN || button->GetStyle() == L4D360HybridButton::BUTTON_GAMEMODE )
			{
				int wideAtOpen = button->GetWideAtOpen();
				if ( wideAtOpen )
				{
					wide = wideAtOpen;
					m_bUsingWideAtOpen = true;
				}
			}
			m_FromOriginalTall = button->GetOriginalTall();
		}

		if ( m_bExpandUp )
		{
			y -= ( GetTall() - m_FromOriginalTall );
		}

		const int anchorScreenX = x;
		x += wide + m_offsetX;
		y += m_offsetY + yButtonCompensate;

		// Clamp in absolute screen coordinates. A dialog frame can be taller
		// than the available area above the footer and start at a negative Y;
		// clamping against its local (0,0) bounds still leaves a flyout offscreen.
		int screenWide = 0, screenTall = 0;
		surface()->GetScreenSize( screenWide, screenTall );
		int clipX0 = 0, clipY0 = 0, clipX1 = screenWide, clipY1 = screenTall;
		if ( GetParent() )
			GetParent()->GetClipRect( clipX0, clipY0, clipX1, clipY1 );

		// The parent clip rect is absolute; intersect it with the actual viewport.
		clipX0 = MAX( 0, clipX0 );
		clipY0 = MAX( 0, clipY0 );
		clipX1 = MIN( screenWide, clipX1 );
		clipY1 = MIN( screenTall, clipY1 );
		if ( clipX1 < clipX0 )
			clipX1 = clipX0;
		if ( clipY1 < clipY0 )
			clipY1 = clipY0;

		const int right = MAX( clipX0, clipX1 - GetWide() );
		const int bottom = MAX( clipY0, clipY1 - GetTall() );
		if ( x > right && anchorScreenX - GetWide() >= clipX0 )
		{
			const int leftX = anchorScreenX - GetWide() - m_offsetX;
			if ( leftX >= clipX0 )
				x = leftX;
		}
		x = clamp( x, clipX0, right );
		y = clamp( y, clipY0, bottom );

		if ( GetParent() )
			GetParent()->ScreenToLocal( x, y );
		SetPos( x, y );
	}	
	else
	{
		m_FromOriginalTall = 0;
	}

	bool navigated = false;
	
	// Highlight the default item
	if ( initialSelection )
	{
		m_defaultControl = initialSelection;
	}

	if ( m_defaultControl )
	{
		m_defaultControl->NavigateTo();
		navigated = true;
	}

	if ( !navigated )
	{
		NavigateTo();
	}

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		FooterFormat_t format = footer->GetFormat();
		if ( format == FF_MAINMENU )
		{
			// change to main menu format with flyout open
			format = FF_MAINMENU_FLYOUT;
		}

		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, format, footer->GetHelpTextEnabled() );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Cancel" );
	}

	// keep track of what menu is open
	sm_pActiveMenu = this;	

	SetVisible( true );
}

void FlyoutMenu::CloseMenu( vgui::Panel * flyTo )
{
	Assert( sm_pActiveMenu == NULL || sm_pActiveMenu == this );		// if we think there is an active menu right now, it should be us
	sm_pActiveMenu = NULL;

	//clear any items that may have been highlighted
	for ( int i = 0; i != GetChildCount(); ++i )
	{
		vgui::Panel *pPanel = GetChild(i);
		pPanel->NavigateFrom();
	}

	if ( flyTo )
	{
		flyTo->NavigateTo();
	}

	SetVisible( false );
	
	if ( m_listener )
	{
		m_listener->OnFlyoutMenuClose( flyTo );
	}

	L4D360HybridButton *button = dynamic_cast< L4D360HybridButton* >( m_navFrom );
	if ( button )
	{
		button->SetClosed();
	}
}

void FlyoutMenu::ApplySettings( KeyValues* inResourceData )
{
	BaseClass::ApplySettings( inResourceData );
	
	const char* resFile = inResourceData->GetString( "ResourceFile", NULL );
	if ( resFile )
	{
		V_snprintf( m_resFile, DEFAULT_STR_LEN, "%s", resFile );
		LoadControlSettings( resFile );
	}

	// cannot support arbitrary offsets with new look
	//
	m_offsetX = 0;
	m_offsetY = 0;

	const char* initFocus = inResourceData->GetString( "InitialFocus", NULL );

	// If explicitly overriding by code, honor code request
	if ( m_szInitialSelection[0] )
	{
		 initFocus = m_szInitialSelection;
	}

	if ( initFocus && initFocus[0] )
	{
		m_defaultControl = dynamic_cast< vgui::Panel* >( FindChildByName( initFocus ) );
	}

	m_bOnlyActiveUser = ( inResourceData->GetInt( "OnlyActiveUser", 0 ) != 0 );

	m_bExpandUp = ( inResourceData->GetInt( "ExpandUp", 0 ) != 0 );
	m_bStandalonePositioning  = ( inResourceData->GetInt( "StandalonePositioning", 0 ) != 0 );
	m_bDirectCommandTarget = ( inResourceData->GetInt( "DirectCommandTarget", 0 ) != 0 );
}

void FlyoutMenu::ApplySchemeSettings( vgui::IScheme* pScheme )
{
	if ( pScheme )
	{
		vgui::Panel* bgPanel = FindChildByName( "PnlBackground" );
		if ( bgPanel )
		{
//			bgPanel->SetBgColor( pScheme->GetColor( "Flyout.BgColor" , Color( 0, 0, 0, 255 ) ) );
//			bgPanel->SetBorder( pScheme->GetBorder( "FlyoutBorder" ) );

			// just use the PnlBackground to set size, not needed for anything else
			int wide, tall;
			bgPanel->GetSize( wide, tall );

			tall *= FLYOUTMENU_TALL_SCALE;

			int iPanelWide, iPanelTall;

			GetSize( iPanelWide, iPanelTall );

			if ( wide != iPanelWide || tall != iPanelTall )
			{
				for( int i = 0; i < GetChildCount(); ++i )
				{
					vgui::Button* button = dynamic_cast< vgui::Button* >( GetChild( i ) );
					if( button )
					{
						int iXPos, iYPos;
						button->GetPos( iXPos, iYPos );
						iYPos = iYPos * FLYOUTMENU_TALL_SCALE;
						button->SetPos( iXPos, iYPos );

						// Localized child controls can be wider than PnlBackground
						// (for example Green Flu Stories in the English campaign flyout).
						wide = MAX( wide, button->GetWide() );
						tall = MAX( tall, iYPos + button->GetTall() );
					}
				}

				SetSize( wide, tall );

				// PnlBackground is only a sizing sentinel. Store the expanded
				// height in its unscaled coordinate space so a repeated scheme
				// application does not scale the buttons a second time.
				const int backgroundTall = ( int )( ( float )tall / FLYOUTMENU_TALL_SCALE + 0.999f );
				bgPanel->SetSize( wide, backgroundTall );
			}

			bgPanel->SetVisible( false );
		}
	}

	SetPaintBackgroundEnabled( true );
}

// Load the control settings 
void FlyoutMenu::LoadControlSettings( const char *dialogResourceName, const char *pathID, KeyValues *pPreloadedKeyValues, KeyValues *pConditions )
{
	// Use the keyvalues they passed in or load them using special hook for flyouts generation
	KeyValues *rDat = pPreloadedKeyValues;
	if ( char const *szAutogenerateIdx = StringAfterPrefix( dialogResourceName, "FlmChapterXXautogenerated_" ) )
	{
		if ( pPreloadedKeyValues )
			pPreloadedKeyValues->deleteThis();
		pPreloadedKeyValues = NULL;

		// check the skins directory first, if an explicit pathID hasn't been set
		char const *szLoadFile = strchr( szAutogenerateIdx, '/' );
		Assert( szLoadFile );
		if ( szLoadFile )
			++ szLoadFile;
		else
			return;

		// load the resource data from the file
		rDat = new KeyValues( dialogResourceName );

		bool bSuccess = false;
		if ( !IsX360() && !pathID )
		{
			bSuccess = rDat->LoadFromFile(g_pFullFileSystem, szLoadFile, "SKIN");
		}
		if ( !bSuccess )
		{
			bSuccess = rDat->LoadFromFile(g_pFullFileSystem, szLoadFile, pathID);
		}
		if ( bSuccess )
		{
			if ( IsX360() )
			{
				rDat->ProcessResolutionKeys( GetL4D2ResolutionKey() );
			}
		}


		// Find the auto-generated-chapter hook
		if ( KeyValues *pHook = rDat->FindKey( "BtnChapter" ) )
		{
			int numChapters = atoi( szAutogenerateIdx );

			if ( KeyValues *pBkgndTall = rDat->FindKey( "PnlBackground/tall" ) )
			{
				pBkgndTall->SetInt( NULL, pBkgndTall->GetInt() + ( numChapters - 1 ) * pHook->GetInt( "tall" ) );
			}

			for ( int k = 1; k <= numChapters; ++ k )
			{
				KeyValues *pChapter = pHook->MakeCopy();
				
				pChapter->SetName( CFmtStr( "%s%d", pHook->GetName(), k ) );
				pChapter->SetString( "navDown", CFmtStr( "%s%d", pHook->GetName(),
					1 + ( ( numChapters + k - 1 + 1 ) % numChapters ) )
					);
				pChapter->SetString( "navUp", CFmtStr( "%s%d", pHook->GetName(),
					1 + ( ( numChapters + k - 1 - 1 ) % numChapters ) )
					);

				pChapter->SetInt( "ypos", pHook->GetInt( "ypos" ) + ( k - 1 ) * pHook->GetInt( "tall" ) );
				
				char const *arrFields[] = { "fieldName", "labelText", "command" };
				for ( int j = 0; j < ARRAYSIZE( arrFields ); ++ j )
					pChapter->SetString( arrFields[j], CFmtStr( "%s%d", pHook->GetString( arrFields[j] ), k ) );
				
				rDat->AddSubKey( pChapter );
			}

			rDat->RemoveSubKey( pHook );
			pHook->deleteThis();
		}
	}

	// Load the setting for whether left-right blind navigation is supported
	bool bNoLeftRightAutoNavigation = false;
	bool bRandomizeItems = false;
	if ( KeyValues *pFlMenuSettings = new KeyValues( dialogResourceName ) )
	{
		if ( pFlMenuSettings->LoadFromFile(g_pFullFileSystem, dialogResourceName, pathID) )
		{
			m_bNoBlindNavigation = pFlMenuSettings->GetBool( "FlyoutMenuSettings/noblindnavigation" );
			bNoLeftRightAutoNavigation = pFlMenuSettings->GetBool( "FlyoutMenuSettings/noleftrightautonav" );
			m_bSolidFill = pFlMenuSettings->GetBool( "FlyoutMenuSettings/solidfill" );
			bRandomizeItems = pFlMenuSettings->GetBool( "FlyoutMenuSettings/randomizeitems" );
		}
		pFlMenuSettings->deleteThis();
	}

	BaseClass::LoadControlSettings( dialogResourceName, pathID, rDat, pConditions );
	if ( rDat != pPreloadedKeyValues )
	{
		rDat->deleteThis();
	}

	// After the settings have been loaded, adjust left/right navigation
	// if it hasn't been set on children that have navup/navdown
	if ( !bNoLeftRightAutoNavigation )
	{
		for( int i = 0; i < GetChildCount(); ++i )
		{
			class FriendlyButton : public vgui::Button
			{
			public:
				FriendlyButton() : vgui::Button(NULL, NULL, "" ) {}
				void SetNavNames()
				{
					if ( m_sNavLeftName.IsEmpty() )
					{
						m_sNavLeftName = m_sNavUpName;
					}
					if ( m_sNavRightName.IsEmpty() )
					{
						m_sNavRightName = m_sNavDownName;
					}					
				}
			};
			FriendlyButton *button = (FriendlyButton*) dynamic_cast< vgui::Button* >( GetChild( i ) );
			if( button )
				button->SetNavNames();

		}
	}

	if ( bRandomizeItems )
	{
		CUtlVector< vgui::Button * > arrButtons;

		for( int i = 0; i < GetChildCount(); ++i )
		{
			vgui::Button *button = dynamic_cast< vgui::Button* >( GetChild( i ) );
			if( !button )
				continue;

			if ( !button->IsVisible() || !button->IsEnabled() )
				continue;

			arrButtons.AddToTail( button );
		}

		CUtlVector< vgui::Button * > arrOriginalButtons;
		CUtlVector< vgui::Button * > arrRandomButtons;
		arrOriginalButtons.AddMultipleToTail( arrButtons.Count(), arrButtons.Base() );
		for ( int i = 0; i < arrOriginalButtons.Count(); ++ i )
		{
			int iRandomIdx = RandomInt( 0, arrButtons.Count() - 1 );
			arrRandomButtons.AddToTail( arrButtons[ iRandomIdx ] );
			arrButtons.Remove( iRandomIdx );
		}

		//
		// Extract data from original buttons
		//
		struct ButtonData_t
		{
			wchar_t wchBuffer[128];
			KeyValues *kv;
		};
		CUtlVector< void * > arrBtnData;
		for ( int i = 0; i < arrOriginalButtons.Count(); ++ i )
		{
			ButtonData_t *pbd = new ButtonData_t;
			arrOriginalButtons[i]->GetText( pbd->wchBuffer, 128 );
			KeyValues *kv = arrOriginalButtons[i]->GetCommand();
			pbd->kv = kv ? kv->MakeCopy() : NULL;
			arrBtnData.AddToTail( pbd );
		}

		//
		// Store data into random buttons
		//
		for ( int i = 0; i < arrBtnData.Count(); ++ i )
		{
			ButtonData_t *pbd = reinterpret_cast< ButtonData_t * >( arrBtnData[i] );
			arrRandomButtons[i]->SetText( pbd->wchBuffer );
			arrRandomButtons[i]->SetCommand( pbd->kv );
			delete pbd;
		}
	}
}

void FlyoutMenu::SetListener( FlyoutMenuListener* listener )
{
	m_listener = listener;
}

void FlyoutMenu::NotifyChildFocus( vgui::Panel* child )
{
	m_lastChildNotified = child;
	if( m_listener )
	{
		m_listener->OnNotifyChildFocus( child );
	}
}

vgui::Panel* FlyoutMenu::GetLastChildNotified()
{
	return m_lastChildNotified;
}

vgui::Button* FlyoutMenu::FindChildButtonByCommand( const char* command )
{
	for( int i = 0; i < GetChildCount(); ++i )
	{
		vgui::Button* button = dynamic_cast< vgui::Button* >( GetChild( i ) );
		if( !button )
			continue;

		KeyValues* commandVal = button->GetCommand();
		if ( !commandVal )
			continue;
		const char* commandStr = commandVal->GetString( "command", NULL );
		if( commandStr && *commandStr && command )
		{
			if( !Q_stricmp( command, commandStr ) )
			{
				return button;
			}
		}
	}

	return NULL;
}

vgui::Button* FlyoutMenu::FindPrevChildButtonByCommand( const char* command )
{
	// Find the button by command name
	for ( int i = 0; i < GetChildCount(); ++i )
	{
		vgui::Button* button = dynamic_cast< vgui::Button* >( GetChild( i ) );
		if ( button )
		{
			KeyValues* commandVal = button->GetCommand();
			if ( commandVal )
			{
				const char* commandStr = commandVal->GetString( "command", NULL );
				if ( commandStr && *commandStr && command )
				{
					if ( !Q_stricmp( command, commandStr ) )
					{
						return dynamic_cast< vgui::Button* >( button->GetNavUp() );
					}
				}
			}
		}
	}
	return NULL;
}

vgui::Button* FlyoutMenu::FindNextChildButtonByCommand( const char* command )
{
	// Find the button by command name
	for ( int i = 0; i < GetChildCount(); ++i )
	{
		vgui::Button* button = dynamic_cast< vgui::Button* >( GetChild( i ) );
		if ( button )
		{
			KeyValues* commandVal = button->GetCommand();
			if ( commandVal )
			{
				const char* commandStr = commandVal->GetString( "command", NULL );			
				if ( commandStr && *commandStr && command )
				{
					if ( !Q_stricmp( command, commandStr ) )
					{
						return dynamic_cast< vgui::Button* >( button->GetNavDown() );
					}
				}
			}
		}
	}
	return NULL;
}

void FlyoutMenu::OnKeyCodePressed( vgui::KeyCode code )
{
	int iJoystick = GetJoystickForCode( code );

	if ( m_bOnlyActiveUser )
	{
		// Only allow input from the active userid
		int userId = CL4DBasePanel::GetSingleton().GetLastActiveUserId();

		if( iJoystick != userId || iJoystick < 0 )
		{	
			return;
		}
	}

	L4D360UI::CL4DBasePanel::GetSingleton().SetLastActiveUserId( iJoystick );

	vgui::KeyCode basecode = GetBaseButtonCode( code );

	switch( basecode )
	{
	case KEY_XBUTTON_B:
		if ( !s_NavLock )
		{
			s_NavLock = 2;
			CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_BACK );
			CloseMenu( m_navFrom );
			if( m_listener )
			{
				m_listener->OnFlyoutMenuCancelled();
			}
		}
		break;

	case KEY_XBUTTON_INACTIVE_START:
		if ( CL4DFrame *pPanel = dynamic_cast< CL4DFrame * >( m_listener ) )
		{
			pPanel->OnKeyCodePressed( code );
		}
		break;

	default:
		//BaseClass::OnKeyCodePressed( code );
		break;
	}
}

void FlyoutMenu::OnCommand( const char* command )
{
	if ( m_navFrom )
	{
		s_NavLock = 2;
		CloseMenu( m_navFrom );
		if ( m_bDirectCommandTarget )
		{
			m_navFrom->OnCommand( command );
		}
		else if ( m_navFrom->GetParent() )
		{
			m_navFrom->GetParent()->OnCommand( command );
		}
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void FlyoutMenu::CloseActiveMenu( vgui::Panel *pFlyTo )
{
	if ( sm_pActiveMenu )
	{
		if ( sm_pActiveMenu->IsVisible() )
		{
			FlyoutMenu *pOldActiveMenu = sm_pActiveMenu;
			sm_pActiveMenu = NULL;
			pOldActiveMenu->CloseMenu( pFlyTo );
		}		
	}
}

int FlyoutMenu::GetOriginalTall() const
{
	return m_FromOriginalTall;
}

void FlyoutMenu::SetOriginalTall( int t )
{
	m_FromOriginalTall = t;
}

FlyoutMenu *FlyoutMenu::sm_pActiveMenu = NULL;
