#include "cbase.h"
#include "env_procedural_sky.h"
#include "LogicDayNightCycleManager.h"
#include "map_environment_shared.h"

#include "tier0/memdbgon.h"

using namespace MapEnvironment;

extern ConVar sv_procedural_sky_enabled;

LINK_ENTITY_TO_CLASS( env_procedural_sky, CEnvProceduralSky );

BEGIN_DATADESC( CEnvProceduralSky )
	DEFINE_KEYFIELD( m_bEnabled, FIELD_BOOLEAN, "enabled" ),
	DEFINE_FIELD( m_bRenderEnabled, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bProfileReady, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flProfileStart, FIELD_TIME ),
	DEFINE_FIELD( m_flProfileDuration, FIELD_FLOAT ),
	DEFINE_AUTO_ARRAY( m_flProfileFrom, FIELD_FLOAT ),
	DEFINE_AUTO_ARRAY( m_flProfileTo, FIELD_FLOAT ),
	DEFINE_THINKFUNC( AtmosphereThink ),
	DEFINE_KEYFIELD( m_bUseEnvironmentPreset, FIELD_BOOLEAN, "useenvironmentpreset" ),
	DEFINE_KEYFIELD( m_nDefaultPreset, FIELD_INTEGER, "defaultpreset" ),
	DEFINE_FIELD( m_nPreset, FIELD_INTEGER ),
	DEFINE_KEYFIELD( m_nPresetDay, FIELD_INTEGER, "preset_day" ),
	DEFINE_KEYFIELD( m_nPresetNoon, FIELD_INTEGER, "preset_noon" ),
	DEFINE_KEYFIELD( m_nPresetNight, FIELD_INTEGER, "preset_night" ),
	DEFINE_KEYFIELD( m_nPresetRain, FIELD_INTEGER, "preset_rain" ),
	DEFINE_KEYFIELD( m_nPresetDawn, FIELD_INTEGER, "preset_dawn" ),
	DEFINE_KEYFIELD( m_nPresetAfternoon, FIELD_INTEGER, "preset_afternoon" ),
	DEFINE_KEYFIELD( m_nPresetSunset, FIELD_INTEGER, "preset_sunset" ),
	DEFINE_KEYFIELD( m_nPresetDusk, FIELD_INTEGER, "preset_dusk" ),
	DEFINE_KEYFIELD( m_nCloudType, FIELD_INTEGER, "cloudtype" ),
	DEFINE_KEYFIELD( m_nQuality, FIELD_INTEGER, "quality" ),
	DEFINE_KEYFIELD( m_flAtmosphereIntensity, FIELD_FLOAT, "atmosphereintensity" ),
	DEFINE_KEYFIELD( m_flTurbidity, FIELD_FLOAT, "turbidity" ),
	DEFINE_KEYFIELD( m_flRayleigh, FIELD_FLOAT, "rayleigh" ),
	DEFINE_KEYFIELD( m_flMie, FIELD_FLOAT, "mie" ),
	DEFINE_KEYFIELD( m_flMieG, FIELD_FLOAT, "mieg" ),
	DEFINE_KEYFIELD( m_flGroundAlbedo, FIELD_FLOAT, "groundalbedo" ),
	DEFINE_KEYFIELD( m_flCloudCoverageTop, FIELD_FLOAT, "cloudcoveragetop" ),
	DEFINE_KEYFIELD( m_flCloudCoverageMiddle, FIELD_FLOAT, "cloudcoveragemiddle" ),
	DEFINE_KEYFIELD( m_flCloudCoverageBottom, FIELD_FLOAT, "cloudcoveragebottom" ),
	DEFINE_KEYFIELD( m_flCloudDensity, FIELD_FLOAT, "clouddensity" ),
	DEFINE_KEYFIELD( m_flCloudSize, FIELD_FLOAT, "cloudsize" ),
	DEFINE_KEYFIELD( m_flDetailScale, FIELD_FLOAT, "detailscale" ),
	DEFINE_KEYFIELD( m_flCloudThickness, FIELD_FLOAT, "cloudthickness" ),
	DEFINE_KEYFIELD( m_flCloudHeight, FIELD_FLOAT, "cloudheight" ),
	DEFINE_KEYFIELD( m_flPrecipitation, FIELD_FLOAT, "precipitation" ),
	DEFINE_KEYFIELD( m_flWindSpeed, FIELD_FLOAT, "windspeed" ),
	DEFINE_KEYFIELD( m_flWindDirection, FIELD_FLOAT, "winddirection" ),
	DEFINE_KEYFIELD( m_flRisingFactor, FIELD_FLOAT, "risingfactor" ),
	DEFINE_KEYFIELD( m_flShadingPercent, FIELD_FLOAT, "shadingpercent" ),
	DEFINE_KEYFIELD( m_flEdgeDarken, FIELD_FLOAT, "edgedarken" ),
	DEFINE_KEYFIELD( m_flCloudBrightness, FIELD_FLOAT, "cloudbrightness" ),
	DEFINE_KEYFIELD( m_flSunPitch, FIELD_FLOAT, "sunpitch" ),
	DEFINE_KEYFIELD( m_flSunYaw, FIELD_FLOAT, "sunyaw" ),
	DEFINE_KEYFIELD( m_flSunSize, FIELD_FLOAT, "sunsize" ),
	DEFINE_KEYFIELD( m_flMoonSize, FIELD_FLOAT, "moonsize" ),
	DEFINE_KEYFIELD( m_flStarIntensity, FIELD_FLOAT, "starintensity" ),
	DEFINE_KEYFIELD( m_flMoonPhase, FIELD_FLOAT, "moonphase" ),
	DEFINE_KEYFIELD( m_flTransitionTime, FIELD_FLOAT, "transitiontime" ),
	DEFINE_KEYFIELD( m_vecSunColor, FIELD_VECTOR, "suncolor" ),
	DEFINE_KEYFIELD( m_vecAmbientColor, FIELD_VECTOR, "ambientcolor" ),
	DEFINE_KEYFIELD( m_flSunAlpha, FIELD_FLOAT, "sunalpha" ),
	DEFINE_KEYFIELD( m_flMoonAlpha, FIELD_FLOAT, "moonalpha" ),
	DEFINE_KEYFIELD( m_vecMoonColor, FIELD_VECTOR, "mooncolor" ),
	DEFINE_KEYFIELD( m_vecColorBias, FIELD_VECTOR, "colorbias" ),
	DEFINE_KEYFIELD( m_vecMieDirection, FIELD_VECTOR, "miedirection" ),
	DEFINE_FIELD( m_flManagerTransitionTime, FIELD_FLOAT ),

	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetPreset", InputSetPreset ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPresetName", InputSetPresetName ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetEnvironmentPreset", InputSetEnvironmentPreset ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetUseEnvironmentPreset", InputSetUseEnvironmentPreset ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetCloudType", InputSetCloudType ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetQuality", InputSetQuality ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetAtmosphereIntensity", InputSetAtmosphereIntensity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTurbidity", InputSetTurbidity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetRayleigh", InputSetRayleigh ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMie", InputSetMie ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMieG", InputSetMieG ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetGroundAlbedo", InputSetGroundAlbedo ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudCoverageTop", InputSetCloudCoverageTop ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudCoverageMiddle", InputSetCloudCoverageMiddle ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudCoverageBottom", InputSetCloudCoverageBottom ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudDensity", InputSetCloudDensity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudSize", InputSetCloudSize ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetDetailScale", InputSetDetailScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudThickness", InputSetCloudThickness ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudHeight", InputSetCloudHeight ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPrecipitation", InputSetPrecipitation ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWindSpeed", InputSetWindSpeed ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetWindDirection", InputSetWindDirection ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetRisingFactor", InputSetRisingFactor ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetShadingPercent", InputSetShadingPercent ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetEdgeDarken", InputSetEdgeDarken ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetCloudBrightness", InputSetCloudBrightness ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSunPitch", InputSetSunPitch ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSunYaw", InputSetSunYaw ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSunSize", InputSetSunSize ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMoonSize", InputSetMoonSize ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetStarIntensity", InputSetStarIntensity ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMoonPhase", InputSetMoonPhase ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTransitionTime", InputSetTransitionTime ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetSunColor", InputSetSunColor ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetAmbientColor", InputSetAmbientColor ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetSunAlpha", InputSetSunAlpha ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMoonAlpha", InputSetMoonAlpha ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetMoonColor", InputSetMoonColor ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetColorBias", InputSetColorBias ),
	DEFINE_INPUTFUNC( FIELD_VECTOR, "SetMieDirection", InputSetMieDirection ),

	DEFINE_OUTPUT( m_onEnabled, "OnEnabled" ),
	DEFINE_OUTPUT( m_onDisabled, "OnDisabled" ),
	DEFINE_OUTPUT( m_onPresetChanged, "OnPresetChanged" ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( CEnvProceduralSky, DT_EnvProceduralSky )
	SendPropBool( SENDINFO( m_bEnabled ) ),
	SendPropBool( SENDINFO( m_bRenderEnabled ) ),
	SendPropBool( SENDINFO( m_bProfileReady ) ),
	SendPropFloat( SENDINFO( m_flProfileStart ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flProfileDuration ), 0, SPROP_NOSCALE ),
	SendPropArray3( SENDINFO_ARRAY3( m_flProfileFrom ), SendPropFloat( SENDINFO_ARRAY( m_flProfileFrom ), 0, SPROP_NOSCALE ) ),
	SendPropArray3( SENDINFO_ARRAY3( m_flProfileTo ), SendPropFloat( SENDINFO_ARRAY( m_flProfileTo ), 0, SPROP_NOSCALE ) ),
	SendPropBool( SENDINFO( m_bUseEnvironmentPreset ) ),
	SendPropInt( SENDINFO( m_nPreset ), 5, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nPresetDay ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetNoon ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetNight ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetRain ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetDawn ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetAfternoon ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetSunset ), 6, 0 ),
	SendPropInt( SENDINFO( m_nPresetDusk ), 6, 0 ),
	SendPropInt( SENDINFO( m_nCloudType ), 4, 0 ),
	SendPropInt( SENDINFO( m_nQuality ), 4, 0 ),
	SendPropFloat( SENDINFO( m_flAtmosphereIntensity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flTurbidity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flRayleigh ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flMie ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flMieG ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flGroundAlbedo ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudCoverageTop ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudCoverageMiddle ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudCoverageBottom ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudDensity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudSize ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flDetailScale ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudThickness ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudHeight ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flPrecipitation ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flWindSpeed ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flWindDirection ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flRisingFactor ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flShadingPercent ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flEdgeDarken ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flCloudBrightness ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flSunPitch ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flSunYaw ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flSunSize ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flMoonSize ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flStarIntensity ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flMoonPhase ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flTransitionTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flManagerTransitionTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flSunAlpha ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flMoonAlpha ), 0, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_vecSunColor ), -1, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_vecAmbientColor ), -1, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_vecMoonColor ), -1, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_vecColorBias ), -1, SPROP_NOSCALE ),
	SendPropVector( SENDINFO( m_vecMieDirection ), -1, SPROP_NOSCALE ),
