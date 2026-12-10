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
	int UpdateTransmitState() override;

	bool IsActive() const;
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
