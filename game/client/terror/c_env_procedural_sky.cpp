#include "cbase.h"
#include "c_baseentity.h"
#include "igamesystem.h"
#include "view.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialvar.h"
#include "tier1/convar.h"
#include "tier1/strtools.h"
#include "tier0/vprof.h"
#include "../../shared/terror/procedural_sky_shared.h"
#include "procedural_sky_hosek_wilkie.h"
#include "c_env_procedural_sky.h"
#include "../c_env_cascade_light.h"
#include "terrorrendertargets.h"

#include <math.h>
#include "ienginevgui.h"
#include "vgui_controls/Frame.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui_controls/Slider.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"

static ConVar r_procedural_sky_active( "r_procedural_sky_active", "0", FCVAR_HIDDEN, "Renderer sky selection." );
static ConVar r_procedural_sky( "r_procedural_sky", "1", FCVAR_ARCHIVE, "Show enabled procedural skies." );
static ConVar r_procedural_sky_clouds( "r_procedural_sky_clouds", "1", FCVAR_ARCHIVE, "Render volumetric clouds." );
static ConVar r_procedural_sky_coverage( "r_procedural_sky_coverage", "1", FCVAR_ARCHIVE, "Cloud coverage multiplier.", true, 0.0f, true, 2.0f );
static ConVar r_procedural_sky_density( "r_procedural_sky_density", "1", FCVAR_ARCHIVE, "Cloud density multiplier.", true, 0.0f, true, 2.0f );
static ConVar r_procedural_sky_wind( "r_procedural_sky_wind", "1", FCVAR_ARCHIVE, "Cloud wind speed multiplier.", true, 0.0f, true, 2.0f );

static bool g_bProceduralSkyStateDirty = true;

C_EnvProceduralSky *C_EnvProceduralSky::s_pActive = NULL;

static ConVar r_procedural_sky_quality(
	"r_procedural_sky_quality", "1", FCVAR_ARCHIVE,
	"Procedural cloud quality: 0 low, 1 medium, 2 high, 3 ultra. Entity quality overrides this.");

static ConVar r_procedural_sky_preset(
	"r_procedural_sky_preset", "map", FCVAR_RELEASE,
	"Local sky preset name, or map to use the map's environment." );

static ConVar r_procedural_sky_cloud_resolution(
	"r_procedural_sky_cloud_resolution", "0.50", FCVAR_ARCHIVE,
	"Cloud resolution as a fraction of the framebuffer (0.25-1.0).", true, 0.25f, true, 1.0f);

 C_EnvProceduralSky::C_EnvProceduralSky()
{
	m_bEnabled = false;
	m_bUseEnvironmentPreset = true;
	m_nPreset = PROCEDURAL_SKY_CLEAR;
	m_nPresetDay = m_nPresetNoon = m_nPresetNight = -1;
	m_nPresetRain = m_nPresetDawn = m_nPresetAfternoon = -1;
	m_nPresetSunset = m_nPresetDusk = -1;
	m_nCloudType = -1;
	m_nQuality = PROCEDURAL_SKY_QUALITY_DEFAULT;
	m_flAtmosphereIntensity = m_flTurbidity = m_flRayleigh = m_flMie = m_flMieG = m_flGroundAlbedo = -1.0f;
	m_flCloudCoverageTop = m_flCloudCoverageMiddle = m_flCloudCoverageBottom = -1.0f;
	m_flCloudDensity = m_flCloudSize = m_flDetailScale = m_flCloudThickness = m_flCloudHeight = -1.0f;
	m_flPrecipitation = m_flWindSpeed = m_flWindDirection = m_flRisingFactor = -1.0f;
	m_flShadingPercent = m_flEdgeDarken = m_flCloudBrightness = -1.0f;
	m_flSunPitch = m_flSunYaw = -1.0f;
	m_flSunSize = m_flMoonSize = m_flStarIntensity = m_flMoonPhase = -1.0f;
	m_flTransitionTime = -1.0f;
	m_flManagerTransitionTime = m_flSunAlpha = m_flMoonAlpha = -1.0f;
	m_vecSunColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecAmbientColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecMoonColor.Init( -1.0f, -1.0f, -1.0f );
	m_vecColorBias.Init( -1.0f, -1.0f, -1.0f );
	m_vecMieDirection.Init( 0.0f, 0.0f, 0.0f );
}

C_EnvProceduralSky::~C_EnvProceduralSky()
{
	if ( s_pActive == this )
		s_pActive = NULL;
}

void C_EnvProceduralSky::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );
	g_bProceduralSkyStateDirty = true;
	if ( m_bEnabled )
		s_pActive = this;
	else if ( s_pActive == this )
		s_pActive = NULL;
}

bool C_EnvProceduralSky::IsEnabled() const
{
	return m_bEnabled;
}

C_EnvProceduralSky *C_EnvProceduralSky::GetActive()
{
	return s_pActive;
}

bool C_EnvProceduralSky::GetRenderState( ProceduralSkyRenderState_t &state ) const
{
	state.enabled = m_bEnabled;
	state.preset = m_nPreset;
	state.cloudType = m_nCloudType;
	state.quality = m_nQuality;
	state.coverage = ( m_flCloudCoverageTop >= 0.0f && m_flCloudCoverageMiddle >= 0.0f && m_flCloudCoverageBottom >= 0.0f )
		? ( m_flCloudCoverageTop + m_flCloudCoverageMiddle + m_flCloudCoverageBottom ) / 3.0f : -1.0f;
	state.density = m_flCloudDensity;
	state.baseHeight = m_flCloudHeight;
	state.thickness = m_flCloudThickness;
	state.cloudScale = m_flCloudSize;
	state.detailScale = m_flDetailScale;
	state.windSpeed = m_flWindSpeed;
	state.turbidity = m_flTurbidity;
	state.groundAlbedo = m_flGroundAlbedo;
	state.precipitation = m_flPrecipitation;
	if ( m_flWindDirection >= 0.0f )
	{
		const float windRadians = m_flWindDirection * ( 3.14159265358979323846f / 180.0f );
		state.windDirection.Init( cosf( windRadians ), sinf( windRadians ), 0.0f );
	}
	else
	{
		state.windDirection.Init( -1.0f, -1.0f, -1.0f );
	}
	state.cloudLightColor = m_vecSunColor;
	state.ambientLightColor = m_vecAmbientColor;
	state.sunAlpha = m_flSunAlpha;
	state.moonAlpha = m_flMoonAlpha;
	state.moonColor = m_vecMoonColor;
	state.colorBias = m_vecColorBias;
	state.mieDirection = m_vecMieDirection;
	return m_bEnabled;
}

IMPLEMENT_CLIENTCLASS_DT( C_EnvProceduralSky, DT_EnvProceduralSky, CEnvProceduralSky )
	RecvPropBool( RECVINFO( m_bEnabled ) ),
	RecvPropBool( RECVINFO( m_bUseEnvironmentPreset ) ),
	RecvPropInt( RECVINFO( m_nPreset ) ),
	RecvPropInt( RECVINFO( m_nPresetDay ) ),
	RecvPropInt( RECVINFO( m_nPresetNoon ) ),
	RecvPropInt( RECVINFO( m_nPresetNight ) ),
	RecvPropInt( RECVINFO( m_nPresetRain ) ),
	RecvPropInt( RECVINFO( m_nPresetDawn ) ),
	RecvPropInt( RECVINFO( m_nPresetAfternoon ) ),
	RecvPropInt( RECVINFO( m_nPresetSunset ) ),
	RecvPropInt( RECVINFO( m_nPresetDusk ) ),
	RecvPropInt( RECVINFO( m_nCloudType ) ),
	RecvPropInt( RECVINFO( m_nQuality ) ),
	RecvPropFloat( RECVINFO( m_flAtmosphereIntensity ) ),
	RecvPropFloat( RECVINFO( m_flTurbidity ) ),
	RecvPropFloat( RECVINFO( m_flRayleigh ) ),
	RecvPropFloat( RECVINFO( m_flMie ) ),
	RecvPropFloat( RECVINFO( m_flMieG ) ),
	RecvPropFloat( RECVINFO( m_flGroundAlbedo ) ),
	RecvPropFloat( RECVINFO( m_flCloudCoverageTop ) ),
	RecvPropFloat( RECVINFO( m_flCloudCoverageMiddle ) ),
	RecvPropFloat( RECVINFO( m_flCloudCoverageBottom ) ),
	RecvPropFloat( RECVINFO( m_flCloudDensity ) ),
	RecvPropFloat( RECVINFO( m_flCloudSize ) ),
	RecvPropFloat( RECVINFO( m_flDetailScale ) ),
	RecvPropFloat( RECVINFO( m_flCloudThickness ) ),
	RecvPropFloat( RECVINFO( m_flCloudHeight ) ),
	RecvPropFloat( RECVINFO( m_flPrecipitation ) ),
	RecvPropFloat( RECVINFO( m_flWindSpeed ) ),
	RecvPropFloat( RECVINFO( m_flWindDirection ) ),
	RecvPropFloat( RECVINFO( m_flRisingFactor ) ),
	RecvPropFloat( RECVINFO( m_flShadingPercent ) ),
	RecvPropFloat( RECVINFO( m_flEdgeDarken ) ),
	RecvPropFloat( RECVINFO( m_flCloudBrightness ) ),
	RecvPropFloat( RECVINFO( m_flSunPitch ) ),
	RecvPropFloat( RECVINFO( m_flSunYaw ) ),
	RecvPropFloat( RECVINFO( m_flSunSize ) ),
	RecvPropFloat( RECVINFO( m_flMoonSize ) ),
	RecvPropFloat( RECVINFO( m_flStarIntensity ) ),
	RecvPropFloat( RECVINFO( m_flMoonPhase ) ),
	RecvPropFloat( RECVINFO( m_flTransitionTime ) ),
	RecvPropFloat( RECVINFO( m_flManagerTransitionTime ) ),
	RecvPropFloat( RECVINFO( m_flSunAlpha ) ),
	RecvPropFloat( RECVINFO( m_flMoonAlpha ) ),
	RecvPropVector( RECVINFO( m_vecSunColor ) ),
	RecvPropVector( RECVINFO( m_vecAmbientColor ) ),
	RecvPropVector( RECVINFO( m_vecMoonColor ) ),
	RecvPropVector( RECVINFO( m_vecColorBias ) ),
	RecvPropVector( RECVINFO( m_vecMieDirection ) ),
