//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: spawn and think functions for editor-placed lights
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#ifdef TERROR
#include "env_cascade_light.h"
#endif
#include "lights.h"
#include "world.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( light, CLight );

BEGIN_DATADESC( CLight )

	DEFINE_FIELD( m_iCurrentFade, FIELD_CHARACTER),
	DEFINE_FIELD( m_iTargetFade, FIELD_CHARACTER),

	DEFINE_KEYFIELD( m_iStyle, FIELD_INTEGER, "style" ),
	DEFINE_KEYFIELD( m_iDefaultStyle, FIELD_INTEGER, "defaultstyle" ),
	DEFINE_KEYFIELD( m_iszPattern, FIELD_STRING, "pattern" ),

	// Fuctions
	DEFINE_FUNCTION( FadeThink ),

	// Inputs
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPattern", InputSetPattern ),
	DEFINE_INPUTFUNC( FIELD_STRING, "FadeToPattern", InputFadeToPattern ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"Toggle", InputToggle ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"TurnOn", InputTurnOn ),
	DEFINE_INPUTFUNC( FIELD_VOID,	"TurnOff", InputTurnOff ),

END_DATADESC()



//
// Cache user-entity-field values until spawn is called.
//
bool CLight::KeyValue( const char *szKeyName, const char *szValue )
{
	if (FStrEq(szKeyName, "pitch"))
	{
		QAngle angles = GetAbsAngles();
		angles.x = atof(szValue);
		SetAbsAngles( angles );
	}
	else
	{
		return BaseClass::KeyValue( szKeyName, szValue );
	}

	return true;
}

// Light entity
// If targeted, it will toggle between on or off.
void CLight::Spawn( void )
{
	if (!GetEntityName())
	{       // inert light
		UTIL_Remove( this );
		return;
	}
	
	if (m_iStyle >= 32)
	{
		if ( m_iszPattern == NULL_STRING && m_iDefaultStyle > 0 )
		{
			m_iszPattern = MAKE_STRING(GetDefaultLightstyleString(m_iDefaultStyle));
		}

		if (FBitSet(m_spawnflags, SF_LIGHT_START_OFF))
			engine->LightStyle(m_iStyle, "a");
		else if (m_iszPattern != NULL_STRING)
			engine->LightStyle(m_iStyle, (char *)STRING( m_iszPattern ));
		else
			engine->LightStyle(m_iStyle, "m");
	}
}


