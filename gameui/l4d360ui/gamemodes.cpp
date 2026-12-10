//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "gamemodes.h"
#include "fmtstr.h"
#include "vgui/isurface.h"
#include "vgui/ilocalize.h"
#include "vgui/iinput.h"
#include "../l4d360ui/vflyoutmenu.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace L4D360UI;
using namespace vgui;

DECLARE_BUILD_FACTORY( GameModes );

// There is only one game mode carousel, so safe to save this state.
// This allows the children panels that "throw" back to the main menu to have
// the carousel in the same state when it navigated to them.
CUtlString g_CurrentModeIdSave;

GameModes::GameModes( Panel *pParent, const char *pName ) : BaseClass( pParent, pName, "" )
{
	SetProportional( true );
	SetPaintBorderEnabled( false );
	SetPaintBackgroundEnabled( true );

	m_nPicWidth = 0;
	m_nPicHeight = 0;

	m_nSubPics = 0;
	m_nSubPicGap = 0;
	m_nSubPicWidth = 0;
	m_nSubPicHeight = 0;

	m_nLeftArrowX = 0;
	m_nLeftArrowY = 0;
	m_nRightArrowX = 0;
	m_nRightArrowY = 0;
	m_nRightArrowOffsetX = 0;

	m_bVerticalLayout = false;
	m_nVerticalVisible = 3;
	m_nVerticalPicX = m_nVerticalTitleGap = m_nVerticalArrowGap = m_nVerticalScrollDirection = 0;
	m_nVerticalPreviewWide = m_nVerticalPreviewTall = 0;
	m_flVerticalScrollStart = 0.0f;
	m_nActive = 0;
	m_startScrollTime = 0;
	m_bLeftScroll = false;
	m_bHideLabels = false;
	m_nScrollMultipleCount = 0;

	m_nLeftArrowId = -1;
	m_nRightArrowId = -1;
	m_nBorderImageId = -1;
	m_nTopBorderImageId = -1;
	m_nBottomBorderImageId = -1;
}

GameModes::~GameModes()
{
	// Purposely not destroying our texture IDs, they are finds.
	// The naive create/destroy pattern causes excessive i/o for no benefit.
	// These images will always have to be there anyways.

	m_GameModeInfos.Purge();
}

void GameModes::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	const char *pTopImageName = pScheme->GetResourceString( "Frame.TopBorderImage" );
	m_nTopBorderImageId = vgui::surface()->DrawGetTextureId( pTopImageName );
	if ( m_nTopBorderImageId == -1 )
	{
		m_nTopBorderImageId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_nTopBorderImageId, pTopImageName, true, false );	
	}

	const char *pBottomImageName = pScheme->GetResourceString( "Frame.BottomBorderImage" );
	m_nBottomBorderImageId = vgui::surface()->DrawGetTextureId( pBottomImageName );
	if ( m_nBottomBorderImageId == -1 )
	{
		m_nBottomBorderImageId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_nBottomBorderImageId, pBottomImageName, true, false );	
	}

	m_smearColor = pScheme->GetColor( "Frame.SmearColor", Color( 0, 0, 0, 200 ) );
}

void GameModes::OnKeyCodePressed( vgui::KeyCode code )
{
	if ( IsX360() )
	{
		return BaseClass::OnKeyCodeTyped( code );
	}

	if ( m_bVerticalLayout )
	{
		if ( code == KEY_UP || code == KEY_XBUTTON_UP || code == KEY_XSTICK1_UP )
		{
			NavigateVertical( this, -1 );
			return;
		}
		if ( code == KEY_DOWN || code == KEY_XBUTTON_DOWN || code == KEY_XSTICK1_DOWN )
		{
			NavigateVertical( this, 1 );
			return;
		}
	}
	bool bHandled = false;

	switch( code )
	{
	case KEY_XSTICK1_LEFT:
	case KEY_XBUTTON_LEFT:
	case KEY_LEFT:
		if ( !IsScrollBusy() && m_nSubPics )
		{
			if ( FlyoutMenu::GetActiveMenu() )
			{
				FlyoutMenu::CloseActiveMenu( this );
			}

			ScrollLeft();
			bHandled = true;
		}
		break;

	case KEY_XSTICK1_RIGHT:
	case KEY_XBUTTON_RIGHT:
	case KEY_RIGHT:
		if ( !IsScrollBusy() && m_nSubPics )
		{
			if ( FlyoutMenu::GetActiveMenu() )
			{
				FlyoutMenu::CloseActiveMenu( this );
			}

			ScrollRight();
			bHandled = true;
		}
		break;

	case KEY_XSTICK1_UP:
	case KEY_XBUTTON_UP:
	case KEY_UP:
		if ( NavigateUp() )
		{
			bHandled = true;
		}
		break;

	case KEY_XSTICK1_DOWN:
	case KEY_XBUTTON_DOWN:
	case KEY_DOWN:
		if ( NavigateDown() )
		{
			bHandled = true;
		}
		break;
	}

	if ( !bHandled )
	{
		BaseClass::OnKeyCodeTyped(code);
	}
}

