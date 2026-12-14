//============ Copyright (c) Valve Corporation, All rights reserved. ============
#include "cbase.h"
#include "game_timescale_shared.h"
#if defined( TERROR ) && !defined( CLIENT_DLL )
#include "recipientfilter.h"
#endif

#ifdef CLIENT_DLL
	#include "c_user_message_register.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CGameTimescale g_GameTimescale;
CGameTimescale* GameTimescale() { return &g_GameTimescale; }


CGameTimescale::CGameTimescale( void ) : CAutoGameSystemPerFrame( "CGameTimescale" )
{
	m_flLastUpdateRealtime = 0.0f;
}

CGameTimescale::~CGameTimescale()
{
}


bool CGameTimescale::Init()
{
	ResetTimescale();

	return true;
}

void CGameTimescale::Shutdown()
{
	ResetTimescale();
}

#ifdef CLIENT_DLL
	void CGameTimescale::Update( float frametime )
	{
		UpdateTimescale();
	}
#else
	void CGameTimescale::FrameUpdatePostEntityThink()
	{
		UpdateTimescale();
	}
#endif

void CGameTimescale::LevelInitPostEntity()
{
	ResetTimescale();
}

void CGameTimescale::LevelShutdownPostEntity()
{
	ResetTimescale();
}

void CGameTimescale::SetCurrentTimescale( float flTimescale )
{
	// A hard set also cancels any in-progress blend. In TERROR the server
	// must send the final value even if its own ramp has already completed:
	// remote clients blend independently and may still be in slow motion.
#ifndef TERROR
	if ( m_flCurrentTimescale == flTimescale && m_flDesiredTimescale == flTimescale )
		return;
#endif

	// No ramp in/out, just set it!
	m_flDesiredTimescale = flTimescale;
	m_flCurrentTimescale = m_flDesiredTimescale;
	m_flBlendRate = m_flMinBlendRate;
	m_flLastUpdateRealtime = 0.0f;

	// The remote client has its own engine clock. Updating only the shared
	// bookkeeping would leave that clock at the previous slow-motion value.
	engine->SetTimescale( m_flCurrentTimescale );

#ifndef CLIENT_DLL
	// Pass the change info to the client so it can do prediction
	CReliableBroadcastRecipientFilter filter;
	UserMessageBegin( filter, "CurrentTimescale" );
		WRITE_FLOAT( m_flCurrentTimescale );
	MessageEnd();
#endif
}

#if defined( TERROR ) && !defined( CLIENT_DLL )
void CGameTimescale::SynchronizeClient( CBasePlayer *player )
{
	if ( !player || player->IsBot() )
		return;
	CSingleUserRecipientFilter filter( player );
	filter.MakeReliable();
	UserMessageBegin( filter, "CurrentTimescale" );
		WRITE_FLOAT( m_flCurrentTimescale );
	MessageEnd();
	if ( m_flCurrentTimescale != m_flDesiredTimescale )
	{
		UserMessageBegin( filter, "DesiredTimescale" );
			WRITE_FLOAT( m_flDesiredTimescale );
			WRITE_FLOAT( m_flAcceleration );
			WRITE_FLOAT( m_flMinBlendRate );
			WRITE_FLOAT( m_flBlendDeltaMultiplier );
		MessageEnd();
	}
}
#endif

void CGameTimescale::SetDesiredTimescale( float flTimescale, float flAcceleration, float flMinBlendRate, float flBlendDeltaMultiplier )
{
	if ( m_flDesiredTimescale == flTimescale && 
		 m_flAcceleration == flAcceleration && 
		 m_flMinBlendRate == flMinBlendRate && 
		 m_flBlendDeltaMultiplier == flBlendDeltaMultiplier )
	{
		return;
	}

	m_flDesiredTimescale = flTimescale;
	m_flAcceleration = flAcceleration;
	m_flMinBlendRate = flMinBlendRate;
	m_flBlendDeltaMultiplier = flBlendDeltaMultiplier;

#ifndef CLIENT_DLL
	// Pass the change info to the client so it can do prediction
	CReliableBroadcastRecipientFilter filter;
	UserMessageBegin( filter, "DesiredTimescale" );
		WRITE_FLOAT( m_flDesiredTimescale );
		WRITE_FLOAT( m_flAcceleration );
		WRITE_FLOAT( m_flMinBlendRate );
		WRITE_FLOAT( m_flBlendDeltaMultiplier );
	MessageEnd();
#endif
}


