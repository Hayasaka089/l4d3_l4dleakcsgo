#ifndef C_ENV_PROCEDURAL_SKY_H
#define C_ENV_PROCEDURAL_SKY_H

#include "c_baseentity.h"
#include "procedural_sky_shared.h"

class C_EnvProceduralSky : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_EnvProceduralSky, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	C_EnvProceduralSky();
	~C_EnvProceduralSky();
	void OnDataChanged( DataUpdateType_t updateType ) override;
	bool ShouldDraw() override { return false; }

	static C_EnvProceduralSky *GetActive();
	bool IsEnabled() const;
	bool HasServerProfile() const { return m_bProfileReady; }
	ProceduralSkyProfile_t SampleServerProfile( float now ) const;
	bool GetRenderState( ProceduralSkyRenderState_t &state ) const;

	bool UsesEnvironmentPreset() const { return m_bUseEnvironmentPreset; }
	int GetPreset() const { return m_nPreset; }
	int GetPresetDay() const { return m_nPresetDay; }
	int GetPresetNoon() const { return m_nPresetNoon; }
	int GetPresetNight() const { return m_nPresetNight; }
	int GetPresetRain() const { return m_nPresetRain; }
	int GetPresetDawn() const { return m_nPresetDawn; }
	int GetPresetAfternoon() const { return m_nPresetAfternoon; }
	int GetPresetSunset() const { return m_nPresetSunset; }
	int GetPresetDusk() const { return m_nPresetDusk; }
	int GetCloudType() const { return m_nCloudType; }
	int GetQuality() const { return m_nQuality; }
	float GetAtmosphereIntensity() const { return m_flAtmosphereIntensity; }
	float GetTurbidity() const { return m_flTurbidity; }
	float GetRayleigh() const { return m_flRayleigh; }
	float GetMie() const { return m_flMie; }
	float GetMieG() const { return m_flMieG; }
	float GetGroundAlbedo() const { return m_flGroundAlbedo; }
	float GetCloudCoverageTop() const { return m_flCloudCoverageTop; }
	float GetCloudCoverageMiddle() const { return m_flCloudCoverageMiddle; }
	float GetCloudCoverageBottom() const { return m_flCloudCoverageBottom; }
	float GetCloudDensity() const { return m_flCloudDensity; }
	float GetCloudSize() const { return m_flCloudSize; }
	float GetDetailScale() const { return m_flDetailScale; }
	float GetCloudThickness() const { return m_flCloudThickness; }
	float GetCloudHeight() const { return m_flCloudHeight; }
	float GetPrecipitation() const { return m_flPrecipitation; }
	float GetWindSpeed() const { return m_flWindSpeed; }
	float GetWindDirection() const { return m_flWindDirection; }
	float GetRisingFactor() const { return m_flRisingFactor; }
	float GetShadingPercent() const { return m_flShadingPercent; }
	float GetEdgeDarken() const { return m_flEdgeDarken; }
	float GetCloudBrightness() const { return m_flCloudBrightness; }
	float GetSunPitch() const { return m_flSunPitch; }
	float GetSunYaw() const { return m_flSunYaw; }
	float GetSunSize() const { return m_flSunSize; }
	float GetMoonSize() const { return m_flMoonSize; }
	float GetStarIntensity() const { return m_flStarIntensity; }
	float GetMoonPhase() const { return m_flMoonPhase; }
	float GetTransitionTime() const { return m_flTransitionTime; }
	float GetManagerTransitionTime() const { return m_flManagerTransitionTime; }
	float GetSunAlpha() const { return m_flSunAlpha; }
	float GetMoonAlpha() const { return m_flMoonAlpha; }
	const Vector &GetSunColor() const { return m_vecSunColor; }
	const Vector &GetAmbientColor() const { return m_vecAmbientColor; }
	const Vector &GetMoonColor() const { return m_vecMoonColor; }
	const Vector &GetColorBias() const { return m_vecColorBias; }
	const Vector &GetMieDirection() const { return m_vecMieDirection; }

private:
	static CUtlVector<C_EnvProceduralSky *> s_Skies;
	bool m_bRenderEnabled;
	bool m_bProfileReady;
	float m_flProfileStart;
	float m_flProfileDuration;
	float m_flProfileFrom[PROCEDURAL_SKY_PROFILE_COMPONENTS];
	float m_flProfileTo[PROCEDURAL_SKY_PROFILE_COMPONENTS];

	bool m_bEnabled;
	bool m_bUseEnvironmentPreset;
	int m_nPreset;
	int m_nPresetDay;
	int m_nPresetNoon;
	int m_nPresetNight;
	int m_nPresetRain;
	int m_nPresetDawn;
	int m_nPresetAfternoon;
	int m_nPresetSunset;
	int m_nPresetDusk;
	int m_nCloudType;
	int m_nQuality;
	float m_flAtmosphereIntensity;
	float m_flTurbidity;
	float m_flRayleigh;
	float m_flMie;
	float m_flMieG;
	float m_flGroundAlbedo;
	float m_flCloudCoverageTop;
	float m_flCloudCoverageMiddle;
	float m_flCloudCoverageBottom;
	float m_flCloudDensity;
	float m_flCloudSize;
	float m_flDetailScale;
	float m_flCloudThickness;
	float m_flCloudHeight;
	float m_flPrecipitation;
	float m_flWindSpeed;
	float m_flWindDirection;
	float m_flRisingFactor;
	float m_flShadingPercent;
	float m_flEdgeDarken;
	float m_flCloudBrightness;
	float m_flSunPitch;
	float m_flSunYaw;
	float m_flSunSize;
	float m_flMoonSize;
	float m_flStarIntensity;
	float m_flMoonPhase;
	float m_flTransitionTime;
	float m_flManagerTransitionTime;
	float m_flSunAlpha;
	float m_flMoonAlpha;
	Vector m_vecSunColor;
	Vector m_vecAmbientColor;
	Vector m_vecMoonColor;
	Vector m_vecColorBias;
	Vector m_vecMieDirection;
};

// Renders the procedural cloud layer for the currently active world view.
// Called from the shared per-view world-render path after the view is pushed.
void RenderProceduralSkyForCurrentView( const Vector *pWorldOrigin = NULL );
class CViewSetup;
class CViewRender;
void PrepareProceduralCloudDepth( CViewRender &renderer, const CViewSetup &view );
void RenderProceduralCloudsForScene( const CViewSetup &view );

#endif // C_ENV_PROCEDURAL_SKY_H
