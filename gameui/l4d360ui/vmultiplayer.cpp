//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vmultiplayer.h"
#include "vfooterpanel.h"
#include "vdropdownmenu.h"
#include "vslidercontrol.h"
#include "../../game/shared/terror/TerrorCrosshairGeometry.h"
#include "../../game/client/terror/TerrorVisualFilters.h"
#include "vgui_controls/ScrollBar.h"
#include "gameui_interface.h"
#include "vgui_controls/Label.h"
#include "vhybridbutton.h"
#include "vgui_controls/fileopendialog.h"
#include "vgui_controls/textentry.h"
#include "vgui_controls/combobox.h"
#include "vgui_controls/imagepanel.h"
#include "gameui_util.h"
#include "vgui/isurface.h"
#include "vgui/ILocalize.h"
#include "engineinterface.h"
#include "filesystem.h"
#include "fmtstr.h"
#include <math.h>

#include "materialsystem/materialsystem_config.h"

#ifdef _X360
#include "xbox/xbox_launch.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;


class MultiplayerCrosshairPreview : public Panel
{
	DECLARE_CLASS_SIMPLE( MultiplayerCrosshairPreview, Panel );

public:
	MultiplayerCrosshairPreview( Panel *parent, const char *name ) : BaseClass( parent, name )
	{
		m_texture = surface()->CreateNewTextureID();
		surface()->DrawSetTextureFile( m_texture, "vgui/maps/c2m5_concert", true, false );
	}

	~MultiplayerCrosshairPreview()
	{
		surface()->DestroyTextureID( m_texture );
	}

	void OnThink() OVERRIDE
	{
		BaseClass::OnThink();
		CGameUIConVarRef dynamic( "cl_crosshair_dynamic", true );
		if ( IsVisible() && dynamic.IsValid() && dynamic.GetBool() )
			Repaint();
	}

	void Paint() OVERRIDE
	{
		int wide, tall, screenWide, screenTall;
		GetSize( wide, tall );
		surface()->GetScreenSize( screenWide, screenTall );
		surface()->DrawSetColor( 255, 255, 255, 255 );
		if ( surface()->IsTextureIDValid( m_texture ) )
		{
			surface()->DrawSetTexture( m_texture );
			surface()->DrawTexturedRect( 0, 0, wide, tall );
		}

		CGameUIConVarRef red( "cl_crosshair_red", true ), green( "cl_crosshair_green", true );
		CGameUIConVarRef blue( "cl_crosshair_blue", true ), alpha( "cl_crosshair_alpha", true );
		CGameUIConVarRef thickness( "cl_crosshair_thickness", true ), dynamic( "cl_crosshair_dynamic", true );
		CGameUIConVarRef colorblind( "cl_colorblind", true );
		CGameUIConVarRef fov( "fov_desired", true );
		if ( !red.IsValid() || !green.IsValid() || !blue.IsValid() || !alpha.IsValid() ||
		     !thickness.IsValid() || !dynamic.IsValid() || !colorblind.IsValid() )
			return;

		const bool highContrast = colorblind.GetInt() == 1;
		const int opacity = alpha.GetInt();
		const Color color = highContrast ? Color( 255, 255, 255, opacity ) :
		                                  Color( red.GetInt(), green.GetInt(), blue.GetInt(), opacity );
		CUtlVector< CrossHairRect_t > rects;
		int gap;
		// Restore the historical menu-only spread animation. Static mode ignores radius.
		const float previewFov = fov.IsValid() ? clamp( fov.GetFloat(), 75.0f, 110.0f ) : 90.0f;
		const float spread = dynamic.GetBool() ? 1.0f + 0.8f * sinf( static_cast<float>( Plat_FloatTime() ) * 2.0f ) : 0.0f;
		const float radius = MAX( screenWide, 1 ) * spread / previewFov;
		BuildTerrorCrosshairRects( wide / 2, tall / 2, MAX( screenWide, 1 ), radius,
		                          thickness.GetInt(), dynamic.GetBool(), false, rects, gap );
		if ( highContrast )
		{
			surface()->DrawSetColor( 0, 0, 0, opacity );
			FOR_EACH_VEC( rects, i )
			{
				const CrossHairRect_t &r = rects[i];
				surface()->DrawFilledRect( r.x - 1, r.y - 1, r.x + r.width + 1, r.y + r.height + 1 );
			}
		}
		surface()->DrawSetColor( color );
		FOR_EACH_VEC( rects, i )
		{
			const CrossHairRect_t &r = rects[i];
			surface()->DrawFilledRect( r.x, r.y, r.x + r.width, r.y + r.height );
		}
	}

private:
	int m_texture;
};

DECLARE_BUILD_FACTORY( MultiplayerCrosshairPreview );

#define BAR_WIDTH 150
#define BAR_INCREMENT 8


#define MULTIPLAYER_SPRAYPAINT_COMMAND_PREFIX "_spraypaint"
#define MULTIPLAYER_CUSTOM_SPRAY_FOLDER "custom/"
#define MULTIPLAYER_SPRAY_FOLDER "materials/vgui/logos/"

int GetScreenAspectMode( int width, int height );
void SetFlyoutButtonText( const char *pchCommand, FlyoutMenu *pFlyout, const char *pchNewText );
void RemapLogo( char *pchLogoname, vgui::ImagePanel *pLogoImage, const char *finalpathSubfolder = NULL );
bool SelectCustomLogoFile(const char *fullpath, const char *finalpathSubfolder = NULL);


//=============================================================================
Multiplayer::Multiplayer(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	GameUI().PreventEngineHideGameUI();

	SetDeleteSelfOnClose(true);

	SetProportional( true );

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);

	m_drpAllowLanGames = NULL;
	m_nNumSpraypaintLogos = 0;
	m_drpAllowCustomContent = NULL;
	m_drpAllowPlayerSprays = NULL;
	m_drpColorBlind = NULL;
	m_drpGameInstructor = NULL;
	m_drpAllowFreeLook = NULL;
	m_drpSpraypaint = NULL;
	m_btnBrowseSpraypaint = NULL;
	m_pSprayLogo = NULL;
	m_drpGore = NULL;

	m_btnCancel = NULL;

	m_hImportSprayDialog = NULL;
	m_hSelectSprayDialog = NULL;
}

