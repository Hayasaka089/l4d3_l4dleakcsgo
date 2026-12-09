#include "cbase.h"
#include "props.h"
#include "asw_sentry_base.h"
#include "asw_sentry_top.h"
#include "asw_player.h"
#include "asw_marine.h"
#include "asw_marine_skills.h"
#include "asw_marine_speech.h"
#include "asw_marine_resource.h"
#include "world.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define SENTRY_BASE_MODEL "models/swarm/SentryGun/sentrygunbase.mdl"
//#define SENTRY_BASE_MODEL "models/swarm/droneprops/DronePropIdle.mdl"

extern int	g_sModelIndexFireball;			// (in combatweapon.cpp) holds the index for the smoke cloud

ConVar asw_sentry_gun_ammo("asw_sentry_gun_ammo", "250", FCVAR_CHEAT, "Amount of ammo in a sentry gun");

LINK_ENTITY_TO_CLASS( asw_sentry_base, CASW_Sentry_Base );
PRECACHE_REGISTER( asw_sentry_base );

IMPLEMENT_SERVERCLASS_ST(CASW_Sentry_Base, DT_ASW_Sentry_Base)
	SendPropBool(SENDINFO(m_bAssembled)),
	SendPropBool(SENDINFO(m_bIsInUse)),
	SendPropFloat(SENDINFO(m_fAssembleProgress)),
	SendPropInt(SENDINFO(m_iAmmo)),	
	SendPropBool(SENDINFO(m_bSkillMarineHelping)),
END_SEND_TABLE()

BEGIN_DATADESC( CASW_Sentry_Base )
	DEFINE_THINKFUNC( AnimThink ),
	DEFINE_FIELD( m_hSentryTop, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bAssembled, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIsInUse, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_fAssembleProgress, FIELD_FLOAT ),
	DEFINE_FIELD( m_hDeployer, FIELD_EHANDLE ),
END_DATADESC()


CASW_Sentry_Base::CASW_Sentry_Base()
{
	m_bAssembled = false;
	m_bIsInUse = false;
	m_fAssembleProgress = 0;
	m_iAmmo = asw_sentry_gun_ammo.GetInt();
	m_fSkillMarineHelping = 0;
	m_bSkillMarineHelping = false;
	m_fDamageScale = 1.0f;
}


CASW_Sentry_Base::~CASW_Sentry_Base()
{

}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CASW_Sentry_Base::Spawn( void )
{
	SetMoveType( MOVETYPE_NONE );

	SetSolid( SOLID_BBOX );
	SetCollisionGroup( COLLISION_GROUP_NONE );

	Precache();
	SetModel(SENTRY_BASE_MODEL);

	BaseClass::Spawn();

	AddEFlags( EFL_NO_DISSOLVE | EFL_NO_MEGAPHYSCANNON_RAGDOLL | EFL_NO_PHYSCANNON_INTERACTION );	

	SetCollisionBounds( Vector(-26,-26,0), Vector(26,26,60));

	SetMaxHealth(300);
	SetHealth(300);
	m_takedamage = DAMAGE_YES;

	SetThink( &CASW_Sentry_Base::AnimThink );	
	SetNextThink( gpGlobals->curtime + 0.1f );

	// check for attaching to elevators
	trace_t	tr;
	UTIL_TraceLine( GetAbsOrigin() + Vector(0, 0, 2),
					GetAbsOrigin() - Vector(0, 0, 32), MASK_SOLID, NULL, COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction < 1.0f && tr.m_pEnt && !tr.m_pEnt->IsWorld() && !tr.m_pEnt->IsNPC() )
	{
		SetParent( tr.m_pEnt );
	}
}

void CASW_Sentry_Base::PlayDeploySound()
{
	EmitSound("ASW_Sentry.Deploy");
}

void CASW_Sentry_Base::Precache()
{
	PrecacheModel(SENTRY_BASE_MODEL);
	BaseClass::Precache();
}


int CASW_Sentry_Base::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	return FL_EDICT_ALWAYS;
}

int CASW_Sentry_Base::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_FULLCHECK );
}

void CASW_Sentry_Base::AnimThink( void )
{		
	if (!m_bAssembled)
	{
		SetNextThink( gpGlobals->curtime + 0.1f );
	
		StudioFrameAdvance();

		m_bSkillMarineHelping = (m_fSkillMarineHelping >= gpGlobals->curtime - 0.2f);
	}
	else
	{
		m_bSkillMarineHelping = false;
	}
}

// player has used this item
void CASW_Sentry_Base::ActivateUseIcon(CASW_Player* pPlayer)
{
	CASW_Marine* pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return;

	if (!m_bIsInUse && !m_bAssembled)
	{		
		pMarine->StartUsing(this);
		pMarine->GetMarineSpeech()->Chatter(CHATTER_USE);
	}
	else if (m_bAssembled && GetSentryTop())
	{
		pMarine->GetMarineSpeech()->Chatter(CHATTER_USE);
		// tell the top piece to turn to face the same way as pMarine is facing
		GetSentryTop()->SetDeployYaw(pMarine->ASWEyeAngles().y);
		GetSentryTop()->PlayTurnSound();
	}
}

