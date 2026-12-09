//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Defines the interface that the GameUI dll exports
//
// $NoKeywords: $
//=============================================================================//

#ifndef GAMEUI_INTERFACE_H
#define GAMEUI_INTERFACE_H
#pragma once

#include "GameUI/IGameUI.h"

#include "vgui_controls/Panel.h"
#include "vgui_controls/PHandle.h"
#include "convar.h"

class IGameClientExports;
class CCommand;

//-----------------------------------------------------------------------------
// Purpose: Implementation of GameUI's exposed interface
//-----------------------------------------------------------------------------
class CGameUI : public IGameUI
{
  public:
	CGameUI();
	~CGameUI();

	virtual void Initialize( CreateInterfaceFn appFactory );
	virtual void Connect( CreateInterfaceFn gameFactory );
	virtual void Start();
	virtual void Shutdown();
	virtual void RunFrame();
	virtual void PostInit();

	// plays the startup mp3 when GameUI starts
	void PlayGameStartupSound();
	void SetBackgroundMusicDesired( bool desired );
	void ReleaseBackgroundMusic();

	// Engine wrappers for activating / hiding the gameUI
	void ActivateGameUI();
	void HideGameUI();

	// Toggle allowing the engine to hide the game UI with the escape key
	void PreventEngineHideGameUI();
	void AllowEngineHideGameUI();

	virtual void SetLoadingBackgroundDialog( vgui::VPANEL panel );

	// notifications
	virtual void OnGameUIActivated();
	virtual void OnGameUIHidden();
	virtual void OLD_OnConnectToServer( const char *game, int IP, int port ); // OLD: use OnConnectToServer2
	virtual void OnConnectToServer2( const char *game, int IP, int connectionPort, int queryPort );
	virtual void OnDisconnectFromServer( uint8 eSteamLoginFailure );
	void OnLevelLoadingStarted( bool bShowProgressDialog );
	void OnLevelLoadingStarted( const char *levelName, bool showProgress ) OVERRIDE;
	virtual void OnLevelLoadingFinished( bool bError, const char *failureReason, const char *extendedReason );
	virtual void OnDisconnectFromServer_OLD( uint8 eSteamLoginFailure, const char *username )
	{
		OnDisconnectFromServer( eSteamLoginFailure );
	}

	// progress
	bool UpdateProgressBar( float progress, const char *statusText, bool showDialog = true ) OVERRIDE;
	bool UpdateSecondaryProgressBar( float progress, const wchar_t *description ) OVERRIDE;
	void SetProgressLevelName( const char *levelName ) OVERRIDE;
	void StartLoadingScreenForCommand( const char *command ) OVERRIDE;
	void StartLoadingScreenForKeyValues( KeyValues *settings ) OVERRIDE;
	void ShowMessageDialog( const char *messageID, const char *titleID ) OVERRIDE;
	void CreateCommandMsgBox( const char *title, const char *message, bool showOk = true,
	                          bool showCancel = false, const char *ok = NULL, const char *cancel = NULL,
	                          const char *closed = NULL, const char *legend = NULL ) OVERRIDE;
	void CreateCommandMsgBoxInSlot( ECommandMsgBoxSlot slot, const char *title, const char *message,
	                                bool showOk = true, bool showCancel = false, const char *ok = NULL,
	                                const char *cancel = NULL, const char *closed = NULL,
	                                const char *legend = NULL ) OVERRIDE;
	void NeedConnectionProblemWaitScreen() OVERRIDE;
	void ShowPasswordUI( const char *current ) OVERRIDE;
	bool LoadingProgressWantsIsolatedRender( bool contextValid ) OVERRIDE;
	bool IsPlayingFullScreenVideo() OVERRIDE;
	bool IsTransitionEffectEnabled() OVERRIDE;
	void RestoreTopLevelMenu() OVERRIDE;
	// Shows progress desc, returns previous setting... (used with custom progress bars )
	virtual bool SetShowProgressText( bool show );

	// Allows the level loading progress to show map-specific info
	virtual void SetProgressOnStart();

	// state
	bool IsInLevel();
	bool IsInBackgroundLevel();
	bool IsInMultiplayer();
	bool HasSavedThisMenuSession();
	void SetSavedThisMenuSession( bool bState );

