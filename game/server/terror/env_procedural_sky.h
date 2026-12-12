#ifndef ENV_PROCEDURAL_SKY_H
#define ENV_PROCEDURAL_SKY_H

#include "cbase.h"
#include "procedural_sky_shared.h"

class CEnvProceduralSky : public CBaseEntity
{
public:
	DECLARE_CLASS( CEnvProceduralSky, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CEnvProceduralSky();
	void Spawn() override;
	void OnRestore() override;
	int UpdateTransmitState() override;

	bool IsActive() const;
	Vector GetAmbientColor() const { return m_vecAmbientColor; }
	float GetAtmosphereIntensity() const { return m_flAtmosphereIntensity; }
	float GetCloudBrightness() const { return m_flCloudBrightness; }
	float GetCloudCoverageBottom() const { return m_flCloudCoverageBottom; }
	float GetCloudCoverageMiddle() const { return m_flCloudCoverageMiddle; }
	float GetCloudCoverageTop() const { return m_flCloudCoverageTop; }
	float GetCloudDensity() const { return m_flCloudDensity; }
	float GetCloudHeight() const { return m_flCloudHeight; }
	float GetCloudSize() const { return m_flCloudSize; }
	float GetCloudThickness() const { return m_flCloudThickness; }
	int GetCloudType() const { return m_nCloudType; }
	Vector GetColorBias() const { return m_vecColorBias; }
	float GetDetailScale() const { return m_flDetailScale; }
	float GetEdgeDarken() const { return m_flEdgeDarken; }
	float GetGroundAlbedo() const { return m_flGroundAlbedo; }
	float GetMie() const { return m_flMie; }
	float GetMieG() const { return m_flMieG; }
	float GetMoonAlpha() const { return m_flMoonAlpha; }
	Vector GetMoonColor() const { return m_vecMoonColor; }
	float GetMoonPhase() const { return m_flMoonPhase; }
	float GetMoonSize() const { return m_flMoonSize; }
	float GetPrecipitation() const { return m_flPrecipitation; }
	float GetRayleigh() const { return m_flRayleigh; }
	float GetRisingFactor() const { return m_flRisingFactor; }
	float GetShadingPercent() const { return m_flShadingPercent; }
	float GetStarIntensity() const { return m_flStarIntensity; }
	float GetSunAlpha() const { return m_flSunAlpha; }
	Vector GetSunColor() const { return m_vecSunColor; }
	float GetSunPitch() const { return m_flSunPitch; }
	float GetSunSize() const { return m_flSunSize; }
	float GetSunYaw() const { return m_flSunYaw; }
	float GetTurbidity() const { return m_flTurbidity; }
	float GetWindDirection() const { return m_flWindDirection; }
	float GetWindSpeed() const { return m_flWindSpeed; }
	void AtmosphereThink();
	void ApplyEnvironmentPreset( int environmentPreset );
	void SetPrecipitation( float precipitation );
	void SetManagerTransitionTime( float transitionTime );

private:
	void ReapplyDayNightManager( CBaseEntity *activator );
	void InputEnable( inputdata_t &input );
	void InputDisable( inputdata_t &input );
	void InputSetPreset( inputdata_t &input );
	void InputSetPresetName( inputdata_t &input );
	void InputSetEnvironmentPreset( inputdata_t &input );
	void InputSetUseEnvironmentPreset( inputdata_t &input );
	void InputSetCloudType( inputdata_t &input );
	void InputSetQuality( inputdata_t &input );
	void InputSetAtmosphereIntensity( inputdata_t &input );
	void InputSetTurbidity( inputdata_t &input );
	void InputSetRayleigh( inputdata_t &input );
	void InputSetMie( inputdata_t &input );
	void InputSetMieG( inputdata_t &input );
	void InputSetGroundAlbedo( inputdata_t &input );
	void InputSetCloudCoverageTop( inputdata_t &input );
	void InputSetCloudCoverageMiddle( inputdata_t &input );
	void InputSetCloudCoverageBottom( inputdata_t &input );
	void InputSetCloudDensity( inputdata_t &input );
	void InputSetCloudSize( inputdata_t &input );
	void InputSetDetailScale( inputdata_t &input );
	void InputSetCloudThickness( inputdata_t &input );
	void InputSetCloudHeight( inputdata_t &input );
	void InputSetPrecipitation( inputdata_t &input );
	void InputSetWindSpeed( inputdata_t &input );
	void InputSetWindDirection( inputdata_t &input );
	void InputSetRisingFactor( inputdata_t &input );
	void InputSetShadingPercent( inputdata_t &input );
	void InputSetEdgeDarken( inputdata_t &input );
	void InputSetCloudBrightness( inputdata_t &input );
	void InputSetSunPitch( inputdata_t &input );
	void InputSetSunYaw( inputdata_t &input );
	void InputSetSunSize( inputdata_t &input );
	void InputSetMoonSize( inputdata_t &input );
	void InputSetStarIntensity( inputdata_t &input );
	void InputSetMoonPhase( inputdata_t &input );
	void InputSetTransitionTime( inputdata_t &input );
	void InputSetSunColor( inputdata_t &input );
	void InputSetAmbientColor( inputdata_t &input );
	void InputSetSunAlpha( inputdata_t &input );
	void InputSetMoonAlpha( inputdata_t &input );
	void InputSetMoonColor( inputdata_t &input );
	void InputSetColorBias( inputdata_t &input );
	void InputSetMieDirection( inputdata_t &input );

	CNetworkVar( bool, m_bEnabled );
	CNetworkVar( bool, m_bRenderEnabled );
	CNetworkVar( bool, m_bProfileReady );
	CNetworkVar( float, m_flProfileStart );
	CNetworkVar( float, m_flProfileDuration );
	CNetworkArray( float, m_flProfileFrom, PROCEDURAL_SKY_PROFILE_COMPONENTS );
	CNetworkArray( float, m_flProfileTo, PROCEDURAL_SKY_PROFILE_COMPONENTS );
	CNetworkVar( bool, m_bUseEnvironmentPreset );
	CNetworkVar( int, m_nPreset );
	CNetworkVar( int, m_nPresetDay );
	CNetworkVar( int, m_nPresetNoon );
	CNetworkVar( int, m_nPresetNight );
	CNetworkVar( int, m_nPresetRain );
	CNetworkVar( int, m_nPresetDawn );
	CNetworkVar( int, m_nPresetAfternoon );
	CNetworkVar( int, m_nPresetSunset );
	CNetworkVar( int, m_nPresetDusk );
	CNetworkVar( int, m_nCloudType );
	CNetworkVar( int, m_nQuality );
	CNetworkVar( float, m_flAtmosphereIntensity );
	CNetworkVar( float, m_flTurbidity );
	CNetworkVar( float, m_flRayleigh );
	CNetworkVar( float, m_flMie );
	CNetworkVar( float, m_flMieG );
	CNetworkVar( float, m_flGroundAlbedo );
	CNetworkVar( float, m_flCloudCoverageTop );
	CNetworkVar( float, m_flCloudCoverageMiddle );
	CNetworkVar( float, m_flCloudCoverageBottom );
	CNetworkVar( float, m_flCloudDensity );
	CNetworkVar( float, m_flCloudSize );
	CNetworkVar( float, m_flDetailScale );
	CNetworkVar( float, m_flCloudThickness );
	CNetworkVar( float, m_flCloudHeight );
	CNetworkVar( float, m_flPrecipitation );
	CNetworkVar( float, m_flWindSpeed );
	CNetworkVar( float, m_flWindDirection );
	CNetworkVar( float, m_flRisingFactor );
	CNetworkVar( float, m_flShadingPercent );
	CNetworkVar( float, m_flEdgeDarken );
	CNetworkVar( float, m_flCloudBrightness );
	CNetworkVar( float, m_flSunPitch );
	CNetworkVar( float, m_flSunYaw );
	CNetworkVar( float, m_flSunSize );
	CNetworkVar( float, m_flMoonSize );
	CNetworkVar( float, m_flStarIntensity );
	CNetworkVar( float, m_flMoonPhase );
	CNetworkVar( float, m_flTransitionTime );
	CNetworkVar( float, m_flManagerTransitionTime );
	CNetworkVar( float, m_flSunAlpha );
	CNetworkVar( float, m_flMoonAlpha );
	CNetworkVector( m_vecSunColor );
	CNetworkVector( m_vecAmbientColor );
	CNetworkVector( m_vecMoonColor );
	CNetworkVector( m_vecColorBias );
	CNetworkVector( m_vecMieDirection );

	int m_nDefaultPreset;
	COutputEvent m_onEnabled;
	COutputEvent m_onDisabled;
	COutputInt m_onPresetChanged;
};

#endif // ENV_PROCEDURAL_SKY_H