END_SEND_TABLE()

CEnvProceduralSky::CEnvProceduralSky()
{
	m_bEnabled = true;
	m_bRenderEnabled = false;
	m_bProfileReady = false;
	m_flProfileStart = m_flProfileDuration = 0.0f;
	for ( int i = 0; i < PROCEDURAL_SKY_PROFILE_COMPONENTS; ++i )
	{
		m_flProfileFrom.m_Value[i] = 0.0f;
		m_flProfileTo.m_Value[i] = 0.0f;
	}
	m_bUseEnvironmentPreset = true;
	m_nPreset = PROCEDURAL_SKY_CLEAR;
	m_nPresetDay = m_nPresetNoon = m_nPresetNight = m_nPresetRain = -1;
	m_nPresetDawn = m_nPresetAfternoon = m_nPresetSunset = m_nPresetDusk = -1;
	m_nCloudType = PROCEDURAL_SKY_CLOUDTYPE_DEFAULT;
	m_nQuality = PROCEDURAL_SKY_QUALITY_DEFAULT;
	m_flAtmosphereIntensity = m_flTurbidity = m_flRayleigh = m_flMie = m_flMieG = -1.0f;
	m_flGroundAlbedo = m_flCloudCoverageTop = m_flCloudCoverageMiddle = m_flCloudCoverageBottom = -1.0f;
	m_flCloudDensity = m_flCloudSize = m_flDetailScale = m_flCloudThickness = m_flCloudHeight = -1.0f;
	m_flPrecipitation = -1.0f;
	m_flWindSpeed = m_flWindDirection = m_flRisingFactor = m_flShadingPercent = -1.0f;
	m_flEdgeDarken = m_flCloudBrightness = m_flSunPitch = m_flSunYaw = -1.0f;
	m_flSunSize = m_flMoonSize = m_flStarIntensity = m_flMoonPhase = m_flTransitionTime = -1.0f;
	m_flManagerTransitionTime = m_flSunAlpha = m_flMoonAlpha = -1.0f;
	m_vecSunColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecAmbientColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecMoonColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecColorBias.Init( -1.0f, -1.0f, -1.0f );
	m_vecMieDirection.Init( 0.0f, 0.0f, 0.0f );
	m_nDefaultPreset = PROCEDURAL_SKY_CLEAR;
}