//=============================================================================
Multiplayer::~Multiplayer()
{
	GameUI().AllowEngineHideGameUI();

	if ( m_hImportSprayDialog )
	{
		m_hImportSprayDialog->DeletePanel();
		m_hImportSprayDialog = NULL;
	}

	if ( m_hSelectSprayDialog )
	{
		m_hSelectSprayDialog->DeletePanel();
		m_hSelectSprayDialog = NULL;
	}

	UpdateFooter( false );
}

//=============================================================================
void Multiplayer::Activate()
{
	BaseClass::Activate();

	if ( m_drpAllowLanGames )
	{
		CGameUIConVarRef net_allow_multicast( "net_allow_multicast" );

		m_drpAllowLanGames->SetCurrentSelection( CFmtStr( "MpLanGames%sabled", net_allow_multicast.GetBool() ? "En" : "Dis" ), false );

		FlyoutMenu *pFlyout = m_drpAllowLanGames->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpAllowCustomContent )
	{
		CGameUIConVarRef cl_downloadfilter( "cl_downloadfilter" );
		m_drpAllowCustomContent->SetCurrentSelection( CFmtStr( "#GameUI_DownloadFilter_%s", cl_downloadfilter.GetString() ), false );

		FlyoutMenu *pFlyout = m_drpAllowCustomContent->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpAllowPlayerSprays )
	{
		CGameUIConVarRef disableSprays( "cl_playerspraydisable", true );
		m_drpAllowPlayerSprays->SetEnabled( disableSprays.IsValid() );
		m_drpAllowPlayerSprays->SetCurrentSelection( disableSprays.GetBool() ? "MpPlayerSpraysDisabled" : "MpPlayerSpraysEnabled", false );
		if ( FlyoutMenu *pFlyout = m_drpAllowPlayerSprays->GetCurrentFlyout() )
			pFlyout->SetListener( this );
	}

	if ( m_drpColorBlind )
	{
		CGameUIConVarRef cl_colorblind( "cl_colorblind" );
		m_drpColorBlind->SetCurrentSelection( CFmtStr( "ColorBlind%d", cl_colorblind.GetInt() ), false );

		FlyoutMenu *pFlyout = m_drpColorBlind->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpGameInstructor )
	{
		CGameUIConVarRef gameinstructor_enable( "gameinstructor_enable" );

		if ( gameinstructor_enable.GetBool() )
		{
			m_drpGameInstructor->SetCurrentSelection( "GameInstructorEnabled", false );
		}
		else
		{
			m_drpGameInstructor->SetCurrentSelection( "GameInstructorDisabled", false );
		}

		FlyoutMenu *pFlyout = m_drpGameInstructor->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpAllowFreeLook )
	{
		CGameUIConVarRef spec_allowroaming( "spec_allowroaming" );

		if ( spec_allowroaming.GetBool() )
		{
			m_drpAllowFreeLook->SetCurrentSelection( "AllowFreeLookEnabled", false );
		}
		else
		{
			m_drpAllowFreeLook->SetCurrentSelection( "AllowFreeLookDisabled", false );
		}

		FlyoutMenu *pFlyout = m_drpAllowFreeLook->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpSpraypaint )
	{
		InitLogoList();

		FlyoutMenu *pFlyout = m_drpSpraypaint->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpAllowLanGames )
	{
		if ( m_ActiveControl )
			m_ActiveControl->NavigateFrom( );
		m_drpAllowLanGames->NavigateTo();
		m_ActiveControl = m_drpAllowLanGames;
	}

	if ( m_drpGore )
	{
		CGameUIConVarRef z_wound_client_disabled ( "z_wound_client_disabled" );

		if ( z_wound_client_disabled.GetBool() )
		{
			m_drpGore->SetCurrentSelection( "#L4D360UI_Gore_Low", false );
		}
		else
		{
			m_drpGore->SetCurrentSelection( "#L4D360UI_Gore_High", false );
		}

		FlyoutMenu *pFlyout = m_drpGore->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( SliderControl *fov = dynamic_cast<SliderControl *>( FindChildByName( "SldFOV" ) ) )
	{
		CGameUIConVarRef desired( "fov_desired", true );
		fov->SetEnabled( desired.IsValid() );
		fov->Reset();
	}
	UpdateFooter( true );
}


void Multiplayer::UpdateFooter( bool bEnableCloud )
{
	if ( !L4D360UI::CL4DBasePanel::GetSingletonPtr() )
		return;

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, false );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Controller_Done" );

		footer->SetShowCloud( bEnableCloud );
	}
}

