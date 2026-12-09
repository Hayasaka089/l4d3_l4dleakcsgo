//===== Copyright � 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Implements all the functions exported by the GameUI dll
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "video_services/ffmpeg_video_services.h"
void BackgroundMovie_Shutdown();
#include "CegClientWrapper.h"
#include <windows.h>
#ifdef PropertySheet
#undef PropertySheet
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <io.h>
#include <tier0/dbg.h>
#include <direct.h>

#ifdef SendMessage
#undef SendMessage
#endif

#include "FileSystem.h"
#include "GameUI_Interface.h"
#include "Sys_Utils.h"
#include "string.h"
#include "tier0/icommandline.h"

// interface to engine
#include "EngineInterface.h"

#include "VGuiSystemModuleLoader.h"
#include "bitmap/TGALoader.h"

#include "GameConsole.h"
#include "LoadingDialog.h"
#include "ModInfo.h"
#include "game/client/IGameClientExports.h"
#include "iachievementmgr.h"
#include "IGameUIFuncs.h"
#include "IEngineVGUI.h"

// vgui2 interface
// note that GameUI project uses ..\vgui2\include, not ..\utils\vgui\include
#include "vgui/Cursor.h"
#include "tier1/KeyValues.h"
#include "vgui/ILocalize.h"
#include "vgui/IPanel.h"
#include "vgui/IScheme.h"
#include "vgui/IVGui.h"
#include "vgui/ISystem.h"
#include "vgui/ISurface.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/PHandle.h"
#include "tier3/tier3.h"
#include "matsys_controls/matsyscontrols.h"
#include "steam/steam_api.h"

#include "mod/basemodui.h"
#include "mod/vgenericconfirmation.h"
#include "mod/uigamedata.h"
#include "mod/vloadingprogress.h"
#include "vgui_controls/MessageBox.h"
#include "tier1/utlstring.h"

#if defined( DML_CLIENT_DLL )

#include "dml/gameui/dml_panel.h"
#include "dml/gameui/dml_gamedata.h"
typedef DMLUI::CDML_Panel UI_BASEMOD_PANEL_CLASS;

#else

#include "mod/basemodpanel.h"
typedef BaseModUI::CBaseModPanel UI_BASEMOD_PANEL_CLASS;

#endif

extern IEngineVGui *enginevguifuncs;
extern "C" IMAGE_DOS_HEADER __ImageBase;

inline UI_BASEMOD_PANEL_CLASS *TryGetUiBaseModPanelClass()
{
	return UI_BASEMOD_PANEL_CLASS::GetSingletonPtr();
}

inline UI_BASEMOD_PANEL_CLASS &GetUiBaseModPanelClass()
{
	return (UI_BASEMOD_PANEL_CLASS &)UI_BASEMOD_PANEL_CLASS::GetSingleton();
}

inline UI_BASEMOD_PANEL_CLASS &ConstructUiBaseModPanelClass()
{
	return *new UI_BASEMOD_PANEL_CLASS();
}

static UI_BASEMOD_PANEL_CLASS *EnsureUiBaseModPanelClass()
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( pBasePanel )
	{
		return pBasePanel;
	}

	UI_BASEMOD_PANEL_CLASS &created = ConstructUiBaseModPanelClass();
	int screenWide = 640;
	int screenTall = 480;
	if ( vgui::surface() )
	{
		vgui::surface()->GetScreenSize( screenWide, screenTall );
	}
	created.SetBounds( 0, 0, screenWide, screenTall );
	created.SetPaintBorderEnabled( false );
	created.SetPaintBackgroundEnabled( true );
	created.SetPaintEnabled( true );
	created.SetVisible( true );
	created.SetMouseInputEnabled( true );
	created.SetKeyBoardInputEnabled( true );

	if ( enginevguifuncs )
	{
		vgui::VPANEL rootpanel = enginevguifuncs->GetPanel( PANEL_GAMEUIDLL );
		if ( !rootpanel )
		{
			rootpanel = enginevguifuncs->GetPanel( PANEL_CLIENTDLL );
		}
		if ( rootpanel )
		{
			created.SetParent( rootpanel );
			created.MoveToFront();
		}
	}

	Msg( "[GAMEUI] EnsureUiBaseModPanelClass - created base panel lazily\n" );
	return &created;
}

#include "tier0/dbg.h"
#include "engine/IEngineSound.h"
#include "gameui_util.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IEngineVGui *enginevguifuncs = NULL;
vgui::ISurface *enginesurfacefuncs = NULL;
IAchievementMgr *achievementmgr = NULL;

CGameUI *g_pGameUI = NULL;

class CLoadingDialog;
vgui::DHANDLE<CLoadingDialog> g_hLoadingDialog;
vgui::VPANEL g_hLoadingBackgroundDialog = NULL;

static CGameUI g_GameUI;
static WHANDLE g_hMutex = NULL;
static WHANDLE g_hWaitMutex = NULL;

static IGameClientExports *g_pGameClientExports = NULL;
IGameClientExports *GameClientExports()
{
	return g_pGameClientExports;
}

//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
CGameUI &GameUI()
{
	return g_GameUI;
}

