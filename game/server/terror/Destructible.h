#ifndef TERROR_DESTRUCTIBLE_H
#define TERROR_DESTRUCTIBLE_H
#include "baseentity.h"
#include "terror/DestructionGeometry.h"
#define DESTRUCTION_MAX_CUTS 32

// All geometry is compiled into non-world convex brush models. No runtime BSP edits.
class CDestructible : public CBaseEntity
{
  public:
	DECLARE_CLASS( CDestructible, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CDestructible();
	~CDestructible();
	void Spawn();
	void Precache() OVERRIDE;
	void Activate();
	void OnRestore();
	int OnTakeDamage( const CTakeDamageInfo &info );
	void VPhysicsCollision( int index, gamevcollisionevent_t *event );
	void QueuePhysicsImpact( CBaseEntity *striker, CBaseEntity *attacker, const Vector &position,
	                         const Vector &velocity, float speed, float mass );
	void Service();
	void QueueDetach( bool collapse, const Vector &velocity );
	Vector BodyTarget( const Vector &position, bool noisy = true ) OVERRIDE;
	bool ClosestPoint( const Vector &position, Vector &nearest, Vector *outward = NULL );
	void InputEnable( inputdata_t & );
	void InputDisable( inputdata_t & );
	void InputApplyDamage( inputdata_t & );
	void InputFracture( inputdata_t & );
	void InputDetach( inputdata_t & );
	void InputCollapse( inputdata_t & );
	bool Attached() const
	{
		return m_state == 0 && !m_pendingDetach;
	}
	bool IsRubble() const { return m_state != 0 || m_fragmentParent.Get() != NULL; }

	bool Enabled() const
	{
		return m_enabled;
	}

	bool AllowsBlast() const
	{
		return m_enabled && ( m_damageMask & 1 ) && m_blastScale > 0;
	}

	int CellID() const
	{
		return m_cellID;
	}

	string_t Group() const
	{
		return m_group;
	}

	string_t Connections() const
	{
		return m_connections;
	}

	float Capacity() const
	{
		// Reevaluate heat loads in stages instead of invalidating a large
		// contact scan every time a new visual char value is sent.
		const float heat = int( m_charAmount.Get() * 8.0f ) / 8.0f;
		return m_supportMass * ( 1.0f - m_burnWeakening * heat );
	}

	float Mass() const;
	float PieceCapacity( float mass, const DestructionGeometry::Solid &worldSolid ) const;
	int Revision() const
	{
		return m_version;
	}

	int CutCount() const
	{
		return m_cutCount;
	}

	void NavAuthoring( bool open );
	bool Runtime() const
	{
		return m_cellID == 0;
	}

	void LocalizedDamage( const CTakeDamageInfo &, float radius, bool positionValid = false );
	bool TestCollision( const Ray_t &, unsigned int, trace_t & );
	void InputIgnite( inputdata_t & );
	void InputIgniteAt( inputdata_t & );
	void InputExtinguish( inputdata_t & );
	void IgniteAt( const Vector & );
	void ServiceBurn();
	std::vector<DestructionGeometry::Solid> Geometry(
	    int count = -1, std::vector<DestructionGeometry::Solid> *removed = NULL );
	void ServiceFragments();
	void RemovedGeometry( int cut, std::vector<DestructionGeometry::Solid> &out );
	bool RebuildRuntime();
	bool DetachRuntimePiece( int index );
	bool CollapseRuntime();
	bool StructuralWarning( bool unstable, const Vector &worldPosition );
	int UpdateTransmitState();
	void TraceAttack( const CTakeDamageInfo &, const Vector &, trace_t * );
	int m_pendingFragmentCut = -1, m_pendingFragmentNext = 0, m_pendingFragmentTotal = 0,
	    m_pendingFragmentSpan = 1;
	Vector m_fragmentVelocity;
	float m_nextCutAttempt = 0;
	Vector m_rejectedPosition;
	float m_rejectedRadius = -1;
	int m_rejectedVersion = -1;
	int m_replayCount = -1;
	int m_replayModel = -1;
	std::vector<DestructionGeometry::Solid> m_replayGeometry, m_replayRemoved;

  private:
	friend class CDestructionCollisionRetirement;
	bool ApplyPhysicsImpact( const CTakeDamageInfo &info, float radius );
	void BeginFragments( int cut, int span );
	void ExtinguishBurn();
	void UpdateCrack();
	bool CanIgnite() const;
	void ExposeToFire( CDestructible *source, const Vector &position );
	EHANDLE m_heatSource;
	float m_heatSince = 0, m_heatLast = 0, m_nextBurnVisual = 0;
	bool m_waterExtinguishes = true;
	float m_rainResponse = 1, m_rainWetness = 0;
	Vector m_burnAir;
	float m_fragmentDeadline = 0;
	float m_debrisSpawnWindow = .4f;
	float m_impactMinMass = 20, m_impactMinSpeed = 100, m_impactRadius = 0, m_impactCooldown = .25f;
#ifdef TERROR
	float m_tankScale = 1, m_tankRadius = 64;
#endif
	float m_burnInterval = 0, m_burnSpread = 84, m_burnErosion = 40, m_burnWeakening = .65f;
	CNetworkVar( int, m_state ); // 0 attached, 1 detached. Entity removal is authoritative cleanup.
	CNetworkVar( int, m_version );
	CNetworkVar( int, m_cellID );
	string_t m_group, m_connections, m_surface;
	float m_resistance, m_damage, m_mass, m_lifetime, m_supportMass;
	float m_pendingDamage, m_removeAt, m_lastCollision;
	bool m_enabled, m_pendingDetach, m_collapse, m_fractured;
	bool m_navPass, m_navOpen;
	Vector m_pendingVelocity;
	EHANDLE m_attacker;
	CNetworkVar( int, m_cutCount );
	CNetworkArray( Vector, m_cutPosition, DESTRUCTION_MAX_CUTS );
	CNetworkArray( float, m_cutRadius, DESTRUCTION_MAX_CUTS );
	CNetworkArray( int, m_cutSeed, DESTRUCTION_MAX_CUTS );
	CNetworkHandle( CDestructible, m_fragmentParent );
	CNetworkVar( int, m_fragmentCut );
	CNetworkVar( int, m_fragmentOrdinal );
	CNetworkVar( int, m_fragmentSpan );
	CNetworkVar( int, m_profile );
	CNetworkVar( bool, m_burning );
	CNetworkVar( float, m_charAmount );
	CNetworkVar( int, m_crackStage );
	CNetworkVector( m_crackPosition );
	CNetworkVector( m_crackNormal );
	CNetworkVar( float, m_crackRadius );
	float m_crackStart = 20, m_crackScale = 1;
	int m_damageMask;
	float m_blastScale, m_bulletScale, m_meleeScale, m_impactScale, m_fireScale, m_cutScale, m_burnEnd,
	    m_nextBurn, m_burnDamage;
	float m_runtimeRadius;
	float m_initialMass, m_initialVolume;
	Vector m_runtimePosition;
	CNetworkVector( m_burnPosition );
	float m_burnTime, m_burnStarted, m_nextBurnCut;
	bool m_burnCut, m_burnConsumed;
	int m_queuedCount;
	Vector m_queuedPosition[8], m_queuedVelocity[8];
	float m_queuedRadius[8], m_queuedDamage[8];
	EHANDLE m_queuedAttacker[8];
	string_t m_structuralMaterial;
	CPhysCollide *m_runtimeCollision;
	const CPhysCollide *m_contactShape = NULL;
	int m_contactRevision = -1;
	std::vector<DestructionGeometry::Point> m_contactTriangles;
	COutputEvent m_OnDamaged, m_OnFractured, m_OnDetached, m_OnCollapsed, m_OnWeakened;
	COutputEvent m_OnIgnited, m_OnExtinguished, m_OnBurned;
	COutputEvent m_OnCracked;
	CNetworkVar( bool, m_unstable );
	CNetworkVector( m_warningPosition );
	float m_collapseAt, m_collapseDelay, m_birthTime;
	DestructionGeometry::RemovalHistory m_removedHistory;
	float m_hardness, m_materialDensity, m_minDamage;
	int m_breakMode, m_fracturePhysics;
	string_t m_interiorTexture, m_exteriorTexture;
	CNetworkVar( float, m_fragmentSize );
	CNetworkVar( int, m_woodGrain );
	CNetworkVar( int, m_fragmentCount );
	CNetworkVar( int, m_interiorIndex );
	CNetworkVar( int, m_exteriorIndex );
};
void DestructionImpulse( const Vector &position, float radius, float energy, const Vector &direction,
                         CBaseEntity *attacker, string_t group = NULL_STRING, CBaseEntity *ignore = NULL );
#endif
