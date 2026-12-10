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

#endif // PROCEDURAL_SKY_SHARED_H