void Multiplayer::OnThink()
{
	BaseClass::OnThink();

	bool needsActivate = false;

	if ( !m_drpAllowLanGames )
	{
		m_drpAllowLanGames = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpLanGamesDiscovery" ) );
		needsActivate |= (m_drpAllowLanGames != NULL);
	}

	if ( !m_drpAllowCustomContent )
	{
		m_drpAllowCustomContent = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpAllowCustomContent" ) );
		needsActivate |= (m_drpAllowCustomContent != NULL);
	}

	if ( !m_drpAllowPlayerSprays )
	{
		m_drpAllowPlayerSprays = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpAllowPlayerSprays" ) );
		needsActivate |= (m_drpAllowPlayerSprays != NULL);
	}

	if ( !m_drpColorBlind )
	{
		m_drpColorBlind = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpColorBlind" ) );
		needsActivate |= (m_drpColorBlind != NULL);
	}

	if ( !m_drpGameInstructor )
	{
		m_drpGameInstructor = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpGameInstructor" ) );
		needsActivate |= (m_drpGameInstructor != NULL);
	}

	if ( !m_drpAllowFreeLook )
	{
		m_drpAllowFreeLook = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpAllowFreeLook" ) );
		needsActivate |= (m_drpAllowFreeLook != NULL);
	}

	if ( !m_drpSpraypaint )
	{
		m_drpSpraypaint = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpSpraypaint" ) );
		needsActivate |= (m_drpSpraypaint != NULL);
	}

	if ( !m_btnBrowseSpraypaint )
	{
		m_btnBrowseSpraypaint = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnBrowseSpraypaint" ) );
		needsActivate |= (m_btnBrowseSpraypaint != NULL);
	}

	if ( !m_pSprayLogo )
	{
		m_pSprayLogo = dynamic_cast< ImagePanel* >( FindChildByName( "LogoImage" ) );
		needsActivate |= (m_pSprayLogo != NULL);
	}

	if ( !m_btnCancel )
	{
		m_btnCancel = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnCancel" ) );
		needsActivate |= (m_btnCancel != NULL);
	}

	if ( !m_drpGore )
	{
		m_drpGore = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpGore" ) );
		needsActivate |= (m_drpGore != NULL);
	}

	if ( needsActivate )
	{
		Activate();
	}
}

void Multiplayer::OnKeyCodePressed(KeyCode code)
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
		// nav back
		BaseClass::OnKeyCodePressed(code);
		break;

	default:
		BaseClass::OnKeyCodePressed(code);
		break;
	}
}