void CEnvProceduralSky::Spawn()
{
	BaseClass::Spawn();
	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );
	AddEffects( EF_NODRAW );
	if ( m_nDefaultPreset < 0 || m_nDefaultPreset >= PROCEDURAL_SKY_PRESET_COUNT )
		m_nDefaultPreset = PROCEDURAL_SKY_CLEAR;
	if ( m_flPrecipitation >= 0.0f )
		m_flPrecipitation = MAX( 0.0f, MIN( 1.0f, m_flPrecipitation ) );
	// Keep the authored enable state independent of the global master switch.
	m_nPreset = m_nDefaultPreset;
	SetThink( &CEnvProceduralSky::AtmosphereThink );
	SetNextThink( gpGlobals->curtime + TICK_INTERVAL );
}

void CEnvProceduralSky::OnRestore()
{
	BaseClass::OnRestore();
	SetThink( &CEnvProceduralSky::AtmosphereThink );
	SetNextThink( gpGlobals->curtime + TICK_INTERVAL );
}

int CEnvProceduralSky::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

bool CEnvProceduralSky::IsActive() const
{
	return m_bEnabled && sv_procedural_sky_enabled.GetBool();
}

void CEnvProceduralSky::AtmosphereThink()
{
	LogicDayNightCycleManager *manager = static_cast<LogicDayNightCycleManager *>(
		gEntList.FindEntityByClassname( NULL, "logic_daynightcycle_manager" ) );
	const bool selected = !manager || manager->FindProceduralSky() == this;
	m_bRenderEnabled = selected && IsActive();

	float target[PROCEDURAL_SKY_PROFILE_COMPONENTS];
	PackProceduralSkyProfile( BuildMapProceduralSkyProfile( this, m_nPreset.Get() ), target );
	bool changed = !m_bProfileReady;
	for ( int i = 0; !changed && i < PROCEDURAL_SKY_PROFILE_COMPONENTS; ++i )
		changed = target[i] != m_flProfileTo[i];

	if ( changed )
	{
		float previous[PROCEDURAL_SKY_PROFILE_COMPONENTS];
		const float now = gpGlobals->curtime;
		if ( m_bProfileReady )
		{
			const float duration = m_flProfileDuration.Get();
			const float t = duration > 0.001f ? clamp( ( now - m_flProfileStart.Get() ) / duration, 0.0f, 1.0f ) : 1.0f;
			PackProceduralSkyProfile( LerpProceduralSkyProfile(
				UnpackProceduralSkyProfile( m_flProfileFrom.Base() ),
				UnpackProceduralSkyProfile( m_flProfileTo.Base() ), t ), previous );
		}
		else
		{
			for ( int i = 0; i < PROCEDURAL_SKY_PROFILE_COMPONENTS; ++i )
				previous[i] = target[i];
		}
		const float requested = m_flTransitionTime >= 0.0f ? m_flTransitionTime.Get() : m_flManagerTransitionTime.Get();
		m_flProfileStart = now;
		m_flProfileDuration = m_bProfileReady ? ( requested >= 0.0f ? clamp( requested, 0.0f, 60.0f ) : 4.0f ) : 0.0f;
		for ( int i = 0; i < PROCEDURAL_SKY_PROFILE_COMPONENTS; ++i )
		{
			m_flProfileFrom.Set( i, previous[i] );
			m_flProfileTo.Set( i, target[i] );
		}
		m_bProfileReady = true;
	}

	// Only changed endpoints are replicated. No per-frame profile transmission.
	SetNextThink( gpGlobals->curtime + 0.05f );
}

