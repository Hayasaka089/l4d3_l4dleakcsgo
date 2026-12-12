#include "cbase.h"
#include "LogicDayNightCycleManager.h"
#include "env_procedural_sky.h"
#include "fogcontroller.h"
#include "skycamera.h"
#include "lights.h"
#include "gamestringpool.h"
#include "tier1/fmtstr.h"
#include "variant_t.h"

// memdbgon must be the last include file in a .cpp file.
#include "tier0/memdbgon.h"

using namespace MapEnvironment;

extern ConVar sv_environment_cubemap_set;
extern ConVar sv_environment_baked_light;

static ConVar sv_environment_preset( "sv_environment_preset", "0", FCVAR_RELEASE,
	"Requested map environment: 0 default, 1 random, 2 day, 3 noon, 4 night, 5 rain, 6 dawn, 7 afternoon, 8 sunset, 9 dusk.",
	true, Default, true, PresetLimit - 1 );

LINK_ENTITY_TO_CLASS( logic_daynightcycle_manager, LogicDayNightCycleManager );

BEGIN_DATADESC( LogicDayNightCycleManager )
	DEFINE_KEYFIELD( m_allowPlayerSelection, FIELD_BOOLEAN, "allowplayerselection" ),
	DEFINE_KEYFIELD( m_presetMask, FIELD_INTEGER, "presetmask" ),
	DEFINE_KEYFIELD( m_weatherPresetMask, FIELD_INTEGER, "weatherpresetmask" ),
	DEFINE_KEYFIELD( m_defaultPreset, FIELD_INTEGER, "defaultpreset" ),
	DEFINE_KEYFIELD( m_defaultSkyCamera, FIELD_STRING, "sky_camera_default" ),
	DEFINE_KEYFIELD( m_skyCameras[0], FIELD_STRING, "sky_camera_day" ),
	DEFINE_KEYFIELD( m_skyCameras[1], FIELD_STRING, "sky_camera_noon" ),
	DEFINE_KEYFIELD( m_skyCameras[2], FIELD_STRING, "sky_camera_night" ),
	DEFINE_KEYFIELD( m_skyCameras[3], FIELD_STRING, "sky_camera_rain" ),
	DEFINE_KEYFIELD( m_skyCameras[4], FIELD_STRING, "sky_camera_dawn" ),
	DEFINE_KEYFIELD( m_skyCameras[5], FIELD_STRING, "sky_camera_afternoon" ),
	DEFINE_KEYFIELD( m_skyCameras[6], FIELD_STRING, "sky_camera_sunset" ),
	DEFINE_KEYFIELD( m_skyCameras[7], FIELD_STRING, "sky_camera_dusk" ),
	DEFINE_KEYFIELD( m_defaultFog, FIELD_STRING, "fog_default" ),
	DEFINE_KEYFIELD( m_fogNames[0], FIELD_STRING, "fog_day" ),
	DEFINE_KEYFIELD( m_fogNames[1], FIELD_STRING, "fog_noon" ),
	DEFINE_KEYFIELD( m_fogNames[2], FIELD_STRING, "fog_night" ),
	DEFINE_KEYFIELD( m_fogNames[3], FIELD_STRING, "fog_rain" ),
	DEFINE_KEYFIELD( m_fogNames[4], FIELD_STRING, "fog_dawn" ),
	DEFINE_KEYFIELD( m_fogNames[5], FIELD_STRING, "fog_afternoon" ),
	DEFINE_KEYFIELD( m_fogNames[6], FIELD_STRING, "fog_sunset" ),
	DEFINE_KEYFIELD( m_fogNames[7], FIELD_STRING, "fog_dusk" ),
	DEFINE_KEYFIELD( m_sunName, FIELD_STRING, "sun" ),
	DEFINE_KEYFIELD( m_rainName, FIELD_STRING, "precipitation" ),
	DEFINE_KEYFIELD( m_proceduralSkyName, FIELD_STRING, "proceduralsky" ),
	DEFINE_KEYFIELD( m_flTransitionTime, FIELD_FLOAT, "transitiontime" ),
	DEFINE_FIELD( m_initialized, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_activePreset, FIELD_INTEGER ),
	DEFINE_FIELD( m_rainMode, FIELD_INTEGER ),
	DEFINE_FIELD( m_originalSky, FIELD_STRING ),
	DEFINE_KEYFIELD( m_skies[0], FIELD_STRING, "sky_day" ),
	DEFINE_KEYFIELD( m_skies[1], FIELD_STRING, "sky_noon" ),
	DEFINE_KEYFIELD( m_skies[2], FIELD_STRING, "sky_night" ),
	DEFINE_KEYFIELD( m_skies[3], FIELD_STRING, "sky_rain" ),
	DEFINE_KEYFIELD( m_skies[4], FIELD_STRING, "sky_dawn" ),
	DEFINE_KEYFIELD( m_skies[5], FIELD_STRING, "sky_afternoon" ),
	DEFINE_KEYFIELD( m_skies[6], FIELD_STRING, "sky_sunset" ),
	DEFINE_KEYFIELD( m_skies[7], FIELD_STRING, "sky_dusk" ),
	DEFINE_KEYFIELD( m_sunAngles[0], FIELD_STRING, "angles_day" ),
	DEFINE_KEYFIELD( m_sunAngles[1], FIELD_STRING, "angles_noon" ),
	DEFINE_KEYFIELD( m_sunAngles[2], FIELD_STRING, "angles_night" ),
	DEFINE_KEYFIELD( m_sunAngles[3], FIELD_STRING, "angles_rain" ),
	DEFINE_KEYFIELD( m_sunAngles[4], FIELD_STRING, "angles_dawn" ),
	DEFINE_KEYFIELD( m_sunAngles[5], FIELD_STRING, "angles_afternoon" ),
	DEFINE_KEYFIELD( m_sunAngles[6], FIELD_STRING, "angles_sunset" ),
	DEFINE_KEYFIELD( m_sunAngles[7], FIELD_STRING, "angles_dusk" ),
	DEFINE_KEYFIELD( m_sunColors[0], FIELD_STRING, "light_day" ),
	DEFINE_KEYFIELD( m_sunColors[1], FIELD_STRING, "light_noon" ),
	DEFINE_KEYFIELD( m_sunColors[2], FIELD_STRING, "light_night" ),
	DEFINE_KEYFIELD( m_sunColors[3], FIELD_STRING, "light_rain" ),
	DEFINE_KEYFIELD( m_sunColors[4], FIELD_STRING, "light_dawn" ),
	DEFINE_KEYFIELD( m_sunColors[5], FIELD_STRING, "light_afternoon" ),
	DEFINE_KEYFIELD( m_sunColors[6], FIELD_STRING, "light_sunset" ),
	DEFINE_KEYFIELD( m_sunColors[7], FIELD_STRING, "light_dusk" ),
		DEFINE_KEYFIELD( m_bakedLights[0], FIELD_STRING, "bakedlight_day" ),
	DEFINE_KEYFIELD( m_bakedLights[1], FIELD_STRING, "bakedlight_noon" ),
	DEFINE_KEYFIELD( m_bakedLights[2], FIELD_STRING, "bakedlight_night" ),
	DEFINE_KEYFIELD( m_bakedLights[3], FIELD_STRING, "bakedlight_rain" ),
	DEFINE_KEYFIELD( m_bakedLights[4], FIELD_STRING, "bakedlight_dawn" ),
	DEFINE_KEYFIELD( m_bakedLights[5], FIELD_STRING, "bakedlight_afternoon" ),
	DEFINE_KEYFIELD( m_bakedLights[6], FIELD_STRING, "bakedlight_sunset" ),
	DEFINE_KEYFIELD( m_bakedLights[7], FIELD_STRING, "bakedlight_dusk" ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetRGB", InputSetRGB ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetLight", InputSetLight ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetBakedLight", InputSetBakedLight ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ResetBakedLight", InputResetBakedLight ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetPreset", InputSetPreset ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTransitionTime", InputSetTransitionTime ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPresetName", InputSetPresetName ),
	DEFINE_INPUTFUNC( FIELD_VOID, "NextTimeOfDay", InputNextTimeOfDay ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PreviousTimeOfDay", InputPreviousTimeOfDay ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ReportEnvironment", InputReportEnvironment ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnableRain", InputEnableRain ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisableRain", InputDisableRain ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FollowPresetRain", InputFollowPresetRain ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ApplySessionPreset", InputApplySessionPreset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "RefreshEnvironment", InputRefreshEnvironment ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetDefault", InputSetDefault ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetRandom", InputSetRandom ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetDay", InputSetDay ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetNoon", InputSetNoon ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetNight", InputSetNight ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetRain", InputSetRain ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetDawn", InputSetDawn ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetAfternoon", InputSetAfternoon ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetSunset", InputSetSunset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SetDusk", InputSetDusk ),
	DEFINE_OUTPUT( m_onDefault, "OnDefault" ),
	DEFINE_OUTPUT( m_onDay, "OnDay" ),
	DEFINE_OUTPUT( m_onNoon, "OnNoon" ),
	DEFINE_OUTPUT( m_onNight, "OnNight" ),
	DEFINE_OUTPUT( m_onRain, "OnRain" ),
	DEFINE_OUTPUT( m_onDawn, "OnDawn" ),
	DEFINE_OUTPUT( m_onAfternoon, "OnAfternoon" ),
	DEFINE_OUTPUT( m_onSunset, "OnSunset" ),
	DEFINE_OUTPUT( m_onDusk, "OnDusk" ),
	DEFINE_OUTPUT( m_onRainStart, "OnRainStart" ),
	DEFINE_OUTPUT( m_onRainEnd, "OnRainEnd" ),
	DEFINE_OUTPUT( m_onPresetChanged, "OnPresetChanged" ),
	DEFINE_OUTPUT( m_onSelectionChanged, "OnSelectionChanged" ),
	DEFINE_OUTPUT( m_onSelectionReported, "OnSelectionReported" ),
	DEFINE_OUTPUT( m_onPresetReported, "OnPresetReported" ),
	DEFINE_OUTPUT( m_onRainReported, "OnRainReported" ),
END_DATADESC()

LogicDayNightCycleManager::LogicDayNightCycleManager()
	: m_allowPlayerSelection( true ), m_initialized( false ), m_presetMask( ClearPresets ), m_weatherPresetMask( 0 ),
	  m_defaultPreset( Default ), m_activePreset( Default ), m_rainMode( PresetRain ),
	  m_sunName( NULL_STRING ), m_rainName( NULL_STRING ), m_proceduralSkyName( NULL_STRING ), m_flTransitionTime( 4.0f ),
	  m_originalSky( NULL_STRING ), m_defaultFog( NULL_STRING ),
	  m_defaultSkyCamera( NULL_STRING )
{
	for ( int i = 0; i < PresetCount; ++i )
		m_skyCameras[i] = m_skies[i] = m_sunAngles[i] = m_sunColors[i] = m_fogNames[i] = m_bakedLights[i] = NULL_STRING;
}

int LogicDayNightCycleManager::GetPresetMask() const
{
	// An authored procedural sky does not need eight legacy skybox names.
	// Keep its selections valid even while the experimental renderer is disabled.
	const bool hasProceduralSky = FindProceduralSky() != NULL;
	int mask = 0;
	for ( int preset = Day; preset < PresetLimit; ++preset )
		if ( ( m_presetMask & PresetBit( preset ) ) && ( hasProceduralSky || IsSkyName( STRING( m_skies[preset - Day] ) ) ) )
			mask |= PresetBit( preset );
	return mask;
}

void LogicDayNightCycleManager::Precache()
{
	BaseClass::Precache();
	// Only precache real legacy textures; empty procedural-only names are valid.
	const int mask = m_presetMask;
	const char *faces[] = { "rt", "bk", "lf", "ft", "up", "dn" };
	for ( int preset = Day; preset < PresetLimit; ++preset )
	{
		if ( !( mask & PresetBit( preset ) ) || !IsSkyName( STRING( m_skies[preset - Day] ) ) )
			continue;
		for ( int face = 0; face < ARRAYSIZE( faces ); ++face )
			PrecacheMaterial( CFmtStr( "skybox/%s%s", STRING( m_skies[preset - Day] ), faces[face] ) );
	}
}

void LogicDayNightCycleManager::Spawn()
{
	BaseClass::Spawn();
	if ( !IsFinite( m_flTransitionTime ) )
		m_flTransitionTime = 4.0f;
	m_flTransitionTime = MAX( 0.0f, MIN( 60.0f, m_flTransitionTime ) );
	Precache();
}

void LogicDayNightCycleManager::Activate()
{
	BaseClass::Activate();
	if ( m_initialized || gEntList.FindEntityByClassname( NULL, "logic_daynightcycle_manager" ) != this )
		return;

	ConVarRef sky( "sv_skyname", true );
	if ( sky.IsValid() )
		m_originalSky = AllocPooledString( sky.GetString() );
	ApplySessionPreset( this );
}

void LogicDayNightCycleManager::ApplySessionPreset( CBaseEntity *activator )
{
	int preset = m_allowPlayerSelection ? sv_environment_preset.GetInt() : Default;
	if ( !CanSelect( GetPresetMask(), preset ) )
		preset = Default;
	ApplyPreset( preset, activator );
}

void LogicDayNightCycleManager::OnRestore()
{
	BaseClass::OnRestore();
	if ( m_initialized )
	{
		const int visualPreset = GetVisualPreset();
		sv_environment_cubemap_set.SetValue( visualPreset );
		SetSky( PresetBit( visualPreset ) ? m_skies[visualPreset - Day] : m_originalSky );
		SetSkyCamera( visualPreset );
		SetFog( visualPreset );
		SetRain( WantsRain(), this );
		// Restore the procedural atmosphere from the manager's authoritative state.
		// Maps with their own precipitation outputs leave m_rainName unset and are untouched.
		if ( CEnvProceduralSky *proceduralSky = FindProceduralSky() )
		{
			proceduralSky->SetManagerTransitionTime( m_flTransitionTime );
			proceduralSky->ApplyEnvironmentPreset( visualPreset );
			if ( m_rainName != NULL_STRING )
				proceduralSky->SetPrecipitation( WantsRain() ? 1.0f : 0.0f );
		}
	}
}

void LogicDayNightCycleManager::UpdateOnRemove()
{
	if ( m_initialized )
	{
		sv_environment_cubemap_set.SetValue( Default );
		sv_environment_baked_light.SetValue( 0x808080 );
		SetEnvironmentSkyCamera( NULL );
		FogSystem()->SetEnvironmentController( NULL );
	}
	BaseClass::UpdateOnRemove();
}

void LogicDayNightCycleManager::OnRoundRestart()
{
	if ( m_initialized )
		ApplyPreset( m_activePreset, this, true );
}

void LogicDayNightCycleManager::SetSky( string_t name )
{
	CEnvProceduralSky *proceduralSky = FindProceduralSky();
	// The client renderer selects procedural materials via r_procedural_sky_active.
	// Keep a valid replicated legacy sky for clients without the required shaders.
	if ( proceduralSky && !IsSkyName( STRING( name ) ) )
		name = m_originalSky;

	ConVarRef sky( "sv_skyname", true );
	if ( sky.IsValid() && IsSkyName( STRING( name ) ) && Q_stricmp( sky.GetString(), STRING( name ) ) )
		sky.SetValue( STRING( name ) );
}

CEnvProceduralSky *LogicDayNightCycleManager::FindProceduralSky() const
{
	if ( m_proceduralSkyName == NULL_STRING || !STRING( m_proceduralSkyName )[0] )
	{
		CBaseEntity *entity = NULL;
		while ( ( entity = gEntList.FindEntityByClassname( entity, "env_procedural_sky" ) ) != NULL )
			return static_cast<CEnvProceduralSky *>( entity );
		return NULL;
	}

	CBaseEntity *entity = NULL;
	while ( ( entity = gEntList.FindEntityByName( entity, m_proceduralSkyName, const_cast<LogicDayNightCycleManager *>( this ) ) ) != NULL )
		if ( FClassnameIs( entity, "env_procedural_sky" ) )
			return static_cast<CEnvProceduralSky *>( entity );
	return NULL;
}

void LogicDayNightCycleManager::SetSkyCamera( int preset )
{
	const string_t selected = PresetBit( preset ) ? m_skyCameras[preset - Day] : NULL_STRING;
	const string_t names[] = { selected, m_defaultSkyCamera };
	for ( int i = 0; i < ARRAYSIZE( names ); ++i )
	{
		if ( names[i] == NULL_STRING )
			continue;
		CBaseEntity *entity = NULL;
		while ( ( entity = gEntList.FindEntityByName( entity, names[i], this ) ) != NULL )
		{
			if ( FClassnameIs( entity, "sky_camera" ) )
			{
				SetEnvironmentSkyCamera( static_cast<CSkyCamera *>( entity ) );
				return;
			}
		}
	}
	SetEnvironmentSkyCamera( NULL );
}

void LogicDayNightCycleManager::SetFog( int preset )
{
	const string_t presetFog = PresetBit( preset ) ? m_fogNames[preset - Day] : NULL_STRING;
	const string_t names[] = { presetFog, m_defaultFog };
	for ( int i = 0; i < ARRAYSIZE( names ); ++i )
	{
		if ( names[i] == NULL_STRING )
			continue;

		CBaseEntity *entity = NULL;
		while ( ( entity = gEntList.FindEntityByName( entity, names[i], this ) ) != NULL )
		{
			if ( FClassnameIs( entity, "env_fog_controller" ) )
			{
				FogSystem()->SetEnvironmentController( static_cast<CFogController *>( entity ) );
				return;
			}
		}
	}
	FogSystem()->SetEnvironmentController( NULL );
}

void LogicDayNightCycleManager::SetRain( bool enabled, CBaseEntity *activator )
{
	if ( m_rainName == NULL_STRING )
		return;
	variant_t value;
	CBaseEntity *entity = NULL;
	while ( ( entity = gEntList.FindEntityByName( entity, m_rainName, this ) ) != NULL )
		if ( FClassnameIs( entity, "func_precipitation" ) )
			entity->AcceptInput( enabled ? "Enable" : "Disable", activator, this, value, 0 );
}

void LogicDayNightCycleManager::ApplyPreset( int preset, CBaseEntity *activator, bool force )
{
	if ( gEntList.FindEntityByClassname( NULL, "logic_daynightcycle_manager" ) != this ||
	     gEntList.FindEntityByClassname( this, "logic_daynightcycle_manager" ) )
		return;
	CEnvProceduralSky *proceduralSky = FindProceduralSky();
	if ( proceduralSky )
		proceduralSky->SetManagerTransitionTime( m_flTransitionTime );
	// Preserve the legacy lighting gate for maps without a procedural entity.
	if ( !proceduralSky && ( !CLightEnvironmentDynamic::FindForMap( m_sunName ) || !CCascadeLight::HasBakedEnvironment() ) )
		return;

	const int mask = GetPresetMask();
	if ( preset == Default && ( m_defaultPreset == Random || ( mask & PresetBit( m_defaultPreset ) ) ) )
		preset = m_defaultPreset;
	if ( preset == Random )
	{
		int choices[PresetCount];
		int count = 0;
		for ( int candidate = Day; candidate < PresetLimit; ++candidate )
			if ( mask & PresetBit( candidate ) )
				choices[count++] = candidate;
		preset = count ? choices[RandomInt( 0, count - 1 )] : Default;
	}
	if ( preset != Default && !( mask & PresetBit( preset ) ) )
		return;
	if ( !force && m_initialized && preset == m_activePreset )
		return;

	const bool initial = !m_initialized;
	const bool selectionChanged = initial || preset != m_activePreset;
	const int previousVisual = GetVisualPreset();
	const bool wasRaining = !initial && WantsRain();
	m_activePreset = preset;
	m_initialized = true;
	const int visualPreset = GetVisualPreset();
	const bool raining = WantsRain();
	SetRain( raining, activator );
	if ( wasRaining != raining )
		( raining ? m_onRainStart : m_onRainEnd ).FireOutput( activator, this );
	if ( force || initial || visualPreset != previousVisual )
		ApplyEnvironment( visualPreset, activator );
	if ( selectionChanged )
		m_onSelectionChanged.Set( m_activePreset, activator, this );
}

void LogicDayNightCycleManager::ApplyEnvironment( int preset, CBaseEntity *activator )
{
	CLightEnvironmentDynamic *sun = CLightEnvironmentDynamic::FindForMap( m_sunName );
	const bool hasBakedLighting = sun && CCascadeLight::HasBakedEnvironment();
	if ( !hasBakedLighting && !FindProceduralSky() )
		return;
	COutputEvent *output = &m_onDefault;
	if ( preset == Default )
	{
		if ( hasBakedLighting )
			sun->ResetPreset( true, activator );
		SetSky( m_originalSky );
	}
	else
	{
		const int index = preset - Day;
		// RGB * intensity / 255 in linear space; neutral preserves the original bake.
		static const char *const bakedDefaults[] = {
			"255 255 255 255", "255 255 255 255", "120 172 255 105", "172 201 225 175",
			"255 203 173 185", "255 238 213 245", "255 175 120 180", "165 183 255 145"
		};
		COMPILE_TIME_ASSERT( ARRAYSIZE( bakedDefaults ) == PresetCount );
		const char *baked = STRING( m_bakedLights[index] );
		string_t direct = m_sunColors[index];
		if ( preset == Night && ( direct == NULL_STRING || !*STRING( direct ) ) )
			direct = AllocPooledString( "152 181 230 20" );
		if ( hasBakedLighting )
			sun->ApplyPreset( m_sunAngles[index], direct, baked && *baked ? baked : bakedDefaults[index], activator );
		SetSky( m_skies[index] );
		COutputEvent *const outputs[] = { &m_onDay, &m_onNoon, &m_onNight, &m_onRain,
			&m_onDawn, &m_onAfternoon, &m_onSunset, &m_onDusk };
		COMPILE_TIME_ASSERT( ARRAYSIZE( outputs ) == PresetCount );
		output = outputs[index];
	}

	SetSkyCamera( preset );
	SetFog( preset );
	sv_environment_cubemap_set.SetValue( preset );
	if ( CEnvProceduralSky *proceduralSky = FindProceduralSky() )
	{
		proceduralSky->SetManagerTransitionTime( m_flTransitionTime );
		proceduralSky->ApplyEnvironmentPreset( preset );
		if ( m_rainName != NULL_STRING )
			proceduralSky->SetPrecipitation( WantsRain() ? 1.0f : 0.0f );
	}
	output->FireOutput( activator, this );
	m_onPresetChanged.Set( preset, activator, this );
}

int LogicDayNightCycleManager::GetVisualPreset() const
{
	// Original has no selectable-preset bit. Reserve the next bit for its rain overlay.
	const int weatherBit = m_activePreset == Default ? ( 1 << PresetCount ) : PresetBit( m_activePreset );
	if ( ( m_weatherPresetMask & weatherBit ) && WantsRain() && ( GetPresetMask() & PresetBit( Rain ) ) )
		return Rain;
	return m_activePreset;
}

bool LogicDayNightCycleManager::WantsRain() const
{
	return m_rainMode == ForceRain || ( m_rainMode == PresetRain && m_activePreset == Rain );
}

void LogicDayNightCycleManager::SetRainMode( RainMode mode, CBaseEntity *activator )
{
	// Maps that manage rain through their own outputs retain full ownership.
	if ( m_rainName == NULL_STRING || m_rainMode == mode )
		return;
	const bool wasRaining = WantsRain();
	const int previousVisual = GetVisualPreset();
	m_rainMode = mode;
	const bool raining = WantsRain();
	SetRain( raining, activator );
	if ( CEnvProceduralSky *proceduralSky = FindProceduralSky() )
		proceduralSky->SetPrecipitation( raining ? 1.0f : 0.0f );
	if ( wasRaining != raining )
		( raining ? m_onRainStart : m_onRainEnd ).FireOutput( activator, this );
	const int visualPreset = GetVisualPreset();
	if ( visualPreset != previousVisual )
		ApplyEnvironment( visualPreset, activator );
}

void LogicDayNightCycleManager::StepTimeOfDay( int step, CBaseEntity *activator )
{
	const int cycle[] = { Dawn, Day, Noon, Afternoon, Sunset, Dusk, Night };
	const int count = ARRAYSIZE( cycle );
	int index = step > 0 ? count - 1 : 0;
	for ( int i = 0; i < count; ++i )
		if ( cycle[i] == m_activePreset )
		{
			index = i;
			break;
		}
	const int mask = GetPresetMask();
	for ( int i = 0; i < count; ++i )
	{
		index = ( index + count + step ) % count;
		if ( mask & PresetBit( cycle[index] ) )
		{
			ApplyPreset( cycle[index], activator );
			return;
		}
	}
}

// RGB accepts an optional intensity. Validate the entire argument before
// changing either light channel, and keep the selected environment intact.
static bool ParseManagerRGB( const char *value, int &r, int &g, int &b, float &intensity )
{
	if ( !value )
		return false;
	char trailing;
	intensity = 255.0f;
	const int fields = sscanf( value, "%d %d %d %f %c", &r, &g, &b, &intensity, &trailing );
	if ( fields == 3 )
	{
		// Reject non-numeric fourth arguments instead of treating them as absent.
		char extra;
		if ( sscanf( value, "%d %d %d %c", &r, &g, &b, &extra ) != 3 )
			return false;
	}
	else if ( fields != 4 )
		return false;
	if ( !IsFinite( intensity ) )
		return false;
	r = clamp( r, 0, 255 );
	g = clamp( g, 0, 255 );
	b = clamp( b, 0, 255 );
	intensity = clamp( intensity, 0.0f, 4096.0f );
	return true;
}

void LogicDayNightCycleManager::InputSetRGB( inputdata_t &input )
{
	int r, g, b;
	float intensity;
	if ( !ParseManagerRGB( input.value.String(), r, g, b, intensity ) )
	{
		Warning( "logic_daynightcycle_manager: SetRGB expects R G B [intensity]\n" );
		return;
	}
	CLightEnvironmentDynamic *sun = CLightEnvironmentDynamic::FindForMap( m_sunName );
	if ( !sun )
	{
		Warning( "logic_daynightcycle_manager: no light_environment_dynamic for SetRGB\n" );
		return;
	}
	// Do not call ApplyPreset: it would also change sky, fog, weather and angles.
	const CFmtStr light( "%d %d %d %g", r, g, b, intensity );
	sun->SetLight( light.Get() );
	sun->SetBakedLight( light.Get(), input.pActivator );
}

void LogicDayNightCycleManager::InputSetLight( inputdata_t &input )
{
	int r, g, b;
	float intensity;
	if ( !ParseManagerRGB( input.value.String(), r, g, b, intensity ) )
	{
		Warning( "logic_daynightcycle_manager: SetLight expects R G B [intensity]\n" );
		return;
	}
	if ( CLightEnvironmentDynamic *sun = CLightEnvironmentDynamic::FindForMap( m_sunName ) )
		sun->SetLight( CFmtStr( "%d %d %d %g", r, g, b, intensity ).Get() );
}

void LogicDayNightCycleManager::InputSetBakedLight( inputdata_t &input )
{
	if ( CLightEnvironmentDynamic *sun = CLightEnvironmentDynamic::FindForMap( m_sunName ) )
		sun->SetBakedLight( input.value.String(), input.pActivator );
}

void LogicDayNightCycleManager::InputResetBakedLight( inputdata_t &input )
{
	if ( CLightEnvironmentDynamic *sun = CLightEnvironmentDynamic::FindForMap( m_sunName ) )
		sun->ResetBakedLight( input.pActivator );
}

void LogicDayNightCycleManager::InputSetPresetName( inputdata_t &input )
{
	const char *name = input.value.String();
	if ( !name || !*name )
		return;
	const char *const names[] = { "default", "random", "day", "noon", "night", "rain",
		"dawn", "afternoon", "sunset", "dusk" };
	COMPILE_TIME_ASSERT( ARRAYSIZE( names ) == PresetLimit );
	for ( int i = 0; i < ARRAYSIZE( names ); ++i )
		if ( !Q_stricmp( name, names[i] ) )
		{
			ApplyPreset( i, input.pActivator );
			return;
		}
	Warning( "logic_daynightcycle_manager: unknown preset '%s'\n", name );
}

void LogicDayNightCycleManager::InputSetTransitionTime( inputdata_t &input )
{
	const float value = input.value.Float();
	if ( !IsFinite( value ) )
		return;
	m_flTransitionTime = MAX( 0.0f, MIN( 60.0f, value ) );
	if ( CEnvProceduralSky *proceduralSky = FindProceduralSky() )
		proceduralSky->SetManagerTransitionTime( m_flTransitionTime );
}

void LogicDayNightCycleManager::InputNextTimeOfDay( inputdata_t &input )
{
	StepTimeOfDay( 1, input.pActivator );
}

void LogicDayNightCycleManager::InputPreviousTimeOfDay( inputdata_t &input )
{
	StepTimeOfDay( -1, input.pActivator );
}

void LogicDayNightCycleManager::InputReportEnvironment( inputdata_t &input )
{
	m_onPresetReported.Set( m_initialized ? GetVisualPreset() : -1, input.pActivator, this );
	m_onSelectionReported.Set( m_initialized ? m_activePreset : -1, input.pActivator, this );
	m_onRainReported.Set( m_initialized && WantsRain() ? 1 : 0, input.pActivator, this );
}

void LogicDayNightCycleManager::InputEnableRain( inputdata_t &input )
{
	SetRainMode( ForceRain, input.pActivator );
}

void LogicDayNightCycleManager::InputDisableRain( inputdata_t &input )
{
	SetRainMode( ForceDry, input.pActivator );
}

void LogicDayNightCycleManager::InputFollowPresetRain( inputdata_t &input )
{
	SetRainMode( PresetRain, input.pActivator );
}

void LogicDayNightCycleManager::InputSetPreset( inputdata_t &input )
{
	ApplyPreset( input.value.Int(), input.pActivator );
}

void LogicDayNightCycleManager::InputApplySessionPreset( inputdata_t &input )
{
	ApplySessionPreset( input.pActivator );
}

void LogicDayNightCycleManager::InputRefreshEnvironment( inputdata_t &input )
{
	if ( m_initialized )
		ApplyPreset( m_activePreset, input.pActivator, true );
	else
		ApplySessionPreset( input.pActivator );
}

void LogicDayNightCycleManager::InputSetDefault( inputdata_t &input )
{
	ApplyPreset( Default, input.pActivator );
}

void LogicDayNightCycleManager::InputSetRandom( inputdata_t &input )
{
	ApplyPreset( Random, input.pActivator );
}

void LogicDayNightCycleManager::InputSetDay( inputdata_t &input )
{
	ApplyPreset( Day, input.pActivator );
}

void LogicDayNightCycleManager::InputSetNoon( inputdata_t &input )
{
	ApplyPreset( Noon, input.pActivator );
}

void LogicDayNightCycleManager::InputSetNight( inputdata_t &input )
{
	ApplyPreset( Night, input.pActivator );
}

void LogicDayNightCycleManager::InputSetRain( inputdata_t &input )
{
	ApplyPreset( Rain, input.pActivator );
	// The map can have a linked rain volume even when no rain lighting
	// preset is available, or while rain was manually disabled.
	if ( !WantsRain() )
		SetRainMode( ForceRain, input.pActivator );
}

void LogicDayNightCycleManager::InputSetDawn( inputdata_t &input )
{
	ApplyPreset( Dawn, input.pActivator );
}

void LogicDayNightCycleManager::InputSetAfternoon( inputdata_t &input )
{
	ApplyPreset( Afternoon, input.pActivator );
}

void LogicDayNightCycleManager::InputSetSunset( inputdata_t &input )
{
	ApplyPreset( Sunset, input.pActivator );
}

void LogicDayNightCycleManager::InputSetDusk( inputdata_t &input )
{
	ApplyPreset( Dusk, input.pActivator );
}