//=============================================================================
void Multiplayer::OnCommand(const char *command)
{
	if ( !Q_stricmp( command, "AdvancedMultiplayer" ) )
	{
		CL4DBasePanel::GetSingleton().OpenWindow( WT_ADVANCEDMULTIPLAYER, this, true );
		return;
	}

	if( Q_stricmp( "#GameUI_Headphones", command ) == 0 )
	{
		CGameUIConVarRef snd_surround_speakers("Snd_Surround_Speakers");
		snd_surround_speakers.SetValue( "0" );
	}
	
	else if ( char const *sz = StringAfterPrefix( command, "#GameUI_DownloadFilter_" ) )
	{
		CGameUIConVarRef  cl_downloadfilter( "cl_downloadfilter" );
		cl_downloadfilter.SetValue( sz );
	}
	else if ( !Q_stricmp( command, "MpPlayerSpraysEnabled" ) || !Q_stricmp( command, "MpPlayerSpraysDisabled" ) )
	{
		CGameUIConVarRef disableSprays( "cl_playerspraydisable", true );
		if ( disableSprays.IsValid() )
			disableSprays.SetValue( !Q_stricmp( command, "MpPlayerSpraysDisabled" ) );
	}
	else if ( char const *sz = StringAfterPrefix( command, "ColorBlind" ) )
	{
		CGameUIConVarRef cl_colorblind( "cl_colorblind" );
		cl_colorblind.SetValue( sz );
	}
	else if ( char const *sz = StringAfterPrefix( command, "GameInstructor" ) )
	{
		CGameUIConVarRef gameinstructor_enable( "gameinstructor_enable" );
		gameinstructor_enable.SetValue( !Q_stricmp( sz, "Enabled" ) );
	}
	else if ( char const *sz = StringAfterPrefix( command, "AllowFreeLook" ) )
	{
		CGameUIConVarRef spec_allowroaming( "spec_allowroaming" );
		spec_allowroaming.SetValue( !Q_stricmp( sz, "Enabled" ) );
	}
	else if ( char const *sz = StringAfterPrefix( command, "MpLanGames" ) )
	{
		CGameUIConVarRef net_allow_multicast( "net_allow_multicast" );
		net_allow_multicast.SetValue( !Q_stricmp( sz, "Enabled" ) );
	}

	else if ( StringHasPrefix( command, "_spraypaint" ) )
	{
		int iCommandNumberPosition = Q_strlen( MULTIPLAYER_SPRAYPAINT_COMMAND_PREFIX );
		int iLogo = command[ iCommandNumberPosition ] - '0';
		if ( iLogo < 0 || iLogo >= m_nNumSpraypaintLogos )
			return;

		if ( m_nSpraypaint[ iLogo ].m_bCustom )
		{
			// Select a file from the custom directory!
			if ( m_hSelectSprayDialog )
			{
				// Always start fresh so the directory refreshes
				m_hSelectSprayDialog->DeletePanel();
				m_hSelectSprayDialog = NULL;
			}

			m_hSelectSprayDialog = new FileOpenDialog(this, "#L4D360UI_Multiplayer_Cutsom_Logo", true);
			m_hSelectSprayDialog->SetProportional( false );
			m_hSelectSprayDialog->SetDeleteSelfOnClose( false );
			m_hSelectSprayDialog->AddFilter("*.vtf", "*.vtf", true);
			m_hSelectSprayDialog->AddActionSignalTarget(this);

			char szCustomSprayDir[ MAX_PATH ];
			Q_snprintf( szCustomSprayDir, sizeof( szCustomSprayDir ), "%s/" MULTIPLAYER_SPRAY_FOLDER MULTIPLAYER_CUSTOM_SPRAY_FOLDER, engine->GetGameDirectory() );
			m_hSelectSprayDialog->SetStartDirectoryContext( "SelectCustomLogo", szCustomSprayDir );

			m_hSelectSprayDialog->DoModal(false);
			m_hSelectSprayDialog->Activate();

			// Hide directory buttons
			m_hSelectSprayDialog->SetControlVisible( "FolderUpButton", false );
			m_hSelectSprayDialog->SetControlVisible( "NewFolderButton", false );
			m_hSelectSprayDialog->SetControlVisible( "OpenInExplorerButton", false );
			m_hSelectSprayDialog->SetControlVisible( "LookInLabel", false );
			m_hSelectSprayDialog->SetControlVisible( "FullPathEdit", false );
			m_hSelectSprayDialog->SetControlVisible( "FileNameLabel", false );

			for ( int i = 0; i < m_hSelectSprayDialog->GetChildCount(); ++i )
			{
				// Need to hide text entry box so they can't manually type ".." and go back a dir
				TextEntry *pTextEntry = dynamic_cast<TextEntry*>( m_hSelectSprayDialog->GetChild( i ) );

				if ( pTextEntry && !dynamic_cast<ComboBox*>( pTextEntry ) )
				{
					pTextEntry->SetVisible( false );
				}
			}
		}
		else
		{
			const char *pchCustomPath = ( ( m_nSpraypaint[ iLogo ].m_bCustom ) ? ( MULTIPLAYER_CUSTOM_SPRAY_FOLDER ) : ( "" ) );

			char rootFilename[MAX_PATH];
			Q_snprintf( rootFilename, sizeof(rootFilename), MULTIPLAYER_SPRAY_FOLDER "%s%s.vtf", pchCustomPath, m_nSpraypaint[ iLogo ].m_szFilename );

			CGameUIConVarRef cl_logofile( "cl_logofile", true );
			cl_logofile.SetValue( rootFilename );

			RemapLogo( m_nSpraypaint[ iLogo ].m_szFilename, m_pSprayLogo, pchCustomPath );

		}
	}
	else if( Q_stricmp( "ImportSprayImage", command ) == 0 )
	{
		FlyoutMenu::CloseActiveMenu();

		if ( m_hImportSprayDialog == NULL)
		{
			m_hImportSprayDialog = new FileOpenDialog(this, "#GameUI_ImportSprayImage", true);
			m_hImportSprayDialog->SetProportional( false );
			m_hImportSprayDialog->SetDeleteSelfOnClose( false );
			m_hImportSprayDialog->AddFilter("*.tga,*.jpg,*.bmp,*.vtf", "#GameUI_All_Images", true);
			m_hImportSprayDialog->AddFilter("*.tga", "#GameUI_TGA_Images", false);
			m_hImportSprayDialog->AddFilter("*.jpg", "#GameUI_JPEG_Images", false);
			m_hImportSprayDialog->AddFilter("*.bmp", "#GameUI_BMP_Images", false);
			m_hImportSprayDialog->AddFilter("*.vtf", "#GameUI_VTF_Images", false);
			m_hImportSprayDialog->AddActionSignalTarget(this);

			char szGameDir[ MAX_PATH ];
			Q_snprintf( szGameDir, sizeof( szGameDir ), "%s/", engine->GetGameDirectory() );
			m_hImportSprayDialog->SetStartDirectoryContext( "ImportCustomLogo", szGameDir );
		}

		m_hImportSprayDialog->DoModal(false);
		m_hImportSprayDialog->Activate();
	}
	else if( Q_stricmp( "Back", command ) == 0 )
	{
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}
	else if ( !Q_stricmp( command, "#L4D360UI_Gore_High" ) )
	{
		CGameUIConVarRef z_wound_client_disabled( "z_wound_client_disabled" );
		z_wound_client_disabled.SetValue( 0 );
		if ( IsPC() ) engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	}
	else if ( !Q_stricmp( command, "#L4D360UI_Gore_Low" ) )
	{
		CGameUIConVarRef z_wound_client_disabled( "z_wound_client_disabled" );
		z_wound_client_disabled.SetValue( 1 );
		if ( IsPC() ) engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void Multiplayer::InitLogoList()
{
	if ( !m_drpSpraypaint )
	{
		return;
	}

	FlyoutMenu *pFlyout = m_drpSpraypaint->GetCurrentFlyout();
	if ( !pFlyout )
		return;

	char szCurrentButton[ 32 ];
	Q_strncpy( szCurrentButton, MULTIPLAYER_SPRAYPAINT_COMMAND_PREFIX, sizeof( szCurrentButton ) );

	int iCommandNumberPosition = Q_strlen( szCurrentButton );
	szCurrentButton[ iCommandNumberPosition + 1 ] = '\0';

	// Find our logos
	int initialItem = -1;

	CGameUIConVarRef cl_logofile( "cl_logofile", true );
	if ( !cl_logofile.IsValid() )
		return;

	char logofile[MAX_PATH];
	Q_strncpy( logofile, cl_logofile.GetString(), sizeof( logofile ) );
	Q_FixSlashes( logofile, '/' );

	m_nNumSpraypaintLogos = 0;

	KeyValues *pSpraysManifest = new KeyValues( "sprays_manifest" );
	KeyValues::AutoDelete autoDelete( pSpraysManifest );

	pSpraysManifest->LoadFromFile( g_pFullFileSystem, "scripts/sprays_manifest.txt", NULL );

	KeyValues *pSprayKey = pSpraysManifest->GetFirstSubKey();

	while ( m_nNumSpraypaintLogos < MAX_SPRAYPAINT_LOGOS - 1 && pSprayKey )
	{
		char filename[ MAX_PATH ];
		Q_snprintf( filename, sizeof(filename), MULTIPLAYER_SPRAY_FOLDER "%s", pSprayKey->GetString() );

		if ( g_pFullFileSystem->FileExists( filename, "GAME" ) )
		{
			Q_SetExtension( filename, ".vmt", sizeof( filename ) );

			if ( g_pFullFileSystem->FileExists( filename, "GAME" ) )
			{
				Q_strncpy( filename, pSprayKey->GetString(), sizeof(filename) );

				Q_StripExtension( filename, m_nSpraypaint[ m_nNumSpraypaintLogos ].m_szFilename, sizeof(m_nSpraypaint[ m_nNumSpraypaintLogos ].m_szFilename) );
				m_nSpraypaint[ m_nNumSpraypaintLogos ].m_bCustom = false;

				szCurrentButton[ iCommandNumberPosition ] = m_nNumSpraypaintLogos + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, pSprayKey->GetName() );

				// check to see if this is the one we have set
				Q_snprintf( filename, sizeof(filename), MULTIPLAYER_SPRAY_FOLDER "%s", pSprayKey->GetString() );
				if (!Q_stricmp(filename, logofile))
				{
					initialItem = m_nNumSpraypaintLogos;
				}

				++m_nNumSpraypaintLogos;
			}
		}

		pSprayKey = pSprayKey->GetNextKey();
	}

	// Look for custom sprays
	char directory[ MAX_PATH ];
	Q_strncpy( directory, MULTIPLAYER_SPRAY_FOLDER MULTIPLAYER_CUSTOM_SPRAY_FOLDER "*.vtf", sizeof( directory ) );

	FileFindHandle_t fh = FILESYSTEM_INVALID_FIND_HANDLE;
	const char *fn = g_pFullFileSystem->FindFirst( directory, &fh );

	for ( ; fn; fn = g_pFullFileSystem->FindNext( fh ) )
	{
		char filename[ MAX_PATH ];
		Q_snprintf( filename, sizeof(filename), MULTIPLAYER_SPRAY_FOLDER MULTIPLAYER_CUSTOM_SPRAY_FOLDER "%s", fn );
		Q_SetExtension( filename, ".vmt", sizeof( filename ) );

		if ( g_pFullFileSystem->FileExists( filename, "GAME" ) )
		{
			// Found at least one custom logo
			szCurrentButton[ iCommandNumberPosition ] = m_nNumSpraypaintLogos + '0';
			SetFlyoutButtonText( szCurrentButton, pFlyout, "#L4D360UI_Multiplayer_Cutsom_Logo" );
			m_nSpraypaint[ m_nNumSpraypaintLogos ].m_szFilename[ 0 ] = '\0';
			m_nSpraypaint[ m_nNumSpraypaintLogos ].m_bCustom = true;

			++m_nNumSpraypaintLogos;

			Q_strncpy( filename, logofile, sizeof(filename) );
			Q_StripFilename( filename );
			Q_strncat( filename, "/", sizeof(filename) );

			// If their current spray is one of the custom ones
			if ( Q_stricmp( filename, MULTIPLAYER_SPRAY_FOLDER MULTIPLAYER_CUSTOM_SPRAY_FOLDER ) == 0 )
			{
				// Check if the file exists
				if ( g_pFullFileSystem->FileExists( logofile, "GAME" ) )
				{
					// Check if it has a matching VMT
					Q_strncpy( filename, logofile, sizeof( filename ) );
					Q_SetExtension( filename, ".vmt", sizeof( filename ) );

					if ( g_pFullFileSystem->FileExists( filename, "GAME" ) )
					{
						// Set this custom logo as our initial item
						const char *pchShortName = Q_UnqualifiedFileName( logofile );

						initialItem = m_nNumSpraypaintLogos - 1;
						Q_StripExtension( pchShortName, m_nSpraypaint[ initialItem ].m_szFilename, sizeof(m_nSpraypaint[ initialItem ].m_szFilename) );
					}
				}
			}
			break;
		}
	}

	if ( fh != FILESYSTEM_INVALID_FIND_HANDLE )
		g_pFullFileSystem->FindClose( fh );

	// Change the height to fit the active items
	pFlyout->SetBGTall( m_nNumSpraypaintLogos * 20 + 5 );

	// Disable the remaining possible choices
	for ( int i = m_nNumSpraypaintLogos; i < MAX_SPRAYPAINT_LOGOS; ++i )
	{
		szCurrentButton[ iCommandNumberPosition ] = i + '0';

		Button *pButton = pFlyout->FindChildButtonByCommand( szCurrentButton );
		if ( pButton )
		{
			pButton->SetVisible( false );
		}
	}

	m_drpSpraypaint->SetEnabled( m_nNumSpraypaintLogos > 0 );
	if ( initialItem < 0 && m_nNumSpraypaintLogos > 0 )
	{
		initialItem = 0;
		if ( !m_nSpraypaint[0].m_bCustom )
		{
			char defaultLogo[MAX_PATH];
			Q_snprintf( defaultLogo, sizeof( defaultLogo ), MULTIPLAYER_SPRAY_FOLDER "%s.vtf", m_nSpraypaint[0].m_szFilename );
			cl_logofile.SetValue( defaultLogo );
		}
	}
	// Synchronize the label and preview without executing an input command.
	if ( initialItem >= 0 )
	{
		szCurrentButton[ iCommandNumberPosition ] = initialItem + '0';
		m_drpSpraypaint->SetCurrentSelection( szCurrentButton, false );
		SprayPaintLogo_t &logo = m_nSpraypaint[initialItem];
		if ( logo.m_szFilename[0] )
			RemapLogo( logo.m_szFilename, m_pSprayLogo, logo.m_bCustom ? MULTIPLAYER_CUSTOM_SPRAY_FOLDER : "" );
	}
}

// file selected.  This can only happen when someone selects an image to be imported as a spray logo.
void Multiplayer::OnFileSelected(const char *fullpath)
{
	bool bSuccess = SelectCustomLogoFile( fullpath, MULTIPLAYER_CUSTOM_SPRAY_FOLDER );

	if ( bSuccess )
	{
		if ( m_pSprayLogo )
			m_pSprayLogo->EvictImage();
		CGameUIConVarRef cl_logofile( "cl_logofile", true );
		if ( cl_logofile.IsValid() )
		{
			// get the vtfFilename from the path.
			const char *vtfFilename = fullpath + Q_strlen(fullpath);
			while ((vtfFilename > fullpath) && (*(vtfFilename-1) != '\\') && (*(vtfFilename-1) != '/'))
			{
				--vtfFilename;
			}

			char rootFilename[MAX_PATH];
			Q_snprintf( rootFilename, sizeof(rootFilename), MULTIPLAYER_SPRAY_FOLDER MULTIPLAYER_CUSTOM_SPRAY_FOLDER "%s", vtfFilename );
			Q_SetExtension( rootFilename, ".vtf", sizeof( rootFilename ) );

			cl_logofile.SetValue( rootFilename );
		}

		// refresh the logo list so the new spray shows up.
		InitLogoList();
	}
}

void Multiplayer::OnFileSelectionCancelled(void)
{
	InitLogoList();
}

void Multiplayer::OnNotifyChildFocus( vgui::Panel* child )
{
}

void Multiplayer::OnFlyoutMenuClose( vgui::Panel* flyTo )
{
	UpdateFooter( true );
}

void Multiplayer::OnFlyoutMenuCancelled()
{
}

//=============================================================================
Panel* Multiplayer::NavigateBack()
{
	if ( IsPC() )
	{
		//L4D2 2013 gameui: PC settings use the same config writer as CS:GO.
		engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	}
	else
	{
		engine->ClientCmd_Unrestricted( VarArgs( "host_writeconfig_ss %d", XBX_GetPrimaryUserId() ) );
	}

	return BaseClass::NavigateBack();
}

namespace
{
const struct
{
	const char *panel;
	const char *variable;
	const char *command;
} advancedOptions[] =
{
	{ "DrpDynamic", "cl_crosshair_dynamic", "DynamicCrosshair" },
	{ "DrpCasterCamera", "spec_cinematic", "CasterCamera" },
	{ "DrpAutoRecord", "cl_recorddemo_auto", "AutoRecord" },
	{ "DrpStreamerMode", "streamer_mode", "StreamerMode" },
	{ "DrpWeaponHand", "cl_righthand", "WeaponHand" },
	{ "DrpViewmodelSway", "cl_viewmodel_sway", "ViewmodelSway" },
};
}

AdvancedMultiplayer::AdvancedMultiplayer( vgui::Panel *parent, const char *panelName )
	: BaseClass( parent, panelName )
{
	SetDeleteSelfOnClose( true );
	SetProportional( true );
}

void AdvancedMultiplayer::Activate()
{
	BaseClass::Activate();
	DropDownMenu *legsMenu = dynamic_cast<DropDownMenu *>( FindChildByName( "DrpFirstPersonLegs" ) );
	CGameUIConVarRef survivorLegs( "survivor_use_firstperson_legs", true );
	CGameUIConVarRef infectedLegs( "z_use_firstperson_legs", true );
	if ( legsMenu )
	{
		legsMenu->SetEnabled( survivorLegs.IsValid() && infectedLegs.IsValid() );
		if ( legsMenu->IsEnabled() )
		{
			int mode = 0;
			if ( survivorLegs.GetBool() )
				mode = infectedLegs.GetBool() ? 1 : 2;
			else if ( infectedLegs.GetBool() )
				mode = 3;
			legsMenu->SetCurrentSelection( CFmtStr( "FirstPersonLegs%d", mode ), false );
		}
	}

	for ( int i = 0; i < ARRAYSIZE( advancedOptions ); ++i )
	{
		DropDownMenu *menu = dynamic_cast<DropDownMenu *>( FindChildByName( advancedOptions[i].panel ) );
		CGameUIConVarRef value( advancedOptions[i].variable, true );
		if ( !menu )
			continue;
		menu->SetEnabled( value.IsValid() );
		if ( value.IsValid() )
			menu->SetCurrentSelection( CFmtStr( "%s%d", advancedOptions[i].command, value.GetBool() ? 1 : 0 ), false );
	}
}

void AdvancedMultiplayer::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( true );
	SetTall( scheme()->GetProportionalScaledValue( 480 ) );
	SetupAsDialogStyle();
	SetPos( 0, 0 );
}