void GameModes::ApplySettings( KeyValues *pInResourceData )
{
	BaseClass::ApplySettings( pInResourceData );

	vgui::HScheme hScheme = vgui::scheme()->GetScheme( "L4D360UIScheme" );
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( hScheme );
	if ( !pScheme )
		return;

	const char *pImageName = pInResourceData->GetString( "borderimage", "" );
	m_nBorderImageId = vgui::surface()->DrawGetTextureId( pImageName );
	if ( m_nBorderImageId == -1 )
	{
		m_nBorderImageId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_nBorderImageId, pImageName, true, false );	
	}

	pImageName = pInResourceData->GetString( "leftarrow", "" );
	m_nLeftArrowId = vgui::surface()->DrawGetTextureId( pImageName );
	if ( m_nLeftArrowId == -1 )
	{
		m_nLeftArrowId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_nLeftArrowId, pImageName, true, false );	
	}

	pImageName = pInResourceData->GetString( "rightarrow", "" );
	m_nRightArrowId = vgui::surface()->DrawGetTextureId( pImageName );
	if ( m_nRightArrowId == -1 )
	{
		m_nRightArrowId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_nRightArrowId, pImageName, true, false );	
	}

	m_nPicOffsetX = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "picoffsetx", 0 ) );
	m_nPicWidth = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "picwidth", 0 ) );
	m_nPicHeight = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "picheight", 0 ) );

	m_nMenuTitleX = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "menutitlex", 0 ) );
	m_nMenuTitleY = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "menutitley", 0 ) );
	m_nMenuTitleWide = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "menutitlewide", 0 ) );
	m_nMenuTitleTall = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "menutitletall", 0 ) );

	m_nSubPics = pInResourceData->GetInt( "subpics", 0 );
	m_nSubPicGap = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "subpicgap", 0 ) );
	m_nSubPicOffsetX = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "subpicoffsetx", 0 ) );
	m_nSubPicOffsetY = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "subpicoffsety", 0 ) );
	m_nSubPicWidth = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "subpicwidth", 0 ) );
	m_nSubPicHeight = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "subpicheight", 0 ) );
	m_bHideLabels = !!vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "hidelabels", 0 ) );

	m_nArrowWidth = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "arrowwidth", 0 ) );
	m_nArrowHeight = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "arrowheight", 0 ) );
	m_nArrowOffsetY = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "arrowoffsety", 0 ) );
	m_nRightArrowOffsetX = vgui::scheme()->GetProportionalScaledValue( pInResourceData->GetInt( "rightarrowoffsetx", 0 ) );

	m_hNameFont = pScheme->GetFont( pInResourceData->GetString( "subpicnamefont", "" ), true );
	m_nNameFontHeight = vgui::surface()->GetFontTall( m_hNameFont );

	const char *pNavUp = pInResourceData->GetString( "navUp", "" );
	const char *pNavDown = pInResourceData->GetString( "navDown", "" );

	int wideAtOpen = pInResourceData->GetInt( "wideatopen", 0 );

	// A resource can opt in or out at any reload. Keep the stock carousel
	// path intact when neither the old nor the new resource opts in.
	const char *pLayout = pInResourceData->GetString( "layout", "" );
	const bool bVertical = IsPC() && ( !Q_stricmp( pLayout, "vertical_carousel" ) || !Q_stricmp( pLayout, "vertical" ) );
	if ( bVertical || m_bVerticalLayout )
	{
		FlyoutMenu *pFlyout = FlyoutMenu::GetActiveMenu();
		if ( pFlyout && pFlyout->GetNavFrom() && pFlyout->GetNavFrom()->GetParent() == this )
			FlyoutMenu::CloseActiveMenu();
		// Remove only generated mode controls, never unrelated resource controls.
		for ( int i = 0; i < m_GameModeInfos.Count(); ++i )
		{
			delete m_GameModeInfos[i].m_pHybridButton;
		}
		m_startScrollTime = 0;
		m_nScrollMultipleCount = 0;
	}
	m_bVerticalLayout = bVertical;
	if ( m_bVerticalLayout )
		m_nMenuTitleWide = vgui::scheme()->GetProportionalScaledValue( clamp( pInResourceData->GetInt( "vertical_titlewide", 500 ), 100, 500 ) );
	m_nVerticalVisible = clamp( pInResourceData->GetInt( "vertical_visible", 3 ), 3, 4 );
	m_nVerticalArrowGap = vgui::scheme()->GetProportionalScaledValue( clamp( pInResourceData->GetInt( "vertical_arrowgap", 4 ), 0, 20 ) );
	m_nVerticalPicX = vgui::scheme()->GetProportionalScaledValue( clamp( pInResourceData->GetInt( "vertical_picx", 10 ), 4, 80 ) );
	m_nVerticalTitleGap = vgui::scheme()->GetProportionalScaledValue( clamp( pInResourceData->GetInt( "vertical_titlegap", 6 ), 0, 30 ) );
	m_nVerticalPreviewWide = m_nSubPicWidth;
	m_nVerticalPreviewTall = m_nSubPicHeight;
	m_flVerticalScrollStart = 0.0f;
	m_nVerticalScrollDirection = 0;

	// need to reset due to video mode change, alt+tab, etc
	m_GameModeInfos.Purge();

	// find all modes
	for ( KeyValues *pModeKey = pInResourceData->GetFirstTrueSubKey(); pModeKey; pModeKey = pModeKey->GetNextTrueSubKey() )
	{
		pImageName = pModeKey->GetString( "image", "" );
		int nImageId = vgui::surface()->DrawGetTextureId( pImageName );
		if ( nImageId == -1 )
		{
			nImageId = vgui::surface()->CreateNewTextureID();
			vgui::surface()->DrawSetTextureFile( nImageId, pImageName, true, false );	
		}

		int iIndex = m_GameModeInfos.AddToTail();

		m_GameModeInfos[iIndex].m_NameId = pModeKey->GetString( "id", "" );
		m_GameModeInfos[iIndex].m_NameText = pModeKey->GetString( "name", "" );
		m_GameModeInfos[iIndex].m_CommandText = pModeKey->GetString( "command", "" );
		m_GameModeInfos[iIndex].m_TitleText = pModeKey->GetString( "menutitle", "" );
		m_GameModeInfos[iIndex].m_HintText = pModeKey->GetString( "menuhint", "" );
		m_GameModeInfos[iIndex].m_HintTextDisabled = pModeKey->GetString( "menuhintdisabled", "" );
		m_GameModeInfos[iIndex].m_nImageId = nImageId;
		m_GameModeInfos[iIndex].m_bEnabled = pModeKey->GetBool( "enabled", true );
		m_GameModeInfos[iIndex].m_nCustomMode = pModeKey->GetInt( "custommode", 0 );

		m_GameModeInfos[iIndex].m_pHybridButton = new L4D360HybridButton( 
					this, 
					m_GameModeInfos[iIndex].m_NameId, 
					m_GameModeInfos[iIndex].m_TitleText.String(),
					this->GetParent(), 
					m_GameModeInfos[iIndex].m_CommandText );
		KeyValues *pKV = new KeyValues( "BtnGameMode" );

		int buttonX = vgui::scheme()->GetProportionalNormalizedValue( m_nMenuTitleX );
		int buttonY = vgui::scheme()->GetProportionalNormalizedValue( m_nPicHeight + m_nMenuTitleY );
		int buttonW = vgui::scheme()->GetProportionalNormalizedValue( m_nMenuTitleWide );
		int buttonH = vgui::scheme()->GetProportionalNormalizedValue( m_nMenuTitleTall );

		if ( m_bVerticalLayout )
		{
			buttonX = vgui::scheme()->GetProportionalNormalizedValue( m_nVerticalPicX );
			buttonY = 0; // positioned below the active poster after sizing
			buttonW = vgui::scheme()->GetProportionalNormalizedValue( m_nMenuTitleWide );
		}
		pKV->SetInt( "xpos", buttonX );
		pKV->SetInt( "ypos", buttonY );
		pKV->SetInt( "wide", buttonW );
		pKV->SetInt( "tall", buttonH );
		pKV->SetInt( "autoResize", m_bVerticalLayout ? 0 : 1 );
		pKV->SetInt( "pinCorner", 0 );
		pKV->SetInt( "visible", 0 );
		pKV->SetInt( "enabled", m_GameModeInfos[iIndex].m_bEnabled );
		pKV->SetInt( "tabPosition", 0 );
		if ( IsX360() )
		{
			pKV->SetString( "navUp", pNavUp );
			pKV->SetString( "navDown", pNavDown );
		}
		pKV->SetString( "tooltiptext", m_GameModeInfos[iIndex].m_HintText );
		pKV->SetString( "disabled_tooltiptext", m_GameModeInfos[iIndex].m_HintTextDisabled );
		pKV->SetString( "style", "GameModeButton" );
		pKV->SetInt( "ActivationType", 1 );
		pKV->SetString( "EnableCondition", pModeKey->GetString( "EnableCondition", "" ) );
		pKV->SetInt( "wideatopen", wideAtOpen );

		m_GameModeInfos[iIndex].m_pHybridButton->ApplySettings( pKV );
		pKV->deleteThis();

	}
	
	m_nMenuTitleActualTall = m_nMenuTitleTall;
	if ( m_GameModeInfos.Count() )
	{
		// get the real size
		m_nMenuTitleActualTall = m_GameModeInfos[0].m_pHybridButton->GetTall();

		// fixup the number of subpics to what we actually have
		// one active plus any subpics can only show the modes with no repeat
		m_nSubPics = MIN( m_nSubPics, m_GameModeInfos.Count() - 1 );
	}
	else
	{
		m_nSubPics = 0;
	}

	// exact size fixup width to get hardware clipping on rhs
	int panelWidth, panelHeight;
	GetSize( panelWidth, panelHeight );
	panelWidth = m_nPicOffsetX + m_nPicWidth + m_nSubPicOffsetX + ( m_nSubPics + 1 ) * m_nSubPicWidth + m_nSubPics * m_nSubPicGap;
	panelHeight = m_nPicHeight + m_nMenuTitleY + ( m_nMenuTitleActualTall - m_nMenuTitleTall )/2 + m_nMenuTitleTall;
	if ( m_bVerticalLayout )
	{
		m_nSubPics = 0;
		// Retain retail picwidth/picheight; shrink only previews if a fourth
		// card (or a smaller viewport) would exceed the available height.
		const int nPreviewCount = MAX( 0, VerticalVisibleCount() - 1 );
		const int nGap = MAX( 0, m_nSubPicGap );
		int screenWide, screenTall, posX, posY;
		// Use the actual VGUI parent, not a transient render-target viewport.
		if ( GetParent() )
			GetParent()->GetSize( screenWide, screenTall );
		else
			surface()->GetScreenSize( screenWide, screenTall );
		GetPos( posX, posY );
		if ( nPreviewCount > 0 )
		{
			const int nAvailable = screenTall - posY - 2 * VerticalArrowBand() - m_nPicHeight - m_nVerticalTitleGap - m_nMenuTitleActualTall - nPreviewCount * nGap - nGap;
			const int nTall = MIN( m_nSubPicHeight, MAX( 1, nAvailable / nPreviewCount ) );
			m_nVerticalPreviewWide = m_nSubPicHeight > 0 ? MAX( 1, m_nSubPicWidth * nTall / m_nSubPicHeight ) : 0;
			m_nVerticalPreviewTall = nTall;
		}
		const int nTitleWide = m_nMenuTitleWide;
		panelWidth = MAX( m_nVerticalPicX * 2 + MAX( m_nPicWidth, m_nVerticalPreviewWide ), m_nVerticalPicX + nTitleWide );
		if ( screenWide > posX + m_nVerticalPicX + m_nPicWidth )
			panelWidth = MIN( panelWidth, screenWide - posX );
		panelHeight = 2 * VerticalArrowBand() + m_nPicHeight + m_nVerticalTitleGap + m_nMenuTitleActualTall + nPreviewCount * ( m_nVerticalPreviewTall + nGap ) + nGap;
		for ( int i = 0; i < m_GameModeInfos.Count(); ++i )
		{
			L4D360HybridButton *pButton = m_GameModeInfos[i].m_pHybridButton;
			pButton->SetWide( MAX( 1, panelWidth - m_nVerticalPicX ) );
		}
	}
	SetSize( panelWidth, panelHeight );

	// calc the arrow position for drawing and hit testing
	m_nSubPicX = m_nPicOffsetX + m_nPicWidth + m_nSubPicOffsetX;
	m_nSubPicY = ( m_nPicHeight + m_nMenuTitleY + m_nMenuTitleTall - m_nSubPicHeight )/2 + m_nSubPicOffsetY;
	m_nLeftArrowX = m_nPicOffsetX - m_nSubPicGap - m_nArrowWidth;
	m_nLeftArrowY = m_nSubPicY + m_nSubPicHeight - m_nArrowHeight + m_nArrowOffsetY;

	if ( m_nRightArrowOffsetX )
	{
		m_nRightArrowX = m_nPicOffsetX + m_nPicWidth + m_nSubPicGap + m_nRightArrowOffsetX;
	}
	else
	{
		m_nRightArrowX = m_nSubPicX + m_nSubPics * ( m_nSubPicWidth + m_nSubPicGap );
	}

	m_nRightArrowY = m_nLeftArrowY;

	// try to put back our last known game mode
	// this is to solve the navigation to children when the navigation has been lost
	// or alt+tab, video mode resize
	m_nActive = 0;
	if ( !g_CurrentModeIdSave.IsEmpty() )
	{
		m_nActive = NameIdToModeInfo( g_CurrentModeIdSave.String() );
		if ( m_nActive == -1 )
		{
			// no longer available
			g_CurrentModeIdSave = NULL;
			m_nActive = 0;
		}
	}

	SetActiveGameMode( m_nActive, true );
}

