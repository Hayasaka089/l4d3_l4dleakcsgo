#include "cbase.h"
#include "Destructible.h"
#include "terror/DestructionEngineGeometry.h"
#include "fire.h"
#include "precipitation_shared.h"
#include "physics.h"
#include "physics_prop_ragdoll.h"
#include "collisionutils.h"
#include "vcollide_parse.h"
#include "physics_saverestore.h"
#include "ndebugoverlay.h"
#include "nav_mesh.h"
#include "nav_area.h"
#include "engine/IEngineTrace.h"
#include "tier0/fasttimer.h"
#include "igamesystem.h"
#include "vphysics_interface.h"
#include "vphysics/friction.h"
#include "tier0/memdbgon.h"

static ConVar destruction_active_limit( "destruction_active_limit", "48", FCVAR_CHEAT,
                                        "Maximum awake destruction bodies; excess detachments wait." );
static ConVar destruction_jobs( "destruction_jobs", "4", FCVAR_CHEAT,
                                "Maximum detachments per server tick." );
static ConVar destruction_speed( "destruction_speed", "260", FCVAR_CHEAT,
                                 "Maximum ejection and linear debris speed in units/sec." );
static ConVar destruction_runtime_jobs( "destruction_runtime_jobs", "2", FCVAR_CHEAT,
                                        "Maximum runtime collision rebuilds per server tick." );
static int s_runtimeTick = -1, s_runtimeJobs = 0;
static ConVar destruction_spawn_jobs(
    "destruction_spawn_jobs", "4", FCVAR_CHEAT,
    "Maximum fragment body creations per server frame; geometry detail is preserved." );
static ConVar destruction_spawn_ms( "destruction_spawn_ms", "2", FCVAR_CHEAT,
                                    "Fragment creation soft time budget per server frame." );
static int s_spawnTick = -1, s_spawnJobs = 0;
static float s_spawnMS = 0;
static ConVar destruction_debris_limit( "destruction_debris_limit", "128", FCVAR_CHEAT,
                                       "Maximum persistent fragment bodies; resting debris is recycled first." );
static ConVar destruction_impact_scale( "destruction_impact_scale", "0.0001", FCVAR_CHEAT,
                                        "Collision kinetic energy to structural damage." );
static ConVar destruction_debug( "destruction_debug", "0", FCVAR_CHEAT,
                                 "Show cells, support links and anchor radii." );
static ConVar destruction_graph_limit( "destruction_graph_limit", "1024", FCVAR_CHEAT,
                                       "Maximum cells per structural group; larger groups rejected." );
static int s_tick = -1, s_jobs = 0, s_debugBodies = 0;
static ConVar destruction_nav_checks(
    "destruction_nav_checks", "8", FCVAR_CHEAT,
    "Nav areas checked per controller update; uses existing authored mesh." );
static float s_graphMS = 0;
static float s_rebuildMS = 0;
static int s_rebuildCount = 0;
static int s_graphEvaluations = 0;
static ConVar destruction_graph_ms( "destruction_graph_ms", "2", FCVAR_CHEAT,
                                    "Soft contact-graph work budget per controller slice." );
static CUtlVector<string_t> s_structuralBusy;
static bool StructureBusy( string_t group )
{
	return s_structuralBusy.Find( group ) != s_structuralBusy.InvalidIndex();
}
static void SetStructureBusy( string_t group, bool busy )
{
	int index = s_structuralBusy.Find( group );
	if ( busy && index == s_structuralBusy.InvalidIndex() ) s_structuralBusy.AddToTail( group );
	if ( !busy && index != s_structuralBusy.InvalidIndex() ) s_structuralBusy.FastRemove( index );
}
static ConVar destruction_breach_interval( "destruction_breach_interval", ".18", FCVAR_CHEAT,
                                          "Minimum interval between aimed breaches per player." );
static ConVar destruction_breach_range( "destruction_breach_range", "4096", FCVAR_CHEAT,
                                       "Maximum trace range for the aimed destruction test." );
static void EnsureRuntimeController( string_t group );
// Deferred VPhysics deletion retains its collision shape until cleanup.
class CDestructionCollisionRetirement : public CAutoGameSystemPerFrame
{
  public:
	CDestructionCollisionRetirement() : CAutoGameSystemPerFrame( "DestructionCollisionRetirement" ) {}
	CUtlVector<CPhysCollide *> retired;
	struct PendingImpact
	{
		EHANDLE brush;
		CTakeDamageInfo info;
		float radius;
	};
	CUtlVector<PendingImpact> pendingImpacts;

	void QueueImpact( CDestructible *brush, const CTakeDamageInfo &info, float radius )
	{
		// An outstretched hand may touch first. Keep the strongest contact
		// during this step, without adding every joint's share of the mass.
		FOR_EACH_VEC( pendingImpacts, i )
		{
			PendingImpact &impact = pendingImpacts[i];
			if ( impact.brush.Get() != brush ) continue;
			if ( info.GetDamage() > impact.info.GetDamage() )
			{
				impact.info = info;
				impact.radius = radius;
			}
			return;
		}
		const PendingImpact impact = { EHANDLE( brush ), info, radius };
		pendingImpacts.AddToTail( impact );
	}
	void Retire( CPhysCollide *shape )
	{
		if ( shape )
			retired.AddToTail( shape );
	}

	void FrameUpdatePreEntityThink() OVERRIDE
	{
		for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "func_destructible" ); e;
		      e = gEntList.FindEntityByClassname( e, "func_destructible" ) )
			static_cast<CDestructible *>( e )->ServiceFragments();
	}

	void FrameUpdatePostEntityThink() OVERRIDE
	{
		// VPhysics contact callbacks must not swap collision shapes. Process
		// their damage as soon as the current simulation step has finished.
		CUtlVector<PendingImpact> impacts;
		impacts.Swap( pendingImpacts );
		FOR_EACH_VEC( impacts, i )
		{
			const PendingImpact &impact = impacts[i];
			CDestructible *brush = static_cast<CDestructible *>( impact.brush.Get() );
			if ( brush && brush->ApplyPhysicsImpact( impact.info, impact.radius ) )
				brush->Service();
		}
		for ( int i = retired.Count() - 1; i >= 0; --i )
			if ( !physenv || !physenv->IsCollisionModelUsed( retired[i] ) )
			{
				physcollision->DestroyCollide( retired[i] );
				retired.FastRemove( i );
			}
	}

	void LevelShutdownPostEntity() OVERRIDE
	{
		s_structuralBusy.RemoveAll();
		pendingImpacts.RemoveAll();
		if ( physenv && !physenv->IsInSimulation() )
			physenv->CleanupDeleteList();
		FrameUpdatePostEntityThink();
	}
};
static CDestructionCollisionRetirement s_collisionRetirement;

static Vector Limited( Vector v, float maximum )
{
	const float length = v.Length();
	if ( length > maximum && length > 0 )
		v *= maximum / length;
	return v;
}

static void Cells( CUtlVector<CDestructible *> &out, string_t group = NULL_STRING )
{
	for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "func_destructible" ); e;
	      e = gEntList.FindEntityByClassname( e, "func_destructible" ) )
	{
		CDestructible *cell = static_cast<CDestructible *>( e );
		if ( !e->IsMarkedForDeletion() && ( group == NULL_STRING || cell->Group() == group ) )
			out.AddToTail( cell );
	}
}

static int AwakeCount()
{
	CUtlVector<CDestructible *> cells;
	Cells( cells );
	int n = 0;
	FOR_EACH_VEC( cells, i )
	if ( cells[i]->VPhysicsGetObject() && cells[i]->VPhysicsGetObject()->IsMotionEnabled() &&
	     !cells[i]->VPhysicsGetObject()->IsAsleep() )
		++n;
	return n;
}

LINK_ENTITY_TO_CLASS( func_destructible, CDestructible );
IMPLEMENT_SERVERCLASS_ST( CDestructible, DT_Destructible )
SendPropInt( SENDINFO( m_state ), 2, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_version ), 32, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_cellID ), 16, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_cutCount ), 6, SPROP_UNSIGNED ),
    SendPropArray3( SENDINFO_ARRAY3( m_cutPosition ),
                    SendPropVector( SENDINFO_ARRAY( m_cutPosition ), -1, SPROP_NOSCALE ) ),
    SendPropArray3( SENDINFO_ARRAY3( m_cutRadius ),
                    SendPropFloat( SENDINFO_ARRAY( m_cutRadius ), 0, SPROP_NOSCALE ) ),
    SendPropArray3( SENDINFO_ARRAY3( m_cutSeed ),
                    SendPropInt( SENDINFO_ARRAY( m_cutSeed ), 32, SPROP_UNSIGNED ) ),
    SendPropEHandle( SENDINFO( m_fragmentParent ) ),
    SendPropInt( SENDINFO( m_fragmentCut ), 6, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_fragmentOrdinal ), 9, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_fragmentSpan ), 7, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_profile ), 3, SPROP_UNSIGNED ), SendPropBool( SENDINFO( m_burning ) ),
    SendPropBool( SENDINFO( m_unstable ) ),
    SendPropVector( SENDINFO( m_warningPosition ), -1, SPROP_NOSCALE ),
    SendPropFloat( SENDINFO( m_fragmentSize ), 0, SPROP_NOSCALE ),
    SendPropInt( SENDINFO( m_interiorIndex ), 16, 0 ), SendPropInt( SENDINFO( m_exteriorIndex ), 16, 0 ),
    SendPropFloat( SENDINFO( m_charAmount ), 8, 0, 0.0f, 1.0f ),
    SendPropVector( SENDINFO( m_burnPosition ), -1, SPROP_NOSCALE ),
    SendPropInt( SENDINFO( m_woodGrain ), 3, 0 ),
    SendPropInt( SENDINFO( m_fragmentCount ), 6, SPROP_UNSIGNED ),
    SendPropInt( SENDINFO( m_crackStage ), 3, SPROP_UNSIGNED ),
    SendPropVector( SENDINFO( m_crackPosition ), -1, SPROP_NOSCALE ),
    SendPropVector( SENDINFO( m_crackNormal ), -1, SPROP_NOSCALE ),
    SendPropFloat( SENDINFO( m_crackRadius ), 8, 0, 0.0f, 192.0f ),
    END_SEND_TABLE() BEGIN_DATADESC( CDestructible ) DEFINE_KEYFIELD( m_cellID, FIELD_INTEGER, "cellid" ),
    DEFINE_KEYFIELD( m_group, FIELD_STRING, "structuralgroup" ),
    DEFINE_KEYFIELD( m_connections, FIELD_STRING, "connections" ),
    DEFINE_KEYFIELD( m_surface, FIELD_STRING, "surfaceprop" ),
    DEFINE_KEYFIELD( m_resistance, FIELD_FLOAT, "resistance" ),
    DEFINE_KEYFIELD( m_structuralMaterial, FIELD_STRING, "structuralmaterial" ),
    DEFINE_KEYFIELD( m_hardness, FIELD_FLOAT, "hardness" ),
    DEFINE_KEYFIELD( m_materialDensity, FIELD_FLOAT, "density" ),
    DEFINE_KEYFIELD( m_minDamage, FIELD_FLOAT, "minimumdamage" ),
    DEFINE_KEYFIELD( m_breakMode, FIELD_INTEGER, "breakmode" ),
    DEFINE_KEYFIELD( m_fracturePhysics, FIELD_INTEGER, "fracturephysics" ),
    DEFINE_KEYFIELD( m_fragmentSize, FIELD_FLOAT, "fragmentsize" ),
    DEFINE_KEYFIELD( m_woodGrain, FIELD_INTEGER, "woodgrain" ),
    DEFINE_KEYFIELD( m_fragmentCount, FIELD_INTEGER, "fragmentcount" ),
    DEFINE_KEYFIELD( m_waterExtinguishes, FIELD_BOOLEAN, "waterextinguishes" ),
    DEFINE_KEYFIELD( m_rainResponse, FIELD_FLOAT, "rainresponse" ),
    DEFINE_FIELD( m_rainWetness, FIELD_FLOAT ), DEFINE_FIELD( m_burnAir, FIELD_VECTOR ),
    DEFINE_KEYFIELD( m_crackStart, FIELD_FLOAT, "crackstart" ),
    DEFINE_KEYFIELD( m_crackScale, FIELD_FLOAT, "crackscale" ),
    DEFINE_FIELD( m_crackStage, FIELD_INTEGER ), DEFINE_FIELD( m_crackPosition, FIELD_VECTOR ),
    DEFINE_FIELD( m_crackNormal, FIELD_VECTOR ), DEFINE_FIELD( m_crackRadius, FIELD_FLOAT ),
    DEFINE_KEYFIELD( m_interiorTexture, FIELD_STRING, "interiormaterial" ),
    DEFINE_KEYFIELD( m_exteriorTexture, FIELD_STRING, "exteriormaterial" ),
    DEFINE_FIELD( m_interiorIndex, FIELD_INTEGER ), DEFINE_FIELD( m_exteriorIndex, FIELD_INTEGER ),
    DEFINE_KEYFIELD( m_damageMask, FIELD_INTEGER, "damagesources" ),
    DEFINE_KEYFIELD( m_blastScale, FIELD_FLOAT, "blastscale" ),
    DEFINE_KEYFIELD( m_bulletScale, FIELD_FLOAT, "bulletscale" ),
    DEFINE_KEYFIELD( m_meleeScale, FIELD_FLOAT, "meleescale" ),
    DEFINE_KEYFIELD( m_impactScale, FIELD_FLOAT, "impactscale" ),
    DEFINE_KEYFIELD( m_fireScale, FIELD_FLOAT, "firescale" ),
    DEFINE_KEYFIELD( m_cutScale, FIELD_FLOAT, "cutradius" ),
    DEFINE_KEYFIELD( m_burnDamage, FIELD_FLOAT, "burndamage" ), DEFINE_FIELD( m_cutCount, FIELD_INTEGER ),
    DEFINE_ARRAY( m_cutPosition, FIELD_VECTOR, DESTRUCTION_MAX_CUTS ),
    DEFINE_ARRAY( m_cutRadius, FIELD_FLOAT, DESTRUCTION_MAX_CUTS ),
    DEFINE_ARRAY( m_cutSeed, FIELD_INTEGER, DESTRUCTION_MAX_CUTS ),
    DEFINE_FIELD( m_fragmentParent, FIELD_EHANDLE ), DEFINE_FIELD( m_fragmentCut, FIELD_INTEGER ),
    DEFINE_FIELD( m_fragmentOrdinal, FIELD_INTEGER ), DEFINE_FIELD( m_fragmentSpan, FIELD_INTEGER ),
    DEFINE_FIELD( m_profile, FIELD_INTEGER ), DEFINE_FIELD( m_burning, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_burnEnd, FIELD_TIME ), DEFINE_FIELD( m_nextBurn, FIELD_TIME ),
    DEFINE_KEYFIELD( m_burnTime, FIELD_FLOAT, "burntime" ),
    DEFINE_KEYFIELD( m_burnInterval, FIELD_FLOAT, "burninterval" ),
    DEFINE_KEYFIELD( m_burnSpread, FIELD_FLOAT, "burnspread" ),
    DEFINE_KEYFIELD( m_burnErosion, FIELD_FLOAT, "burnerosion" ),
    DEFINE_KEYFIELD( m_burnWeakening, FIELD_FLOAT, "burnweakening" ),
    DEFINE_KEYFIELD( m_impactMinMass, FIELD_FLOAT, "impactminmass" ),
    DEFINE_KEYFIELD( m_impactMinSpeed, FIELD_FLOAT, "impactminspeed" ),
    DEFINE_KEYFIELD( m_impactRadius, FIELD_FLOAT, "impactradius" ),
    DEFINE_KEYFIELD( m_impactCooldown, FIELD_FLOAT, "impactcooldown" ),
    DEFINE_KEYFIELD( m_debrisSpawnWindow, FIELD_FLOAT, "debrisspawnwindow" ),
