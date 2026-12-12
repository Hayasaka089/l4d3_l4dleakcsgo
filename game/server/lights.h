//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef LIGHTS_H
#define LIGHTS_H
#ifdef _WIN32
#pragma once
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CLight : public CPointEntity
{
public:
	DECLARE_CLASS( CLight, CPointEntity );

	bool	KeyValue( const char *szKeyName, const char *szValue );
	void	Spawn( void );
	void	FadeThink( void );
	void	Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	
	void	TurnOn( void );
	void	TurnOff( void );
	void	Toggle( void );

	// Input handlers
	void	InputSetPattern( inputdata_t &inputdata );
	void	InputFadeToPattern( inputdata_t &inputdata );

	void	InputToggle( inputdata_t &inputdata );
	void	InputTurnOn( inputdata_t &inputdata );
	void	InputTurnOff( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	int		m_iStyle;
	int		m_iDefaultStyle;
	string_t m_iszPattern;
	char	m_iCurrentFade;
	char	m_iTargetFade;
};

#ifdef TERROR
#include "env_cascade_light.h"

class CLightEnvironmentDynamic : public CCascadeLight
{
public:
	DECLARE_CLASS( CLightEnvironmentDynamic, CCascadeLight );
	DECLARE_DATADESC();

	CLightEnvironmentDynamic();
	void Spawn() override;
	bool KeyValue( const char *key, const char *value ) override;
	void OnRestore() override;
	void UpdateOnRemove() override;

	static CLightEnvironmentDynamic *FindForMap( string_t name );
	void ApplyPreset( string_t angles, string_t light, const char *bakedLight = NULL, CBaseEntity *activator = NULL );
	bool SetLight( const char *value );
	bool SetBakedLight( const char *value, CBaseEntity *activator = NULL );
	void ResetBakedLight( CBaseEntity *activator = NULL );
	void ResetPreset( bool useBakedSun = false, CBaseEntity *activator = NULL );

private:
	static bool ParseLight( const char *value, color32 &color, float &brightness );
	void UpdateSun();
	void InputSetAngles( inputdata_t &input );
	void InputSetPitch( inputdata_t &input );
	void InputSetLight( inputdata_t &input );
	void InputSetBakedLight( inputdata_t &input );
	void InputResetBakedLight( inputdata_t &input );
	void InputSetColor( inputdata_t &input );
	void InputSetBrightness( inputdata_t &input );
	void InputSetLightColorScale( inputdata_t &input );
	void InputSetShadowDistance( inputdata_t &input );
	void InputTurnOn( inputdata_t &input );
	void InputTurnOff( inputdata_t &input );
	void InputToggle( inputdata_t &input );

	QAngle m_angles;
	color32 m_color;
	float m_brightness;
	float m_distance;
	bool m_startDisabled;
	bool m_hasPitch;
	bool m_enabled;
	QAngle m_initialAngles;
	color32 m_initialColor;
	float m_initialBrightness;
	float m_initialDistance;
	int m_bakedLight;
	int m_initialBakedLight;
	COutputEvent m_onBakedLightChanged;
};
#endif

#endif // LIGHTS_H