void GameModes::SetActiveGameMode( int nActive, bool bKeepFocus )
{
	if ( !m_GameModeInfos.Count() )
		return;

	int nPrevActive = m_nActive;
	m_nActive = nActive;

	g_CurrentModeIdSave = m_GameModeInfos[m_nActive].m_NameId;

	for ( int i = 0; i < m_GameModeInfos.Count(); ++i )
		m_GameModeInfos[i].m_pHybridButton->SetVisible( i == m_nActive );
	if ( m_bVerticalLayout )
		UpdateVerticalWindow();
	if ( bKeepFocus )
	{
		CL4DBasePanel::GetSingletonPtr()->SafeNavigateTo( m_GameModeInfos[nPrevActive].m_pHybridButton, m_GameModeInfos[m_nActive].m_pHybridButton, false );
	}
}

bool GameModes::GetLastActiveNameId( char *pOutBuffer, int nOutBufferSize )
{
	if ( g_CurrentModeIdSave.IsEmpty() )
		return false;
	
	int nActive = NameIdToModeInfo( g_CurrentModeIdSave.String() );
	if ( nActive == -1 )
		return false;

	V_strncpy( pOutBuffer, g_CurrentModeIdSave.String(), nOutBufferSize );
	return true;
}

int GameModes::VerticalVisibleCount() const
{
	return MIN( m_nVerticalVisible, m_GameModeInfos.Count() );
}

