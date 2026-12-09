// NextBotMovementPhysics.h
// Allows NextBot to use player movement physics
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _NEXT_BOT_MOVE_PHYS_H_
#define _NEXT_BOT_MOVE_PHYS_H_

#include "cs_gamemovement.h"

class NextBot;

//----------------------------------------------------------------------------------------------------------------
/**
 * Data to allow NextBot to use full player movement physics
 */
class NextBotMovementPhysics : public IPlayerMovement, public ICSPlayerMovement
{
public:
	NextBotMovementPhysics( NextBot *owner );
	virtual ~NextBotMovementPhysics() { }

	virtual int GetUserID( void ) const							{ return 0; }

	virtual bool CanUseLadders( void ) const					{ return true; }
	virtual void DoAnimationEvent( PlayerAnimEvent_t event )	{}

	// Pass-thrus to data that lives in the player due to save/load concerns
	virtual int GetStuckLast( void ) const	{ return m_stuckLast; }
	virtual void SetStuckLast( int val )	{ m_stuckLast = val; }

	virtual float GetWaterJumpTime( void ) const	{ return m_flWaterJumpTime; }
	virtual void SetWaterJumpTime( float val )		{ m_flWaterJumpTime = val; }

	virtual Vector& GetWaterJumpVel( void )					{ return m_vecWaterJumpVel; }
	virtual const Vector& GetWaterJumpVel( void ) const		{ return m_vecWaterJumpVel; }
	virtual void SetWaterJumpVel( const Vector& val )		{ m_vecWaterJumpVel = val; }

	virtual float GetSwimSoundTime( void ) const	{ return m_flSwimSoundTime; }
	virtual void SetSwimSoundTime( float val )		{ m_flSwimSoundTime = val; }

	virtual const Vector& GetLadderNormal( void ) const		{ return m_vecLadderNormal; }
	virtual void SetLadderNormal( const Vector& val )		{ m_vecLadderNormal = val; }

	virtual float GetStepSoundTime( void ) const	{ return m_flStepSoundTime; }
	virtual void SetStepSoundTime( float val )		{ m_flStepSoundTime = val; }

	// Accessors to data that lives in m_Local for players
	virtual int CurrentCommandNumber( void )	{ return gpGlobals->tickcount; }
	virtual bool IsDucked( void ) const			{ return m_ducked; }
	virtual bool IsDucking( void ) const		{ return m_ducking; }
	virtual void SetDucked( bool ducked )		{ m_ducked = ducked; }
	virtual void SetDucking( bool ducking )		{ m_ducking = ducking; }
	virtual const QAngle& GetPunchAngle( void ) { return vec3_angle; }
	virtual void SetPunchAngle( const QAngle &punchAngle )	{}
	virtual void SetPunchAngle( int axis, float value )		{}
	virtual const QAngle& GetPunchAngleVel( void )		{ return vec3_angle; }
	virtual void SetPunchAngleVel( const QAngle& vel )	{}
	virtual float GetDuckTime( void )		{ return m_duckTime; }
	virtual void SetDuckTime( float t )		{ m_duckTime = t; }
	virtual float GetDuckJumpTime( void )	{ return m_duckJumpTime; }
	virtual void SetDuckJumpTime( float t )	{ m_duckJumpTime = t; }
	virtual float GetJumpTime( void )		{ return m_jumpTime; }
	virtual void SetJumpTime( float t )		{ m_jumpTime = t; }
	virtual float GetStepSize( void ) const { return 18.0f; }
	virtual bool IsPlayerDead( void ) const { return !m_me->IsAlive(); }
	virtual bool IsMovementSlowed( void ) const { return false; }
	virtual bool InDuckJump( void ) const	{ return m_inDuckJump; }
	virtual void SetInDuckJump( bool val )	{ m_inDuckJump = val; }
	virtual float GetFallVelocity( void )	{ return m_fallVelocity; }
	virtual void SetFallVelocity( float vel ) { m_fallVelocity = vel; }
	virtual bool AutoMovementAllowed( void ) { return true; }
	virtual int GetStepSide( void ) const	{ return m_stepSide; }
	virtual void SetStepSide( int side )	{ m_stepSide = side; }

	// Bounding box
	virtual const Vector GetPlayerMins( void ) const;
	virtual const Vector GetPlayerMaxs( void ) const;

	virtual void UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity ) {}
	virtual void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force ) {}

private:
	NextBot *m_me;

	int		m_stuckLast;
	float	m_flStepSoundTime;	// time to check for next footstep sound
	float	m_flWaterJumpTime;
	Vector	m_vecWaterJumpVel;
	float	m_flSwimSoundTime;
	Vector	m_vecLadderNormal;

	bool	m_ducked;
	bool	m_ducking;
	float	m_duckTime;
	float	m_duckJumpTime;
	float	m_jumpTime;
	bool	m_inDuckJump;
	float	m_fallVelocity;
	int		m_stepSide;
};


#endif // _NEXT_BOT_MOVE_PHYS_H_
