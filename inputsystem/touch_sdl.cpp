//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Android SDL touch implementation for inputsystem
//
//===========================================================================//

#include "inputsystem.h"
#include "tier1/convar.h"
#include "tier0/icommandline.h"
#include "SDL.h"
#include "SDL_touch.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Forward SDL finger events into the input-system queue. SDL finger IDs are
// opaque 64-bit values, so map them to a bounded set of stable engine slots.
//-----------------------------------------------------------------------------
static int TouchSDLWatcher( void *userInfo, SDL_Event *event )
{
	CInputSystem *pInputSystem = (CInputSystem *)userInfo;
	if ( !event || !pInputSystem )
		return 1;

	switch ( event->type )
	{
	case SDL_FINGERDOWN:
		pInputSystem->FingerEvent( IE_FingerDown, (int64)event->tfinger.fingerId, event->tfinger.x, event->tfinger.y, event->tfinger.dx, event->tfinger.dy );
		break;

	case SDL_FINGERUP:
		pInputSystem->FingerEvent( IE_FingerUp, (int64)event->tfinger.fingerId, event->tfinger.x, event->tfinger.y, event->tfinger.dx, event->tfinger.dy );
		break;

	case SDL_FINGERMOTION:
		pInputSystem->FingerEvent( IE_FingerMotion, (int64)event->tfinger.fingerId, event->tfinger.x, event->tfinger.y, event->tfinger.dx, event->tfinger.dy );
		break;
	}

	return 1;
}

//-----------------------------------------------------------------------------
void CInputSystem::InitializeTouch( void )
{
	if ( m_bTouchInitialized )
		ShutdownTouch();

	if ( CommandLine() && CommandLine()->FindParm( "-notouch" ) )
		return;

	V_memset( m_touchAccumX, 0, sizeof( m_touchAccumX ) );
	V_memset( m_touchAccumY, 0, sizeof( m_touchAccumY ) );
	V_memset( m_touchFingerIds, 0, sizeof( m_touchFingerIds ) );
	V_memset( m_touchFingerActive, 0, sizeof( m_touchFingerActive ) );

	SDL_AddEventWatch( TouchSDLWatcher, this );
	m_bTouchInitialized = true;
}

//-----------------------------------------------------------------------------
void CInputSystem::ShutdownTouch()
{
	if ( !m_bTouchInitialized )
		return;

	SDL_DelEventWatch( TouchSDLWatcher, this );
	m_bTouchInitialized = false;

	V_memset( m_touchAccumX, 0, sizeof( m_touchAccumX ) );
	V_memset( m_touchAccumY, 0, sizeof( m_touchAccumY ) );
	V_memset( m_touchFingerIds, 0, sizeof( m_touchFingerIds ) );
	V_memset( m_touchFingerActive, 0, sizeof( m_touchFingerActive ) );
}

//-----------------------------------------------------------------------------
bool CInputSystem::GetTouchAccumulators( int fingerId, float &dx, float &dy )
{
	if ( fingerId < 0 || fingerId >= TOUCH_FINGER_MAX_COUNT )
	{
		dx = dy = 0.0f;
		return false;
	}

	dx = m_touchAccumX[fingerId];
	dy = m_touchAccumY[fingerId];
	m_touchAccumX[fingerId] = 0.0f;
	m_touchAccumY[fingerId] = 0.0f;
	return true;
}

//-----------------------------------------------------------------------------
void CInputSystem::FingerEvent( int eventType, int64 fingerId, float x, float y, float dx, float dy )
{
	if ( !m_bTouchInitialized )
		return;

	int touchSlot = -1;
	for ( int i = 0; i < TOUCH_FINGER_MAX_COUNT; ++i )
	{
		if ( m_touchFingerActive[i] && m_touchFingerIds[i] == fingerId )
		{
			touchSlot = i;
			break;
		}
	}

	if ( eventType == IE_FingerDown && touchSlot < 0 )
	{
		for ( int i = 0; i < TOUCH_FINGER_MAX_COUNT; ++i )
		{
			if ( !m_touchFingerActive[i] )
			{
				touchSlot = i;
				m_touchFingerActive[i] = true;
				m_touchFingerIds[i] = fingerId;
				m_touchAccumX[i] = m_touchAccumY[i] = 0.0f;
				break;
			}
		}
	}

	if ( touchSlot < 0 )
		return;

	if ( eventType == IE_FingerUp )
	{
		m_touchAccumX[touchSlot] = 0.0f;
		m_touchAccumY[touchSlot] = 0.0f;
	}
	else
	{
		m_touchAccumX[touchSlot] += dx;
		m_touchAccumY[touchSlot] += dy;
	}

	int xBits, yBits;
	memcpy( &xBits, &x, sizeof( xBits ) );
	memcpy( &yBits, &y, sizeof( yBits ) );
	PostEvent( eventType, m_nLastSampleTick, touchSlot, xBits, yBits );

	if ( eventType == IE_FingerUp )
	{
		m_touchFingerActive[touchSlot] = false;
		m_touchFingerIds[touchSlot] = 0;
		m_touchAccumX[touchSlot] = 0.0f;
		m_touchAccumY[touchSlot] = 0.0f;
	}
}