END_RECV_TABLE()

struct ProceduralSkyProfile_t
{
	float coverageTop;
	float coverageMiddle;
	float coverageBottom;
	float density;
	float size;
	float detailScale;
	float thickness;
	float height;
	float windSpeed;
	float windDirection;
	float risingFactor;
	float shadingPercent;
	float edgeDarken;
	float brightness;
	float precipitation;
	int cloudType;
	float atmosphereIntensity;
	float turbidity;
	float rayleigh;
	float mie;
	float mieG;
	float groundAlbedo;
	float starIntensity;
	float moonPhase;
	float sunSize;
	float moonSize;
	Vector sunColor;
	Vector ambientColor;
	float sunPitch;
	float sunYaw;
	float sunAlpha;
	float moonAlpha;
	Vector moonColor;
	Vector colorBias;
};

struct ProceduralSkyControl_t
{
	const char *label;
	float ProceduralSkyProfile_t::*scalar;
	Vector ProceduralSkyProfile_t::*color;
	int channel;
	int minimum;
	int maximum;
	float step;

	float &Value( ProceduralSkyProfile_t &profile ) const
	{
		return color ? (profile.*color)[channel] : profile.*scalar;
	}
};

#define SKY_VALUE( label, field, low, high, step ) { label, &ProceduralSkyProfile_t::field, NULL, 0, low, high, step }
#define SKY_COLOR( label, field, channel ) { label, NULL, &ProceduralSkyProfile_t::field, channel, 0, 200, 0.01f }
static const ProceduralSkyControl_t g_SkyControls[] =
{
	SKY_VALUE( "Upper coverage", coverageTop, 0, 100, 0.01f ),
	SKY_VALUE( "Middle coverage", coverageMiddle, 0, 100, 0.01f ),
	SKY_VALUE( "Lower coverage", coverageBottom, 0, 100, 0.01f ),
	SKY_VALUE( "Shape frequency", size, 5, 150, 0.1f ),
	SKY_VALUE( "Density", density, 0, 200, 0.001f ),
	SKY_VALUE( "Thickness", thickness, 50, 1600, 1.0f ),
	SKY_VALUE( "Base altitude", height, 100, 8500, 1.0f ),
	SKY_VALUE( "Edge detail scale", detailScale, 1, 120, 0.1f ),
	SKY_VALUE( "Wind speed", windSpeed, 0, 60, 0.001f ),
	SKY_VALUE( "Wind direction", windDirection, 0, 360, 1.0f ),
	SKY_VALUE( "Brightness", brightness, 0, 200, 0.1f ),
	SKY_VALUE( "Shading", shadingPercent, 0, 200, 0.01f ),
	SKY_VALUE( "Edge shadow", edgeDarken, 0, 200, 0.01f ),
	SKY_VALUE( "Precipitation", precipitation, 0, 100, 0.01f ),
	SKY_COLOR( "Direct light red", sunColor, 0 ),
	SKY_COLOR( "Direct light green", sunColor, 1 ),
	SKY_COLOR( "Direct light blue", sunColor, 2 ),
	SKY_COLOR( "Ambient red", ambientColor, 0 ),
	SKY_COLOR( "Ambient green", ambientColor, 1 ),
	SKY_COLOR( "Ambient blue", ambientColor, 2 ),
	SKY_VALUE( "Sun pitch", sunPitch, 0, 360, 1.0f ),
	SKY_VALUE( "Sun yaw", sunYaw, 0, 360, 1.0f ),
	SKY_VALUE( "Sun opacity", sunAlpha, 0, 100, 0.01f ),
	SKY_VALUE( "Sun angular radius", sunSize, 1, 70, 0.001f ),
	SKY_VALUE( "Atmosphere intensity", atmosphereIntensity, 0, 250, 0.01f ),
	SKY_VALUE( "Turbidity", turbidity, 10, 100, 0.1f ),
	SKY_VALUE( "Rayleigh scattering", rayleigh, 0, 250, 0.01f ),
	SKY_VALUE( "Mie scattering", mie, 0, 300, 0.01f ),
	SKY_VALUE( "Mie directionality", mieG, 0, 95, 0.01f ),
	SKY_VALUE( "Ground albedo", groundAlbedo, 0, 100, 0.01f ),
	SKY_VALUE( "Star intensity", starIntensity, 0, 100, 0.01f ),
	SKY_VALUE( "Moon phase", moonPhase, 0, 100, 0.01f ),
	SKY_VALUE( "Moon opacity", moonAlpha, 0, 100, 0.01f ),
	SKY_VALUE( "Moon angular radius", moonSize, 1, 70, 0.001f ),
};
#undef SKY_COLOR
#undef SKY_VALUE

enum { SKY_CONTROL_COUNT = ARRAYSIZE( g_SkyControls ) };
static bool g_SkyControlActive[SKY_CONTROL_COUNT];
static float g_SkyControlValues[SKY_CONTROL_COUNT];

static void ApplySkyPreview( ProceduralSkyProfile_t &profile )
{
	for ( int i = 0; i < SKY_CONTROL_COUNT; ++i )
	{
		if ( g_SkyControlActive[i] )
			g_SkyControls[i].Value( profile ) = g_SkyControlValues[i];
	}
}

static bool IsSkyPreviewActive( float ProceduralSkyProfile_t::*scalar, Vector ProceduralSkyProfile_t::*color = NULL )
{
	for ( int i = 0; i < SKY_CONTROL_COUNT; ++i )
	{
		if ( g_SkyControlActive[i] && g_SkyControls[i].scalar == scalar && g_SkyControls[i].color == color )
			return true;
	}
	return false;
}

static ProceduralSkyProfile_t MakeProceduralSkyProfile(
	float top, float middle, float bottom, float density, int cloudType,
	float turbidity, float stars, float moonPhase,
	const Vector &sunColor, const Vector &ambientColor, float brightness,
	float precipitation = 0.0f, float sunPitch = 137.0f, float sunYaw = 0.0f )
{
	ProceduralSkyProfile_t p;
	p.coverageTop = top;
	p.coverageMiddle = middle;
	p.coverageBottom = bottom;
	p.density = density;
	p.size = 1.0f;
	p.detailScale = 1.0f;
	p.thickness = 513.87f;
	p.height = 1709.49f;
	p.windSpeed = 0.01f;
	p.windDirection = 0.0f;
	p.risingFactor = 0.0f;
	p.shadingPercent = 1.0f;
	p.edgeDarken = 1.5f;
	p.brightness = brightness;
	p.precipitation = precipitation;
	p.cloudType = cloudType;
	p.atmosphereIntensity = 1.0f;
	p.turbidity = turbidity;
	p.rayleigh = 1.0f;
	p.mie = 1.0f;
	p.mieG = 0.76f;
	p.groundAlbedo = 0.2f;
	p.starIntensity = stars;
	p.moonPhase = moonPhase;
	p.sunSize = 0.00465f;
	p.moonSize = 0.0045f;
	p.sunColor = sunColor;
	p.ambientColor = ambientColor;
	p.sunPitch = sunPitch;
	p.sunYaw = sunYaw;
	p.sunAlpha = 1.0f;
	p.moonAlpha = 1.0f;
	p.moonColor.Init( 0.68f, 0.78f, 1.0f );
	p.colorBias.Init( 0.0f, 0.0f, 0.0f );
	return p;
}

