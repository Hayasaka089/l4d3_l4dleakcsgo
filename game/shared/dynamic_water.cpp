#include "cbase.h"
#include "dynamic_water.h"
#include "env_wind_shared.h"
#include "physics.h"
#include "movevars_shared.h"
#include "physics_shared.h"
#ifndef CLIENT_DLL
#include "enginecallback.h"
#include "ispatialpartition.h"
#include "te_effect_dispatch.h"
#include "effect_dispatch_data.h"
#endif
#ifdef CLIENT_DLL
#include "cliententitylist.h"
#include "c_baseanimating.h"
#include "igamesystem.h"
#endif
#include "tier0/memdbgon.h"

#ifdef CLIENT_DLL
#define CT3WaterControl C_T3WaterControl
#endif
//-----------------------------------------------------------------------------
// Networked water controller. Legacy CT3WaterControl/CT3WaterBody class and
// DT_T3Water* table names are retained for multiplayer and saved data.
//-----------------------------------------------------------------------------
class CT3WaterControl : public CBaseEntity
{
public:
	DECLARE_CLASS( CT3WaterControl, CBaseEntity );
	DECLARE_NETWORKCLASS();
	CNetworkVar( bool, m_Disabled );

	// Wave shape and propagation
	CNetworkVar( float, m_WaveAmplitude );
	CNetworkVar( float, m_WaveLength );
	CNetworkVar( float, m_WaveSteepness );
	CNetworkVar( float, m_WaveSpeedScale );
	CNetworkVar( float, m_WaveDirection );
	CNetworkVar( float, m_DirectionalSpread );
	CNetworkVar( float, m_SimulationSeed );
	CNetworkVar( float, m_StormIntensity );

	// Tide and water level
	CNetworkVar( float, m_WaterLevelOffset );
	CNetworkVar( float, m_TideAmplitude );
	CNetworkVar( float, m_TidePeriod );

	// Current and physical properties
	CNetworkVar( float, m_CurrentSpeed );
	CNetworkVar( float, m_CurrentDirection );
	CNetworkVar( float, m_CurrentScale );
	CNetworkVar( float, m_Density );
	CNetworkVar( float, m_Viscosity );
	CNetworkVar( float, m_WaterDrag );
	CNetworkVar( float, m_AngularDrag );
	CNetworkVar( float, m_BuoyancyScale );

	// Environmental interaction
	CNetworkVar( float, m_PerturbationStrength );
	CNetworkVar( float, m_PerturbationRadius );
	CNetworkVar( float, m_PerturbationLifetime );
	CNetworkVar( bool, m_EnvironmentInteraction );
	CNetworkVar( float, m_PlayerSinkSpeed );
	CNetworkVar( float, m_TransitionTime );
	CNetworkVar( float, m_WaveScale );
	CNetworkVar( float, m_WindInfluence );

	// Smooth parameter transitions
	CNetworkVar( float, m_FromLevel );
	CNetworkVar( float, m_LevelStart );
	CNetworkVar( float, m_FromAmp );
	CNetworkVar( float, m_AmpStart );

	// Replicated disturbance slots
	CNetworkVector( m_Hit0 );
	CNetworkVar( float, m_When0 );
	CNetworkVar( float, m_Power0 );
	CNetworkVector( m_Hit1 );
	CNetworkVar( float, m_When1 );
	CNetworkVar( float, m_Power1 );
	CNetworkVector( m_Hit2 );
	CNetworkVar( float, m_When2 );
	CNetworkVar( float, m_Power2 );
	CNetworkVector( m_Hit3 );
	CNetworkVar( float, m_When3 );
	CNetworkVar( float, m_Power3 );
	float Level( float t ) const;
	float Amp( float t ) const;
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
	int UpdateTransmitState() OVERRIDE;
	void Spawn() OVERRIDE;
	void Enable( inputdata_t & );
	void Disable( inputdata_t & );

	CT3WaterControl();
	void Defaults();
	int slot;
	void Hit( const Vector &, float );
	void Reached();
	COutputEvent OnWaterLevelChanged;
	COutputEvent OnWaterLevelReached;
	COutputEvent OnStormStarted;
	COutputEvent OnStormEnded;
	COutputEvent OnPlayerEnterWater;
	COutputEvent OnPlayerExitWater;
	COutputEvent OnPlayerSubmerged;
	COutputEvent OnPlayerResurface;
	COutputEvent OnPhysicsObjectEnterWater;
	void SetWaveAmplitude( inputdata_t & );
	void SetWaveLength( inputdata_t &d );
	void SetWaveSteepness( inputdata_t &d );
	void SetWaveSpeedScale( inputdata_t &d );
	void SetWaveDirection( inputdata_t &d );
	void SetDirectionalSpread( inputdata_t &d );
	void SetSimulationSeed( inputdata_t &d );
	void SetStormIntensity( inputdata_t & );
	void SetWaterLevelOffset( inputdata_t & );
	void SetTideAmplitude( inputdata_t &d );
	void SetTidePeriod( inputdata_t &d );
	void SetCurrentSpeed( inputdata_t &d );
	void SetCurrentDirection( inputdata_t &d );
	void SetCurrentScale( inputdata_t &d );
	void SetDensity( inputdata_t &d );
	void SetViscosity( inputdata_t &d );
	void SetWaterDrag( inputdata_t &d );
	void SetAngularDrag( inputdata_t &d );
	void SetBuoyancyScale( inputdata_t &d );
	void SetPerturbationStrength( inputdata_t &d );
	void SetPerturbationRadius( inputdata_t &d );
	void SetPerturbationLifetime( inputdata_t &d );
	void SetEnvironmentInteraction( inputdata_t &d );
	void SetPlayerSinkSpeed( inputdata_t &d );
	void SetTransitionTime( inputdata_t &d );
	void SetWaveScale( inputdata_t &d );
	void SetWindInfluence( inputdata_t &d );
	void InputPreset( inputdata_t & );
	void InputCurrent( inputdata_t & );
	void InputWaterLevel( inputdata_t & );
	void InputWindDirection( inputdata_t & );
	void InputReset( inputdata_t & );
	void InputDisturb( inputdata_t & );
	void InputAddImpulse( inputdata_t & );

#endif
};
//-----------------------------------------------------------------------------
// Controller replication and Hammer data description
//-----------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( T3WaterControl, DT_T3WaterControl );
BEGIN_NETWORK_TABLE( CT3WaterControl, DT_T3WaterControl )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_Disabled ) ),
	RecvPropFloat( RECVINFO( m_WaveAmplitude ) ),
	RecvPropFloat( RECVINFO( m_WaveLength ) ),
	RecvPropFloat( RECVINFO( m_WaveSteepness ) ),
	RecvPropFloat( RECVINFO( m_WaveSpeedScale ) ),
	RecvPropFloat( RECVINFO( m_WaveDirection ) ),
	RecvPropFloat( RECVINFO( m_DirectionalSpread ) ),
	RecvPropFloat( RECVINFO( m_SimulationSeed ) ),
	RecvPropFloat( RECVINFO( m_StormIntensity ) ),
	RecvPropFloat( RECVINFO( m_WaterLevelOffset ) ),
	RecvPropFloat( RECVINFO( m_TideAmplitude ) ),
	RecvPropFloat( RECVINFO( m_TidePeriod ) ),
	RecvPropFloat( RECVINFO( m_CurrentSpeed ) ),
	RecvPropFloat( RECVINFO( m_CurrentDirection ) ),
	RecvPropFloat( RECVINFO( m_CurrentScale ) ),
	RecvPropFloat( RECVINFO( m_Density ) ),
	RecvPropFloat( RECVINFO( m_Viscosity ) ),
	RecvPropFloat( RECVINFO( m_WaterDrag ) ),
	RecvPropFloat( RECVINFO( m_AngularDrag ) ),
	RecvPropFloat( RECVINFO( m_BuoyancyScale ) ),
	RecvPropFloat( RECVINFO( m_PerturbationStrength ) ),
	RecvPropFloat( RECVINFO( m_PerturbationRadius ) ),
	RecvPropFloat( RECVINFO( m_PerturbationLifetime ) ),
	RecvPropBool( RECVINFO( m_EnvironmentInteraction ) ),
	RecvPropFloat( RECVINFO( m_PlayerSinkSpeed ) ),
	RecvPropFloat( RECVINFO( m_TransitionTime ) ),
	RecvPropFloat( RECVINFO( m_WaveScale ) ),
	RecvPropFloat( RECVINFO( m_WindInfluence ) ),
	RecvPropFloat( RECVINFO( m_FromLevel ) ),
	RecvPropFloat( RECVINFO( m_LevelStart ) ),
	RecvPropFloat( RECVINFO( m_FromAmp ) ),
	RecvPropFloat( RECVINFO( m_AmpStart ) ),
	RecvPropVector( RECVINFO( m_Hit0 ) ),
	RecvPropFloat( RECVINFO( m_When0 ) ),
	RecvPropFloat( RECVINFO( m_Power0 ) ),
	RecvPropVector( RECVINFO( m_Hit1 ) ),
	RecvPropFloat( RECVINFO( m_When1 ) ),
	RecvPropFloat( RECVINFO( m_Power1 ) ),
	RecvPropVector( RECVINFO( m_Hit2 ) ),
	RecvPropFloat( RECVINFO( m_When2 ) ),
	RecvPropFloat( RECVINFO( m_Power2 ) ),
	RecvPropVector( RECVINFO( m_Hit3 ) ),
	RecvPropFloat( RECVINFO( m_When3 ) ),
	RecvPropFloat( RECVINFO( m_Power3 ) ),
