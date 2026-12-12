#ifndef LOGIC_DAY_NIGHT_CYCLE_MANAGER_H
#define LOGIC_DAY_NIGHT_CYCLE_MANAGER_H

#include "map_environment_shared.h"

class CEnvProceduralSky;

class LogicDayNightCycleManager : public CServerOnlyPointEntity
{
public:
	DECLARE_CLASS( LogicDayNightCycleManager, CServerOnlyPointEntity );
	DECLARE_DATADESC();

	LogicDayNightCycleManager();
	void Precache() override;
	void Spawn() override;
	void Activate() override;
	void OnRestore() override;
	void UpdateOnRemove() override;
	void OnRoundRestart();
	CEnvProceduralSky *FindProceduralSky() const;

private:
	void ApplyPreset( int preset, CBaseEntity *activator, bool force = false );
	void ApplyEnvironment( int preset, CBaseEntity *activator );
	int GetVisualPreset() const;
	void SetSky( string_t sky );
	void SetFog( int preset );
	void SetSkyCamera( int preset );
	void SetRain( bool enabled, CBaseEntity *activator );
	int GetPresetMask() const;

	void ApplySessionPreset( CBaseEntity *activator );
	void InputSetPreset( inputdata_t &input );
	void InputSetTransitionTime( inputdata_t &input );
	void InputSetRGB( inputdata_t &input );
	void InputSetLight( inputdata_t &input );
	void InputSetBakedLight( inputdata_t &input );
	void InputResetBakedLight( inputdata_t &input );
	void InputSetPresetName( inputdata_t &input );
	void InputNextTimeOfDay( inputdata_t &input );
	void InputPreviousTimeOfDay( inputdata_t &input );
	void InputReportEnvironment( inputdata_t &input );
	void InputEnableRain( inputdata_t &input );
	void InputDisableRain( inputdata_t &input );
	void InputFollowPresetRain( inputdata_t &input );
	void InputApplySessionPreset( inputdata_t &input );
	void InputRefreshEnvironment( inputdata_t &input );
	void InputSetDefault( inputdata_t &input );
	void InputSetRandom( inputdata_t &input );
	void InputSetDay( inputdata_t &input );
	void InputSetNoon( inputdata_t &input );
	void InputSetNight( inputdata_t &input );
	void InputSetRain( inputdata_t &input );
	void InputSetDawn( inputdata_t &input );
	void InputSetAfternoon( inputdata_t &input );
	void InputSetSunset( inputdata_t &input );
	void InputSetDusk( inputdata_t &input );

	bool m_allowPlayerSelection;
	bool m_initialized;
	int m_presetMask;
	int m_weatherPresetMask;
	int m_defaultPreset;
	int m_activePreset;
	enum RainMode { PresetRain = 0, ForceDry, ForceRain };
	int m_rainMode;
	bool WantsRain() const;
	void SetRainMode( RainMode mode, CBaseEntity *activator );
	void StepTimeOfDay( int step, CBaseEntity *activator );
	string_t m_sunName;
	string_t m_rainName;
	string_t m_proceduralSkyName;
	float m_flTransitionTime;
	string_t m_originalSky;
	string_t m_defaultFog;
	string_t m_defaultSkyCamera;
	string_t m_skyCameras[MapEnvironment::PresetCount];
	string_t m_fogNames[MapEnvironment::PresetCount];
	string_t m_skies[MapEnvironment::PresetCount];
	string_t m_sunAngles[MapEnvironment::PresetCount];
	string_t m_sunColors[MapEnvironment::PresetCount];
	string_t m_bakedLights[MapEnvironment::PresetCount];

	COutputEvent m_onDefault;
	COutputEvent m_onDay;
	COutputEvent m_onNoon;
	COutputEvent m_onNight;
	COutputEvent m_onRain;
	COutputEvent m_onDawn;
	COutputEvent m_onAfternoon;
	COutputEvent m_onSunset;
	COutputEvent m_onDusk;
	COutputEvent m_onRainStart;
	COutputEvent m_onRainEnd;
	COutputInt m_onPresetChanged;
	COutputInt m_onSelectionChanged;
	COutputInt m_onSelectionReported;
	COutputInt m_onPresetReported;
	COutputInt m_onRainReported;
};

#endif