static const ProceduralSkyProfile_t g_ProceduralSkyProfiles[PROCEDURAL_SKY_PRESET_COUNT] =
{
	MakeProceduralSkyProfile( 0.08f, 0.04f, 0.02f, 0.035f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 2.0f, 0.0f, 0.0f, Vector( 1.00f, 0.98f, 0.92f ), Vector( 0.35f, 0.45f, 0.65f ), 10.0f ),
	MakeProceduralSkyProfile( 0.40f, 0.66f, 0.60f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 2.5f, 0.0f, 0.0f, Vector( 1.00f, 1.00f, 0.92f ), Vector( 0.80f, 0.80f, 0.85f ), 11.0f ),
	MakeProceduralSkyProfile( 0.32f, 0.48f, 0.36f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 2.8f, 0.0f, 0.0f, Vector( 1.00f, 0.96f, 0.88f ), Vector( 0.65f, 0.72f, 0.80f ), 10.5f ),
	MakeProceduralSkyProfile( 0.55f, 0.72f, 0.60f, 0.050f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 3.2f, 0.0f, 0.0f, Vector( 0.95f, 0.93f, 0.88f ), Vector( 0.48f, 0.53f, 0.62f ), 9.0f ),
	MakeProceduralSkyProfile( 0.60f, 0.72f, 0.70f, 0.050f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 4.0f, 0.0f, 0.0f, Vector( 0.70f, 0.72f, 0.78f ), Vector( 0.28f, 0.32f, 0.40f ), 7.0f ),
	MakeProceduralSkyProfile( 0.18f, 0.26f, 0.18f, 0.035f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 4.5f, 0.05f, 0.10f, Vector( 1.00f, 0.55f, 0.32f ), Vector( 0.18f, 0.16f, 0.25f ), 9.5f, 0.0f, 178.0f ),
	MakeProceduralSkyProfile( 0.30f, 0.38f, 0.28f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 5.0f, 0.10f, 0.15f, Vector( 1.00f, 0.42f, 0.22f ), Vector( 0.16f, 0.14f, 0.22f ), 9.0f, 0.0f, 178.0f ),
	MakeProceduralSkyProfile( 0.45f, 0.52f, 0.38f, 0.045f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 5.5f, 0.15f, 0.20f, Vector( 0.95f, 0.32f, 0.20f ), Vector( 0.12f, 0.12f, 0.20f ), 8.5f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.55f, 0.68f, 0.50f, 0.050f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 5.2f, 0.10f, 0.10f, Vector( 1.00f, 0.48f, 0.28f ), Vector( 0.16f, 0.15f, 0.22f ), 10.0f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.48f, 0.60f, 0.45f, 0.045f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 4.8f, 0.60f, 0.35f, Vector( 0.80f, 0.48f, 0.38f ), Vector( 0.12f, 0.13f, 0.20f ), 8.5f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.35f, 0.50f, 0.62f, 0.050f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 6.5f, 0.0f, 0.0f, Vector( 0.68f, 0.70f, 0.72f ), Vector( 0.50f, 0.53f, 0.57f ), 7.5f, 0.20f ),
	MakeProceduralSkyProfile( 0.08f, 0.08f, 0.04f, 0.030f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 2.8f, 1.0f, 1.0f, Vector( 0.08f, 0.09f, 0.14f ), Vector( 0.10f, 0.12f, 0.20f ), 5.0f, 0.0f, 180.0f, 180.0f ),
	MakeProceduralSkyProfile( 0.32f, 0.42f, 0.32f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 3.5f, 0.85f, 1.0f, Vector( 0.08f, 0.10f, 0.18f ), Vector( 0.12f, 0.15f, 0.24f ), 6.0f, 0.0f, 180.0f, 180.0f ),
	MakeProceduralSkyProfile( 0.08f, 0.12f, 0.06f, 0.030f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 2.5f, 0.75f, 0.25f, Vector( 0.10f, 0.11f, 0.18f ), Vector( 0.12f, 0.15f, 0.22f ), 5.5f, 0.0f, 144.0f ),
	MakeProceduralSkyProfile( 0.18f, 0.20f, 0.12f, 0.035f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 3.0f, 0.80f, 0.50f, Vector( 0.10f, 0.12f, 0.20f ), Vector( 0.14f, 0.16f, 0.24f ), 5.8f, 0.0f, 144.0f ),
	MakeProceduralSkyProfile( 0.28f, 0.32f, 0.20f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 3.2f, 0.70f, 0.75f, Vector( 0.10f, 0.12f, 0.20f ), Vector( 0.16f, 0.18f, 0.26f ), 6.2f, 0.0f, 144.0f ),
	MakeProceduralSkyProfile( 0.05f, 0.06f, 0.04f, 0.025f, PROCEDURAL_SKY_CLOUDTYPE_CIRRUS, 2.5f, 0.85f, 0.0f, Vector( 0.05f, 0.07f, 0.12f ), Vector( 0.08f, 0.10f, 0.16f ), 4.5f, 0.0f, 144.0f ),
	MakeProceduralSkyProfile( 0.25f, 0.36f, 0.24f, 0.035f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 3.0f, 0.75f, 0.0f, Vector( 0.05f, 0.07f, 0.12f ), Vector( 0.09f, 0.11f, 0.18f ), 5.0f, 0.0f, 144.0f ),
	MakeProceduralSkyProfile( 0.78f, 0.84f, 0.72f, 0.055f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 4.5f, 0.0f, 0.0f, Vector( 0.52f, 0.55f, 0.60f ), Vector( 0.42f, 0.45f, 0.50f ), 8.0f ),
	MakeProceduralSkyProfile( 0.88f, 0.92f, 0.82f, 0.060f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 5.5f, 0.0f, 0.0f, Vector( 0.48f, 0.50f, 0.54f ), Vector( 0.40f, 0.42f, 0.46f ), 7.5f ),
	MakeProceduralSkyProfile( 0.70f, 0.84f, 0.75f, 0.060f, PROCEDURAL_SKY_CLOUDTYPE_CUMULONIMBUS, 4.2f, 0.0f, 0.0f, Vector( 0.50f, 0.53f, 0.58f ), Vector( 0.38f, 0.42f, 0.48f ), 9.0f ),
	MakeProceduralSkyProfile( 0.92f, 0.96f, 0.88f, 0.065f, PROCEDURAL_SKY_CLOUDTYPE_STRATUS, 6.0f, 0.0f, 0.0f, Vector( 0.42f, 0.45f, 0.50f ), Vector( 0.35f, 0.38f, 0.44f ), 7.0f ),
	MakeProceduralSkyProfile( 0.65f, 0.78f, 0.68f, 0.055f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 4.8f, 0.0f, 0.0f, Vector( 0.55f, 0.57f, 0.62f ), Vector( 0.43f, 0.45f, 0.50f ), 8.5f ),
	MakeProceduralSkyProfile( 0.25f, 0.36f, 0.24f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 3.8f, 0.05f, 0.0f, Vector( 1.00f, 0.56f, 0.34f ), Vector( 0.30f, 0.24f, 0.30f ), 9.5f, 0.0f, 178.0f ),
	MakeProceduralSkyProfile( 0.36f, 0.48f, 0.32f, 0.045f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 4.5f, 0.0f, 0.0f, Vector( 1.00f, 0.48f, 0.26f ), Vector( 0.28f, 0.22f, 0.30f ), 10.0f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.25f, 0.32f, 0.22f, 0.040f, PROCEDURAL_SKY_CLOUDTYPE_CUMULUS, 5.0f, 0.10f, 0.05f, Vector( 1.00f, 0.42f, 0.20f ), Vector( 0.18f, 0.14f, 0.24f ), 10.5f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.38f, 0.45f, 0.30f, 0.045f, PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS, 5.5f, 0.15f, 0.10f, Vector( 1.00f, 0.34f, 0.18f ), Vector( 0.16f, 0.12f, 0.22f ), 10.0f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.58f, 0.68f, 0.50f, 0.050f, PROCEDURAL_SKY_CLOUDTYPE_CUMULONIMBUS, 5.8f, 0.10f, 0.05f, Vector( 1.00f, 0.38f, 0.22f ), Vector( 0.18f, 0.13f, 0.22f ), 11.0f, 0.0f, 181.0f ),
	MakeProceduralSkyProfile( 0.68f, 0.75f, 0.58f, 0.055f, PROCEDURAL_SKY_CLOUDTYPE_CUMULONIMBUS, 6.2f, 0.12f, 0.08f, Vector( 1.00f, 0.30f, 0.16f ), Vector( 0.16f, 0.11f, 0.20f ), 11.0f, 0.0f, 181.0f )
};

static float ClampProceduralSkyFloat( float value, float low, float high )
{
	return ( value < low ) ? low : ( value > high ) ? high : value;
}

static const int COASTAL_PRESET = PROCEDURAL_SKY_PRESET_COUNT;
static const char *const COASTAL_PRESET_NAME = "coastal_cumulus";

static int GetLocalSkyPreset()
{
	const char *name = r_procedural_sky_preset.GetString();
	return !Q_stricmp( name, COASTAL_PRESET_NAME ) ? COASTAL_PRESET : ProceduralSkyPresetFromName( name );
}

static ProceduralSkyProfile_t MakeCoastalProfile()
{
	ProceduralSkyProfile_t p = MakeProceduralSkyProfile( 0.42f, 0.59f, 0.48f, 0.044f,
		PROCEDURAL_SKY_CLOUDTYPE_CUMULONIMBUS, 3.1f, 0.0f, 0.0f,
		Vector( 1.0f, 0.94f, 0.84f ), Vector( 0.61f, 0.72f, 0.83f ),
		5.4f, 0.16f, 153.0f, 98.0f );
	p.height = 1670.0f;
	p.thickness = 990.0f;
	p.size = 4.6f;
	p.detailScale = 3.2f;
	p.windSpeed = 0.0035f;
	p.mie = 0.48f;
	p.mieG = 0.72f;
	p.sunAlpha = 0.73f;
	return p;
}

