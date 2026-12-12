#ifndef PROCEDURAL_SKY_SHARED_H
#define PROCEDURAL_SKY_SHARED_H

#include "mathlib/vector.h"
#include "tier1/strtools.h"

// Profile names are kept identical to the 29 presets shown in the reference video.
enum ProceduralSkyPreset_t
{
	PROCEDURAL_SKY_CLEAR = 0,
	PROCEDURAL_SKY_CLEAR_PARTLY_CLOUDY,
	PROCEDURAL_SKY_CLEAR_PARTLY_CLOUDY2,
	PROCEDURAL_SKY_CLOUDY,
	PROCEDURAL_SKY_CLOUDY_LOW_LIGHT,
	PROCEDURAL_SKY_DUSK,
	PROCEDURAL_SKY_DUSK2,
	PROCEDURAL_SKY_DUSK3,
	PROCEDURAL_SKY_DUSK_CLOUDS,
	PROCEDURAL_SKY_DUSK_STARS_CLOUDS,
	PROCEDURAL_SKY_FOGGY,
	PROCEDURAL_SKY_FULLMOON,
	PROCEDURAL_SKY_FULLMOON_CLOUDS,
	PROCEDURAL_SKY_MOON1,
	PROCEDURAL_SKY_MOON2,
	PROCEDURAL_SKY_MOON3,
	PROCEDURAL_SKY_NOMOON,
	PROCEDURAL_SKY_NOMOON_CLOUDS,
	PROCEDURAL_SKY_OVERCAST1,
	PROCEDURAL_SKY_OVERCAST2,
	PROCEDURAL_SKY_OVERCAST3,
	PROCEDURAL_SKY_OVERCAST4,
	PROCEDURAL_SKY_OVERCAST5,
	PROCEDURAL_SKY_SUNRISE,
	PROCEDURAL_SKY_SUNRISE2,
	PROCEDURAL_SKY_SUNSET,
	PROCEDURAL_SKY_SUNSET2,
	PROCEDURAL_SKY_SUNSET_CLOUDS1,
	PROCEDURAL_SKY_SUNSET_CLOUDS2,
	PROCEDURAL_SKY_PRESET_COUNT
};

enum ProceduralSkyCloudType_t
{
	PROCEDURAL_SKY_CLOUDTYPE_DEFAULT = -1,
	PROCEDURAL_SKY_CLOUDTYPE_AUTO = 0,
	PROCEDURAL_SKY_CLOUDTYPE_CIRRUS,
	PROCEDURAL_SKY_CLOUDTYPE_CUMULUS,
	PROCEDURAL_SKY_CLOUDTYPE_STRATUS,
	PROCEDURAL_SKY_CLOUDTYPE_STRATOCUMULUS,
	PROCEDURAL_SKY_CLOUDTYPE_CUMULONIMBUS,
	PROCEDURAL_SKY_CLOUDTYPE_COUNT
};

enum ProceduralSkyQuality_t
{
	PROCEDURAL_SKY_QUALITY_DEFAULT = -1,
	PROCEDURAL_SKY_QUALITY_LOW = 0,
	PROCEDURAL_SKY_QUALITY_MEDIUM,
	PROCEDURAL_SKY_QUALITY_HIGH,
	PROCEDURAL_SKY_QUALITY_ULTRA,
	PROCEDURAL_SKY_QUALITY_COUNT
};

inline const char *ProceduralSkyPresetName( int preset )
{
	static const char *const names[PROCEDURAL_SKY_PRESET_COUNT] =
	{
		"clear", "clear_partly_cloudy", "clear_partly_cloudy2", "cloudy", "cloudy_low_light",
		"dusk", "dusk2", "dusk3", "dusk_clouds", "dusk_stars_clouds", "foggy", "fullmoon",
		"fullmoon_clouds", "moon1", "moon2", "moon3", "nomoon", "nomoon_clouds", "overcast1",
		"overcast2", "overcast3", "overcast4", "overcast5", "sunrise", "sunrise2", "sunset",
		"sunset2", "sunset_clouds1", "sunset_clouds2"
	};
	return preset >= 0 && preset < PROCEDURAL_SKY_PRESET_COUNT ? names[preset] : names[PROCEDURAL_SKY_CLEAR];
}

inline int ProceduralSkyPresetFromName( const char *name )
{
	if ( !name || !*name )
		return -1;
	for ( int preset = 0; preset < PROCEDURAL_SKY_PRESET_COUNT; ++preset )
		if ( !Q_stricmp( name, ProceduralSkyPresetName( preset ) ) )
			return preset;
	return -1;
}

// Client-side consumers can read this compact snapshot without depending on a renderer implementation.
// A value of -1 means the profile/backend should use its own preset default.
struct ProceduralSkyRenderState_t
{
	bool enabled;
	int preset;
	int cloudType;
	int quality;
	float coverage;
	float density;
	float baseHeight;
	float thickness;
	float cloudScale;
	float detailScale;
	float windSpeed;
	float turbidity;
	float groundAlbedo;
	float precipitation;
	Vector windDirection;
	Vector cloudLightColor;
	Vector ambientLightColor;
	float sunAlpha;
	float moonAlpha;
	Vector moonColor;
	Vector colorBias;
	Vector mieDirection;

