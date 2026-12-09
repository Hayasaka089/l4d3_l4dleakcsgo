// Combo metadata for pbr_vs20b.fxc. Keep the order in sync with the shader directives.
#include "shaderlib/cshader.h"

class pbr_vs20b_Static_Index
{
public:
	explicit pbr_vs20b_Static_Index( IShaderShadow *, IMaterialVar ** ) {}
	void SetLIGHTMAPPED( int value )
	{
		Assert( value >= 0 && value <= 2 );
		m_LIGHTMAPPED = value;
	}
	int GetIndex() const { return 80 * ( m_LIGHTMAPPED - 0 ); }

private:
	int m_LIGHTMAPPED = 0;
};
#define shaderStaticTest_pbr_vs20b vsh_forgot_to_set_static_LIGHTMAPPED + 0

static const ShaderComboInformation_t pbr_vs20b_StaticCombos[] =
{
	{ "LIGHTMAPPED", 0, 2 },
};

class pbr_vs20b_Dynamic_Index
{
public:
	explicit pbr_vs20b_Dynamic_Index( IShaderDynamicAPI * ) {}
	void SetCOMPRESSED_VERTS( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_COMPRESSED_VERTS = value;
	}
	void SetDOWATERFOG( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_DOWATERFOG = value;
	}
	void SetSKINNING( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_SKINNING = value;
	}
	void SetLIGHTING_PREVIEW( int value )
	{
		Assert( value >= 0 && value <= 1 );
		m_LIGHTING_PREVIEW = value;
	}
	void SetNUM_LIGHTS( int value )
	{
		Assert( value >= 0 && value <= 4 );
		m_NUM_LIGHTS = value;
	}
	int GetIndex() const { return 1 * ( m_COMPRESSED_VERTS - 0 ) + 2 * ( m_DOWATERFOG - 0 ) + 4 * ( m_SKINNING - 0 ) + 8 * ( m_LIGHTING_PREVIEW - 0 ) + 16 * ( m_NUM_LIGHTS - 0 ); }

private:
	int m_COMPRESSED_VERTS = 0;
	int m_DOWATERFOG = 0;
	int m_SKINNING = 0;
	int m_LIGHTING_PREVIEW = 0;
	int m_NUM_LIGHTS = 0;
};
#define shaderDynamicTest_pbr_vs20b vsh_forgot_to_set_dynamic_COMPRESSED_VERTS + vsh_forgot_to_set_dynamic_DOWATERFOG + vsh_forgot_to_set_dynamic_SKINNING + vsh_forgot_to_set_dynamic_LIGHTING_PREVIEW + vsh_forgot_to_set_dynamic_NUM_LIGHTS + 0

static const ShaderComboInformation_t pbr_vs20b_DynamicCombos[] =
{
	{ "COMPRESSED_VERTS", 0, 1 },
	{ "DOWATERFOG", 0, 1 },
	{ "SKINNING", 0, 1 },
	{ "LIGHTING_PREVIEW", 0, 1 },
	{ "NUM_LIGHTS", 0, 4 },
};

static const ShaderComboSemantics_t pbr_vs20b_Semantics =
{
	"pbr_vs20b", pbr_vs20b_DynamicCombos, 5, pbr_vs20b_StaticCombos, 1
};

class pbr_vs20b_Register
{
public:
	pbr_vs20b_Register() { GetShaderDLL()->AddShaderComboInformation( &pbr_vs20b_Semantics ); }
};

static pbr_vs20b_Register s_pbr_vs20b_Register;