int GameModes::VerticalArrowBand() const
{
	return m_GameModeInfos.Count() > 1 ? MAX( 0, m_nArrowHeight ) + m_nVerticalArrowGap : 0;
}

int GameModes::VerticalFirstSlot() const
{
	return VerticalVisibleCount() >= 3 ? -1 : 0;
}

int GameModes::VerticalLastSlot() const
{
	return VerticalFirstSlot() + VerticalVisibleCount() - 1;
}

void GameModes::GetVerticalCardRect( int nSlot, int &x, int &y, int &w, int &h ) const
{
	const int nGap = MAX( 0, m_nSubPicGap );
	const int nActiveY = VerticalArrowBand() + ( VerticalFirstSlot() < 0 ? m_nVerticalPreviewTall + nGap : 0 );
	w = nSlot == 0 ? m_nPicWidth : m_nVerticalPreviewWide;
	h = nSlot == 0 ? m_nPicHeight : m_nVerticalPreviewTall;
	x = m_nVerticalPicX + ( m_nPicWidth - w ) / 2;
	if ( nSlot < 0 )
		y = nActiveY + nSlot * ( m_nVerticalPreviewTall + nGap );
	else if ( nSlot == 0 )
		y = nActiveY;
	else
		y = nActiveY + m_nPicHeight + m_nVerticalTitleGap + m_nMenuTitleActualTall + nGap + ( nSlot - 1 ) * ( m_nVerticalPreviewTall + nGap );
}

void GameModes::UpdateVerticalWindow()
{
	L4D360HybridButton *pButton = GetHybridButton( m_nActive );
	if ( !pButton )
		return;
	// ApplySettings can run before the parent finishes resizing. Reconcile
	// the real clipping width here so long localized titles and hints fit.
	int px, py;
	GetPos( px, py );
	int nWide = MAX( 2 * m_nVerticalPicX + MAX( m_nPicWidth, m_nVerticalPreviewWide ), m_nVerticalPicX + m_nMenuTitleWide );
	if ( GetParent() && GetParent()->GetWide() > px + m_nVerticalPicX + m_nPicWidth )
		nWide = MIN( nWide, GetParent()->GetWide() - px );
	if ( GetWide() != nWide )
		SetWide( nWide );
	const int nButtonWide = MAX( 1, nWide - m_nVerticalPicX );
	if ( pButton->GetWide() != nButtonWide )
		pButton->SetWide( nButtonWide );
	int x, y, w, h;
	GetVerticalCardRect( 0, x, y, w, h );
	pButton->SetPos( x, y + h + m_nVerticalTitleGap );
	pButton->SetAlpha( 255 );
	pButton->SetMouseInputEnabled( !IsScrollBusy() );
	if ( vgui::Panel *pLeft = GetNavLeft() )
		pButton->SetNavLeft( pLeft );
}

void GameModes::ScrollVertical( int nDirection )
{
	if ( !nDirection || m_GameModeInfos.Count() < 2 || IsScrollBusy() )
		return;
	if ( FlyoutMenu::GetActiveMenu() )
		FlyoutMenu::CloseActiveMenu( this );
	NavigateToChild( m_GameModeInfos[m_nActive].m_pHybridButton );
	m_nVerticalScrollDirection = nDirection;
	m_flVerticalScrollStart = Plat_FloatTime();
	UpdateVerticalWindow();
	CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_CLICK );
}

vgui::Panel *GameModes::NavigateVertical( vgui::Panel *pFrom, int nDirection )
{
	if ( !m_bVerticalLayout || !m_GameModeInfos.Count() )
		return NULL;
	ScrollVertical( nDirection );
	return GetHybridButton( m_nActive );
}

void GameModes::OnThink()
{
	BaseClass::OnThink();
	if ( !m_bVerticalLayout )
		return;

	if ( m_flVerticalScrollStart > 0.0f && Plat_FloatTime() - m_flVerticalScrollStart >= 0.20f )
	{
		const int nCount = m_GameModeInfos.Count();
		const bool bKeepFocus = nCount && m_GameModeInfos[m_nActive].m_pHybridButton->HasFocus();
		m_flVerticalScrollStart = 0.0f;
		if ( nCount )
			SetActiveGameMode( ( m_nActive + m_nVerticalScrollDirection + nCount ) % nCount, bKeepFocus );
	}
	UpdateVerticalWindow();
}

void GameModes::PaintVerticalCarousel()
{
	const int nCount = m_GameModeInfos.Count();
	if ( !nCount )
		return;
	const int nFirst = VerticalFirstSlot(), nLast = VerticalLastSlot();
	const bool bScrolling = m_flVerticalScrollStart > 0.0f;
	const int nStep = bScrolling ? m_nVerticalScrollDirection : 0;
	const float t = bScrolling ? clamp( float( ( Plat_FloatTime() - m_flVerticalScrollStart ) / 0.20f ), 0.0f, 1.0f ) : 0.0f;
	L4D360HybridButton *pActive = GetHybridButton( m_nActive );
	const bool bFocused = pActive && ( pActive->HasFocus() || pActive->GetCurrentState() == L4D360HybridButton::Focus || pActive->GetCurrentState() == L4D360HybridButton::Open );
	// Reuse exactly the mode textures, border and tilted main poster from
	// the retail carousel. Only the direction and card geometry differ.
	for ( int pass = 0; pass < 2; ++pass )
	{
		for ( int i = 0; i < nCount; ++i )
		{
			int a = nLast + 1, b = nLast + 1;
			for ( int slot = nFirst; slot <= nLast; ++slot )
			{
				if ( ( m_nActive + slot + nCount ) % nCount == i ) a = slot;
				if ( ( m_nActive + nStep + slot + 2 * nCount ) % nCount == i ) b = slot;
			}
			const bool bOld = a <= nLast, bNew = b <= nLast;
			if ( !bOld && !bNew ) continue;
			const bool bMain = ( bOld && a == 0 ) || ( bNew && b == 0 );
			if ( bMain != ( pass == 1 ) ) continue;
			int x0, y0, w0, h0, x1, y1, w1, h1;
			GetVerticalCardRect( bOld ? a : b, x0, y0, w0, h0 );
			GetVerticalCardRect( bNew ? b : a, x1, y1, w1, h1 );
			const int alpha = int( 255.0f * ( !bOld ? t : !bNew ? 1.0f - t : 1.0f ) );
			if ( alpha <= 0 ) continue;
			DrawTexturedRectParms_t parms;
			parms.x0 = x0 + int( ( x1 - x0 ) * t );
			parms.y0 = y0 + int( ( y1 - y0 ) * t );
			parms.x1 = parms.x0 + w0 + int( ( w1 - w0 ) * t );
			parms.y1 = parms.y0 + h0 + int( ( h1 - h0 ) * t );
			parms.angle = -3.0f * ( ( a == 0 ? 1.0f - t : 0.0f ) + ( b == 0 ? t : 0.0f ) );
			surface()->DrawSetColor( 255, 255, 255, alpha );
			surface()->DrawSetTexture( m_GameModeInfos[i].m_nImageId );
			surface()->DrawTexturedRectEx( &parms );
			const int border = bMain && bFocused ? 255 : 0;
			surface()->DrawSetColor( border, border, border, alpha );
			surface()->DrawSetTexture( m_nBorderImageId );
			surface()->DrawTexturedRectEx( &parms );
		}
	}

	if ( VerticalArrowBand() > 0 && m_nArrowWidth > 0 && m_nArrowHeight > 0 )
	{
		int mx, my;
		input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );
		const int x = m_nVerticalPicX + ( m_nPicWidth - m_nArrowWidth ) / 2;
		const int ys[2] = { 0, GetTall() - m_nArrowHeight };
		for ( int i = 0; i < 2; ++i )
		{
			const bool bHover = mx >= x && mx < x + m_nArrowWidth && my >= ys[i] && my < ys[i] + m_nArrowHeight;
			const int nColor = bHover ? 255 : 160;
			surface()->DrawSetColor( nColor, nColor, nColor, 255 );
			surface()->DrawSetTexture( i == 0 ? m_nLeftArrowId : m_nRightArrowId );
			DrawTexturedRectParms_t parms;
			parms.x0 = x; parms.y0 = ys[i];
			parms.x1 = x + m_nArrowWidth; parms.y1 = ys[i] + m_nArrowHeight;
			parms.angle = 90.0f;
			surface()->DrawTexturedRectEx( &parms );
		}
	}
}