void CGameTimescale::UpdateTimescale( void )
{
	if ( engine->IsPaused() )
	{
		m_flLastUpdateRealtime = gpGlobals->realtime;
		return;
	}

	if ( m_flCurrentTimescale == m_flDesiredTimescale || m_flLastUpdateRealtime == 0.0f )
	{
		m_flBlendRate = m_flMinBlendRate;
		m_flLastUpdateRealtime = gpGlobals->realtime;
		return;
	}

	// We have to use real time so that the blending speed isn't different as the timescale changes
	float flTimeChange = MAX( 0.0f, gpGlobals->realtime - m_flLastUpdateRealtime );
	m_flLastUpdateRealtime = gpGlobals->realtime;

	float flDelta = m_flBlendDeltaMultiplier * MAX( m_flMinBlendRate, fabsf( m_flDesiredTimescale - m_flCurrentTimescale ) );

	if ( m_flBlendRate > flDelta )
	{
		m_flBlendRate = flDelta;
	}
	else
	{
		m_flBlendRate = Approach( flDelta, m_flBlendRate, m_flAcceleration );
	}

	m_flCurrentTimescale = Approach( m_flDesiredTimescale, m_flCurrentTimescale, flTimeChange * m_flBlendRate );

#if defined( TERROR ) && !defined( CLIENT_DLL )
	// End independently interpolated client clocks at the exact server value.
	if ( m_flCurrentTimescale == m_flDesiredTimescale )
	{
		SetCurrentTimescale( m_flDesiredTimescale );
		return;
	}
#endif
	engine->SetTimescale( m_flCurrentTimescale );

//#ifndef CLIENT_DLL
//	DevMsg( "GameTimescale: rate %.4f | scale %.4f\n", m_flBlendRate, m_flCurrentTimescale );
//#endif
}

void CGameTimescale::ResetTimescale( void )
{
	m_flDesiredTimescale = 1.0f;
	m_flCurrentTimescale = 1.0f;

	m_flAcceleration = GAME_TIMESCALE_DEFAULT_ACCELERATION;
	m_flMinBlendRate = GAME_TIMESCALE_DEFAULT_MIN_BLEND_RATE;
	m_flBlendDeltaMultiplier = GAME_TIMESCALE_DEFAULT_BLEND_DELTA_MULTIPLIER;
	m_flBlendRate = m_flMinBlendRate;

	m_flLastUpdateRealtime = 0.0f;

	engine->SetTimescale( 1.0f );
}


#ifdef CLIENT_DLL
void __MsgFunc_CurrentTimescale( bf_read &msg )
{
	const float scale = msg.ReadFloat();
	if ( !msg.IsOverflowed() && IsFinite( scale ) && scale >= 0.0f )
		GameTimescale()->SetCurrentTimescale( scale );
}
USER_MESSAGE_REGISTER( CurrentTimescale );

void __MsgFunc_DesiredTimescale( bf_read &msg )
{
	float flDesiredTimescale = msg.ReadFloat();
	float flAcceleration = msg.ReadFloat();
	float flMinBlendRate = msg.ReadFloat();
	float flBlendDeltaMultiplier = msg.ReadFloat();

	if ( !msg.IsOverflowed() && IsFinite( flDesiredTimescale ) && flDesiredTimescale >= 0.0f &&
		IsFinite( flAcceleration ) && flAcceleration >= 0.0f &&
		IsFinite( flMinBlendRate ) && flMinBlendRate >= 0.0f &&
		IsFinite( flBlendDeltaMultiplier ) && flBlendDeltaMultiplier >= 0.0f )
		GameTimescale()->SetDesiredTimescale( flDesiredTimescale, flAcceleration, flMinBlendRate, flBlendDeltaMultiplier );
}
USER_MESSAGE_REGISTER( DesiredTimescale );
#endif