void CEnvProceduralSky::ApplyEnvironmentPreset( int environmentPreset )
{
	if ( !m_bUseEnvironmentPreset )
		return;

	int selectedPreset = m_nDefaultPreset;
	switch ( environmentPreset )
	{
	case Day: selectedPreset = m_nPresetDay; break;
	case Noon: selectedPreset = m_nPresetNoon; break;
	case Night: selectedPreset = m_nPresetNight; break;
	case Rain: selectedPreset = m_nPresetRain; break;
	case Dawn: selectedPreset = m_nPresetDawn; break;
	case Afternoon: selectedPreset = m_nPresetAfternoon; break;
	case Sunset: selectedPreset = m_nPresetSunset; break;
	case Dusk: selectedPreset = m_nPresetDusk; break;
	default: break;
	}
	if ( selectedPreset < 0 || selectedPreset >= PROCEDURAL_SKY_PRESET_COUNT )
		selectedPreset = m_nDefaultPreset;
	if ( selectedPreset < 0 || selectedPreset >= PROCEDURAL_SKY_PRESET_COUNT )
		selectedPreset = PROCEDURAL_SKY_CLEAR;
	if ( m_nPreset != selectedPreset )
	{
		m_nPreset = selectedPreset;
		m_onPresetChanged.Set( m_nPreset, this, this );
	}
}