void GameModes::PaintBackground()
{
	if ( m_bVerticalLayout )
	{
		PaintVerticalCarousel();
		return;
	}
	if ( !m_GameModeInfos.Count() )
		return;

	L4D360HybridButton *pHybridButton = m_GameModeInfos[m_nActive].m_pHybridButton;
	bool bHasFocus = pHybridButton->HasFocus() || 
					( pHybridButton->GetCurrentState() == L4D360HybridButton::Focus ) ||
					( pHybridButton->GetCurrentState() == L4D360HybridButton::FocusDisabled );
	bool bIsOpen = ( pHybridButton->GetCurrentState() == L4D360HybridButton::Open );

	// update scroll
	// varies between [0..1] or [1..0]
	float t = 0;
	if ( m_startScrollTime )
	{
		float rate = ( m_nScrollMultipleCount >= 1 ) ? 8.0f : 5.0f;
		t = ( Plat_FloatTime() - m_startScrollTime ) * rate;
		if ( t >= 1.0f )
		{
			// finished, scroll is circular warp around
			t = 1.0f;
			m_startScrollTime = 0;

			int nNewActive = 0;
			if ( m_bLeftScroll )
			{
				nNewActive = ( m_nActive + 1 ) % m_GameModeInfos.Count();
			}
			else
			{
				nNewActive = ( m_nActive - 1 + m_GameModeInfos.Count() ) % m_GameModeInfos.Count();
			}
			SetActiveGameMode( nNewActive, bHasFocus );

			if ( --m_nScrollMultipleCount > 0 )
			{
				m_startScrollTime = Plat_FloatTime();
				t = 0;
			}
		}
	}

	int panelWidth, panelHeight;
	GetSize( panelWidth, panelHeight );

// need this to see panel bounds during debugging
//vgui::surface()->DrawSetColor( Color( 255, 0, 0, 255 ) );
//vgui::surface()->DrawFilledRect( 0, 0, panelWidth, panelHeight );

	// the main pic and all the subpics
	int nPicCount = 1 + m_nSubPics;
	if ( m_startScrollTime && m_bLeftScroll )
	{
		// scrolling means one extra sub pic must be drawn at the far right edge
		// either coming/going
		nPicCount++;
	}

	int nOffscreenSubPicX = m_nPicOffsetX - m_nSubPicOffsetX - m_nSubPicWidth;
	int nOffscreenSubPicY = m_nSubPicY;
	int nOffscreenSubPicW = m_nSubPicWidth;
	int nOffscreenSubPicH = m_nSubPicHeight;

	int nActivePicX = m_nPicOffsetX;
	int nActivePicY = 0;
	int nActivePicW = m_nPicWidth;
	int nActivePicH = m_nPicHeight;
	float nActiveAngle = -3;

	int x, y;
	int w, h;

	int iPrevActiveMode = ( m_nActive - 1 + m_GameModeInfos.Count() ) % m_GameModeInfos.Count(); 
	int iNextActiveMode = ( m_nActive + 1 ) % m_GameModeInfos.Count();

	// center the vertical smear
	y = nActivePicY + nActivePicH + m_nMenuTitleY + ( m_nMenuTitleActualTall - m_nMenuTitleTall )/2;
	vgui::surface()->DrawSetColor( m_smearColor );
	DrawSmearBackgroundFade( 
		m_nMenuTitleX - ( 0.30f * m_nMenuTitleX ), 
		y, 
		m_nSubPicX + m_nSubPics * ( m_nSubPicWidth + m_nSubPicGap ), 
		y + m_nMenuTitleTall ); 

	// cyclical carousel
	// the first pic to be drawn is the active main pic, followed by all the sub pics
	for ( int i = 0; i < nPicCount; i++ )
	{
		int iGameMode = ( m_nActive + i ) % m_GameModeInfos.Count();

		// in between scrolling, this image transition gets handled by specialized lerp drawing
		bool bSkipSubPicDraw = m_startScrollTime && ( m_bLeftScroll && ( iGameMode == iNextActiveMode ) );

		if ( !i )
		{
			// active pic
			x = nActivePicX;
			y = nActivePicY;
			w = nActivePicW;
			h = nActivePicH;
			
			if ( !m_startScrollTime )
			{
				Color picColor;
				picColor.SetColor( 255, 255, 255, 255 );
				vgui::surface()->DrawSetColor( picColor );
				vgui::surface()->DrawSetTexture( m_GameModeInfos[m_nActive].m_nImageId );

				DrawTexturedRectParms_t parms;
				parms.x0 = x;
				parms.y0 = y;
				parms.x1 = x+w;
				parms.y1 = y+h;
				parms.angle = nActiveAngle;
				vgui::surface()->DrawTexturedRectEx( &parms );

				if ( bHasFocus || bIsOpen )
				{
					picColor.SetColor( 255, 255, 255, 255 );
				}
				else
				{
					picColor.SetColor( 0, 0, 0, 255 );
				}
				vgui::surface()->DrawSetColor( picColor );
				vgui::surface()->DrawSetTexture( m_nBorderImageId );
				vgui::surface()->DrawTexturedRectEx( &parms );
			}
			else
			{
				// draw the lerping pics
				// lerp active pic to sub pic on left edge	
				int iMode = m_nActive;
				float tt = 1 - t;
				if ( !m_bLeftScroll )
				{
					tt = t;
					iMode = iPrevActiveMode;
				}

				x = (float)nOffscreenSubPicX + tt * ( (float)nActivePicX - nOffscreenSubPicX );
				y = (float)nOffscreenSubPicY + tt * ( (float)nActivePicY - nOffscreenSubPicY );
				w = (float)nOffscreenSubPicW + tt * ( (float)nActivePicW - nOffscreenSubPicW );
				h = (float)nOffscreenSubPicH + tt * ( (float)nActivePicH - nOffscreenSubPicH );
				float a = tt * 255.0f;
				float ang = tt * nActiveAngle;

				Color picColor;
				picColor.SetColor( 255, 255, 255, a );
				vgui::surface()->DrawSetColor( picColor );
				vgui::surface()->DrawSetTexture( m_GameModeInfos[iMode].m_nImageId );

				DrawTexturedRectParms_t parms;
				parms.x0 = x;
				parms.y0 = y;
				parms.x1 = x+w;
				parms.y1 = y+h;
				parms.angle = ang;
				vgui::surface()->DrawTexturedRectEx( &parms );

				vgui::surface()->DrawSetTexture( m_nBorderImageId );
				vgui::surface()->DrawTexturedRectEx( &parms );

				// lerp active pic to sub pic on right edge	
				iMode = iNextActiveMode;
				tt = t;
				if ( !m_bLeftScroll )
				{
					tt = 1 - t;
					iMode = m_nActive;
				}
		
				x = (float)m_nSubPicX + tt * ( (float)nActivePicX - m_nSubPicX );
				y = (float)m_nSubPicY + tt * ( (float)nActivePicY - m_nSubPicY );
				w = (float)m_nSubPicWidth + tt * ( (float)nActivePicW - m_nSubPicWidth );
				h = (float)m_nSubPicHeight + tt * ( (float)nActivePicH - m_nSubPicHeight );
				float c = 125.0f + tt * ( 255.0f - 125.0f );
				ang = tt * nActiveAngle;

				picColor.SetColor( c, c, c, 255 );
				vgui::surface()->DrawSetColor( picColor );
				vgui::surface()->DrawSetTexture( m_GameModeInfos[iMode].m_nImageId );

				parms.x0 = x;
				parms.y0 = y;
				parms.x1 = x+w;
				parms.y1 = y+h;
				parms.s0 = 0;
				parms.s1 = 1;
				parms.t0 = 0;
				parms.t1 = 1;
				parms.angle = ang;
				vgui::surface()->DrawTexturedRectEx( &parms );
			}
		}
		else if ( !bSkipSubPicDraw )
		{
			// sub pics
			x = m_nSubPicX + ( i - 1 ) * ( m_nSubPicWidth + m_nSubPicGap );
			y = m_nSubPicY;
			w = m_nSubPicWidth;
			h = m_nSubPicHeight;
			int alpha = 255;
			int focusColor = ( bHasFocus || bIsOpen ) ? 255 : 125;

			if ( m_startScrollTime )
			{
				int x1 = x;
				if ( m_bLeftScroll )
				{
					x1 -= m_nSubPicWidth + m_nSubPicGap;
				}
				else
				{
					x1 += m_nSubPicWidth + m_nSubPicGap;
				}

				x = (float)x + t * (float)( x1 - x );

				if ( i == nPicCount - 1 )
				{
					if ( m_bLeftScroll )
					{
						alpha = t * (float)alpha;
					}
					else
					{
						alpha = ( 1 - t ) * (float)alpha;
					}
				}
			}

			Color picColor;
			picColor.SetColor( focusColor, focusColor, focusColor, alpha );
			vgui::surface()->DrawSetColor( picColor );
			vgui::surface()->DrawSetTexture( m_GameModeInfos[iGameMode].m_nImageId );
			vgui::surface()->DrawTexturedSubRect( x, y, x+w, y+h, 0.0f, 0.0f, 1.0f, 1.0f );

			if ( !m_bHideLabels )
			{
				// sub pics have a label on top of an inscribed rect
				vgui::surface()->DrawSetColor( Color( 0, 0, 0, alpha ) );
				vgui::surface()->DrawFilledRect( x, y + m_nSubPicHeight - m_nNameFontHeight, x + w, y + m_nSubPicHeight );
				Color textColor( focusColor, focusColor, focusColor, alpha );
				int gap = vgui::surface()->GetCharacterWidth( m_hNameFont, ' ' );
				DrawColoredText( m_hNameFont, x + gap, y + m_nSubPicHeight - m_nNameFontHeight/2, textColor, m_GameModeInfos[iGameMode].m_NameText );
			}
		}
	}

	// draw arrows
	if ( m_nSubPics )
	{
		// pc always shows the arrows because mouse can move over them at any time
		// xbox hides the arrows when the control does not have focus
		if ( IsPC() || ( IsX360() && bHasFocus && !bIsOpen ) )
		{
			// xbox highlight when scroll active
			bool bLeftHighlight = IsX360() && m_startScrollTime && !m_bLeftScroll;
			bool bRightHightlight = IsX360() && m_startScrollTime && m_bLeftScroll;

			// pc highlights when mouse over
			if ( IsPC() && !m_startScrollTime )
			{
				int iPosX;
				int iPosY;
				input()->GetCursorPos( iPosX, iPosY );
				ScreenToLocal( iPosX, iPosY );

				if ( ( iPosX >= m_nLeftArrowX && iPosX <= m_nLeftArrowX + m_nArrowWidth ) &&
					( iPosY >= m_nLeftArrowY && iPosY <= m_nLeftArrowY + m_nArrowHeight ) )
				{
					bLeftHighlight = true;
				}
				else if ( ( iPosX >= m_nRightArrowX && iPosX <= m_nRightArrowX + m_nArrowWidth ) &&
					( iPosY >= m_nRightArrowY && iPosY <= m_nRightArrowY + m_nArrowHeight ) )
				{
					bRightHightlight = true;
				}
			}

			Color leftArrowColor;
			leftArrowColor.SetColor( 125, 125, 125, 255 );
			if ( bLeftHighlight )
			{
				leftArrowColor.SetColor( 255, 255, 255, 255 );
			}
			vgui::surface()->DrawSetColor( leftArrowColor );
			vgui::surface()->DrawSetTexture( m_nLeftArrowId );
			vgui::surface()->DrawTexturedRect( m_nLeftArrowX, m_nLeftArrowY, m_nLeftArrowX + m_nArrowWidth, m_nLeftArrowY + m_nArrowHeight );

			Color rightArrowColor;
			rightArrowColor.SetColor( 125, 125, 125, 255 );
			if ( bRightHightlight )
			{
				rightArrowColor.SetColor( 255, 255, 255, 255 );
			}
			vgui::surface()->DrawSetColor( rightArrowColor );
			vgui::surface()->DrawSetTexture( m_nRightArrowId );
			vgui::surface()->DrawTexturedRect( m_nRightArrowX, m_nRightArrowY, m_nRightArrowX + m_nArrowWidth, m_nRightArrowY + m_nArrowHeight );
		}
	}
}