void AdvancedMultiplayer::PaintBackground()
{
	DrawDialogBackground( "#L4D360UI_MP_Title", NULL, "#L4D360UI_MP_Description", NULL, NULL, true );
}

void AdvancedMultiplayer::OnCommand( const char *command )
{
	const char *legsCommand = "FirstPersonLegs";
	const int prefixLength = Q_strlen( legsCommand );
	if ( !Q_strncmp( command, legsCommand, prefixLength ) &&
	     Q_strlen( command + prefixLength ) == 1 && command[prefixLength] >= '0' && command[prefixLength] <= '3' )
	{
		const int mode = command[prefixLength] - '0';
		CGameUIConVarRef survivorLegs( "survivor_use_firstperson_legs", true );
		CGameUIConVarRef infectedLegs( "z_use_firstperson_legs", true );
		if ( survivorLegs.IsValid() && infectedLegs.IsValid() )
		{
			survivorLegs.SetValue( mode == 1 || mode == 2 );
			infectedLegs.SetValue( mode == 1 || mode == 3 );
		}
		return;
	}

	for ( int i = 0; i < ARRAYSIZE( advancedOptions ); ++i )
	{
		const int length = Q_strlen( advancedOptions[i].command );
		if ( Q_strncmp( command, advancedOptions[i].command, length ) ||
		     ( Q_strcmp( command + length, "0" ) && Q_strcmp( command + length, "1" ) ) )
			continue;

		const bool enabled = command[length] == '1';
		CGameUIConVarRef value( advancedOptions[i].variable, true );
		if ( value.IsValid() )
			value.SetValue( enabled ? 1 : 0 );
		return;
	}

	if ( !Q_strcmp( command, "OpenFilters" ) )
	{
		CL4DBasePanel::GetSingleton().OpenWindow( WT_VISUALFILTERS, this );
		return;
	}

	BaseClass::OnCommand( command );
}

