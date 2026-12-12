//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "uigamedata.h"

#include "vgui_controls/label.h"
#include "vgui_controls/TextImage.h"
#include "vgui/isurface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

int GenericConfirmation::sm_currentUsageId = 0;

GenericConfirmation::Data_t::Data_t() : 
	pWindowTitle( NULL ),
	pWindowTitleW( NULL ),
	pMessageText( NULL ),
	pMessageTextW( NULL ),
	bOkButtonEnabled( false ),
	pfnOkCallback( NULL ),
	pOkButtonText( NULL ),
	bCancelButtonEnabled( false ),
	pfnCancelCallback( NULL ),
	bCheckBoxEnabled( false ),
	pCheckBoxLabelText( NULL ),
	pCheckBoxCvarName( NULL )
{
}

//=============================================================================
GenericConfirmation::GenericConfirmation( Panel *parent, const char *panelName ):
	BaseClass( parent, panelName, true, true, false ),
	m_pCheckBox( 0 ),
	m_pLblMessage( 0 ),
	m_pLblCheckBox( 0 ),
	m_data(),
	m_usageId( 0 ),
	m_bNeedsMoveToFront( false ),
	m_hTitleFont( 0 ),
	m_hMessageFont( 0 )
{
	SetProportional( true );

	m_bShouldBeModalInputFocus = true; // Generic confirmation windows are modal
	// L4D2 2013 gameui: use one persistent label for the resource and localized message.
	m_pLblMessage = new vgui::Label( this, "LblMessage", "" );

	m_pLblOkButton = new vgui::Label( this, "LblOkButton", "#GameUI_Icons_A_3DBUTTON" );
	m_pLblOkText = new vgui::Label( this, "LblOkText", "#L4D360UI_Ok" );
	m_pLblCancelButton = new vgui::Label( this, "LblCancelButton", "#GameUI_Icons_B_3DBUTTON" );
	m_pLblCancelText = new vgui::Label( this, "LblCancelText", "#L4D360UI_Cancel" );
	m_pPnlLowerGarnish = new vgui::Panel( this, "PnlLowerGarnish" );

	SetTitle( "", false );
	SetDeleteSelfOnClose( true );
	SetLowerGarnishEnabled( false );
	SetMoveable( false );
}

//=============================================================================
GenericConfirmation::~GenericConfirmation()
{
	delete m_pLblMessage;
	delete m_pLblOkButton;
	delete m_pLblOkText;
	delete m_pLblCancelButton;
	delete m_pLblCancelText;
	delete m_pPnlLowerGarnish;
}

//=============================================================================
void GenericConfirmation::OnCommand(const char *command)
{
	if ( !command )
		return;

	if ( Q_stricmp( command, "OK" ) == 0 )
	{
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_A, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}
	else if ( Q_stricmp( command, "cancel" ) == 0 )
	{
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}
	else
	{
		/*
		 * Preserve the normal VGUI command chain for resource commands other
		 * than the two confirmation buttons; the 2013 panel silently dropped them.
		 */
		//L4D2 2013 gameui
		BaseClass::OnCommand( command );
	}
}

//=============================================================================
void GenericConfirmation::OnKeyCodePressed( KeyCode keycode )
{
	int userId = GetJoystickForCode( keycode );
	vgui::KeyCode code = GetBaseButtonCode( keycode );
	L4D360UI::CL4DBasePanel::GetSingleton().SetLastActiveUserId( userId );

	switch ( code )
	{
	case KEY_XBUTTON_A:
		if ( m_OkButtonEnabled )
		{
			/*
			 * Capture the callback before NavigateBack/Close can retire this panel.
			 */
			//L4D2 2013 gameui
			Callback_t pfnOkCallback = m_data.pfnOkCallback;

			if ( m_pCheckBox )
			{
				m_pCheckBox->ApplyChanges();
			}

			CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_ACCEPT );
			if ( !NavigateBack() )
			{
				Close();
			}

			if ( pfnOkCallback != 0 )
			{
				pfnOkCallback();
			}
		}
		break;

	case KEY_XBUTTON_B:
		if ( m_CancelButtonEnabled )
		{
			//L4D2 2013 gameui
			Callback_t pfnCancelCallback = m_data.pfnCancelCallback;

			if ( m_pCheckBox )
			{
				m_pCheckBox->ApplyChanges();
			}

			CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_BACK );
			if ( !NavigateBack() )
			{
				Close();
			}

			if ( pfnCancelCallback != 0 )
			{
				pfnCancelCallback();
			}
		}
		break;
	default:
		BaseClass::OnKeyCodePressed(keycode);
		break;
	}
}

