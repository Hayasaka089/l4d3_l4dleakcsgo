// OverrideUI_RootPanel.cpp
#include "cbase.h"
#include "OverrideUI_RootPanel.h"
#include "IOverrideInterface.h"
#include "ienginevgui.h"
#include "vgui/ISurface.h"
#include "GameUI_Interface.h"

#include "vgui/IVGui.h"
#include "vgui/IInput.h"
#include "vgui/IPanel.h"
#include "mod/basemodpanel.h"
#include "tier1/interface.h"

// Receive loading notifications from the already loaded GameUI DLL. VGUI keeps
// ticking during synchronous loads, whereas ClientModeShared::Update does not.
class CClientLoadingSink : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CClientLoadingSink, vgui::EditablePanel );

  public:
	CClientLoadingSink( vgui::Panel *parent ) : BaseClass( parent, "ClientLoadingSink" )
	{
		SetBounds( 0, 0, 1, 1 );
		SetPaintEnabled( false );
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
		SetMouseInputEnabled( false );
		SetKeyBoardInputEnabled( false );
		vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );
	}
	~CClientLoadingSink()
	{
		vgui::ivgui()->RemoveTickSignal( GetVPanel() );
	}

  protected:
	MESSAGE_FUNC( OnLoadingActivate, "activate" )
	{
		if ( BaseModUI::CBaseModPanel::GetSingletonPtr() )
			GameUI().BeginClientLevelLoading( engine->GetLevelName() );
	}

	void OnTick() override
	{
		if ( !BaseModUI::CBaseModPanel::GetSingletonPtr() )
			return;

		// Use the public cross-module panel protocol; never cast a GameUI DLL
		// panel to a client-side C++ control. Keep its loading lifecycle intact.
		for ( int i = 0; i < vgui::surface()->GetPopupCount(); ++i )
		{
			vgui::VPANEL popup = vgui::surface()->GetPopup( i );
			if ( !popup || Q_stricmp( vgui::ipanel()->GetName( popup ), "LoadingDialog" ) ||
			     !vgui::ipanel()->IsVisible( popup ) )
				continue;

			vgui::VPANEL progress = 0, info = 0;
			for ( int j = 0; j < vgui::ipanel()->GetChildCount( popup ); ++j )
			{
				vgui::VPANEL child = vgui::ipanel()->GetChild( popup, j );
				const char *name = vgui::ipanel()->GetName( child );
				if ( !Q_stricmp( name, "Progress" ) )
					progress = child;
				if ( !Q_stricmp( name, "InfoLabel" ) )
					info = child;
			}
			const bool error = progress && info && !vgui::ipanel()->IsVisible( progress ) &&
			                   vgui::ipanel()->IsVisible( info );
			KeyValues *text = new KeyValues( "GetText" );
			KeyValues::AutoDelete cleanup( text );
			const bool hasReason =
			    error && vgui::ipanel()->RequestInfo( info, text ) && text->GetWString( "text" )[0];

			// Legacy Activate() runs on every progress update. Suppress only
			// that popup and release its modal/paint restrictions before paint.
			vgui::ipanel()->SetVisible( popup, false );
			vgui::ipanel()->SetMouseInputEnabled( popup, false );
			vgui::ipanel()->SetKeyBoardInputEnabled( popup, false );
			if ( vgui::input()->GetAppModalSurface() == popup )
				vgui::input()->SetAppModalSurface( 0 );
			vgui::surface()->RestrictPaintToSinglePanel( 0 );

			if ( error )
			{
				// Close, never Cancel: Cancel would issue another disconnect.
				vgui::ivgui()->PostMessage( popup, new KeyValues( "Close" ), GetVPanel() );
				GameUI().ShowClientLoadingError(
				    hasReason ? text->GetWString( "text" )
				              : L"No se pudo establecer la conexion con el servidor." );
			}

			else if ( !error )
				GameUI().BeginClientLevelLoading( engine->GetLevelName() );
		}
		GameUI().UpdateClientLoadingState();
	}
};
OverrideUI_RootPanel *guiroot = NULL;

OverrideUI_RootPanel::OverrideUI_RootPanel( vgui::VPANEL parent )
    : BaseClass( nullptr, "OverrideUIRootPanel" )
{
	SetParent( parent );
	SetPaintEnabled( true );
	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );
	SetVisible( true );

	int wide = 0, tall = 0;
	vgui::surface()->GetScreenSize( wide, tall );
	SetBounds( 0, 0, wide, tall );

	m_pLoadingSink = new CClientLoadingSink( this );
	m_pLoadingSink->SetBounds( 0, 0, 1, 1 );
	m_pLoadingSink->SetVisible( false );
	m_pLoadingSink->SetPaintEnabled( false );
	m_pLoadingSink->SetPaintBackgroundEnabled( false );
	m_pLoadingSink->SetPaintBorderEnabled( false );
	m_pLoadingSink->SetMouseInputEnabled( false );
	m_pLoadingSink->SetKeyBoardInputEnabled( false );

	guiroot = this;
}

OverrideUI_RootPanel::~OverrideUI_RootPanel()
{
	CreateInterfaceFn factory = Sys_GetFactory( "gameui.dll" );
	IGameUI *nativeUI = factory ? static_cast<IGameUI *>( factory( GAMEUI_INTERFACE_VERSION, NULL ) ) : NULL;
	if ( nativeUI && nativeUI != &GameUI() )
		nativeUI->SetLoadingBackgroundDialog( 0 );
	// The native loading UI reparents the sink, so it may no longer be our child.
	vgui::EditablePanel *pLoadingSink = m_pLoadingSink;
	delete pLoadingSink;
	guiroot = NULL;
}

CGameUI *OverrideUI_RootPanel::GetGameUI()
{
	return &GameUI();
}

void OverrideUI_RootPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	int wide = 0, tall = 0;
	vgui::surface()->GetScreenSize( wide, tall );
	SetBounds( 0, 0, wide, tall );
}

void OverrideUI_RootPanel::OnThink()
{
	BaseClass::OnThink();
}

void OverrideUI_RootPanel::PaintBackground() {}

void OverrideGameUI()
{
	if ( !OverrideUI->GetPanel() )
	{
		OverrideUI->Create( NULL );
	}

	if ( !guiroot )
		return;

	// Register with the real GameUI module, not GameUI() embedded in client.dll.
	CreateInterfaceFn factory = Sys_GetFactory( "gameui.dll" );
	IGameUI *pGameUI = factory ? static_cast<IGameUI *>( factory( GAMEUI_INTERFACE_VERSION, NULL ) ) : NULL;
	if ( pGameUI && pGameUI != &GameUI() )
	{
		pGameUI->SetLoadingBackgroundDialog( guiroot->GetLoadingSink() );
	}
}