vgui::Panel *AdvancedMultiplayer::NavigateBack()
{
	engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	return BaseClass::NavigateBack();
}

class L4D360UI::VisualFilterCard : public L4D360HybridButton
{
	DECLARE_CLASS_SIMPLE( VisualFilterCard, L4D360HybridButton );

public:
	VisualFilterCard( VisualFilters *parent, const char *name, const char *command )
		: BaseClass( parent, name, "", parent, command ), m_pGallery( parent ), m_nFilter( 0 )
	{

	}

	void SetFilter( int filter, bool current )
	{
		m_nFilter = filter;
		SetCommand( CFmtStr( "SelectFilter%d", filter ) );
		const CFmtStr token( "#L4D360UI_VisualFilter_%d", filter );
		const wchar_t *localized = g_pVGuiLocalize->Find( token );
		if ( !current )
		{
			SetText( token );
			return;
		}

		wchar_t fallback[64];
		if ( !localized )
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( token, fallback, sizeof( fallback ) );
			localized = fallback;
		}
		wchar_t text[128];
		V_snwprintf( text, ARRAYSIZE( text ), L"> %ls", localized );
		SetText( text );
	}

protected:
	void OnMouseWheeled( int delta ) OVERRIDE
	{
		m_pGallery->OnMouseWheeled( delta );
	}

	void OnKeyCodePressed( KeyCode code ) OVERRIDE
	{
		if ( !IsEnabled() || GetJoystickForCode( code ) != CL4DBasePanel::GetSingleton().GetLastActiveUserId() )
			return;
		int target = m_nFilter;
		bool page = false;
		switch ( GetBaseButtonCode( code ) )
		{
		case KEY_UP:
		case KEY_XBUTTON_UP:
		case KEY_XSTICK1_UP:
			target -= VisualFilters::CardsPerRow;
			break;
		case KEY_DOWN:
		case KEY_XBUTTON_DOWN:
		case KEY_XSTICK1_DOWN:
			target += VisualFilters::CardsPerRow;
			break;
		case KEY_LEFT:
		case KEY_XBUTTON_LEFT:
		case KEY_XSTICK1_LEFT:
			--target;
			break;
		case KEY_RIGHT:
		case KEY_XBUTTON_RIGHT:
		case KEY_XSTICK1_RIGHT:
			++target;
			break;
		case KEY_PAGEUP:
		case KEY_XBUTTON_LEFT_SHOULDER:
			target -= VisualFilters::CardsPerRow * VisualFilters::VisibleRows;
			page = true;
			break;
		case KEY_PAGEDOWN:
		case KEY_XBUTTON_RIGHT_SHOULDER:
			target += VisualFilters::CardsPerRow * VisualFilters::VisibleRows;
			page = true;
			break;
		default:
			BaseClass::OnKeyCodePressed( code );
			return;
		}
		if ( page )
			target = clamp( target, 0, int( TerrorVisualFilters::Count ) - 1 );
		if ( target < 0 || target >= TerrorVisualFilters::Count )
		{
			if ( Panel *control = m_pGallery->FindChildByName( target < 0 ? "BtnDone" : "FilterStrength" ) )
				m_pGallery->NavigateToChild( control );
			return;
		}
		m_pGallery->FocusFilter( target );
	}

	private:
	VisualFilters *m_pGallery;
	int m_nFilter;

};

