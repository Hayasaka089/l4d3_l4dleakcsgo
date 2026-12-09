//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "dt_stack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CDatatableStack::CDatatableStack( CSendTablePrecalc *pPrecalc, unsigned char *pStructBase, int objectID )
{
	m_pPrecalc = pPrecalc;

	m_pStructBase = pStructBase;
	m_ObjectID = objectID;
	
	m_iCurProp = 0;
	m_pCurProp = NULL;

	m_bInitted = false;

#ifdef _DEBUG
	#if defined(PLATFORM_64BITS) || defined(TERROR)
    for ( int i = 0; i < (int)( sizeof( m_pProxies ) / sizeof( m_pProxies[0] ) ); ++i )
        m_pProxies[i] = GetDatatableStackUninitializedProxySentinel();
#else
    memset( m_pProxies, 0xFF, sizeof( m_pProxies ) );
#endif
#endif

	m_bLocalNetworkBackDoor = false;
}


void CDatatableStack::Init( bool bExplicitRoutes, bool bLocalNetworkBackDoor )
{
	m_bLocalNetworkBackDoor = bLocalNetworkBackDoor;

	if ( bExplicitRoutes )
	{
		#if defined(PLATFORM_64BITS) || defined(TERROR)
        for ( int i = 0; i < m_pPrecalc->m_ProxyPaths.Count(); ++i )
            m_pProxies[i] = GetDatatableStackUninitializedProxySentinel();
#else
        memset( m_pProxies, 0xFF, sizeof( m_pProxies[0] ) * m_pPrecalc->m_ProxyPaths.Count() );
#endif
	}
	else
	{
		// Walk down the tree and call all the datatable proxies as we hit them.
		RecurseAndCallProxies( &m_pPrecalc->m_Root, m_pStructBase );
	}

	m_bInitted = true;
}


