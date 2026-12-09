#ifndef _DEFINED_ASW_FLAMER_PROJECTILE_H
#define _DEFINED_ASW_FLAMER_PROJECTILE_H
#pragma once

#ifdef CLIENT_DLL
#define CBaseEntity C_BaseEntity
#endif

class CSprite;
class CSpriteTrail;

class CASW_Flamer_Projectile : public CBaseCombatCharacter
{
	DECLARE_CLASS( CASW_Flamer_Projectile, CBaseCombatCharacter );

#if !defined( CLIENT_DLL )
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
#endif
					
	CASW_Flamer_Projectile();
	virtual ~CASW_Flamer_Projectile( void );

public:
	void	Spawn( void );
	virtual void UpdateOnRemove();
	void	OnRestore( void );
	void	Precache( void );
	bool	CreateVPhysics( void );
	void	CreateEffects( void );
	void	KillEffects();
	void	CollideThink();
	void FlameHit( CBaseEntity *pOther, const Vector &vecHitPos, bool bOnlyHurtUnignited );
	//void	SetVelocity( const Vector &velocity, const AngularImpulse &angVelocity );
	//void	VPhysicsUpdate( IPhysicsObject *pPhysics );
	unsigned int PhysicsSolidMaskForEntity() const;
	void	ProjectileTouch( CBaseEntity *pOther );
	virtual void PhysicsSimulate( void );
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );

	static CASW_Flamer_Projectile *Flamer_Projectile_Create( int iDamage, const Vector &position, const QAngle &angles, const Vector &velocity, const AngularImpulse &angVelocity, CBaseEntity *pOwner );

protected:
	CHandle<CSprite>		m_pMainGlow;
	CHandle<CSpriteTrail>	m_pGlowTrail;
	CBaseEntity* m_pLastHitEnt;

	int		m_iDamage;
	bool	m_inSolid;
	float m_fDieTime;
	Vector m_vecOldPos;
};


#endif // _DEFINED_ASW_FLAMER_PROJECTILE_H