class L4D360UI::VisualFilterPreviewPanel : public Panel
{
    DECLARE_CLASS_SIMPLE( VisualFilterPreviewPanel, Panel );
public:
    VisualFilterPreviewPanel( VisualFilters *parent, const char *name )
        : BaseClass( parent, name ), m_pGallery( parent ), m_nFilter( 0 )
    {
        SetMouseInputEnabled( true );
        SetKeyBoardInputEnabled( false );
        SetPaintBackgroundEnabled( false );
        SetPaintBorderEnabled( false );
    }
    void SetFilter( int id ) { m_nFilter = id; Repaint(); }
    void OnMousePressed( MouseCode code ) OVERRIDE
    {
        if ( code == MOUSE_LEFT )
        {
            m_pGallery->FocusFilter( m_nFilter );
            m_pGallery->OnCommand( CFmtStr( "SelectFilter%d", m_nFilter ) );
        }
    }
    void OnMouseWheeled( int delta ) OVERRIDE { m_pGallery->OnMouseWheeled( delta ); }
    void Paint() OVERRIDE
    {
        if ( GetWide() > 2 && GetTall() > 2 )
            m_pGallery->DrawCardPreview( m_nFilter, this, GetWide(), GetTall() );
    }
private:
    VisualFilters *m_pGallery;
    int m_nFilter;
};

VisualFilters::VisualFilters( Panel *parent, const char *panelName )
	: BaseClass( parent, panelName ), m_pPreviewRenderer( NULL )
{
	SetDeleteSelfOnClose( true );
	SetProportional( true );
    SetUpperGarnishEnabled( true );
    SetLowerGarnishEnabled( true );

	m_nFallbackTexture = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( m_nFallbackTexture, "vgui/maps/c2m5_concert", true, false );

	for ( int i = 0; i < ARRAYSIZE( m_pCards ); ++i )
		{
        m_pCards[i] = new VisualFilterCard( this, CFmtStr( "FilterCard%d", i ), CFmtStr( "SelectFilter%d", i ) );
        m_pPreviews[i] = new VisualFilterPreviewPanel( this, CFmtStr( "FilterPreview%d", i ) );
    }

	m_pScroll = new ScrollBar( this, "FilterScroll", true );
	m_pScroll->AddActionSignalTarget( this );
}

VisualFilters::~VisualFilters()
{
	surface()->DestroyTextureID( m_nFallbackTexture );
}

void VisualFilters::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( true );
	SetTall( scheme()->GetProportionalScaledValue( 480 ) );
	SetupAsDialogStyle();
	SetPos( 0, 0 );
}