#ifdef TERROR
    DEFINE_KEYFIELD( m_tankScale, FIELD_FLOAT, "tankscale" ),
    DEFINE_KEYFIELD( m_tankRadius, FIELD_FLOAT, "tankradius" ),
#endif
    DEFINE_FIELD( m_burnStarted, FIELD_TIME ), DEFINE_FIELD( m_nextBurnCut, FIELD_TIME ),
    DEFINE_FIELD( m_heatSource, FIELD_EHANDLE ), DEFINE_FIELD( m_heatSince, FIELD_TIME ),
    DEFINE_FIELD( m_heatLast, FIELD_TIME ), DEFINE_FIELD( m_nextBurnVisual, FIELD_TIME ),
    DEFINE_FIELD( m_burnCut, FIELD_BOOLEAN ), DEFINE_FIELD( m_burnConsumed, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_charAmount, FIELD_FLOAT ),
    DEFINE_FIELD( m_runtimePosition, FIELD_VECTOR ), DEFINE_FIELD( m_runtimeRadius, FIELD_FLOAT ),
    DEFINE_FIELD( m_pendingFragmentCut, FIELD_INTEGER ), DEFINE_FIELD( m_pendingFragmentNext, FIELD_INTEGER ),
    DEFINE_FIELD( m_pendingFragmentTotal, FIELD_INTEGER ),
    DEFINE_FIELD( m_fragmentDeadline, FIELD_TIME ),
    DEFINE_FIELD( m_pendingFragmentSpan, FIELD_INTEGER ), DEFINE_FIELD( m_fragmentVelocity, FIELD_VECTOR ),
    DEFINE_FIELD( m_initialMass, FIELD_FLOAT ), DEFINE_FIELD( m_initialVolume, FIELD_FLOAT ),
    DEFINE_FIELD( m_burnPosition, FIELD_VECTOR ), DEFINE_FIELD( m_queuedCount, FIELD_INTEGER ),
    DEFINE_ARRAY( m_queuedPosition, FIELD_VECTOR, 8 ), DEFINE_ARRAY( m_queuedVelocity, FIELD_VECTOR, 8 ),
    DEFINE_ARRAY( m_queuedRadius, FIELD_FLOAT, 8 ), DEFINE_ARRAY( m_queuedDamage, FIELD_FLOAT, 8 ),
    DEFINE_ARRAY( m_queuedAttacker, FIELD_EHANDLE, 8 ), DEFINE_KEYFIELD( m_mass, FIELD_FLOAT, "mass" ),
    DEFINE_KEYFIELD( m_lifetime, FIELD_FLOAT, "debrislifetime" ),
    DEFINE_KEYFIELD( m_supportMass, FIELD_FLOAT, "supportmass" ),
    DEFINE_KEYFIELD( m_collapseDelay, FIELD_FLOAT, "collapsedelay" ),
    DEFINE_FIELD( m_collapseAt, FIELD_TIME ), DEFINE_FIELD( m_unstable, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_warningPosition, FIELD_VECTOR ),
    DEFINE_FIELD( m_birthTime, FIELD_TIME ),
    DEFINE_KEYFIELD( m_navPass, FIELD_BOOLEAN, "navpass" ), DEFINE_FIELD( m_navOpen, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_state, FIELD_INTEGER ), DEFINE_FIELD( m_version, FIELD_INTEGER ),
    DEFINE_FIELD( m_damage, FIELD_FLOAT ), DEFINE_FIELD( m_pendingDamage, FIELD_FLOAT ),
    DEFINE_FIELD( m_removeAt, FIELD_TIME ), DEFINE_FIELD( m_lastCollision, FIELD_TIME ),
    DEFINE_FIELD( m_enabled, FIELD_BOOLEAN ), DEFINE_FIELD( m_pendingDetach, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_collapse, FIELD_BOOLEAN ), DEFINE_FIELD( m_fractured, FIELD_BOOLEAN ),
    DEFINE_FIELD( m_pendingVelocity, FIELD_VECTOR ), DEFINE_FIELD( m_attacker, FIELD_EHANDLE ),
    DEFINE_THINKFUNC( Service ), DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
    DEFINE_INPUTFUNC( FIELD_FLOAT, "ApplyDamage", InputApplyDamage ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Fracture", InputFracture ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Detach", InputDetach ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Collapse", InputCollapse ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Ignite", InputIgnite ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Extinguish", InputExtinguish ), DEFINE_OUTPUT( m_OnDamaged, "OnDamaged" ),
    DEFINE_INPUTFUNC( FIELD_VECTOR, "IgniteAt", InputIgniteAt ),
    DEFINE_OUTPUT( m_OnFractured, "OnFractured" ), DEFINE_OUTPUT( m_OnDetached, "OnDetached" ),
    DEFINE_OUTPUT( m_OnCollapsed, "OnCollapsed" ), DEFINE_OUTPUT( m_OnWeakened, "OnWeakened" ),
    DEFINE_OUTPUT( m_OnIgnited, "OnIgnited" ), DEFINE_OUTPUT( m_OnExtinguished, "OnExtinguished" ),
    DEFINE_OUTPUT( m_OnBurned, "OnBurned" ),
    DEFINE_OUTPUT( m_OnCracked, "OnCracked" ),
    END_DATADESC() CDestructible::CDestructible()
{
	m_state = 0;
	m_version = 0;
	m_cellID = 0;
	m_enabled = true;
	m_resistance = 0;
	m_mass = 0;
	m_lifetime = 60;
	m_supportMass = 0;
	m_cutCount = 0;
	m_fragmentCut = m_fragmentOrdinal = 0;
	m_profile = 0;
	m_burning = false;
	m_charAmount = 0;
	m_crackStage = 0;
	m_crackRadius = 0;
	m_crackPosition.Init();
	m_crackNormal.Init();
	m_burnAir.Init( 0, 0, 1 );
	m_unstable = false;
	m_warningPosition.Init();
	m_collapseAt = 0;
	m_birthTime = 0;
	m_collapseDelay = .65f;
	m_fragmentSpan = 1;
	m_runtimeCollision = NULL;
	m_runtimeRadius = 16;
	m_runtimePosition.Init();
	m_initialMass = m_initialVolume = 0;
	m_damageMask = 31;
	m_blastScale = m_bulletScale = m_meleeScale = m_impactScale = -1;
	m_fireScale = -1;
	m_cutScale = 16;
	m_hardness = 100; m_materialDensity = m_minDamage = 0;
	m_breakMode = -1; m_fragmentSize = 1;
	m_woodGrain = -1;
	m_fragmentCount = 0;
	m_fracturePhysics = 1;
	m_interiorTexture = m_exteriorTexture = NULL_STRING;
	m_interiorIndex = m_exteriorIndex = -1;
	m_burnDamage = 12;
	m_burnEnd = m_nextBurn = 0;
	m_burnTime = 50;
	m_burnStarted = m_nextBurnCut = 0;
	m_burnCut = m_burnConsumed = false;
	m_structuralMaterial = NULL_STRING;
	m_burnPosition.Init();
	m_queuedCount = 0;
	for ( int i = 0; i < 8; ++i )
	{
		m_queuedPosition[i].Init();
		m_queuedVelocity[i].Init();
		m_queuedRadius[i] = m_queuedDamage[i] = 0;
		m_queuedAttacker[i] = NULL;
	}
	for ( int i = 0; i < DESTRUCTION_MAX_CUTS; ++i )
	{
		m_cutPosition.Set( i, vec3_origin );
		m_cutRadius.Set( i, 0 );
		m_cutSeed.Set( i, 0 );
	}
	m_damage = m_pendingDamage = m_removeAt = m_lastCollision = 0;
	m_pendingDetach = m_collapse = m_fractured = false;
	m_navPass = m_navOpen = false;
	m_pendingVelocity.Init();
	m_group = m_connections = m_surface = NULL_STRING;
}

void CDestructible::Precache()
{
	BaseClass::Precache();
	if ( m_interiorTexture != NULL_STRING && STRING( m_interiorTexture )[0] )
	{
		PrecacheMaterial( STRING( m_interiorTexture ) );
		m_interiorIndex = GetMaterialIndex( STRING( m_interiorTexture ) );
	}
	if ( m_exteriorTexture != NULL_STRING && STRING( m_exteriorTexture )[0] )
	{
		PrecacheMaterial( STRING( m_exteriorTexture ) );
		m_exteriorIndex = GetMaterialIndex( STRING( m_exteriorTexture ) );
	}
}

void CDestructible::Spawn()
{
	m_birthTime = gpGlobals->curtime;
	if ( !GetModelName() || STRING( GetModelName() )[0] != '*' )
	{
		Warning( "func_destructible requires a Hammer brush model (entity %s)\n", GetDebugName() );
		UTIL_Remove( this );
		return;
	}
	SetModel( STRING( GetModelName() ) );
	SetSolid( SOLID_VPHYSICS );
	SetMoveType( MOVETYPE_VPHYSICS );
	if ( m_structuralMaterial != NULL_STRING )
	{
		const char *name = STRING( m_structuralMaterial );
		for ( int kind = 0; kind < DestructionMaterials::COUNT; ++kind )
			if ( !V_stricmp( name, DestructionMaterials::Get(kind).name ) ) m_profile = kind;
	}
	const auto &material = DestructionMaterials::Get( m_profile );
	m_fragmentSize = clamp( m_fragmentSize.Get(), .25f, 4.0f );
	m_woodGrain = clamp( m_woodGrain.Get(), -1, 2 );
	m_fragmentCount = clamp( m_fragmentCount.Get(), 0, 32 );
	m_resistance = DestructionMaterials::Resistance( m_profile, m_hardness, m_resistance );
	m_materialDensity = m_materialDensity > 0 ? clamp(m_materialDensity,50.0f,20000.0f) : material.density;
	m_minDamage = clamp(m_minDamage,0.0f,10000.0f);
	m_fracturePhysics = clamp( m_fracturePhysics, 0, 2 );
	m_burnTime = clamp( m_burnTime, 8.0f, 240.0f );
	m_cutScale = clamp( m_cutScale, 2.0f, 160.0f );
	m_burnInterval = clamp( m_burnInterval, 0.0f, 60.0f );
	m_burnSpread = clamp( m_burnSpread, 0.0f, 256.0f );
	m_burnErosion = clamp( m_burnErosion, 0.0f, 128.0f );
	m_burnWeakening = clamp( m_burnWeakening, 0.0f, .95f );
	m_rainResponse = clamp( m_rainResponse, 0.0f, 2.0f );
	m_crackStart = clamp( m_crackStart, 0.0f, 95.0f );
	m_crackScale = clamp( m_crackScale, .25f, 4.0f );
	m_debrisSpawnWindow = clamp( m_debrisSpawnWindow, .05f, 1.0f );
	m_impactMinMass = clamp( m_impactMinMass, 0.0f, 50000.0f );
	m_impactMinSpeed = clamp( m_impactMinSpeed, 1.0f, 4000.0f );
	m_impactRadius = clamp( m_impactRadius, 0.0f, 256.0f );
	m_impactCooldown = clamp( m_impactCooldown, .05f, 5.0f );
#ifdef TERROR
	m_tankScale = clamp( m_tankScale, 0.0f, 10.0f );
	m_tankRadius = clamp( m_tankRadius, 0.0f, 256.0f );
#endif
	if ( m_blastScale < 0 ) m_blastScale = material.blast;
	if ( m_bulletScale < 0 ) m_bulletScale = material.bullet;
	if ( m_meleeScale < 0 ) m_meleeScale = material.melee;
	if ( m_impactScale < 0 ) m_impactScale = material.impact;
	if ( m_fireScale < 0 ) m_fireScale = material.fire;
	if ( m_breakMode < 0 ) m_breakMode = m_profile == DestructionMaterials::GLASS ? 1 : 0;
	Precache();
	solid_t solid;
	PhysModelParseSolid( solid, this, GetModelIndex() );
	if ( Runtime() ) V_strncpy( solid.surfaceprop, material.surface, sizeof( solid.surfaceprop ) );
	if ( m_mass > 0 )
		solid.params.mass = clamp( m_mass, 1.0f, 50000.0f );
	if ( m_surface != NULL_STRING )
		V_strncpy( solid.surfaceprop, STRING( m_surface ), sizeof( solid.surfaceprop ) );
	// Derive volume from the authored closed solids, never from a borrowed body
	// collide. Fragments must not instantiate the entire parent brush first.
	SetTouch( NULL );
	if ( m_fragmentParent.Get() )
	{
		AddSolidFlags( FSOLID_NOT_SOLID );
		m_initialMass = m_fragmentParent->m_initialMass;
		m_initialVolume = m_fragmentParent->m_initialVolume;
		m_state = 1;
		if ( !RebuildRuntime() || !VPhysicsGetObject() )
		{
			Warning( "destruction fragment has no valid collision\n" );
			UTIL_Remove( this );
			return;
		}
	}
	else
	{
		m_initialVolume = 0;
		if ( Runtime() )
			for ( const auto &piece : Geometry() )
				m_initialVolume += float( DestructionGeometry::Volume( piece ) );
		if ( Runtime() && m_mass <= 0 && m_initialVolume > 0 )
			solid.params.mass = clamp( float( m_initialVolume * .000016387 ) * m_materialDensity, 1.0f, 50000.0f );
		IPhysicsObject *body = VPhysicsInitNormal( SOLID_VPHYSICS, 0, true, &solid );
		if ( !body )
		{
			Warning( "destruction cell has no collision\n" );
			UTIL_Remove( this );
			return;
		}
		body->EnableMotion( false );
		if ( Runtime() ) body->SetCallbackFlags( body->GetCallbackFlags() | CALLBACK_GLOBAL_COLLISION );
		body->Sleep();
		m_initialMass = body->GetMass();
	}
	m_takedamage = DAMAGE_YES;
	SetThink( &CDestructible::Service );
	SetNextThink( gpGlobals->curtime + 0.05f );
	if ( Runtime() )
		AddSolidFlags( FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
	if ( Runtime() && m_group == NULL_STRING )
		m_group = AllocPooledString( "building" );
	if ( m_fragmentParent.Get() && m_lifetime > 0 )
		m_removeAt = gpGlobals->curtime + m_lifetime;
}

void CDestructible::Activate()
{
	BaseClass::Activate();
	if ( Runtime() && !m_fragmentParent.Get() )
		EnsureRuntimeController( m_group );
}

void CDestructible::OnRestore()
{
	BaseClass::OnRestore();
	m_removedHistory.Clear();
	if ( m_fragmentParent.Get() ) SetCollisionGroup( COLLISION_GROUP_NONE );
	if ( m_fragmentParent.Get() && m_state == 2 ) m_state = 1;
	if ( m_pendingFragmentCut >= 0 && m_fragmentDeadline <= 0 )
		m_fragmentDeadline = gpGlobals->curtime + m_debrisSpawnWindow;
	m_replayCount = -1;
	m_nextCutAttempt = 0;
	m_rejectedVersion = -1;
	if ( VPhysicsGetObject() )
	{
		VPhysicsGetObject()->EnableMotion( m_state == 1 );
		VPhysicsGetObject()->EnableCollisions( !m_navOpen );
	}
	SetThink( &CDestructible::Service );
	SetNextThink( gpGlobals->curtime + 0.05f );
	if ( Runtime() && ( m_cutCount || m_fragmentParent.Get() ) )
		RebuildRuntime();
}

float CDestructible::Mass() const
{
	return const_cast<CDestructible *>( this )->VPhysicsGetObject()
	           ? const_cast<CDestructible *>( this )->VPhysicsGetObject()->GetMass()
	           : 0;
}

float CDestructible::PieceCapacity( float mass, const DestructionGeometry::Solid &worldSolid ) const
{
	if ( m_supportMass <= 0 || m_initialMass <= 0 ) return 0;
	const float loss = m_supportMass - Capacity();
	if ( loss <= 0 ) return m_supportMass * mass / m_initialMass;
	Vector front;
	EntityToWorldSpace( m_burnPosition.Get(), &front );
	const float radius = 24.0f + 72.0f * m_charAmount.Get();
	const auto distance = DestructionGeometry::DistanceSquared( worldSolid, DestructionEngineGeometry::Convert( front ) );
	const float heat = clamp( 1.0f - float( distance ) / Square( radius ), 0.0f, 1.0f );
	return ( m_supportMass - loss * heat ) * mass / m_initialMass;
}

int CDestructible::OnTakeDamage( const CTakeDamageInfo &info )
{
	if ( !m_enabled || m_navOpen || info.GetDamage() <= 0 || IsMarkedForDeletion() )
		return 0;
	if ( Runtime() )
	{
		float radius = ( info.GetDamageType() & DMG_BLAST ) && info.GetRadius() > 0
		                   ? MAX( m_cutScale, info.GetRadius() * .5f ) : m_cutScale;
		LocalizedDamage( info, radius );
		return 1;
	}
	if ( m_state != 0 ) return 0;
	m_pendingDamage = MIN( m_pendingDamage + info.GetDamage(), 1000000.0f );
	m_attacker = info.GetAttacker();
	m_pendingVelocity = Limited( m_pendingVelocity + info.GetDamageForce() / MAX( Mass(), 1.0f ),
	                             MAX( 0.0f, destruction_speed.GetFloat() ) );
	return 1; // Never mutate physics from a trace/collision callback.
}

void CDestructible::QueueDetach( bool collapse, const Vector &velocity )
{
	if ( m_state != 0 || m_pendingDetach )
		return;
	m_pendingDetach = true;
	m_collapse = collapse;
	m_pendingVelocity = Limited( velocity, MAX( 0.0f, destruction_speed.GetFloat() ) );
}

void CDestructible::UpdateCrack()
{
	if ( !Attached() || m_burnCut || m_crackStart <= 0 ) return;
	const float threshold = m_crackStart * .01f;
	const float damage = m_damage / MAX( m_resistance, 1.0f );
	if ( damage < threshold ) return;

	Vector outward = -m_pendingVelocity;
	if ( VectorNormalize( outward ) < .01f )
	{
		outward = m_attacker.Get() ? m_attacker->WorldSpaceCenter() - m_runtimePosition :
		                             m_runtimePosition - WorldSpaceCenter();
		if ( VectorNormalize( outward ) < .01f ) outward.Init( 0, -1, 0 );
	}
	trace_t surface;
	Ray_t ray;
	ray.Init( m_runtimePosition + outward * 6, m_runtimePosition - outward * 6 );
	enginetrace->ClipRayToEntity( ray, MASK_SOLID, this, &surface );
	if ( !surface.DidHit() || surface.startsolid )
	{
		if ( !ClosestPoint( m_runtimePosition, surface.endpos, &surface.plane.normal ) ||
		     ( surface.endpos - m_runtimePosition ).LengthSqr() > Square( MAX( m_runtimeRadius, 4.0f ) ) )
			return;
	}

	Vector local, normal;
	WorldToEntitySpace( surface.endpos, &local );
	VectorIRotate( surface.plane.normal, EntityToWorldTransform(), normal );
	const bool newCrack = !m_crackStage || DotProduct( m_crackNormal.Get(), normal ) < .85f ||
	                      ( m_crackPosition.Get() - local ).LengthSqr() > Square( 12.0f );
	if ( newCrack )
	{
		m_crackPosition = local;
		m_crackNormal = normal;
		m_crackRadius = clamp( m_runtimeRadius * m_crackScale, 8.0f, 192.0f );
	}
	m_crackStage = clamp( 1 + int( ( MIN( damage, 1.0f ) - threshold ) * 6 / ( 1 - threshold ) ), 1, 7 );
	if ( newCrack ) m_OnCracked.FireOutput( m_attacker, this );
}

void CDestructible::Service()
{
	if ( s_runtimeTick != gpGlobals->tickcount )
	{
		s_runtimeTick = gpGlobals->tickcount;
		s_runtimeJobs = 0;
	}
	if ( Runtime() )
	{
		if ( m_burning && gpGlobals->curtime >= m_nextBurn ) ServiceBurn();
		if ( IsMarkedForDeletion() ) return;
		if ( m_pendingDamage > 0 && m_enabled )
		{
			m_damage += m_pendingDamage;
			m_pendingDamage = 0;
			m_OnDamaged.FireOutput( m_attacker, this );
			UpdateCrack();
		}
		if ( Attached() && !StructureBusy( m_group ) && m_pendingFragmentCut < 0 && gpGlobals->curtime >= m_nextCutAttempt &&
		     m_damage >= m_resistance && m_cutCount < DESTRUCTION_MAX_CUTS &&
		     s_runtimeJobs < MAX( 1, destruction_runtime_jobs.GetInt() ) )
		{
			const bool spawnDebris = m_fracturePhysics != 0 && !m_burnCut;
			Vector local;
			WorldToEntitySpace( m_runtimePosition, &local );
			if ( m_rejectedVersion == m_version && m_rejectedRadius == m_runtimeRadius &&
			     ( local - m_rejectedPosition ).LengthSqr() < .0001f )
			{
				m_damage = 0;
				m_burnCut = false;
				m_pendingVelocity.Init();
				SetNextThink( gpGlobals->curtime + .05f );
				return;
			}
			auto before = Geometry();
			auto previousRemoved = m_replayRemoved;
			// Identical aimed cuts use the same cutter, so they cannot shave off
			// a new ring of debris merely because the operation index changed.
			const int seed = entindex() * 1664525u;
			auto cut = DestructionGeometry::Subtract(
			    before, DestructionEngineGeometry::Convert( local ), m_runtimeRadius, uint32_t( seed ) );
			if ( m_breakMode == 1 && !m_burnCut && ( cut.accepted || cut.budgetExceeded ) )
			{
				// Full shatter is explicit, for example an authored glass panel.
				m_OnFractured.FireOutput( m_attacker, this );
				QueueDetach( false, m_pendingVelocity );
			}
			else if ( cut.budgetExceeded )
			{
				// A failed local cut must leave both the geometry and support intact.
				m_nextCutAttempt = gpGlobals->curtime + 1;
				m_rejectedVersion = m_version;
				m_rejectedPosition = local;
				m_rejectedRadius = m_runtimeRadius;
			}
			else if ( cut.accepted )
			{
				if ( spawnDebris )
					cut.removed = DestructionGeometry::MaterialPieces( cut.removed, uint32_t( seed ),
					                                                   m_profile, m_fragmentSize.Get(), false,
					                                                   m_woodGrain.Get(), m_fragmentCount.Get() );
				int index = m_cutCount;
				m_cutPosition.Set( index, local );
				m_cutRadius.Set( index, m_runtimeRadius );
				m_cutSeed.Set( index, seed );
				++m_cutCount;
				++m_version;
				++s_runtimeJobs;
				// The accepted cut is already computed; collision and all children share it.
				m_replayGeometry = std::move( cut.remaining );
				m_replayRemoved = spawnDebris ? std::move( cut.removed ) : std::vector<DestructionGeometry::Solid>();
				m_replayCount = m_cutCount;
				m_replayModel = GetModelIndex();
				if ( !RebuildRuntime() )
				{
					--m_cutCount;
					--m_version;
					m_replayGeometry = std::move( before );
					m_replayRemoved = std::move( previousRemoved );
					m_replayCount = m_cutCount;
					m_rejectedVersion = m_version;
					m_rejectedPosition = local;
					m_rejectedRadius = m_runtimeRadius;
					m_nextCutAttempt = gpGlobals->curtime + 1;
					m_damage = 0;
					m_burnCut = false;
					SetNextThink( gpGlobals->curtime + .05f );
					return;
				}
				m_OnFractured.FireOutput( m_attacker, this );
				// Keep the radial cracks beyond the cut. The client projects them
				// onto surviving faces, including when crack and hole replicate together.
				if ( m_crackStage > 0 && !m_burnCut )
					m_crackRadius = clamp( MAX( m_crackRadius.Get(), m_runtimeRadius * 1.8f ), 8.0f, 192.0f );
				else
					m_crackStage = 0;
				m_removedHistory.Store( index, m_replayRemoved );
				BeginFragments( spawnDebris ? index : -1, 1 );
				m_fragmentVelocity = m_pendingVelocity;
				ServiceFragments();
				if ( m_replayGeometry.empty() )
				{
					if ( m_burnCut ) m_OnBurned.FireOutput( this, this );
					m_state = 1;
					m_burning = false;
					m_removeAt = gpGlobals->curtime + MAX( 1.0f, m_lifetime );
				}
			}
			else
			{
				m_rejectedVersion = m_version;
				m_rejectedPosition = local;
				m_rejectedRadius = m_runtimeRadius;
			}
			m_damage = 0;
			m_burnCut = false;
			if ( !m_pendingDetach ) m_pendingVelocity.Init();
		}
		if ( Attached() && m_cutCount < DESTRUCTION_MAX_CUTS && !m_pendingDetach &&
		     !m_pendingDamage && m_damage < m_resistance )
		{
			for ( int i = 0; i < m_queuedCount; ++i )
			{
				if ( m_queuedDamage[i] < m_resistance )
					continue;

				// Switch to the completed impact site. Keep partial damage on the
				// previous site so hits on different faces never add together.
				V_swap( m_runtimePosition, m_queuedPosition[i] );
				V_swap( m_runtimeRadius, m_queuedRadius[i] );
				V_swap( m_pendingVelocity, m_queuedVelocity[i] );
				V_swap( m_attacker, m_queuedAttacker[i] );
				m_pendingDamage = m_queuedDamage[i];
				m_queuedDamage[i] = m_damage;
				m_damage = 0;
				m_crackStage = 0;
				if ( m_queuedDamage[i] <= 0 )
				{
					const int last = --m_queuedCount;
					m_queuedPosition[i] = m_queuedPosition[last];
					m_queuedRadius[i] = m_queuedRadius[last];
					m_queuedDamage[i] = m_queuedDamage[last];
					m_queuedVelocity[i] = m_queuedVelocity[last];
					m_queuedAttacker[i] = m_queuedAttacker[last];
				}
				break;
			}
		}
	}
	if ( s_tick != gpGlobals->tickcount )
	{
		s_tick = gpGlobals->tickcount;
		s_jobs = 0;
		s_debugBodies = 0;
	}
	if ( !Runtime() && m_enabled && m_pendingDamage > 0 && m_state == 0 )
	{
		m_damage += m_pendingDamage;
		m_pendingDamage = 0;
		++m_version;
		m_OnDamaged.FireOutput( m_attacker, this );
		if ( m_damage >= m_resistance && !m_fractured )
		{
			m_fractured = true;
			m_OnFractured.FireOutput( m_attacker, this );
			QueueDetach( false, m_pendingVelocity );
		}
	}
	const bool preserveSection = Runtime() && m_fracturePhysics == 2 && m_collapse && !m_burnConsumed;
	if ( m_pendingDetach && !StructureBusy( m_group ) && s_jobs < MAX( 1, destruction_jobs.GetInt() ) &&
	     ( ( Runtime() && !preserveSection ) || AwakeCount() < MAX( 1, destruction_active_limit.GetInt() ) ) )
	{
		++s_jobs;
		if ( Runtime() && !preserveSection && !m_fragmentParent.Get() && m_cutCount < DESTRUCTION_MAX_CUTS )
		{
			if ( !CollapseRuntime() )
			{
				SetNextThink( gpGlobals->curtime + .05f );
				return;
			}
		}
		else
		{
			m_pendingDetach = false;
			m_unstable = false;
			m_state = 1;
			++m_version;
			IPhysicsObject *body = VPhysicsGetObject();
			if ( Runtime() )
			{
				if ( !RebuildRuntime() )
				{
					m_state = 0;
					--m_version;
					m_pendingDetach = true;
					SetNextThink( gpGlobals->curtime + .05f );
					return;
				}
				body = VPhysicsGetObject();
			}
			if ( body )
			{
				body->EnableMotion( true );
				body->Wake();
				body->SetVelocity( &m_pendingVelocity, NULL );
			}
			m_crackStage = 0;
			m_OnDetached.FireOutput( m_attacker, this );
			if ( m_collapse )
				m_OnCollapsed.FireOutput( m_attacker, this );
			if ( m_lifetime > 0 )
				m_removeAt = gpGlobals->curtime + m_lifetime;
		}
	}
	if ( m_state != 0 && VPhysicsGetObject() )
	{
		Vector v;
		AngularImpulse a;
		VPhysicsGetObject()->GetVelocity( &v, &a );
		if ( m_fragmentParent.Get() && gpGlobals->curtime - m_birthTime > 1 )
		{
			IPhysicsObject *body = VPhysicsGetObject();
			if ( body->IsAsleep() && DestructionCollision::HasDebrisSupport( body ) )
				m_state = 2;
			else
			{
				// Sleeping rubble is still movable. If its contact disappeared
				// after a floor was rebuilt, let gravity take over again.
				if ( body->IsAsleep() ) body->Wake();
				m_state = 1;
			}
		}
		const float limit = MAX( 0.0f, destruction_speed.GetFloat() );
		if ( v.LengthSqr() > limit * limit || a.LengthSqr() > 120.0f * 120.0f )
		{
			v = Limited( v, limit );
			a = Limited( a, 120.0f );
			VPhysicsGetObject()->SetVelocity( &v, &a );
		}
	}
	if ( m_state != 0 && m_pendingFragmentCut < 0 && m_removeAt > 0 && gpGlobals->curtime >= m_removeAt )
	{
		// Children replay this entity's cut history, including for late joiners.
		// Keep that authority alive until its last dependent debris body expires.
		CUtlVector<CDestructible *> dependents;
		Cells( dependents );
		FOR_EACH_VEC( dependents, i )
		if ( dependents[i]->m_fragmentParent.Get() == this )
		{
			m_removeAt = gpGlobals->curtime + 1;
			SetNextThink( gpGlobals->curtime + .05f );
			return;
		}
		UTIL_Remove( this );
		return;
	}
	if ( destruction_debug.GetBool() )
	{
		Vector lo, hi;
		CollisionProp()->WorldSpaceAABB( &lo, &hi );
		NDebugOverlay::Box( vec3_origin, lo, hi, m_state ? 255 : 0, m_pendingDetach ? 128 : 255, 0, 0, 0.1f );
		if ( destruction_debug.GetInt() > 1 && VPhysicsGetObject() && s_debugBodies < 8 )
		{
			++s_debugBodies;
			Vector *vertices = NULL;
			int count = physcollision->CreateDebugMesh( VPhysicsGetObject()->GetCollide(), &vertices );
			for ( int i = 0; i + 2 < MIN( count, 1536 ); i += 3 )
			{
				Vector a, b, c;
				VectorTransform( vertices[i], EntityToWorldTransform(), a );
				VectorTransform( vertices[i + 1], EntityToWorldTransform(), b );
				VectorTransform( vertices[i + 2], EntityToWorldTransform(), c );
				NDebugOverlay::Line( a, b, 255, 0, 255, true, 0.1f );
				NDebugOverlay::Line( b, c, 255, 0, 255, true, 0.1f );
				NDebugOverlay::Line( c, a, 255, 0, 255, true, 0.1f );
			}
			if ( vertices )
				physcollision->DestroyDebugMesh( count, vertices );
		}
	}
	SetNextThink( gpGlobals->curtime + ( m_state == 2 || ( m_state && !VPhysicsGetObject() ) ? .5f : .05f ) );
}

void CDestructible::VPhysicsCollision( int index, gamevcollisionevent_t *event )
{
	if ( IsRubble() && event && event->pInternalData )
	{
		CBaseEntity *other = event->pEntities[!index];
		IPhysicsObject *body = event->pObjects[index];
		const Vector &incoming = event->preVelocity[index];
		if ( other && other->IsPlayer() && body && incoming.z < -30.0f )
		{
			Vector point;
			event->pInternalData->GetContactPoint( point );
			if ( point.z >= other->WorldSpaceCenter().z )
			{
				Vector center;
				body->LocalToWorld( &center, body->GetMassCenterLocalSpace() );
				Vector side = center - other->WorldSpaceCenter();
				side.z = 0;
				if ( VectorNormalize( side ) < .5f )
				{
					side.Init( incoming.x, incoming.y, 0 );
					if ( VectorNormalize( side ) < .5f ) side.Init( 1, 0, 0 );
				}
				// Skid off the player's hull instead of balancing on top.
				PhysCallbackSetVelocity( body, side * clamp( -incoming.z * .35f, 32.0f, 95.0f ) );
			}
		}
		return;
	}
	if ( !Attached() || !m_enabled || m_navOpen || !( m_damageMask & 8 ) ||
	     !event || !event->pInternalData || event->collisionSpeed < m_impactMinSpeed ) return;
	IPhysicsObject *strikingBody = event->pObjects[!index];
	if ( !strikingBody || !strikingBody->IsMotionEnabled() ) return;
	CBaseEntity *striker = static_cast<CBaseEntity *>( strikingBody->GetGameData() );
	// The living ragdoll reports its own contact with the aggregate mass.
	if ( striker && ( IsSurvivorFallRagdoll( striker ) || striker->IsPlayer() ||
	                  striker->MyCombatCharacterPointer() ) ) return;
	CDestructible *rubble = dynamic_cast<CDestructible *>( striker );
	if ( rubble && ( rubble->m_fragmentParent.Get() == this ||
	                 ( rubble->m_fragmentParent.Get() && strikingBody->GetMass() < 100 ) ) ) return;
	Vector point;
	event->pInternalData->GetContactPoint( point );
	CBaseEntity *attacker = striker ? striker->HasPhysicsAttacker( 4.0f ) : NULL;
	QueuePhysicsImpact( striker, attacker, point, event->preVelocity[!index], event->collisionSpeed,
	                    strikingBody->GetMass() );
}

void CDestructible::QueuePhysicsImpact( CBaseEntity *striker, CBaseEntity *attacker, const Vector &position,
                                       const Vector &velocity, float speed, float mass )
{
	if ( !Attached() || !m_enabled || m_navOpen || !( m_damageMask & 8 ) || m_impactScale <= 0 ||
	     mass < m_impactMinMass || speed < m_impactMinSpeed ||
	     gpGlobals->curtime - m_lastCollision < m_impactCooldown )
		return;

	const bool livingFall = striker && IsSurvivorFallRagdoll( striker );
	// Limbs share the impact of a landing, so use part of the total mass
	// once, rather than counting each limb's collision as a separate drop.
	const float effectiveMass = livingFall ? mass * .5f : mass;
	const float damage = MIN( 1500.0f, .5f * effectiveMass * Square( speed ) *
	                          MAX( 0.0f, destruction_impact_scale.GetFloat() ) );
	if ( damage <= 0.0f || ( Runtime() && damage * m_impactScale < m_minDamage ) )
		return;
	CTakeDamageInfo info( striker ? striker : this, attacker ? attacker : striker, damage, DMG_CRUSH );
	info.SetDamagePosition( position );
	info.SetDamageForce( velocity * effectiveMass );
	const float impactScale = 1.0f + sqrtf( damage / 75.0f );
	const float maxRadius = livingFall ? MIN( 160.0f, m_cutScale * 2.4f ) : 160.0f;
	const float radius = m_impactRadius > 0 ? m_impactRadius :
	                     clamp( m_cutScale * impactScale, m_cutScale, maxRadius );
	if ( livingFall )
		s_collisionRetirement.QueueImpact( this, info, radius );
	else
		ApplyPhysicsImpact( info, radius );
}

bool CDestructible::ApplyPhysicsImpact( const CTakeDamageInfo &info, float radius )
{
	if ( !Attached() || !m_enabled || m_navOpen || !VPhysicsGetObject() || IsMarkedForDeletion() ||
	     gpGlobals->curtime - m_lastCollision < m_impactCooldown )
		return false;

	m_lastCollision = gpGlobals->curtime;
	if ( Runtime() ) LocalizedDamage( info, radius, true );
	else OnTakeDamage( info );
	return true;
}

void CDestructible::InputEnable( inputdata_t & )
{
	m_enabled = true;
}

void CDestructible::InputDisable( inputdata_t & )
{
	m_enabled = false;
	ExtinguishBurn();
}

void CDestructible::InputApplyDamage( inputdata_t &in )
{
	CTakeDamageInfo d( in.pCaller, in.pActivator, MAX( 0.0f, in.value.Float() ), DMG_GENERIC );
	OnTakeDamage( d );
}

void CDestructible::InputFracture( inputdata_t &in )
{
	CTakeDamageInfo d( in.pCaller, in.pActivator, m_resistance, DMG_GENERIC );
	OnTakeDamage( d );
}

void CDestructible::InputDetach( inputdata_t & )
{
	QueueDetach( false, vec3_origin );
}

void CDestructible::InputCollapse( inputdata_t & )
{
	QueueDetach( true, vec3_origin );
}
CDestructible::~CDestructible()
{
	if ( m_runtimeCollision )
	{
		VPhysicsDestroyObject();
		s_collisionRetirement.Retire( m_runtimeCollision );
		m_runtimeCollision = NULL;
	}
}

std::vector<DestructionGeometry::Solid> CDestructible::Geometry(
    int count, std::vector<DestructionGeometry::Solid> *removed )
{
	if ( m_fragmentParent.Get() )
	{
		std::vector<DestructionGeometry::Solid> debris;
		m_fragmentParent->RemovedGeometry( m_fragmentCut, debris );
		return DestructionEngineGeometry::DebrisSlice( debris, m_fragmentOrdinal, m_fragmentSpan.Get() );
	}
	if ( m_replayModel != GetModelIndex() ) m_removedHistory.Clear();
	int n = count < 0 ? m_cutCount.Get() : MIN( count, m_cutCount.Get() );
	if ( m_replayModel != GetModelIndex() || m_replayCount < 0 || n < m_replayCount )
	{
		m_replayGeometry = DestructionEngineGeometry::Read( GetModelIndex() );
		m_replayRemoved.clear();
		m_replayCount = 0;
		m_replayModel = GetModelIndex();
	}
	for ( int i = m_replayCount; i < n; ++i )
	{
		m_replayGeometry = DestructionEngineGeometry::Operation(
		    m_replayGeometry, m_cutPosition[i], m_cutRadius[i], m_cutSeed[i], &m_replayRemoved,
		    m_profile, m_fragmentSize.Get(), m_woodGrain.Get(), m_fragmentCount.Get() );
		m_removedHistory.Store( i, m_replayRemoved );
	}
	m_replayCount = n;
	if ( removed )
		*removed = m_replayRemoved;
	return m_replayGeometry;
}

void CDestructible::RemovedGeometry( int cut, std::vector<DestructionGeometry::Solid> &out )
{
	if ( !m_removedHistory.Find( cut, out ) ) Geometry( cut + 1, &out );
}

void CDestructible::BeginFragments( int cut, int span )
{
	m_pendingFragmentCut = cut;
	m_pendingFragmentNext = 0;
	m_pendingFragmentTotal = int( m_replayRemoved.size() );
	if ( m_fragmentCount.Get() > 0 && span <= 1 )
		m_pendingFragmentTotal = MIN( m_pendingFragmentTotal, m_fragmentCount.Get() );
	m_pendingFragmentSpan = MAX( 1, span );
	m_fragmentDeadline = gpGlobals->curtime + m_debrisSpawnWindow;
}

void CDestructible::ServiceFragments()
{
	if ( m_pendingFragmentCut < 0 || IsMarkedForDeletion() )
		return;
	if ( gpGlobals->curtime >= m_fragmentDeadline )
	{
		// Leave the authoritative cut in place. Unborn rubble must not pop
		// into existence at the old impact point seconds later.
		m_pendingFragmentCut = -1;
		return;
	}
	if ( s_spawnTick != gpGlobals->tickcount )
	{
		s_spawnTick = gpGlobals->tickcount;
		s_spawnJobs = 0;
		s_spawnMS = 0;
	}
	while ( m_pendingFragmentNext < m_pendingFragmentTotal &&
	        s_spawnJobs < MAX( 1, destruction_spawn_jobs.GetInt() ) &&
	        s_spawnMS < MAX( .1f, destruction_spawn_ms.GetFloat() ) )
	{
		if ( AwakeCount() >= MAX( 1, destruction_active_limit.GetInt() ) )
			return;
		CUtlVector<CDestructible *> debris;
		Cells( debris );
		int bodyCount = 0;
		CDestructible *oldest = NULL;
		FOR_EACH_VEC( debris, d )
		if ( debris[d]->m_fragmentParent.Get() && debris[d]->VPhysicsGetObject() )
		{
			++bodyCount;
			if ( debris[d]->m_state == 2 && debris[d]->m_lifetime > 0 &&
			     gpGlobals->curtime - debris[d]->m_birthTime > 3 &&
			     ( !oldest || debris[d]->m_birthTime < oldest->m_birthTime ) )
				oldest = debris[d];
		}
		if ( bodyCount >= clamp( destruction_debris_limit.GetInt(), 16, 512 ) )
		{
			if ( oldest ) UTIL_Remove( oldest );
			return;
		}
		CFastTimer timer;
		timer.Start();
		int i = m_pendingFragmentNext;
		CDestructible *fragment = static_cast<CDestructible *>( CreateEntityByName( "func_destructible" ) );
		if ( !fragment )
			return;
		fragment->m_fragmentParent = this;
		fragment->m_fragmentCut = m_pendingFragmentCut;
		fragment->m_fragmentOrdinal = i;
		fragment->m_profile = m_profile;
		fragment->m_charAmount = m_charAmount.Get();
		fragment->m_burnPosition = m_burnPosition.Get();
		fragment->m_fragmentSize = m_fragmentSize.Get();
		fragment->m_woodGrain = m_woodGrain.Get();
		fragment->m_fragmentCount = m_fragmentCount.Get();
		fragment->m_interiorIndex = m_interiorIndex.Get();
		fragment->m_exteriorIndex = m_exteriorIndex.Get();
		fragment->m_surface = m_surface;
		fragment->m_group = m_group;
		fragment->m_fragmentSpan = MIN( m_pendingFragmentSpan, m_pendingFragmentTotal - i );
		fragment->m_lifetime = m_lifetime;
		fragment->m_fireScale = m_fireScale;
		fragment->m_burnTime = m_burnTime;
		fragment->m_burnDamage = m_burnDamage;
		fragment->m_damageMask = m_damageMask;
		fragment->m_waterExtinguishes = m_waterExtinguishes;
		fragment->m_rainResponse = m_rainResponse;
		fragment->SetModelName( GetModelName() );
		fragment->SetAbsOrigin( GetAbsOrigin() );
		fragment->SetAbsAngles( GetAbsAngles() );
		DispatchSpawn( fragment );
		if ( !fragment->VPhysicsGetObject() && m_pendingFragmentSpan > 1 )
			m_pendingFragmentSpan = 1;
		else if ( fragment->VPhysicsGetObject() )
		{
			// Use each actual body's mass center rather than the shared brush origin.
			Vector center;
			fragment->VPhysicsGetObject()->LocalToWorld( &center,
			    fragment->VPhysicsGetObject()->GetMassCenterLocalSpace() );
			Vector impact;
			EntityToWorldSpace( m_cutPosition[m_pendingFragmentCut], &impact );
			Vector radial = center - impact;
			VectorNormalize( radial );
			Vector v = Limited( m_fragmentVelocity * ( .65f + ( i * 13 % 35 ) * .01f ) +
			                    radial * MIN( 100.0f, m_fragmentVelocity.Length() * .4f ) +
			                    Vector( 0, 0, MIN( 35.0f, m_fragmentVelocity.Length() * .12f ) ),
			                    MAX( 0.0f, destruction_speed.GetFloat() ) );
			const bool collapse = m_cutRadius[m_pendingFragmentCut] <= 0;
			float spinScale = collapse ? .10f : clamp( 16 / sqrtf( MAX( 1.0f, fragment->Mass() ) ), .25f, 1.0f );
			AngularImpulse spin( ( ( i * 37 % 111 ) - 55 ) * spinScale,
			                     ( ( i * 53 % 121 ) - 60 ) * spinScale,
			                     ( ( i * 71 % 101 ) - 50 ) * spinScale );
			fragment->VPhysicsGetObject()->SetVelocity( &v, &spin );
		}
		// If a compound body was rejected, try its individual pieces before
		// skipping this ordinal. Their smaller hulls may clear the obstruction.
		if ( fragment->VPhysicsGetObject() || fragment->m_fragmentSpan.Get() == 1 )
			m_pendingFragmentNext += fragment->m_fragmentSpan.Get();
		++s_spawnJobs;
		timer.End();
		s_spawnMS += timer.GetDuration().GetMillisecondsF();
	}
	if ( m_pendingFragmentNext >= m_pendingFragmentTotal )
		m_pendingFragmentCut = -1;
}

bool CDestructible::RebuildRuntime()
{
	CFastTimer rebuild;
	rebuild.Start();
	auto solids = Geometry();
	CPhysCollide *collision = DestructionEngineGeometry::Collision( solids );
	if ( !solids.empty() && !collision )
	{
		Warning( "destruction runtime: convex build rejected\n" );
		return false;
	}
	IPhysicsObject *body = NULL;
	if ( collision )
	{
		if ( !m_navOpen )
		{
			IPhysicsObject *previous = VPhysicsGetObject();
			Vector mins, maxs;
			physcollision->CollideGetAABB( &mins, &maxs, collision, GetAbsOrigin(), GetAbsAngles() );
			for ( int slot = 1; slot <= gpGlobals->maxClients; ++slot )
			{
				CBasePlayer *player = UTIL_PlayerByIndex( slot );
				if ( !player || !player->IsAlive() || !player->IsSolid() ||
				     player->GetMoveType() == MOVETYPE_NOCLIP ) continue;
				const Vector &origin = player->GetAbsOrigin();
				const Vector &low = player->WorldAlignMins();
				const Vector &high = player->WorldAlignMaxs();
				if ( !IsBoxIntersectingBox( mins, maxs, origin + low, origin + high ) ) continue;
				const Vector inset( .25f, .25f, .25f );
				Ray_t ray;
				ray.Init( origin, origin, low + inset, high - inset );
				if ( !DestructionCollision::OverlapsPlayerHull( physcollision, collision, GetAbsOrigin(), GetAbsAngles(), ray ) )
					continue;
				// Subtracting material may help a player who already overlaps the wall.
				if ( !m_state && previous && DestructionCollision::OverlapsPlayerHull(
				        physcollision, previous->GetCollide(), GetAbsOrigin(), GetAbsAngles(), ray ) )
					continue;
				// A new or detached hull must never become solid inside a player.
				physcollision->DestroyCollide( collision );
				return false;
			}
		}
		objectparams_t params = g_PhysDefaultObjectParams;
		params.pGameData = this;
		params.pName = GetClassname();
		params.enableCollisions = false;
		params.volume = 0;
		for ( const auto &piece : solids )
			params.volume += float( DestructionGeometry::Volume( piece ) );
		params.mass = clamp( float( params.volume * .000016387 ) *
		    (m_materialDensity > 0 ? m_materialDensity : DestructionMaterials::Get(m_profile).density), 1.0f, 50000.0f );
		float initialMass = m_fragmentParent.Get() ? m_fragmentParent->m_initialMass : m_initialMass;
		float initialVolume = m_fragmentParent.Get() ? m_fragmentParent->m_initialVolume : m_initialVolume;
		if ( initialVolume > 0 )
			params.mass = clamp( initialMass * params.volume / initialVolume, 1.0f, 50000.0f );
		int surface = physprops->GetSurfaceIndex( m_surface != NULL_STRING ? STRING(m_surface) : DestructionMaterials::Get(m_profile).surface );
		body = m_state
		           ? physenv->CreatePolyObject( collision, surface, GetAbsOrigin(), GetAbsAngles(), &params )
		           : physenv->CreatePolyObjectStatic( collision, surface, GetAbsOrigin(), GetAbsAngles(),
		                                              &params );
		if ( !body )
		{
			physcollision->DestroyCollide( collision );
			Warning( "destruction runtime: body creation rejected\n" );
			return false;
		}
	}
	// Save the old support bounds: the replacement can be smaller or empty.
	Vector oldMins, oldMaxs;
	const bool replacedSupport = !m_fragmentParent.Get() && VPhysicsGetObject() &&
	                             !VPhysicsGetObject()->IsMotionEnabled();
	if ( replacedSupport ) CollisionProp()->WorldSpaceAABB( &oldMins, &oldMaxs );
	VPhysicsDestroyObject();
	if ( m_runtimeCollision )
		s_collisionRetirement.Retire( m_runtimeCollision );
	m_runtimeCollision = collision;
	if ( body )
	{
		VPhysicsSetObject( body );
		body->SetCallbackFlags( body->GetCallbackFlags() | CALLBACK_GLOBAL_COLLISION );
		body->EnableCollisions( !m_navOpen );
		body->EnableMotion( m_state != 0 );
		if ( m_state == 1 )
			body->Wake();
		else
			body->Sleep();
		Vector lo, hi;
		physcollision->CollideGetAABB( &lo, &hi, collision, vec3_origin, vec3_angle );
		SetCollisionBounds( lo, hi );
		if ( m_fragmentParent.Get() )
		{
			// All visible physical debris blocks players, traces and other bodies.
			SetCollisionGroup( COLLISION_GROUP_NONE );
			const float damping = .35f, rotationDamping = .6f;
			body->SetDamping( &damping, &rotationDamping );
		}
	}
	if ( body && !m_navOpen )
		RemoveSolidFlags( FSOLID_NOT_SOLID );
	else
		AddSolidFlags( FSOLID_NOT_SOLID );
	if ( replacedSupport )
	{
		// Sleeping props may keep sleeping after the contact is deleted.
		// Wake nearby movable bodies; the new hull decides which still rest.
		const Vector margin( 8, 8, 16 );
		CBaseEntity *nearby[128];
		int count = UTIL_EntitiesInBox( nearby, ARRAYSIZE( nearby ), oldMins - margin, oldMaxs + margin, 0 );
		for ( int i = 0; i < count; ++i )
		{
			CBaseEntity *entity = nearby[i];
			if ( !entity || entity == this || entity->GetMoveType() != MOVETYPE_VPHYSICS ) continue;
			IPhysicsObject *objects[VPHYSICS_MAX_OBJECT_LIST_COUNT];
			int bodies = entity->VPhysicsGetObjectList( objects, ARRAYSIZE( objects ) );
			for ( int j = 0; j < bodies; ++j )
				if ( objects[j] && objects[j]->IsMoveable() && objects[j]->IsAsleep() )
					objects[j]->Wake();
		}
	}
	AddSolidFlags( FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
	rebuild.End();
	s_rebuildMS = rebuild.GetDuration().GetMillisecondsF();
	++s_rebuildCount;
	return true;
}

int CDestructible::UpdateTransmitState()
{
	return Runtime() && !m_fragmentParent.Get() ? SetTransmitState( FL_EDICT_ALWAYS )
	                                            : BaseClass::UpdateTransmitState();
}

void CDestructible::TraceAttack( const CTakeDamageInfo &info, const Vector &direction, trace_t *trace )
{
	CTakeDamageInfo hit( info );
	hit.SetDamagePosition( trace->endpos );
	if ( Runtime() )
	{
		float radius = ( hit.GetDamageType() & DMG_BLAST ) && hit.GetRadius() > 0
		                   ? MAX( m_cutScale, hit.GetRadius() * .5f ) : m_cutScale;
		LocalizedDamage( hit, radius, true );
		return;
	}
	BaseClass::TraceAttack( hit, direction, trace );
}

bool CDestructible::TestCollision( const Ray_t &ray, unsigned int mask, trace_t &trace )
{
	if ( m_navOpen )
		return false;
	if ( !Runtime() )
		return BaseClass::TestCollision( ray, mask, trace );
	if ( !( mask & CONTENTS_SOLID ) )
		return false;
	const CPhysCollide *collision = m_runtimeCollision;
	if ( !collision && !m_cutCount && VPhysicsGetObject() )
		collision = VPhysicsGetObject()->GetCollide();
	if ( !collision )
		return false;
	physcollision->TraceBox( ray, collision, GetAbsOrigin(), GetAbsAngles(), &trace );
	if ( trace.DidHit() )
	{
		trace.m_pEnt = this;
		trace.contents = CONTENTS_SOLID;
		return true;
	}
	return false;
}

void CDestructible::LocalizedDamage( const CTakeDamageInfo &info, float radius, bool positionValid )
{
	if ( !m_enabled || m_navOpen || info.GetDamage() <= 0 || !VPhysicsGetObject() )
		return;
	int bit = info.GetDamageType(), source = 0;
#ifdef TERROR
	const bool tankPunch = ( bit & DMG_CLUB ) && info.GetInflictor() &&
	                       FClassnameIs( info.GetInflictor(), "weapon_tank_claw" );
#endif
	if ( bit & ( DMG_BURN | DMG_SLOWBURN ) )
	{
		Vector position = info.GetDamagePosition();
		if ( !positionValid && position.IsZero() )
			position = info.GetInflictor() ? info.GetInflictor()->WorldSpaceCenter() : WorldSpaceCenter();
		IgniteAt( position );
	}
	if ( !Attached() || m_cutCount >= DESTRUCTION_MAX_CUTS ) return;
	float scale = 1;
	if ( bit & DMG_BLAST )
	{
		source = 1;
		scale = m_blastScale;
	}

	else if ( bit & ( DMG_BULLET | DMG_BUCKSHOT ) )
	{
		source = 2;
		scale = m_bulletScale;
	}

	else if ( bit & ( DMG_CLUB | DMG_SLASH ) )
	{
		source = 4;
		scale = m_meleeScale;
#ifdef TERROR
		if ( tankPunch )
		{
			scale *= m_tankScale;
			if ( m_tankRadius > 0 ) radius = m_tankRadius;
		}
#endif
	}

	else if ( bit & ( DMG_CRUSH | DMG_VEHICLE ) )
	{
		source = 8;
		scale = m_impactScale;
	}

	if ( !source && bit != DMG_GENERIC )
		return;
	if ( source && !( m_damageMask & source ) )
		return;
	const float damage = info.GetDamage() * scale;
	if ( source && damage < m_minDamage ) return;
	if ( scale <= 0 )
		return;
	Vector position = info.GetDamagePosition();
	if ( !positionValid && position.IsZero() )
		position = source == 1 && info.GetInflictor() ? info.GetInflictor()->GetAbsOrigin() : WorldSpaceCenter();
	if ( source == 1 && !positionValid )
	{
		Vector contact;
		if ( !ClosestPoint( position, contact ) ||
		     ( info.GetRadius() > 0 && ( contact - position ).LengthSqr() > Square( info.GetRadius() ) ) )
			return;
		position = contact;
	}
	if ( source == 1 )
	{
		// Stronger local pressure can open a larger hole, within the same
		// cut budget. The game already applies falloff and obstruction.
		const float pressure = damage / MAX( m_resistance, 1.0f );
		radius *= sqrtf( clamp( pressure, 1.0f, 2.5f ) );
	}
	float cutRadius = clamp( radius * sqrtf( MAX( scale, .01f ) ), 2.0f, 256.0f );
	Vector impulse = info.GetDamageForce() / MAX( Mass(), 1.0f );
#ifdef TERROR
	if ( source == 4 && tankPunch && impulse.IsZero() && info.GetAttacker() )
	{
		impulse = position - info.GetAttacker()->WorldSpaceCenter();
		VectorNormalize( impulse );
		impulse *= 150.0f;
	}
#endif
	Vector velocity = Limited( impulse * scale, destruction_speed.GetFloat() );
	const bool hasActiveDamage = m_pendingDamage > 0 || m_damage > 0;
	if ( !hasActiveDamage || m_burnCut ||
	     ( position - m_runtimePosition ).LengthSqr() > Square( MAX( cutRadius, m_runtimeRadius ) * .5f ) )
	{
		int match = -1, weakest = -1;
		float nearestDistance = FLT_MAX;
		for ( int i = 0; i < m_queuedCount; ++i )
		{
			const float distance = ( position - m_queuedPosition[i] ).LengthSqr();
			if ( distance < nearestDistance && distance <= Square( MAX( cutRadius, m_queuedRadius[i] ) * .5f ) )
			{
				match = i;
				nearestDistance = distance;
			}
			if ( weakest < 0 || m_queuedDamage[i] < m_queuedDamage[weakest] )
				weakest = i;
		}
		if ( match >= 0 )
		{
			m_queuedDamage[match] = MIN( 1000000.0f, m_queuedDamage[match] + damage );
			m_queuedRadius[match] = MAX( m_queuedRadius[match], cutRadius );
			m_queuedVelocity[match] = Limited( m_queuedVelocity[match] + velocity, destruction_speed.GetFloat() );
			m_queuedAttacker[match] = info.GetAttacker();
			return;
		}
		if ( hasActiveDamage )
		{
			if ( m_queuedCount == ARRAYSIZE( m_queuedDamage ) &&
			     ( m_queuedDamage[weakest] >= m_resistance || damage < m_queuedDamage[weakest] ) )
				return;

			const int i = m_queuedCount < ARRAYSIZE( m_queuedDamage ) ? m_queuedCount++ : weakest;
			m_queuedPosition[i] = position;
			m_queuedRadius[i] = cutRadius;
			m_queuedDamage[i] = damage;
			m_queuedVelocity[i] = velocity;
			m_queuedAttacker[i] = info.GetAttacker();
			return;
		}
	}
	if ( !hasActiveDamage )
	{
		m_runtimePosition = position;
		m_runtimeRadius = cutRadius;
	}
	else
		m_runtimeRadius = MAX( m_runtimeRadius, cutRadius );
	m_pendingDamage = MIN( 1000000.0f, m_pendingDamage + damage );
	m_attacker = info.GetAttacker();
	m_pendingVelocity = Limited( m_pendingVelocity + velocity, destruction_speed.GetFloat() );
}

void CDestructible::InputIgnite( inputdata_t & )
{
	Vector p = m_runtimePosition;
	if ( p.IsZero() )
	{
		Vector lo, hi;
		CollisionProp()->WorldSpaceAABB( &lo, &hi );
		p = ( lo + hi ) * .5f;
		p.y = lo.y - 4;
		p.z = MIN( lo.z + 16, p.z );
	}
	IgniteAt( p );
}

void CDestructible::InputIgniteAt( inputdata_t &data )
{
	Vector position;
	data.value.Vector3D( position );
	IgniteAt( position );
}

bool CDestructible::CanIgnite() const
{
	return Runtime() && m_enabled && !m_navOpen && !m_burning && !m_burnConsumed &&
	       m_fireScale > 0 && m_burnDamage > 0 && ( m_damageMask & 16 );
}

void CDestructible::ExposeToFire( CDestructible *source, const Vector &position )
{
	const float now = gpGlobals->curtime;
	if ( m_heatSource.Get() != source || now - m_heatLast > .5f )
	{
		m_heatSource = source;
		m_heatSince = now;
	}
	m_heatLast = now;
	if ( now - m_heatSince >= .65f ) IgniteAt( position );
}

void CDestructible::IgniteAt( const Vector &position )
{
	if ( !CanIgnite() || !VPhysicsGetObject() )
		return;
	Vector contact, towardAir;
	if ( !ClosestPoint( position, contact, &towardAir ) ) return;
	if ( m_waterExtinguishes && ( UTIL_PointContents( contact, MASK_WATER ) & MASK_WATER ) ) return;
	if ( m_rainWetness > 0 && m_rainResponse > 0 )
	{
		if ( GetDestructionRainExposure( contact + towardAir * 4 + Vector( 0, 0, 1 ) ) <= 0 )
			m_rainWetness = 0;
		else if ( m_rainWetness >= 1.0f )
			return;
	}
	CUtlVector<CDestructible *> cells;
	Cells( cells );
	int burning = 0;
	FOR_EACH_VEC( cells, i ) if ( cells[i]->m_burning )++ burning;
	if ( burning >= 24 )
		return;
	Vector localContact;
	WorldToEntitySpace( contact, &localContact );
	// A cooled surface can catch again. Retain its char when heat returns to
	// the same spot, while giving the new flame time to erode that spot.
	const float previousChar = ( localContact - m_burnPosition.Get() ).LengthSqr() <= Square( 32.0f ) ?
	                           MIN( .8f, m_charAmount.Get() ) : 0.0f;
	m_charAmount = previousChar;
	m_burning = true;
	float duration = clamp( m_burnTime * 12.0f / ( m_burnDamage * m_fireScale ), 8.0f, 240.0f );
	m_burnStarted = gpGlobals->curtime - m_charAmount.Get() * duration;
	m_burnEnd = m_burnStarted + duration;
	m_nextBurn = gpGlobals->curtime + .25f;
	m_nextBurnVisual = gpGlobals->curtime + .65f;
	m_nextBurnCut = gpGlobals->curtime + ( m_burnInterval > 0 ? m_burnInterval : clamp( duration * .06f, 1.0f, 5.0f ) );
	m_burnPosition = localContact;
	VectorIRotate( towardAir, EntityToWorldTransform(), m_burnAir );
	FireSystem_StartFire( contact + towardAir * 3 + Vector( 0, 0, 2 ), 40, .2f, 1.25f,
	                      SF_FIRE_DONT_DROP | SF_FIRE_START_ON | SF_FIRE_START_FULL, this );
	m_OnIgnited.FireOutput( this, this );
}

void CDestructible::ServiceBurn()
{
	const float step = clamp( gpGlobals->curtime - m_nextBurn + .25f, .25f, .5f );
	m_nextBurn = gpGlobals->curtime + .25f;
	const float duration = MAX( 1.0f, m_burnEnd - m_burnStarted );
	Vector ignition;
	EntityToWorldSpace( m_burnPosition.Get(), &ignition );
	Vector air;
	VectorRotate( m_burnAir, EntityToWorldTransform(), air );
	if ( m_rainResponse > 0 )
	{
		const float rain = GetDestructionRainExposure( ignition + air * 4 + Vector( 0, 0, 1 ) );
		m_rainWetness = clamp( m_rainWetness + step * ( rain > 0 ? rain * m_rainResponse * .5f : -.6f ), 0.0f, 1.0f );
		if ( m_rainWetness >= 1.0f )
		{
			ExtinguishBurn();
			return;
		}
		const float delay = step * .75f * m_rainWetness;
		m_burnStarted += delay;
		m_burnEnd += delay;
	}
	if ( m_waterExtinguishes && ( UTIL_PointContents( ignition, MASK_WATER ) & MASK_WATER ) )
	{
		ExtinguishBurn();
		return;
	}
	m_charAmount = clamp( ( gpGlobals->curtime - m_burnStarted ) / duration, 0.0f, 1.0f );
	if ( gpGlobals->curtime >= m_burnEnd )
	{
		ExtinguishBurn();
		return;
	}

	Vector contact;
	const float radius = clamp( m_cutScale + m_burnErosion * m_charAmount.Get(), 8.0f, 192.0f );
	if ( !ClosestPoint( ignition, contact ) || ( contact - ignition ).LengthSqr() > Square( radius + 4 ) )
	{
		ExtinguishBurn();
		return;
	}
	// Keep the visible front on the same surviving surface as the next cut.
	Vector towardAir = ignition - contact;
	if ( VectorNormalize( towardAir ) > .01f ) VectorIRotate( towardAir, EntityToWorldTransform(), m_burnAir );
	else towardAir = air;
	const float frontMoveSquared = ( contact - ignition ).LengthSqr();
	if ( frontMoveSquared > .25f )
		WorldToEntitySpace( contact, &m_burnPosition.GetForModify() );
	if ( frontMoveSquared > Square( 4.0f ) || gpGlobals->curtime >= m_nextBurnVisual )
	{
		m_nextBurnVisual = gpGlobals->curtime + .65f;
		FireSystem_StartFire( contact + towardAir * 3 + Vector( 0, 0, 2 ), 36 - 20 * m_rainWetness, .2f, 1.25f,
		                      SF_FIRE_DONT_DROP | SF_FIRE_START_ON | SF_FIRE_START_FULL, this );
	}

	if ( !Attached() || m_rainWetness >= .35f ) return;
	if ( gpGlobals->curtime >= m_nextBurnCut && !m_burnCut && !m_pendingDamage &&
	     m_damage < m_resistance )
	{
		m_damage = 0;
		m_runtimePosition = contact;
		m_runtimeRadius = radius;
		m_pendingDamage = m_resistance;
		m_pendingVelocity.Init();
		m_burnCut = true;
		m_nextBurnCut = gpGlobals->curtime + ( m_burnInterval > 0 ? m_burnInterval : clamp( duration * .06f, 1.0f, 5.0f ) );
	}

	if ( m_burnSpread <= 0 ) return;
	CUtlVector<CDestructible *> neighbors;
	Cells( neighbors, m_group );
	CDestructible *nearestNeighbor = NULL;
	float bestDistance = Square( m_burnSpread );
	FOR_EACH_VEC( neighbors, i )
	{
		CDestructible *other = neighbors[i];
		if ( other == this || !other->Attached() || !other->CanIgnite() || !other->VPhysicsGetObject() )
			continue;
		Vector nearest;
		other->CollisionProp()->CalcNearestPoint( contact, &nearest );
		if ( ( nearest - contact ).LengthSqr() > bestDistance ||
		     !other->ClosestPoint( contact, nearest ) || ( nearest - contact ).LengthSqr() > bestDistance ||
		     ( other->m_waterExtinguishes && ( UTIL_PointContents( nearest, MASK_WATER ) & MASK_WATER ) ) )
			continue;
		trace_t trace;
		UTIL_TraceLine( contact, nearest, MASK_FIRE_SOLID, this, COLLISION_GROUP_NONE, &trace );
		if ( trace.m_pEnt == other || ( !trace.startsolid && trace.fraction >= .99f ) )
		{
			nearestNeighbor = other;
			bestDistance = ( nearest - contact ).LengthSqr();
		}
	}
	if ( nearestNeighbor ) nearestNeighbor->ExposeToFire( this, contact );
}

void CDestructible::InputExtinguish( inputdata_t & )
{
	ExtinguishBurn();
}

void CDestructible::ExtinguishBurn()
{
	if ( !m_burning ) return;
	m_burning = false;
	if ( m_burnCut )
	{
		m_burnCut = false;
		m_pendingDamage = m_damage = 0;
	}
	// Front flames expire quickly on their own. Extinguishing one brush
	// should not remove an independent fire on the adjacent brush.
	m_OnExtinguished.FireOutput( this, this );
}

bool CDestructible::StructuralWarning( bool unstable, const Vector &worldPosition )
{
	if ( !unstable )
	{
		m_unstable = false;
		m_collapseAt = 0;
		return false;
	}
	if ( !m_unstable )
	{
		m_unstable = true;
		WorldToEntitySpace( worldPosition, &m_warningPosition.GetForModify() );
		m_collapseAt = gpGlobals->curtime + clamp( m_collapseDelay, 0.0f, 5.0f );
		m_OnWeakened.FireOutput( m_attacker, this );
	}
	return gpGlobals->curtime >= m_collapseAt;
}

bool CDestructible::CollapseRuntime()
{
	if ( m_pendingFragmentCut >= 0 || s_runtimeJobs >= MAX( 1, destruction_runtime_jobs.GetInt() ) )
		return false;
	auto before = Geometry();
	if ( before.empty() )
	{
		m_pendingDetach = false;
		m_unstable = false;
		return true;
	}
	int index = m_cutCount;
	int seed = ( entindex() * 1664525u ) ^ uint32_t( index + 1 );
	if ( m_fracturePhysics != 1 || m_burnConsumed ) seed = 0;
	std::vector<DestructionGeometry::Solid> removed;
	if ( m_fracturePhysics && !m_burnConsumed )
		DestructionEngineGeometry::Operation( before, vec3_origin, 0, seed, &removed,
		                                      m_profile, m_fragmentSize.Get(), m_woodGrain.Get(), m_fragmentCount.Get() );
	Vector center;
	WorldToEntitySpace( WorldSpaceCenter(), &center );
	m_cutPosition.Set( index, center );
	m_cutRadius.Set( index, 0 );
	m_cutSeed.Set( index, seed );
	++m_cutCount;
	++m_version;
	++s_runtimeJobs;
	m_replayGeometry.clear();
	m_replayRemoved = std::move( removed );
	m_replayCount = m_cutCount;
	m_replayModel = GetModelIndex();
	// Empty remaining geometry cannot fail a convex collision build.
	RebuildRuntime();
	m_removedHistory.Store( index, m_replayRemoved );
	BeginFragments( m_fracturePhysics && !m_burnConsumed ? index : -1,
	                m_fracturePhysics == 2 ? int( m_replayRemoved.size() ) : 1 );
	m_fragmentVelocity = m_pendingVelocity;
	m_pendingDetach = false;
	m_unstable = false;
	m_state = 1;
	m_crackStage = 0;
	m_burning = false;
	m_removeAt = m_pendingFragmentCut < 0 ? gpGlobals->curtime + 1 :
	             m_lifetime > 0 ? gpGlobals->curtime + m_lifetime : 0;
	m_OnDetached.FireOutput( m_attacker, this );
	if ( m_collapse ) m_OnCollapsed.FireOutput( m_attacker, this );
	if ( m_burnConsumed ) m_OnBurned.FireOutput( this, this );
	ServiceFragments();
	return true;
}

bool CDestructible::DetachRuntimePiece( int piece )
{
	if ( m_pendingDetach || m_pendingFragmentCut >= 0 || gpGlobals->curtime < m_nextCutAttempt || !Runtime() || !Attached() ||
	     m_cutCount >= DESTRUCTION_MAX_CUTS )
		return false;
	if ( s_runtimeTick != gpGlobals->tickcount )
	{
		s_runtimeTick = gpGlobals->tickcount;
		s_runtimeJobs = 0;
	}
	if ( s_runtimeJobs >= MAX( 1, destruction_runtime_jobs.GetInt() ) )
		return false;
	auto solids = Geometry();
	if ( piece < 0 || piece >= int( solids.size() ) )
		return false;
	auto previousRemoved = m_replayRemoved;
	int index = m_cutCount;
	m_cutPosition.Set( index, vec3_origin );
	m_cutRadius.Set( index, float( -piece - 1 ) );
	int seed = ( entindex() * 1664525u ) ^ uint32_t( index + 1 );
	if ( !seed ) seed = 1;
	if ( m_fracturePhysics != 1 ) seed = 0;
	m_cutSeed.Set( index, seed );
	++m_cutCount;
	++m_version;
	m_replayGeometry = solids;
	m_replayRemoved = seed ? DestructionGeometry::MaterialPieces(
	                             { solids[piece] }, uint32_t( seed ), m_profile, m_fragmentSize.Get(), true,
	                             m_woodGrain.Get(), m_fragmentCount.Get() ) :
	                         std::vector<DestructionGeometry::Solid>{ solids[piece] };
	m_replayGeometry.erase( m_replayGeometry.begin() + piece );
	m_replayCount = m_cutCount;
	++s_runtimeJobs;
	if ( !RebuildRuntime() )
	{
		--m_cutCount;
		--m_version;
		m_replayGeometry = std::move( solids );
		m_replayRemoved = std::move( previousRemoved );
		m_replayCount = m_cutCount;
		m_nextCutAttempt = gpGlobals->curtime + 1;
		return false;
	}
	BeginFragments( m_fracturePhysics ? index : -1, 1 );
	m_fragmentVelocity.Init();
	m_removedHistory.Store( index, m_replayRemoved );
	ServiceFragments();
	m_OnDetached.FireOutput( this, this );
	m_OnCollapsed.FireOutput( this, this );
	if ( m_replayGeometry.empty() )
	{
		m_state = 1;
		m_burning = false;
		m_removeAt = gpGlobals->curtime + MAX( 1.0f, m_lifetime );
	}
	return true;
}

void CDestructible::NavAuthoring( bool open )
{
	if ( !m_navPass || m_state != 0 )
		return;
	m_navOpen = open;
	if ( open )
		AddSolidFlags( FSOLID_NOT_SOLID );
	else
		RemoveSolidFlags( FSOLID_NOT_SOLID );
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableCollisions( !open );
}

class CDestructionOcclusionFilter : public CTraceFilterSimple
{
  public:
	CDestructionOcclusionFilter( bool protect = false )
	    : CTraceFilterSimple( NULL, COLLISION_GROUP_NONE ), m_protect( protect )
	{
	}

	bool ShouldHitEntity( IHandleEntity *handle, int mask )
	{
		CBaseEntity *entity = EntityFromEntityHandle( handle );
		if ( entity && FClassnameIs( entity, "func_destructible" ) &&
		     ( !m_protect || static_cast<CDestructible *>( entity )->AllowsBlast() ) )
			return false;
		return BaseClassFilter( handle, mask );
	}

  private:
	bool m_protect;
	bool BaseClassFilter( IHandleEntity *handle, int mask )
	{
		return CTraceFilterSimple::ShouldHitEntity( handle, mask );
	}
};

bool CDestructible::ClosestPoint( const Vector &position, Vector &nearest, Vector *outward )
{
	IPhysicsObject *body = VPhysicsGetObject();
	if ( !body ) return false;
	Ray_t point;
	point.Init( position, position );
	trace_t inside;
	enginetrace->ClipRayToEntity( point, MASK_SOLID, this, &inside );
	if ( inside.startsolid && !outward )
	{
		nearest = position;
		return true;
	}

	const CPhysCollide *shape = body->GetCollide();
	if ( shape != m_contactShape || m_version != m_contactRevision )
	{
		m_contactShape = shape;
		m_contactRevision = m_version;
		m_contactTriangles.clear();
		Vector *vertices = NULL;
		int count = physcollision->CreateDebugMesh( shape, &vertices );
		if ( vertices && count > 0 )
		{
			m_contactTriangles.reserve( count );
			for ( int i = 0; i < count; ++i )
				m_contactTriangles.push_back( DestructionEngineGeometry::Convert( vertices[i] ) );
		}
		if ( vertices ) physcollision->DestroyDebugMesh( count, vertices );
	}
	Vector localPosition;
	WorldToEntitySpace( position, &localPosition );
	using namespace DestructionGeometry;
	const Point local = DestructionEngineGeometry::Convert( localPosition );
	Point closest;
	size_t closestFace = 0;
	double best = 1e60;
	for ( size_t i = 0; i + 2 < m_contactTriangles.size(); i += 3 )
	{
		Point candidate = ClosestTriangle( local, m_contactTriangles[i], m_contactTriangles[i+1],
		                                  m_contactTriangles[i+2] );
		double distance = ( candidate - local ).length2();
		if ( distance < best )
		{
			best = distance;
			closest = candidate;
			closestFace = i;
		}
	}
	if ( best >= 1e60 ) return false;
	EntityToWorldSpace( DestructionEngineGeometry::Convert( closest ), &nearest );
	if ( outward )
	{
		*outward = inside.startsolid ? nearest - position : position - nearest;
		if ( VectorNormalize( *outward ) < .01f )
		{
			const Point &a = m_contactTriangles[closestFace];
			const Point &b = m_contactTriangles[closestFace + 1];
			const Point &c = m_contactTriangles[closestFace + 2];
			const Vector normal = DestructionEngineGeometry::Convert( ( b - a ).cross( c - a ).normalized() );
			VectorRotate( normal, EntityToWorldTransform(), *outward );
			const Vector probe = nearest + *outward;
			point.Init( probe, probe );
			enginetrace->ClipRayToEntity( point, MASK_SOLID, this, &inside );
			if ( inside.startsolid ) *outward *= -1.0f;
		}
	}
	return true;
}

Vector CDestructible::BodyTarget( const Vector &position, bool noisy )
{
	Vector contact;
	if ( Runtime() && !noisy && VPhysicsGetObject() && ClosestPoint( position, contact ) )
		return contact;
	return BaseClass::BodyTarget( position, noisy );
}

void DestructionImpulse( const Vector &position, float radius, float energy, const Vector &direction,
                         CBaseEntity *attacker, string_t group, CBaseEntity *ignore )
{
	if ( radius <= 0 || energy <= 0 )
		return;
	CUtlVector<CDestructible *> cells;
	Cells( cells, group );
	FOR_EACH_VEC( cells, i )
	{
		CDestructible *cell = cells[i];
		if ( cell == ignore || !cell->Attached() || !cell->Enabled() )
			continue;
		Vector nearest;
		cell->CollisionProp()->CalcNearestPoint( position, &nearest );
		if ( ( nearest - position ).LengthSqr() >= radius * radius )
			continue; // Cheap OBB broad phase.
		if ( !cell->ClosestPoint( position, nearest ) )
			continue;
		float distance = ( nearest - position ).Length();
		if ( distance >= radius )
			continue;
		// Trace the actual convex collision, not just its bounding box. BSP occlusion is
		// tested separately: destructible cells transmit the impulse into their volume.
		CDestructionOcclusionFilter filter( true );
		trace_t tr;
		UTIL_TraceLine( position, nearest, MASK_SOLID_BRUSHONLY, &filter, &tr );
		if ( tr.fraction < 0.99f || tr.startsolid )
			continue;
		// Eject default fragments toward the exposed side, away from intact depth.
		// An explicit direction still allows inward blasts or authored impulses.
		Vector push = direction;
		if ( push.IsZero() )
			push = nearest - cell->WorldSpaceCenter();
		if ( push.IsZero() )
			push.Init( 0, 0, 1 );
		VectorNormalize( push );
		CTakeDamageInfo info( attacker, attacker, energy * ( 1 - distance / radius ), DMG_BLAST );
		info.SetDamagePosition( position );
		info.SetDamageForce( push * cell->Mass() * MIN( energy, MAX( 0.0f, destruction_speed.GetFloat() ) ) );
		if ( cell->Runtime() )
			cell->LocalizedDamage( info, MIN( radius, MAX( 8.0f, energy * .3f ) ), true );
		else
			cell->OnTakeDamage( info );
	}
}

class CDestructibleAnchor : public CPointEntity
{
  public:
	DECLARE_CLASS( CDestructibleAnchor, CPointEntity );
	DECLARE_DATADESC();
	CDestructibleAnchor() : radius( 24 ), enabled( true ), group( NULL_STRING ) {}
	void InputEnable( inputdata_t & )
	{
		enabled = true;
	}

	void InputDisable( inputdata_t & )
	{
		enabled = false;
	}
	float radius;
	bool enabled;
	string_t group;
};
LINK_ENTITY_TO_CLASS( info_destructible_anchor, CDestructibleAnchor );
BEGIN_DATADESC( CDestructibleAnchor )
DEFINE_KEYFIELD( radius, FIELD_FLOAT, "radius" ), DEFINE_KEYFIELD( group, FIELD_STRING, "structuralgroup" ),
    DEFINE_FIELD( enabled, FIELD_BOOLEAN ), DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
    END_DATADESC()

        struct RuntimeSupportNode
{
	CHandle<CDestructible> entity;
	int piece;
	DestructionGeometry::Solid solid;
	DestructionGeometry::ContactFaces contacts;
	Vector lo, hi;
	float mass;
};
struct RuntimeStructureWork
{
	uint64 signature = 0;
	bool initialized = false, ready = false, overBudget = false;
	size_t nextI = 0, nextJ = 1;
	std::vector<RuntimeSupportNode> nodes;
	std::vector<int> parent;
	std::vector<DestructionGeometry::SupportEdge> edges;
	DestructionGeometry::SupportResult support;
};
static bool RuntimeNear( const RuntimeSupportNode &node, const Vector &world, float radius )
{
	return radius >= 0 && DestructionGeometry::DistanceSquared(
	           node.solid, DestructionEngineGeometry::Convert( world ) ) <= Square( radius );
}

static bool RuntimeStructure( string_t group, bool &stable, RuntimeStructureWork &work, uint64 signature )
{
	stable = true;
	CUtlVector<CDestructible *> cells;
	Cells( cells, group );
	if ( !work.initialized || work.signature != signature )
	{
		work = RuntimeStructureWork();
		work.signature = signature;
		work.initialized = true;
		SetStructureBusy( group, true );
	}
	if ( work.overBudget ) return true;
	auto &nodes = work.nodes;
	auto &parent = work.parent;
	if ( parent.empty() && !work.ready )
	{
		const size_t nodeLimit = size_t( clamp( destruction_graph_limit.GetInt(), 1, 1024 ) );
		FOR_EACH_VEC( cells, i ) if ( cells[i]->Runtime() && cells[i]->Attached() )
		{
			auto pieces = cells[i]->Geometry();
			if ( nodes.size() + pieces.size() > nodeLimit )
			{
				nodes.clear();
				work.overBudget = work.ready = true;
				SetStructureBusy( group, false );
				Warning( "destruction runtime structural node budget exceeded\n" );
				return true;
			}
			double total = 0;
			for ( const auto &s : pieces )
				total += DestructionGeometry::Volume( s );
			for ( int j = 0; j < int( pieces.size() ); ++j )
			{
				RuntimeSupportNode node;
				node.entity = cells[i];
				node.piece = j;
				node.solid = pieces[j];
				node.lo.Init( FLT_MAX, FLT_MAX, FLT_MAX );
				node.hi.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
				for ( const auto &p : DestructionGeometry::Vertices( node.solid ) )
				{
					Vector v;
					VectorTransform( DestructionEngineGeometry::Convert( p ), cells[i]->EntityToWorldTransform(),
					                 v );
					VectorMin( node.lo, v, node.lo );
					VectorMax( node.hi, v, node.hi );
				}
				for ( auto &face : node.solid.faces )
					for ( auto &vertex : face.vertices )
					{
						Vector world;
						VectorTransform( DestructionEngineGeometry::Convert( vertex ),
						                 cells[i]->EntityToWorldTransform(), world );
						vertex = DestructionEngineGeometry::Convert( world );
					}
				node.mass =
				    float( cells[i]->Mass() * DestructionGeometry::Volume( node.solid ) / MAX( total, 1.0 ) );
				node.contacts = DestructionGeometry::PrepareContacts( node.solid );
				nodes.push_back( std::move( node ) );
			}
		}
		if ( nodes.empty() ) { SetStructureBusy( group, false ); return false; }
		parent.assign( nodes.size(), -2 );
		bool explicitAnchors = false;
		for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "info_destructible_anchor" ); e;
		      e = gEntList.FindEntityByClassname( e, "info_destructible_anchor" ) )
		{
			CDestructibleAnchor *a = static_cast<CDestructibleAnchor *>( e );
			if ( a->group != group )
				continue;
			explicitAnchors = true;
			if ( !a->enabled )
				continue;
			if ( destruction_debug.GetBool() )
				NDebugOverlay::Sphere( a->GetAbsOrigin(), a->radius, 0, 128, 255, true, .3f );
			for ( int i = 0; i < int( nodes.size() ); ++i )
				if ( parent[i] == -2 && RuntimeNear( nodes[i], a->GetAbsOrigin(), a->radius ) )
				{
					parent[i] = -1;
				}
		}
		if ( !explicitAnchors )
		{
			CDestructionOcclusionFilter filter;
			for ( int i = 0; i < int( nodes.size() ); ++i )
			{
				Vector p = ( nodes[i].lo + nodes[i].hi ) * .5f;
				p.z = nodes[i].lo.z + 4;
				trace_t tr;
				UTIL_TraceLine( p, p - Vector( 0, 0, 16 ), MASK_SOLID_BRUSHONLY, &filter, &tr );
				if ( tr.m_pEnt && FClassnameIs( tr.m_pEnt, "worldspawn" ) &&
				     RuntimeNear( nodes[i], tr.endpos, 2 ) )
				{
					parent[i] = -1;
				}
			}
		}
	} // Snapshot and anchors are immutable until this job finishes.
	if ( !work.ready )
	{
		CFastTimer slice; slice.Start();
		int checked = 0;
		while ( work.nextI < nodes.size() )
		{
			if ( work.nextJ >= nodes.size() ) { ++work.nextI; work.nextJ = work.nextI + 1; continue; }
			int i = int( work.nextI ), j = int( work.nextJ++ );
			const auto &a = nodes[i]; const auto &b = nodes[j];
			if ( a.lo.x <= b.hi.x + 1.5f && b.lo.x <= a.hi.x + 1.5f &&
			     a.lo.y <= b.hi.y + 1.5f && b.lo.y <= a.hi.y + 1.5f &&
			     a.lo.z <= b.hi.z + 1.5f && b.lo.z <= a.hi.z + 1.5f )
			{
				double area = DestructionGeometry::ContactArea( a.solid, a.contacts, b.solid, b.contacts );
				if ( area > 1 ) work.edges.push_back( { i, j, area } );
			}
			if ( ( ++checked & 15 ) == 0 )
			{
				slice.End();
				if ( slice.GetDuration().GetMillisecondsF() >= MAX( .25f, destruction_graph_ms.GetFloat() ) )
				{
					stable = false;
					return true;
				}
			}
		}
		std::vector<double> masses;
		std::vector<bool> anchors;
		for ( int i = 0; i < int( nodes.size() ); ++i )
		{
			masses.push_back( nodes[i].mass );
			anchors.push_back( parent[i] == -1 );
		}
		work.support = DestructionGeometry::SolveSupport( masses, anchors, work.edges );
		for ( int i = 0; i < int( nodes.size() ); ++i )
			parent[i] = work.support.distance[i] < 0 ? -2 : work.support.distance[i];
		work.ready = true;
		SetStructureBusy( group, false );
	}
	const auto &load = work.support.load;
	std::vector<bool> unsupported( nodes.size(), false );
	for ( size_t i = 0; i < nodes.size(); ++i )
	{
		CDestructible *entity = nodes[i].entity.Get();
		if ( !entity ) continue;
		const float capacity = entity->PieceCapacity( nodes[i].mass, nodes[i].solid );
		unsupported[i] = parent[i] == -2 || ( capacity > 0 && load[i] > capacity );
	}
	// Warn once per entity, and allow support to be restored during the grace time.
	// A wholly isolated brush fractures in one operation instead of spending every cut
	// record on its CSG convexes (which could otherwise strand pieces at the cap).
	FOR_EACH_VEC( cells, c )
	{
		if ( !cells[c]->Runtime() || !cells[c]->Attached() )
			continue;
		int total = 0, failing = 0;
		Vector warning = cells[c]->WorldSpaceCenter();
		for ( int i = 0; i < int( nodes.size() ); ++i )
			if ( nodes[i].entity.Get() == cells[c] )
			{
				++total;
				if ( unsupported[i] )
				{
					++failing;
					warning = ( nodes[i].lo + nodes[i].hi ) * .5f;
				}
			}
		if ( failing )
			stable = false;
		bool ready = cells[c]->StructuralWarning( failing > 0, warning );
		if ( ready && failing == total && total > 0 )
			cells[c]->QueueDetach( true, vec3_origin );
	}
	// Process highest piece indices first so deletion does not invalidate indices.
	for ( int i = int( nodes.size() ) - 1; i >= 0; --i )
		if ( unsupported[i] && nodes[i].entity.Get() )
		{
			stable = false;
			if ( nodes[i].entity->StructuralWarning( true, ( nodes[i].lo + nodes[i].hi ) * .5f ) )
				nodes[i].entity->DetachRuntimePiece( nodes[i].piece );
		}
	return true;
}

static void UpdateDestructionNav( const CUtlVector<CDestructible *> &cells, int &cursor )
{
	if ( !cells.Count() || !TheNavAreas.Count() )
		return;
	Vector lo( FLT_MAX, FLT_MAX, FLT_MAX ), hi( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	FOR_EACH_VEC( cells, i )
	{
		Vector a, b;
		cells[i]->CollisionProp()->WorldSpaceAABB( &a, &b );
		VectorMin( lo, a, lo );
		VectorMax( hi, b, hi );
	}
	for ( int n = 0; n < clamp( destruction_nav_checks.GetInt(), 0, 256 ) && n < TheNavAreas.Count(); ++n )
	{
		cursor %= TheNavAreas.Count();
		CNavArea *area = TheNavAreas[cursor++];
		Vector p = area->GetCenter();
		if ( p.x < lo.x - 32 || p.x > hi.x + 32 || p.y < lo.y - 32 || p.y > hi.y + 32 || p.z < lo.z - 32 ||
		     p.z > hi.z + 72 )
			continue;
		area->UpdateBlocked( true );
		area->CheckFloor( NULL );
		area->UpdateAvoidanceObstacles();
	}
}
class CLogicDestruction : public CPointEntity
{
  public:
	DECLARE_CLASS( CLogicDestruction, CPointEntity );
	DECLARE_DATADESC();
	CLogicDestruction() : group( NULL_STRING ), enabled( true ), navCursor( 0 ) {}
	~CLogicDestruction() { SetStructureBusy( group, false ); }
	RuntimeStructureWork runtimeWork;
	void Spawn()
	{
		SetThink( &CLogicDestruction::Evaluate );
		SetNextThink( gpGlobals->curtime + 1 );
	}

	void InputEnable( inputdata_t & )
	{
		enabled = true;
	}

	void InputDisable( inputdata_t & )
	{
		enabled = false;
		runtimeWork = RuntimeStructureWork();
		SetStructureBusy( group, false );
	}

	void InputCollapse( inputdata_t & )
	{
		CUtlVector<CDestructible *> c;
		Cells( c, group );
		FOR_EACH_VEC( c, i ) c[i]->QueueDetach( true, vec3_origin );
	}

	void Evaluate();
	uint64 cachedSignature = 0;
	bool structureStable = false;
	int signatureTick = -1;
	string_t group;
	bool enabled;
	int navCursor;
};
LINK_ENTITY_TO_CLASS( logic_destruction, CLogicDestruction );
static void EnsureRuntimeController( string_t group )
{
	for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "logic_destruction" ); e;
	      e = gEntList.FindEntityByClassname( e, "logic_destruction" ) )
		if ( static_cast<CLogicDestruction *>( e )->group == group )
			return;
	CBaseEntity *controller = CreateEntityByName( "logic_destruction" );
	if ( !controller )
		return;
	controller->KeyValue( "structuralgroup", STRING( group ) );
	DispatchSpawn( controller );
}
BEGIN_DATADESC( CLogicDestruction )
DEFINE_KEYFIELD( group, FIELD_STRING, "structuralgroup" ), DEFINE_FIELD( enabled, FIELD_BOOLEAN ),
    DEFINE_FIELD( navCursor, FIELD_INTEGER ), DEFINE_THINKFUNC( Evaluate ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Collapse", InputCollapse ),
    END_DATADESC() void CLogicDestruction::Evaluate()
{
	SetNextThink( gpGlobals->curtime + 0.25f );
	if ( !enabled || group == NULL_STRING )
		return;
	CFastTimer timer;
	timer.Start();
	CUtlVector<CDestructible *> cells;
	Cells( cells, group );
	uint64 signature = 1469598103934665603ULL;
	auto hash = [&]( const void *data, size_t size ) {
		const unsigned char *bytes = static_cast<const unsigned char *>( data );
		for ( size_t i = 0; i < size; ++i )
		{
			signature ^= bytes[i];
			signature *= 1099511628211ULL;
		}
	};
	FOR_EACH_VEC( cells, i )
	{
		// Moving debris never changes the support graph of the attached building.
		if ( !cells[i]->Attached() )
			continue;
		int id = cells[i]->entindex(), revision = cells[i]->Revision();
		bool attached = cells[i]->Attached();
		float capacity = cells[i]->Capacity();
		Vector position = cells[i]->GetAbsOrigin();
		QAngle angles = cells[i]->GetAbsAngles();
		hash( &id, sizeof( id ) );
		hash( &revision, sizeof( revision ) );
		hash( &attached, sizeof( attached ) );
		hash( &capacity, sizeof( capacity ) );
		hash( &position, sizeof( position ) );
		hash( &angles, sizeof( angles ) );
	}
	for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "info_destructible_anchor" ); e;
	      e = gEntList.FindEntityByClassname( e, "info_destructible_anchor" ) )
	{
		auto *anchor = static_cast<CDestructibleAnchor *>( e );
		if ( anchor->group != group )
			continue;
		Vector position = anchor->GetAbsOrigin();
		hash( &position, sizeof( position ) );
		hash( &anchor->radius, sizeof( anchor->radius ) );
		hash( &anchor->enabled, sizeof( anchor->enabled ) );
	}
	if ( structureStable && cachedSignature == signature && gpGlobals->tickcount >= signatureTick &&
	     !destruction_debug.GetBool() )
	{
		UpdateDestructionNav( cells, navCursor );
		s_graphMS = 0;
		return;
	}
	cachedSignature = signature;
	signatureTick = gpGlobals->tickcount;
	++s_graphEvaluations;
	if ( RuntimeStructure( group, structureStable, runtimeWork, signature ) )
	{
		if ( !runtimeWork.ready ) SetNextThink( gpGlobals->curtime + gpGlobals->interval_per_tick );
		UpdateDestructionNav( cells, navCursor );
		timer.End();
		s_graphMS = timer.GetDuration().GetMillisecondsF();
		return;
	}
	structureStable = false; // Legacy authored cells retain their original evaluation path.
	if ( cells.Count() > clamp( destruction_graph_limit.GetInt(), 1, 2048 ) )
	{
		Warning( "destruction: group exceeds graph budget; evaluation skipped\n" );
		return;
	}
	CUtlVector<int> parent, queue;
	CUtlVector<float> load;
	parent.SetCount( cells.Count() );
	load.SetCount( cells.Count() );
	FOR_EACH_VEC( cells, i )
	{
		parent[i] = -2;
		load[i] = cells[i]->Attached() ? cells[i]->Mass() : 0;
	}
	for ( CBaseEntity *e = gEntList.FindEntityByClassname( NULL, "info_destructible_anchor" ); e;
	      e = gEntList.FindEntityByClassname( e, "info_destructible_anchor" ) )
	{
		CDestructibleAnchor *a = static_cast<CDestructibleAnchor *>( e );
		if ( !a->enabled || a->group != group )
			continue;
		if ( destruction_debug.GetBool() )
			NDebugOverlay::Sphere( a->GetAbsOrigin(), a->radius, 0, 128, 255, true, 0.3f );
		FOR_EACH_VEC( cells, i ) if ( cells[i]->Attached() && parent[i] == -2 )
		{
			Vector p;
			if ( cells[i]->ClosestPoint( a->GetAbsOrigin(), p ) &&
			     ( p - a->GetAbsOrigin() ).Length() <= a->radius )
			{
				parent[i] = -1;
				queue.AddToTail( i );
			}
		}
	}
	// Connection IDs generated by geometric face intersection. No proximity-only links.
	for ( int head = 0; head < queue.Count(); ++head )
	{
		int i = queue[head];
		char links[4096];
		V_strncpy( links, STRING( cells[i]->Connections() ), sizeof( links ) );
		if ( cells[i]->Runtime() )
		{
			Vector a, b;
			cells[i]->CollisionProp()->WorldSpaceAABB( &a, &b );
			FOR_EACH_VEC( cells, j )
			if ( j != i && cells[j]->Runtime() && cells[j]->Attached() && parent[j] == -2 )
			{
				Vector c, d;
				cells[j]->CollisionProp()->WorldSpaceAABB( &c, &d );
				Vector lo, hi;
				VectorMax( a, c, lo );
				VectorMin( b, d, hi );
				Vector overlap = hi - lo;
				int wide = 0;
				bool near = true;
				for ( int k = 0; k < 3; ++k )
				{
					if ( overlap[k] > 1 )
						++wide;
					if ( overlap[k] < -2 )
						near = false;
				}
				if ( !near || wide < 2 )
					continue;
				Vector contact = ( lo + hi ) * .5f, p, q;
				if ( cells[i]->ClosestPoint( contact, p ) && cells[j]->ClosestPoint( contact, q ) &&
				     ( p - contact ).Length() < 2 && ( q - contact ).Length() < 2 )
				{
					parent[j] = i;
					queue.AddToTail( j );
					if ( destruction_debug.GetBool() )
						NDebugOverlay::Line( cells[i]->WorldSpaceCenter(), cells[j]->WorldSpaceCenter(), 0,
						                     255, 255, true, .3f );
				}
			}
			continue;
		}
		char *context = NULL;
		for ( char *token = strtok_s( links, ",", &context ); token; token = strtok_s( NULL, ",", &context ) )
		{
			int id = atoi( token );
			FOR_EACH_VEC( cells, j ) if ( cells[j]->CellID() == id && cells[j]->Attached() )
			{
				if ( destruction_debug.GetBool() )
					NDebugOverlay::Line( cells[i]->WorldSpaceCenter(), cells[j]->WorldSpaceCenter(), 0, 255,
					                     255, true, 0.3f );
				if ( parent[j] == -2 )
				{
					parent[j] = i;
					queue.AddToTail( j );
				}
				break;
			}
		}
	}
	// Stable approximation: tributary mass on a BFS support tree, not stress analysis.
	for ( int k = queue.Count() - 1; k >= 0; --k )
	{
		int i = queue[k];
		if ( parent[i] >= 0 )
			load[parent[i]] += load[i];
	}
	FOR_EACH_VEC( cells, i )
	if ( cells[i]->Attached() &&
	     ( parent[i] == -2 || ( cells[i]->Capacity() > 0 && load[i] > cells[i]->Capacity() ) ) )
		cells[i]->QueueDetach( true, vec3_origin );
	// Recheck only authored nav areas near this structure. Existing UpdateBlocked
	// respects func_nav_blocker; CheckFloor marks routes over missing floors.
	if ( cells.Count() && TheNavAreas.Count() )
	{
		Vector lo( FLT_MAX, FLT_MAX, FLT_MAX ), hi( -FLT_MAX, -FLT_MAX, -FLT_MAX );
		FOR_EACH_VEC( cells, i )
		{
			Vector a, b;
			cells[i]->CollisionProp()->WorldSpaceAABB( &a, &b );
			VectorMin( lo, a, lo );
			VectorMax( hi, b, hi );
		}
		for ( int n = 0; n < clamp( destruction_nav_checks.GetInt(), 0, 256 ) && n < TheNavAreas.Count();
		      ++n )
		{
			navCursor %= TheNavAreas.Count();
			CNavArea *area = TheNavAreas[navCursor++];
			Vector p = area->GetCenter();
			if ( p.x < lo.x - 32 || p.x > hi.x + 32 || p.y < lo.y - 32 || p.y > hi.y + 32 ||
			     p.z < lo.z - 32 || p.z > hi.z + 72 )
				continue;
			area->UpdateBlocked( true );
			area->CheckFloor( NULL );
			area->UpdateAvoidanceObstacles();
		}
	}
	timer.End();
	s_graphMS = timer.GetDuration().GetMillisecondsF();
}