//-----------------------------------------------------------------------------
// Purpose: hack function to give the module loader access to the main panel handle
//			only used in VguiSystemModuleLoader
//-----------------------------------------------------------------------------
vgui::VPANEL GetGameUIBasePanel()
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	return pBasePanel ? pBasePanel->GetVPanel() : NULL;
}

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGameUI, IGameUI, GAMEUI_INTERFACE_VERSION, g_GameUI );

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGameUI::CGameUI()
{
	g_pGameUI = this;
	m_bTryingToLoadFriends = false;
	m_iFriendsLoadPauseFrames = 0;
	m_iGameIP = 0;
	m_iGameConnectionPort = 0;
	m_iGameQueryPort = 0;
	m_bActivatedUI = false;
	m_szPreviousStatusText[0] = 0;
	m_bHasSavedThisMenuSession = false;
	m_bOpenProgressOnStart = false;
	m_bMainMenuBootstrapPending = true;
	m_bClientLevelReady = false;
	m_bClientLoadingSeen = false;
	m_flClientLoadingStart = 0.0;
	m_bClientLoadingError = false;
	m_wszClientLoadingError[0] = 0;
	m_iPlayGameStartupSound = 0;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGameUI::~CGameUI()
{
	g_pGameUI = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Initialization
//-----------------------------------------------------------------------------
void CGameUI::Initialize( CreateInterfaceFn factory )
{
	MEM_ALLOC_CREDIT();
	Msg( "[GAMEUI] CGameUI::Initialize - starting interface initialization\n" );
	ConnectTier1Libraries( &factory, 1 );
	ConnectTier2Libraries( &factory, 1 );
	ConVar_Register( FCVAR_CLIENTDLL );
	ConnectTier3Libraries( &factory, 1 );

	enginesound = (IEngineSound *)factory( IENGINESOUND_CLIENT_INTERFACE_VERSION, NULL );
	engine = (IVEngineClient *)factory( VENGINE_CLIENT_INTERFACE_VERSION, NULL );

	SteamAPI_InitSafe();
	steamapicontext->Init();

	vgui::VGui_InitInterfacesList( "GameUI", &factory, 1 );
	vgui::VGui_InitMatSysInterfacesList( "GameUI", &factory, 1 );
	FFmpegVideoServices_Init();

	// load localization file
	g_pVGuiLocalize->AddFile( "Resource/gameui_%language%.txt", "GAME", true );

	// load mod info
	ModInfo().LoadCurrentGameInfo();

	// load localization file for kb_act.lst
	g_pVGuiLocalize->AddFile( "Resource/valve_%language%.txt", "GAME", true );

	bool bFailed = false;
	enginevguifuncs = (IEngineVGui *)factory( VENGINE_VGUI_VERSION, NULL );
	enginesurfacefuncs = (vgui::ISurface *)factory( VGUI_SURFACE_INTERFACE_VERSION, NULL );
	gameuifuncs = (IGameUIFuncs *)factory( VENGINE_GAMEUIFUNCS_VERSION, NULL );

	bFailed = !enginesurfacefuncs || !gameuifuncs || !enginevguifuncs;

	if ( bFailed )
	{
		Error( "CGameUI::Initialize() failed to get necessary interfaces\n" );
	}

	// setup base panel
	EnsureUiBaseModPanelClass();


	char dllPath[MAX_PATH] = { 0 };
	GetModuleFileNameA( (HMODULE)&__ImageBase, dllPath, sizeof( dllPath ) );
	Msg( "[GAMEUI] GameUI.dll loaded OK: %s\n", dllPath[0] ? dllPath : "<unknown path>" );
}

void CGameUI::PostInit() {}

//-----------------------------------------------------------------------------
// Purpose: Sets the specified panel as the background panel for the loading
//		dialog.  If NULL, default background is used.  If you set a panel,
//		it should be full-screen with an opaque background, and must be a VGUI popup.
//-----------------------------------------------------------------------------
void CGameUI::SetLoadingBackgroundDialog( vgui::VPANEL panel )
{
	g_hLoadingBackgroundDialog = panel;
}

//-----------------------------------------------------------------------------
// Purpose: connects to client interfaces
//-----------------------------------------------------------------------------
void CGameUI::Connect( CreateInterfaceFn gameFactory )
{
	g_pGameClientExports = (IGameClientExports *)gameFactory( GAMECLIENTEXPORTS_INTERFACE_VERSION, NULL );

	achievementmgr = engine->GetAchievementMgr();

	if ( !g_pGameClientExports )
	{
		Error( "CGameUI::Initialize() failed to get necessary interfaces\n" );
	}

	m_GameFactory = gameFactory;
}

//-----------------------------------------------------------------------------
// Purpose: Callback function; sends platform Shutdown message to specified window
//-----------------------------------------------------------------------------
int __stdcall SendShutdownMsgFunc( WHANDLE hwnd, int lparam )
{
	Sys_PostMessage( hwnd, Sys_RegisterWindowMessage( "ShutdownValvePlatform" ), 0, 1 );
	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: Searches for GameStartup*.mp3 files in the sound/ui folder and plays one
//-----------------------------------------------------------------------------
void CGameUI::PlayGameStartupSound()
{
	if ( CommandLine()->FindParm( "-nostartupsound" ) )
		return;

	FileFindHandle_t fh;

	CUtlVector<char *> fileNames;

	char path[512];
	Q_snprintf( path, sizeof( path ), "sound/ui/gamestartup*.mp3" );
	Q_FixSlashes( path );

	char const *fn = g_pFullFileSystem->FindFirstEx( path, "MOD", &fh );
	if ( fn )
	{
		do
		{
			char ext[10];
			Q_ExtractFileExtension( fn, ext, sizeof( ext ) );

			if ( !Q_stricmp( ext, "mp3" ) )
			{
				char temp[512];
				Q_snprintf( temp, sizeof( temp ), "ui/%s", fn );

				char *found = new char[strlen( temp ) + 1];
				Q_strncpy( found, temp, strlen( temp ) + 1 );

				Q_FixSlashes( found );
				fileNames.AddToTail( found );
			}

			fn = g_pFullFileSystem->FindNext( fh );

		} while ( fn );

		g_pFullFileSystem->FindClose( fh );
	}

	// did we find any?
	if ( fileNames.Count() > 0 )
	{
		SYSTEMTIME SystemTime;
		GetSystemTime( &SystemTime );
		int index = SystemTime.wMilliseconds % fileNames.Count();

		if ( fileNames.IsValidIndex( index ) && fileNames[index] )
		{
			char found[512];

			// escape chars "*#" make it stream, and be affected by snd_musicvolume
			Q_snprintf( found, sizeof( found ), "play *#%s", fileNames[index] );

			engine->ClientCmd_Unrestricted( found );
		}

		fileNames.PurgeAndDeleteElements();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Called to setup the game UI
//-----------------------------------------------------------------------------
float g_flReadyToCheckForPCBootInvite = 0.0f;

void CGameUI::Start()
{
	g_flReadyToCheckForPCBootInvite = static_cast<float>( Plat_FloatTime() );
	Msg( "[GAMEUI] CGameUI::Start - initializing GameUI runtime\n" );
	m_bMainMenuBootstrapPending = true;
	m_bClientLevelReady = false;
	m_bClientLoadingSeen = false;
	m_flClientLoadingStart = 0.0;
	m_bClientLoadingError = false;
	m_wszClientLoadingError[0] = 0;

	// determine Steam location for configuration
	if ( !FindPlatformDirectory( m_szPlatformDir, sizeof( m_szPlatformDir ) ) )
		return;

	// setup config file directory
	char szConfigDir[512];
	Q_strncpy( szConfigDir, m_szPlatformDir, sizeof( szConfigDir ) );
	Q_strncat( szConfigDir, "config", sizeof( szConfigDir ), COPY_ALL_CHARACTERS );

	Msg( "Steam config directory: %s\n", szConfigDir );

	g_pFullFileSystem->AddSearchPath( szConfigDir, "CONFIG" );
	g_pFullFileSystem->CreateDirHierarchy( "", "CONFIG" );

	// user dialog configuration
	vgui::system()->SetUserConfigFile( "InGameDialogConfig.vdf", "CONFIG" );

	g_pFullFileSystem->AddSearchPath( "platform", "PLATFORM" );

	// localization
	g_pVGuiLocalize->AddFile( "Resource/platform_%language%.txt" );
	g_pVGuiLocalize->AddFile( "Resource/vgui_%language%.txt" );

	Sys_SetLastError( SYS_NO_ERROR );

	g_hMutex = Sys_CreateMutex( "ValvePlatformUIMutex" );
	g_hWaitMutex = Sys_CreateMutex( "ValvePlatformWaitMutex" );
	if ( g_hMutex == NULL || g_hWaitMutex == NULL || Sys_GetLastError() == SYS_ERROR_INVALID_HANDLE )
	{
		// error, can't get handle to mutex
		if ( g_hMutex )
		{
			Sys_ReleaseMutex( g_hMutex );
		}
		if ( g_hWaitMutex )
		{
			Sys_ReleaseMutex( g_hWaitMutex );
		}
		g_hMutex = NULL;
		g_hWaitMutex = NULL;
		Error( "Steam Error: Could not access Steam, bad mutex\n" );
		return;
	}
	unsigned int waitResult = Sys_WaitForSingleObject( g_hMutex, 0 );
	if ( !( waitResult == SYS_WAIT_OBJECT_0 || waitResult == SYS_WAIT_ABANDONED ) )
	{
		// mutex locked, need to deactivate Steam (so we have the Friends/ServerBrowser data files)
		// get the wait mutex, so that Steam.exe knows that we're trying to acquire ValveTrackerMutex
		waitResult = Sys_WaitForSingleObject( g_hWaitMutex, 0 );
		if ( waitResult == SYS_WAIT_OBJECT_0 || waitResult == SYS_WAIT_ABANDONED )
		{
			Sys_EnumWindows( SendShutdownMsgFunc, 1 );
		}
	}

	// Delay playing the startup music until two frames
	// this allows cbuf commands that occur on the first frame that may start a map
	m_iPlayGameStartupSound = 2;

	// now we are set up to check every frame to see if we can friends/server browser
	m_bTryingToLoadFriends = true;
	m_iFriendsLoadPauseFrames = 1;
}

//-----------------------------------------------------------------------------
// Purpose: Validates the user has a cdkey in the registry
//-----------------------------------------------------------------------------
void CGameUI::ValidateCDKey() {}

//-----------------------------------------------------------------------------
// Purpose: Finds which directory the platform resides in
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CGameUI::FindPlatformDirectory( char *platformDir, int bufferSize )
{
	platformDir[0] = '\0';

	if ( platformDir[0] == '\0' )
	{
		// we're not under steam, so setup using path relative to game
		if ( ::GetModuleFileName( (HINSTANCE)GetModuleHandle( NULL ), platformDir, bufferSize ) )
		{
			char *lastslash = strrchr( platformDir, '\\' ); // this should be just before the filename
			if ( lastslash )
			{
				*lastslash = 0;
				Q_strncat( platformDir, "\\platform\\", bufferSize, COPY_ALL_CHARACTERS );
				return true;
			}
		}

		Error( "Unable to determine platform directory\n" );
		return false;
	}

	return ( platformDir[0] != 0 );
}

//-----------------------------------------------------------------------------
// Purpose: Called to Shutdown the game UI system
//-----------------------------------------------------------------------------
void CGameUI::Shutdown()
{
	// VideoPanel's FFmpeg materials belong to this client DLL. Dispose the
	// panels before shutting down their shared decoding service.
	extern void VGui_ClearVideoPanels();
	VGui_ClearVideoPanels();
	BackgroundMovie_Shutdown();
	FFmpegVideoServices_Shutdown();
	// notify all the modules of Shutdown
	g_VModuleLoader.ShutdownPlatformModules();

	// unload the modules them from memory
	g_VModuleLoader.UnloadPlatformModules();

	ModInfo().FreeModInfo();

	// release platform mutex
	// close the mutex
	if ( g_hMutex )
	{
		Sys_ReleaseMutex( g_hMutex );
	}
	if ( g_hWaitMutex )
	{
		Sys_ReleaseMutex( g_hWaitMutex );
	}

	steamapicontext->Clear();

	ConVar_Unregister();
	DisconnectTier3Libraries();
	DisconnectTier2Libraries();
	DisconnectTier1Libraries();
}

//-----------------------------------------------------------------------------
// Purpose: just wraps an engine call to activate the gameUI
//-----------------------------------------------------------------------------
void CGameUI::ActivateGameUI()
{
	engine->ExecuteClientCmd( "gameui_activate" );
	if ( !m_bActivatedUI )
		OnGameUIActivated();
}

//-----------------------------------------------------------------------------
// Purpose: just wraps an engine call to hide the gameUI
//-----------------------------------------------------------------------------
void CGameUI::HideGameUI()
{
	engine->ExecuteClientCmd( "gameui_hide" );
	if ( m_bActivatedUI )
		OnGameUIHidden();
}

//-----------------------------------------------------------------------------
// Purpose: Toggle allowing the engine to hide the game UI with the escape key
//-----------------------------------------------------------------------------
void CGameUI::PreventEngineHideGameUI()
{
	engine->ExecuteClientCmd( "gameui_preventescape" );
}

//-----------------------------------------------------------------------------
// Purpose: Toggle allowing the engine to hide the game UI with the escape key
//-----------------------------------------------------------------------------
void CGameUI::AllowEngineHideGameUI()
{
	engine->ExecuteClientCmd( "gameui_allowescape" );
}

//-----------------------------------------------------------------------------
// Purpose: Activate the game UI
//-----------------------------------------------------------------------------
void CGameUI::OnGameUIActivated()
{
	m_bActivatedUI = true;

	if ( g_pGameClientExports )
	{
		g_pGameClientExports->OnGameUIActivated();
	}

	// pause the server in case it is pausable
	if ( IsInLevel() && !engine->IsDrawingLoadingImage() && TryGetUiBaseModPanelClass() &&
	     !TryGetUiBaseModPanelClass()->IsLevelLoading() )
		engine->ClientCmd_Unrestricted( "setpause nomsg" );

	SetSavedThisMenuSession( false );

	UI_BASEMOD_PANEL_CLASS *pBasePanel = EnsureUiBaseModPanelClass();
	if ( !pBasePanel )
	{
		return;
	}

	bool bNeedActivation = true;
	if ( pBasePanel->IsVisible() )
	{
		// Already visible, maybe don't need activation
		if ( !IsInLevel() && IsInBackgroundLevel() )
			bNeedActivation = false;
	}
	if ( bNeedActivation )
	{
		pBasePanel->OnGameUIActivated();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Hides the game ui, in whatever state it's in
//-----------------------------------------------------------------------------
void CGameUI::OnGameUIHidden()
{
	UI_BASEMOD_PANEL_CLASS *pLoadingPanel = TryGetUiBaseModPanelClass();
	if ( pLoadingPanel && pLoadingPanel->IsLevelLoading() )
		return;
	m_bActivatedUI = false;

	if ( g_pGameClientExports )
	{
		g_pGameClientExports->OnGameUIHidden();
	}

	// unpause the game when leaving the UI
	engine->ClientCmd_Unrestricted( "unpause nomsg" );

	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( pBasePanel )
	{
		pBasePanel->OnGameUIHidden();
	}
}

//-----------------------------------------------------------------------------
// Purpose: paints all the vgui elements
//-----------------------------------------------------------------------------
void CGameUI::RunFrame()
{
	int wide, tall;
#if defined( TOOLFRAMEWORK_VGUI_REFACTOR )
	// resize the background panel to the screen size
	vgui::VPANEL clientDllPanel = enginevguifuncs->GetPanel( PANEL_ROOT );

	int x, y;
	vgui::ipanel()->GetPos( clientDllPanel, x, y );
	vgui::ipanel()->GetSize( clientDllPanel, wide, tall );
	staticPanel->SetBounds( x, y, wide, tall );
#else
	vgui::surface()->GetScreenSize( wide, tall );
#endif

	UI_BASEMOD_PANEL_CLASS *pBasePanel = EnsureUiBaseModPanelClass();
	if ( pBasePanel )
	{
		pBasePanel->SetSize( wide, tall );
	}

	// Run frames
	g_VModuleLoader.RunFrame();

	if ( pBasePanel )
	{
		pBasePanel->RunFrame();
	}

	UpdateClientLoadingState();
	if ( ( !pBasePanel || !pBasePanel->IsLevelLoading() ) && enginevguifuncs &&
	     enginevguifuncs->IsGameUIVisible() != m_bActivatedUI )
	{
		if ( enginevguifuncs->IsGameUIVisible() )
			OnGameUIActivated();
		else
			OnGameUIHidden();
	}

	if ( m_bMainMenuBootstrapPending && pBasePanel && !pBasePanel->IsLevelLoading() )
	{
		const bool bShouldActivateMainMenu =
		    ( !engine->IsConnected() || engine->IsLevelMainMenuBackground() );
		if ( bShouldActivateMainMenu )
		{
			OnGameUIActivated();
			if ( pBasePanel )
			{
				pBasePanel->OpenFrontScreen();
			}
			m_bMainMenuBootstrapPending = false;
		}

		else if ( m_bActivatedUI )
		{
			m_bMainMenuBootstrapPending = false;
		}
	}

	// Play the start-up music the first time we run frame
	if ( m_iPlayGameStartupSound > 0 )
	{
		m_iPlayGameStartupSound--;
		if ( !m_iPlayGameStartupSound )
		{
			PlayGameStartupSound();
		}
	}

	if ( m_bTryingToLoadFriends && m_iFriendsLoadPauseFrames-- < 1 && g_hMutex && g_hWaitMutex )
	{
		// try and load Steam platform files
		unsigned int waitResult = Sys_WaitForSingleObject( g_hMutex, 0 );
		if ( waitResult == SYS_WAIT_OBJECT_0 || waitResult == SYS_WAIT_ABANDONED )
		{
			// we got the mutex, so load Friends/Serverbrowser
			// clear the loading flag
			m_bTryingToLoadFriends = false;
			g_VModuleLoader.LoadPlatformModules( &m_GameFactory, 1, false );

			// release the wait mutex
			Sys_ReleaseMutex( g_hWaitMutex );

			// notify the game of our game name
			const char *fullGamePath = engine->GetGameDirectory();
			const char *pathSep = strrchr( fullGamePath, '/' );
			if ( !pathSep )
			{
				pathSep = strrchr( fullGamePath, '\\' );
			}
			if ( pathSep )
			{
				KeyValues *pKV = new KeyValues( "ActiveGameName" );
				pKV->SetString( "name", pathSep + 1 );
				pKV->SetInt( "appid", engine->GetAppID() );
				KeyValues *modinfo = new KeyValues( "ModInfo" );
				if ( modinfo->LoadFromFile( g_pFullFileSystem, "gameinfo.txt" ) )
				{
					pKV->SetString( "game", modinfo->GetString( "game", "" ) );
				}
				modinfo->deleteThis();

				g_VModuleLoader.PostMessageToAllModules( pKV );
			}

			// notify the ui of a game connect if we're already in a game
			if ( m_iGameIP )
			{
				SendConnectedToGameMessage();
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Called when the game connects to a server
//-----------------------------------------------------------------------------
void CGameUI::OLD_OnConnectToServer( const char *game, int IP, int port )
{
	// Nobody should use this anymore because the query port and the connection port can be different.
	// Use OnConnectToServer2 instead.
	Assert( false );
	OnConnectToServer2( game, IP, port, port );
}

//-----------------------------------------------------------------------------
// Purpose: Called when the game connects to a server
//-----------------------------------------------------------------------------
void CGameUI::OnConnectToServer2( const char *game, int IP, int connectionPort, int queryPort )
{
	m_iGameIP = IP;
	m_iGameConnectionPort = connectionPort;
	m_iGameQueryPort = queryPort;

	SendConnectedToGameMessage();
}


void CGameUI::SendConnectedToGameMessage()
{
	MEM_ALLOC_CREDIT();
	KeyValues *kv = new KeyValues( "ConnectedToGame" );
	kv->SetInt( "ip", m_iGameIP );
	kv->SetInt( "connectionport", m_iGameConnectionPort );
	kv->SetInt( "queryport", m_iGameQueryPort );

	g_VModuleLoader.PostMessageToAllModules( kv );
}


//-----------------------------------------------------------------------------
// Purpose: Called when the game disconnects from a server
//-----------------------------------------------------------------------------
void CGameUI::OnDisconnectFromServer( uint8 eSteamLoginFailure )
{
	m_iGameIP = 0;
	m_iGameConnectionPort = 0;
	m_iGameQueryPort = 0;

	if ( g_hLoadingBackgroundDialog )
	{
		vgui::ivgui()->PostMessage( g_hLoadingBackgroundDialog, new KeyValues( "DisconnectedFromGame" ),
		                            NULL );
	}

	g_VModuleLoader.PostMessageToAllModules( new KeyValues( "DisconnectedFromGame" ) );

	if ( eSteamLoginFailure == STEAMLOGINFAILURE_NOSTEAMLOGIN )
	{
		if ( g_hLoadingDialog )
		{
			g_hLoadingDialog->DisplayNoSteamConnectionError();
		}
	}

	else if ( eSteamLoginFailure == STEAMLOGINFAILURE_VACBANNED )
	{
		if ( g_hLoadingDialog )
		{
			g_hLoadingDialog->DisplayVACBannedError();
		}
	}

	else if ( eSteamLoginFailure == STEAMLOGINFAILURE_LOGGED_IN_ELSEWHERE )
	{
		if ( g_hLoadingDialog )
		{
			g_hLoadingDialog->DisplayLoggedInElsewhereError();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: activates the loading dialog on level load start
//-----------------------------------------------------------------------------
void CGameUI::UpdateClientLoadingState()
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( !pBasePanel || !engine )
		return;
	// The embedded client UI does not receive the GameUI DLL callbacks.
	const bool bLoading = engine->IsDrawingLoadingImage();
	if ( m_bClientLoadingError )
	{
		if ( !bLoading )
			m_bClientLoadingError = false;
		return;
	}
	if ( bLoading && pBasePanel && !pBasePanel->IsLevelLoading() )
		BeginClientLevelLoading( engine->GetLevelName() );
	if ( pBasePanel && pBasePanel->IsLevelLoading() )
	{
		if ( bLoading )
			m_bClientLoadingSeen = true;
		if ( !bLoading && engine->IsInGame() && ( m_bClientLevelReady || engine->IsPlayingDemo() ) )
			OnLevelLoadingFinished( false, NULL, NULL );
		else if ( !bLoading && !engine->IsConnected() && !engine->IsPlayingDemo() &&
		          Plat_FloatTime() - m_flClientLoadingStart > 15.0 )
			OnLevelLoadingFinished( true, "No se pudo iniciar la carga del mapa.", NULL );
	}
}

void CGameUI::ShowClientLoadingError( const wchar_t *reason )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( !pBasePanel )
		return;
	V_wcsncpy( m_wszClientLoadingError, reason ? reason : L"", sizeof( m_wszClientLoadingError ) );
	m_bClientLoadingError = true;
	if ( pBasePanel->IsLevelLoading() )
		OnLevelLoadingFinished( false, NULL, NULL );
	ActivateGameUI();
	pBasePanel->SetVisible( true );
	pBasePanel->OpenFrontScreen();
	BaseModUI::GenericConfirmation *pDialog =
	    static_cast<BaseModUI::GenericConfirmation *>( pBasePanel->OpenWindow(
	        BaseModUI::WT_GENERICCONFIRMATION, pBasePanel->GetWindow( BaseModUI::WT_MAINMENU ), true ) );
	if ( pDialog )
	{
		BaseModUI::GenericConfirmation::Data_t data;
		data.pWindowTitle = "#L4D360UI_MsgBx_DisconnectedFromServer";
		data.pMessageTextW = m_wszClientLoadingError;
		data.bOkButtonEnabled = true;
		pDialog->SetUsageData( data );
	}
}

void CGameUI::OnLevelLoadingStarted( bool bShowProgressDialog )
{
	BeginClientLevelLoading( engine->GetLevelName(), bShowProgressDialog );
}

void CGameUI::OnLevelLoadingStarted( const char *levelName, bool showProgress )
{
	BeginClientLevelLoading( levelName, showProgress );
}

void CGameUI::BeginClientLevelLoading( const char *levelName, bool bShowProgressDialog )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = EnsureUiBaseModPanelClass();
	if ( !pBasePanel || m_bClientLoadingError )
		return;
	if ( pBasePanel->IsLevelLoading() )
	{
		// The engine opens loading before it knows the destination BSP. LevelInit
		// supplies that name later; refresh the mission rather than keeping default.
		if ( levelName && *levelName )
			pBasePanel->OnLevelLoadingStarted( levelName, bShowProgressDialog );
		return;
	}
	m_bClientLevelReady = false;
	m_bClientLoadingSeen = false;
	m_flClientLoadingStart = Plat_FloatTime();
	m_bMainMenuBootstrapPending = false;
	g_VModuleLoader.PostMessageToAllModules( new KeyValues( "LoadingStarted" ) );

	pBasePanel->OnLevelLoadingStarted( levelName, bShowProgressDialog );
	ActivateGameUI();
	ShowLoadingBackgroundDialog();

	if ( bShowProgressDialog )
	{
		StartProgressBar();
	}

	// Don't play the start game sound if this happens before we get to the first frame
	m_iPlayGameStartupSound = 0;
}

//-----------------------------------------------------------------------------
// Purpose: closes any level load dialog
//-----------------------------------------------------------------------------
void CGameUI::OnLevelLoadingFinished( bool bError, const char *failureReason, const char *extendedReason )
{
	StopProgressBar( bError, failureReason, extendedReason );

	// notify all the modules
	g_VModuleLoader.PostMessageToAllModules( new KeyValues( "LoadingFinished" ) );

	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( pBasePanel && pBasePanel->IsLevelLoading() )
	{
		KeyValues *pEvent = new KeyValues( "LoadingFinished" );
		KeyValues::AutoDelete cleanup( pEvent );
		pEvent->SetInt( "error", bError );
		pEvent->SetString( "reason", failureReason ? failureReason : "" );
		pBasePanel->OnLevelLoadingFinished( pEvent );
	}
	m_bClientLevelReady = false;
	m_bClientLoadingSeen = false;
	HideLoadingBackgroundDialog();
}

//-----------------------------------------------------------------------------
// Purpose: Updates progress bar
// Output : Returns true if screen should be redrawn
//-----------------------------------------------------------------------------
bool CGameUI::UpdateProgressBar( float progress, const char *statusText, bool showDialog )
{
	if ( showDialog && !GetUiBaseModPanelClass().IsLevelLoading() )
		BeginClientLevelLoading( engine->GetLevelName(), true );
	return GetUiBaseModPanelClass().UpdateProgressBar( progress, statusText );
}

/*
//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CGameUI::SetProgressLevelName( const char *levelName )
{
	MEM_ALLOC_CREDIT();
	if ( g_hLoadingBackgroundDialog )
	{
		KeyValues *pKV = new KeyValues( "ProgressLevelName" );
		pKV->SetString( "levelName", levelName );
		vgui::ivgui()->PostMessage( g_hLoadingBackgroundDialog, pKV, NULL );
	}

	if ( g_hLoadingDialog.Get() )
	{
		// TODO: g_hLoadingDialog->SetLevelName( levelName );
	}
}
*/

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CGameUI::StartProgressBar() {}

//-----------------------------------------------------------------------------
// Purpose: returns true if the screen should be updated
//-----------------------------------------------------------------------------
bool CGameUI::ContinueProgressBar( float progressFraction )
{
	// Terror uses the CL4DBasePanel loading window.  The old GameUI
	// CLoadingDialog is never created on that path, so routing progress only
	// through its handle silently discards the engine's updates.
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( pBasePanel && pBasePanel->IsLevelLoading() )
		return pBasePanel->UpdateProgressBar( progressFraction, m_szPreviousStatusText );

	if ( !g_hLoadingDialog.Get() )
		return false;

	g_hLoadingDialog->Activate();
	return g_hLoadingDialog->SetProgressPoint( progressFraction );
}

//-----------------------------------------------------------------------------
// Purpose: stops progress bar, displays error if necessary
//-----------------------------------------------------------------------------
void CGameUI::StopProgressBar( bool bError, const char *failureReason, const char *extendedReason )
{
	if ( !g_hLoadingDialog.Get() )
		return;

	if ( bError )
	{
		// turn the dialog to error display mode
		g_hLoadingDialog->DisplayGenericError( failureReason, extendedReason );
	}
	else
	{
		// close loading dialog
		g_hLoadingDialog->Close();
		g_hLoadingDialog = NULL;
	}
	// should update the background to be in a transition here
}

//-----------------------------------------------------------------------------
// Purpose: sets loading info text
//-----------------------------------------------------------------------------
bool CGameUI::SetProgressBarStatusText( const char *statusText )
{
	if ( !g_hLoadingDialog.Get() )
		return false;

	if ( !statusText )
		return false;

	if ( !stricmp( statusText, m_szPreviousStatusText ) )
		return false;

	g_hLoadingDialog->SetStatusText( statusText );
	Q_strncpy( m_szPreviousStatusText, statusText, sizeof( m_szPreviousStatusText ) );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CGameUI::SetSecondaryProgressBar( float progress /* range [0..1] */ )
{
	if ( !g_hLoadingDialog.Get() )
		return;

	g_hLoadingDialog->SetSecondaryProgress( progress );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CGameUI::SetSecondaryProgressBarText( const char *statusText )
{
	if ( !g_hLoadingDialog.Get() )
		return;

	g_hLoadingDialog->SetSecondaryProgressText( statusText );
}

//-----------------------------------------------------------------------------
// Purpose: Returns prev settings
//-----------------------------------------------------------------------------
bool CGameUI::SetShowProgressText( bool show )
{
	if ( !g_hLoadingDialog.Get() )
		return false;

	return g_hLoadingDialog->SetShowProgressText( show );
}


//-----------------------------------------------------------------------------
// Purpose: returns true if we're currently playing the game
//-----------------------------------------------------------------------------
bool CGameUI::IsInLevel()
{
	if ( !engine )
	{
		return false;
	}

	const char *levelName = engine->GetLevelName();
	if ( levelName && levelName[0] && !engine->IsLevelMainMenuBackground() )
	{
		return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true if we're at the main menu and a background level is loaded
//-----------------------------------------------------------------------------
bool CGameUI::IsInBackgroundLevel()
{
	if ( !engine )
	{
		return false;
	}

	const char *levelName = engine->GetLevelName();
	if ( levelName && levelName[0] && engine->IsLevelMainMenuBackground() )
	{
		return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true if we're in a multiplayer game
//-----------------------------------------------------------------------------
bool CGameUI::IsInMultiplayer()
{
	return ( IsInLevel() && engine->GetMaxClients() > 1 );
}

//-----------------------------------------------------------------------------
// Purpose: returns true if we've saved without closing the menu
//-----------------------------------------------------------------------------
bool CGameUI::HasSavedThisMenuSession()
{
	return m_bHasSavedThisMenuSession;
}

void CGameUI::SetSavedThisMenuSession( bool bState )
{
	m_bHasSavedThisMenuSession = bState;
}

//-----------------------------------------------------------------------------
// Purpose: Makes the loading background dialog visible, if one has been set
//-----------------------------------------------------------------------------
void CGameUI::ShowLoadingBackgroundDialog()
{
	if ( g_hLoadingBackgroundDialog )
	{
		vgui::VPANEL panel = GetUiBaseModPanelClass().GetVPanel();

		vgui::ipanel()->SetParent( g_hLoadingBackgroundDialog, panel );
		vgui::ipanel()->MoveToFront( g_hLoadingBackgroundDialog );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Hides the loading background dialog, if one has been set
//-----------------------------------------------------------------------------
void CGameUI::HideLoadingBackgroundDialog()
{
	if ( g_hLoadingBackgroundDialog )
	{
		if ( engine->IsInGame() )
		{
			vgui::ivgui()->PostMessage( g_hLoadingBackgroundDialog, new KeyValues( "LoadedIntoGame" ), NULL );
		}
		else
		{
			vgui::ipanel()->SetVisible( g_hLoadingBackgroundDialog, false );
			vgui::ipanel()->MoveToBack( g_hLoadingBackgroundDialog );
		}

		vgui::ivgui()->PostMessage( g_hLoadingBackgroundDialog, new KeyValues( "HideAsLoadingPanel" ), NULL );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether a loading background dialog has been set
//-----------------------------------------------------------------------------
bool CGameUI::HasLoadingBackgroundDialog()
{
	return ( NULL != g_hLoadingBackgroundDialog );
}


//-----------------------------------------------------------------------------
void CGameUI::SetProgressOnStart()
{
	m_bOpenProgressOnStart = true;
}


void CGameUI::SetMainMenuOverride( vgui::VPANEL panel )
{
	Msg( "[GAMEUI] SetMainMenuOverride called (panel=%p)\n", panel );
}

void CGameUI::SendMainMenuCommand( const char *pszCommand )
{
	if ( !pszCommand || !pszCommand[0] )
	{
		Warning( "[GAMEUI] SendMainMenuCommand called with empty command\n" );
		return;
	}

	Msg( "[GAMEUI] SendMainMenuCommand: %s\n", pszCommand );
	engine->ClientCmd_Unrestricted( pszCommand );
}

bool CGameUI::IsMainMenuVisible( void )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	if ( !m_bActivatedUI || !pBasePanel || !pBasePanel->IsVisible() )
		return false;
	// The base panel remains visible for pause menus, loading windows and
	// confirmations. Only the front screen represents the actual main menu.
	BaseModUI::CBaseModFrame *pMainMenu = pBasePanel->GetWindow( BaseModUI::WT_MAINMENU );
	return pMainMenu && pMainMenu->IsVisible();
}

CON_COMMAND( gameui_print_state, "Print current GameUI state." )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = TryGetUiBaseModPanelClass();
	Msg( "[GAMEUI] state: activated=%d visible=%d connected=%d inLevel=%d background=%d basepanel=%s\n",
	     GameUI().IsMainMenuVisible() ? 1 : 0, pBasePanel && pBasePanel->IsVisible() ? 1 : 0,
	     engine && engine->IsConnected() ? 1 : 0, GameUI().IsInLevel() ? 1 : 0,
	     GameUI().IsInBackgroundLevel() ? 1 : 0, pBasePanel ? "ready" : "null" );
}


CON_COMMAND( gameui_open_mainmenu_test, "Force open WT_MAINMENU for testing." )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = EnsureUiBaseModPanelClass();
	if ( !pBasePanel )
	{
		Warning( "[GAMEUI] gameui_open_mainmenu_test: base panel unavailable\n" );
		return;
	}

	if ( !GameUI().IsMainMenuVisible() )
	{
		GameUI().OnGameUIActivated();
	}
	pBasePanel->OpenFrontScreen();
	pBasePanel->SetVisible( true );
	pBasePanel->MoveToFront();
	pBasePanel->RequestFocus();

	if ( BaseModUI::CBaseModFrame *pMainMenu = pBasePanel->GetWindow( BaseModUI::WT_MAINMENU ) )
	{
		pMainMenu->SetVisible( true );
		pMainMenu->MoveToFront();
		pMainMenu->Activate();
	}
	Msg( "[GAMEUI] gameui_open_mainmenu_test: opened WT_MAINMENU\n" );
}

CON_COMMAND( gameui_open_all_windows_test, "Open every BaseMod WINDOW_TYPE once for testing." )
{
	UI_BASEMOD_PANEL_CLASS *pBasePanel = EnsureUiBaseModPanelClass();
	if ( !pBasePanel )
	{
		Warning( "[GAMEUI] gameui_open_all_windows_test: base panel unavailable\n" );
		return;
	}

	if ( !GameUI().IsMainMenuVisible() )
	{
		GameUI().OnGameUIActivated();
	}

	static const BaseModUI::WINDOW_TYPE kSupportedWindows[] = { BaseModUI::WT_AUDIO,
	                                                            BaseModUI::WT_AUDIOVIDEO,
	                                                            BaseModUI::WT_GENERICCONFIRMATION,
	                                                            BaseModUI::WT_INGAMEMAINMENU,
	                                                            BaseModUI::WT_INGAMEKICKPLAYERLIST,
	                                                            BaseModUI::WT_VOTEOPTIONS,
	                                                            BaseModUI::WT_KEYBOARDMOUSE,
	                                                            BaseModUI::WT_KEYBOARD,
	                                                            BaseModUI::WT_LOADINGPROGRESSBKGND,
	                                                            BaseModUI::WT_LOADINGPROGRESS,
	                                                            BaseModUI::WT_MAINMENU,
	                                                            BaseModUI::WT_MULTIPLAYER,
	                                                            BaseModUI::WT_OPTIONS,
	                                                            BaseModUI::WT_GENERICWAITSCREEN,
	                                                            BaseModUI::WT_PASSWORDENTRY,
	                                                            BaseModUI::WT_TRANSITIONSCREEN,
	                                                            BaseModUI::WT_VIDEO };

	for ( int i = 0; i < ARRAYSIZE( kSupportedWindows ); ++i )
	{
		pBasePanel->OpenWindow( kSupportedWindows[i], NULL, false );
	}

	Msg( "[GAMEUI] gameui_open_all_windows_test: opened supported windows only (%d)\n",
	     ARRAYSIZE( kSupportedWindows ) );
}

// The engine calls the CS:GO GameUI contract; Terror keeps its own VGUI screens.
void CGameUI::SetProgressLevelName( const char *name )
{
	BeginClientLevelLoading( name );
}

void CGameUI::StartLoadingScreenForCommand( const char *command )
{
	if ( !command || !*command )
		return;
	BeginClientLevelLoading( NULL );
	engine->ClientCmd_Unrestricted( command );
}

void CGameUI::StartLoadingScreenForKeyValues( KeyValues *settings )
{
	if ( !settings )
		return;
	BeginClientLevelLoading( settings->GetString( "map" ) );
	engine->ServerCmdKeyValues( settings );
}

bool CGameUI::UpdateSecondaryProgressBar( float progress, const wchar_t *description )
{
	UI_BASEMOD_PANEL_CLASS *panel = TryGetUiBaseModPanelClass();
	BaseModUI::LoadingProgress *loading =
	    panel
	        ? dynamic_cast<BaseModUI::LoadingProgress *>( panel->GetWindow( BaseModUI::WT_LOADINGPROGRESS ) )
	        : NULL;
	if ( loading )
	{
		loading->SetSecondaryProgress( progress, description );
		return true;
	}
	if ( !g_hLoadingDialog.Get() )
		return false;
	char text[1024];
	g_pVGuiLocalize->ConvertUnicodeToANSI( description ? description : L"", text, sizeof( text ) );
	SetSecondaryProgressBar( progress );
	SetSecondaryProgressBarText( text );
	return true;
}
class CTerrorCommandMessageBox : public vgui::MessageBox
{
	CUtlString m_ok, m_cancel, m_closed;
	int m_slot;
	bool m_handled = false;

  public:
	CTerrorCommandMessageBox( int slot, const char *title, const char *message, vgui::Panel *parent,
	                          bool showOk, bool showCancel, const char *ok, const char *cancel,
	                          const char *closed )
	    : vgui::MessageBox( title, message, parent ), m_ok( ok ? ok : "" ), m_cancel( cancel ? cancel : "" ),
	      m_closed( closed ? closed : "" ), m_slot( slot )
	{
		SetOKButtonVisible( showOk );
		SetCancelButtonVisible( showCancel );
		SetDeleteSelfOnClose( true );
	}

	void OnCommand( const char *command ) OVERRIDE
	{
		if ( !m_handled && ( !Q_stricmp( command, "OnOk" ) || !Q_stricmp( command, "OnCancel" ) ||
		                     !Q_stricmp( command, "Close" ) ) )
		{
			m_handled = true;
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( m_slot >= 0 ? m_slot : GET_ACTIVE_SPLITSCREEN_SLOT() );
			const char *action = !Q_stricmp( command, "OnOk" ) ? m_ok.Get() : m_cancel.Get();
			if ( *action )
				engine->ClientCmd_Unrestricted( action );
			if ( m_closed.Length() )
				engine->ClientCmd_Unrestricted( m_closed.Get() );
		}
		vgui::MessageBox::OnCommand( command );
	}
};
void CGameUI::CreateCommandMsgBox( const char *title, const char *message, bool showOk, bool showCancel,
                                   const char *ok, const char *cancel, const char *closed,
                                   const char *legend )
{
	CreateCommandMsgBoxInSlot( CMB_SLOT_FULL_SCREEN, title, message, showOk, showCancel, ok, cancel, closed,
	                           legend );
}

void CGameUI::CreateCommandMsgBoxInSlot( ECommandMsgBoxSlot slot, const char *title, const char *message,
                                         bool showOk, bool showCancel, const char *ok, const char *cancel,
                                         const char *closed, const char *legend )
{
	if ( slot < CMB_SLOT_FULL_SCREEN || slot >= MAX_SPLITSCREEN_PLAYERS )
		return;
	CTerrorCommandMessageBox *box = new CTerrorCommandMessageBox(
	    slot, title, message, EnsureUiBaseModPanelClass(), showOk, showCancel, ok, cancel, closed );
	box->DoModal();
}

void CGameUI::ShowMessageDialog( const char *message, const char *title )
{
	CreateCommandMsgBox( title, message );
}

void CGameUI::NeedConnectionProblemWaitScreen()
{
	BaseModUI::CUIGameData::Get()->NeedConnectionProblemWaitScreen();
}

void CGameUI::ShowPasswordUI( const char *password )
{
	EnsureUiBaseModPanelClass();
	BaseModUI::CUIGameData::Get()->ShowPasswordUI( password );
}

bool CGameUI::LoadingProgressWantsIsolatedRender( bool contextValid )
{
	return contextValid && TryGetUiBaseModPanelClass() && TryGetUiBaseModPanelClass()->IsLevelLoading();
}

bool CGameUI::IsPlayingFullScreenVideo()
{
	UI_BASEMOD_PANEL_CLASS *panel = TryGetUiBaseModPanelClass();
	vgui::Panel *video = panel ? panel->GetWindow( BaseModUI::WT_VIDEO ) : NULL;
	return video && video->IsVisible();
}

bool CGameUI::IsTransitionEffectEnabled()
{
	UI_BASEMOD_PANEL_CLASS *panel = TryGetUiBaseModPanelClass();
	vgui::Panel *transition = panel ? panel->GetWindow( BaseModUI::WT_TRANSITIONSCREEN ) : NULL;
	return transition && transition->IsVisible();
}

void CGameUI::RestoreTopLevelMenu()
{
	EnsureUiBaseModPanelClass()->OpenFrontScreen();
	ActivateGameUI();
}

// Native client events control the authored VGUI menu's actual sound instance.
void CGameUI::SetBackgroundMusicDesired( bool desired )
{
	BaseModUI::CBaseModPanel *panel = BaseModUI::CBaseModPanel::GetSingletonPtr();
	if ( !panel )
		return;
	if ( desired )
		panel->StartBackgroundMusic( 1.0f );
	else
		panel->ReleaseBackgroundMusic();
}

void CGameUI::ReleaseBackgroundMusic()
{
	SetBackgroundMusicDesired( false );
}

static DWORD CEG_ALLOW_PROPER_TINT = 0xFEA4;
CEG_NOINLINE DWORD InitUiAllowProperTintFlag( void )
{
	CEG_GCV_PRE();
	CEG_ALLOW_PROPER_TINT = CEG_GET_CONSTANT_VALUE( UiAllowProperTintFlag );
	CEG_GCV_POST();

	return CEG_ALLOW_PROPER_TINT;
}
