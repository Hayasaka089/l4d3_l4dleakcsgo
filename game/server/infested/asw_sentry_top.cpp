#include "cbase.h"
#include "props.h"
#include "asw_sentry_base.h"
#include "asw_sentry_top.h"
#include "asw_player.h"
#include "asw_marine.h"
#include "ammodef.h"
#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define SENTRY_TOP_MODEL "models/swarm/SentryGun/sentryguntop.mdl"

LINK_ENTITY_TO_CLASS( asw_sentry_top, CASW_Sentry_Top );
PRECACHE_REGISTER( asw_sentry_top );

IMPLEMENT_SERVERCLASS_ST(CASW_Sentry_Top, DT_ASW_Sentry_Top)
	
END_SEND_TABLE()

ConVar asw_sentry_ff("asw_sentry_ff", "0", FCVAR_CHEAT, "Whether the sentry shoots friendlies or not");

//---------------------------------------------------------
// Save/Restore
//---------------------------------------------------------
BEGIN_DATADESC( CASW_Sentry_Top )
	DEFINE_THINKFUNC( AnimThink ),
	DEFINE_FIELD( m_fDeployYaw, FIELD_FLOAT ),
	DEFINE_FIELD( m_fCurrentYaw, FIELD_FLOAT ),
	DEFINE_FIELD( m_fTurnRate, FIELD_FLOAT ),
	DEFINE_FIELD( m_fLastThinkTime, FIELD_TIME ),
	DEFINE_FIELD( m_fNextFireTime, FIELD_TIME ),
	DEFINE_FIELD( m_fLastTurnSoundTime, FIELD_TIME ),
	DEFINE_FIELD( m_bPlayedEndFireSound, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hSentryBase, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hEnemy, FIELD_EHANDLE ),
	DEFINE_FIELD( m_iEnemySkip, FIELD_INTEGER ),
	DEFINE_FIELD( m_iCanSeeError, FIELD_INTEGER ),
	DEFINE_FIELD( m_iBaseTurnRate, FIELD_INTEGER ),	
	DEFINE_FIELD( m_bPlayingTurnSound, FIELD_BOOLEAN ),
END_DATADESC()


#define ASW_SENTRY_TURNRATE	150		// angles per second
#define ASW_SENTRY_ANGLE 60			// spread on each side
#define ASW_SENTRY_RANGE 525
#define ASW_SENTRY_FIRING_HEIGHT 50
#define ASW_SENTRY_FIRE_RATE 0.1f		// time in seconds between each shot
#define ASW_SENTRY_FIRE_ANGLE_THRESHOLD 3

CASW_Sentry_Top::CASW_Sentry_Top()
{
	m_iEnemySkip = 0;
	m_fDeployYaw = 0;
	m_fGoalYaw = 0;
	m_fTurnRate = 0;
	m_fCurrentYaw = 0;
	m_hEnemy = NULL;
	m_iAmmoType = GetAmmoDef()->Index("ASW_R");

	m_iBaseTurnRate = ASW_SENTRY_TURNRATE;
	m_fLastTurnSoundTime = 0;
	m_bPlayedEndFireSound = true;
}


CASW_Sentry_Top::~CASW_Sentry_Top()
{

}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CASW_Sentry_Top::Spawn( void )
{
	SetSolid( SOLID_NONE );
	SetSolidFlags( 0 );
	SetMoveCollide( MOVECOLLIDE_DEFAULT );
	SetMoveType( MOVETYPE_NONE );
	SetCollisionGroup( COLLISION_GROUP_NONE );

	Precache();
	SetModel(SENTRY_TOP_MODEL);

	BaseClass::Spawn();

	AddEFlags( EFL_NO_DISSOLVE | EFL_NO_MEGAPHYSCANNON_RAGDOLL | EFL_NO_PHYSCANNON_INTERACTION );	

	m_fCurrentYaw = GetAbsAngles().y;

	SetThink( &CASW_Sentry_Top::AnimThink );
	SetNextThink( gpGlobals->curtime + 0.01f );
}

void CASW_Sentry_Top::Precache()
{
	PrecacheModel(SENTRY_TOP_MODEL);
	PrecacheScriptSound("ASW_Sentry.Fire");
	PrecacheScriptSound("ASW_Sentry.StopFire");
	PrecacheScriptSound("ASW_Sentry.Turn");
	PrecacheScriptSound("ASW_Sentry.TurnStop");	
	PrecacheScriptSound("ASW_Sentry.AmmoWarning");
	PrecacheScriptSound("ASW_Sentry.OutOfAmmo");
	PrecacheScriptSound("ASW_Sentry.Ambient");
	PrecacheScriptSound("ASW_Sentry.Deploy");	
	BaseClass::Precache();
}


int CASW_Sentry_Top::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	return FL_EDICT_ALWAYS;
}

int CASW_Sentry_Top::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_FULLCHECK );
}

