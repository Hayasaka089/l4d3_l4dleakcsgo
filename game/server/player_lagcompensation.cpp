//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"

#include "player_lagcompensation.h"
#include "usercmd.h"
#include "inetchannelinfo.h"
#include "utllinkedlist.h"
#include "baseanimatingoverlay.h"
#include "tier0/vprof.h"
#include "nextbot.h"
#include "nextbotmanager.h"
#ifdef TERROR
#include "terror/terrorplayer.h"
#include "terror/terrorplayeranimstate.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define LC_NONE				0
#define LC_ALIVE			(1<<0)

#define LC_ORIGIN_CHANGED	(1<<8)
#define LC_ANGLES_CHANGED	(1<<9)
#define LC_SIZE_CHANGED		(1<<10)
#define LC_ANIMATION_CHANGED (1<<11)

#define LAG_COMPENSATION_TELEPORTED_DISTANCE_SQR ( 64.0f * 64.0f )
#define LAG_COMPENSATION_EPS_SQR ( 0.1f * 0.1f )
// Allow 4 units of error ( about 1 / 8 bbox width )
#define LAG_COMPENSATION_ERROR_EPS_SQR ( 4.0f * 4.0f )

ConVar sv_unlag( "sv_unlag", "1", FCVAR_DEVELOPMENTONLY, "Enables player lag compensation" );
ConVar sv_maxunlag( "sv_maxunlag", "1.0", FCVAR_DEVELOPMENTONLY, "Maximum lag compensation in seconds", true, 0.0f, true, 1.0f );
ConVar sv_lagflushbonecache( "sv_lagflushbonecache", "1", FCVAR_DEVELOPMENTONLY, "Flushes entity bone cache on lag compensation" );
ConVar sv_showlagcompensation( "sv_showlagcompensation", "0", FCVAR_CHEAT, "Show lag compensated hitboxes whenever a player is lag compensated." );
ConVar sv_lagcompensationforcerestore( "sv_lagcompensationforcerestore", "1", FCVAR_CHEAT, "Don't test validity of a lag comp restore, just do it.");

ConVar sv_unlag_fixstuck( "sv_unlag_fixstuck", "0", FCVAR_DEVELOPMENTONLY, "Disallow backtracking a player for lag compensation if it will cause them to become stuck" );

ConVar sv_lagpushticks( "sv_lagpushticks", "0", FCVAR_DEVELOPMENTONLY, "Push computed lag compensation amount by this many ticks." );

// Hayasaka890: use the orientation that actually builds the Terror skeleton.
static QAngle LC_GetRenderAngles( CBaseEntity *entity )
{
#ifdef TERROR
	CTerrorPlayer *player = ToTerrorPlayer( entity );
	if ( player && player->GetPlayerAnimState() )
		return player->GetPlayerAnimState()->GetRenderAngles();
#endif
	return entity->GetAbsAngles();
}

static void LC_SetRenderAngles( CBaseEntity *entity, const QAngle &angles )
{
#ifdef TERROR
	CTerrorPlayer *player = ToTerrorPlayer( entity );
	if ( player && player->GetPlayerAnimState() )
		player->GetPlayerAnimState()->SetLagCompensationRenderAngles( angles );
#endif
}

static QAngle LC_LerpAngles( float frac, const QAngle &a, const QAngle &b )
{
	QAngle result;
	for ( int i = 0; i < 3; ++i )
		result[i] = AngleNormalize( a[i] + frac * AngleDiff( b[i], a[i] ) );
	return result;
}

// Hayasaka890: rewind parent transforms before their attached players.
static int LC_ParentDepth( CBaseEntity *entity )
{
	int depth = 0;
	while ( entity && entity->GetMoveParent() && depth < 64 )
	{
		entity = entity->GetMoveParent();
		++depth;
	}
	return depth;
}
static CLagCompensationManager g_LagCompensationManager( "CLagCompensationManager" );
ILagCompensationManager *lagcompensation = &g_LagCompensationManager;


//-----------------------------------------------------------------------------
inline NextBotCombatCharacter *ToNextBotCombatCharacter( INextBot *bot )
{
	if ( bot )
		return bot->GetNextBotCombatCharacter();
	return NULL;
}

class NextBotLagRecordCreator
{
public:
	explicit NextBotLagRecordCreator( CUtlRBTree< CBaseEntity * > &rbEntityList ) :
		m_rbEntityList( rbEntityList )
	{
	}

	bool operator () ( INextBot *bot )
	{
		NextBotCombatCharacter *thisBot = ToNextBotCombatCharacter( bot );
		if ( thisBot != NULL )
		{
			if ( m_rbEntityList.Find( thisBot ) == m_rbEntityList.InvalidIndex() )
			{
				m_rbEntityList.Insert( thisBot );
			}
		}
		return true;
	}
private:
	CUtlRBTree< CBaseEntity * > &m_rbEntityList;
};

//
// Try to take the player from his current origin to vWantedPos.
// If it can't get there, leave the player where he is.
// 

ConVar sv_unlag_debug( "sv_unlag_debug", "0", FCVAR_GAMEDLL | FCVAR_DEVELOPMENTONLY );

float g_flFractionScale = 0.95;


static void LC_SetAbsOrigin( CBaseEntity *entity, const Vector &vecAbsOrigin, bool bFireTriggers )
{
	entity->SetAbsOrigin( vecAbsOrigin );
	if ( bFireTriggers )
	{
		entity->PhysicsTouchTriggers();
	}
}