void VisualFilters::Activate()
{
	BaseClass::Activate();
	CreateInterfaceFn factory = GameUI().GetClientFactory();
	m_pPreviewRenderer = factory ? static_cast<ITerrorVisualFilterPreview *>(
	    factory( TERROR_VISUAL_FILTER_PREVIEW_INTERFACE_VERSION, NULL ) ) : NULL;

	CGameUIConVarRef preset( "cl_visual_filter", true );
	const int filter = preset.IsValid() ? clamp( preset.GetInt(), 0, int( TerrorVisualFilters::Count ) - 1 ) : 0;
	const int rows = ( TerrorVisualFilters::Count + CardsPerRow - 1 ) / CardsPerRow;
	m_pScroll->SetRange( 0, rows );
	m_pScroll->SetRangeWindow( VisibleRows );
	m_pScroll->SetValue( MIN( filter / CardsPerRow, rows - VisibleRows ) );
	UpdateCards();
	if ( SliderControl *strength = dynamic_cast<SliderControl *>( FindChildByName( "FilterStrength" ) ) )
	{
		CGameUIConVarRef value( "cl_visual_filter_strength", true );
		strength->SetEnabled( value.IsValid() );
		strength->Reset();
	}
	if ( preset.IsValid() )
		FocusFilter( filter );
}

void VisualFilters::FocusFilter( int filter )
{
	if ( filter < 0 || filter >= TerrorVisualFilters::Count )
		return;
	int firstRow = m_pScroll->GetValue();
	const int row = filter / CardsPerRow;
	if ( row < firstRow )
		firstRow = row;
	else if ( row >= firstRow + VisibleRows )
		firstRow = row - VisibleRows + 1;
	m_pScroll->SetValue( firstRow );
	UpdateCards();
	const int index = filter - m_pScroll->GetValue() * CardsPerRow;
	if ( index >= 0 && index < ARRAYSIZE( m_pCards ) && m_pCards[index]->IsEnabled() )
		NavigateToChild( m_pCards[index] );
}

void VisualFilters::UpdateCards()
{
	CGameUIConVarRef preset( "cl_visual_filter", true );
	const int selected = preset.IsValid() ? preset.GetInt() : 0;
	const int first = m_pScroll->GetValue() * CardsPerRow;
	for ( int i = 0; i < ARRAYSIZE( m_pCards ); ++i )
	{
		const int filter = first + i;
		const bool visible = filter < TerrorVisualFilters::Count;
		m_pCards[i]->SetVisible( visible );
        if ( Panel *frame = FindChildByName( CFmtStr( "FilterFrame%d", i ) ) )
        {
            frame->SetVisible( visible );
            frame->SetMouseInputEnabled( false );
            frame->SetKeyBoardInputEnabled( false );
            if ( IScheme *cardScheme = scheme()->GetIScheme( GetScheme() ) )
                frame->SetBorder( filter == selected ? cardScheme->GetBorder( "DarkRedBorder" ) : NULL );
        }
        m_pPreviews[i]->SetVisible( visible );
        if ( visible ) m_pPreviews[i]->SetFilter( filter );
		m_pCards[i]->SetEnabled( visible && preset.IsValid() );
		if ( visible )
			m_pCards[i]->SetFilter( filter, filter == selected );
	}
	const int last = MIN( ARRAYSIZE( m_pCards ), int( TerrorVisualFilters::Count ) - first ) - 1;
	if ( last >= 0 )
	{
		if ( Panel *strength = FindChildByName( "FilterStrength" ) )
			strength->SetNavUp( m_pCards[last] );
	}
}

void VisualFilters::DrawCardPreview( int id, Panel *card, int width, int height )
{
	int x = 0, y = 0;
	card->LocalToScreen( x, y );
	if ( m_pPreviewRenderer && m_pPreviewRenderer->Draw( id, x + 1, y + 1, width - 2, height - 1 ) )
		return;

	if ( id == 0 && surface()->IsTextureIDValid( m_nFallbackTexture ) )
	{
		surface()->DrawSetColor( 255, 255, 255, 255 );
		surface()->DrawSetTexture( m_nFallbackTexture );
		surface()->DrawTexturedRect( 1, 1, width - 1, height );
	}
}

void VisualFilters::OnMouseWheeled( int delta )
{
	m_pScroll->SetValue( m_pScroll->GetValue() - delta );
	UpdateCards();
}

void VisualFilters::OnMessage( const KeyValues *params, VPANEL fromPanel )
{
	if ( fromPanel == m_pScroll->GetVPanel() && !Q_strcmp( params->GetName(), "ScrollBarSliderMoved" ) )
		UpdateCards();
	BaseClass::OnMessage( params, fromPanel );
}

void VisualFilters::OnCommand( const char *command )
{
	const char *select = "SelectFilter";
	const int length = Q_strlen( select );
	if ( !Q_strncmp( command, select, length ) )
	{
		const char *number = command + length;
		if ( !*number || Q_strlen( number ) > 2 )
			return;
		for ( const char *p = number; *p; ++p )
			if ( *p < '0' || *p > '9' )
				return;
		const int filter = Q_atoi( number );
		CGameUIConVarRef preset( "cl_visual_filter", true );
		if ( filter >= 0 && filter < TerrorVisualFilters::Count && preset.IsValid() )
		{
			preset.SetValue( filter );
			CGameUIConVarRef value( "cl_visual_filter_strength", true );
			if ( filter != 0 && value.IsValid() && value.GetFloat() <= 0.0f )
			{
				value.SetValue( 1.0f );
				if ( SliderControl *strength = dynamic_cast<SliderControl *>( FindChildByName( "FilterStrength" ) ) )
					strength->Reset();
			}
			UpdateCards();
		}
		return;
	}
	if ( !Q_stricmp( command, "Back" ) )
	{
		NavigateBack();
		return;
	}
	BaseClass::OnCommand( command );
}

void VisualFilters::PaintBackground()
{
	DrawDialogBackground( "#L4D360UI_MP_Filters", NULL, "#L4D360UI_MP_FiltersHint", NULL, NULL, true );
}

Panel *VisualFilters::NavigateBack()
{
	engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	return BaseClass::NavigateBack();
}

void Multiplayer::PaintBackground()
{
	BaseClass::DrawDialogBackground( "#GameUI_Multiplayer", NULL, "#L4D360UI_Multiplayer_Desc", NULL, NULL, true );
}

void Multiplayer::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// required for new style
	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();
}