static ProceduralSkyProfile_t BuildProceduralSkyProfile( const C_EnvProceduralSky *pSky )
{
	const int localPreset = GetLocalSkyPreset();
	if ( localPreset == COASTAL_PRESET )
		return MakeCoastalProfile();

	int preset = localPreset >= 0 ? localPreset : pSky->GetPreset();
	if ( preset < 0 || preset >= PROCEDURAL_SKY_PRESET_COUNT )
		preset = PROCEDURAL_SKY_CLEAR;

	ProceduralSkyProfile_t p = g_ProceduralSkyProfiles[preset];
	if ( pSky->GetCloudType() >= 0 ) p.cloudType = pSky->GetCloudType();
	if ( pSky->GetAtmosphereIntensity() >= 0.0f ) p.atmosphereIntensity = pSky->GetAtmosphereIntensity();
	if ( pSky->GetTurbidity() >= 0.0f ) p.turbidity = pSky->GetTurbidity();
	if ( pSky->GetRayleigh() >= 0.0f ) p.rayleigh = pSky->GetRayleigh();
	if ( pSky->GetMie() >= 0.0f ) p.mie = pSky->GetMie();
	if ( pSky->GetMieG() >= 0.0f ) p.mieG = pSky->GetMieG();
	if ( pSky->GetGroundAlbedo() >= 0.0f ) p.groundAlbedo = pSky->GetGroundAlbedo();
	if ( pSky->GetCloudCoverageTop() >= 0.0f ) p.coverageTop = pSky->GetCloudCoverageTop();
	if ( pSky->GetCloudCoverageMiddle() >= 0.0f ) p.coverageMiddle = pSky->GetCloudCoverageMiddle();
	if ( pSky->GetCloudCoverageBottom() >= 0.0f ) p.coverageBottom = pSky->GetCloudCoverageBottom();
	if ( pSky->GetCloudDensity() >= 0.0f ) p.density = pSky->GetCloudDensity();
	if ( pSky->GetCloudSize() >= 0.0f ) p.size = pSky->GetCloudSize();
	if ( pSky->GetDetailScale() >= 0.0f ) p.detailScale = pSky->GetDetailScale();
	if ( pSky->GetCloudThickness() >= 0.0f ) p.thickness = pSky->GetCloudThickness();
	if ( pSky->GetCloudHeight() >= 0.0f ) p.height = pSky->GetCloudHeight();
	if ( pSky->GetWindSpeed() >= 0.0f ) p.windSpeed = pSky->GetWindSpeed();
	if ( pSky->GetWindDirection() >= 0.0f ) p.windDirection = pSky->GetWindDirection();
	if ( pSky->GetRisingFactor() >= 0.0f ) p.risingFactor = pSky->GetRisingFactor();
	if ( pSky->GetShadingPercent() >= 0.0f ) p.shadingPercent = pSky->GetShadingPercent();
	if ( pSky->GetEdgeDarken() >= 0.0f ) p.edgeDarken = pSky->GetEdgeDarken();
	if ( pSky->GetCloudBrightness() >= 0.0f ) p.brightness = pSky->GetCloudBrightness();
	if ( pSky->GetPrecipitation() >= 0.0f ) p.precipitation = pSky->GetPrecipitation();
	if ( pSky->GetSunSize() >= 0.0f ) p.sunSize = pSky->GetSunSize();
	if ( pSky->GetMoonSize() >= 0.0f ) p.moonSize = pSky->GetMoonSize();
	if ( pSky->GetStarIntensity() >= 0.0f ) p.starIntensity = pSky->GetStarIntensity();
	if ( pSky->GetMoonPhase() >= 0.0f ) p.moonPhase = pSky->GetMoonPhase();
	if ( pSky->GetSunColor().x >= 0.0f ) p.sunColor = pSky->GetSunColor();
	if ( pSky->GetAmbientColor().x >= 0.0f ) p.ambientColor = pSky->GetAmbientColor();
	if ( pSky->GetSunPitch() >= 0.0f ) p.sunPitch = pSky->GetSunPitch();
	if ( pSky->GetSunYaw() >= 0.0f ) p.sunYaw = pSky->GetSunYaw();
	if ( pSky->GetSunAlpha() >= 0.0f ) p.sunAlpha = ClampProceduralSkyFloat( pSky->GetSunAlpha(), 0.0f, 1.0f );
	if ( pSky->GetMoonAlpha() >= 0.0f ) p.moonAlpha = ClampProceduralSkyFloat( pSky->GetMoonAlpha(), 0.0f, 1.0f );
	if ( pSky->GetMoonColor().x > -0.999f || pSky->GetMoonColor().y > -0.999f || pSky->GetMoonColor().z > -0.999f )
		p.moonColor = pSky->GetMoonColor();
	if ( pSky->GetColorBias().x > -0.999f || pSky->GetColorBias().y > -0.999f || pSky->GetColorBias().z > -0.999f )
		p.colorBias = pSky->GetColorBias();
	// A preset selected in the editor owns the sky lighting while keeping the map's cloud layer geometry.
	if ( localPreset >= 0 )
	{
		const ProceduralSkyProfile_t &lighting = g_ProceduralSkyProfiles[localPreset];
		p.sunPitch = lighting.sunPitch;
		p.sunYaw = lighting.sunYaw;
		p.sunAlpha = lighting.sunAlpha;
		p.sunColor = lighting.sunColor;
		p.ambientColor = lighting.ambientColor;
		p.moonColor = lighting.moonColor;
		p.moonAlpha = lighting.moonAlpha;
		p.moonPhase = lighting.moonPhase;
		p.starIntensity = lighting.starIntensity;
		p.turbidity = lighting.turbidity;
	}
	return p;
}

static ProceduralSkyProfile_t LerpProceduralSkyProfile( const ProceduralSkyProfile_t &a, const ProceduralSkyProfile_t &b, float t )
{
	ProceduralSkyProfile_t p;
#define LERP_SKY_FIELD( field ) p.field = a.field + ( b.field - a.field ) * t
	LERP_SKY_FIELD( coverageTop );
	LERP_SKY_FIELD( coverageMiddle );
	LERP_SKY_FIELD( coverageBottom );
	LERP_SKY_FIELD( density );
	LERP_SKY_FIELD( size );
	LERP_SKY_FIELD( detailScale );
	LERP_SKY_FIELD( thickness );
	LERP_SKY_FIELD( height );
	LERP_SKY_FIELD( windSpeed );
	LERP_SKY_FIELD( windDirection );
	LERP_SKY_FIELD( risingFactor );
	LERP_SKY_FIELD( shadingPercent );
	LERP_SKY_FIELD( edgeDarken );
	LERP_SKY_FIELD( brightness );
	LERP_SKY_FIELD( precipitation );
	LERP_SKY_FIELD( atmosphereIntensity );
	LERP_SKY_FIELD( turbidity );
	LERP_SKY_FIELD( rayleigh );
	LERP_SKY_FIELD( mie );
	LERP_SKY_FIELD( mieG );
	LERP_SKY_FIELD( groundAlbedo );
	LERP_SKY_FIELD( starIntensity );
	LERP_SKY_FIELD( moonPhase );
	LERP_SKY_FIELD( sunSize );
	LERP_SKY_FIELD( moonSize );
	LERP_SKY_FIELD( sunAlpha );
	LERP_SKY_FIELD( moonAlpha );
	LERP_SKY_FIELD( sunPitch );
	LERP_SKY_FIELD( sunYaw );
	p.cloudType = ( t < 0.5f ) ? a.cloudType : b.cloudType;
	p.sunColor = a.sunColor + ( b.sunColor - a.sunColor ) * t;
	p.ambientColor = a.ambientColor + ( b.ambientColor - a.ambientColor ) * t;
	p.moonColor = a.moonColor + ( b.moonColor - a.moonColor ) * t;
	p.colorBias = a.colorBias + ( b.colorBias - a.colorBias ) * t;
#undef LERP_SKY_FIELD
	return p;
}

static IMaterialVar *FindProceduralSkyVar( IMaterial *pMaterial, const char *pName )
{
	if ( !pMaterial )
		return NULL;
	bool found = false;
	IMaterialVar *pVar = pMaterial->FindVar( pName, &found, false );
	return found ? pVar : NULL;
}

static void SetProceduralSkyFloat( IMaterial *pMaterial, const char *pName, float value )
{
	IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, pName );
	if ( pVar ) pVar->SetFloatValue( value );
}

static void SetProceduralSkyInt( IMaterial *pMaterial, const char *pName, int value )
{
	IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, pName );
	if ( pVar ) pVar->SetIntValue( value );
}

static void SetProceduralSkyVector( IMaterial *pMaterial, const char *pName, const Vector &value )
{
	IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, pName );
	if ( pVar ) pVar->SetVecValue( value.x, value.y, value.z );
}