#ifndef _X360
void GenericConfirmation::OnKeyCodeTyped( vgui::KeyCode code )
{
	// For PC, this maps space bar and enter to OK and esc to cancel
	switch ( code )
	{
	case KEY_SPACE:
	case KEY_ENTER:
		return OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_A, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );

	case KEY_ESCAPE:
		return OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}

	BaseClass::OnKeyTyped( code );
}
#endif

void GenericConfirmation::OnOpen( )
{
	BaseClass::OnOpen();

	m_bNeedsMoveToFront = true;
}

void ExpandButtonWidthIfNecessary( vgui::Button *pButton )
{
	const int originalTall = pButton->GetTall();
	pButton->SetWrap( false );
	pButton->SetCenterWrap( false );
	int textWide, textTall;
	pButton->GetContentSize( textWide, textTall );
	const int minWidth = scheme()->GetProportionalScaledValueEx( pButton->GetScheme(), 45 );
	const int pad = scheme()->GetProportionalScaledValueEx( pButton->GetScheme(), 8 );
	pButton->SetSize( MAX( minWidth, textWide + 2 * pad ), MAX( originalTall, textTall ) );
}

//=============================================================================
void GenericConfirmation::LoadLayout()
{
	BaseClass::LoadLayout();

	// L4D2 2013 gameui: the fullscreen .res uses pinCorner=0. Newer
	// EditablePanel::PerformLayout reapplies these offsets even without resizing.
	// Only the controls positioned by this modal should opt out.
	const char *const managedControls[] = { "LblTitle", "LblMessage", "BtnOK", "BtnCancel", "CheckButton", "LblCheckButton", "LblOkButton", "LblOkText", "LblCancelButton", "LblCancelText" };
	for ( int i = 0; i < ARRAYSIZE( managedControls ); ++i )
	{
		if ( Panel *pControl = FindChildByName( managedControls[i] ) )
			pControl->SetPinCorner( Panel::PIN_NO, 0, 0 );
	}

	/* //L4D2 2013 gameui
	 * SetUsageData creates LblMessage after the cached frame scheme pass.
	 * Reapply the cached fonts before measuring the dynamic text image.
	 */
	if ( m_LblTitle && m_hTitleFont )
	{
		m_LblTitle->SetFont( m_hTitleFont );
	}
	if ( m_pLblMessage && m_hMessageFont )
	{
		m_pLblMessage->SetFont( m_hMessageFont );
	}
	if ( m_pLblCheckBox && m_hMessageFont )
	{
		m_pLblCheckBox->SetFont( m_hMessageFont );
	}

	int screenWidth, screenHeight;
	CL4DBasePanel::GetSingleton().GetSize( screenWidth, screenHeight );

	int dialogWidth = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 100 );
	int dialogHeight = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 66 );

	// need a border gap to inset all controls
	int borderGap = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 8 );
	int maxDialogWidth = screenWidth - 2 * borderGap;
	int maxDialogHeight = screenHeight - 2 * borderGap;
	if ( maxDialogWidth < 1 ) maxDialogWidth = 1;
	if ( maxDialogHeight < 1 ) maxDialogHeight = 1;
	int shimX = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), IsPC() ? 80 : 20 );
	int maxMessageWidth = maxDialogWidth - shimX;
	if ( maxMessageWidth < 1 ) maxMessageWidth = 1;
	int msgWide = 0;
	int msgTall = 0;

	int checkBoxGap = 0;

	// first solve the size of the parent window
	int titleWide = 0;
	int titleTall = 0;
	vgui::Label *pLblTitle = dynamic_cast< vgui::Label* >( FindChildByName( "LblTitle" ) );
	if ( pLblTitle )
	{
		// account for size of the title and a gap
		pLblTitle->GetContentSize( titleWide, titleTall );
		int shim = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), IsPC() ? 90 : 15 );
		if ( dialogWidth < titleWide + shim )
		{
			dialogWidth = titleWide + shim;
		}
	}

	if ( m_pLblMessage )
	{
		// L4D2 2013 gameui: measure before wrapping at the final width.
		m_pLblMessage->SetPinCorner( Panel::PIN_NO, 0, 0 );
		m_pLblMessage->SetWrap( false );
		m_pLblMessage->SetCenterWrap( false );
		m_pLblMessage->SetTextInset( 0, 0 );
		m_pLblMessage->SetContentAlignment( Label::a_northwest );
		int ignoredWide, ignoredTall;
		m_pLblMessage->GetContentSize( ignoredWide, ignoredTall );
		// LblMessage's resource height is a wrapping allowance, not text height.
		m_pLblMessage->GetTextImage()->GetContentSize( msgWide, msgTall );

		if ( msgWide > maxMessageWidth )
		{
			m_pLblMessage->SetWrap( true );
			m_pLblMessage->SetWide( maxMessageWidth );
			m_pLblMessage->SetTextInset( 0, 0 );
			// Set the TextImage draw width now; panel layout is deferred.
			// The dynamic label has no resource-assigned height; give TextImage the viewport before measuring wrapped lines.
			m_pLblMessage->GetTextImage()->SetSize( maxMessageWidth, maxDialogHeight );
			m_pLblMessage->GetTextImage()->SetDrawWidth( maxMessageWidth );
			m_pLblMessage->GetTextImage()->RecalculateNewLinePositions();
			m_pLblMessage->GetTextImage()->GetContentSize( msgWide, msgTall );
			msgWide = maxMessageWidth;
		}
		if ( dialogWidth < msgWide + shimX )
		{
			dialogWidth = msgWide + shimX;
		}
		if ( m_pCheckBox )
		{
			int boxWide, boxTall;
			m_pCheckBox->GetContentSize( boxWide, boxTall );
			checkBoxGap = boxTall * 2;
		}
	}


	// In the Xbox, OK/Cancel xbox buttons use the same font and are the same size, use the OK button
	int buttonWide = 0;
	int buttonTall = 0;
	if ( IsX360() )
	{
		m_pLblOkButton->GetContentSize( buttonWide, buttonTall );
	}
	// On the PC, the buttons will be the same size, use the OK button
	vgui::Button *pOkButton = NULL;
	vgui::Button *pCancelButton = NULL;
	if ( IsPC() )
	{
		pOkButton = dynamic_cast< vgui::Button* >( FindChildByName( "BtnOK" ) );
		pCancelButton = dynamic_cast< vgui::Button* >( FindChildByName( "BtnCancel" ) );
		if ( pOkButton )
		{
			pOkButton->SetText( m_data.pOkButtonText ? m_data.pOkButtonText : "#L4D360UI_Ok" );
			pOkButton->GetSize( buttonWide, buttonTall );
		}
		else if ( pCancelButton )
		{
			pCancelButton->GetSize( buttonWide, buttonTall );
		}
	}

	if ( IsPC() )
	{
		buttonTall = 0;
		int buttonRowWide = 0;
		if ( pOkButton && m_data.bOkButtonEnabled )
		{
			ExpandButtonWidthIfNecessary( pOkButton );
			buttonTall = MAX( buttonTall, pOkButton->GetTall() );
			buttonRowWide += pOkButton->GetWide();
		}
		if ( pCancelButton && m_data.bCancelButtonEnabled )
		{
			ExpandButtonWidthIfNecessary( pCancelButton );
			buttonTall = MAX( buttonTall, pCancelButton->GetTall() );
			buttonRowWide += pCancelButton->GetWide();
		}
		if ( m_data.bOkButtonEnabled && m_data.bCancelButtonEnabled )
			buttonRowWide += borderGap;
		dialogWidth = MAX( dialogWidth, buttonRowWide + 2 * borderGap );
	}

	//L4D2 2013 gameui: cap the dialog and its message to the visible viewport.
	int buttonArea = ( m_data.bOkButtonEnabled || m_data.bCancelButtonEnabled ) ? ( buttonTall + borderGap ) : 0;
	int headerArea = titleTall + 2 * borderGap;
	int maxMessageTall = maxDialogHeight - headerArea - 2 * borderGap - checkBoxGap - buttonArea;
	if ( maxMessageTall < 1 ) maxMessageTall = 1;
	if ( m_pLblMessage && msgTall > maxMessageTall ) msgTall = maxMessageTall;
	dialogHeight = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 66 );
	if ( dialogHeight < headerArea + msgTall + 2 * borderGap ) dialogHeight = headerArea + msgTall + 2 * borderGap;
	dialogHeight += checkBoxGap + buttonArea;
	if ( dialogHeight > maxDialogHeight ) dialogHeight = maxDialogHeight;

	// don't get smaller than a minimum width
	int minWidth = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 235 );
	if ( minWidth > maxDialogWidth ) minWidth = maxDialogWidth;
	if ( dialogWidth < minWidth ) dialogWidth = minWidth;
	if ( dialogWidth > maxDialogWidth ) dialogWidth = maxDialogWidth;

	// now have final dialog dimensions, center the dialog
	SetPos( ( screenWidth - dialogWidth ) / 2, ( screenHeight - dialogHeight ) / 2 );
	SetSize( dialogWidth, dialogHeight );

	if ( pLblTitle )
	{
		// horizontally center and vertically inset the title
		pLblTitle->SetPos( ( dialogWidth - titleWide ) / 2, borderGap );
		pLblTitle->SetSize( titleWide, titleTall );
	}

	if ( m_pLblMessage )
	{
		// L4D2 2013 gameui: keep the measured wrap width and reserve the footer.
		msgWide = MAX( 1, MIN( msgWide, dialogWidth - 2 * borderGap ) );
		int bodyTall = MAX( 1, dialogHeight - headerArea - checkBoxGap - buttonArea - borderGap );
		int messageY = headerArea + MAX( 0, ( bodyTall - msgTall ) / 2 );
		m_pLblMessage->SetBounds( ( dialogWidth - msgWide ) / 2, messageY, msgWide, MAX( 1, msgTall ) );
		m_pLblMessage->GetTextImage()->SetSize( msgWide, MAX( 1, msgTall ) );
		m_pLblMessage->GetTextImage()->SetDrawWidth( msgWide );
		m_pLblMessage->InvalidateLayout( true );

		if ( m_pCheckBox )
		{
			int boxWide, boxTall;
			m_pCheckBox->GetContentSize( boxWide, boxTall );
			m_pCheckBox->SetVisible( true );

			int boxX = ( dialogWidth - boxWide ) / 2;
			int boxY = dialogHeight - buttonArea - borderGap - checkBoxGap + MAX( 0, ( checkBoxGap - boxTall ) / 2 );

			if ( m_pLblCheckBox )
			{
				int lblCheckBoxWide, lblCheckBoxTall;
				m_pLblCheckBox->GetContentSize( lblCheckBoxWide, lblCheckBoxTall );
				boxX = ( dialogWidth - ( boxWide + lblCheckBoxWide ) ) / 2;

				m_pLblCheckBox->SetVisible( true );
				m_pLblCheckBox->SetPos( boxX + boxWide, boxY );
				m_pLblCheckBox->SetSize( lblCheckBoxWide, lblCheckBoxTall );
			}
			
			m_pCheckBox->SetPos( boxX, boxY );
		}

	}

	if ( IsX360() )
	{
		// the OK/Cancel button icons and text are for 360 only
		// they just refer to the A/B buttons on controller
		m_pLblCancelButton->SetVisible( m_data.bCancelButtonEnabled );
		m_pLblCancelText->SetVisible( m_data.bCancelButtonEnabled );
		m_pLblOkButton->SetVisible( m_data.bOkButtonEnabled );
		m_pLblOkText->SetVisible( m_data.bOkButtonEnabled );
	
		if ( m_data.bCancelButtonEnabled || m_data.bOkButtonEnabled )
		{
			// The xbox has to assemble a graphic icon and text to the right of it.
			// Calculate the positions for proper centering. The scripts can't do this.
			// The buttons are the same size, but the text size varies, thus the calculations.
			// Before I got to it, it was hardcoded, and it looked noob (crap) aligned in every case except for 1.
			// The buttons are aligned to the left and right bottom edges
			int buttonY = dialogHeight - borderGap - buttonTall;
			int textY = buttonY + buttonTall/2;

			// when only one button is enabled, center that button
			vgui::Label *pLblButton = NULL;
			vgui::Label *pLblText = NULL;
			bool bSingleButton = false;
			if (  m_data.bCancelButtonEnabled && !m_data.bOkButtonEnabled )
			{
				// cancel is centered
				bSingleButton = true;
				pLblButton = m_pLblCancelButton;
				pLblText = m_pLblCancelText;
			}
			else if ( !m_data.bCancelButtonEnabled && m_data.bOkButtonEnabled )
			{
				// OK is centered
				bSingleButton = true;
				pLblButton = m_pLblOkButton;
				pLblText = m_pLblOkText;
			}
			
			if ( bSingleButton )
			{
				// center the button and its text
				// only the cancel button should be visible, center CANCEL
				int textWide, textTall;
				pLblText->GetContentSize( textWide, textTall );
				int totalWidth = 5*buttonWide/4 + textWide;
				int buttonX = ( dialogWidth - totalWidth ) / 2;
				pLblButton->SetPos( buttonX, buttonY );
				pLblButton->SetSize( buttonWide, buttonTall );
				int textX = buttonX + 5*buttonWide/4;
				// back up half the text height
				textY -= textTall/2;
				pLblText->SetPos( textX, textY );
			}
			else
			{
				// Both buttons enabled
				// Align the CANCEL button to the bottom left edge
				int buttonX = buttonWide;
				m_pLblCancelButton->SetPos( buttonX, buttonY );
				m_pLblCancelButton->SetSize( buttonWide, buttonTall );

				// advance past the button and a gap
				int textX = buttonX + 5*buttonWide/4;
				int textWide, textTall;
				m_pLblCancelText->GetContentSize( textWide, textTall );
				// back up half the text height
				textY -= textTall/2;
				m_pLblCancelText->SetPos( textX, textY );

				// Align the OK text to the bottom right edge
				m_pLblOkText->GetContentSize( textWide, textTall );
				textX = dialogWidth - buttonWide - textWide;
				// back up by the text width
				m_pLblOkText->SetPos( textX, textY );
				// back up by the button width and a gap
				m_pLblOkButton->SetPos( textX - 5*buttonWide/4, buttonY );
				m_pLblOkButton->SetSize( buttonWide, buttonTall );
			}
		}
	}
	else
	{
		m_pLblCancelButton->SetVisible( false );
		m_pLblCancelText->SetVisible( false );
		m_pLblOkButton->SetVisible( false );
		m_pLblOkText->SetVisible( false );
	}

	if ( IsPC() )
	{
		const bool showOK = pOkButton && m_data.bOkButtonEnabled;
		const bool showCancel = pCancelButton && m_data.bCancelButtonEnabled;
		if ( pOkButton )
			pOkButton->SetVisible( showOK );
		if ( pCancelButton )
			pCancelButton->SetVisible( showCancel );

		int buttonsWide = ( showOK ? pOkButton->GetWide() : 0 ) +
			( showCancel ? pCancelButton->GetWide() : 0 ) +
			( showOK && showCancel ? borderGap : 0 );
		int x = MAX( borderGap, ( dialogWidth - buttonsWide ) / 2 );
		if ( showOK )
		{
			pOkButton->SetPos( x, dialogHeight - borderGap - pOkButton->GetTall() );
			x += pOkButton->GetWide() + borderGap;
		}
		if ( showCancel )
			pCancelButton->SetPos( x, dialogHeight - borderGap - pCancelButton->GetTall() );

		// The retail arrows are authored for a fullscreen frame; keep the
		// original hybrid buttons and their focus rendering in the compact modal.
		if ( Panel *pArrow = FindChildByName( "IconForwardArrow" ) )
			pArrow->SetVisible( false );
		if ( Panel *pArrow = FindChildByName( "IconBackArrow" ) )
			pArrow->SetVisible( false );
	}
}