void CLight::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if (m_iStyle >= 32)
	{
		if ( !ShouldToggle( useType, !FBitSet(m_spawnflags, SF_LIGHT_START_OFF) ) )
			return;

		Toggle();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Turn the light on
//-----------------------------------------------------------------------------
void CLight::TurnOn( void )
{
	if ( m_iszPattern != NULL_STRING )
	{
		engine->LightStyle( m_iStyle, (char *) STRING( m_iszPattern ) );
	}
	else
	{
		engine->LightStyle( m_iStyle, "m" );
	}

	CLEARBITS( m_spawnflags, SF_LIGHT_START_OFF );
}

//-----------------------------------------------------------------------------
// Purpose: Turn the light off
//-----------------------------------------------------------------------------
void CLight::TurnOff( void )
{
	engine->LightStyle( m_iStyle, "a" );
	SETBITS( m_spawnflags, SF_LIGHT_START_OFF );
}

//-----------------------------------------------------------------------------
// Purpose: Toggle the light on/off
//-----------------------------------------------------------------------------
void CLight::Toggle( void )
{
	//Toggle it
	if ( FBitSet( m_spawnflags, SF_LIGHT_START_OFF ) )
	{
		TurnOn();
	}
	else
	{
		TurnOff();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Handle the "turnon" input handler
// Input  : &inputdata - 
//-----------------------------------------------------------------------------
void CLight::InputTurnOn( inputdata_t &inputdata )
{
	TurnOn();
}

//-----------------------------------------------------------------------------
// Purpose: Handle the "turnoff" input handler
// Input  : &inputdata - 
//-----------------------------------------------------------------------------
void CLight::InputTurnOff( inputdata_t &inputdata )
{
	TurnOff();
}

//-----------------------------------------------------------------------------
// Purpose: Handle the "toggle" input handler
// Input  : &inputdata - 
//-----------------------------------------------------------------------------
void CLight::InputToggle( inputdata_t &inputdata )
{
	Toggle();
}

//-----------------------------------------------------------------------------
// Purpose: Input handler for setting a light pattern
//-----------------------------------------------------------------------------
void CLight::InputSetPattern( inputdata_t &inputdata )
{
	m_iszPattern = inputdata.value.StringID();
	engine->LightStyle(m_iStyle, (char *)STRING( m_iszPattern ));

	// Light is on if pattern is set
	CLEARBITS(m_spawnflags, SF_LIGHT_START_OFF);
}


//-----------------------------------------------------------------------------
// Purpose: Input handler for fading from first value in old pattern to 
//			first value in new pattern
//-----------------------------------------------------------------------------
void CLight::InputFadeToPattern( inputdata_t &inputdata )
{
	m_iCurrentFade	= (STRING(m_iszPattern))[0];
	m_iTargetFade	= inputdata.value.String()[0];
	m_iszPattern	= inputdata.value.StringID();
	SetThink(&CLight::FadeThink);
	SetNextThink( gpGlobals->curtime );

	// Light is on if pattern is set
	CLEARBITS(m_spawnflags, SF_LIGHT_START_OFF);
}


//------------------------------------------------------------------------------
// Purpose : Fade light to new starting pattern value then stop thinking
//------------------------------------------------------------------------------
void CLight::FadeThink(void)
{
	if (m_iCurrentFade < m_iTargetFade)
	{
		m_iCurrentFade++;
	}
	else if (m_iCurrentFade > m_iTargetFade)
	{
		m_iCurrentFade--;
	}

	// If we're done fading instantiate our light pattern and stop thinking
	if (m_iCurrentFade == m_iTargetFade)
	{
		engine->LightStyle(m_iStyle, (char *)STRING( m_iszPattern ));
		SetNextThink( TICK_NEVER_THINK );
	}
	// Otherwise instantiate our current fade value and keep thinking
	else
	{
		char sCurString[2];
		sCurString[0] = m_iCurrentFade;
		sCurString[1] = 0;
		engine->LightStyle(m_iStyle, sCurString);

		// UNDONE: Consider making this settable war to control fade speed
		SetNextThink( gpGlobals->curtime + 0.1f );
	}
}

//
// shut up spawn functions for new spotlights
//
LINK_ENTITY_TO_CLASS( light_spot, CLight );
LINK_ENTITY_TO_CLASS( light_glspot, CLight );
LINK_ENTITY_TO_CLASS( light_directional, CLight );


class CEnvLight : public CLight
{
public:
	DECLARE_CLASS( CEnvLight, CLight );

	bool	KeyValue( const char *szKeyName, const char *szValue ); 
	void	Spawn( void );
};

LINK_ENTITY_TO_CLASS( light_environment, CEnvLight );

bool CEnvLight::KeyValue( const char *szKeyName, const char *szValue )
{
#ifdef TERROR
	if ( FStrEq( szKeyName, "_light" ) )
	{
		int light[4] = { 255, 255, 255, 255 };
		V_StringToIntArray( light, ARRAYSIZE( light ), szValue );
		CCascadeLight::SetLightColor( light[0], light[1], light[2], light[3] );
	}
	else if ( FStrEq( szKeyName, "pitch" ) )
		CCascadeLight::SetEnvLightShadowPitch( atof( szValue ) );
#endif
	if ( !FStrEq( szKeyName, "_light" ) )
		return BaseClass::KeyValue( szKeyName, szValue );

	return true;
}

void CEnvLight::Spawn( void )
{
	BaseClass::Spawn();
#ifdef TERROR
	CCascadeLight::SetEnvLightShadowAngles( GetAbsAngles() );
#endif
}

#ifdef TERROR
LINK_ENTITY_TO_CLASS( light_environment_dynamic, CLightEnvironmentDynamic );
extern ConVar sv_environment_baked_light;
static const int kNeutralBakedLight = 0x808080;

static bool ParseBakedLight( const char *value, int &packed )
{
	int r, g, b;
	float intensity;
	char trailing;
	if ( !value || sscanf( value, "%d %d %d %f %c", &r, &g, &b, &intensity, &trailing ) != 4 || !IsFinite( intensity ) )
		return false;
	const float scale = clamp( intensity, 0.0f, 510.0f ) * ( 128.0f / ( 255.0f * 255.0f ) );
	const int red = clamp( (int)( clamp( r, 0, 255 ) * scale + 0.5f ), 0, 255 );
	const int green = clamp( (int)( clamp( g, 0, 255 ) * scale + 0.5f ), 0, 255 );
	const int blue = clamp( (int)( clamp( b, 0, 255 ) * scale + 0.5f ), 0, 255 );
	packed = ( red << 16 ) | ( green << 8 ) | blue;
	return true;
}

BEGIN_DATADESC( CLightEnvironmentDynamic )
	DEFINE_KEYFIELD( m_startDisabled, FIELD_BOOLEAN, "StartDisabled" ),
	DEFINE_FIELD( m_angles, FIELD_VECTOR ),
	DEFINE_FIELD( m_color, FIELD_COLOR32 ),
	DEFINE_FIELD( m_brightness, FIELD_FLOAT ),
	DEFINE_FIELD( m_distance, FIELD_FLOAT ),
	DEFINE_FIELD( m_enabled, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hasPitch, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_initialAngles, FIELD_VECTOR ),
	DEFINE_FIELD( m_initialColor, FIELD_COLOR32 ),
	DEFINE_FIELD( m_initialBrightness, FIELD_FLOAT ),
	DEFINE_FIELD( m_initialDistance, FIELD_FLOAT ),
	DEFINE_FIELD( m_bakedLight, FIELD_INTEGER ),
	DEFINE_FIELD( m_initialBakedLight, FIELD_INTEGER ),
	DEFINE_OUTPUT( m_onBakedLightChanged, "OnBakedLightChanged" ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetAngles", InputSetAngles ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetPitch", InputSetPitch ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetLight", InputSetLight ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetBakedLight", InputSetBakedLight ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ResetBakedLight", InputResetBakedLight ),
	DEFINE_INPUTFUNC( FIELD_COLOR32, "Color", InputSetColor ),
	DEFINE_INPUTFUNC( FIELD_COLOR32, "LightColor", InputSetColor ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "Brightness", InputSetBrightness ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "LightColorScale", InputSetLightColorScale ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetShadowDistance", InputSetShadowDistance ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputTurnOn ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputTurnOff ),
	DEFINE_INPUTFUNC( FIELD_VOID, "TurnOn", InputTurnOn ),
	DEFINE_INPUTFUNC( FIELD_VOID, "TurnOff", InputTurnOff ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Toggle", InputToggle ),
END_DATADESC()

CLightEnvironmentDynamic::CLightEnvironmentDynamic()
	: m_angles( 45.0f, 0.0f, 0.0f ), m_brightness( 255.0f ), m_distance( 2000.0f ),
	  m_startDisabled( false ), m_hasPitch( false ), m_enabled( true ),
	  m_bakedLight( kNeutralBakedLight ), m_initialBakedLight( kNeutralBakedLight )
{
	m_color.r = m_color.g = m_color.b = m_color.a = 255;
}

bool CLightEnvironmentDynamic::ParseLight( const char *value, color32 &color, float &brightness )
{
	int r, g, b;
	float intensity;
	if ( sscanf( value, "%d %d %d %f", &r, &g, &b, &intensity ) != 4 || !IsFinite( intensity ) )
		return false;
	color.r = clamp( r, 0, 255 );
	color.g = clamp( g, 0, 255 );
	color.b = clamp( b, 0, 255 );
	color.a = 255;
	brightness = clamp( intensity, 0.0f, 4096.0f );
	return true;
}

bool CLightEnvironmentDynamic::KeyValue( const char *key, const char *value )
{
	if ( FStrEq( key, "_bakedlight" ) )
	{
		ParseBakedLight( value, m_bakedLight );
		return true;
	}
	if ( FStrEq( key, "_light" ) )
	{
		ParseLight( value, m_color, m_brightness );
		return true;
	}
	if ( FStrEq( key, "angles" ) )
	{
		QAngle angles;
		UTIL_StringToVector( angles.Base(), value );
		m_angles.y = angles.y;
		m_angles.z = angles.z;
		if ( !m_hasPitch )
			m_angles.x = angles.x;
		return true;
	}
	if ( FStrEq( key, "pitch" ) )
	{
		const float pitch = atof( value );
		if ( IsFinite( pitch ) )
		{
			m_hasPitch = true;
			m_angles.x = clamp( -pitch, -90.0f, 90.0f );
		}
		return true;
	}
	if ( FStrEq( key, "maxshadowdistance" ) )
	{
		const float distance = atof( value );
		if ( IsFinite( distance ) )
			m_distance = clamp( distance, 128.0f, 10000.0f );
		return true;
	}
	return BaseClass::KeyValue( key, value );
}

void CLightEnvironmentDynamic::Spawn()
{
	BaseClass::Spawn();
	m_initialAngles = m_angles;
	m_initialColor = m_color;
	m_initialBrightness = m_brightness;
	m_initialDistance = m_distance;
	m_initialBakedLight = m_bakedLight;
	ResetPreset();
}

void CLightEnvironmentDynamic::OnRestore()
{
	BaseClass::OnRestore();
	sv_environment_baked_light.SetValue( m_bakedLight );
	if ( IsDynamicEnvironment() )
		UpdateSun();
	else
		UseBakedEnvironmentSun( m_distance, m_enabled );
}

void CLightEnvironmentDynamic::UpdateOnRemove()
{
	if ( g_pCascadeLight == this )
		sv_environment_baked_light.SetValue( kNeutralBakedLight );
	BaseClass::UpdateOnRemove();
}

CLightEnvironmentDynamic *CLightEnvironmentDynamic::FindForMap( string_t name )
{
	CLightEnvironmentDynamic *sun = NULL;
	CBaseEntity *entity = NULL;
	while ( ( entity = gEntList.FindEntityByClassname( entity, "light_environment_dynamic" ) ) != NULL )
	{
		if ( entity->IsMarkedForDeletion() )
			continue;
		if ( sun )
			return NULL;
		sun = static_cast<CLightEnvironmentDynamic *>( entity );
	}
	if ( sun && name != NULL_STRING && Q_stricmp( STRING( sun->GetEntityName() ), STRING( name ) ) )
		return NULL;
	return sun;
}

void CLightEnvironmentDynamic::ApplyPreset( string_t angles, string_t light, const char *bakedLight, CBaseEntity *activator )
{
	const int previousBakedLight = m_bakedLight;
	m_angles = m_initialAngles;
	m_color = m_initialColor;
	m_brightness = m_initialBrightness;
	if ( angles != NULL_STRING && *STRING( angles ) )
		UTIL_StringToVector( m_angles.Base(), STRING( angles ) );
	if ( light != NULL_STRING )
		ParseLight( STRING( light ), m_color, m_brightness );
	m_bakedLight = m_initialBakedLight;
	if ( bakedLight && *bakedLight && !ParseBakedLight( bakedLight, m_bakedLight ) )
		Warning( "light_environment_dynamic: invalid baked light '%s'\n", bakedLight );
	sv_environment_baked_light.SetValue( m_bakedLight );
	m_enabled = true;
	UpdateSun();
	if ( previousBakedLight != m_bakedLight )
		m_onBakedLightChanged.FireOutput( activator, this );
}

void CLightEnvironmentDynamic::ResetPreset( bool useBakedSun, CBaseEntity *activator )
{
	const int previousBakedLight = m_bakedLight;
	m_angles = m_initialAngles;
	m_color = m_initialColor;
	m_brightness = m_initialBrightness;
	m_distance = m_initialDistance;
	m_enabled = !m_startDisabled;
	m_bakedLight = useBakedSun ? kNeutralBakedLight : m_initialBakedLight;
	sv_environment_baked_light.SetValue( m_bakedLight );
	if ( useBakedSun )
		UseBakedEnvironmentSun( m_distance, m_enabled );
	else
		UpdateSun();
	if ( previousBakedLight != m_bakedLight )
		m_onBakedLightChanged.FireOutput( activator, this );
}

void CLightEnvironmentDynamic::UpdateSun()
{
	if ( !m_angles.IsValid() )
		m_angles.Init( 45.0f, 0.0f, 0.0f );
	SetEnvironmentSun( m_angles, m_color, m_brightness, m_distance, m_enabled );
}

void CLightEnvironmentDynamic::InputSetAngles( inputdata_t &input )
{
	QAngle angles;
	UTIL_StringToVector( angles.Base(), input.value.String() );
	if ( angles.IsValid() )
	{
		m_angles = angles;
		UpdateSun();
	}
}

void CLightEnvironmentDynamic::InputSetPitch( inputdata_t &input )
{
	const float pitch = input.value.Float();
	if ( IsFinite( pitch ) )
	{
		m_angles.x = clamp( -pitch, -90.0f, 90.0f );
		UpdateSun();
	}
}

bool CLightEnvironmentDynamic::SetLight( const char *value )
{
	if ( !value || !ParseLight( value, m_color, m_brightness ) )
		return false;
	UpdateSun();
	return true;
}

void CLightEnvironmentDynamic::InputSetLight( inputdata_t &input )
{
	SetLight( input.value.String() );
}

bool CLightEnvironmentDynamic::SetBakedLight( const char *value, CBaseEntity *activator )
{
	const int previousBakedLight = m_bakedLight;
	if ( !ParseBakedLight( value, m_bakedLight ) )
	{
		Warning( "light_environment_dynamic: invalid baked light '%s'\n", value ? value : "" );
		return false;
	}
	sv_environment_baked_light.SetValue( m_bakedLight );
	if ( previousBakedLight != m_bakedLight )
		m_onBakedLightChanged.FireOutput( activator, this );
	return true;
}

void CLightEnvironmentDynamic::ResetBakedLight( CBaseEntity *activator )
{
	SetBakedLight( "255 255 255 255", activator );
}

void CLightEnvironmentDynamic::InputSetBakedLight( inputdata_t &input )
{
	SetBakedLight( input.value.String(), input.pActivator );
}

void CLightEnvironmentDynamic::InputResetBakedLight( inputdata_t &input )
{
	ResetBakedLight( input.pActivator );
}

void CLightEnvironmentDynamic::InputSetColor( inputdata_t &input )
{
	m_color = input.value.Color32();
	UpdateSun();
}

void CLightEnvironmentDynamic::InputSetBrightness( inputdata_t &input )
{
	const float brightness = input.value.Float();
	if ( IsFinite( brightness ) )
	{
		m_brightness = clamp( brightness, 0.0f, 4096.0f );
		UpdateSun();
	}
}

void CLightEnvironmentDynamic::InputSetLightColorScale( inputdata_t &input )
{
	m_brightness = clamp( input.value.Int(), 0, 4096 );
	UpdateSun();
}

void CLightEnvironmentDynamic::InputSetShadowDistance( inputdata_t &input )
{
	const float distance = input.value.Float();
	if ( IsFinite( distance ) )
	{
		m_distance = clamp( distance, 128.0f, 10000.0f );
		UpdateSun();
	}
}

void CLightEnvironmentDynamic::InputTurnOn( inputdata_t &input )
{
	m_enabled = true;
	UpdateSun();
}

void CLightEnvironmentDynamic::InputTurnOff( inputdata_t &input )
{
	m_enabled = false;
	UpdateSun();
}

void CLightEnvironmentDynamic::InputToggle( inputdata_t &input )
{
	m_enabled = !m_enabled;
	UpdateSun();
}
#endif