class CDestructionImpulse : public CPointEntity
{
  public:
	DECLARE_CLASS( CDestructionImpulse, CPointEntity );
	DECLARE_DATADESC();
	CDestructionImpulse() : radius( 96 ), energy( 200 ), group( NULL_STRING )
	{
		direction.Init();
	}

	void InputExplode( inputdata_t &in )
	{
		DestructionImpulse( GetAbsOrigin(), radius, energy, direction, in.pActivator, group );
	}
	float radius, energy;
	Vector direction;
	string_t group;
};
LINK_ENTITY_TO_CLASS( env_destruction_impulse, CDestructionImpulse );
BEGIN_DATADESC( CDestructionImpulse )
DEFINE_KEYFIELD( radius, FIELD_FLOAT, "radius" ), DEFINE_KEYFIELD( energy, FIELD_FLOAT, "energy" ),
    DEFINE_KEYFIELD( direction, FIELD_VECTOR, "direction" ),
    DEFINE_KEYFIELD( group, FIELD_STRING, "structuralgroup" ),
    DEFINE_INPUTFUNC( FIELD_VOID, "Explode", InputExplode ),
    END_DATADESC()
        CON_COMMAND_F( destruction_hit, "destruction_hit x y z radius energy [dx dy dz]", FCVAR_CHEAT )
{
	if ( args.ArgC() != 6 && args.ArgC() != 9 )
	{
		Warning( "usage: destruction_hit x y z radius energy [dx dy dz]\n" );
		return;
	}

	Vector p( atof( args[1] ), atof( args[2] ), atof( args[3] ) ), d( 0, 0, 0 );
	if ( args.ArgC() == 9 )
		d.Init( atof( args[6] ), atof( args[7] ), atof( args[8] ) );
	DestructionImpulse( p, clamp( float( atof( args[4] ) ), 0.0f, 2048.0f ),
	                    clamp( float( atof( args[5] ) ), 0.0f, 100000.0f ), d, NULL );
}
CON_COMMAND_F( destruction_stats, "Report destruction budgets and structural evaluation time.", FCVAR_CHEAT )
{
	CUtlVector<CDestructible *> c;
	Cells( c );
	int attached = 0;
	FOR_EACH_VEC( c, i ) if ( c[i]->Attached() )++ attached;
	int runtime = 0, cuts = 0, fragments = 0, frozen = 0, pending = 0;
	FOR_EACH_VEC( c, i ) if ( c[i]->Runtime() )
	{
		++runtime;
		cuts += c[i]->CutCount();
		if ( c[i]->m_pendingFragmentCut >= 0 ) pending += c[i]->m_pendingFragmentTotal - c[i]->m_pendingFragmentNext;
		if ( !c[i]->Attached() && c[i]->VPhysicsGetObject() )
		{
			++fragments;
			if ( !c[i]->VPhysicsGetObject()->IsMotionEnabled() ) ++frozen;
		}
	}
	Msg(
	    "destruction entities=%d attached=%d awake=%d jobs/tick=%d runtime=%d cuts=%d graph_ms=%.3f rebuild_ms=%.3f rebuilds=%d bodies=%d frozen=%d pending=%d graph_evaluations=%d\n",
	    c.Count(), attached, AwakeCount(), s_jobs, runtime, cuts, s_graphMS, s_rebuildMS, s_rebuildCount,
	    fragments, frozen, pending, s_graphEvaluations );
}
class CDestructionBreachTrace : public CTraceFilterSimple
{
  public:
	explicit CDestructionBreachTrace( CBasePlayer *player ) : CTraceFilterSimple( player, COLLISION_GROUP_NONE ) {}
	bool ShouldHitEntity( IHandleEntity *handle, int mask ) OVERRIDE
	{
		CBaseEntity *entity = EntityFromEntityHandle( handle );
		if ( entity && FClassnameIs( entity, "func_destructible" ) &&
		     static_cast<CDestructible *>( entity )->IsRubble() )
			return false;
		return CTraceFilterSimple::ShouldHitEntity( handle, mask );
	}
};