static void SetProceduralSkyVector4( IMaterial *pMaterial, const char *pName, float x, float y, float z, float w )
{
	IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, pName );
	if ( pVar ) pVar->SetVecValue( x, y, z, w );
}

static void SetProceduralSkyTexture( IMaterial *pMaterial, const char *pName, ITexture *pTexture )
{
	IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, pName );
	if ( pVar ) pVar->SetTextureValue( pTexture );
}

class CProceduralSkyRenderer : public CAutoGameSystemPerFrame
{
public:
	CProceduralSkyRenderer() : CAutoGameSystemPerFrame( "CProceduralSkyRenderer" )
	{
		m_pCloudMaterial = NULL;
		m_bHaveProfile = false;
		m_nLastPreset = -1;
		m_flTransitionStart = 0.0f;
		m_flTransitionDuration = 0.0f;
		m_flLastHosekElevation = -100.0f;
		m_flLastHosekTurbidity = -1.0f;
		m_flLastHosekAlbedo = -1.0f;
		m_vSunDirection.Init( 0.0f, 0.0f, 1.0f );
		m_vSunColor.Init( 1.0f, 1.0f, 1.0f );
		m_vAmbientColor.Init( 0.3f, 0.4f, 0.6f );
		m_vMieDirection.Init( 0.0f, 0.0f, 1.0f );
		m_vMoonColor.Init( 0.68f, 0.78f, 1.0f );
		m_vColorBias.Init( 0.0f, 0.0f, 0.0f );
		m_flSunAlpha = m_flMoonAlpha = 1.0f;
		memset( &m_Hosek, 0, sizeof( m_Hosek ) );
		for ( int i = 0; i < 6; ++i ) m_pSkyMaterials[i] = NULL;
	}

	virtual void LevelInitPreEntity()
	{
		CacheMaterials();
		m_bHaveProfile = false;
		m_nLastPreset = -1;
		g_bProceduralSkyStateDirty = true;
	}

	virtual void LevelShutdownPostEntity()
	{
		r_procedural_sky_active.SetValue( 0 );
		V_memset( g_SkyControlActive, 0, sizeof( g_SkyControlActive ) );
		m_pCloudMaterial = NULL;
		for ( int i = 0; i < 6; ++i ) m_pSkyMaterials[i] = NULL;
		m_bHaveProfile = false;
		m_nLastPreset = -1;
		r_procedural_sky_preset.SetValue( "map" );
	}

	virtual void PreRender()
	{
		C_EnvProceduralSky *pSky = C_EnvProceduralSky::GetActive();
		const bool enabled = pSky && pSky->IsEnabled() && r_procedural_sky.GetBool();
		const bool ready = enabled && AreMaterialsReady() &&
			g_pTerrorRenderTargets && g_pTerrorRenderTargets->GetProceduralSkyCloudsTexture();
		if ( r_procedural_sky_active.GetBool() != ready )
			r_procedural_sky_active.SetValue( ready );
		if ( !enabled )
			return;

		VPROF_BUDGET( "CProceduralSkyRenderer::PreRender", VPROF_BUDGETGROUP_WORLD_RENDERING );

		const int localPreset = GetLocalSkyPreset();
		const int activePreset = localPreset >= 0 ? localPreset : pSky->GetPreset();
		ProceduralSkyProfile_t targetProfile = BuildProceduralSkyProfile( pSky );
		if ( !m_bHaveProfile )
		{
			m_PreviousProfile = targetProfile;
			m_TargetProfile = targetProfile;
			m_CurrentProfile = targetProfile;
			m_bHaveProfile = true;
			m_nLastPreset = activePreset;
			m_flTransitionDuration = 0.0f;
			g_bProceduralSkyStateDirty = false;
		}
		else if ( g_bProceduralSkyStateDirty || m_nLastPreset != activePreset )
		{
			m_PreviousProfile = m_CurrentProfile;
			m_TargetProfile = targetProfile;
			m_nLastPreset = activePreset;
			m_flTransitionStart = gpGlobals ? gpGlobals->curtime : 0.0f;
			float requestedTransitionTime = pSky->GetTransitionTime();
			if ( requestedTransitionTime < 0.0f )
				requestedTransitionTime = pSky->GetManagerTransitionTime();
			m_flTransitionDuration = requestedTransitionTime >= 0.0f
				? ClampProceduralSkyFloat( requestedTransitionTime, 0.0f, 60.0f ) : 4.0f;
			if ( m_flTransitionDuration <= 0.001f )
				m_CurrentProfile = m_TargetProfile;
			g_bProceduralSkyStateDirty = false;
		}

		if ( m_flTransitionDuration > 0.001f && gpGlobals )
		{
			float t = ClampProceduralSkyFloat( ( gpGlobals->curtime - m_flTransitionStart ) / m_flTransitionDuration, 0.0f, 1.0f );
			m_CurrentProfile = LerpProceduralSkyProfile( m_PreviousProfile, m_TargetProfile, t );
		}
		else if ( m_bHaveProfile )
		{
			m_CurrentProfile = targetProfile;
		}

		Vector sunDirection( 0.0f, 0.0f, 1.0f );
		m_RenderProfile = m_CurrentProfile;
		ApplySkyPreview( m_RenderProfile );
		Vector sunColor = m_RenderProfile.sunColor;
		GetSunState( pSky, localPreset >= 0, sunDirection, sunColor );
		if ( localPreset >= 0 || pSky->GetSunColor().x >= 0.0f || IsSkyPreviewActive( NULL, &ProceduralSkyProfile_t::sunColor ) )
			sunColor = m_RenderProfile.sunColor;

		m_vSunDirection = sunDirection;
		m_vSunColor = sunColor;
		m_vAmbientColor = m_RenderProfile.ambientColor;
		m_flSunAlpha = m_RenderProfile.sunAlpha;
		m_flMoonAlpha = m_RenderProfile.moonAlpha;
		m_vMoonColor = m_RenderProfile.moonColor;
		m_vColorBias = m_RenderProfile.colorBias;
		m_vMieDirection = localPreset >= 0 ? sunDirection : pSky->GetMieDirection();
		if ( m_vMieDirection.LengthSqr() > 0.0001f )
			VectorNormalize( m_vMieDirection );
		else
			m_vMieDirection = sunDirection;

		// The Hosek-Wilkie data is undefined below the horizon. Keep the real
		// negative elevation so the night path is not forced into daylight.
		const float sunElevation = asinf( ClampProceduralSkyFloat( sunDirection.z, -1.0f, 1.0f ) );
		UpdateHosekCoefficients( sunElevation, m_RenderProfile.turbidity, m_RenderProfile.groundAlbedo );
	}

	void RenderForCurrentView( const Vector *pWorldOrigin )
	{
		C_EnvProceduralSky *pSky = C_EnvProceduralSky::GetActive();
		if ( !pSky || !pSky->IsEnabled() || !r_procedural_sky.GetBool() || !materials || !m_bHaveProfile || !IsCurrentViewAccessAllowed() )
			return;

		VPROF_BUDGET( "CProceduralSkyRenderer::RenderForCurrentView", VPROF_BUDGETGROUP_WORLD_RENDERING );
		if ( !AreMaterialsReady() )
		{
			CacheMaterials();
			if ( !AreMaterialsReady() )
				return;
		}

		ITexture *pCloudTexture = g_pTerrorRenderTargets ? g_pTerrorRenderTargets->GetProceduralSkyCloudsTexture() : NULL;
		if ( !pCloudTexture )
			return;

		const Vector viewOrigin = pWorldOrigin ? *pWorldOrigin : CurrentViewOrigin();
		const Vector viewForward = CurrentViewForward();
		const Vector viewRight = CurrentViewRight();
		const Vector viewUp = CurrentViewUp();
		CMatRenderContextPtr pRenderContext( materials );
		VMatrix projectionMatrix;
		pRenderContext->GetMatrix( MATERIAL_PROJECTION, &projectionMatrix );
		const float tanHalfFovX = 1.0f / MAX( fabsf( projectionMatrix[0][0] ), 0.001f );
		const float tanHalfFovY = 1.0f / MAX( fabsf( projectionMatrix[1][1] ), 0.001f );

		const int rtWidth = pCloudTexture->GetActualWidth();
		const int rtHeight = pCloudTexture->GetActualHeight();
		if ( rtWidth <= 0 || rtHeight <= 0 )
			return;

		int quality = pSky->GetQuality();
		if ( quality < PROCEDURAL_SKY_QUALITY_LOW || quality > PROCEDURAL_SKY_QUALITY_ULTRA )
			quality = r_procedural_sky_quality.GetInt();
		quality = (int)ClampProceduralSkyFloat( (float)quality, (float)PROCEDURAL_SKY_QUALITY_LOW, (float)PROCEDURAL_SKY_QUALITY_ULTRA );
		// Quality controls the ray-march sample count. Resolution controls pixels independently.
		const float resolutionScale = r_procedural_sky_cloud_resolution.GetFloat();
		const int renderWidth = MAX( 1, MIN( rtWidth, (int)( rtWidth * resolutionScale ) ) );
		const int renderHeight = MAX( 1, MIN( rtHeight, (int)( rtHeight * resolutionScale ) ) );

		SetCloudMaterialParameters( viewOrigin, viewForward, viewRight, viewUp, tanHalfFovX, tanHalfFovY,
			m_vSunDirection, m_vSunColor, m_vAmbientColor, m_flSunAlpha, quality );

		pRenderContext->PushRenderTargetAndViewport( pCloudTexture, 0, 0, renderWidth, renderHeight );
		pRenderContext->ClearColor4ub( 0, 0, 0, 0 );
		pRenderContext->ClearBuffers( true, false, false );
		if ( r_procedural_sky_clouds.GetBool() )
			pRenderContext->DrawScreenSpaceRectangle( m_pCloudMaterial,
			0, 0, renderWidth, renderHeight,
			0, 0, renderWidth - 1, renderHeight - 1,
			renderWidth, renderHeight );
		pRenderContext->PopRenderTargetAndViewport();

		SetSkyMaterialParameters( pCloudTexture, (float)renderWidth / (float)rtWidth, (float)renderHeight / (float)rtHeight,
			viewForward, viewRight, viewUp, tanHalfFovX, tanHalfFovY, m_vSunDirection, m_vMieDirection,
			m_vSunColor, m_flSunAlpha, m_vAmbientColor, m_vMoonColor, m_flMoonAlpha, m_vColorBias );
	}

private:
	void CacheMaterials()
	{
		if ( !materials )
			return;
		m_pCloudMaterial = materials->FindMaterial( "sky/terror_procedural_sky_raymarch", TEXTURE_GROUP_OTHER, true );
		static const char *s_pSkyMaterialNames[6] =
		{
			"skybox/proceduralrt", "skybox/proceduralbk", "skybox/procedurallf",
			"skybox/proceduralft", "skybox/proceduralup", "skybox/proceduraldn"
		};
		for ( int i = 0; i < 6; ++i )
		{
			m_pSkyMaterials[i] = materials->FindMaterial( s_pSkyMaterialNames[i], TEXTURE_GROUP_SKYBOX, true );
			if ( m_pSkyMaterials[i] && m_pSkyMaterials[i]->IsErrorMaterial() )
				m_pSkyMaterials[i] = NULL;
		}
		if ( m_pCloudMaterial && m_pCloudMaterial->IsErrorMaterial() )
			m_pCloudMaterial = NULL;
	}