//=============================================================================
void GenericConfirmation::PaintBackground()
{
	BaseClass::DrawGenericBackground();

	if ( m_bNeedsMoveToFront )
	{
		vgui::ipanel()->MoveToFront( GetVPanel() );
		m_bNeedsMoveToFront = false;
	}
}

//=============================================================================
// returns the usageId, which gets incremented each time this function is called
int GenericConfirmation::SetUsageData( const Data_t & data )
{
	m_data = data;

	if ( data.pWindowTitleW )
		SetTitle( data.pWindowTitleW, false );
	else
		SetTitle( data.pWindowTitle, false );

	if ( data.pMessageTextW )
		m_pLblMessage->SetText( data.pMessageTextW );
	else
		m_pLblMessage->SetText( data.pMessageText ? data.pMessageText : "" );
	if ( m_hMessageFont )
	{
		m_pLblMessage->SetFont( m_hMessageFont );
	}

	// tell our base version so input is disabled
	m_OkButtonEnabled = data.bOkButtonEnabled;
	m_CancelButtonEnabled = data.bCancelButtonEnabled;

	/*
	 * WT_GENERICCONFIRMATION is cached. Clear the previous checkbox and label
	 * before applying new Data_t so old cvars cannot leak into another dialog.
	 */
	//L4D2 2013 gameui
	if ( m_pCheckBox )
	{
		m_pCheckBox->SetVisible( false );
		m_pCheckBox->DeletePanel();
		m_pCheckBox = NULL;
	}
	if ( m_pLblCheckBox )
	{
		m_pLblCheckBox->SetVisible( false );
		m_pLblCheckBox->DeletePanel();
		m_pLblCheckBox = NULL;
	}

	if ( data.bCheckBoxEnabled && data.pCheckBoxCvarName )
	{
		m_pCheckBox = new CvarToggleCheckButton<CGameUIConVarRef>( 
			this, 
			"CheckButton", 
			"",
			data.pCheckBoxCvarName,
			true );

		m_pLblCheckBox = new Label( this, "LblCheckButton", data.pCheckBoxLabelText );
		if ( m_hMessageFont )
		{
			m_pLblCheckBox->SetFont( m_hMessageFont );
		}
	}

	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] GenericConfirmation::SetWindowTitle : %s\n", data.pWindowTitle!=NULL ? data.pWindowTitle : ( data.pWindowTitleW ? "<<WCHARSTR>>" : "<NULL>" ) );
		Msg( "[L4DUI] GenericConfirmation::SetMessageText : %s\n", data.pMessageText!=NULL ? data.pMessageText : ( data.pMessageTextW ? "<<WCHARSTR>>" : "<NULL>" ) );
	}

	// the window may need to be resized.
	LoadLayout();

	return m_usageId = ++sm_currentUsageId;
}


//=============================================================================
void GenericConfirmation::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( true );

	//
	// Override title and msg font
	//
	m_pLblOkButton->SetFont( pScheme->GetFont( "GameUIButtonsMini", true ) );
	m_pLblCancelButton->SetFont( pScheme->GetFont( "GameUIButtonsMini", true ) );

	m_hTitleFont = pScheme->GetFont( "MainBold", true );
	m_hMessageFont = pScheme->GetFont( "Default", true );

	if ( m_LblTitle )
	{
		m_LblTitle->SetFont( m_hTitleFont );
	}

	if ( m_pLblMessage )
	{
		m_pLblMessage->SetFont( m_hMessageFont );
	}

	if ( m_pLblCheckBox )
	{
		m_pLblCheckBox->SetFont( m_hMessageFont );
	}

	// Reflow after the dynamic labels have their final scheme fonts.
	LoadLayout();
}