//-----------------------------------------------------------------------------
// Centers vertically about y 
//-----------------------------------------------------------------------------
int GameModes::DrawColoredText( vgui::HFont hFont, int x, int y, Color color, const char *pAnsiText, float alphaScale )
{
	int len;
	wchar_t szconverted[1024];
	wchar_t *pUnicodeString;
	if ( pAnsiText && pAnsiText[0] == '#' )
	{
		pUnicodeString = g_pVGuiLocalize->Find( pAnsiText );
		if ( !pUnicodeString )
		{
			return x;
		}
		len = V_wcslen( pUnicodeString );
	}
	else
	{
		len = g_pVGuiLocalize->ConvertANSIToUnicode( pAnsiText, szconverted, sizeof( szconverted ) );
		if ( len <= 0 )
		{
			return x;
		}
		pUnicodeString = szconverted;
	}	

	int wide, tall;
	vgui::surface()->GetTextSize( hFont, pUnicodeString, wide, tall );

	int a = color.a();
	a = (float)a * alphaScale;
	a = clamp( a, 0, 255 );

	vgui::surface()->DrawSetTextFont( hFont );
	vgui::surface()->DrawSetTextPos( x, y - tall/2 );
	vgui::surface()->DrawSetTextColor( color.r(), color.g(), color.b(), a );
	vgui::surface()->DrawPrintText( pUnicodeString, len );

	return x + wide;
}