	bool AreMaterialsReady() const
	{
		if ( !m_pCloudMaterial || m_pCloudMaterial->IsErrorMaterial() )
			return false;
		for ( int i = 0; i < ARRAYSIZE( m_pSkyMaterials ); ++i )
		{
			if ( !m_pSkyMaterials[i] || m_pSkyMaterials[i]->IsErrorMaterial() )
				return false;
		}
		return true;
	}

	void GetSunState( const C_EnvProceduralSky *pSky, bool localPreset, Vector &sunDirection, Vector &sunColor ) const
	{
		C_CascadeLight *pCascadeLight = C_CascadeLight::Get();
		Vector shadowDirection( 0.0f, 0.0f, -1.0f );
		if ( pCascadeLight )
		{
			shadowDirection = g_CascadeLightManager.GetShadowDirectionForSky();
			if ( shadowDirection.LengthSqr() > 0.0001f )
				VectorNormalize( shadowDirection );
			else
				shadowDirection.Init( 0.0f, 0.0f, -1.0f );
		}

		sunDirection = -shadowDirection;
		const bool bOverridePitch = localPreset || ( pSky && pSky->GetSunPitch() >= 0.0f ) || IsSkyPreviewActive( &ProceduralSkyProfile_t::sunPitch );
		const bool bOverrideYaw = localPreset || ( pSky && pSky->GetSunYaw() >= 0.0f ) || IsSkyPreviewActive( &ProceduralSkyProfile_t::sunYaw );
		if ( bOverridePitch || bOverrideYaw || !pCascadeLight )
		{
			QAngle sunAngles( m_RenderProfile.sunPitch, m_RenderProfile.sunYaw, 0.0f );
			if ( pCascadeLight )
				VectorAngles( shadowDirection, sunAngles );
			if ( bOverridePitch ) sunAngles.x = m_RenderProfile.sunPitch;
			if ( bOverrideYaw ) sunAngles.y = m_RenderProfile.sunYaw;
			Vector sunForward;
			AngleVectors( sunAngles, &sunForward );
			sunDirection = -sunForward;
			VectorNormalize( sunDirection );
		}

		sunColor = m_RenderProfile.sunColor;
		if ( pCascadeLight )
		{
			const Vector4D &environmentSun = pCascadeLight->GetEnvironmentSun();
			if ( environmentSun.w > 0.0f )
			{
				sunColor.Init( environmentSun.x, environmentSun.y, environmentSun.z );
				const float peak = MAX( sunColor.x, MAX( sunColor.y, sunColor.z ) );
				const float skyPeak = MAX( m_RenderProfile.sunColor.x,
					MAX( m_RenderProfile.sunColor.y, m_RenderProfile.sunColor.z ) );
				if ( peak > skyPeak && peak > 0.0f )
					sunColor *= skyPeak / peak;
			}
		}
	}

	void UpdateHosekCoefficients( float elevation, float turbidity, float groundAlbedo )
	{
		if ( fabsf( elevation - m_flLastHosekElevation ) < 0.001f &&
			fabsf( turbidity - m_flLastHosekTurbidity ) < 0.001f &&
			fabsf( groundAlbedo - m_flLastHosekAlbedo ) < 0.001f )
			return;
		m_flLastHosekElevation = elevation;
		m_flLastHosekTurbidity = turbidity;
		m_flLastHosekAlbedo = groundAlbedo;
		if ( !TerrorProceduralSky::ComputeHosekWilkieRGB( elevation, turbidity, groundAlbedo, m_Hosek ) )
			memset( &m_Hosek, 0, sizeof( m_Hosek ) );
	}

	void SetCloudMaterialParameters( const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp,
		float tanHalfFovX, float tanHalfFovY, const Vector &sunDirection, const Vector &sunColor, const Vector &ambientColor,
		float sunAlpha, int quality )
	{
		IMaterial *pMaterial = m_pCloudMaterial;
		const float coverage = r_procedural_sky_coverage.GetFloat();
		SetProceduralSkyVector( pMaterial, "$cloudcoverage", Vector(
			clamp( m_RenderProfile.coverageTop * coverage, 0.0f, 1.0f ),
			clamp( m_RenderProfile.coverageMiddle * coverage, 0.0f, 1.0f ),
			clamp( m_RenderProfile.coverageBottom * coverage, 0.0f, 1.0f ) ) );
		SetProceduralSkyFloat( pMaterial, "$clouddensity", m_RenderProfile.density * r_procedural_sky_density.GetFloat() );
		SetProceduralSkyFloat( pMaterial, "$cloudsize", m_RenderProfile.size );
		SetProceduralSkyFloat( pMaterial, "$detailscale", m_RenderProfile.detailScale );
		SetProceduralSkyFloat( pMaterial, "$cloudthickness", m_RenderProfile.thickness );
		SetProceduralSkyFloat( pMaterial, "$cloudheight", m_RenderProfile.height );
		SetProceduralSkyFloat( pMaterial, "$windspeed", m_RenderProfile.windSpeed * r_procedural_sky_wind.GetFloat() );
		SetProceduralSkyFloat( pMaterial, "$winddirection", m_RenderProfile.windDirection );
		SetProceduralSkyFloat( pMaterial, "$risingfactor", m_RenderProfile.risingFactor );
		SetProceduralSkyFloat( pMaterial, "$shadingpercent", m_RenderProfile.shadingPercent );
		SetProceduralSkyFloat( pMaterial, "$edgedarken", m_RenderProfile.edgeDarken );
		SetProceduralSkyFloat( pMaterial, "$cloudbrightness", m_RenderProfile.brightness * 0.075f );
		SetProceduralSkyFloat( pMaterial, "$precipitation", m_RenderProfile.precipitation );
		SetProceduralSkyInt( pMaterial, "$cloudtype", m_RenderProfile.cloudType );
		SetProceduralSkyInt( pMaterial, "$quality", quality );
		SetProceduralSkyFloat( pMaterial, "$time", gpGlobals ? gpGlobals->curtime : 0.0f );
		SetProceduralSkyVector( pMaterial, "$sundirection", sunDirection );
		SetProceduralSkyVector4( pMaterial, "$suncolor", sunColor.x, sunColor.y, sunColor.z, sunAlpha );
		SetProceduralSkyVector( pMaterial, "$ambientcolor", ambientColor );
		SetProceduralSkyVector( pMaterial, "$vieworigin", viewOrigin );
		SetProceduralSkyVector( pMaterial, "$viewforward", viewForward );
		SetProceduralSkyVector( pMaterial, "$viewright", viewRight );
		SetProceduralSkyVector( pMaterial, "$viewup", viewUp );
		SetProceduralSkyVector( pMaterial, "$tanhalffov", Vector( tanHalfFovX, tanHalfFovY, 0.0f ) );
	}