void CASW_Sentry_Top::AnimThink( void )
{	
	float deltatime = gpGlobals->curtime - m_fLastThinkTime;
	m_fLastThinkTime = gpGlobals->curtime;
	SetNextThink( gpGlobals->curtime + 0.01f );
		
	m_iEnemySkip++;
	if (m_iEnemySkip >= 5)
	{
		m_iEnemySkip = 0;
		FindEnemy();
	}
	UpdateGoal();
	TurnToGoal(deltatime);
	CheckFiring();
	StudioFrameAdvance();
}

void CASW_Sentry_Top::SetSentryBase(CASW_Sentry_Base* pSentryBase)
{
	m_hSentryBase = pSentryBase;
	SetParent(pSentryBase);
	SetLocalOrigin(vec3_origin);
}

void CASW_Sentry_Top::UpdateGoal()
{
	if (!m_hEnemy.IsValid() || !m_hEnemy.Get())
	{
		m_fGoalYaw = m_fDeployYaw;
	}
	else
	{
		// set our goal yaw to point at the enemy
		m_fGoalYaw = GetYawTo(m_hEnemy);
	}
}

void CASW_Sentry_Top::TurnToGoal(float deltatime)
{
	if (m_fCurrentYaw != m_fGoalYaw)
	{
		PlayTurnSound();
		float flDir = m_fGoalYaw > m_fCurrentYaw ? 1 : -1 ;
		float flDist = fabs(m_fGoalYaw - m_fCurrentYaw);
			
		if (flDist > 180)
		{
			flDist = 360 - flDist;
			flDir = -flDir;
		}

		// set our turn rate depending on if we have an enemy or not
		float fTurnRate = ASW_SENTRY_TURNRATE * 0.5f;
		if (m_hEnemy.IsValid() && m_hEnemy.Get())
			fTurnRate = ASW_SENTRY_TURNRATE;

		if (fabs(flDist) < deltatime * fTurnRate)
		{
			m_fCurrentYaw = m_fGoalYaw;
		}
		else
		{
			// turn it		
			m_fCurrentYaw += deltatime * fTurnRate * flDir;
		}
	
		if (m_fCurrentYaw < 0)
			m_fCurrentYaw += 360;
		else if (m_fCurrentYaw >= 360)
			m_fCurrentYaw -= 360;
	}
	else
	{
		StopTurnSound();
	}
	QAngle ang = GetAbsAngles();
	ang.y = m_fCurrentYaw;
	SetAbsAngles(ang);
}

void CASW_Sentry_Top::FindEnemy()
{
	bool bFindNewEnemy = true;
	bool bHadEnemy = (m_hEnemy.IsValid() && m_hEnemy.Get());
	// if have an enemy and it is alive
	if (m_hEnemy.IsValid() && m_hEnemy.Get() && m_hEnemy->GetHealth() > 0)
	{		
		// check for LOS to enemy
		if (CanSee(m_hEnemy))
			bFindNewEnemy = false;
	}

	if (bFindNewEnemy)
	{
		if (m_hEnemy)
		{
			m_hEnemy = NULL;
		}

		// search through all npcs, any that are in LOS and have health
		CAI_BaseNPC **ppAIs = g_AI_Manager.AccessAIs();
			
		for ( int i = 0; i < g_AI_Manager.NumAIs(); i++ )
		{
			if (ppAIs[i]->GetHealth() > 0 && CanSee(ppAIs[i]))
			{
				// don't shoot marines
				if (ppAIs[i]->Classify() != CLASS_PLAYER_ALLY_VITAL || asw_sentry_ff.GetBool())
				{
					m_hEnemy = ppAIs[i];
					break;
				}
			}
		}
		// todo: should evaluate valid targets and pick the best one?
		//   (didn't do this for ASv1 and it was fine...)
	}
	// acquired a new enemy
	if (!bHadEnemy && m_hEnemy.IsValid() && m_hEnemy.Get())
	{
		PlayTurnSound();
	}
}

void CASW_Sentry_Top::PlayTurnSound()
{
	if (!m_bPlayingTurnSound)
	{
		EmitSound("ASW_Sentry.Turn");
		m_bPlayingTurnSound = true;
	}
}

void CASW_Sentry_Top::StopTurnSound()
{
	if (m_bPlayingTurnSound)
	{
		StopSound( "ASW_Sentry.Turn" );
		EmitSound( "ASW_Sentry.TurnStop" );
		m_bPlayingTurnSound = false;
	}
}

