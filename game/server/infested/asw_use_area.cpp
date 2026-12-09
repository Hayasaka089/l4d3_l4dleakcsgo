#include "cbase.h"
#include "asw_shareddefs.h"
#include "asw_use_area.h"
#include "asw_player.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//LINK_ENTITY_TO_CLASS( trigger_asw_door_area, CASW_Door_Area );


BEGIN_DATADESC( CASW_Use_Area )
	DEFINE_KEYFIELD( m_iUseTargetName, FIELD_STRING, "usetargetname" ),
	DEFINE_FIELD( m_hUseTarget, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bUseAreaEnabled, FIELD_BOOLEAN ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST(CASW_Use_Area, DT_ASW_Use_Area)	
	SendPropEHandle (SENDINFO(m_hUseTarget)),
	SendPropBool (SENDINFO(m_bUseAreaEnabled)),
END_SEND_TABLE()

CASW_Use_Area::CASW_Use_Area()
{
	AddEFlags( EFL_FORCE_CHECK_TRANSMIT );
	m_bUseAreaEnabled = true;
}

//-----------------------------------------------------------------------------
// Purpose: Called when spawning, after keyvalues have been handled.
//-----------------------------------------------------------------------------
void CASW_Use_Area::Spawn( void )
{
	m_bUseAreaEnabled = !m_bDisabled;
	m_bDisabled = false;	// don't allow normal triggerish disabling
	BaseClass::Spawn();

	InitTrigger();

	if (m_flWait <= 0)
	{		
		m_flWait = 0.2;
	}	

	ASSERTSZ(m_iHealth == 0, "trigger_multiple with health");
		
	AddEFlags( EFL_FORCE_CHECK_TRANSMIT );
	
	// find the target this use area is attached to
	m_hUseTarget = gEntList.FindEntityByName(NULL, m_iUseTargetName, NULL);
	//Assert(!m_hUseTarget);
}

int CASW_Use_Area::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	return FL_EDICT_ALWAYS;
}

int CASW_Use_Area::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );	
}

bool CASW_Use_Area::IsUsable(CBaseEntity *pUser)
{
	return m_bUseAreaEnabled.Get() && CollisionProp()->IsPointInBounds(pUser->WorldSpaceCenter());
}

void CASW_Use_Area::ActivateMultiTrigger(CBaseEntity *pActivator)
{
	if (GetNextThink() > gpGlobals->curtime)
		return;         // still waiting for reset time

	m_hActivator = pActivator;

	m_OnTrigger.FireOutput(m_hActivator, this);

	if (m_flWait > 0)
	{
		SetThink( &CTriggerMultiple::MultiWaitOver );
		SetNextThink( gpGlobals->curtime + m_flWait );
	}
}

void CASW_Use_Area::InputEnable( inputdata_t &inputdata )
{
	m_bUseAreaEnabled = true;
}

void CASW_Use_Area::InputDisable( inputdata_t &inputdata )
{
	m_bUseAreaEnabled = false;
}

void CASW_Use_Area::InputToggle( inputdata_t &inputdata )
{	
	m_bUseAreaEnabled = !(m_bUseAreaEnabled.Get());
}