	void SetSkyMaterialParameters( ITexture *pCloudTexture, float cloudScaleX, float cloudScaleY,
		const Vector &viewForward, const Vector &viewRight, const Vector &viewUp,
		float tanHalfFovX, float tanHalfFovY, const Vector &sunDirection, const Vector &mieDirection,
		const Vector &sunColor, float sunAlpha, const Vector &ambientColor,
		const Vector &moonColor, float moonAlpha, const Vector &colorBias )
	{
		static const char *s_pHosekVars[9] =
		{
			"$hosek0", "$hosek1", "$hosek2", "$hosek3", "$hosek4",
			"$hosek5", "$hosek6", "$hosek7", "$hosek8"
		};
		float packed[9][4];
		for ( int channel = 0; channel < 3; ++channel )
		{
			const int base = channel * 3;
			packed[base + 0][0] = m_Hosek.coefficients[channel][0];
			packed[base + 0][1] = m_Hosek.coefficients[channel][1];
			packed[base + 0][2] = m_Hosek.coefficients[channel][2];
			packed[base + 0][3] = m_Hosek.coefficients[channel][3];
			packed[base + 1][0] = m_Hosek.coefficients[channel][4];
			packed[base + 1][1] = m_Hosek.coefficients[channel][5];
			packed[base + 1][2] = m_Hosek.coefficients[channel][6];
			// The shader stores the scattering anisotropy before the zenith term.
			packed[base + 1][3] = m_Hosek.coefficients[channel][8];
			packed[base + 2][0] = m_Hosek.coefficients[channel][7];
			// Convert physical sky radiance to Source scene exposure.
			packed[base + 2][1] = m_Hosek.radiance[channel] * 0.04f;
			packed[base + 2][2] = 0.0f;
			packed[base + 2][3] = 0.0f;
		}

		for ( int i = 0; i < 6; ++i )
		{
			IMaterial *pMaterial = m_pSkyMaterials[i];
			if ( !pMaterial ) continue;
			SetProceduralSkyTexture( pMaterial, "$cloudtexture", pCloudTexture );
			SetProceduralSkyVector( pMaterial, "$clouduvscale", Vector( cloudScaleX, cloudScaleY, 0.0f ) );
			SetProceduralSkyVector( pMaterial, "$viewforward", viewForward );
			SetProceduralSkyVector( pMaterial, "$viewright", viewRight );
			SetProceduralSkyVector( pMaterial, "$viewup", viewUp );
			SetProceduralSkyVector( pMaterial, "$tanhalffov", Vector( tanHalfFovX, tanHalfFovY, 0.0f ) );
			SetProceduralSkyVector( pMaterial, "$sundirection", sunDirection );
			SetProceduralSkyVector( pMaterial, "$moondirection", -sunDirection );
			SetProceduralSkyVector4( pMaterial, "$suncolor", sunColor.x * sunAlpha, sunColor.y * sunAlpha, sunColor.z * sunAlpha, colorBias.x );
			SetProceduralSkyVector4( pMaterial, "$ambientcolor", ambientColor.x, ambientColor.y, ambientColor.z, colorBias.z );
			SetProceduralSkyVector( pMaterial, "$miedirection", mieDirection );
			SetProceduralSkyVector4( pMaterial, "$mooncolor", moonColor.x * moonAlpha, moonColor.y * moonAlpha, moonColor.z * moonAlpha, colorBias.y );
			SetProceduralSkyVector( pMaterial, "$colorbias", colorBias );
			SetProceduralSkyFloat( pMaterial, "$atmosphereintensity", m_RenderProfile.atmosphereIntensity );
			SetProceduralSkyFloat( pMaterial, "$turbidity", m_RenderProfile.turbidity );
			SetProceduralSkyFloat( pMaterial, "$rayleigh", m_RenderProfile.rayleigh );
			SetProceduralSkyFloat( pMaterial, "$mie", m_RenderProfile.mie );
			SetProceduralSkyFloat( pMaterial, "$mieg", m_RenderProfile.mieG );
			SetProceduralSkyFloat( pMaterial, "$groundalbedo", m_RenderProfile.groundAlbedo );
			SetProceduralSkyFloat( pMaterial, "$starintensity", m_RenderProfile.starIntensity );
			SetProceduralSkyFloat( pMaterial, "$moonphase", m_RenderProfile.moonPhase );
			SetProceduralSkyFloat( pMaterial, "$moonsize", m_RenderProfile.moonSize );
			SetProceduralSkyFloat( pMaterial, "$sunsize", m_RenderProfile.sunSize );
			SetProceduralSkyVector( pMaterial, "$moondirection", -sunDirection );
			for ( int coefficient = 0; coefficient < 9; ++coefficient )
			{
				IMaterialVar *pVar = FindProceduralSkyVar( pMaterial, s_pHosekVars[coefficient] );
				if ( pVar ) pVar->SetVecValue( packed[coefficient], 4 );
			}
		}
	}

	IMaterial *m_pCloudMaterial;
	IMaterial *m_pSkyMaterials[6];
	bool m_bHaveProfile;
	int m_nLastPreset;
	float m_flTransitionStart;
	float m_flTransitionDuration;
	ProceduralSkyProfile_t m_PreviousProfile;
	ProceduralSkyProfile_t m_TargetProfile;
	ProceduralSkyProfile_t m_CurrentProfile;
	ProceduralSkyProfile_t m_RenderProfile;
	float m_flLastHosekElevation;
	float m_flLastHosekTurbidity;
	float m_flLastHosekAlbedo;
		Vector m_vSunDirection;
		Vector m_vSunColor;
		Vector m_vAmbientColor;
		Vector m_vMieDirection;
		Vector m_vMoonColor;
		Vector m_vColorBias;
		float m_flSunAlpha;
		float m_flMoonAlpha;
	TerrorProceduralSky::HosekWilkieRGBParameters m_Hosek;
};

static CProceduralSkyRenderer g_ProceduralSkyRenderer;

void RenderProceduralSkyForCurrentView( const Vector *pWorldOrigin )
{
	if ( IsCurrentViewAccessAllowed() )
		g_ProceduralSkyRenderer.RenderForCurrentView( pWorldOrigin );
}


class CProceduralSkyAdvancedPanel : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CProceduralSkyAdvancedPanel, vgui::Frame );
public:
	CProceduralSkyAdvancedPanel() : BaseClass( NULL, "ProceduralSkyAdvancedPanel" )
	{
		SetParent( enginevgui->GetPanel( PANEL_ROOT ) );
		SetScheme( "ClientScheme" );
		SetTitle( "Advanced environment controls", true );
		SetSize( 650, 535 );
		SetMoveable( true );
		SetSizeable( false );
		SetPos( 110, 32 );

		const int half = SKY_CONTROL_COUNT / 2;
		for ( int i = 0; i < SKY_CONTROL_COUNT; ++i )
		{
			const int x = i < half ? 14 : 330;
			const int y = 34 + ( i % half ) * 26;
			const ProceduralSkyControl_t &control = g_SkyControls[i];
			vgui::Label *label = new vgui::Label( this, "Parameter", control.label );
			label->SetBounds( x, y, 111, 23 );
			m_sliders[i] = new vgui::Slider( this, "ParameterSlider" );
			m_sliders[i]->SetBounds( x + 113, y, 129, 23 );
			m_sliders[i]->SetRange( control.minimum, control.maximum );
			m_sliders[i]->SetNumTicks( 5 );
			m_labels[i] = new vgui::Label( this, "Value", "" );
			m_labels[i]->SetBounds( x + 249, y, 64, 23 );
			m_values[i] = 0;
		}
		m_preset = -2;
		vgui::Button *reset = new vgui::Button( this, "RestoreMap", "Restore map settings", this, "RestoreMap" );
		reset->SetBounds( 14, 485, 143, 26 );
		vgui::Label *hint = new vgui::Label( this, "PreviewHint", "Live preview on this client" );
		hint->SetBounds( 174, 485, 280, 26 );
		SetVisible( false );
	}

	void Open()
	{
		if ( !RefreshValues() )
			return;
		SetVisible( true );
		MakePopup();
		SetMouseInputEnabled( true );
		SetKeyBoardInputEnabled( true );
		Activate();
		InvalidateLayout( true, true );
	}

	void OnThink() OVERRIDE
	{
		BaseClass::OnThink();
		if ( !IsVisible() )
			return;
		if ( !engine->IsInGame() || !C_EnvProceduralSky::GetActive() )
		{
			Close();
			return;
		}
		const int preset = GetLocalSkyPreset();
		if ( preset != m_preset )
		{
			RefreshValues();
			return;
		}
		for ( int i = 0; i < SKY_CONTROL_COUNT; ++i )
		{
			const int value = m_sliders[i]->GetValue();
			if ( value == m_values[i] )
				continue;
			m_values[i] = value;
			g_SkyControlValues[i] = value * g_SkyControls[i].step;
			g_SkyControlActive[i] = true;
			UpdateLabel( i );
		}
	}

	void OnCommand( const char *command ) OVERRIDE
	{
		if ( !Q_stricmp( command, "RestoreMap" ) )
		{
			V_memset( g_SkyControlActive, 0, sizeof( g_SkyControlActive ) );
			RefreshValues();
			return;
		}
		BaseClass::OnCommand( command );
	}

