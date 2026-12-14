//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "func_areaportalwindow.h"
#include "entitylist.h"
#include "model_types.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// The server will still send entities through a window even after it opaque 
// to allow for net lag.
#define FADE_DIST_BUFFER	10


LINK_ENTITY_TO_CLASS( func_areaportalwindow, CFuncAreaPortalWindow );


IMPLEMENT_SERVERCLASS_ST( CFuncAreaPortalWindow, DT_FuncAreaPortalWindow )
	SendPropFloat( SENDINFO(m_flFadeDist), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_flFadeStartDist), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_flTranslucencyLimit), 0, SPROP_NOSCALE ),

	SendPropModelIndex(SENDINFO(m_iBackgroundModelIndex) ),
END_SEND_TABLE()


BEGIN_DATADESC( CFuncAreaPortalWindow )

	DEFINE_KEYFIELD( m_portalNumber, FIELD_INTEGER,	"portalnumber" ),
	DEFINE_KEYFIELD( m_flFadeStartDist,	FIELD_FLOAT,	"FadeStartDist" ),
	DEFINE_KEYFIELD( m_flFadeDist,	FIELD_FLOAT,	"FadeDist" ),
	DEFINE_KEYFIELD( m_flTranslucencyLimit,	FIELD_FLOAT,	"TranslucencyLimit" ),
	DEFINE_KEYFIELD( m_iBackgroundBModelName,FIELD_STRING,	"BackgroundBModel" ),
#ifdef TERROR
	DEFINE_FIELD( m_bHasFadeCover, FIELD_BOOLEAN ),
#endif
//	DEFINE_KEYFIELD( m_iBackgroundModelIndex,FIELD_INTEGER ),
	
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetFadeStartDistance", InputSetFadeStartDistance ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetFadeEndDistance", InputSetFadeEndDistance ),

END_DATADESC()




CFuncAreaPortalWindow::CFuncAreaPortalWindow()
{
	m_iBackgroundModelIndex = -1;
#ifdef TERROR
	m_bHasFadeCover = false;
#endif
}


CFuncAreaPortalWindow::~CFuncAreaPortalWindow()
{
}


void CFuncAreaPortalWindow::Spawn()
{
	Precache();

	engine->SetAreaPortalState( m_portalNumber, 1 );
}


void CFuncAreaPortalWindow::Activate()
{
	BaseClass::Activate();
	
#ifndef TERROR
	// Find our background model.
	CBaseEntity *pBackground = gEntList.FindEntityByName( NULL, m_iBackgroundBModelName );
	if( pBackground )
	{
		m_iBackgroundModelIndex  = modelinfo->GetModelIndex( STRING( pBackground->GetModelName() ) );
		pBackground->AddEffects( EF_NODRAW ); // we will draw for it.
	}
#endif

	// Find our target and steal its bmodel.
	CBaseEntity *pTarget = gEntList.FindEntityByName( NULL, m_target );
	if( pTarget )
	{
#ifdef TERROR
		const model_t *pModel = pTarget->GetModel();
		if ( pModel && modelinfo->GetModelType( pModel ) == mod_brush &&
			 modelinfo->GetModelMaterialCount( pModel ) > 0 )
		{
			SetModel( STRING(pTarget->GetModelName()) );
			SetAbsOrigin( pTarget->GetAbsOrigin() );
			SetAbsAngles( pTarget->GetAbsAngles() );
			m_bHasFadeCover = true;
			pTarget->AddEffects( EF_NODRAW );
		}
#else
		SetModel( STRING(pTarget->GetModelName()) );
		SetAbsOrigin( pTarget->GetAbsOrigin() );
		pTarget->AddEffects( EF_NODRAW ); // we will draw for it.
#endif
	}
#ifdef TERROR
	// Do not hide an optional foreground brush if the primary cover could
	// not be acquired, or if the foreground is not a valid brush model.
	if ( m_bHasFadeCover )
	{
		CBaseEntity *pBackground = gEntList.FindEntityByName( NULL, m_iBackgroundBModelName );
		if ( pBackground )
		{
			const model_t *pModel = pBackground->GetModel();
			if ( pModel && modelinfo->GetModelType( pModel ) == mod_brush &&
				 modelinfo->GetModelMaterialCount( pModel ) > 0 )
			{
				m_iBackgroundModelIndex = pBackground->GetModelIndex();
				pBackground->AddEffects( EF_NODRAW );
			}
		}
	}
	DispatchUpdateTransmitState();
#endif
}

#ifdef TERROR
int CFuncAreaPortalWindow::UpdateTransmitState()
{
	// A closed portal must not remove its own cover from the client's PVS.
	if ( m_bHasFadeCover )
		return SetTransmitState( FL_EDICT_ALWAYS );
	return BaseClass::UpdateTransmitState();
}
#endif


bool CFuncAreaPortalWindow::IsWindowOpen( const CUtlVector< Vector > &vecOrigins, float fovDistanceAdjustFactor )
{
	float flClosestDistance = FLT_MAX;
	for ( int i = 0; i < vecOrigins.Count(); ++i )
	{
		float flDist = CollisionProp()->CalcDistanceFromPoint( vecOrigins[ i ] );
		if ( flDist < flClosestDistance )
		{
			flClosestDistance = flDist;
		}
	}

	if ( flClosestDistance == FLT_MAX )
		return false;

	flClosestDistance *= fovDistanceAdjustFactor;
	return ( flClosestDistance <= (m_flFadeDist + FADE_DIST_BUFFER) );
}


bool CFuncAreaPortalWindow::UpdateVisibility( const CUtlVector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient )
{
#ifdef TERROR
	// Named covers may be missing or have zero drawable BSP faces. Never
	// remove the world behind an invisible cover. Targetless authored portals
	// retain their original distance/plane visibility policy.
	if ( m_target != NULL_STRING && !m_bHasFadeCover )
	{
		bIsOpenOnClient = true;
		return true;
	}
#endif
	if ( IsWindowOpen( vecOrigins, fovDistanceAdjustFactor ) )
	{
		return BaseClass::UpdateVisibility( vecOrigins, fovDistanceAdjustFactor, bIsOpenOnClient );
	}
	else
	{
		bIsOpenOnClient = false;
		return false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Changes the fade start distance 
// Input: float distance in inches
//-----------------------------------------------------------------------------
void CFuncAreaPortalWindow::InputSetFadeStartDistance( inputdata_t &inputdata )
{
	m_flFadeStartDist = inputdata.value.Float();
}

//-----------------------------------------------------------------------------
// Purpose: Changes the fade end distance
// Input: float distance in inches
//-----------------------------------------------------------------------------
void CFuncAreaPortalWindow::InputSetFadeEndDistance( inputdata_t &inputdata )
{
	m_flFadeDist = inputdata.value.Float();
}