#define SENTRY_ASSEMBLE_TIME 14.0f
void CASW_Sentry_Base::MarineUsing(CASW_Marine* pMarine, float deltatime)
{
	if (m_bIsInUse && !m_bAssembled && pMarine)
	{
		// check if any techs nearby have engineering skill to speed this up
		float fSkillScale = MarineSkills()->GetHighestSkillValueNearby(pMarine->GetAbsOrigin(), ENGINEERING_AURA_RADIUS,
				false, false, false, true, ASW_MARINE_SKILL_ENGINEERING, ASW_MARINE_SUBSKILL_ENGINEERING_SENTRY);
		CASW_Marine *pSkillMarine = MarineSkills()->GetLastSkillMarine();		
		if (pSkillMarine && pSkillMarine->GetMarineResource())
		{
			pSkillMarine->m_fUsingEngineeringAura = gpGlobals->curtime;
			m_fSkillMarineHelping = gpGlobals->curtime;
		}
		else
		{
			m_fSkillMarineHelping = 0;
		}
		if (fSkillScale < 1.0)
			fSkillScale = 1.0f;
		float fSetupAmount = (deltatime * (1.0f/SENTRY_ASSEMBLE_TIME)) * fSkillScale;
		m_fAssembleProgress += fSetupAmount;
		if (m_fAssembleProgress >= 1.0f)
		{
			m_fAssembleProgress = 1.0f;
			
			pMarine->StopUsing();
			m_bAssembled = true;
			pMarine->GetMarineSpeech()->Chatter(CHATTER_SENTRY);
			// spawn top half and activate it
			m_hSentryTop = (CASW_Sentry_Top*)CreateEntityByName( "asw_sentry_top" );	
			if (GetSentryTop())
			{
				GetSentryTop()->SetSentryBase(this);
				GetSentryTop()->SetDeployYaw(GetAbsAngles().y);
				GetSentryTop()->SetCurrentYaw(GetAbsAngles().y);
				GetSentryTop()->SetAbsAngles(GetAbsAngles());
				DispatchSpawn( GetSentryTop() );
			}
		}
	}
}

void CASW_Sentry_Base::MarineStartedUsing(CASW_Marine* pMarine)
{
	m_bIsInUse = true;
}

void CASW_Sentry_Base::MarineStoppedUsing(CASW_Marine* pMarine)
{
	m_bIsInUse = false;
}

CASW_Sentry_Top* CASW_Sentry_Base::GetSentryTop()
{	
	return dynamic_cast<CASW_Sentry_Top*>(m_hSentryTop.Get());
}

bool CASW_Sentry_Base::IsUsable(CBaseEntity *pUser)
{
	return (pUser && pUser->GetAbsOrigin().DistTo(GetAbsOrigin()) < ASW_MARINE_USE_RADIUS);	// near enough?
}

void CASW_Sentry_Base::OnFiredShot()
{
	m_iAmmo--;
}

int CASW_Sentry_Base::OnTakeDamage( const CTakeDamageInfo &info )
{
	int r = BaseClass::OnTakeDamage(info);
	
	return r;
}

// explode if we die
void CASW_Sentry_Base::Event_Killed( const CTakeDamageInfo &info )
{
	m_takedamage = DAMAGE_NO;

	// explosion effect
	Vector vecPos = GetAbsOrigin() + Vector(0, 0, 30);
	CPASFilter filter( vecPos );

	te->Explosion( filter, 0.0,
		&vecPos, 
		g_sModelIndexFireball,
		2.0, 
		15,
		TE_EXPLFLAG_NONE,
		400.0f,	// radius
		150.0f );	// damage

	Vector vecForward = Vector(0, 0, -1);				
	trace_t		tr;
	UTIL_TraceLine ( vecPos, vecPos - Vector(0,0, 60), MASK_SHOT, 
		this, COLLISION_GROUP_NONE, &tr);

	if ((tr.m_pEnt != GetWorldEntity()) || (tr.hitbox != 0))
	{
		// non-world needs smaller decals
		if( tr.m_pEnt && !tr.m_pEnt->IsNPC() )
		{
			UTIL_DecalTrace( &tr, "SmallScorch" );
		}
	}
	else
	{
		UTIL_DecalTrace( &tr, "Scorch" );
	}

	UTIL_ASW_ScreenShake( vecPos, 25.0, 150.0, 1.0, 750, SHAKE_START );
	
	RadiusDamage ( CTakeDamageInfo( this, info.GetAttacker(), 150.0f, DMG_BLAST ), vecPos, 400.0f, CLASS_NONE, NULL );

	if (GetSentryTop())
	{
		UTIL_Remove(GetSentryTop());
	}

	BaseClass::Event_Killed(info);
}