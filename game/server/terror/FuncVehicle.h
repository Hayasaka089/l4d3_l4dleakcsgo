#ifndef TERROR_FUNCVEHICLE_H
#define TERROR_FUNCVEHICLE_H
#pragma once
#include "baseentity.h"
#include "entityoutput.h"

// GoldSrc brush vehicle: local -X is the nose; flags match func_tracktrain.
class CFuncVehicle : public CBaseEntity
{
  public:
	DECLARE_CLASS( CFuncVehicle, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CFuncVehicle();
	void Spawn();
	void Precache();
	void UpdateOnRemove();
	void OnRestore();
	int ObjectCaps()
	{
		return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_DIRECTIONAL_USE |
		       FCAP_USE_ONGROUND;
	}

	bool OnControls( CBaseEntity *test );
	void SetControls( CBaseEntity *controls );
	void Use( CBaseEntity *, CBaseEntity *, USE_TYPE, float );
	void Blocked( CBaseEntity *other );
	void Find();
	void Next();
	void Drive( CBasePlayer *player );
	bool BlocksDriverWeapons( CBasePlayer *player ) const;
	bool IsDriver( CBasePlayer *player ) const
	{
		return m_driver.Get() == player;
	}

	void VPhysicsCollision( int index, gamevcollisionevent_t *event );
	float GetMaxSpeed() const
	{
		return m_maxSpeed;
	}

	void InputStart( inputdata_t & );
	void InputStop( inputdata_t & );
	void InputToggle( inputdata_t & );
	void InputReverse( inputdata_t & );
	void InputSetSpeed( inputdata_t & );
	void InputSetSpeedReal( inputdata_t & );
	void InputLock( inputdata_t & );
	void InputUnlock( inputdata_t & );
	void InputReset( inputdata_t & );
	void InputSetPhysicsMode( inputdata_t & );

  private:
	// Driver ownership and mapper events are serviced outside physics callbacks.
	void ReleaseDriver();
	void AttachDriver();
	void DetachDriver();
	void UpdateTravelEvents();
	void QueueImpact( CBaseEntity *other, float speed );
	void Throttle( float value );
	bool ConfigureMovement( int mode );
	void PhysicsDrive();
	void ResetVehicle();
	void ChangeSpeed( float speed );
	void UpdateSound();
	void StopSound();
	float m_maxSpeed, m_length, m_width, m_height, m_startSpeed, m_volume, m_bank, m_damage;
	float m_nextThrottle, m_nextSteer, m_acceleratorDecay, m_steeringDecay, m_launchTime, m_nextSound;
	int m_sounds, m_acceleration, m_turn;
	CNetworkVar( int, m_physicsMode );
	float m_physicsMass;
	bool m_soundPlaying;
	int m_pendingPhysicsMode;
	bool m_pendingReset;
	CHandle<CBaseEntity> m_modeActivator;
	Vector m_controlMins, m_controlMaxs, m_spawnOrigin;
	QAngle m_spawnAngles;
	string_t m_soundName;
	CNetworkHandle( CBasePlayer, m_driver );
	CNetworkVector( m_driverLocalOrigin );
	CNetworkVar( bool, m_blockWeapons );
	CHandle<CBaseCombatWeapon> m_holsteredWeapon;
	bool m_driverAttached;
	int m_driverMoveType;
	CHandle<CBaseEntity> m_impactEntity;
	float m_impactSpeed, m_nextImpact, m_fallStart;
	bool m_airborne, m_inWater;
	COutputEvent m_OnCollision, m_OnFall, m_OnLand, m_OnEnterWater, m_OnExitWater, m_OnReset;
	COutputFloat m_OnImpactSpeed, m_OnFallDuration;
	COutputEvent m_OnStart, m_OnStop, m_OnDriverEnter, m_OnDriverExit, m_OnBlocked;
	COutputFloat m_OnSpeedChanged;
	COutputInt m_OnPhysicsModeChanged;
};

class CFuncVehicleControls : public CBaseEntity
{
  public:
	DECLARE_CLASS( CFuncVehicleControls, CBaseEntity );
	DECLARE_DATADESC();
	void Spawn();
	void Find();
};
#endif