#else
	SendPropBool( SENDINFO( m_Disabled ) ),
	SendPropFloat( SENDINFO( m_WaveAmplitude ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaveLength ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaveSteepness ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaveSpeedScale ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaveDirection ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_DirectionalSpread ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_SimulationSeed ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_StormIntensity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaterLevelOffset ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_TideAmplitude ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_TidePeriod ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_CurrentSpeed ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_CurrentDirection ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_CurrentScale ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Density ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Viscosity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaterDrag ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_AngularDrag ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_BuoyancyScale ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_PerturbationStrength ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_PerturbationRadius ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_PerturbationLifetime ), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO( m_EnvironmentInteraction ) ),
	SendPropFloat( SENDINFO( m_PlayerSinkSpeed ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_TransitionTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WaveScale ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_WindInfluence ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_FromLevel ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_LevelStart ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_FromAmp ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_AmpStart ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_Hit0 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_When0 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Power0 ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_Hit1 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_When1 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Power1 ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_Hit2 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_When2 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Power2 ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_Hit3 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_When3 ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_Power3 ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()
#ifndef CLIENT_DLL
LINK_ENTITY_TO_CLASS( env_water_controller, CT3WaterControl );
BEGIN_DATADESC( CT3WaterControl )
	DEFINE_KEYFIELD( m_Disabled, FIELD_BOOLEAN, "StartDisabled" ),
	DEFINE_KEYFIELD( m_WaveAmplitude, FIELD_FLOAT, "WaveAmplitude" ),
	DEFINE_KEYFIELD( m_WaveLength, FIELD_FLOAT, "WaveLength" ),
	DEFINE_KEYFIELD( m_WaveSteepness, FIELD_FLOAT, "WaveSteepness" ),
	DEFINE_KEYFIELD( m_WaveSpeedScale, FIELD_FLOAT, "WaveSpeedScale" ),
	DEFINE_KEYFIELD( m_WaveDirection, FIELD_FLOAT, "WaveDirection" ),
	DEFINE_KEYFIELD( m_DirectionalSpread, FIELD_FLOAT, "DirectionalSpread" ),
	DEFINE_KEYFIELD( m_SimulationSeed, FIELD_FLOAT, "SimulationSeed" ),
	DEFINE_KEYFIELD( m_StormIntensity, FIELD_FLOAT, "StormIntensity" ),
	DEFINE_KEYFIELD( m_WaterLevelOffset, FIELD_FLOAT, "WaterLevelOffset" ),
	DEFINE_KEYFIELD( m_TideAmplitude, FIELD_FLOAT, "TideAmplitude" ),
	DEFINE_KEYFIELD( m_TidePeriod, FIELD_FLOAT, "TidePeriod" ),
	DEFINE_KEYFIELD( m_CurrentSpeed, FIELD_FLOAT, "CurrentSpeed" ),
	DEFINE_KEYFIELD( m_CurrentDirection, FIELD_FLOAT, "CurrentDirection" ),
	DEFINE_KEYFIELD( m_CurrentScale, FIELD_FLOAT, "CurrentScale" ),
	DEFINE_KEYFIELD( m_Density, FIELD_FLOAT, "Density" ),
	DEFINE_KEYFIELD( m_Viscosity, FIELD_FLOAT, "Viscosity" ),
	DEFINE_KEYFIELD( m_WaterDrag, FIELD_FLOAT, "WaterDrag" ),
	DEFINE_KEYFIELD( m_AngularDrag, FIELD_FLOAT, "AngularDrag" ),
	DEFINE_KEYFIELD( m_BuoyancyScale, FIELD_FLOAT, "BuoyancyScale" ),
	DEFINE_KEYFIELD( m_PerturbationStrength, FIELD_FLOAT, "PerturbationStrength" ),
	DEFINE_KEYFIELD( m_PerturbationRadius, FIELD_FLOAT, "PerturbationRadius" ),
	DEFINE_KEYFIELD( m_PerturbationLifetime, FIELD_FLOAT, "PerturbationLifetime" ),
	DEFINE_KEYFIELD( m_EnvironmentInteraction, FIELD_BOOLEAN, "EnvironmentInteraction" ),
	DEFINE_KEYFIELD( m_PlayerSinkSpeed, FIELD_FLOAT, "PlayerSinkSpeed" ),
	DEFINE_KEYFIELD( m_TransitionTime, FIELD_FLOAT, "TransitionTime" ),
	DEFINE_KEYFIELD( m_WaveScale, FIELD_FLOAT, "WaveScale" ),
	DEFINE_KEYFIELD( m_WindInfluence, FIELD_FLOAT, "WindInfluence" ),
	DEFINE_FIELD( m_FromLevel, FIELD_FLOAT ),
	DEFINE_FIELD( m_LevelStart, FIELD_TIME ),
	DEFINE_FIELD( m_FromAmp, FIELD_FLOAT ),
	DEFINE_FIELD( m_AmpStart, FIELD_TIME ),
	DEFINE_FIELD( m_Hit0, FIELD_VECTOR ),
	DEFINE_FIELD( m_When0, FIELD_TIME ),
	DEFINE_FIELD( m_Power0, FIELD_FLOAT ),
	DEFINE_FIELD( m_Hit1, FIELD_VECTOR ),
	DEFINE_FIELD( m_When1, FIELD_TIME ),
	DEFINE_FIELD( m_Power1, FIELD_FLOAT ),
	DEFINE_FIELD( m_Hit2, FIELD_VECTOR ),
	DEFINE_FIELD( m_When2, FIELD_TIME ),
	DEFINE_FIELD( m_Power2, FIELD_FLOAT ),
	DEFINE_FIELD( m_Hit3, FIELD_VECTOR ),
	DEFINE_FIELD( m_When3, FIELD_TIME ),
	DEFINE_FIELD( m_Power3, FIELD_FLOAT ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", Enable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", Disable ),
	DEFINE_FIELD( slot, FIELD_INTEGER ),
	DEFINE_THINKFUNC( Reached ),
	DEFINE_OUTPUT( OnWaterLevelChanged, "OnWaterLevelChanged" ),
	DEFINE_OUTPUT( OnWaterLevelReached, "OnWaterLevelReached" ),
	DEFINE_OUTPUT( OnStormStarted, "OnStormStarted" ),
	DEFINE_OUTPUT( OnStormEnded, "OnStormEnded" ),
	DEFINE_OUTPUT( OnPlayerEnterWater, "OnPlayerEnterWater" ),
	DEFINE_OUTPUT( OnPlayerExitWater, "OnPlayerExitWater" ),
	DEFINE_OUTPUT( OnPlayerSubmerged, "OnPlayerSubmerged" ),
	DEFINE_OUTPUT( OnPlayerResurface, "OnPlayerResurface" ),
	DEFINE_OUTPUT( OnPhysicsObjectEnterWater, "OnPhysicsObjectEnterWater" ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveAmplitude", SetWaveAmplitude ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveLength", SetWaveLength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveSteepness", SetWaveSteepness ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveSpeedScale", SetWaveSpeedScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveDirection", SetWaveDirection ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetDirectionalSpread", SetDirectionalSpread ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSimulationSeed", SetSimulationSeed ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetStormIntensity", SetStormIntensity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaterLevelOffset", SetWaterLevelOffset ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTideAmplitude", SetTideAmplitude ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTidePeriod", SetTidePeriod ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCurrentSpeed", SetCurrentSpeed ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCurrentDirection", SetCurrentDirection ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCurrentScale", SetCurrentScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetDensity", SetDensity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetViscosity", SetViscosity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaterDrag", SetWaterDrag ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetAngularDrag", SetAngularDrag ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetBuoyancyScale", SetBuoyancyScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPerturbationStrength", SetPerturbationStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPerturbationRadius", SetPerturbationRadius ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPerturbationLifetime", SetPerturbationLifetime ),
	DEFINE_INPUTFUNC( FIELD_BOOLEAN, "SetEnvironmentInteraction", SetEnvironmentInteraction ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPlayerSinkSpeed", SetPlayerSinkSpeed ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTransitionTime", SetTransitionTime ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaveScale", SetWaveScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWindInfluence", SetWindInfluence ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetPreset", InputPreset ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetCurrent", InputCurrent ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWaterLevel", InputWaterLevel ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWindDirection", InputWindDirection ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "Disturb", InputDisturb ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "AddImpulse", InputAddImpulse ),

END_DATADESC()
#endif

#ifdef CLIENT_DLL
#define CT3WaterBody C_T3WaterBody
#endif
//-----------------------------------------------------------------------------
// Brush volume and controller association
//-----------------------------------------------------------------------------
class CT3WaterBody : public CBaseEntity
{
public:
	DECLARE_CLASS( CT3WaterBody, CBaseEntity );
	DECLARE_NETWORKCLASS();
	CNetworkVar( bool, m_Disabled );
	CNetworkVar( EHANDLE, m_Control );
	CNetworkVector( m_UAxis );
	CNetworkVector( m_VAxis );
	CNetworkVar( float, m_UShift );
	CNetworkVar( float, m_VShift );
	CT3WaterBody();
	~CT3WaterBody();
#ifdef CLIENT_DLL
    struct RenderColumn
    {
        float x, y, base, bottom;
        bool occupied, wet;
    };
    CUtlVector<RenderColumn> m_RenderColumns;
    const model_t *m_RenderColumnModel;
    Vector m_RenderColumnOrigin;
    QAngle m_RenderColumnAngles;
#else
	DECLARE_DATADESC();
	int UpdateTransmitState() OVERRIDE
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}
	void Spawn() OVERRIDE;
	void Enable( inputdata_t & )
	{
		m_Disabled = false;
	}
	void Disable( inputdata_t & )
	{
		m_Disabled = true;
	}
	string_t m_Name;
	void Activate() OVERRIDE;
	void PhysicsTick();
    float m_flLastPhysicsTime;
	CUtlVector<EHANDLE> wet, submerged;
#endif
};
IMPLEMENT_NETWORKCLASS_ALIASED( T3WaterBody, DT_T3WaterBody );
BEGIN_NETWORK_TABLE( CT3WaterBody, DT_T3WaterBody )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_Disabled ) ),
	RecvPropEHandle( RECVINFO( m_Control ) ),
	RecvPropVector( RECVINFO( m_UAxis ) ),
	RecvPropVector( RECVINFO( m_VAxis ) ),
	RecvPropFloat( RECVINFO( m_UShift ) ),
	RecvPropFloat( RECVINFO( m_VShift ) ),
