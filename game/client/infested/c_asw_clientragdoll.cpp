#include "cbase.h"
#include "c_asw_clientragdoll.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BEGIN_DATADESC( C_ASW_ClientRagdoll )
	DEFINE_FIELD( m_fASWGibTime, FIELD_TIME ),
	DEFINE_FIELD( m_iSourceEntityIndex, FIELD_INTEGER ),
END_DATADESC()

C_ASW_ClientRagdoll::C_ASW_ClientRagdoll( bool bRestoring ) : BaseClass( bRestoring )
{
	
}

void C_ASW_ClientRagdoll::ClientThink( void )
{
	BaseClass::ClientThink();

	if ( m_fASWGibTime > 0 && gpGlobals->curtime > m_fASWGibTime )
	{
		// should gib this
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, entindex(), "ASW_Drone.GibSplatLight" );
		UTIL_ASW_ClientsideGib(this);
		Release();
	}
}