	void BeginClientLevelLoading( const char *levelName, bool showProgress = true );
	void UpdateClientLoadingState();
	void ShowClientLoadingError( const wchar_t *reason );
	void FinishClientLevelLoading()
	{
		m_bClientLevelReady = true;
	}

	void ShowLoadingBackgroundDialog();
	void HideLoadingBackgroundDialog();
	bool HasLoadingBackgroundDialog();

	// Singleplayer stubbing
	virtual void ShowNewGameDialog( int chapter ) {}

	// Bonus map stubbing
	virtual void BonusMapUnlock( const char *pchFileName = NULL, const char *pchMapName = NULL ) {}
	virtual void BonusMapComplete( const char *pchFileName = NULL, const char *pchMapName = NULL ) {}
	virtual void BonusMapChallengeUpdate( const char *pchFileName, const char *pchMapName,
	                                      const char *pchChallengeName, int iBest )
	{
	}

	virtual void BonusMapChallengeNames( char *pchFileName, char *pchMapName, char *pchChallengeName ) {}
	virtual void BonusMapChallengeObjectives( int &iBronze, int &iSilver, int &iGold ) {}
	virtual void BonusMapDatabaseSave( void ) {}
	virtual int BonusMapNumAdvancedCompleted( void )
	{
		return 0;
	}

	virtual void BonusMapNumMedals( int piNumMedals[3] ) {}

	// X360 stubbing
	virtual bool ValidateStorageDevice( int *pStorageDeviceValidated )
	{
		return false;
	};
	virtual void SessionNotification( const int notification, const int param = 0 ) {}
	virtual void SystemNotification( const int notification ) {}
	virtual void ShowMessageDialog( const uint nType, vgui::Panel *pOwner ) {}
	virtual void UpdatePlayerInfo( uint64 nPlayerId, const char *pName, int nTeam, byte cVoiceState,
	                               int nPlayersNeeded, bool bHost )
	{
	}

	virtual void SessionSearchResult( int searchIdx, void *pHostData, XSESSION_SEARCHRESULT *pResult,
	                                  int ping )
	{
	}

	virtual void OnCreditsFinished( void ) {}

	// Custom mainmenu stubbing
	virtual void SetMainMenuOverride( vgui::VPANEL panel );
	virtual void SendMainMenuCommand( const char *pszCommand );

	// Implement!
	virtual void OnConfirmQuit( void ){};
	virtual bool IsMainMenuVisible( void );

  private:
	void SendConnectedToGameMessage();

	virtual void StartProgressBar();
	virtual bool ContinueProgressBar( float progressFraction );
	virtual void StopProgressBar( bool bError, const char *failureReason, const char *extendedReason = NULL );
	virtual bool SetProgressBarStatusText( const char *statusText );

	//!! these functions currently not implemented
	virtual void SetSecondaryProgressBar( float progress /* range [0..1] */ );
	virtual void SetSecondaryProgressBarText( const char *statusText );

	bool FindPlatformDirectory( char *platformDir, int bufferSize );
	void GetUpdateVersion( char *pszProd, char *pszVer );
	void ValidateCDKey();

	CreateInterfaceFn m_GameFactory;

	bool m_bTryingToLoadFriends : 1;
	bool m_bActivatedUI : 1;
	bool m_bHasSavedThisMenuSession : 1;
	bool m_bOpenProgressOnStart : 1;
	bool m_bMainMenuBootstrapPending : 1;
	bool m_bClientLevelReady : 1;
	bool m_bClientLoadingSeen : 1;
	bool m_bClientLoadingError : 1;
	double m_flClientLoadingStart;
	wchar_t m_wszClientLoadingError[2048];

	int m_iGameIP;
	int m_iGameConnectionPort;
	int m_iGameQueryPort;

	int m_iFriendsLoadPauseFrames;
	int m_iPlayGameStartupSound;

	char m_szPreviousStatusText[128];
	char m_szPlatformDir[MAX_PATH];

	vgui::DHANDLE<class CCDKeyEntryDialog> m_hCDKeyEntryDialog;
};

// Purpose: singleton accessor
extern CGameUI &GameUI();

// expose client interface
extern IGameClientExports *GameClientExports();

#endif // GAMEUI_INTERFACE_H