bool GameModes::ScrollLeft()
{
	if ( m_bVerticalLayout )
	{
		if ( IsScrollBusy() ) return false;
		ScrollVertical( -1 );
		return true;
	}
	if ( m_startScrollTime || !m_GameModeInfos.Count() )
	{
		// already scrolling
		return false;
	}

	// only scroll if we have something to scroll to
	if ( m_nSubPics )
	{
		m_startScrollTime = Plat_FloatTime();
		m_bLeftScroll = false;
		CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_CLICK );
	}

	return true;
}

bool GameModes::ScrollRight( int nCount )
{
	if ( m_bVerticalLayout )
	{
		if ( IsScrollBusy() ) return false;
		ScrollVertical( 1 );
		return true;
	}
	if ( m_startScrollTime || !m_GameModeInfos.Count() )
	{
		// already scrolling
		return false;
	}

	// only scroll if we have something to scroll to
	if ( m_nSubPics )
	{
		m_startScrollTime = Plat_FloatTime();
		m_bLeftScroll = true;
		CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_CLICK );
		// a normal single scroll accounts for 1 slot, this is for sliding in > 1
		m_nScrollMultipleCount = nCount > 1 ? nCount : 0;
	}

	return true;
}

int GameModes::NameIdToModeInfo( const char *pNameId )
{
	for ( int i = 0; i < m_GameModeInfos.Count(); i++ )
	{
		if ( !V_stricmp( m_GameModeInfos[i].m_NameId.String(), pNameId ) )
		{
			// found
			return i;
		}
	}

	// not found
	return -1;
}

void GameModes::SetEnabled( const char *pNameId, bool bEnabled )
{
	int iIndex = NameIdToModeInfo( pNameId );
	if ( iIndex == -1 )
		return;

	m_GameModeInfos[iIndex].m_bEnabled = bEnabled;
	if ( m_bVerticalLayout )
		m_GameModeInfos[iIndex].m_pHybridButton->SetEnabled( bEnabled );
}

bool GameModes::SetActive( const char *pNameId, bool bForce )
{
	int nIndex = NameIdToModeInfo( pNameId );
	if ( nIndex == -1 )
	{
		// unknown
		return false;
	}

	m_startScrollTime = 0;
	m_flVerticalScrollStart = 0.0f;
	SetActiveGameMode( nIndex, true );
	return true;
}

int	GameModes::GetNumGameInfos()
{
	return m_GameModeInfos.Count();
}

GameModeInfo_t const * GameModes::GetGameInfo( int nIndex )
{
	if ( !m_GameModeInfos.IsValidIndex( nIndex ) )
		return NULL;

	return &(m_GameModeInfos[nIndex]);
}

L4D360UI::L4D360HybridButton *GameModes::GetHybridButton( int nIndex )
{
	if ( !m_GameModeInfos.IsValidIndex( nIndex ) )
		return NULL;

	return m_GameModeInfos[nIndex].m_pHybridButton;
}

void GameModes::NavigateFrom()
{
	for ( int i = 0; i < m_GameModeInfos.Count(); i++ )
	{
		m_GameModeInfos[i].m_pHybridButton->NavigateFrom();
	}

	BaseClass::NavigateFrom();
}

void GameModes::NavigateTo()
{
	BaseClass::NavigateTo();

	SetActiveGameMode( m_nActive, true );
}