private:
	bool RefreshValues()
	{
		const C_EnvProceduralSky *sky = C_EnvProceduralSky::GetActive();
		if ( !sky )
			return false;

		m_preset = GetLocalSkyPreset();
		ProceduralSkyProfile_t profile = BuildProceduralSkyProfile( sky );
		ApplySkyPreview( profile );
		for ( int i = 0; i < SKY_CONTROL_COUNT; ++i )
		{
			const ProceduralSkyControl_t &control = g_SkyControls[i];
			const int value = RoundFloatToInt( control.Value( profile ) / control.step );
			m_values[i] = clamp( value, control.minimum, control.maximum );
			m_sliders[i]->SetValue( m_values[i] );
			UpdateLabel( i );
		}
		return true;
	}

	void UpdateLabel( int index )
	{
		char number[24];
		const float step = g_SkyControls[index].step;
		V_snprintf( number, sizeof( number ), "%.*f",
			step >= 1.0f ? 0 : ( step <= 0.001f ? 3 : 2 ), m_values[index] * step );
		m_labels[index]->SetText( number );
	}

	vgui::Slider *m_sliders[SKY_CONTROL_COUNT];
	vgui::Label *m_labels[SKY_CONTROL_COUNT];
	int m_values[SKY_CONTROL_COUNT];
	int m_preset;
};

class CProceduralSkyPanel : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CProceduralSkyPanel, vgui::Frame );
public:
	CProceduralSkyPanel() : BaseClass( NULL, "ProceduralSkyPanel" )
	{
		SetParent( enginevgui->GetPanel( PANEL_ROOT ) );
		SetScheme( "ClientScheme" );
		SetTitle( "Procedural sky / Cloud editor", true );
		SetSize( 360, 462 );
		SetPos( 24, 40 );
		SetSizeable( false );
		m_sky = new vgui::CheckButton( this, "Sky", "Procedural sky" );
		m_sky->SetBounds( 16, 34, 320, 24 );
		m_clouds = new vgui::CheckButton( this, "Clouds", "Volumetric clouds" );
		m_clouds->SetBounds( 16, 60, 320, 24 );
		m_presets = new vgui::ComboBox( this, "Presets", 9, false );
		m_presets->SetBounds( 16, 96, 325, 26 );
		m_presets->AddItem( "Follow map preset", NULL );
		for ( int i = 0; i < PROCEDURAL_SKY_PRESET_COUNT; ++i )
			m_presets->AddItem( ProceduralSkyPresetName( i ), NULL );
		m_presets->AddItem( COASTAL_PRESET_NAME, NULL );
		m_quality = new vgui::ComboBox( this, "Quality", 4, false );
		m_quality->SetBounds( 16, 132, 325, 26 );
		const char *quality[] = { "Low", "Medium", "High", "Ultra" };
		for ( int i = 0; i < ARRAYSIZE( quality ); ++i )
			m_quality->AddItem( quality[i], NULL );

		vgui::Label *label = new vgui::Label( this, "ResolutionLabel", "Cloud framebuffer resolution (25-100%)" );
		label->SetBounds( 16, 168, 325, 20 );
		m_resolution = new vgui::Slider( this, "Resolution" );
		m_resolution->SetBounds( 16, 190, 325, 26 );
		m_resolution->SetRange( 25, 100 );
		m_coverage = AddCloudSlider( "Coverage", "Cloud coverage (0-200%)", 220 );
		m_density = AddCloudSlider( "Density", "Cloud density (0-200%)", 272 );
		m_wind = AddCloudSlider( "Wind", "Wind speed (0-200%)", 324 );
		m_status = new vgui::Label( this, "Status", "" );
		m_status->SetBounds( 16, 374, 330, 22 );

		vgui::Button *apply = new vgui::Button( this, "Apply", "Apply", this, "Apply" );
		apply->SetBounds( 16, 408, 110, 28 );
		vgui::Button *advanced = new vgui::Button( this, "Advanced", "Advanced...", this, "Advanced" );
		advanced->SetBounds( 135, 408, 135, 28 );
		SetVisible( false );
	}

	void Open()
	{
		m_coverage->SetValue( (int)( r_procedural_sky_coverage.GetFloat() * 100.0f ) );
		m_density->SetValue( (int)( r_procedural_sky_density.GetFloat() * 100.0f ) );
		m_wind->SetValue( (int)( r_procedural_sky_wind.GetFloat() * 100.0f ) );
		m_sky->SetSelected( r_procedural_sky.GetBool() );
		m_clouds->SetSelected( r_procedural_sky_clouds.GetBool() );
		m_quality->ActivateItemByRow( clamp( r_procedural_sky_quality.GetInt(), 0, 3 ) );
		m_resolution->SetValue( (int)( r_procedural_sky_cloud_resolution.GetFloat() * 100.0f ) );
		C_EnvProceduralSky *sky = C_EnvProceduralSky::GetActive();
		m_presets->ActivateItemByRow( GetLocalSkyPreset() + 1 );
		m_status->SetText( sky ? "Preset previews are local" : "This map has no active procedural sky" );
		SetVisible( true );
		MakePopup();
		SetMouseInputEnabled( true );
		SetKeyBoardInputEnabled( true );
		Activate();
		InvalidateLayout( true, true );
		Msg( "Procedural sky editor opened.\n" );
	}

	void OpenAdvanced()
	{
		if ( !C_EnvProceduralSky::GetActive() )
		{
			m_status->SetText( "This map has no active procedural sky" );
			return;
		}
		if ( !m_advanced.Get() )
			m_advanced = new CProceduralSkyAdvancedPanel();
		m_advanced->Open();
	}

	void OnCommand( const char *command ) OVERRIDE
	{
		if ( !Q_stricmp( command, "Advanced" ) )
		{
			OpenAdvanced();
			return;
		}
		if ( Q_stricmp( command, "Apply" ) )
		{
			BaseClass::OnCommand( command );
			return;
		}
		if ( !engine->IsInGame() )
		{
			Close();
			return;
		}

		const int preset = m_presets->GetActiveItem() - 1;
		const int quality = clamp( m_quality->GetActiveItem(), 0, 3 );

		// VGUI dispatch can run outside the active splitscreen player context.
		// Queue commands for the engine's normal command buffer instead of forwarding from the callback.
		char settings[512];
		V_snprintf( settings, sizeof( settings ),
			"r_procedural_sky %d; r_procedural_sky_clouds %d; r_procedural_sky_quality %d; "
			"r_procedural_sky_cloud_resolution %d.%02d; r_procedural_sky_coverage %d.%02d; "
			"r_procedural_sky_density %d.%02d; r_procedural_sky_wind %d.%02d\n",
			m_sky->IsSelected() ? 1 : 0, m_clouds->IsSelected() ? 1 : 0, quality,
			m_resolution->GetValue() / 100, m_resolution->GetValue() % 100,
			m_coverage->GetValue() / 100, m_coverage->GetValue() % 100,
			m_density->GetValue() / 100, m_density->GetValue() % 100,
			m_wind->GetValue() / 100, m_wind->GetValue() % 100 );
		engine->ClientCmd_Unrestricted( settings );

		const char *presetName = "map";
		if ( preset == COASTAL_PRESET )
			presetName = COASTAL_PRESET_NAME;
		else if ( preset >= 0 && preset < PROCEDURAL_SKY_PRESET_COUNT )
			presetName = ProceduralSkyPresetName( preset );
		if ( Q_stricmp( presetName, r_procedural_sky_preset.GetString() ) )
		{
			V_memset( g_SkyControlActive, 0, sizeof( g_SkyControlActive ) );
			char input[96];
			V_snprintf( input, sizeof( input ), "r_procedural_sky_preset %s\n", presetName );
			engine->ClientCmd_Unrestricted( input );
		}

		m_status->SetText( "Settings applied locally." );
	}

private:
	vgui::Slider *AddCloudSlider( const char *name, const char *caption, int y )
	{
		vgui::Label *label = new vgui::Label( this, NULL, caption );
		label->SetBounds( 16, y, 325, 20 );
		vgui::Slider *slider = new vgui::Slider( this, name );
		slider->SetBounds( 16, y + 22, 325, 26 );
		slider->SetRange( 0, 200 );
		return slider;
	}

	vgui::DHANDLE<CProceduralSkyAdvancedPanel> m_advanced;
	vgui::Slider *m_coverage;
	vgui::Slider *m_density;
	vgui::Slider *m_wind;
	vgui::CheckButton *m_sky;
	vgui::CheckButton *m_clouds;
	vgui::ComboBox *m_presets;
	vgui::ComboBox *m_quality;
	vgui::Slider *m_resolution;
	vgui::Label *m_status;
};

CON_COMMAND( proceduralui, "Open or close the procedural sky editor. Use proceduralui advanced for live controls." )
{
	if ( !engine->IsInGame() )
	{
		Msg( "Load a map before opening proceduralui.\n" );
		return;
	}
	static vgui::DHANDLE<CProceduralSkyPanel> panel;
	if ( !panel.Get() )
		panel = new CProceduralSkyPanel();
	if ( args.ArgC() > 1 && !Q_stricmp( args[1], "advanced" ) && C_EnvProceduralSky::GetActive() )
	{
		panel->OpenAdvanced();
		return;
	}
	if ( panel->IsVisible() )
		panel->Close();
	else
		panel->Open();
}
