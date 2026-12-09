#include "cbase.h"
#include "c_asw_sentry_top.h"
#include <vgui/isurface.h>
#include <vgui_controls/panel.h>
#include "c_te_legacytempents.h"
#include "c_asw_fx.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Sentry_Top, DT_ASW_Sentry_Top, CASW_Sentry_Top)
	
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Sentry_Top )

END_PREDICTION_DATA()

C_ASW_Sentry_Top::C_ASW_Sentry_Top()
{

}

int C_ASW_Sentry_Top::GetMuzzleAttachment( void )
{
	return LookupAttachment( "muzzle" );
}

float C_ASW_Sentry_Top::GetMuzzleFlashScale( void )
{
	return 2.0f;
}

void C_ASW_Sentry_Top::ProcessMuzzleFlashEvent()
{
	// attach muzzle flash particle system effect
	int iAttachment = GetMuzzleAttachment();		
	
	if ( iAttachment > 0 )
	{		
//#ifndef _DEBUG
		float flScale = GetMuzzleFlashScale();
		FX_ASW_MuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );	
//#endif
	}
	Vector attachOrigin;
	QAngle attachAngles;
	
	if( GetAttachment( LookupAttachment("eject1"), attachOrigin, attachAngles ) )
	{				
		tempents->EjectBrass( attachOrigin, attachAngles, GetAbsAngles(), 1 );		// 0 = brass shells, 2 = grey shells, 3 = plastic shotgun shell casing
	}
	BaseClass::ProcessMuzzleFlashEvent();
}