static void RestoreEntityTo( CBaseEntity *pEntity, const Vector &vWantedPos )
{
	// Try to move to the wanted position from our current position.
	trace_t tr;
	VPROF_BUDGET( "RestoreEntityTo", "CLagCompensationManager" );
	if( sv_lagcompensationforcerestore.GetBool() )
	{
		// We don't have to test for validity.  Just put them back where you found them.
		LC_SetAbsOrigin( pEntity, vWantedPos, true );
	}

	unsigned int mask = IsASurvivorTeam( pEntity->GetTeamNumber() ) ? MASK_SURVIVORSOLID : MASK_ZOMBIESOLID;
	UTIL_TraceEntity( pEntity, vWantedPos, vWantedPos, mask, pEntity, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );
	if ( tr.startsolid || tr.allsolid )
	{
		if ( sv_unlag_debug.GetBool() )
		{
			DevMsg( "RestoreEntityTo could not restore player position for client \"%d\" ( %.1f %.1f %.1f )\n",
					pEntity->entindex(), vWantedPos.x, vWantedPos.y, vWantedPos.z );
		}

		UTIL_TraceEntity( pEntity, pEntity->GetAbsOrigin(), vWantedPos, mask, pEntity, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );
		if ( tr.startsolid || tr.allsolid )
		{
			// In this case, the guy got stuck back wherever we lag compensated him to. Nasty.

			if ( sv_unlag_debug.GetBool() )
				DevMsg( " restore failed entirely\n" );
		}
		else
		{
			// We can get to a valid place, but not all the way back to where we were.
			Vector vPos;
			VectorLerp( pEntity->GetAbsOrigin(), vWantedPos, tr.fraction * g_flFractionScale, vPos );
			LC_SetAbsOrigin( pEntity, vPos, true );

			if ( sv_unlag_debug.GetBool() )
				DevMsg( " restore got most of the way\n" );
		}
	}
	else
	{
		// Cool, the player can go back to whence he came.
		LC_SetAbsOrigin( pEntity, tr.endpos, true );
	}
}

// Mappers can flag certain additional entities to lag compensate, this handles them
void CLagCompensationManager::AddAdditionalEntity( CBaseEntity *pEntity )
{
	EHANDLE eh;
	eh = pEntity;
	if ( m_AdditionalEntities.Find( eh ) == m_AdditionalEntities.InvalidIndex() )
	{
		m_AdditionalEntities.Insert( eh );
	}
}

void CLagCompensationManager::RemoveAdditionalEntity( CBaseEntity *pEntity )
{
	EHANDLE eh;
	eh = pEntity;
	m_AdditionalEntities.Remove( eh );
}

//-----------------------------------------------------------------------------
// Purpose: Called once per frame after all entities have had a chance to think
//-----------------------------------------------------------------------------
void CLagCompensationManager::FrameUpdatePostEntityThink()
{
#ifdef TERROR
	// Hayasaka890: finalize paired animations before capturing history, even with unlag disabled.
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
		if ( player && player->GetPlayerAnimState() )
			player->GetPlayerAnimState()->SynchronizeJockeyRide();
	}