#else
	SendPropBool( SENDINFO( m_Disabled ) ),
	SendPropEHandle( SENDINFO( m_Control ) ),
	SendPropVector( SENDINFO( m_UAxis ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_VAxis ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_UShift ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_VShift ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()
#ifndef CLIENT_DLL
LINK_ENTITY_TO_CLASS( func_water_dynamic, CT3WaterBody );
BEGIN_DATADESC( CT3WaterBody )
	DEFINE_KEYFIELD( m_Disabled, FIELD_BOOLEAN, "StartDisabled" ),
	DEFINE_FIELD( m_Control, FIELD_EHANDLE ),
	DEFINE_KEYFIELD( m_UAxis, FIELD_VECTOR, "t3_water_uaxis" ),
	DEFINE_KEYFIELD( m_VAxis, FIELD_VECTOR, "t3_water_vaxis" ),
	DEFINE_KEYFIELD( m_UShift, FIELD_FLOAT, "t3_water_ushift" ),
	DEFINE_KEYFIELD( m_VShift, FIELD_FLOAT, "t3_water_vshift" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", Enable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", Disable ),
	DEFINE_KEYFIELD( m_Name, FIELD_STRING, "WaterController" ),
	DEFINE_THINKFUNC( PhysicsTick ),
    DEFINE_FIELD( m_flLastPhysicsTime, FIELD_TIME ),
END_DATADESC()
#endif

//-----------------------------------------------------------------------------
// Active water volumes
//-----------------------------------------------------------------------------
static CUtlVector<CT3WaterBody *> s_bodies;
CT3WaterBody::CT3WaterBody()
{
#ifdef CLIENT_DLL
    m_RenderColumnModel = NULL;
#else
    m_flLastPhysicsTime = 0.f;
#endif
	s_bodies.AddToTail( this );
}
CT3WaterBody::~CT3WaterBody()
{
	s_bodies.FindAndRemove( this );
}
int DynamicWaterCount()
{
	return s_bodies.Count();
}
static CT3WaterControl *Controller( CT3WaterBody *b )
{
	auto *c = dynamic_cast<CT3WaterControl *>( b->m_Control.Get().Get() );
	return !b->m_Disabled && c && !c->m_Disabled ? c : NULL;
}
bool DynamicWaterBounds( int i, Vector &lo, Vector &hi )
{
	if ( !s_bodies.IsValidIndex( i ) || !Controller( s_bodies[i] ) || !s_bodies[i]->GetModel() )
		return false;
	s_bodies[i]->CollisionProp()->WorldSpaceAABB( &lo, &hi );
	return true;
}
//-----------------------------------------------------------------------------
// Deterministic wave evaluation
//-----------------------------------------------------------------------------
static float Transition( float a, float b, float start, float duration, float t )
{
	float u = duration > 0 ? clamp( ( t - start ) / duration, 0.f, 1.f ) : 1.f;
	return a + ( b - a ) * u * u * ( 3 - 2 * u );
}
float CT3WaterControl::Level( float t ) const
{
	return Transition( m_FromLevel, m_WaterLevelOffset, m_LevelStart, m_TransitionTime, t );
}
float CT3WaterControl::Amp( float t ) const
{
	return Transition( m_FromAmp, m_WaveAmplitude, m_AmpStart, m_TransitionTime, t );
}

// Conservative displacement envelope shared by queries, rendering and physics.
static float SurfaceDisplacementExtent( CT3WaterControl *c, float t )
{
    float extent = 1.5f*fabsf(c->Amp(t)*c->m_WaveScale.Get()*(1.f+c->m_StormIntensity.Get()))
        + fabsf(c->m_TideAmplitude.Get()) + 2.f;
    const float life=c->m_PerturbationLifetime.Get();
    const float times[]={c->m_When0.Get(),c->m_When1.Get(),c->m_When2.Get(),c->m_When3.Get()};
    const float powers[]={c->m_Power0.Get(),c->m_Power1.Get(),c->m_Power2.Get(),c->m_Power3.Get()};
    for ( int i=0; i<4; ++i )
    {
        const float age=t-times[i];
        if ( life>0.f && age>=0.f && age<life )
            extent+=fabsf(powers[i])*(1.f-age/life);
    }
    return extent;
}

static float TransitionVelocity( float a,float b,float start,float duration,float t )
{
    if ( duration<=0.f || t<=start || t>=start+duration )
        return 0.f;
    const float u=(t-start)/duration;
    return (b-a)*6.f*u*(1.f-u)/duration;
}

// Trace only against this brush. The upper intersection defines the undisturbed
// surface, the lower one limits immersion. Crests can exceed the brush top.
static bool Column( int i, const Vector &p, float &base, float &bottom, bool needFloor )
{
	Vector lo, hi;
	if ( !p.IsValid() || !DynamicWaterBounds( i, lo, hi ) || p.x < lo.x || p.y < lo.y || p.x > hi.x || p.y > hi.y )
		return false;
	// BSP traces exactly along a brush edge are numerically ambiguous.
	float x = hi.x - lo.x > .02f ? clamp( p.x, lo.x + .01f, hi.x - .01f ) : p.x;
	float y = hi.y - lo.y > .02f ? clamp( p.y, lo.y + .01f, hi.y - .01f ) : p.y;
	Vector a( x, y, hi.z + 2 ), b( x, y, lo.z - 2 );
	Ray_t ray;
	trace_t tr;
	ray.Init( a, b );
	enginetrace->ClipRayToEntity( ray, MASK_ALL, s_bodies[i], &tr );
	if ( !tr.DidHit() || tr.startsolid || tr.allsolid )
		return false;
	base = tr.endpos.z;
	bottom = lo.z;
	if ( needFloor )
	{
		ray.Init( b, a );
		enginetrace->ClipRayToEntity( ray, MASK_ALL, s_bodies[i], &tr );
		if ( !tr.DidHit() || tr.startsolid || tr.allsolid )
			return false;
		bottom = tr.endpos.z;
	}
	return true;
}
static void Waves( CT3WaterControl *c, const Vector &p, float t, float &h, Vector &v, Vector &n )
{
	float d = DEG2RAD( c->m_CurrentDirection.Get() );
	v.Init( cosf( d ), sinf( d ), 0 );
	v *= c->m_CurrentSpeed.Get() * c->m_CurrentScale.Get();
	n.Init( 0, 0, 1 );
	const float tideOmega=6.2831853f/MAX(1.f,c->m_TidePeriod.Get());
    float tideSin,tideCos;
    SinCos(float(fmod(double(t)*tideOmega,6.283185307179586)),&tideSin,&tideCos);
    h+=c->Level(t)+c->m_TideAmplitude.Get()*tideSin;
    v.z+=TransitionVelocity(c->m_FromLevel.Get(),c->m_WaterLevelOffset.Get(),c->m_LevelStart.Get(),c->m_TransitionTime.Get(),t)
        +c->m_TideAmplitude.Get()*tideOmega*tideCos;
	float dir = c->m_WaveDirection.Get();
	if ( c->m_WindInfluence.Get() != 0 )
	{
		Vector wind = GetWindspeedAtLocation( p );
		dir += AngleDiff( RAD2DEG( atan2f( wind.y, wind.x ) ), dir ) * c->m_WindInfluence.Get();
	}
	const float waveScale=c->m_WaveScale.Get()*(1.f+c->m_StormIntensity.Get());
    float amp=c->Amp(t)*waveScale;
    const float ampVelocity=TransitionVelocity(c->m_FromAmp.Get(),c->m_WaveAmplitude.Get(),c->m_AmpStart.Get(),c->m_TransitionTime.Get(),t)*waveScale;
	float len = MAX( 128.f, c->m_WaveLength.Get() );
	const float spread[] = { 0, .38f, -.47f, .8f, -1.f };
	const float weights[] = { .55f, .24f, .12f, .06f, .03f };
	for ( int j = 0; j < 5; j++ )
	{
		float angle = DEG2RAD( dir + spread[j] * c->m_DirectionalSpread.Get() );
		float x = cosf( angle ), y = sinf( angle ), k = 6.2831853f / len,
			  omega = sqrtf( 386.f * k ) * c->m_WaveSpeedScale.Get();
		double phase = k * ( double( p.x ) * x + double( p.y ) * y ) - double( t ) * omega +
					   c->m_SimulationSeed.Get() * ( j + 1 ) * 1.718;
		float sn, cs;
		SinCos( float( fmod( phase, 6.283185307179586 ) ), &sn, &cs );
		float a = clamp( amp * weights[j], -0.14f * len, 0.14f * len ),
			  q = clamp( c->m_WaveSteepness.Get(), 0.f, .95f );
		const float shape=sn+q*(sn*sn-.5f)*.5f;
        h+=a*shape;
        if ( a==amp*weights[j] )
            v.z+=ampVelocity*weights[j]*shape;
		float slope = a * cs * ( 1 + q * sn );
		n.x -= x * k * slope;
		n.y -= y * k * slope;
		v.z -= omega * slope;
		len *= .72f;
	}
	auto ripple = [&]( const Vector &center, float time, float power ) {
		float age = t - time, life = c->m_PerturbationLifetime.Get(), radius = c->m_PerturbationRadius.Get();
		if ( !power || age < 0 || age >= life || radius <= 0 )
			return;
		Vector delta = p - center;
		delta.z = 0;
		const float distanceSqr=delta.LengthSqr();
        if ( distanceSqr>=radius*radius )
            return;
        const float dist=sqrtf(distanceSqr);
		float k = 6.2831853f / MAX( 192.f, radius * 1.4f );
		float fade = 1.f - dist / radius, depthFade = clamp( 1.f - fabsf( h - center.z ) / radius, 0.f, 1.f );
		float u = dist - age * 90.f, env = power * ( 1 - age / life ) * fade * fade * depthFade;
		float slope = k * env * cosf( k * u );
		h += env * sinf( k * u );
		n -= delta * ( slope / MAX( 1.f, dist ) );
		v.z -= 90 * slope;
	};
	ripple( c->m_Hit0.Get(), c->m_When0, c->m_Power0 );
	ripple( c->m_Hit1.Get(), c->m_When1, c->m_Power1 );
	ripple( c->m_Hit2.Get(), c->m_When2, c->m_Power2 );
	ripple( c->m_Hit3.Get(), c->m_When3, c->m_Power3 );
	VectorNormalize( n );
}
//-----------------------------------------------------------------------------
// Shared water queries and surface traces
//-----------------------------------------------------------------------------
static bool QueryWater( const Vector &p, float t, float &h, Vector &v, Vector &n, bool contents )
{
	if ( !p.IsValid() || !IsFinite(t) )
        return false;
    bool found = false;
    for ( int i = 0; i < s_bodies.Count(); ++i )
	{
		if ( contents )
        {
            Vector lo,hi;
            if ( !DynamicWaterBounds(i,lo,hi) || p.x<lo.x || p.x>hi.x || p.y<lo.y || p.y>hi.y || p.z<lo.z )
                continue;
            CT3WaterControl *c=Controller(s_bodies[i]);
            if ( p.z>hi.z+c->Level(t)+SurfaceDisplacementExtent(c,t) )
                continue;
        }
        float z,bottom;
        if ( !Column(i,p,z,bottom,true) || (contents && p.z<bottom) )
			continue;
		Vector vel, norm;
		Waves( Controller( s_bodies[i] ), p, t, z, vel, norm );
		if ( z <= bottom || ( contents && p.z > z ) )
			continue;
		if ( !found || z > h )
		{
			found = true;
			h = z;
			v = vel;
			n = norm;
		}
	}
	return found;
}
bool DynamicWaterSample( const Vector &p, float t, float &h, Vector &v, Vector &n )
{
	return QueryWater( p, t, h, v, n, false );
}
bool DynamicWaterSampleBody( int i, const Vector &p, float t, float &h, Vector &v, Vector &n )
{
	float bottom;
	if ( !Column( i, p, h, bottom, true ) )
		return false;
	Waves( Controller( s_bodies[i] ), p, t, h, v, n );
	return h > bottom;
}
#ifdef CLIENT_DLL
// The brush column geometry is immutable until the brush model or transform
// changes. Cache it separately from time-dependent waves and disturbances.
void DynamicWaterPrepareRenderSurface( int index, int expectedVertices )
{
    if ( !s_bodies.IsValidIndex( index ) )
        return;
    CT3WaterBody *body = s_bodies[index];
    const model_t *model = body->GetModel();
    const Vector &origin = body->GetAbsOrigin();
    const QAngle &angles = body->GetAbsAngles();
    // Keep small pools inexpensive; cap large oceans to a bounded allocation.
    int capacity = 256;
    const int desired = clamp( expectedVertices, 1, 16384 ) * 2;
    while ( capacity < desired )
        capacity <<= 1;
    if ( body->m_RenderColumns.Count() == capacity && body->m_RenderColumnModel == model &&
        body->m_RenderColumnOrigin == origin && body->m_RenderColumnAngles == angles )
        return;

    // Shared tile edges and subsequent frames reuse exact brush intersections.
    if ( body->m_RenderColumns.Count() != capacity )
    {
        body->m_RenderColumns.Purge();
        body->m_RenderColumns.SetCount( capacity );
    }
    Q_memset( body->m_RenderColumns.Base(), 0,
        body->m_RenderColumns.Count() * sizeof( CT3WaterBody::RenderColumn ) );
    body->m_RenderColumnModel = model;
    body->m_RenderColumnOrigin = origin;
    body->m_RenderColumnAngles = angles;
}

bool DynamicWaterSampleRenderSurface( int index, const Vector &p, float t,
    float &h, Vector &v, Vector &n )
{
    if ( !s_bodies.IsValidIndex( index ) )
        return false;
    CT3WaterBody *body = s_bodies[index];
    CT3WaterControl *control = Controller( body );
    if ( !control )
        return false;
    if ( !body->m_RenderColumns.Count() )
        return DynamicWaterSampleBody( index, p, t, h, v, n );

    uint32 x, y;
    Q_memcpy( &x, &p.x, sizeof(x) );
    Q_memcpy( &y, &p.y, sizeof(y) );
    uint32 hash = x * 73856093u ^ y * 19349663u;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    CT3WaterBody::RenderColumn &entry = body->m_RenderColumns[hash & (body->m_RenderColumns.Count() - 1)];
    if ( !entry.occupied || entry.x != p.x || entry.y != p.y )
    {
        entry.x = p.x;
        entry.y = p.y;
        entry.wet = Column( index, p, entry.base, entry.bottom, true );
        entry.occupied = true;
    }
    if ( !entry.wet )
        return false;
    h = entry.base;
    Waves( control, p, t, h, v, n );
    return h > entry.bottom;
}

bool DynamicWaterRenderBounds( int index, Vector &lo, Vector &hi )
{
    if ( !DynamicWaterBounds( index, lo, hi ) )
        return false;
    CT3WaterControl *c = Controller( s_bodies[index] );
    const float t = gpGlobals->curtime;
    // Conservative envelope including tides, steep waves and all four impacts.
    const float margin = fabsf(c->Level(t))+SurfaceDisplacementExtent(c,t);
    lo.z -= margin;
    hi.z += margin;
    return true;
}
#endif

float DynamicWaterPlayerSinkSpeed( const Vector &p )
{
	for ( int i = 0; i < DynamicWaterCount(); ++i )
	{
		float h, b;
		if ( !Column( i, p, h, b, true ) )
			continue;
		CT3WaterControl *c = Controller( s_bodies[i] );
		Vector v, n;
		Waves( c, p, gpGlobals->curtime, h, v, n );
		if ( p.z >= b && p.z <= h )
			return clamp( c->m_PlayerSinkSpeed.Get(), 0.f, 160.f );
	}
	return 60.f;
}
float DynamicWaterDisturbance( const Vector &p, float t )
{
	float result = 0.f;
	for ( int i = 0; i < DynamicWaterCount(); ++i )
	{
		Vector lo, hi;
		if ( !DynamicWaterBounds( i, lo, hi ) || p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y )
			continue;
		CT3WaterControl *c = Controller( s_bodies[i] );
		if ( !c->m_EnvironmentInteraction.Get() )
			continue;
		const float life = MAX( .1f, c->m_PerturbationLifetime.Get() ),
					radius = MAX( 1.f, c->m_PerturbationRadius.Get() );
		auto sample = [&]( const Vector &center, float when, float power ) {
			float age = t - when;
			if ( age < 0 || age >= life || power == 0 )
				return;
			const float distanceSqr = p.DistToSqr( center );
			if ( distanceSqr >= radius * radius )
				return;
			float weight = ( 1.f - sqrtf( distanceSqr ) / radius ) * ( 1.f - age / life );
			result += clamp( fabsf( power ) / 12.f, 0.f, 1.f ) * weight * weight;
		};
		sample( c->m_Hit0.Get(), c->m_When0, c->m_Power0 );
		sample( c->m_Hit1.Get(), c->m_When1, c->m_Power1 );
		sample( c->m_Hit2.Get(), c->m_When2, c->m_Power2 );
		sample( c->m_Hit3.Get(), c->m_When3, c->m_Power3 );
	}
	return clamp( result, 0.f, 1.f );
}
bool DynamicWaterTraceSurface( const Vector &start, const Vector &end, Vector &hit, Vector &normal )
{
	if ( !start.IsValid() || !end.IsValid() )
		return false;
	Vector delta = end - start;
	float best = 2.f;
	for ( int i = 0; i < DynamicWaterCount(); ++i )
	{
		Vector lo, hi;
		if ( !DynamicWaterBounds( i, lo, hi ) )
			continue;
		float a = 0.f, b = MIN( 1.f, best );
		for ( int axis = 0; axis < 2; ++axis )
		{
			if ( fabsf( delta[axis] ) < .0001f )
			{
				if ( start[axis] < lo[axis] || start[axis] > hi[axis] )
				{
					a = 2.f;
					break;
				}
				continue;
			}
			float t0 = ( lo[axis] - start[axis] ) / delta[axis], t1 = ( hi[axis] - start[axis] ) / delta[axis];
			a = MAX( a, MIN( t0, t1 ) );
			b = MIN( b, MAX( t0, t1 ) );
		}
		if ( a > b )
			continue;
		CT3WaterControl *c = Controller( s_bodies[i] );
		const float extent=SurfaceDisplacementExtent(c,gpGlobals->curtime)+(hi.z-lo.z)*.5f;
        const float mean=(hi.z+lo.z)*.5f+c->Level(gpGlobals->curtime);
		if ( fabsf( delta.z ) > .0001f )
		{
			float t0 = ( mean - extent - start.z ) / delta.z, t1 = ( mean + extent - start.z ) / delta.z;
			a = MAX( a, MIN( t0, t1 ) );
			b = MIN( b, MAX( t0, t1 ) );
		}
		else if ( fabsf( start.z - mean ) > extent )
			continue;
		if ( a > b )
			continue;
		int steps = clamp( (int)ceilf( delta.Length() * ( b - a ) / 24.f ), 1, 256 );
		float previousT = a, previousZ = 0.f;
		bool previousValid = false;
		for ( int s = 0; s <= steps; ++s )
		{
			float u = a + ( b - a ) * ( float( s ) / steps );
			Vector point = start + delta * u, v, n;
			float h;
			bool valid = DynamicWaterSampleBody( i, point, gpGlobals->curtime, h, v, n );
			if ( valid )
			{
				float z = point.z - h;
				if ( previousValid && previousZ >= 0.f && z <= 0.f )
				{
					float left = previousT, right = u;
					for ( int k = 0; k < 10; ++k )
					{
						float mid = ( left + right ) * .5f;
						Vector q = start + delta * mid;
						if ( DynamicWaterSampleBody( i, q, gpGlobals->curtime, h, v, n ) && q.z >= h )
							left = mid;
						else
							right = mid;
					}
					Vector q = start + delta * right;
					if ( right < best && DynamicWaterSampleBody( i, q, gpGlobals->curtime, h, v, n ) )
					{
						best = right;
						hit = q;
						normal = n;
						hit.z = h;
					}
					break;
				}
				previousZ = z;
			}
			previousValid = valid;
			previousT = u;
		}
	}
	return best <= 1.f;
}
#ifdef CLIENT_DLL
void DynamicWaterTextureUV( int i, const Vector &p, float &u, float &v )
{
	CT3WaterBody *b = s_bodies[i];
	const Vector &ua = b->m_UAxis.Get(), &va = b->m_VAxis.Get();
	// Legacy BSPs lack compiled texture axes. The new compiler emits texels
	// per world unit normalized by the editor material's mapping dimensions.
	if ( ua.LengthSqr() > 0 && va.LengthSqr() > 0 )
	{
		u = DotProduct( ua, p ) + b->m_UShift.Get();
		v = DotProduct( va, p ) + b->m_VShift.Get();
	}
	else
	{
		u = p.x / 196.f;
		v = -p.y / 196.f;
	}
}
#endif
bool DynamicWaterContents( const Vector &p, float t, Vector *out )
{
	float h;
	Vector v, n;
	if ( !QueryWater( p, t, h, v, n, true ) )
		return false;
	if ( out )
		*out = v;
	return true;
}

bool DynamicWaterBodyContents( int index, const Vector &p, float time )
{
    float h,bottom;
    if ( !IsFinite(time) || !Column(index,p,h,bottom,true) || p.z<bottom )
        return false;
    Vector v,n;
    Waves(Controller(s_bodies[index]),p,time,h,v,n);
    return h>bottom && p.z<=h;
}

float DynamicWaterSupportWadeFraction( CBaseEntity *ground, const Vector &feet, float time )
{
    if ( !ground || ground->IsWorld() || ground->GetMoveType() != MOVETYPE_VPHYSICS ||
        !ground->IsSolid() || !ground->IsStandable() || !DynamicWaterCount() )
        return -1.f;

    Vector lo, hi;
    ground->CollisionProp()->WorldSpaceAABB( &lo, &hi );
    if ( hi.x-lo.x < 40.f || hi.y-lo.y < 40.f )
        return -1.f;
    Vector sample( feet.x, feet.y, lo.z + MIN( 2.f, (hi.z-lo.z)*.5f ) );
    if ( sample.x < lo.x || sample.x > hi.x || sample.y < lo.y || sample.y > hi.y ||
         !DynamicWaterContents( sample, time ) )
        return -1.f;

    float height;
    Vector velocity, normal;
    if ( !DynamicWaterSample( feet, time, height, velocity, normal ) )
        return -1.f;
    // Wash over a deck is not the same as standing knee-deep in water.
    // Smooth resistance between ankle and knee depth, retaining full drag
    // when the deck really sinks. No change to actual eye/waist immersion.
    const float x = clamp( (height-feet.z-5.f)/23.f, 0.f, 1.f );
    return x*x*(3.f-2.f*x);
}

// Work on individual collision solids: a ragdoll is not one rigid body.
//-----------------------------------------------------------------------------
// VPhysics buoyancy and hydrodynamic drag
//-----------------------------------------------------------------------------
// Sample broad rigid bodies at four interior points. Each point owns a
// quarter of the displaced volume, not an additional full buoyancy force.
// Pick one water volume per point, so adjacent/overlapping brushes cannot
// double the force. Ragdoll solids retain their individual center impulses.
static bool ApplyWideBodyBuoyancy( int index, IPhysicsObject *obj,
    const Vector &localLo, const Vector &localHi, float mass, float dt )
{
    const Vector size=localHi-localLo;
    const float volume=physcollision->CollideVolume(const_cast<CPhysCollide *>(obj->GetCollide()))*.000016387064f;
    if ( !IsFinite(volume) || volume<=0.f )
        return false;
    Vector totalVelocity(0,0,0);
    AngularImpulse totalAngular(0,0,0);
    bool affected=false;
    float angularDamping=0.f;
    for ( int i=0; i<4; ++i )
    {
        Vector local(localLo.x+size.x*((i&1)?.75f:.25f),
            localLo.y+size.y*((i&2)?.75f:.25f),localLo.z);
        Vector low,high;
        obj->LocalToWorld(&low,local);
        local.z=localHi.z;
        obj->LocalToWorld(&high,local);
        if ( !low.IsValid() || !high.IsValid() )
            continue;
        const Vector sample=(low+high)*.5f;
        const float z0=MIN(low.z,high.z),z1=MAX(low.z,high.z);
        float fraction=0.f;
        int selected=-1;
        CT3WaterControl *control=NULL;
        Vector flow(0,0,0),normal;
        float waterHeight=0.f;
        for ( int j=0; j<s_bodies.Count(); ++j )
        {
            float h,bottom;
            if ( !Column(j,sample,h,bottom,true) )
                continue;
            Vector v,n;
            CT3WaterControl *candidate=Controller(s_bodies[j]);
            Waves(candidate,sample,gpGlobals->curtime,h,v,n);
            const float f=clamp((MIN(h,z1)-MAX(bottom,z0))/MAX(1.f,z1-z0),0.f,1.f);
            if ( f>0.f && (f>fraction || (f==fraction && selected>=0 && s_bodies[j]->entindex()<s_bodies[selected]->entindex())) )
            {
                selected=j;fraction=f;control=candidate;flow=v;waterHeight=h;
            }
        }
        if ( selected!=index || !control )
            continue;
        Vector contact=sample;
        contact.z=(z0+MIN(z1,waterHeight))*.5f;
        Vector pointVelocity;
        obj->GetVelocityAtPoint(contact,&pointVelocity);
        if ( !pointVelocity.IsValid() )
            continue;
        Vector impulse=(flow-pointVelocity)*(mass*.25f*clamp(dt*control->m_WaterDrag.Get()*control->m_Viscosity.Get()*fraction,0.f,.8f));
        if ( obj->IsGravityEnabled() )
            impulse.z+=mass*.25f*dt*sv_gravity.GetFloat()*clamp(fraction*volume*control->m_Density.Get()*control->m_BuoyancyScale.Get()/mass,0.f,3.f);
        if ( !impulse.IsValid() )
            continue;
        Vector dv;
        AngularImpulse da;
        obj->CalculateVelocityOffset(impulse,contact,&dv,&da);
        if ( !dv.IsValid() || !da.IsValid() )
            continue;
        totalVelocity+=dv;
        totalAngular+=da;
        angularDamping+=.25f*clamp(dt*fraction*control->m_AngularDrag.Get(),0.f,.8f);
        affected=true;
    }
    if ( !affected )
        return false;
    AngularImpulse spin;
    obj->GetVelocity(NULL,&spin);
    if ( spin.IsValid() )
        totalAngular-=spin*angularDamping;
    // Avoid angular impulses from very thin collision shapes destabilizing IVP.
    const float length=totalAngular.Length();
    if ( IsFinite(length) && length>45.f )
        totalAngular*=45.f/length;
    if ( totalVelocity.IsValid() && totalAngular.IsValid() )
        obj->AddVelocity(&totalVelocity,&totalAngular);
    return true;
}

static bool ApplyWaterPhysics( int index, CT3WaterControl *c, IPhysicsObject *obj, float dt, bool ragdoll = false )
{
	if ( !obj || !physcollision || !obj->IsMoveable() || !obj->GetCollide() ||
         (obj->GetGameFlags() & FVPHYSICS_PLAYER_HELD) || dt<=0.f )
		return false;
	Vector p, a, b, v, n;
	QAngle angles;
	obj->GetPosition( &p, &angles );
	if ( !p.IsValid() || !angles.IsValid() )
		return false;
	physcollision->CollideGetAABB( &a, &b, obj->GetCollide(), p, angles );
	if ( !a.IsValid() || !b.IsValid() )
		return false;
	const float massCheck=obj->GetMass();
    if ( !IsFinite(massCheck) || massCheck<=0.f )
        return false;
    // Only broad, low-profile rigid bodies need distributed buoyancy.
    // Restrict the expensive extra samples to raft-like shapes.
    if ( !ragdoll && b.x-a.x>=40.f && b.y-a.y>=40.f )
    {
        Vector localLo,localHi;
        physcollision->CollideGetAABB(&localLo,&localHi,obj->GetCollide(),vec3_origin,vec3_angle);
        const Vector size=localHi-localLo;
        if ( localLo.IsValid() && localHi.IsValid() && size.x>=40.f && size.y>=40.f &&
             size.z>1.f && size.z<=MIN(size.x,size.y)*.5f )
            return ApplyWideBodyBuoyancy(index,obj,localLo,localHi,massCheck,dt);
    }
    p = ( a + b ) * 0.5f;
	float h, bottom;
	if ( !Column( index, p, h, bottom, true ) )
		return false;
	Waves( c, p, gpGlobals->curtime, h, v, n );
	float fraction = clamp( ( MIN( h, b.z ) - MAX( bottom, a.z ) ) / MAX( 1.f, b.z - a.z ), 0.f, 1.f );
	float mass = obj->GetMass();
	if ( fraction<=0 || !IsFinite(mass) || mass<=0 || dt<=0.f )
        return false;

    // A rigid body receives buoyancy from only one overlapping volume.
    // Prefer the greatest immersed fraction; use entity index on ties.
    for ( int other=0; other<s_bodies.Count(); ++other )
    {
        if ( other==index )
            continue;
        float otherHeight,otherBottom;
        if ( !Column(other,p,otherHeight,otherBottom,true) )
            continue;
        Vector otherVelocity,otherNormal;
        Waves(Controller(s_bodies[other]),p,gpGlobals->curtime,otherHeight,otherVelocity,otherNormal);
        const float otherFraction=clamp((MIN(otherHeight,b.z)-MAX(otherBottom,a.z))/MAX(1.f,b.z-a.z),0.f,1.f);
        if ( otherFraction>fraction || (otherFraction==fraction && s_bodies[other]->entindex()<s_bodies[index]->entindex()) )
            return false;
    }
    // Collision hull volumes and assigned bone masses are gameplay proxies,
    // not anatomical displaced volumes. Use a consistent effective density
    // for articulated bodies so light legs cannot pull a sinking torso down.
    const float displacedMassPerKg = ragdoll ?
        MAX( 0.f, c->m_Density.Get() ) / 890.f :
        physcollision->CollideVolume( const_cast<CPhysCollide *>( obj->GetCollide() ) ) *
            .000016387064f * MAX( 0.f, c->m_Density.Get() ) / mass;
	Vector vel;
	AngularImpulse spin;
	obj->GetVelocity( &vel, &spin );
	if ( !vel.IsValid() || !spin.IsValid() )
		return false;
    // Stronger damping for articulated bodies dissipates oscillation without
    // overriding their constraints or setting positions/angles.
    const float drag = ragdoll ? 2.5f : 1.f;
    Vector dv = ( v - vel ) * clamp( dt * c->m_WaterDrag.Get() * c->m_Viscosity.Get() * fraction * drag, 0.f, .8f );
	if ( obj->IsGravityEnabled() )
		dv.z += dt * sv_gravity.GetFloat() *
				clamp( fraction * displacedMassPerKg * c->m_BuoyancyScale.Get(), 0.f, 3.f );
	spin *= -clamp( dt * fraction * c->m_AngularDrag.Get() * (ragdoll ? 2.f : 1.f), 0.f, .8f );
	if ( dv.IsValid() && spin.IsValid() )
		obj->AddVelocity( &dv, &spin );
	return true;
}

#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
// Client-only ragdoll simulation
//-----------------------------------------------------------------------------
class CDynamicWaterRagdollSystem : public CAutoGameSystemPerFrame
{
public:
	CDynamicWaterRagdollSystem() : CAutoGameSystemPerFrame( "DynamicWaterRagdollSystem" ), m_elapsed( 0.f )
	{
	}
	void LevelShutdownPostEntity() OVERRIDE
	{
		m_elapsed = 0.f;
	}
	void Update( float frametime ) OVERRIDE
	{
		if ( !DynamicWaterCount() || frametime<=0.f )
        {
            m_elapsed=0.f;
            return;
        }
        m_elapsed=MIN(m_elapsed+frametime,.15f);
        if ( PhysicsIsQueued() )
            return;
		if ( m_elapsed < .05f )
			return;
		float dt=m_elapsed;
		m_elapsed = 0.f;
		for ( C_BaseEntity *e = ClientEntityList().FirstBaseEntity(); e; e = ClientEntityList().NextBaseEntity( e ) )
		{
			C_BaseAnimating *anim = e->GetBaseAnimating();
			if ( e->entindex() > 0 || !anim || !anim->IsRagdoll() )
				continue;
			IPhysicsObject *objects[64];
			int count = e->VPhysicsGetObjectList( objects, ARRAYSIZE( objects ) );
			for ( int j = 0; j < count; ++j )
				for ( int i = 0; i < DynamicWaterCount(); ++i )
				{
					CT3WaterControl *c = Controller( s_bodies[i] );
					if ( c && ApplyWaterPhysics( i, c, objects[j], dt, true ) )
						break;
				}
		}
	}

private:
	float m_elapsed;
};
static CDynamicWaterRagdollSystem s_clientRagdollWater;
#endif

#ifndef CLIENT_DLL
// Controller defaults and Hammer inputs.

int CT3WaterControl::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

void CT3WaterControl::Enable( inputdata_t & )
{
	m_Disabled = false;
}

void CT3WaterControl::Disable( inputdata_t & )
{
	m_Disabled = true;
}

CT3WaterControl::CT3WaterControl()
{
	Defaults();
}

void CT3WaterControl::Defaults()
{
	m_WaveAmplitude = 18.0f;
	m_WaveLength = 540.0f;
	m_WaveSteepness = 0.45f;
	m_WaveSpeedScale = 1.0f;
	m_WaveDirection = 30.0f;
	m_DirectionalSpread = 55.0f;
	m_SimulationSeed = 7.0f;
	m_StormIntensity = 0.0f;
	m_WaterLevelOffset = 0.0f;
	m_TideAmplitude = 0.0f;
	m_TidePeriod = 90.0f;
	m_CurrentSpeed = 0.0f;
	m_CurrentDirection = 0.0f;
	m_CurrentScale = 1.0f;
	m_Density = 1000.0f;
	m_Viscosity = 1.0f;
	m_WaterDrag = 1.0f;
	m_AngularDrag = 1.0f;
	m_BuoyancyScale = 1.0f;
	m_PerturbationStrength = 1.0f;
	m_PerturbationRadius = 140.0f;
	m_PerturbationLifetime = 3.0f;
	m_EnvironmentInteraction = false;
	m_PlayerSinkSpeed = 60.0f;
	m_TransitionTime = 4.0f;
	m_WaveScale = 1.0f;
	m_WindInfluence = 0.0f;
}

void CT3WaterControl::Reached()
{
	OnWaterLevelReached.FireOutput( this, this );
}

void CT3WaterControl::SetWaveLength( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveLength=MAX(0.f,value);
}

void CT3WaterControl::SetWaveSteepness( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveSteepness=value;
}

void CT3WaterControl::SetWaveSpeedScale( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveSpeedScale=value;
}

void CT3WaterControl::SetWaveDirection( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveDirection=value;
}

void CT3WaterControl::SetDirectionalSpread( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_DirectionalSpread=value;
}

void CT3WaterControl::SetSimulationSeed( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_SimulationSeed=value;
}

void CT3WaterControl::SetTideAmplitude( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_TideAmplitude=value;
}

void CT3WaterControl::SetTidePeriod( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_TidePeriod=MAX(0.f,value);
}

void CT3WaterControl::SetCurrentSpeed( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_CurrentSpeed=value;
}

void CT3WaterControl::SetCurrentDirection( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_CurrentDirection=value;
}

void CT3WaterControl::SetCurrentScale( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_CurrentScale=value;
}

void CT3WaterControl::SetDensity( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_Density=MAX(0.f,value);
}

void CT3WaterControl::SetViscosity( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_Viscosity=MAX(0.f,value);
}

void CT3WaterControl::SetWaterDrag( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaterDrag=MAX(0.f,value);
}

void CT3WaterControl::SetAngularDrag( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_AngularDrag=MAX(0.f,value);
}

void CT3WaterControl::SetBuoyancyScale( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_BuoyancyScale=MAX(0.f,value);
}

void CT3WaterControl::SetPerturbationStrength( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_PerturbationStrength=value;
}

void CT3WaterControl::SetPerturbationRadius( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_PerturbationRadius=MAX(0.f,value);
}

void CT3WaterControl::SetPerturbationLifetime( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_PerturbationLifetime=MAX(0.f,value);
}

void CT3WaterControl::SetEnvironmentInteraction( inputdata_t &d )
{
	m_EnvironmentInteraction = d.value.Bool();
}

void CT3WaterControl::SetPlayerSinkSpeed( inputdata_t &d )
{
	m_PlayerSinkSpeed = clamp( d.value.Float(), 0.f, 160.f );
}

void CT3WaterControl::SetTransitionTime( inputdata_t &d )
{
	const float duration=d.value.Float();
    if ( !IsFinite(duration) )
        return;
    const float time=gpGlobals->curtime;
    const float level=Level(time),amp=Amp(time);
    const bool changingLevel=level!=m_WaterLevelOffset.Get();
    m_FromLevel=level;
    m_FromAmp=amp;
    m_LevelStart=time;
    m_AmpStart=time;
    m_TransitionTime=MAX(0.f,duration);
    if ( changingLevel )
    {
        SetThink(&CT3WaterControl::Reached);
        SetNextThink(time+MAX(.01f,m_TransitionTime.Get()));
    }
}

void CT3WaterControl::SetWaveScale( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveScale=value;
}

void CT3WaterControl::SetWindInfluence( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WindInfluence=value;
}

void CT3WaterControl::Spawn()
{
	BaseClass::Spawn();
	PrecacheEffect( "watersplash" );
	PrecacheMaterial( "lighthouse/water/water_estuary" );
	PrecacheMaterial( "lighthouse/water/water_estuary_beneath" );
	PrecacheMaterial( "effects/splashwake1" );
	m_FromLevel = m_WaterLevelOffset.Get();
	m_FromAmp = m_WaveAmplitude.Get();
	slot = 0;
}
void CT3WaterBody::Spawn()
{
	BaseClass::Spawn();
	SetModel( STRING( GetModelName() ) );
	SetSolid( SOLID_BSP );
	AddSolidFlags( FSOLID_NOT_SOLID );
	SetMoveType( MOVETYPE_NONE );
	SetRenderMode( kRenderTransColor );
	SetRenderAlpha( 0 );
	SetThink( &CT3WaterBody::PhysicsTick );
	m_flLastPhysicsTime=gpGlobals->curtime;
    SetNextThink(gpGlobals->curtime+.05f);
}
void CT3WaterBody::Activate()
{
	BaseClass::Activate();
	m_Control = dynamic_cast<CT3WaterControl *>( gEntList.FindEntityByName( NULL, m_Name ) );
	if ( !m_Control.Get().Get() )
		Warning( "WaterController '%s' missing\n", STRING( m_Name ) );
}
void CT3WaterControl::SetWaterLevelOffset( inputdata_t &d )
{
	const float target=d.value.Float();
    if ( !IsFinite(target) )
        return;
    m_FromLevel = Level( gpGlobals->curtime );
    m_LevelStart = gpGlobals->curtime;
    m_WaterLevelOffset=target;
	OnWaterLevelChanged.FireOutput( this, this );
	SetThink( &CT3WaterControl::Reached );
	SetNextThink( gpGlobals->curtime + MAX( .01f, m_TransitionTime.Get() ) );
}
void CT3WaterControl::SetWaveAmplitude( inputdata_t &d )
{
	const float target=d.value.Float();
    if ( !IsFinite(target) )
        return;
    m_FromAmp = Amp( gpGlobals->curtime );
    m_AmpStart = gpGlobals->curtime;
    m_WaveAmplitude=target;
}
void CT3WaterControl::SetStormIntensity( inputdata_t &d )
{
	bool old = m_StormIntensity.Get() > 0;
	m_StormIntensity = clamp( d.value.Float(), 0.f, 3.f );
	if ( old != ( m_StormIntensity.Get() > 0 ) )
		( old ? OnStormEnded : OnStormStarted ).FireOutput( this, this );
}
void CT3WaterControl::InputPreset( inputdata_t &d )
{
	int i = clamp( d.value.Int(), 0, 3 );
	float a[] = { 2, 24, 64, 128 };
	inputdata_t x = d;
	x.value.SetFloat( a[i] );
	SetWaveAmplitude( x );
	m_WaveLength = i >= 2 ? 1250.f : 540.f;
	x.value.SetFloat( i >= 2 ? .25f : 0.f );
	SetStormIntensity( x );
}
void CT3WaterControl::InputCurrent( inputdata_t &d )
{
	Vector v;
	d.value.Vector3D( v );
    if ( !v.IsValid() )
        return;
	m_CurrentDirection = RAD2DEG( atan2f( v.y, v.x ) );
	m_CurrentSpeed = v.Length2D();
}
void CT3WaterControl::InputWindDirection( inputdata_t &d )
{
    const float value=d.value.Float();
    if ( IsFinite(value) )
        m_WaveDirection=value;
}
void CT3WaterControl::InputWaterLevel( inputdata_t &d )
{
	SetWaterLevelOffset( d );
}
void CT3WaterControl::InputReset( inputdata_t & )
{
	Defaults();
    m_LevelStart=gpGlobals->curtime;
    m_AmpStart=gpGlobals->curtime;
    slot=0;
	m_FromLevel = m_WaterLevelOffset.Get();
	m_FromAmp = m_WaveAmplitude.Get();
	m_Power0 = 0;
	m_Power1 = 0;
	m_Power2 = 0;
	m_Power3 = 0;
	SetThink( NULL );
}
void CT3WaterControl::InputDisturb( inputdata_t &d )
{
	Vector p;
	d.value.Vector3D( p );
	Hit( p, 18 );
}
void CT3WaterControl::InputAddImpulse( inputdata_t &d )
{
	InputDisturb( d );
}
//-----------------------------------------------------------------------------
// Replicated local disturbance impulses
//-----------------------------------------------------------------------------
void CT3WaterControl::Hit( const Vector &p, float strength )
{
	if ( m_Disabled.Get() || !p.IsValid() || !IsFinite(strength) || fabsf(strength)<.01f )
		return;
	slot &= 3;
	float power = clamp( strength * m_PerturbationStrength.Get(), -48.f, 48.f );
	const float now = gpGlobals->curtime;
	if ( now - m_When0.Get() < .12f && m_Power0.Get() != 0 && p.DistToSqr( m_Hit0.Get() ) < 32.f * 32.f )
	{
		m_Power0 = clamp( m_Power0.Get() + power * .35f, -48.f, 48.f );
		return;
	}
	if ( now - m_When1.Get() < .12f && m_Power1.Get() != 0 && p.DistToSqr( m_Hit1.Get() ) < 32.f * 32.f )
	{
		m_Power1 = clamp( m_Power1.Get() + power * .35f, -48.f, 48.f );
		return;
	}
	if ( now - m_When2.Get() < .12f && m_Power2.Get() != 0 && p.DistToSqr( m_Hit2.Get() ) < 32.f * 32.f )
	{
		m_Power2 = clamp( m_Power2.Get() + power * .35f, -48.f, 48.f );
		return;
	}
	if ( now - m_When3.Get() < .12f && m_Power3.Get() != 0 && p.DistToSqr( m_Hit3.Get() ) < 32.f * 32.f )
	{
		m_Power3 = clamp( m_Power3.Get() + power * .35f, -48.f, 48.f );
		return;
	}
	switch ( slot++ & 3 )
	{
		case 0:
			m_Hit0 = p;
			m_When0 = gpGlobals->curtime;
			m_Power0 = power;
			break;
		case 1:
			m_Hit1 = p;
			m_When1 = gpGlobals->curtime;
			m_Power1 = power;
			break;
		case 2:
			m_Hit2 = p;
			m_When2 = gpGlobals->curtime;
			m_Power2 = power;
			break;
		case 3:
			m_Hit3 = p;
			m_When3 = gpGlobals->curtime;
			m_Power3 = power;
			break;
	}
}
void DynamicWaterImpulse( const Vector &p, float strength )
{
	DynamicWaterEnvironmentImpact( p, strength, 96.f );
}
void DynamicWaterEnvironmentImpact( const Vector &p, float strength, float reach, bool splash )
{
	if ( !p.IsValid() || !IsFinite( strength ) || !IsFinite( reach ) || reach<=0.f )
        return;
    CUtlVector<CT3WaterControl *> affectedControllers;
    for ( int i = 0; i < DynamicWaterCount(); ++i )
	{
		Vector lo, hi;
		if ( !DynamicWaterBounds( i, lo, hi ) )
			continue;
		CT3WaterControl *c = Controller( s_bodies[i] );
		if ( !c->m_EnvironmentInteraction.Get() || affectedControllers.Find(c)!=-1 )
            continue;
		Vector q( clamp( p.x, lo.x, hi.x ), clamp( p.y, lo.y, hi.y ), p.z ), v, n;
		float h,bottom;
        if ( !Column(i,q,h,bottom,true) )
            continue;
        Waves(c,q,gpGlobals->curtime,h,v,n);
        if ( h<=bottom )
            continue;
		Vector surface = q;
		surface.z = h;
		q.z = clamp( p.z, bottom, h );
		float d = p.DistTo( q );
		if ( d > MAX( 1.f, reach ) )
			continue;
		float power = strength * clamp( 1.f - d / MAX( 1.f, reach ), 0.f, 1.f );
		c->Hit( q, power );
        affectedControllers.AddToTail(c);
		if ( splash && power > 1.f && fabsf( p.z - h ) < MAX( 24.f, reach ) )
		{
			CEffectData data;
			data.m_vOrigin = surface;
			data.m_vNormal = n;
			data.m_flScale = clamp( power, 4.f, 32.f );
			DispatchEffect( "watersplash", data );
		}
	}
}
//-----------------------------------------------------------------------------
// Server physics tick and Hammer outputs
//-----------------------------------------------------------------------------
// Collect only relevant entities; the fixed 2048-entry UTIL array could
// be exhausted by unrelated triggers and NPCs before reaching floating props.
// Handles also survive an entity being removed by a Hammer output.
class CWaterPhysicsEnumerator : public IPartitionEnumerator
{
public:
    CUtlVector<EHANDLE> entities;
    IterationRetval_t EnumElement(IHandleEntity *handle) OVERRIDE
    {
        CBaseEntity *e=gEntList.GetBaseEntity(handle->GetRefEHandle());
        if ( e && (e->IsPlayer() || e->GetMoveType()==MOVETYPE_VPHYSICS) )
            entities.AddToTail(EHANDLE(e));
        return ITERATION_CONTINUE;
    }
};

void CT3WaterBody::PhysicsTick()
{
	const float nowTime=gpGlobals->curtime;
    const float dt=clamp(nowTime-m_flLastPhysicsTime,0.f,.15f);
    m_flLastPhysicsTime=nowTime;
    SetNextThink(nowTime+.05f);
    CT3WaterControl *c=Controller(this);
	if ( !c )
	{
		wet.RemoveAll();
		submerged.RemoveAll();
		return;
	}
	int index = s_bodies.Find( this );
	Vector lo, hi;
	if ( !DynamicWaterBounds( index, lo, hi ) )
		return;
	hi.z=MAX(hi.z,hi.z+c->Level(nowTime)+SurfaceDisplacementExtent(c,nowTime))+192.f;
	CWaterPhysicsEnumerator query;
    partition->EnumerateElementsInBox(PARTITION_ENGINE_NON_STATIC_EDICTS,lo,hi,false,&query);
    CUtlVector<EHANDLE> now,under;
    EHANDLE controllerHandle=c;
    FOR_EACH_VEC(query.entities,i)
    {
        CBaseEntity *e=query.entities[i].Get();
        if ( !e )
            continue;
        if ( !controllerHandle.Get() || Controller(this)!=c )
            break;
		if ( !e->IsPlayer() )
		{
			if ( e->GetMoveType() != MOVETYPE_VPHYSICS )
				continue;
			if ( e->GetOwnerEntity() && e->GetOwnerEntity()->IsPlayer() )
				continue;
			IPhysicsObject *objects[64];
			int nObjects = e->VPhysicsGetObjectList( objects, ARRAYSIZE( objects ) );
            const bool ragdoll = nObjects > 1 &&
                ( FClassnameIs( e, "prop_ragdoll" ) ||
                  FClassnameIs( e, "prop_ragdoll_attached" ) ||
                  ( e->GetBaseAnimating() && e->GetBaseAnimating()->IsRagdoll() ) );
			bool affected = false;
			for ( int j = 0; j < nObjects; ++j )
				if ( ApplyWaterPhysics( index, c, objects[j], dt, ragdoll ) )
					affected = true;
			if ( affected )
			{
				EHANDLE handle = e;
				now.AddToTail( handle );
				if ( wet.Find( handle ) == -1 )
				{
					c->OnPhysicsObjectEnterWater.FireOutput( e, this );
                    e=handle.Get();
                    if ( !e || !controllerHandle.Get() || Controller(this)!=c )
                        continue;
					IPhysicsObject *obj = e->VPhysicsGetObject();
					if ( obj )
					{
						Vector velocity;
						obj->GetVelocity( &velocity, NULL );
						if ( velocity.IsValid() && fabsf( velocity.z ) > 35.f )
							DynamicWaterEnvironmentImpact( e->WorldSpaceCenter(),
													  MIN( 16.f, fabsf( velocity.z ) * obj->GetMass() * .003f ), 96.f,
													  true );
					}
				}
			}
			continue;
		}
		Vector p = e->WorldSpaceCenter(), a, b, v, n;
		float h, bottom;
		if ( !Column( index, p, h, bottom, true ) )
			continue;
		e->CollisionProp()->WorldSpaceAABB( &a, &b );
		Waves( c, p, gpGlobals->curtime, h, v, n );
		float depth = MIN( h, b.z ) - MAX( bottom, a.z );
		if ( depth <= 0 )
			continue;
		EHANDLE handle = e;
		now.AddToTail( handle );
		bool enter = wet.Find( handle ) == -1;
		if ( e->IsPlayer() )
		{
			if ( enter )
                c->OnPlayerEnterWater.FireOutput(e,this);
            e=handle.Get();
            if ( !e || !controllerHandle.Get() || Controller(this)!=c )
                continue;
            if ( DynamicWaterBodyContents(index,e->EyePosition(),nowTime) )
			{
				under.AddToTail( handle );
				if ( submerged.Find( handle ) == -1 )
					c->OnPlayerSubmerged.FireOutput( e, this );
			}
			continue;
		}
	}
	FOR_EACH_VEC(wet,k)
    {
        if (!controllerHandle.Get() || Controller(this)!=c) break;
        if (wet[k].Get() && wet[k]->IsPlayer() && now.Find(wet[k])==-1)
            c->OnPlayerExitWater.FireOutput(wet[k],this);
    }
    FOR_EACH_VEC(submerged,j)
    {
        if (!controllerHandle.Get() || Controller(this)!=c) break;
        if (submerged[j].Get() && under.Find(submerged[j])==-1)
            c->OnPlayerResurface.FireOutput(submerged[j],this);
    }
	submerged.Swap( under );
	wet.Swap( now );
}
#endif