void CEnvProceduralSky::ReapplyDayNightManager( CBaseEntity *activator )
{
	CBaseEntity *manager = NULL;
	while ( ( manager = gEntList.FindEntityByClassname( manager, "logic_daynightcycle_manager" ) ) != NULL )
	{
		variant_t emptyValue;
		manager->AcceptInput( "RefreshEnvironment", activator ? activator : this, this, emptyValue, 0 );
		return;
	}
}

void CEnvProceduralSky::InputEnable( inputdata_t &input )
{
	m_bEnabled = true;
	sv_procedural_sky_enabled.SetValue( 1 );
	ReapplyDayNightManager( input.pActivator );
	m_onEnabled.FireOutput( input.pActivator, this );
}

void CEnvProceduralSky::InputDisable( inputdata_t &input )
{
	m_bEnabled = false;
	sv_procedural_sky_enabled.SetValue( 0 );
	ReapplyDayNightManager( input.pActivator );
	m_onDisabled.FireOutput( input.pActivator, this );
}

void CEnvProceduralSky::InputSetPreset( inputdata_t &input )
{
	const int preset = input.value.Int();
	if ( preset < 0 || preset >= PROCEDURAL_SKY_PRESET_COUNT )
		return;
	m_nPreset = preset;
	m_onPresetChanged.Set( m_nPreset, input.pActivator, this );
}

void CEnvProceduralSky::InputSetPresetName( inputdata_t &input )
{
	const int preset = ProceduralSkyPresetFromName( input.value.String() );
	if ( preset >= 0 )
	{
		m_nPreset = preset;
		m_onPresetChanged.Set( m_nPreset, input.pActivator, this );
	}
}

void CEnvProceduralSky::InputSetEnvironmentPreset( inputdata_t &input )
{
	ApplyEnvironmentPreset( input.value.Int() );
}

void CEnvProceduralSky::InputSetUseEnvironmentPreset( inputdata_t &input )
{
	m_bUseEnvironmentPreset = input.value.Int() != 0;
	ReapplyDayNightManager( input.pActivator );
}

void CEnvProceduralSky::InputSetCloudType( inputdata_t &input )
{
	const int value = input.value.Int();
	m_nCloudType = value >= PROCEDURAL_SKY_CLOUDTYPE_DEFAULT && value < PROCEDURAL_SKY_CLOUDTYPE_COUNT ? value : PROCEDURAL_SKY_CLOUDTYPE_DEFAULT;
}