#endif
	if ( (gpGlobals->maxClients <= 1) || !sv_unlag.GetBool() )
	{
		ClearHistory();
		return;
	}
	
	VPROF_BUDGET( "FrameUpdatePostEntityThink", "CLagCompensationManager" );

	// Clear out the invalid entities
	CUtlVector< EHANDLE > invalidList;
	FOR_EACH_MAP( m_CompensatedEntities, i )
	{
		EHANDLE key;
		key = m_CompensatedEntities.Key( i );
		if ( !key.Get() )
		{
			// Note that the EHANDLE is NULL now
			invalidList.AddToTail( key );
			continue;
		}
	}

	// Wipe any deleted entities from the list
	for ( int i = 0; i < invalidList.Count(); ++i )
	{
		int slot = m_CompensatedEntities.Find( invalidList[ i ] );
		Assert( slot != m_CompensatedEntities.InvalidIndex() );
		if ( slot == m_CompensatedEntities.InvalidIndex() )
			continue;

		EntityLagData *ld = m_CompensatedEntities[ slot ];
		delete ld;
		m_CompensatedEntities.RemoveAt( slot );
	}

	CUtlRBTree< CBaseEntity * > rbEntityList( 0, 0, DefLessFunc( CBaseEntity * ) );

	// Add active players
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		if ( !pPlayer )
		{
			continue;
		}

		if ( rbEntityList.Find( pPlayer ) == rbEntityList.InvalidIndex() )
		{
			rbEntityList.Insert( pPlayer );
		}
	}

	// Add Nextbots
	NextBotLagRecordCreator lagRecorder( rbEntityList );
	TheNextBots().ForEachBot(lagRecorder);

	// Add any additional entities
	for ( int i = m_AdditionalEntities.FirstInorder(); i != m_AdditionalEntities.InvalidIndex(); i = m_AdditionalEntities.NextInorder( i ) )
	{
		CBaseEntity *pAddEntity = m_AdditionalEntities[ i ].Get();
		if ( !pAddEntity )
			continue;

		if ( rbEntityList.Find( pAddEntity ) == rbEntityList.InvalidIndex() )
		{
			rbEntityList.Insert( pAddEntity );
		}
	}

	// Now record the actual history information
	for ( int i = rbEntityList.FirstInorder(); i != rbEntityList.InvalidIndex(); i = rbEntityList.NextInorder( i  ) )
	{
		CBaseEntity *pEntity = rbEntityList[ i ];

		EHANDLE eh;
		eh = pEntity;

		int slot = m_CompensatedEntities.Find( eh );
		if ( slot == m_CompensatedEntities.InvalidIndex() )
		{
			EntityLagData *pNewEntry = new EntityLagData();
			slot = m_CompensatedEntities.Insert( eh, pNewEntry );
		}

		EntityLagData *ld = m_CompensatedEntities[ slot ];

		RecordDataIntoTrack( pEntity, &ld->m_LagRecords, true );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Called during gamemovment weapon firing to set up/restore after lag compensation around the bullet traces
//-----------------------------------------------------------------------------
void CLagCompensationManager::StartLagCompensation( CBasePlayer *player, LagCompensationType lagCompensationType, const Vector& weaponPos, const QAngle &weaponAngles, float weaponRange )
{
	Assert(!m_isCurrentlyDoingCompensation);
	m_LagCompensationOrder.RemoveAll();

	// Assume no entities need to be restored
	CUtlVector< EHANDLE > invalidList;
	FOR_EACH_MAP( m_CompensatedEntities, i )
	{
		EntityLagData *ld = m_CompensatedEntities[ i ];
		EHANDLE key;
		key = m_CompensatedEntities.Key( i );
		if ( !key.Get() )
		{
			// Note that the EHANDLE is NULL now
			invalidList.AddToTail( key );
			continue;
		}

		// Clear state
		ld->m_bRestoreEntity = false;
		ld->m_RestoreData.Clear();
		ld->m_ChangeData.Clear();
	}

	// Wipe any deleted entities from the list
	for ( int i = 0; i < invalidList.Count(); ++i )
	{
		int slot = m_CompensatedEntities.Find( invalidList[ i ] );
		Assert( slot != m_CompensatedEntities.InvalidIndex() );
		if ( slot == m_CompensatedEntities.InvalidIndex() )
			continue;

		EntityLagData *ld = m_CompensatedEntities[ slot ];
		delete ld;
		m_CompensatedEntities.RemoveAt( slot );
	}

	m_bNeedToRestore = false;

	m_pCurrentPlayer = player;
	
	if ( !player->m_bLagCompensation		// Player not wanting lag compensation
		 || (gpGlobals->maxClients <= 1)	// no lag compensation in single player
		 || !sv_unlag.GetBool()				// disabled by server admin
		 || player->IsBot() 				// not for bots
		 || player->IsObserver()			// not for spectators
		)
		return;

	const CUserCmd *cmd = player->GetCurrentUserCommand(); 
	if ( !cmd )
	{
		// This can hit if m_hActiveWeapon incorrectly gets set to a weapon not actually owned by the local player 
		// (since lag comp asks for the GetPlayerOwner() which will have m_pCurrentCommand == NULL, 
		//  not the player currently executing a CUserCmd).
		Error( "CLagCompensationManager::StartLagCompensation with NULL CUserCmd!!!\n" );
	}

	// NOTE: Put this here so that it won't show up in single player mode.
	VPROF_BUDGET( "StartLagCompensation", VPROF_BUDGETGROUP_OTHER_NETWORKING );

	m_isCurrentlyDoingCompensation = true;

	// correct is the amount of time we have to correct game time
	float correct = 0.0f;

	// Get true latency
	INetChannelInfo *nci = engine->GetPlayerNetInfo( player->entindex() ); 
	if ( nci )
	{
		// add network latency
		correct+= nci->GetLatency( FLOW_OUTGOING );
	}

	// NOTE:  do these computations in float time, not ticks, to avoid big roundoff error accumulations in the math
	// add view interpolation latency see C_BaseEntity::GetInterpolationAmount()
	correct += player->m_fLerpTime;
	
	// check bounds [0,sv_maxunlag]
	correct = clamp( correct, 0.0f, sv_maxunlag.GetFloat() );

	// correct tick send by player 
	float flTargetTime = TICKS_TO_TIME( cmd->tick_count ) - player->m_fLerpTime;

	// calculate difference between tick sent by player and our latency based tick
	float deltaTime =  correct - ( gpGlobals->curtime - flTargetTime );

	if ( fabs( deltaTime ) > 0.2f )
	{
		// difference between cmd time and latency is too big > 200ms, use time correction based on latency
		// DevMsg("StartLagCompensation: delta too big (%.3f)\n", deltaTime );
		flTargetTime = gpGlobals->curtime - correct;
	}

	flTargetTime += TICKS_TO_TIME( sv_lagpushticks.GetInt() );

	m_lagCompensationType = lagCompensationType;
	m_weaponPos = weaponPos;
	m_weaponAngles = weaponAngles;
	m_weaponRange = weaponRange;

	// Snapshot before moving any parent; use world history for rewind and
	// local transforms for restoration of a still-attached entity.
	CUtlVector<int> depths;
	FOR_EACH_MAP( m_CompensatedEntities, i )
	{
		CBaseEntity *entity = m_CompensatedEntities.Key( i ).Get();
		if ( !entity )
			continue;
		LagRecord &saved = m_CompensatedEntities[i]->m_RestoreData;
		saved.m_vecOrigin = entity->GetAbsOrigin();
		saved.m_vecAngles = entity->GetAbsAngles();
		saved.m_vecLocalOrigin = entity->GetLocalOrigin();
		saved.m_angLocalAngles = entity->GetLocalAngles();
		saved.m_hParent = entity->GetMoveParent();
		saved.m_flSimulationTime = entity->GetSimulationTime();
		const int depth = LC_ParentDepth( entity );
		int at = depths.Count();
		while ( at > 0 && depths[at - 1] > depth )
			--at;
		depths.InsertBefore( at, depth );
		m_LagCompensationOrder.InsertBefore( at, i );
	}

	const CBitVec<MAX_EDICTS> *pEntityTransmitBits = engine->GetEntityTransmitBitsForClient( player->entindex() - 1 );
	FOR_EACH_VEC( m_LagCompensationOrder, order )
	{
		const int i = m_LagCompensationOrder[order];
		EntityLagData *ld = m_CompensatedEntities[ i ];
		if ( ld->m_bRestoreEntity )
			continue;
		EHANDLE key = m_CompensatedEntities.Key( i );
		CBaseEntity *pEntity = key.Get();
		if ( !pEntity )
		{
			// Stale entity in list, fixed up on next time through loop
			continue;
		}

		// Don't lag compensate self
		if ( player == pEntity )
		{
			continue;
		}

		// Custom checks for if things should lag compensate (based on things like what team the entity is associated with).
		if ( !player->WantsLagCompensationOnEntity( pEntity, cmd, pEntityTransmitBits ) )
			continue;

		// Move entity back in time and remember that fact
		ld->m_bRestoreEntity = BacktrackEntity( pEntity, flTargetTime, &ld->m_LagRecords, &ld->m_RestoreData, &ld->m_ChangeData, true );
	}
}

bool CLagCompensationManager::BacktrackEntity( CBaseEntity *entity, float flTargetTime, LagRecordList *track, LagRecord *restore, LagRecord *change, bool wantsAnims )
{
	Vector org, mins, maxs;
	QAngle ang;

	VPROF_BUDGET( "BacktrackEntity", "CLagCompensationManager" );

	// check if we have at least one entry
	if ( track->Count() <= 0 )
		return false;

	// CUtlFixedLinkedList uses pointer-sized indices (node addresses) on x64.
	intp curr = track->Head();

	LagRecord *prevRecord = NULL;
	LagRecord *record = NULL;

	Vector prevOrg = restore->m_vecOrigin;
	
	// Walk context looking for any invalidating event
	while( track->IsValidIndex(curr) )
	{
		// remember last record
		prevRecord = record;

		// get next record
		record = &track->Element( curr );

		if ( !(record->m_fFlags & LC_ALIVE) )
		{
			// entity must be alive, lost track
			return false;
		}

		Vector delta = record->m_vecOrigin - prevOrg;
		if ( delta.LengthSqr() > LAG_COMPENSATION_TELEPORTED_DISTANCE_SQR )
		{
			// lost track, too much difference
			return false;
		}

		// did we find a context smaller than target time ?
		if ( record->m_flSimulationTime <= flTargetTime )
			break; // hurra, stop

		prevOrg = record->m_vecOrigin;

		// go one step back
		curr = track->Next( curr );
	}

	Assert( record );

	if ( !record )
	{
		if ( sv_unlag_debug.GetBool() )
		{
			DevMsg( "No valid positions in history for BacktrackPlayer client ( %d )\n", entity->entindex() );
		}
		return false;
	}

	float frac = 0.0f;
	if ( prevRecord && 
		 (record->m_flSimulationTime < flTargetTime) &&
		 (record->m_flSimulationTime < prevRecord->m_flSimulationTime) && record->m_hParent == prevRecord->m_hParent )
	{
		// we didn't find the exact time but have a valid previous record
		// so interpolate between these two records;

		Assert( prevRecord->m_flSimulationTime > record->m_flSimulationTime );
		Assert( flTargetTime < prevRecord->m_flSimulationTime );

		// calc fraction between both records
		frac = ( flTargetTime - record->m_flSimulationTime ) / 
			( prevRecord->m_flSimulationTime - record->m_flSimulationTime );

		Assert( frac > 0 && frac < 1 ); // should never extrapolate

		ang  = LC_LerpAngles( frac, record->m_vecAngles, prevRecord->m_vecAngles );
		org  = Lerp( frac, record->m_vecOrigin, prevRecord->m_vecOrigin  );
		mins = Lerp( frac, record->m_vecMins, prevRecord->m_vecMins  );
		maxs = Lerp( frac, record->m_vecMaxs, prevRecord->m_vecMaxs );
	}
	else
	{
		// we found the exact record or no other record to interpolate with
		// just copy these values since they are the best we have
		ang  = record->m_vecAngles;
		org  = record->m_vecOrigin;
		mins = record->m_vecMins;
		maxs = record->m_vecMaxs;
	}

	// See if this is still a valid position for us to teleport to
	if ( sv_unlag_fixstuck.GetBool() && !entity->GetMoveParent() )
	{
		// Try to move to the wanted position from our current position.
		trace_t tr;
		unsigned int mask = IsASurvivorTeam( entity->GetTeamNumber() ) ? MASK_SURVIVORSOLID : MASK_ZOMBIESOLID;
		UTIL_TraceEntity( entity, org, org, mask, &tr );
		if ( tr.startsolid || tr.allsolid )
		{
			if ( sv_unlag_debug.GetBool() )
				DevMsg( "WARNING: BackupPlayer trying to back player into a bad position - client %d\n", entity->entindex() );

			CBaseEntity *pHitEntity = tr.m_pEnt;
			// don't lag compensate the current player
			if ( pHitEntity && pHitEntity != entity && pHitEntity != m_pCurrentPlayer && !pHitEntity->GetMoveParent() )	
			{
				// Find it
				EHANDLE eh;
				eh = pHitEntity;

				int slot = m_CompensatedEntities.Find( eh );
				if ( slot != m_CompensatedEntities.InvalidIndex() )
				{
					EntityLagData *ld = m_CompensatedEntities[ slot ];

					// If we haven't backtracked this player, do it now
					// this deliberately ignores WantsLagCompensationOnEntity.
					if ( !ld->m_bRestoreEntity )
					{
						// Temp turn this flag on
						ld->m_bRestoreEntity = true;

						ld->m_bRestoreEntity = BacktrackEntity( pHitEntity, flTargetTime, &ld->m_LagRecords, &ld->m_RestoreData, &ld->m_ChangeData, true );
					}	
				}
			}

			// now trace us back as far as we can go
			unsigned int mask = IsASurvivorTeam( entity->GetTeamNumber() ) ? MASK_SURVIVORSOLID : MASK_ZOMBIESOLID;
			UTIL_TraceEntity( entity, entity->GetAbsOrigin(), org, mask, &tr );

			if ( tr.startsolid || tr.allsolid )
			{
				// Our starting position is bogus

				if ( sv_unlag_debug.GetBool() )
					DevMsg( "Backtrack failed completely, bad starting position\n" );
			}
			else
			{
				// We can get to a valid place, but not all the way to the target
				Vector vPos;
				VectorLerp( entity->GetAbsOrigin(), org, tr.fraction * g_flFractionScale, vPos );
				
				// This is as close as we're going to get
				org = vPos;

				if ( sv_unlag_debug.GetBool() )
					DevMsg( "Backtrack got most of the way\n" );
			}
		}
	}
	
	// See if this represents a change for the entity
	int flags = 0;

	QAngle angdiff = entity->GetAbsAngles() - ang;
	Vector orgdiff = entity->GetAbsOrigin() - org;

	// Pristine transforms were captured before moving any parent.
	if ( angdiff.LengthSqr() > LAG_COMPENSATION_EPS_SQR || restore->m_hParent.Get() )
	{
		flags |= LC_ANGLES_CHANGED;
		entity->SetAbsAngles( ang );
		change->m_vecAngles = entity->GetAbsAngles();
		change->m_angLocalAngles = entity->GetLocalAngles();
	}

	// Use absolute equality here
	if ( ( mins != entity->CollisionProp()->OBBMins() ) ||
		 ( maxs != entity->CollisionProp()->OBBMaxs() ) )
	{
		flags |= LC_SIZE_CHANGED;
		restore->m_vecMins = entity->CollisionProp()->OBBMins();
		restore->m_vecMaxs = entity->CollisionProp()->OBBMaxs();
		entity->CollisionProp()->SetCollisionBounds( mins, maxs );
		change->m_vecMins = mins;
		change->m_vecMaxs = maxs;
	}

	// Note, do origin at end since it causes a relink into the k/d tree
	if ( orgdiff.LengthSqr() > LAG_COMPENSATION_EPS_SQR || restore->m_hParent.Get() )
	{
		flags |= LC_ORIGIN_CHANGED;
		entity->SetAbsOrigin( org );
		change->m_vecOrigin = entity->GetAbsOrigin();
		change->m_vecLocalOrigin = entity->GetLocalOrigin();
	}

	bool skipAnims = false;
	switch (m_lagCompensationType)
	{
	case LAG_COMPENSATE_BOUNDS:
		skipAnims = true;
		break;
	case LAG_COMPENSATE_HITBOXES:
		skipAnims = false;
		break;
	case LAG_COMPENSATE_HITBOXES_ALONG_RAY:
		skipAnims = false;
		{
			Vector forward;
			AngleVectors( m_weaponAngles, &forward );

			const float maxRange = 100.0f;
			float range = DistanceToRay( entity->WorldSpaceCenter(), m_weaponPos, m_weaponPos + forward * m_weaponRange );
			if ( range < 0.0f || range > maxRange )
			{
				skipAnims = true;
			}
		}
		break;
	}

	CBaseAnimating *pAnimating = entity->GetBaseAnimating();
	CStudioHdr *hdr = pAnimating ? pAnimating->GetModelPtr() : NULL;
	if ( !skipAnims && wantsAnims && hdr && hdr->SequencesAvailable() &&
		 record->m_nModelIndex == entity->GetModelIndex() &&
		 record->m_masterSequence >= 0 && record->m_masterSequence < hdr->GetNumSeq() )
	{

		// Sorry for the loss of the optimization for the case of people
		// standing still, but you breathe even on the server.
		// This is quicker than actually comparing all bazillion floats.
		flags |= LC_ANIMATION_CHANGED;
		restore->m_masterSequence = pAnimating->GetSequence();
		restore->m_masterCycle = pAnimating->GetCycle();
		restore->m_nModelIndex = entity->GetModelIndex();
		restore->m_nHitboxSet = pAnimating->GetHitboxSet();
		restore->m_flModelScale = pAnimating->GetModelScale();
		restore->m_angRender = LC_GetRenderAngles( entity );
		const bool sameModel = prevRecord && record->m_nModelIndex == prevRecord->m_nModelIndex &&
			record->m_hParent == prevRecord->m_hParent && record->m_nHitboxSet == prevRecord->m_nHitboxSet;
		const bool blendPose = frac > 0.0f && sameModel;
		const int poses = MIN( hdr->GetNumPoseParameters(), MAXSTUDIOPOSEPARAM );
		for ( int pose = 0; pose < poses; ++pose )
		{
			restore->m_poseParameters[pose] = pAnimating->GetPoseParameterArray()[pose];
			float value = record->m_poseParameters[pose];
			if ( blendPose )
			{
				float delta = prevRecord->m_poseParameters[pose] - value;
				if ( hdr->pPoseParameter( pose ).loop != 0.0f && fabsf( delta ) > 0.5f )
				{
					delta += delta > 0.0f ? -1.0f : 1.0f;
					value += frac * delta;
					value -= floorf( value );
				}
				else
					value += frac * delta;
			}
			pAnimating->SetLagCompensationPoseParameter( pose, value );
			change->m_poseParameters[pose] = value;
		}
		// Model scale changes discretely on a ride transition.
		const float scale = record->m_flModelScale;
		if ( IsFinite( scale ) && scale > 0.0f )
			pAnimating->SetLagCompensationModelScale( scale );
		change->m_flModelScale = pAnimating->GetModelScale();
		if ( record->m_nHitboxSet >= 0 && record->m_nHitboxSet < hdr->numhitboxsets() )
			pAnimating->SetHitboxSet( record->m_nHitboxSet );
		change->m_nHitboxSet = pAnimating->GetHitboxSet();
		change->m_angRender = blendPose ? LC_LerpAngles( frac, record->m_angRender, prevRecord->m_angRender ) : record->m_angRender;
		LC_SetRenderAngles( entity, change->m_angRender );

		bool interpolationAllowed = false;
		if( sameModel && (record->m_masterSequence == prevRecord->m_masterSequence) )
		{
			// If the master state changes, all layers will be invalid too, so don't interp (ya know, interp barely ever happens anyway)
			interpolationAllowed = true;
		}
		
		////////////////////////
		// First do the master settings
		bool interpolatedMasters = false;
		if( frac > 0.0f && interpolationAllowed )
		{
			interpolatedMasters = true;
			pAnimating->SetSequence( Lerp( frac, record->m_masterSequence, prevRecord->m_masterSequence ) );
			pAnimating->SetCycle( Lerp( frac, record->m_masterCycle, prevRecord->m_masterCycle ) );

			if( record->m_masterCycle > prevRecord->m_masterCycle && ( hdr->pSeqdesc( record->m_masterSequence ).flags & STUDIO_LOOPING ) )
			{
				// the older record is higher in frame than the newer, it must have wrapped around from 1 back to 0
				// add one to the newer so it is lerping from .9 to 1.1 instead of .9 to .1, for example.
				float newCycle = Lerp( frac, record->m_masterCycle, prevRecord->m_masterCycle + 1 );
				pAnimating->SetCycle(newCycle < 1 ? newCycle : newCycle - 1 );// and make sure .9 to 1.2 does not end up 1.05
			}
			else
			{
				pAnimating->SetCycle( Lerp( frac, record->m_masterCycle, prevRecord->m_masterCycle ) );
			}
		}
		if( !interpolatedMasters )
		{
			pAnimating->SetSequence(record->m_masterSequence);
			pAnimating->SetCycle(record->m_masterCycle);
		}

		////////////////////////
		// Now do all the layers
		change->m_masterSequence = pAnimating->GetSequence();
		change->m_masterCycle = pAnimating->GetCycle();
		//
		CBaseAnimatingOverlay *pAnimatingOverlay = entity->GetBaseAnimatingOverlay();
		if ( pAnimatingOverlay )
		{
			int layerCount = MIN( pAnimatingOverlay->GetNumAnimOverlays(), MAX_LAYER_RECORDS );
			restore->m_nLayerCount = change->m_nLayerCount = layerCount;
			for( int layerIndex = 0; layerIndex < layerCount; ++layerIndex )
			{
				CAnimationLayer *currentLayer = pAnimatingOverlay->GetAnimOverlay(layerIndex);
				if( currentLayer )
				{
					restore->m_layerRecords[layerIndex].m_cycle = currentLayer->m_flCycle;
					restore->m_layerRecords[layerIndex].m_order = currentLayer->m_nOrder;
					restore->m_layerRecords[layerIndex].m_sequence = currentLayer->m_nSequence;
					restore->m_layerRecords[layerIndex].m_weight = currentLayer->m_flWeight;

					const int historicalSequence = record->m_layerRecords[layerIndex].m_sequence;
					if ( layerIndex >= record->m_nLayerCount || historicalSequence < 0 || historicalSequence >= hdr->GetNumSeq() )
					{
						currentLayer->m_flWeight = 0.0f;
						currentLayer->m_nOrder = MAX_LAYER_RECORDS;
					}
					else
					{
					bool interpolated = false;
					if( (frac > 0.0f) && interpolationAllowed && layerIndex < prevRecord->m_nLayerCount )
					{
						LayerRecord &recordsLayerRecord = record->m_layerRecords[layerIndex];
						LayerRecord &prevRecordsLayerRecord = prevRecord->m_layerRecords[layerIndex];
						if( (recordsLayerRecord.m_order == prevRecordsLayerRecord.m_order)
							&& (recordsLayerRecord.m_sequence == prevRecordsLayerRecord.m_sequence)
							)
						{
							// We can't interpolate across a sequence or order change
							interpolated = true;
							if( recordsLayerRecord.m_cycle > prevRecordsLayerRecord.m_cycle && ( hdr->pSeqdesc( historicalSequence ).flags & STUDIO_LOOPING ) )
							{
								// the older record is higher in frame than the newer, it must have wrapped around from 1 back to 0
								// add one to the newer so it is lerping from .9 to 1.1 instead of .9 to .1, for example.
								float newCycle = Lerp( frac, recordsLayerRecord.m_cycle, prevRecordsLayerRecord.m_cycle + 1 );
								currentLayer->m_flCycle = newCycle < 1 ? newCycle : newCycle - 1;// and make sure .9 to 1.2 does not end up 1.05
							}
							else
							{
								currentLayer->m_flCycle = Lerp( frac, recordsLayerRecord.m_cycle, prevRecordsLayerRecord.m_cycle  );
							}
							currentLayer->m_nOrder = recordsLayerRecord.m_order;
							currentLayer->m_nSequence = recordsLayerRecord.m_sequence;
							currentLayer->m_flWeight = Lerp( frac, recordsLayerRecord.m_weight, prevRecordsLayerRecord.m_weight  );
						}
					}
					if( !interpolated )
					{
						//Either no interp, or interp failed.  Just use record.
						currentLayer->m_flCycle = record->m_layerRecords[layerIndex].m_cycle;
						currentLayer->m_nOrder = record->m_layerRecords[layerIndex].m_order;
						currentLayer->m_nSequence = record->m_layerRecords[layerIndex].m_sequence;
						currentLayer->m_flWeight = record->m_layerRecords[layerIndex].m_weight;
					}
					}
					change->m_layerRecords[layerIndex].m_cycle = currentLayer->m_flCycle;
					change->m_layerRecords[layerIndex].m_order = currentLayer->m_nOrder;
					change->m_layerRecords[layerIndex].m_sequence = currentLayer->m_nSequence;
					change->m_layerRecords[layerIndex].m_weight = currentLayer->m_flWeight;
				}
			}
		}
	}
	
	if ( !flags )
		return false; // we didn't change anything

	if ( entity->GetBaseAnimating() && ( sv_lagflushbonecache.GetBool() || restore->m_hParent.Get() || (flags & LC_ANIMATION_CHANGED) ) )
		entity->GetBaseAnimating()->InvalidateBoneCache();

	/*
	char text[256]; Q_snprintf( text, sizeof(text), "time %.2f", flTargetTime );
	pPlayer->DrawServerHitboxes( 10 );
	NDebugOverlay::Text( org, text, false, 10 );
	if ( skipAnims )
	{
		NDebugOverlay::EntityBounds( pPlayer, 0, 255, 0, 32, 10 );
	}
	else
	{
		NDebugOverlay::EntityBounds( pPlayer, 255, 0, 0, 32, 10 );
	}
	*/

	m_bNeedToRestore = true;  // we changed at least one entity
	restore->m_fFlags = flags; // we need to restore these flags
	change->m_fFlags = flags; // we have changed these flags

	if( sv_showlagcompensation.GetInt() == 1 && entity->GetBaseAnimating() )
	{
		entity->GetBaseAnimating()->DrawServerHitboxes(4, true);
	}

	return true;// Yes, this guy has been backtracked
}


void CLagCompensationManager::FinishLagCompensation( CBasePlayer *player )
{
	VPROF_BUDGET_FLAGS( "FinishLagCompensation", VPROF_BUDGETGROUP_OTHER_NETWORKING, BUDGETFLAG_CLIENT|BUDGETFLAG_SERVER );

	m_isCurrentlyDoingCompensation = false;

	if ( !m_bNeedToRestore )
		return; // no entity was changed at all

	// Restore child local transforms before their parents return to current time.
	for ( int order = m_LagCompensationOrder.Count() - 1; order >= 0; --order )
	{
		const int i = m_LagCompensationOrder[order];
		EntityLagData *ld = m_CompensatedEntities[ i ];
		// entity wasn't changed by lag compensation
		if ( !ld->m_bRestoreEntity )
			continue;

		CBaseEntity *pEntity = m_CompensatedEntities.Key( i ).Get();
		if ( !pEntity )
			continue;

		LagRecord *restore = &ld->m_RestoreData;
		LagRecord *change  = &ld->m_ChangeData;

		RestoreEntityFromRecords( pEntity, restore, change, true );
	}
}

void CLagCompensationManager::RecordDataIntoTrack( CBaseEntity *entity, LagRecordList *track, bool wantsAnims )
{
	Assert( track->Count() < 1000 ); // insanity check

	// remove all records before that time:
	const float flDeadtime = gpGlobals->curtime - sv_maxunlag.GetFloat();
	float simulationTime = entity->GetSimulationTime();
	if ( entity->IsPlayer() && entity->GetMoveParent() )
		simulationTime = MAX( simulationTime, entity->GetMoveParent()->GetSimulationTime() );

	// remove tail records that are too old
	// Keep the fixed-list node address intact on 64-bit builds.
	intp tailIndex = track->Tail();
	while ( track->IsValidIndex( tailIndex ) )
	{
		LagRecord &tail = track->Element( tailIndex );

		// if tail is within limits, stop
		if ( tail.m_flSimulationTime >= flDeadtime )
			break;

		// remove tail, get new tail
		track->Remove( tailIndex );
		tailIndex = track->Tail();
	}

	// check if head has same simulation time
	if ( track->Count() > 0 )
	{
		LagRecord &head = track->Element( track->Head() );

		// check if player changed simulation time since last time updated
		if ( head.m_flSimulationTime > simulationTime )
			track->RemoveAll();
		else if ( head.m_flSimulationTime == simulationTime )
		{
			if ( !entity->GetMoveParent() )
				return;
			// A parent can change the rider's world position without changing its local origin.
			track->Remove( track->Head() );
		}
	}

	// add new record to entity track
	LagRecord &record = track->Element( track->AddToHead() );

	record.m_fFlags = 0;
	if ( entity->IsAlive() )
	{
		record.m_fFlags |= LC_ALIVE;
	}

	record.m_flSimulationTime	= simulationTime;
	record.m_hParent = entity->GetMoveParent();
	record.m_nModelIndex = entity->GetModelIndex();
	record.m_vecAngles			= entity->GetAbsAngles();
	record.m_vecOrigin			= entity->GetAbsOrigin();
	record.m_vecMins			= entity->CollisionProp()->OBBMins();
	record.m_vecMaxs			= entity->CollisionProp()->OBBMaxs();

	CBaseAnimating *pAnimating = entity->GetBaseAnimating();

	if( wantsAnims && pAnimating )
	{
		record.m_flModelScale = pAnimating->GetModelScale();
		record.m_nHitboxSet = pAnimating->GetHitboxSet();
		record.m_angRender = LC_GetRenderAngles( entity );
		for ( int pose = 0; pose < MAXSTUDIOPOSEPARAM; ++pose )
			record.m_poseParameters[pose] = pAnimating->GetPoseParameterArray()[pose];
		CBaseAnimatingOverlay *pAnimatingOverlay = entity->GetBaseAnimatingOverlay();

		if ( pAnimatingOverlay )
		{
			int layerCount = MIN( pAnimatingOverlay->GetNumAnimOverlays(), MAX_LAYER_RECORDS );
			record.m_nLayerCount = layerCount;
			for( int layerIndex = 0; layerIndex < layerCount; ++layerIndex )
			{
				CAnimationLayer *currentLayer = pAnimatingOverlay->GetAnimOverlay(layerIndex);
				if( currentLayer )
				{
					record.m_layerRecords[layerIndex].m_cycle = currentLayer->m_flCycle;
					record.m_layerRecords[layerIndex].m_order = currentLayer->m_nOrder;
					record.m_layerRecords[layerIndex].m_sequence = currentLayer->m_nSequence;
					record.m_layerRecords[layerIndex].m_weight = currentLayer->m_flWeight;
				}
			}
		}
		record.m_masterSequence = pAnimating->GetSequence();
		record.m_masterCycle = pAnimating->GetCycle();
	}
}
void CLagCompensationManager::RestoreEntityFromRecords( CBaseEntity *entity, LagRecord *restore, LagRecord *change, bool wantsAnims )
{
	bool restoreSimulationTime = false;

	if ( restore->m_fFlags & LC_SIZE_CHANGED )
	{
		restoreSimulationTime = true;

		// see if simulation made any changes, if no, then do the restore, otherwise,
		//  leave new values in
		if ( entity->CollisionProp()->OBBMins() == change->m_vecMins &&
			entity->CollisionProp()->OBBMaxs() == change->m_vecMaxs )
		{
			// Restore it
			entity->CollisionProp()->SetCollisionBounds( restore->m_vecMins, restore->m_vecMaxs );
		}
	}

	if ( restore->m_fFlags & LC_ANGLES_CHANGED )
	{		   
		restoreSimulationTime = true;

		if ( restore->m_hParent.Get() && entity->GetMoveParent() == restore->m_hParent.Get() )
		{
			if ( entity->GetLocalAngles() == change->m_angLocalAngles )
				entity->SetLocalAngles( restore->m_angLocalAngles );
		}
		else if ( !entity->GetMoveParent() && entity->GetAbsAngles() == change->m_vecAngles )
			entity->SetAbsAngles( restore->m_vecAngles );
	}

	if ( restore->m_fFlags & LC_ORIGIN_CHANGED )
	{
		restoreSimulationTime = true;

		if ( restore->m_hParent.Get() && entity->GetMoveParent() == restore->m_hParent.Get() )
		{
			const Vector delta = entity->GetLocalOrigin() - change->m_vecLocalOrigin;
			if ( delta.LengthSqr() < LAG_COMPENSATION_TELEPORTED_DISTANCE_SQR )
				entity->SetLocalOrigin( restore->m_vecLocalOrigin + delta );
		}
		else if ( !entity->GetMoveParent() )
		{
			// A hit can dismount the rider. Keep the new parent state but return
			// its detached location from historical time to current time.
			const Vector delta = entity->GetAbsOrigin() - change->m_vecOrigin;
			if ( delta.LengthSqr() < LAG_COMPENSATION_TELEPORTED_DISTANCE_SQR )
				RestoreEntityTo( entity, restore->m_vecOrigin + delta );
		}
	}
			
	CBaseAnimating *pAnimating = entity->GetBaseAnimating();

	if( wantsAnims && pAnimating )
	{
		if( ( restore->m_fFlags & LC_ANIMATION_CHANGED ) && restore->m_nModelIndex == entity->GetModelIndex() )
		{
			restoreSimulationTime = true;
			CStudioHdr *hdr = pAnimating->GetModelPtr();
			if ( hdr )
			{
				const int poses = MIN( hdr->GetNumPoseParameters(), MAXSTUDIOPOSEPARAM );
				for ( int pose = 0; pose < poses; ++pose )
					if ( pAnimating->GetPoseParameterArray()[pose] == change->m_poseParameters[pose] )
						pAnimating->SetLagCompensationPoseParameter( pose, restore->m_poseParameters[pose] );
				if ( pAnimating->GetModelScale() == change->m_flModelScale )
					pAnimating->SetLagCompensationModelScale( restore->m_flModelScale );
				if ( pAnimating->GetHitboxSet() == change->m_nHitboxSet )
					pAnimating->SetHitboxSet( restore->m_nHitboxSet );
				if ( LC_GetRenderAngles( entity ) == change->m_angRender )
					LC_SetRenderAngles( entity, restore->m_angRender );
				if ( pAnimating->GetSequence() == change->m_masterSequence &&
					pAnimating->GetCycle() == change->m_masterCycle &&
					restore->m_masterSequence >= 0 && restore->m_masterSequence < hdr->GetNumSeq() )
				{
					pAnimating->SetSequence(restore->m_masterSequence);
					pAnimating->SetCycle(restore->m_masterCycle);
				}
			}

			CBaseAnimatingOverlay *pAnimatingOverlay = entity->GetBaseAnimatingOverlay();
			if ( pAnimatingOverlay )
			{
				int layerCount = MIN( MIN( pAnimatingOverlay->GetNumAnimOverlays(), MAX_LAYER_RECORDS ), MIN( restore->m_nLayerCount, change->m_nLayerCount ) );
				for( int layerIndex = 0; layerIndex < layerCount; ++layerIndex )
				{
					CAnimationLayer *currentLayer = pAnimatingOverlay->GetAnimOverlay(layerIndex);
					if( currentLayer &&
						currentLayer->m_nSequence == change->m_layerRecords[layerIndex].m_sequence &&
						currentLayer->m_nOrder == change->m_layerRecords[layerIndex].m_order &&
						currentLayer->m_flWeight == change->m_layerRecords[layerIndex].m_weight &&
						currentLayer->m_flCycle == change->m_layerRecords[layerIndex].m_cycle )
					{
						currentLayer->m_flCycle = restore->m_layerRecords[layerIndex].m_cycle;
						currentLayer->m_nOrder = restore->m_layerRecords[layerIndex].m_order;
						currentLayer->m_nSequence = restore->m_layerRecords[layerIndex].m_sequence;
						currentLayer->m_flWeight = restore->m_layerRecords[layerIndex].m_weight;
					}
				}
			}
		}
	}

	if ( restoreSimulationTime )
	{
		entity->SetSimulationTime( restore->m_flSimulationTime );
		if ( pAnimating )
			pAnimating->InvalidateBoneCache(); // Hayasaka890: historical bones must not survive the trace.
	}
}
