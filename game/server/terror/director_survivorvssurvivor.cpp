// Director_SurvivorvsSurvivor.cpp
// PVP manager for Terror

#include "cbase.h"
#include "director_survivorvssurvivor.h"
#include "supplybox.h"
#include "shake.h"
#include "director_session.h"
#include "director_scriptedevents.h"
#include "terrorgamerules.h"
#include "terrorplayer.h"
#include "team.h"
#include "engine/ienginetrace.h"
#include "engine/ivdebugoverlay.h"
#include "fmtstr.h"
#include "playerspawn.h"
#include "survivorposition.h"
#include "terrornav.h"
#include "mapentities_shared.h"
#include "survivorbot/survivorbot.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar DirectorTransitionTimeout;
extern ConVar DirectorNoMobs;
extern ConVar DirectorNoSpecials;
extern ConVar DirectorNoBosses;
extern void AddDebugTextLine( float x, float y, int line, const char *text, int r, int g, int b, int a, float deltaT );

// Survivors vs Survivors mode
static ConVar svs_team_lives( "svs_team_lives", "20", FCVAR_NOTIFY, "Total lives per SvS faction", true, 4, true, 255 );
static ConVar svs_respawn_delay( "svs_respawn_delay", "12", FCVAR_NOTIFY, "SvS respawn delay in seconds", true, 0, true, 120 );
static ConVar svs_round_restart_delay( "svs_round_restart_delay", "8", FCVAR_NOTIFY, "SvS round restart delay in seconds", true, 1, true, 120 );
static ConVar svs_round_duration( "svs_round_duration", "600", FCVAR_NOTIFY, "SvS time limit in seconds", true, 30, true, 3600 );
static const int SVS_TEAM_SIZE = 4;