bool CASW_Sentry_Top::CanSee(CBaseEntity* pEnt)
{
	if (!pEnt)
		return false;
	// check if it's a valid target
	// check if its in range
	Vector diff = pEnt->GetAbsOrigin() - GetAbsOrigin();
	float distance = diff.Length();
	if (distance > ASW_SENTRY_RANGE)
	{
		m_iCanSeeError = 0;
		return false;
	}
	// check the z angle is within X degrees of horizontal, if the z diff is significant
	if (fabs(diff.z) > 50)
	{
		float fPitchDiff = fabs(UTIL_AngleDiff(GetPitchTo(pEnt), 0));
		if (fPitchDiff > 360.0f)
			fPitchDiff -= 360.0f;
		if (fabs(fPitchDiff) > 30)
		{
			m_iCanSeeError = 1;
			return false;
		}
	}
	// check if the angle is within X degrees of our deploy radius
	float fYawDiff = fabs(UTIL_AngleDiff(GetYawTo(pEnt), m_fDeployYaw));
	if (fYawDiff > 360.0f)
		fYawDiff -= 360.0f;

	if (fabs(fYawDiff) > ASW_SENTRY_ANGLE)
	{
		m_iCanSeeError = 1;
		return false;
	}
	// do a trace from our shoot position to the enemy
	trace_t		tr;
	UTIL_TraceLine(GetFiringPosition() , pEnt->GetAbsOrigin()+Vector(0,0,ASW_SENTRY_FIRING_HEIGHT), MASK_OPAQUE_AND_NPCS,	// MASK_SHOT
		GetSentryBase(), COLLISION_GROUP_NONE, &tr);
	m_iCanSeeError = 2;
	bool bClear = tr.fraction == 1.0;
	if (!bClear)
	{
		if (tr.m_pEnt == pEnt)
			return true;
	}
	return bClear;
}

float CASW_Sentry_Top::GetYawTo(CBaseEntity* pEnt)
{
	if (!pEnt)
		return m_fDeployYaw;
	Vector diff = pEnt->GetAbsOrigin() - GetAbsOrigin();
	if (diff.x == 0 && diff.y == 0 && diff.z == 0)
		return m_fDeployYaw;

	return UTIL_VecToYaw(diff);
}

float CASW_Sentry_Top::GetPitchTo(CBaseEntity* pEnt)
{
	if (!pEnt)
		return 0;
	Vector diff = pEnt->GetAbsOrigin() - GetAbsOrigin();
	if (diff.x == 0 && diff.y == 0 && diff.z == 0)
		return 0;

	return UTIL_VecToPitch(diff);	
}

void CASW_Sentry_Top::CheckFiring()
{
	if (gpGlobals->curtime > m_fNextFireTime)
	{
		if (m_hEnemy.IsValid() && m_hEnemy.Get())
		{
			float flDist = fabs(m_fGoalYaw - m_fCurrentYaw);
			if (flDist > 180)
				flDist = 360 - flDist;			
			if (flDist < ASW_SENTRY_FIRE_ANGLE_THRESHOLD)
			{
				Fire();
			}
		}
	}
	if (gpGlobals->curtime > m_fNextFireTime && !m_bPlayedEndFireSound)
	{
		m_bPlayedEndFireSound = true;
		EmitSound("ASW_Sentry.StopFire");
	}
}

Vector CASW_Sentry_Top::GetFiringPosition()
{
	return GetAbsOrigin() + Vector(0,0,ASW_SENTRY_FIRING_HEIGHT);
}

void CASW_Sentry_Top::Fire()
{
	if (!m_hEnemy.IsValid() || !m_hEnemy.Get() || !HasAmmo())
		return;
	Vector diff = m_hEnemy->WorldSpaceCenter() - GetFiringPosition();
	FireBulletsInfo_t info(1, GetFiringPosition(), diff, GetBulletSpread(),
		ASW_SENTRY_RANGE, m_iAmmoType);
	info.m_pAttacker = this;
	info.m_pAdditionalIgnoreEnt = GetSentryBase();	
	info.m_iDamage = GetSentryDamage();
	FireBullets(info);
	EmitSound("ASW_Sentry.Fire");
	DoMuzzleFlash();
	m_fNextFireTime = gpGlobals->curtime + ASW_SENTRY_FIRE_RATE;
	if (GetAmmo() == 1)
		EmitSound("ASW_Sentry.OutOfAmmo");
	else if (GetAmmo() == 30)
		EmitSound("ASW_Sentry.AmmoWarning");
	// use ammo
	if (GetSentryBase())
		GetSentryBase()->OnFiredShot();
}

CASW_Sentry_Base* CASW_Sentry_Top::GetSentryBase()
{	
	return dynamic_cast<CASW_Sentry_Base*>(m_hSentryBase.Get());
}

int CASW_Sentry_Top::GetSentryDamage()
{
	float flDamage = 10.0f;
	if ( ASWGameRules() )
	{
		flDamage = 15.0f - ((ASWGameRules()->GetMissionDifficulty() - 5.0f) * 0.6f);
	}

	return flDamage * GetSentryBase()->m_fDamageScale;
}

bool CASW_Sentry_Top::HasAmmo()
{
	return (GetSentryBase() && GetSentryBase()->GetAmmo() > 0);
}

int CASW_Sentry_Top::GetAmmo()
{
	return (GetSentryBase() ? GetSentryBase()->GetAmmo() : 0);
}