#define TOP_BORDER_HEIGHT		21
#define BOTTOM_BORDER_HEIGHT	21
int GameModes::DrawSmearBackgroundFade( int x0, int y0, int x1, int y1 )
{
	int wide = x1 - x0;
	int tall = y1 - y0;

	int topTall = scheme()->GetProportionalScaledValue( TOP_BORDER_HEIGHT );
	int bottomTall = scheme()->GetProportionalScaledValue( BOTTOM_BORDER_HEIGHT );

	float f1 = 0.05f;
	float f2 = 0.20f;

	topTall  = 1.00f * topTall;
	bottomTall = 1.00f * bottomTall;

	int middleTall = tall - ( topTall + bottomTall );
	if ( middleTall < 0 )
	{
		middleTall = 0;
	}

	surface()->DrawSetColor( m_smearColor );

	// top
	surface()->DrawSetTexture( m_nTopBorderImageId );

	DrawTexturedRectParms_t parms;
	parms.x0 = x0;
	parms.y0 = y0;
	parms.x1 = x0 + f1 * wide;
	parms.y1 = y0 + topTall;
	parms.s0 = 0;
	parms.s1 = f1;
	parms.alpha_ul = parms.alpha_ll = 0.0f;
	parms.alpha_ur = parms.alpha_lr = 255.0f;
	vgui::surface()->DrawTexturedRectEx( &parms );

	parms.x0 = x0 + f1 * wide;
	parms.x1 = x0 + f2 * wide;
	parms.s0 = f1;
	parms.s1 = f2;
	parms.alpha_ul = parms.alpha_ll = 255.0f;
	parms.alpha_ur = parms.alpha_lr = 255.0f;
	vgui::surface()->DrawTexturedRectEx( &parms );

	parms.x0 = x0 + f2 * wide;
	parms.x1 = x0 + wide;
	parms.s0 = f2;
	parms.s1 = 1.0f;
	parms.alpha_ul = parms.alpha_ll = 255.0f;
	parms.alpha_ur = parms.alpha_lr = 0;
	vgui::surface()->DrawTexturedRectEx( &parms );
	y0 += topTall;

	if ( middleTall )
	{
		// middle
		surface()->DrawFilledRectFade( x0, y0, x0 + f1*wide, y0 + middleTall, 0, 255, true );
		surface()->DrawFilledRectFade( x0 + f1*wide, y0, x0 + f2*wide, y0 + middleTall, 255, 255, true );
		surface()->DrawFilledRectFade( x0 + f2*wide, y0, x0 + wide, y0 + middleTall, 255, 0, true );
		y0 += middleTall;
	}

	// bottom
	surface()->DrawSetTexture( m_nBottomBorderImageId );

	parms.x0 = x0;
	parms.y0 = y0;
	parms.x1 = x0 + f1 * wide;
	parms.y1 = y0 + bottomTall;
	parms.s0 = 0;
	parms.s1 = f1;
	parms.alpha_ul = parms.alpha_ll = 0;
	parms.alpha_ur = parms.alpha_lr = 255.0f;
	vgui::surface()->DrawTexturedRectEx( &parms );

	parms.x0 = x0 + f1 * wide;
	parms.x1 = x0 + f2 * wide;
	parms.s0 = f1;
	parms.s1 = f2;
	parms.alpha_ul = parms.alpha_ll = 255.0f;
	parms.alpha_ur = parms.alpha_lr = 255.0f;
	vgui::surface()->DrawTexturedRectEx( &parms );

	parms.x0 = x0 + f2 * wide;
	parms.x1 = x0 + wide;
	parms.s0 = f2;
	parms.s1 = 1.0f;
	parms.alpha_ul = parms.alpha_ll = 255.0f;
	parms.alpha_ur = parms.alpha_lr = 0;
	y0 += bottomTall;
	vgui::surface()->DrawTexturedRectEx( &parms );

	return topTall + middleTall + bottomTall;
}

void GameModes::OnCommand( const char *command )
{
	// we got in the way of the hybrid/flyouts, these are meant for our parent
	GetParent()->OnCommand( command );
}

bool GameModes::IsScrollBusy()
{
	return ( m_startScrollTime != 0 ) || ( m_bVerticalLayout && m_flVerticalScrollStart > 0.0f );
}

void GameModes::OnMousePressed( vgui::MouseCode code )
{
	if ( !m_bVerticalLayout )
		BaseClass::OnMousePressed( code );

	if ( code != MOUSE_LEFT )
		return;		

	if ( IsScrollBusy() )
		return;

	int iPosX;
	int iPosY;
	input()->GetCursorPos( iPosX, iPosY );
	ScreenToLocal( iPosX, iPosY );

	if ( m_bVerticalLayout )
	{
		if ( !m_GameModeInfos.Count() )
			return;
		const int ax = m_nVerticalPicX + ( m_nPicWidth - m_nArrowWidth ) / 2;
		if ( VerticalArrowBand() > 0 && iPosX >= ax && iPosX < ax + m_nArrowWidth )
		{
			if ( iPosY >= 0 && iPosY < m_nArrowHeight )
			{
				ScrollVertical( -1 );
				return;
			}
			if ( iPosY >= GetTall() - m_nArrowHeight && iPosY < GetTall() )
			{
				ScrollVertical( 1 );
				return;
			}
		}
		for ( int slot = VerticalFirstSlot(); slot <= VerticalLastSlot(); ++slot )
		{
			int x, y, w, h;
			GetVerticalCardRect( slot, x, y, w, h );
			if ( iPosX < x || iPosX >= x + w || iPosY < y || iPosY >= y + h )
				continue;
			if ( slot != 0 )
				ScrollVertical( slot );
			else
			{
				L4D360HybridButton *pButton = GetHybridButton( m_nActive );
				if ( pButton && pButton->IsEnabled() && pButton->GetCurrentState() != L4D360HybridButton::Open )
					pButton->DoClick();
			}
			break;
		}
		return;
	}

	if ( m_nSubPics )
	{
		bool bRightScroll = false;
		bool bLeftScroll = false;
		int nSubPic = 0;

		if ( ( iPosX >= m_nPicOffsetX && iPosX <= m_nPicOffsetX + m_nPicWidth ) &&
			( iPosY >= 0 && iPosY <= m_nPicHeight ) )
		{
			L4D360HybridButton *pHybridButton = GetHybridButton( m_nActive );
			if ( pHybridButton && pHybridButton->GetCurrentState() != L4D360HybridButton::Open )
			{
				// open it
				if ( pHybridButton->IsEnabled() )
				{
					pHybridButton->DoClick();
				}
			}
		}
		else if ( ( iPosX >= m_nLeftArrowX && iPosX <= m_nLeftArrowX + m_nArrowWidth ) &&
			( iPosY >= m_nLeftArrowY && iPosY <= m_nLeftArrowY + m_nArrowHeight ) )
		{
			bLeftScroll = true;
		}
		else if ( ( iPosX >= m_nRightArrowX && iPosX <= m_nRightArrowX + m_nArrowWidth ) &&
			( iPosY >= m_nRightArrowY && iPosY <= m_nRightArrowY + m_nArrowHeight ) )
		{
			bRightScroll = true;
		}
		else
		{
			// determine if sub pic selected
			if ( iPosY >= m_nSubPicY && iPosY <= m_nSubPicY + m_nSubPicHeight )
			{
				int x = m_nSubPicX;
				for ( int i = 1; i <= m_nSubPics; i++ )
				{
					if ( iPosX >= x && iPosX <= x + m_nSubPicWidth )
					{
						nSubPic = i;
						break;
					}
					x += m_nSubPicWidth + m_nSubPicGap;
				}
			}
		}

		if ( bLeftScroll || bRightScroll || nSubPic )
		{
			// close any active flyout
			if ( FlyoutMenu::GetActiveMenu() )
			{
				FlyoutMenu::CloseActiveMenu( this );
			}

			if ( bLeftScroll )
			{
				ScrollLeft();
			}
			else if ( bRightScroll )
			{
				ScrollRight();
			}
			else if ( nSubPic )
			{
				ScrollRight( nSubPic );
			}
		}
	}
}