//--------------------------------------------------------------------------------------------------------
static void AddSvSSurvivorBot( int team )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if ( !TheDirector || !CTerrorGameRules::IsSurvivorsVsSurvivorsMode() )
	{
		Msg( "SvS bots can only be added to an active Survivors vs Survivors map.\n" );
		return;
	}

	const char *pszFaction = team == TEAM_SURVIVOR2 ? "Blue" : "Red";
	if ( !TheDirector->GetSurvivorVsSurvivorMode()->CanJoin( team ) )
	{
		Msg( "SvS: %s cannot take another player this round.\n", pszFaction );
		return;
	}

	SurvivorBot *pBot = NextBotCreatePlayerBot< SurvivorBot >( pszFaction );
	if ( !pBot )
		return;

	if ( !pBot->HandleCommand_JoinTeam( team ) )
	{
		engine->ServerCommand( CFmtStr( "kickid %d\n", pBot->GetUserID() ) );
		Msg( "SvS: failed to join %s.\n", pszFaction );
		return;
	}

	Msg( "SvS: added %s bot (userid %d) to %s.\n", pBot->GetPlayerName(), pBot->GetUserID(), pszFaction );
	if ( !TheDirector->IsAllBotGame() )
		Msg( "SvS: each faction needs a human player unless sb_all_bot_game is enabled.\n" );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( svs_addred, "Add a Survivor NextBot to the red SvS faction", FCVAR_CHEAT )
{
	AddSvSSurvivorBot( TEAM_SURVIVOR1 );
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( svs_addblue, "Add a Survivor NextBot to the blue SvS faction", FCVAR_CHEAT )
{
	AddSvSSurvivorBot( TEAM_SURVIVOR2 );
}

//--------------------------------------------------------------------------------------------------------
int CDirectorSurvivorVsSurvivor::GetFactionIndex( int team )
{
	return team == TEAM_SURVIVOR ? 0 : ( team == TEAM_SURVIVOR2 ? 1 : -1 );
}

//--------------------------------------------------------------------------------------------------------
const char *CDirectorSurvivorVsSurvivor::GetFactionSpawnName( int index )
{
	return index == 0 ? "svs_team1_spawn" : "svs_team2_spawn";
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::ConsiderSpawnPosition( int team, CTerrorPlayer *pPlayer, const Vector &vecOrigin, const QAngle &angles, float &flBestDistanceSqr, Vector &vecBest, QAngle &bestAngles )
{
	const Vector vecStart = vecOrigin + Vector( 0, 0, 16 );
	if ( !vecStart.IsValid() || enginetrace->PointOutsideWorld( vecStart ) )
		return;

	trace_t ground;
	UTIL_TraceHull( vecStart, vecStart - Vector( 0, 0, 144 ), VEC_HULL_MIN, VEC_HULL_MAX, MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &ground );
	if ( ground.startsolid || ground.allsolid || ground.fraction >= 1.0f || ground.plane.normal.z < 0.7f )
		return;

	const Vector vecSpot = ground.endpos + Vector( 0, 0, 1 );
	trace_t clear;
	UTIL_TraceHull( vecSpot, vecSpot, VEC_HULL_MIN, VEC_HULL_MAX, MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &clear );
	if ( clear.startsolid || clear.allsolid || enginetrace->PointOutsideWorld( vecSpot ) )
		return;

	float flEnemyDistanceSqr = 4096.0f * 4096.0f;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *pOther = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pOther || pOther == pPlayer || !pOther->IsConnected() || !pOther->IsAlive() )
			continue;

		const float flDistanceSqr = ( pOther->GetAbsOrigin() - vecSpot ).LengthSqr();
		if ( flDistanceSqr < 48.0f * 48.0f )
			return;

		if ( GetFactionIndex( pOther->GetTeamNumber() ) >= 0 && pOther->GetTeamNumber() != team )
			flEnemyDistanceSqr = MIN( flEnemyDistanceSqr, flDistanceSqr );
	}

	// Enemy separation is a preference, not a requirement on small maps.
	// The hull and player overlap tests are never relaxed.
	if ( flEnemyDistanceSqr > flBestDistanceSqr )
	{
		flBestDistanceSqr = flEnemyDistanceSqr;
		vecBest = vecSpot;
		bestAngles = angles;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::FindSpawnPosition( int team, CTerrorPlayer *pPlayer, Vector *pPosition, QAngle *pAngles, EHANDLE *pMarker ) const
{
	if ( pMarker )
		*pMarker = NULL;
	const int iFaction = GetFactionIndex( team );
	if ( iFaction < 0 )
		return false;

	const float flPreferredDistanceSqr = 256.0f * 256.0f;
	float flBestDistanceSqr = -1.0f;
	Vector vecBest( vec3_origin );
	QAngle bestAngles( vec3_angle );

	// A mapper's faction-specific start always wins over generic positions.
	// Reservoir sampling selects uniformly among physically usable points.
	// Prefer a fresh intro slot for a player's first spawn this round.
	const char *pszFactionClass = iFaction == 0 ? "info_survivor1_start" : "info_survivor2_start";
	const char *pszOpposingClass = iFaction == 0 ? "info_survivor2_start" : "info_survivor1_start";
	const bool bFirstSpawn = pPlayer && !m_vecRoundSpawnedPlayers.HasElement( CTerrorPlayerHandle( pPlayer ) );
	for ( int pass = bFirstSpawn ? 0 : 1; pass < 2; ++pass )
	{
		CBaseEntity *pPoint = NULL;
		EHANDLE hSelected;
		int nValid = 0;
		while ( ( pPoint = gEntList.FindEntityByClassname( pPoint, pszFactionClass ) ) != NULL )
		{
			if ( pass == 0 && m_vecUsedIntroPositions.HasElement( EHANDLE( pPoint ) ) )
				continue;
			float flDistanceSqr = -1.0f;
			Vector vecCandidate;
			QAngle candidateAngles;
			ConsiderSpawnPosition( team, pPlayer, pPoint->GetAbsOrigin(), pPoint->GetAbsAngles(), flDistanceSqr, vecCandidate, candidateAngles );
			if ( flDistanceSqr >= 0.0f && RandomInt( 1, ++nValid ) == 1 )
			{
				hSelected = pPoint;
				vecBest = vecCandidate;
				bestAngles = candidateAngles;
			}
		}
		if ( hSelected.Get() )
		{
			if ( pPosition ) *pPosition = vecBest;
			if ( pAngles ) *pAngles = bestAngles;
			if ( pMarker ) *pMarker = hSelected;
			return true;
		}
	}

	// Authored faction points are optional. Existing arena points also work
	// on any map which defines them; there is no map-name dependency.
	const char *pszNames[] = { GetFactionSpawnName( iFaction ), iFaction == 0 ? "scavenge_position*" : "survival_spawnpoints" };
	for ( int i = 0; i < ARRAYSIZE( pszNames ) && flBestDistanceSqr < flPreferredDistanceSqr; ++i )
	{
		CBaseEntity *pPoint = NULL;
		while ( ( pPoint = gEntList.FindEntityByName( pPoint, pszNames[i] ) ) != NULL )
		{
			if ( FClassnameIs( pPoint, pszOpposingClass ) )
				continue;
			ConsiderSpawnPosition( team, pPlayer, pPoint->GetAbsOrigin(), pPoint->GetAbsAngles(), flBestDistanceSqr, vecBest, bestAngles );
		}
	}

	// Use the ordinary survivor and player starts, regardless of the map's
	// game-mode tag. Some campaign intro positions are map templates.
	Vector vecAnchor( vec3_origin );
	QAngle anchorAngles( vec3_angle );
	bool bHaveAnchor = false;
	const char *pszClasses[] = { "info_survivor_position", "info_player_start", "info_player_counterterrorist", "info_player_terrorist" };
	for ( int i = 0; i < ARRAYSIZE( pszClasses ) && flBestDistanceSqr < flPreferredDistanceSqr; ++i )
	{
		CBaseEntity *pPoint = NULL;
		while ( ( pPoint = gEntList.FindEntityByClassname( pPoint, pszClasses[i] ) ) != NULL )
		{
			if ( !bHaveAnchor )
			{
				vecAnchor = pPoint->GetAbsOrigin();
				anchorAngles = pPoint->GetAbsAngles();
				bHaveAnchor = true;
			}
			ConsiderSpawnPosition( team, pPlayer, pPoint->GetAbsOrigin(), pPoint->GetAbsAngles(), flBestDistanceSqr, vecBest, bestAngles );
		}
	}

	for ( int i = 0; i < m_vecMapSpawnPositions.Count() && flBestDistanceSqr < flPreferredDistanceSqr; ++i )
	{
		const SpawnPosition_t &point = m_vecMapSpawnPositions[i];
		if ( !bHaveAnchor )
		{
			vecAnchor = point.vecOrigin;
			anchorAngles = point.angles;
			bHaveAnchor = true;
		}
		ConsiderSpawnPosition( team, pPlayer, point.vecOrigin, point.angles, flBestDistanceSqr, vecBest, bestAngles );
	}

	// Native checkpoint/player-start/nav selection supplies the anchor when
	// a map does not have a usable live or BSP-authored point.
	if ( flBestDistanceSqr < flPreferredDistanceSqr )
	{
		Vector vecNative;
		QAngle nativeAngles;
		if ( GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &vecNative, &nativeAngles ) )
		{
			vecAnchor = vecNative;
			anchorAngles = nativeAngles;
			bHaveAnchor = true;
			ConsiderSpawnPosition( team, pPlayer, vecNative, nativeAngles, flBestDistanceSqr, vecBest, bestAngles );
		}
	}

	// Expand around the start to fit both factions even when a map only has
	// four survivor markers (or one info_player_start).
	if ( bHaveAnchor && flBestDistanceSqr < flPreferredDistanceSqr )
	{
		for ( int nRadius = 64; nRadius <= 384 && flBestDistanceSqr < flPreferredDistanceSqr; nRadius += 64 )
		{
			for ( int i = 0; i < 8; ++i )
			{
				const float flYaw = (float)i * 45.0f;
				Vector vecDirection;
				AngleVectors( QAngle( 0, flYaw, 0 ), &vecDirection );
				const Vector vecCandidate = vecAnchor + vecDirection * (float)nRadius;
				// A hull sweep along the floor keeps local offsets from crossing
				// the walls of a small room or spawning outside the playable area.
				trace_t path;
				const Vector vecLift( 0, 0, 8 );
				UTIL_TraceHull( vecAnchor + vecLift, vecCandidate + vecLift, VEC_HULL_MIN, VEC_HULL_MAX, MASK_PLAYERSOLID_BRUSHONLY, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &path );
				if ( path.startsolid || path.allsolid || path.fraction < 1.0f )
					continue;
				ConsiderSpawnPosition( team, pPlayer, vecCandidate, anchorAngles, flBestDistanceSqr, vecBest, bestAngles );
			}
		}
	}

	// Prefer nav areas near the initial spawn. Only search the rest of the
	// map if no clear point exists in the start region.
	for ( int nPass = 0; nPass < 2 && flBestDistanceSqr < flPreferredDistanceSqr; ++nPass )
	{
		if ( nPass == 1 && flBestDistanceSqr >= 0.0f )
			break;

		FOR_EACH_VEC( TheNavAreas, i )
		{
			TerrorNavArea *pArea = static_cast< TerrorNavArea * >( TheNavAreas[i] );
			if ( !pArea || pArea->HasAttributes( NAV_MESH_CROUCH | NAV_MESH_JUMP | NAV_MESH_CLIFF | TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_PLAYERCLIP ) || pArea->IsBlocked( TEAM_ANY ) )
				continue;
			const Vector &vecCenter = pArea->GetCenter();
			if ( nPass == 0 && bHaveAnchor && ( vecCenter - vecAnchor ).LengthSqr() > 1024.0f * 1024.0f )
				continue;

			ConsiderSpawnPosition( team, pPlayer, vecCenter, anchorAngles, flBestDistanceSqr, vecBest, bestAngles );
			if ( flBestDistanceSqr >= flPreferredDistanceSqr )
				break;
		}
	}

	if ( flBestDistanceSqr < 0.0f )
		return false;

	if ( pPosition )
		*pPosition = vecBest;
	if ( pAngles )
		*pAngles = bestAngles;
	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::CollectMapSpawnPositions( void )
{
	m_vecMapSpawnPositions.RemoveAll();

	// Read the map's original entity lump, without spawning anything. Point
	// templates may have consumed their info_survivor_position entities.
	const char *pMapData = engine->GetMapEntitiesString();
	char szToken[MAPKEY_MAXLENGTH];
	for ( ; pMapData; pMapData = MapEntity_SkipToNextEntity( pMapData, szToken ) )
	{
		pMapData = MapEntity_ParseToken( pMapData, szToken );
		if ( !pMapData || !FStrEq( szToken, "{" ) )
			break;

		if ( !MapEntity_ExtractValue( pMapData, "classname", szToken ) )
			continue;
		if ( !FStrEq( szToken, "info_survivor_position" ) &&
			 !FStrEq( szToken, "info_player_start" ) &&
			 !FStrEq( szToken, "info_player_counterterrorist" ) &&
			 !FStrEq( szToken, "info_player_terrorist" ) )
			continue;

		if ( !MapEntity_ExtractValue( pMapData, "origin", szToken ) )
			continue;
		SpawnPosition_t point;
		UTIL_StringToVector( point.vecOrigin.Base(), szToken );
		point.angles = vec3_angle;
		if ( MapEntity_ExtractValue( pMapData, "angles", szToken ) )
			UTIL_StringToFloatArray( point.angles.Base(), 3, szToken );
		if ( point.vecOrigin.IsValid() && point.angles.IsValid() )
			m_vecMapSpawnPositions.AddToTail( point );
	}
}

//--------------------------------------------------------------------------------------------------------
CDirectorSurvivorVsSurvivor::CDirectorSurvivorVsSurvivor()
{
	m_nFactionLives[0] = 0;
	m_nFactionLives[1] = 0;
	m_bRoundActive = false;
	m_bRoundFinished = false;
	m_bSupplyBoxesReady = false;
	m_bFactionGraceStarted = false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::NoSurvivorBots( bool *pResult ) const
{
	if ( !IsActive() )
		return false;

	*pResult = true;
	return true;
}

//--------------------------------------------------------------------------------------------------------
ThreeState_t CDirectorSurvivorVsSurvivor::OnMapInvokedPanicEventNonVirtual( CBasePlayer *pPlayerActivator, panic_event_reason_t reason ) const
{
	if ( !IsActive() )
		return TRS_NONE;

	// Explicit panic events are distinct from autonomous mob rushes.
	if ( GetOuter()->GetCommonInfectedLimit() <= 0 &&
		 ( reason != PANIC_EVENT_SCRIPTED || ( DirectorNoSpecials.GetBool() && DirectorNoBosses.GetBool() ) ) )
		return TRS_FALSE;

	return TRS_NONE;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::InitiateEndScenarioNonVirtual( void ) const
{
	// Only our faction-elimination check may declare an SvS winner.
	return IsActive();
}

//--------------------------------------------------------------------------------------------------------
int CDirectorSurvivorVsSurvivor::GetLives( int team ) const
{
	const int index = GetFactionIndex( team );
	return index < 0 ? 0 : m_nFactionLives[index];
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::GetSpawnPosition( CTerrorPlayer *player, Vector *position, QAngle *angles ) const
{
	if ( !player )
		return false;

	// GameRules asks again during RoundRespawn. Use the same validated point
	// rather than rotating through native positions a second time.
	if ( m_hSpawnPlayer.Get() == player )
	{
		if ( position )
			*position = m_vecSpawnPosition;
		if ( angles )
			*angles = m_angSpawnPosition;
		return true;
	}

	return FindSpawnPosition( player->GetTeamNumber(), player, position, angles );
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::CanJoin( int team ) const
{
	const int index = GetFactionIndex( team );
	CTeam *faction = index >= 0 ? GetGlobalTeam( team ) : NULL;
	if ( index < 0 || m_bRoundFinished || m_nFactionLives[index] <= 0 ||
		!faction || faction->GetNumPlayers() >= SVS_TEAM_SIZE )
		return false;

	const int committed = GetCommittedLives( team );
	return committed < m_nFactionLives[index];
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::ResetNonVirtual( void )
{
	m_vecRespawns.RemoveAll();
	m_vecRoundSpawnedPlayers.RemoveAll();
	m_vecUsedIntroPositions.RemoveAll();
	m_hSpawnPlayer = NULL;
	m_factionGraceTimer.Invalidate();
	m_bFactionGraceStarted = false;
	m_bRoundActive = false;
	m_bRoundFinished = false;
	m_bSupplyBoxesReady = false;
	m_nFactionLives[0] = svs_team_lives.GetInt();
	m_nFactionLives[1] = svs_team_lives.GetInt();
	if ( IsActive() && TerrorGameRules() )
	{
		TerrorGameRules()->SetSvSLives( TEAM_SURVIVOR, m_nFactionLives[0] );
		TerrorGameRules()->SetSvSLives( TEAM_SURVIVOR2, m_nFactionLives[1] );
		TerrorGameRules()->SetSvSWinner( TEAM_UNASSIGNED );
		TerrorGameRules()->SetSvSRoundEndTime( 0.0f );
		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *p = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( p ) { p->m_iSvSFactionSwitches = 0; p->m_iSvSPoints = 0; p->m_flSvSRespawnTime = 0.0f; p->m_iSvSMusicStage = -1; }
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::OnPlayerDeathNonVirtual( CTerrorPlayer *player )
{
	const int team = player->GetTeamNumber();
	const int index = GetFactionIndex( team );
	if ( index < 0 || m_bRoundFinished || m_nFactionLives[index] <= 0 )
		return;

	for ( int i = 0; i < m_vecRespawns.Count(); ++i )
	{
		if ( m_vecRespawns[i].hPlayer.Get() == player )
			return;
	}

	if ( m_bRoundActive )
	{
		--m_nFactionLives[index];
		TerrorGameRules()->SetSvSLives( team, m_nFactionLives[index] );
	}

	// Remaining lives include living teammates and already reserved respawns.
	const int committed = GetCommittedLives( team, player );
	if ( committed < m_nFactionLives[index] )
	{
		// Human countdown begins after the corpse camera and observer reveal.
		const float delay = player->IsBot() ? svs_respawn_delay.GetFloat() : SVS_DEATH_HUD_TIME + MAX( 2.0f, svs_respawn_delay.GetFloat() );
		QueueRespawn( player, delay );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::UpdateNonVirtual( void )
{
	if ( !GetSessionManager()->UpdateSession() )
		return;

	if ( GetOuter()->m_scenarioRestartTimer.HasStarted() )
	{
		if ( GetOuter()->m_scenarioRestartTimer.IsElapsed() )
		{
			RestartRoundNonVirtual();
		}
		return;
	}
	if ( GetOuter()->CheckConvarForcedRestart() || m_bRoundFinished )
		return;

	int nPlayers[2] = { 0, 0 };
	int nHumans[2] = { 0, 0 };
	bool bHaveLivingPlayer = false;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || !pPlayer->IsConnected() )
			continue;

		const int iFaction = GetFactionIndex( pPlayer->GetTeamNumber() );
		if ( iFaction < 0 )
			continue;

		++nPlayers[iFaction];
		if ( !pPlayer->IsBot() )
			++nHumans[iFaction];
		bHaveLivingPlayer |= pPlayer->IsAlive();
	}

	const bool bAllowAllBots = GetOuter()->IsAllBotGame();
	const bool bBothHaveHumans = nHumans[0] > 0 && nHumans[1] > 0;
	const bool bTeamsReady = bAllowAllBots ? nPlayers[0] > 0 && nPlayers[1] > 0 : bBothHaveHumans;
	const bool bHaveHumans = nHumans[0] + nHumans[1] > 0;
	if ( !m_bFactionGraceStarted && !bAllowAllBots && bHaveHumans )
	{
		m_bFactionGraceStarted = true;
		m_factionGraceTimer.Start( MAX( 0.0f, DirectorTransitionTimeout.GetFloat() ) );
	}
	if ( bBothHaveHumans )
		m_factionGraceTimer.Invalidate();

	// A vacancy ends the session without awarding an elimination win.
	if ( !bAllowAllBots && !bBothHaveHumans && ( m_bFactionGraceStarted || m_bRoundActive ) &&
		 ( !bHaveHumans || m_factionGraceTimer.IsElapsed() ) &&
		 m_nFactionLives[0] > 0 && m_nFactionLives[1] > 0 )
	{
		m_bRoundActive = false;
		m_bRoundFinished = true;
		m_vecRespawns.RemoveAll();
		GetOuter()->m_isScenarioActive = false;
		GetOuter()->m_missionRunIDInPlay = -1;
		TerrorGameRules()->SetSvSWinner( TEAM_UNASSIGNED );
		GetOuter()->FinishScenarioExit();
		return;
	}

	m_bRoundActive = bTeamsReady && ( m_bRoundActive || bHaveLivingPlayer );
	if ( m_bRoundActive && TerrorGameRules()->GetSvSRoundEndTime() <= 0.0f )
	{
		TerrorGameRules()->SetSvSRoundEndTime( gpGlobals->curtime + svs_round_duration.GetFloat() );
	}
	if ( m_bRoundActive && !m_bSupplyBoxesReady )
		m_bSupplyBoxesReady = CSupplyBox::PrepareRound();
	const bool bTimeExpired = TerrorGameRules()->GetSvSRoundEndTime() > 0.0f && gpGlobals->curtime >= TerrorGameRules()->GetSvSRoundEndTime();

	for ( int i = m_vecRespawns.Count() - 1; !bTimeExpired && i >= 0; --i )
	{
		CTerrorPlayer *player = m_vecRespawns[i].hPlayer.Get();
		if ( !player || player->GetTeamNumber() != m_vecRespawns[i].iTeam || player->IsAlive() )
		{
			m_vecRespawns.Remove( i );
			continue;
		}
		if ( !player->IsBot() && !m_vecRespawns[i].bFadeStarted && player->GetObserverMode() != OBS_MODE_DEATHCAM &&
			gpGlobals->curtime >= m_vecRespawns[i].flReadyTime - SVS_RESPAWN_FADE_TIME && gpGlobals->curtime < m_vecRespawns[i].flReadyTime )
		{
			color32 black = { 0, 0, 0, 255 };
			UTIL_ScreenFade( player, black, 1.35f, 0.4f, FFADE_OUT | FFADE_PURGE );
			m_vecRespawns[i].bFadeStarted = true;
		}
		if ( ( player->IsBot() && !bAllowAllBots && !bTeamsReady ) || gpGlobals->curtime < m_vecRespawns[i].flReadyTime )
			continue;
		Vector position;
		QAngle angles;
		EHANDLE hMarker;
		if ( !FindSpawnPosition( player->GetTeamNumber(), player, &position, &angles, &hMarker ) )
		{
			// No clear hull right now. Retry without tracing the whole map every tick.
			m_vecRespawns[i].flReadyTime = gpGlobals->curtime + 0.25f;
			player->m_flSvSRespawnTime = m_vecRespawns[i].flReadyTime;
			continue;
		}

		m_hSpawnPlayer = player;
		m_vecSpawnPosition = position;
		m_angSpawnPosition = angles;
		player->RoundRespawn();
		m_hSpawnPlayer = NULL;
		if ( player->IsAlive() )
		{
			m_bRoundActive = bTeamsReady;
			player->m_flSvSRespawnTime = 0.0f;
			if ( !player->IsBot() && m_vecRespawns[i].bFadeStarted )
			{
				color32 black = { 0, 0, 0, 255 };
				UTIL_ScreenFade( player, black, 1.4f, 0.15f, FFADE_IN | FFADE_PURGE );
			}
			m_vecRespawns.Remove( i );
			const CTerrorPlayerHandle hPlayer( player );
			if ( !m_vecRoundSpawnedPlayers.HasElement( hPlayer ) )
			{
				m_vecRoundSpawnedPlayers.AddToTail( hPlayer );
				CSurvivorPosition *pMarker = dynamic_cast< CSurvivorPosition * >( hMarker.Get() );
				if ( pMarker && !m_vecUsedIntroPositions.HasElement( hMarker ) )
				{
					m_vecUsedIntroPositions.AddToTail( hMarker );
					pMarker->FireInitialSpawn( player );
				}
			}
		}
	}

	// Ticket exhaustion is a real match result, including in sb_all_bot_game.
	// A missing human faction is a session timeout, never a fictitious win.
	const bool eliminated1 = m_nFactionLives[0] <= 0;
	const bool eliminated2 = m_nFactionLives[1] <= 0;
	if ( !bTimeExpired && !eliminated1 && !eliminated2 )
	{
		// Drive native Scavenge music from the match clock and remaining tickets.
		if ( m_bRoundActive && TerrorGameRules()->GetSvSRoundEndTime() > 0.0f )
		{
			const float remaining = TerrorGameRules()->GetSvSRoundEndTime() - gpGlobals->curtime;
			const float elapsed = svs_round_duration.GetFloat() - remaining;
			const int tickets = MIN( m_nFactionLives[0], m_nFactionLives[1] );
			const float duration = MAX(1.0f, svs_round_duration.GetFloat());
			const int timeStage = clamp( 1 + (int)(9.0f * elapsed / duration), 1, 10 );
			const float ticketFraction = clamp( (float)tickets / MAX(1,svs_team_lives.GetInt()), 0.0f, 1.0f );
			const int ticketStage = clamp( 1 + (int)(9.0f * (1.0f-ticketFraction)), 1, 10 );
			int stage = elapsed < 4.0f ? 0 : MAX(timeStage,ticketStage);
			if ( remaining <= 20.0f || tickets <= 2 ) stage = 10;
			else if ( remaining <= 60.0f || tickets <= 5 ) stage = MAX(stage,8);
			for ( int i = 1; i <= gpGlobals->maxClients; ++i )
			{
				CTerrorPlayer *p = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
				if ( !p || !p->IsConnected() || p->IsBot() || GetFactionIndex( p->GetTeamNumber() ) < 0 ||
					!p->IsAlive() || p->m_iSvSMusicStage == stage )
					continue;
				p->m_iSvSMusicStage = stage;
				if ( stage == 0 ) p->GetMusic()->OnScavengeRoundStart();
				else p->GetMusic()->OnScavengeLevelChange( stage );
			}
		}
		if ( m_bRoundActive && !IsExternalArtBuild() )
		{
			GetOuter()->UpdateZombieCounts();

			// Retain native infected spawning without the campaign win/exit state machine.
			if ( !DirectorNoMobs.GetBool() && GetOuter()->GetCommonInfectedLimit() > 0 )
			{
				if ( !GetOuter()->m_mobSpawnTimer.HasStarted() )
					GetOuter()->OnMobRushStart();
				if ( !GetScriptedEventManager()->IsPanicEventActive() && GetOuter()->IsMobRushAllowed() && GetScriptedEventManager()->IsMobRushAllowed() )
					GetOuter()->SpawnMobs();
			}

			GetOuter()->UpdateSpecialSpawns();

			if ( GetScriptedEventManager()->IsCustomPanicFinale() )
				GetScriptedEventManager()->UpdateFinale();
			GetScriptedEventManager()->UpdatePanicEvents();
		}
		return;
	}

	const int winner = ( bTimeExpired || eliminated1 == eliminated2 ) ? TEAM_SPECTATOR :
		( eliminated2 ? TEAM_SURVIVOR : TEAM_SURVIVOR2 );
	m_bRoundActive = false;
	m_bRoundFinished = true;
	m_vecRespawns.RemoveAll();
	TerrorGameRules()->SetSvSWinner( winner );
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *p = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !p ) continue;
		p->m_flSvSRespawnTime = 0.0f;
		if ( !p->IsBot() && GetFactionIndex( p->GetTeamNumber() ) >= 0 )
			p->GetMusic()->OnScavengeRoundEnd();
	}
	GetOuter()->m_missionRunIDInPlay = -1;
	GetOuter()->m_scenarioRestartReason = SCENARIO_RESTART;
	const float restartDelay = svs_round_restart_delay.GetFloat();
	GetOuter()->m_scenarioRestartTimer.Start( restartDelay );

	IGameEvent *event = gameeventmanager->CreateEvent( "round_end" );
	if ( event )
	{
		event->SetInt( "winner", winner );
		event->SetInt( "reason", SCENARIO_RESTART );
		event->SetFloat( "time", restartDelay );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::IsActive( void ) const
{
	return CTerrorGameRules::IsSurvivorsVsSurvivorsMode();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::JoinNewPlayerNonVirtual( DirectorNewPlayerType_t &data )
{
	CTeam *team1 = GetGlobalTeam( TEAM_SURVIVOR );
	CTeam *team2 = GetGlobalTeam( TEAM_SURVIVOR2 );
	const int count1 = team1 ? team1->GetNumPlayers() : 0;
	const int count2 = team2 ? team2->GetNumPlayers() : 0;
	const bool canJoin1 = CanJoin( TEAM_SURVIVOR );
	const bool canJoin2 = CanJoin( TEAM_SURVIVOR2 );
	int team = TEAM_SPECTATOR;
	if ( canJoin1 && ( !canJoin2 || count1 <= count2 ) )
		team = TEAM_SURVIVOR;
	else if ( canJoin2 )
		team = TEAM_SURVIVOR2;
	data.player->ChangeTeam( team );
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::RespawnPlayersNonVirtual( void )
{
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( !player )
			continue;
		if ( player->GetTeamNumber() == TEAM_SURVIVOR || player->GetTeamNumber() == TEAM_SURVIVOR2 )
		{
			// Clear old-round positions before selecting either faction's new spawn.
			player->State_Transition( STATE_OBSERVER_MODE );
			QueueRespawn( player, 0.0f );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::OnRoundStartNonVirtual( void )
{
	GetOuter()->Reset();
	++GetOuter()->m_missionRunID;
	GetOuter()->m_missionRunIDInPlay = GetOuter()->m_missionRunID;
	GetOuter()->m_isScenarioActive = true;
	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; ++i )
	{
		GetOuter()->m_inhibitSpawnTimer[i].Invalidate();
	}
	RespawnPlayersNonVirtual();
	GetOuter()->ResetResponseRulesOnRoundStart();
	CTerrorPlayer::OnRoundStart();
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::OnTeamChangedNonVirtual( CTerrorPlayer *player, int oldTeam )
{
	if ( !player || oldTeam == player->GetTeamNumber() )
		return;
	for ( int i = m_vecRespawns.Count() - 1; i >= 0; --i )
	{
		if ( m_vecRespawns[i].hPlayer.Get() == player )
			m_vecRespawns.Remove( i );
	}
	player->m_flSvSRespawnTime = 0.0f;
	const int team = player->GetTeamNumber();
	const int index = GetFactionIndex( team );
	if ( index < 0 || m_bRoundFinished || player->IsAlive() )
		return;

	const int committed = GetCommittedLives( team );
	if ( committed < m_nFactionLives[index] )
	{
		QueueRespawn( player, m_bRoundActive ? svs_respawn_delay.GetFloat() : 0.0f );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::OnMapLoadedNonVirtual( void )
{
	if ( !IsActive() )
		return;

	CollectMapSpawnPositions();
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::OnEndScenarioNonVirtual( EndScenarioGameEventInfo_t *pEventInfo )
{
	if ( !IsActive() )
		return false;

	// The regular elimination path announces its own winner. A forced restart
	// has no winner, never swaps factions, and must not trigger campaign reports.
	m_bRoundFinished = true;
	m_vecRespawns.RemoveAll();
	TerrorGameRules()->SetSvSWinner( TEAM_UNASSIGNED );
	GetOuter()->m_scenarioRestartTimer.Start( 1.0f );
	pEventInfo->winningTeam = TEAM_UNASSIGNED;
	pEventInfo->message = "#L4D_Scenario_Restart";
	pEventInfo->flTime = 1.0f;
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirectorSurvivorVsSurvivor::RestartRoundNonVirtual( void )
{
	if ( !IsActive() )
		return false;

	GetOuter()->m_scenarioRestartTimer.Invalidate();
	TerrorGameRules()->RestartRound();
	return true;
}

//--------------------------------------------------------------------------------------------------------
int CDirectorSurvivorVsSurvivor::DrawDebugNonVirtual( int iLine ) const
{
	if ( !IsActive() )
		return iLine;

	const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;
	CFmtStr msg;
	AddDebugTextLine( 0.01f, 0.0f, iLine++, "SURVIVORS VS SURVIVORS", 255, 255, 255, 255, deltaT );
	msg.sprintf( "  Lives: %d / %d | Respawns pending: %d", m_nFactionLives[0], m_nFactionLives[1], m_vecRespawns.Count() );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	msg.sprintf( "  State: %s", m_bRoundFinished ? "Finished" : ( m_bRoundActive ? "Active" : "Waiting for players" ) );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	if ( m_bFactionGraceStarted && m_factionGraceTimer.HasStarted() && !m_factionGraceTimer.IsElapsed() )
	{
		msg.sprintf( "  Faction join grace: %.1f seconds", m_factionGraceTimer.GetRemainingTime() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}
	return iLine;
}

//--------------------------------------------------------------------------------------------------------
int CDirectorSurvivorVsSurvivor::GetCommittedLives( int team, CTerrorPlayer *pIgnore ) const
{
	int nCommitted = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( pPlayer && pPlayer != pIgnore && pPlayer->IsConnected() && pPlayer->IsAlive() && pPlayer->GetTeamNumber() == team )
		{
			++nCommitted;
		}
	}

	for ( int i = 0; i < m_vecRespawns.Count(); ++i )
	{
		CTerrorPlayer *pPlayer = m_vecRespawns[i].hPlayer.Get();
		if ( m_vecRespawns[i].iTeam == team && pPlayer && pPlayer != pIgnore && pPlayer->GetTeamNumber() == team && !pPlayer->IsAlive() )
		{
			++nCommitted;
		}
	}

	return nCommitted;
}

//--------------------------------------------------------------------------------------------------------
void CDirectorSurvivorVsSurvivor::QueueRespawn( CTerrorPlayer *pPlayer, float flDelay )
{
	for ( int i = 0; i < m_vecRespawns.Count(); ++i )
	{
		if ( m_vecRespawns[i].hPlayer.Get() == pPlayer )
			return;
	}

	RespawnInfo_t info;
	info.hPlayer = pPlayer;
	info.iTeam = pPlayer->GetTeamNumber();
	info.flReadyTime = gpGlobals->curtime + flDelay;
	info.bFadeStarted = false;
	pPlayer->m_flSvSRespawnTime = info.flReadyTime;
	m_vecRespawns.AddToTail( info );
}
