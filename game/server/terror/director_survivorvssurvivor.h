// Director_SurvivorVsSurvivor.h
// Survivors vs Survivors mode for Terror

#ifndef DIRECTOR_SURVIVORVSSURVIVOR_H
#define DIRECTOR_SURVIVORVSSURVIVOR_H

#include "director.h"

class CDirectorSurvivorVsSurvivor : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorSurvivorVsSurvivor, CDirectorComponent )
public:
	CDirectorSurvivorVsSurvivor();

	bool IsActive( void ) const;
	void OnMapLoadedNonVirtual( void );
	bool OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo );
	bool RestartRoundNonVirtual( void );
	int DrawDebugNonVirtual( int iLine ) const;
	bool NoSurvivorBots( bool *pResult ) const;
	ThreeState_t OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator, panic_event_reason_t reason ) const;
	bool InitiateEndScenarioNonVirtual( void ) const;
	bool ShouldUpdateTeamReadiness( void ) const { return !IsActive(); }
	bool ShouldUseSurvivorBots( void ) const { return !IsActive(); }
	void ResetNonVirtual( void );
	void UpdateNonVirtual( void );
	void OnRoundStartNonVirtual( void );
	void RespawnPlayersNonVirtual( void );
	void JoinNewPlayerNonVirtual( DirectorNewPlayerType_t &data );
	void OnPlayerDeathNonVirtual( CTerrorPlayer *player );
	void OnTeamChangedNonVirtual( CTerrorPlayer *player, int oldTeam );

	int GetLives( int team ) const;
	bool GetSpawnPosition( CTerrorPlayer *player, Vector *position, QAngle *angles ) const;
	bool CanJoin( int team ) const;
	bool IsRoundActive( void ) const { return m_bRoundActive && !m_bRoundFinished; }

private:
	static int GetFactionIndex( int team );
	static const char *GetFactionSpawnName( int index );
	bool FindSpawnPosition( int team, CTerrorPlayer *pPlayer, Vector *pPosition, QAngle *pAngles, EHANDLE *pMarker = NULL ) const;
	static void ConsiderSpawnPosition( int team, CTerrorPlayer *pPlayer, const Vector &vecOrigin, const QAngle &angles, float &flBestDistanceSqr, Vector &vecBest, QAngle &bestAngles );
	void CollectMapSpawnPositions( void );

	int GetCommittedLives( int team, CTerrorPlayer *pIgnore = NULL ) const;
	void QueueRespawn( CTerrorPlayer *pPlayer, float flDelay );

	struct RespawnInfo_t
	{
		CTerrorPlayerHandle hPlayer;
		int iTeam;
		float flReadyTime;
		bool bFadeStarted;
	};
	struct SpawnPosition_t
	{
		Vector vecOrigin;
		QAngle angles;
	};

	CUtlVector< RespawnInfo_t > m_vecRespawns;
	CUtlVector< SpawnPosition_t > m_vecMapSpawnPositions;
	CUtlVector< CTerrorPlayerHandle > m_vecRoundSpawnedPlayers;
	CUtlVector< EHANDLE > m_vecUsedIntroPositions;
	CTerrorPlayerHandle m_hSpawnPlayer;
	Vector m_vecSpawnPosition;
	QAngle m_angSpawnPosition;
	CountdownTimer m_factionGraceTimer;
	bool m_bFactionGraceStarted;
	int m_nFactionLives[2];
	bool m_bRoundActive;
	bool m_bRoundFinished;
	bool m_bSupplyBoxesReady;
};

#endif // DIRECTOR_SURVIVORVSSURVIVOR_H
