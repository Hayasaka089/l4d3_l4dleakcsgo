// Combo metadata for pbr_ps30.fxc. Keep the order in sync with the shader directives.
#include "shaderlib/cshader.h"

class pbr_ps30_Static_Index
{
public:
	explicit pbr_ps30_Static_Index( IShaderShadow *, IMaterialVar ** ) {}
	void SetFLASHLIGHT( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_FLASHLIGHT = value;
	}
	void SetFLASHLIGHTDEPTHFILTERMODE( int value )
	{
		Assert( value >= 0 && value <= 3 );
		m_FLASHLIGHTDEPTHFILTERMODE = value;
	}
	void SetLIGHTMAPPED( int value )
	{
		Assert( value >= 0 && value <= 2 );
		m_LIGHTMAPPED = value;
	}
	void SetCSM_MODE( int value )
	{
		Assert( value >= 0 && value <= 3 );
		m_CSM_MODE = value;
	}
	void SetUSEENVAMBIENT( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_USEENVAMBIENT = value;
	}
	void SetEMISSIVE( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_EMISSIVE = value;
	}
	void SetSPECULAR( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_SPECULAR = value;
	}
	void SetPARALLAXOCCLUSION( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_PARALLAXOCCLUSION = value;
	}
	int GetIndex() const { return 80 * ( m_FLASHLIGHT - 0 ) + 160 * ( m_FLASHLIGHTDEPTHFILTERMODE - 0 ) + 640 * ( m_LIGHTMAPPED - 0 ) + 1920 * ( m_CSM_MODE - 0 ) + 7680 * ( m_USEENVAMBIENT - 0 ) + 15360 * ( m_EMISSIVE - 0 ) + 30720 * ( m_SPECULAR - 0 ) + 61440 * ( m_PARALLAXOCCLUSION - 0 ); }

private:
	int m_FLASHLIGHT = 0;
	int m_FLASHLIGHTDEPTHFILTERMODE = 0;
	int m_LIGHTMAPPED = 0;
	int m_CSM_MODE = 0;
	int m_USEENVAMBIENT = 0;
	int m_EMISSIVE = 0;
	int m_SPECULAR = 0;
	int m_PARALLAXOCCLUSION = 0;
};
#define shaderStaticTest_pbr_ps30 psh_forgot_to_set_static_FLASHLIGHT + psh_forgot_to_set_static_FLASHLIGHTDEPTHFILTERMODE + psh_forgot_to_set_static_LIGHTMAPPED + psh_forgot_to_set_static_CSM_MODE + psh_forgot_to_set_static_USEENVAMBIENT + psh_forgot_to_set_static_EMISSIVE + psh_forgot_to_set_static_SPECULAR + psh_forgot_to_set_static_PARALLAXOCCLUSION + 0

static const ShaderComboInformation_t pbr_ps30_StaticCombos[] =
{
	{ "FLASHLIGHT", 0, 1 },
	{ "FLASHLIGHTDEPTHFILTERMODE", 0, 3 },
	{ "LIGHTMAPPED", 0, 2 },
	{ "CSM_MODE", 0, 3 },
	{ "USEENVAMBIENT", 0, 1 },
	{ "EMISSIVE", 0, 1 },
	{ "SPECULAR", 0, 1 },
	{ "PARALLAXOCCLUSION", 0, 1 },
};

class pbr_ps30_Dynamic_Index
{
public:
	explicit pbr_ps30_Dynamic_Index( IShaderDynamicAPI * ) {}
	void SetWRITEWATERFOGTODESTALPHA( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_WRITEWATERFOGTODESTALPHA = value;
	}
	void SetPIXELFOGTYPE( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_PIXELFOGTYPE = value;
	}
	void SetNUM_LIGHTS( int value )
	{
		Assert( value >= 0 && value <= 4 );
		m_NUM_LIGHTS = value;
	}
	void SetWRITE_DEPTH_TO_DESTALPHA( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_WRITE_DEPTH_TO_DESTALPHA = value;
	}
	void SetFLASHLIGHTSHADOWS( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_FLASHLIGHTSHADOWS = value;
	}
	int GetIndex() const { return 1 * ( m_WRITEWATERFOGTODESTALPHA - 0 ) + 2 * ( m_PIXELFOGTYPE - 0 ) + 4 * ( m_NUM_LIGHTS - 0 ) + 20 * ( m_WRITE_DEPTH_TO_DESTALPHA - 0 ) + 40 * ( m_FLASHLIGHTSHADOWS - 0 ); }

private:
	int m_WRITEWATERFOGTODESTALPHA = 0;
	int m_PIXELFOGTYPE = 0;
	int m_NUM_LIGHTS = 0;
	int m_WRITE_DEPTH_TO_DESTALPHA = 0;
	int m_FLASHLIGHTSHADOWS = 0;
};
#define shaderDynamicTest_pbr_ps30 psh_forgot_to_set_dynamic_WRITEWATERFOGTODESTALPHA + psh_forgot_to_set_dynamic_PIXELFOGTYPE + psh_forgot_to_set_dynamic_NUM_LIGHTS + psh_forgot_to_set_dynamic_WRITE_DEPTH_TO_DESTALPHA + psh_forgot_to_set_dynamic_FLASHLIGHTSHADOWS + 0

static const ShaderComboInformation_t pbr_ps30_DynamicCombos[] =
{
	{ "WRITEWATERFOGTODESTALPHA", 0, 1 },
	{ "PIXELFOGTYPE", 0, 1 },
	{ "NUM_LIGHTS", 0, 4 },
	{ "WRITE_DEPTH_TO_DESTALPHA", 0, 1 },
	{ "FLASHLIGHTSHADOWS", 0, 1 },
};

static const ShaderComboSemantics_t pbr_ps30_Semantics =
{
	"pbr_ps30", pbr_ps30_DynamicCombos, 5, pbr_ps30_StaticCombos, 8
};

class pbr_ps30_Register
{
public:
	pbr_ps30_Register() { GetShaderDLL()->AddShaderComboInformation( &pbr_ps30_Semantics ); }
};

static pbr_ps30_Register s_pbr_ps30_Register;
