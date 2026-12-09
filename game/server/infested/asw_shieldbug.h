#ifndef _INCLUDED_ASW_SHIELDBUG_H
#define _INCLUDED_ASW_SHIELDBUG_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_alien_shover.h"

class CASW_Shieldbug : public CASW_Alien_Shover
{
	DECLARE_CLASS( CASW_Shieldbug, CASW_Alien_Shover );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CASW_Shieldbug();
	virtual ~CASW_Shieldbug();

	void Spawn();
	void Precache();
	virtual void NPCThink();
	float GetIdealSpeed() const;
	float GetIdealAccel( ) const;
	float GetSequenceGroundSpeed( int iSequence );
	int MeleeAttack1Conditions( float flDot, float flDist );
	int MeleeAttack2Conditions ( float flDot, float flDist );
	void MeleeAttack( float distance, float damage, QAngle &viewPunch, Vector &shove );
	float MaxYawSpeed( void );
	void HandleAnimEvent( animevent_t *pEvent );	
	Class_T		Classify( void ) { return CLASS_COMBINE_HUNTER; }	
	bool CorpseGib( const CTakeDamageInfo &info );
	void BuildScheduleTestBits( void );
	void GatherEnemyConditions( CBaseEntity *pEnemy );
	void StartTask(const Task_t *pTask);
	void RunTask( const Task_t *pTask );
	int SelectSchedule();
	int TranslateSchedule( int scheduleType );
	bool OverrideMoveFacing( const AILocalMoveGoal_t &move, float flInterval );
	void SetTurnActivity();	
	virtual void ASW_Ignite( float flFlameLifetime, float flSize, CBaseEntity *pAttacker );
	virtual bool ShouldLeaveDefending();
	float m_fNextHeadhitAttack;
	float m_fLastHurtTime;

	Activity TranslateActivity( Activity baseAct, Activity *pIdealWeaponActivity );
	
	bool ShouldGib( const CTakeDamageInfo &info );

	virtual void PrescheduleThink();
	virtual void PainSound( const CTakeDamageInfo &info );
	virtual void AlertSound();
	virtual void DeathSound( const CTakeDamageInfo &info );
	virtual void AttackSound();
	virtual void IdleSound();

	bool m_bDefending;
	float m_fNextFlinchTime;
	virtual bool CanFlinch();
	virtual void StudioFrameAdvance();
	virtual int OnTakeDamage_Alive( const CTakeDamageInfo &info );
	virtual bool BlockedDamage(Vector vecDamagePos, Vector &sparkNormal);
	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	void CheckForShieldbugHint( const CTakeDamageInfo &info );

	virtual float GetMaxShoverObjectMass() { return 200.0f; }

	virtual void SetHealthByDifficultyLevel();

	virtual int GetMoneyCount( const CTakeDamageInfo &info );

	float m_fMarineBlockCounter;
	float m_fLastMarineBlockTime;

	static float s_fNextSpottedChatterTime;

protected:
	DEFINE_CUSTOM_AI;
};

enum
{
	SCHED_SHIELDBUG_FLINCH_LEFT = LAST_ASW_ALIEN_SHOVER_SHARED_SCHEDULE,
	SCHED_SHIELDBUG_FLINCH_RIGHT = LAST_ASW_ALIEN_SHOVER_SHARED_SCHEDULE+1,	
	SCHED_ASW_SHIELDBUG_MELEE_ATTACK1 = LAST_ASW_ALIEN_SHOVER_SHARED_SCHEDULE+2,
	SCHED_ASW_SHIELDBUG_MELEE_ATTACK2 = LAST_ASW_ALIEN_SHOVER_SHARED_SCHEDULE+3,
	LAST_ASW_SHIELDBUG_SHARED_SCHEDULE,
};

//enum 
//{
	//TASK_SHIELDBUG_FLINCH = LAST_ASW_ALIEN_SHARED_TASK,	
	//LAST_ASW_SHIELDBUG_SHARED_TASK,
//};

#endif // _INCLUDED_ASW_SHIELDBUG_H