CON_COMMAND_F( destruction_breach, "Fracture the surface under the crosshair: destruction_breach [radius energy].", FCVAR_CHEAT )
{
	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
		return;
	static EHANDLE owners[MAX_PLAYERS + 1];
	static EHANDLE targets[MAX_PLAYERS + 1];
	static Vector previousHit[MAX_PLAYERS + 1];
	static float nextTrace[MAX_PLAYERS + 1] = {};
	static float nextBreach[MAX_PLAYERS + 1] = {};
	static int ticks[MAX_PLAYERS + 1] = {};
	int slot = clamp( player->entindex(), 1, MAX_PLAYERS );
	if ( owners[slot].Get() != player || gpGlobals->tickcount < ticks[slot] )
	{
		nextTrace[slot] = nextBreach[slot] = 0;
		targets[slot] = NULL;
	}
	if ( gpGlobals->curtime < nextTrace[slot] ) return;
	owners[slot] = player;
	ticks[slot] = gpGlobals->tickcount;
	nextTrace[slot] = gpGlobals->curtime + .05f;
	Vector forward;
	player->EyeVectors( &forward );
	trace_t hit;
	CDestructionBreachTrace filter( player );
	const float range = clamp( destruction_breach_range.GetFloat(), 128.0f, 8192.0f );
	UTIL_TraceLine( player->EyePosition(), player->EyePosition() + forward * range,
	                MASK_SHOT, &filter, &hit );
	if ( !hit.DidHit() || hit.startsolid || !hit.m_pEnt || !FClassnameIs( hit.m_pEnt, "func_destructible" ) )
		return;
	CDestructible *cell = static_cast<CDestructible *>( hit.m_pEnt );
	if ( !cell->Attached() || !cell->AllowsBlast() ) return;
	float radius = args.ArgC() > 1 ? clamp( float( atof( args[1] ) ), 8.0f, 256.0f ) : 96.0f;
	float energy = args.ArgC() > 2 ? clamp( float( atof( args[2] ) ), 1.0f, 2000.0f ) : 400.0f;
	if ( !std::isfinite( radius ) || !std::isfinite( energy ) ) return;
	if ( targets[slot].Get() == cell && ( previousHit[slot] - hit.endpos ).LengthSqr() <= Square( radius * .4f ) &&
	     gpGlobals->curtime < nextBreach[slot] ) return;
	targets[slot] = cell;
	previousHit[slot] = hit.endpos;
	nextBreach[slot] = gpGlobals->curtime + clamp( destruction_breach_interval.GetFloat(), .05f, 1.0f );
	CTakeDamageInfo info( player, player, energy, DMG_BLAST );
	info.SetDamagePosition( hit.endpos );
	info.SetDamageForce( hit.plane.normal * cell->Mass() * MIN( energy, destruction_speed.GetFloat() ) );
	if ( cell->Runtime() )
		cell->LocalizedDamage( info, radius, true );
	else
		cell->TakeDamage( info );
}
CON_COMMAND_F(
    destruction_nav_open,
    "destruction_nav_open 1/0: temporarily open navpass walls for nav_generate; use on a fresh map.",
    FCVAR_CHEAT )
{
	if ( args.ArgC() != 2 )
		return;
	CUtlVector<CDestructible *> cells;
	Cells( cells );
	FOR_EACH_VEC( cells, i ) cells[i]->NavAuthoring( atoi( args[1] ) != 0 );
}
CON_COMMAND_F( destruction_probe,
               "destruction_probe x1 y1 z1 x2 y2 z2: server shot trace and 32x32x72 player hull trace.",
               FCVAR_CHEAT )
{
	if ( args.ArgC() != 7 )
	{
		Warning( "usage: destruction_probe x1 y1 z1 x2 y2 z2\n" );
		return;
	}

	Vector a( atof( args[1] ), atof( args[2] ), atof( args[3] ) ),
	    b( atof( args[4] ), atof( args[5] ), atof( args[6] ) );
	trace_t shot, hull;
	UTIL_TraceLine( a, b, MASK_SHOT, NULL, COLLISION_GROUP_NONE, &shot );
	UTIL_TraceHull( a, b, Vector( -16, -16, -36 ), Vector( 16, 16, 36 ), MASK_PLAYERSOLID, NULL,
	                COLLISION_GROUP_PLAYER_MOVEMENT, &hull );
	Msg(
	    "destruction_probe shot_fraction=%.3f hull_fraction=%.3f shot_startsolid=%d hull_startsolid=%d shot_hit=%s hull_hit=%s\n",
	    shot.fraction, hull.fraction, shot.startsolid, hull.startsolid,
	    shot.m_pEnt ? shot.m_pEnt->GetClassname() : "none",
	    hull.m_pEnt ? hull.m_pEnt->GetClassname() : "none" );
}
