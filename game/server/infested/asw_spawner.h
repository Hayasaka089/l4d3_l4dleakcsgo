#ifndef ASWSPAWNER_H
#define ASWSPAWNER_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "iasw_spawnable_npc.h"

class CASW_Alien;
class CASW_Buzzer;

class CASW_Spawner : public CBaseEntity
{
public:
	DECLARE_CLASS( CASW_Spawner, CBaseEntity );
	DECLARE_DATADESC();

	CASW_Spawner();
	virtual ~CASW_Spawner();
	virtual void Spawn();
	virtual void Precache();
	virtual void InitAlienClassName();

	//CASW_SimpleAI* SpawnSimpleAI();
	CBaseEntity* SpawnAlien();
	CASW_Buzzer* SpawnedBuzzer(CASW_Buzzer *pBuzzer);
	void RemoveObstructingProps( CBaseEntity *pChild );	
	bool CanSpawn();
	CBaseEntity* GetOrderTarget();
	bool MoveSpawnableTo(IASW_Spawnable_NPC* pAlien, CBaseEntity* pGoalEnt, bool bIgnoreMarines);
	CBaseEntity* FindNearestMarine(CBaseEntity* pFrom, float &marine_distance);
	void SpawnerThink();

	Vector GetAlienMins();	// get the hull mins for the type of alien we're spawning
	Vector GetAlienMaxs();	// get the hull maxs for the type of alien we're spawning

	// various notifies
	void SpawnedAllAliens();
	void AlienKilled( CBaseEntity *pVictim );
	void MissionStart(); // called by gamerules when mission begins

	// ============================
	// properties set by the mapper
	// ============================

	int		m_nMaxLiveAliens;	// max number of NPCs that this spawner may have out at one time.
	int		m_nNumAliens;		// max number of NPCs that this spawner can create total
	bool	m_bInfiniteAliens;
	float	m_flSpawnInterval;	// time between spawns
	float	m_flSpawnIntervalJitter;	// fractional variation applied to spawn interval each time to give it some randomness

	// spawn if a marine is inside this radius or not?
	bool	m_bSpawnIfMarinesAreNear;
	float	m_flNearDistance;

	bool m_bLongRangeNPC;	// NPC can see twice as far?

	bool m_bStartBurrowed;

	bool m_bCheckSpawnIsClear;

	int m_AlienClassNum;	// integer from choice in Hammer, which sets the classname on Spawn
	string_t m_AlienClassName;			// classname of the NPC(s) that will be created.

	bool IsValidOnThisSkillLevel();
	int m_iMinSkillLevel;
	int m_iMaxSkillLevel;

	// give the alien this order when it spawns	
	AlienOrder_t m_AlienOrders;
	string_t m_AlienOrderTargetName;		// name of our moveto target
	string_t m_AlienName;	// name given to spawned aliens

	enum SpawnerState_t
	{
		SST_StartSpawningWhenMissionStart,
		SST_WaitForInputs,
		SST_Spawning,
		SST_Finished,
	};
	SpawnerState_t m_SpawnerState;
	void SetSpawnerState(SpawnerState_t newState);

	// ============================
	// internal stuff
	// ============================
	int		m_nCurrentLiveAliens;		// current number of live aliens

	int m_bCurrentlySpawningUber;	// if we're spawning an uber alien this time round

	CBaseEntity* GetAlienOrderTarget();
	EHANDLE m_hAlienOrderTarget;

	// outputs

	COutputEvent m_OnAllSpawned;
	COutputEvent m_OnSpawned;
	COutputEvent m_OnAllSpawnedDead;

	int m_iMoveAsideCount;

	// inputs

	void InputSpawnAlien( inputdata_t &inputdata );
	void InputStartSpawning( inputdata_t &inputdata );
	void InputStopSpawning( inputdata_t &inputdata );
	void InputToggleSpawning( inputdata_t &inputdata );

	// some stats tracking for uber spawns
	static int s_iFailedUberSpawns;
	static int s_iUberDronesSpawned;
	static int s_iNormalDronesSpawned;
};

#define ASW_SF_ALWAYS_INFINITE 1
#define ASW_SF_NO_UBER 2
#define ASW_SF_NEVER_SLEEP 4

// scales up alien amounts (but makes them weaker)
void ASW_ApplyCarnage_f(float fScaler);

#endif /* ASWSPAWNER_H */