void CEnvProceduralSky::InputSetQuality( inputdata_t &input )
{
	const int value = input.value.Int();
	m_nQuality = value >= PROCEDURAL_SKY_QUALITY_DEFAULT && value < PROCEDURAL_SKY_QUALITY_COUNT ? value : PROCEDURAL_SKY_QUALITY_DEFAULT;
}

#define DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( method, member ) \
	void CEnvProceduralSky::method( inputdata_t &input ) \
	{ \
		member = MAX( -1.0f, input.value.Float() ); \
	}

DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetAtmosphereIntensity, m_flAtmosphereIntensity )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetTurbidity, m_flTurbidity )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetRayleigh, m_flRayleigh )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetMie, m_flMie )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetMieG, m_flMieG )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetGroundAlbedo, m_flGroundAlbedo )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudCoverageTop, m_flCloudCoverageTop )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudCoverageMiddle, m_flCloudCoverageMiddle )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudCoverageBottom, m_flCloudCoverageBottom )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudDensity, m_flCloudDensity )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudSize, m_flCloudSize )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetDetailScale, m_flDetailScale )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudThickness, m_flCloudThickness )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudHeight, m_flCloudHeight )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetWindSpeed, m_flWindSpeed )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetWindDirection, m_flWindDirection )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetRisingFactor, m_flRisingFactor )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetShadingPercent, m_flShadingPercent )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetEdgeDarken, m_flEdgeDarken )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetCloudBrightness, m_flCloudBrightness )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetSunPitch, m_flSunPitch )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetSunYaw, m_flSunYaw )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetSunSize, m_flSunSize )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetMoonSize, m_flMoonSize )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetStarIntensity, m_flStarIntensity )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetMoonPhase, m_flMoonPhase )
DEFINE_PROCEDURAL_SKY_FLOAT_INPUT( InputSetTransitionTime, m_flTransitionTime )

#undef DEFINE_PROCEDURAL_SKY_FLOAT_INPUT

void CEnvProceduralSky::SetPrecipitation( float precipitation )
{
	m_flPrecipitation = precipitation < 0.0f ? -1.0f : MAX( 0.0f, MIN( 1.0f, precipitation ) );
}

void CEnvProceduralSky::SetManagerTransitionTime( float transitionTime )
{
	if ( !IsFinite( transitionTime ) )
		return;
	m_flManagerTransitionTime = transitionTime < 0.0f ? -1.0f : MAX( 0.0f, MIN( 60.0f, transitionTime ) );
}

void CEnvProceduralSky::InputSetPrecipitation( inputdata_t &input )
{
	SetPrecipitation( input.value.Float() );
}

void CEnvProceduralSky::InputSetSunColor( inputdata_t &input )
{
	Vector color;
	input.value.Vector3D( color );
	m_vecSunColor = color;
}

void CEnvProceduralSky::InputSetAmbientColor( inputdata_t &input )
{
	Vector color;
	input.value.Vector3D( color );
	m_vecAmbientColor = color;
}

void CEnvProceduralSky::InputSetSunAlpha( inputdata_t &input )
{
	const float value = input.value.Float();
	m_flSunAlpha = value < 0.0f ? -1.0f : MAX( 0.0f, MIN( 1.0f, value ) );
}

void CEnvProceduralSky::InputSetMoonAlpha( inputdata_t &input )
{
	const float value = input.value.Float();
	m_flMoonAlpha = value < 0.0f ? -1.0f : MAX( 0.0f, MIN( 1.0f, value ) );
}

void CEnvProceduralSky::InputSetMoonColor( inputdata_t &input )
{
	input.value.Vector3D( m_vecMoonColor.GetForModify() );
}

void CEnvProceduralSky::InputSetColorBias( inputdata_t &input )
{
	input.value.Vector3D( m_vecColorBias.GetForModify() );
}

void CEnvProceduralSky::InputSetMieDirection( inputdata_t &input )
{
	Vector direction;
	input.value.Vector3D( direction );
	if ( direction.LengthSqr() > 0.0001f )
		VectorNormalize( direction );
	else
		direction.Init( 0.0f, 0.0f, 0.0f );
	m_vecMieDirection = direction;
}