	ProceduralSkyRenderState_t()
	{
		enabled = false;
		preset = PROCEDURAL_SKY_CLEAR;
		cloudType = PROCEDURAL_SKY_CLOUDTYPE_DEFAULT;
		quality = PROCEDURAL_SKY_QUALITY_DEFAULT;
		coverage = density = baseHeight = thickness = cloudScale = detailScale = -1.0f;
		windSpeed = turbidity = groundAlbedo = precipitation = -1.0f;
		windDirection.Init( -1.0f, -1.0f, -1.0f );
		cloudLightColor.Init( -1.0f, -1.0f, -1.0f );
		ambientLightColor.Init( -1.0f, -1.0f, -1.0f );
		sunAlpha = moonAlpha = -1.0f;
		moonColor.Init( -1.0f, -1.0f, -1.0f );
		colorBias.Init( -1.0f, -1.0f, -1.0f );
		mieDirection.Init( 0.0f, 0.0f, 0.0f ); // Zero follows the current sun direction.
	}
};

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

template <typename SkyEntity>
inline ProceduralSkyProfile_t BuildMapProceduralSkyProfile( const SkyEntity *pSky, int preset )
{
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

enum { PROCEDURAL_SKY_PROFILE_COMPONENTS = 42 };

inline void PackProceduralSkyProfile( const ProceduralSkyProfile_t &p, float *values )
{
	int i = 0;
	values[i++] = float( p.coverageTop );
	values[i++] = float( p.coverageMiddle );
	values[i++] = float( p.coverageBottom );
	values[i++] = float( p.density );
	values[i++] = float( p.size );
	values[i++] = float( p.detailScale );
	values[i++] = float( p.thickness );
	values[i++] = float( p.height );
	values[i++] = float( p.windSpeed );
	values[i++] = float( p.windDirection );
	values[i++] = float( p.risingFactor );
	values[i++] = float( p.shadingPercent );
	values[i++] = float( p.edgeDarken );
	values[i++] = float( p.brightness );
	values[i++] = float( p.precipitation );
	values[i++] = float( p.cloudType );
	values[i++] = float( p.atmosphereIntensity );
	values[i++] = float( p.turbidity );
	values[i++] = float( p.rayleigh );
	values[i++] = float( p.mie );
	values[i++] = float( p.mieG );
	values[i++] = float( p.groundAlbedo );
	values[i++] = float( p.starIntensity );
	values[i++] = float( p.moonPhase );
	values[i++] = float( p.sunSize );
	values[i++] = float( p.moonSize );
	for ( int axis = 0; axis < 3; ++axis ) values[i++] = p.sunColor[axis];
	for ( int axis = 0; axis < 3; ++axis ) values[i++] = p.ambientColor[axis];
	values[i++] = float( p.sunPitch );
	values[i++] = float( p.sunYaw );
	values[i++] = float( p.sunAlpha );
	values[i++] = float( p.moonAlpha );
	for ( int axis = 0; axis < 3; ++axis ) values[i++] = p.moonColor[axis];
	for ( int axis = 0; axis < 3; ++axis ) values[i++] = p.colorBias[axis];
	Assert( i == PROCEDURAL_SKY_PROFILE_COMPONENTS );
}

inline ProceduralSkyProfile_t UnpackProceduralSkyProfile( const float *values )
{
	ProceduralSkyProfile_t p;
	int i = 0;
	p.coverageTop = values[i++];
	p.coverageMiddle = values[i++];
	p.coverageBottom = values[i++];
	p.density = values[i++];
	p.size = values[i++];
	p.detailScale = values[i++];
	p.thickness = values[i++];
	p.height = values[i++];
	p.windSpeed = values[i++];
	p.windDirection = values[i++];
	p.risingFactor = values[i++];
	p.shadingPercent = values[i++];
	p.edgeDarken = values[i++];
	p.brightness = values[i++];
	p.precipitation = values[i++];
	p.cloudType = int( values[i++] );
	p.atmosphereIntensity = values[i++];
	p.turbidity = values[i++];
	p.rayleigh = values[i++];
	p.mie = values[i++];
	p.mieG = values[i++];
	p.groundAlbedo = values[i++];
	p.starIntensity = values[i++];
	p.moonPhase = values[i++];
	p.sunSize = values[i++];
	p.moonSize = values[i++];
	for ( int axis = 0; axis < 3; ++axis ) p.sunColor[axis] = values[i++];
	for ( int axis = 0; axis < 3; ++axis ) p.ambientColor[axis] = values[i++];
	p.sunPitch = values[i++];
	p.sunYaw = values[i++];
	p.sunAlpha = values[i++];
	p.moonAlpha = values[i++];
	for ( int axis = 0; axis < 3; ++axis ) p.moonColor[axis] = values[i++];
	for ( int axis = 0; axis < 3; ++axis ) p.colorBias[axis] = values[i++];
	Assert( i == PROCEDURAL_SKY_PROFILE_COMPONENTS );
	return p;
}

#endif // PROCEDURAL_SKY_SHARED_H
