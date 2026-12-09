#ifndef _INCLUDED_ASW_ROCKET_H
#define _INCLUDED_ASW_ROCKET_H

#include "basehlcombatweapon.h"

class RocketTrail;

class CASW_Rocket : public CBaseCombatCharacter
{
	DECLARE_CLASS( CASW_Rocket, CBaseCombatCharacter );
	DECLARE_SERVERCLASS();
public:
	static const int EXPLOSION_RADIUS = 200;

	CASW_Rocket();
	virtual ~CASW_Rocket();

	Class_T Classify( void ) { return CLASS_MISSILE; }
	
	void	Spawn( void );
	void	Precache( void );
	void	MissileTouch( CBaseEntity *pOther );
	void	Explode( void );
	void	ShotDown( void );
	void	AccelerateThink( void );
	void	AugerThink( void );
	void	IgniteThink( void );
	void	SeekThink( void );
	void	DumbFire( void );
	void	SetGracePeriod( float flGracePeriod );

	int		OnTakeDamage_Alive( const CTakeDamageInfo &info );
	void	Event_Killed( const CTakeDamageInfo &info );
	
	virtual float	GetDamage() { return m_flDamage; }
	virtual void	SetDamage(float flDamage) { m_flDamage = flDamage; }

	unsigned int PhysicsSolidMaskForEntity( void ) const;	

	static CASW_Rocket *Create( float fDamage, const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pentOwner );

	void CreateDangerSounds( bool bState ){ m_bCreateDangerSounds = bState; }

	void FindHomingPosition( Vector *pTarget );

	EHANDLE m_hHomingTarget;
	virtual void DrawDebugGeometryOverlays();

protected:
	virtual void DoExplosion(bool bHitwall);
	virtual int AugerHealth() { return m_iMaxHealth - 20; }

	// Creates the smoke trail
	void CreateSmokeTrail( void );	

	CHandle<RocketTrail>	m_hRocketTrail;
	float					m_flAugerTime;		// Amount of time to auger before blowing up anyway
	float					m_flMarkDeadTime;
	float					m_flDamage;

	float GetLifeFraction();
	float m_fSpawnTime;
	float m_fDieTime;

private:
	float					m_flGracePeriodEndsAt;
	bool					m_bCreateDangerSounds;

	DECLARE_DATADESC();
};

#endif // _INCLUDED_ASW_ROCKET_H