#ifdef TERROR
#include "BaseVSShader.h"
#ifdef TERROR
extern void GetEnvironmentBakedLight( float (&out)[4], bool enabled );
#endif
#include "materialsystem/materialsystem_config.h"
#include "cpp_shader_constant_register_map.h"
#include "renderparm.h"

BEGIN_VS_SHADER( GrassBlades, "Lightmapped displacement geometry for the Grass shader" )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( GRASSDENSITY, SHADER_PARAM_TYPE_FLOAT, "55", "Blades per 64-by-64 world units" )
		SHADER_PARAM( GRASSHEIGHT, SHADER_PARAM_TYPE_VEC2, "[6 15]", "Minimum and maximum height in world units" )
		SHADER_PARAM( GRASSWIDTH, SHADER_PARAM_TYPE_VEC2, "[0.55 1.4]", "Minimum and maximum root width in world units" )
		SHADER_PARAM( GRASSROOTCOLOR, SHADER_PARAM_TYPE_COLOR, "[0.23 0.31 0.12]", "Root tint in sRGB" )
		SHADER_PARAM( GRASSTIPCOLOR, SHADER_PARAM_TYPE_COLOR, "[0.49 0.57 0.26]", "Tip tint in sRGB" )
		SHADER_PARAM( GRASSWIND, SHADER_PARAM_TYPE_FLOAT, "1", "Strength multiplier for env_wind" )
		SHADER_PARAM( GRASSDISTANCE, SHADER_PARAM_TYPE_VEC2, "[220 660]", "Full density and maximum distance in world units" )
		SHADER_PARAM( GRASSSLOPE, SHADER_PARAM_TYPE_FLOAT, "0.62", "Minimum upward component of the surface normal" )
		SHADER_PARAM( GRASSBLEND, SHADER_PARAM_TYPE_VEC2, "[0 1]", "Allowed interval of painted displacement alpha" )
		SHADER_PARAM( GRASSALPHAREF, SHADER_PARAM_TYPE_FLOAT, "0.42", "Alpha cutoff for optional blade albedo" )
		SHADER_PARAM( GRASSRECEIVESHADOWS, SHADER_PARAM_TYPE_BOOL, "1", "Receive cascaded sun shadows on blades" )
	END_SHADER_PARAMS

	SHADER_FALLBACK
	{
		return g_pHardwareConfig->SupportsPixelShaders_3_0() ? NULL : "Wireframe";
	}

	SHADER_INIT_PARAMS()
	{
		SET_FLAGS2( MATERIAL_VAR2_LIGHTING_LIGHTMAP );
		InitFloatParam( GRASSDENSITY, params, 55.0f );
		InitFloatParam( GRASSWIND, params, 1.0f );
		InitFloatParam( GRASSSLOPE, params, 0.62f );
		InitFloatParam( GRASSALPHAREF, params, 0.42f );
		InitIntParam( GRASSRECEIVESHADOWS, params, 1 );
		if ( !params[GRASSHEIGHT]->IsDefined() )
			params[GRASSHEIGHT]->SetVecValue( 6.0f, 15.0f );
		if ( !params[GRASSWIDTH]->IsDefined() )
			params[GRASSWIDTH]->SetVecValue( 0.55f, 1.4f );
		if ( !params[GRASSROOTCOLOR]->IsDefined() )
			params[GRASSROOTCOLOR]->SetVecValue( 0.23f, 0.31f, 0.12f );
		if ( !params[GRASSTIPCOLOR]->IsDefined() )
			params[GRASSTIPCOLOR]->SetVecValue( 0.49f, 0.57f, 0.26f );
		if ( !params[GRASSDISTANCE]->IsDefined() )
			params[GRASSDISTANCE]->SetVecValue( 220.0f, 660.0f );
		if ( !params[GRASSBLEND]->IsDefined() )
			params[GRASSBLEND]->SetVecValue( 0.0f, 1.0f );
	}

	SHADER_INIT
	{
		if ( params[BASETEXTURE]->IsDefined() )
			LoadTexture( BASETEXTURE, TEXTUREFLAGS_SRGB );
	}

	SHADER_DRAW
	{
		const bool bAlbedo = params[BASETEXTURE]->IsTexture();
		const bool bLDR = g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE;
		const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();

		SHADOW_STATE
		{
			SetInitialShadowState();
			pShaderShadow->EnableCulling( false );
			pShaderShadow->EnableAlphaWrites( true );
			pShaderShadow->EnableSRGBWrite( true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, bLDR );
			pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER1, true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER15, true );
			int texCoordSizes[] = { 4, 4, 2 };
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, ARRAYSIZE( texCoordSizes ), texCoordSizes, 0 );
			pShaderShadow->SetVertexShader( "grass_vs30", 0 );
			const int csmMode = g_pHardwareConfig->GetCSMShaderMode( config.GetCSMQualityMode() );
			pShaderShadow->SetPixelShader( "grass_ps30", csmMode ); // Four static modes, one dynamic combo.
			FogToFogColor();
		}

		DYNAMIC_STATE
		{
			pShaderAPI->BindStandardTexture( SHADER_SAMPLER0,
				bLDR ? TEXTURE_BINDFLAGS_SRGBREAD : TEXTURE_BINDFLAGS_NONE, TEXTURE_LIGHTMAP );
			if ( bAlbedo )
				BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_SRGBREAD, BASETEXTURE, FRAME );
			else
				pShaderAPI->BindStandardTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_WHITE );

			const Vector wind = pShaderAPI->GetVectorRenderingParameter( VECTOR_RENDERPARM_WIND_DIRECTION );
			const float windScale = clamp( params[GRASSWIND]->GetFloatValue(), 0.0f, 4.0f ) * 0.019f;
			const float x = wind.x * windScale, y = wind.y * windScale;
			const float attenuate = 1.0f / sqrtf( 1.0f + x * x + y * y );
			const float windData[4] = { x * attenuate, y * attenuate, float( pShaderAPI->CurrentTime() ), 0.0f };
			pShaderAPI->SetVertexShaderConstant( 48, windData );

			float root[4] = {}, tip[4] = {};
			params[GRASSROOTCOLOR]->GetVecValue( root, 3 );
			params[GRASSTIPCOLOR]->GetVecValue( tip, 3 );
			for ( int i = 0; i < 3; ++i )
			{
				root[i] = SrgbGammaToLinear( clamp( root[i], 0.0f, 1.0f ) );
				tip[i] = SrgbGammaToLinear( clamp( tip[i], 0.0f, 1.0f ) );
			}
			pShaderAPI->SetPixelShaderConstant( 0, root );
			pShaderAPI->SetPixelShaderConstant( 1, tip );

			const float controls[4] = {
				clamp( params[GRASSALPHAREF]->GetFloatValue(), 0.0f, 1.0f ),
				bAlbedo ? 1.0f : 0.0f,
				pShaderAPI->GetSceneFogMode() == MATERIAL_FOG_LINEAR_BELOW_FOG_Z ? 1.0f : 0.0f,
				pShaderAPI->ShouldWriteDepthToDestAlpha() ? 1.0f : 0.0f
			};
			pShaderAPI->SetPixelShaderConstant( 2, controls );
			float eye[4] = {};
			pShaderAPI->GetWorldSpaceCameraPosition( eye );
			pShaderAPI->SetPixelShaderConstant( PSREG_EYEPOS_SPEC_EXPONENT, eye );
			pShaderAPI->SetPixelShaderFogParams( PSREG_FOG_PARAMS );

			float bakedLight[4];
				GetEnvironmentBakedLight( bakedLight, config.nFullbright != 1 );
				pShaderAPI->SetPixelShaderConstant( 91, bakedLight, 1 );
				float csmControl[4] = { 0.0f, g_pHardwareConfig->GetCSMAccurateBlending() ? 1.0f : 0.0f, 0.0f, 0.0f };
			if ( params[GRASSRECEIVESHADOWS]->GetIntValue() && config.nFullbright != 1 &&
				pShaderAPI->IsCascadedShadowMapping() )
			{
				ITexture *pAtlas = NULL;
				const CascadedShadowMappingState_t &sun = pShaderAPI->GetCascadedShadowMappingState( &pAtlas, true );
				if ( pAtlas )
				{
					BindTexture( SHADER_SAMPLER15, TEXTURE_BINDFLAGS_SHADOWDEPTH, pAtlas );
					pShaderAPI->SetPixelShaderConstant( 64, &sun.m_vLightColor.x, CASCADED_SHADOW_MAPPING_CONSTANT_BUFFER_SIZE );
					pShaderAPI->SetPixelShaderConstant( 90, &sun.m_vEnvironmentSun.x, 1 );
					csmControl[0] = 1.0f;
				}
			}	
			pShaderAPI->SetPixelShaderConstant( 3, csmControl );
			pShaderAPI->SetVertexShaderIndex( 0 );
			pShaderAPI->SetPixelShaderIndex( 0 );
		}
		Draw();
	}
END_SHADER
#endif
