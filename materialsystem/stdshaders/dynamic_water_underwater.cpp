// Dynamic-water-only optical interface; leave the retail Water shader intact.
#include "BaseVSShader.h"
#include "tier0/memdbgon.h"

BEGIN_VS_SHADER( DynamicWaterUnderwater, "Submerged dynamic water optical surface" )
    BEGIN_SHADER_PARAMS
        SHADER_PARAM( NORMALMAP, SHADER_PARAM_TYPE_TEXTURE, "nature/water_frame01_normal", "Original water normal map" )
        SHADER_PARAM( REFLECTTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_WaterReflection", "Planar underwater reflection" )
        SHADER_PARAM( REFRACTTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_WaterRefraction", "Planar transmission" )
        SHADER_PARAM( EYETIME, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Eye origin and animation time" )
        SHADER_PARAM( MEDIUMVISIBILITY, SHADER_PARAM_TYPE_VEC4, "[0.03 0.15 0.25 800]", "Linear medium radiance and visibility" )
        SHADER_PARAM( SUNDAY, SHADER_PARAM_TYPE_VEC4, "[0 0 1 1]", "Sun direction and daylight" )
    END_SHADER_PARAMS
    SHADER_INIT_PARAMS()
    {
        SET_FLAGS( MATERIAL_VAR_NOFOG );
    }
    SHADER_FALLBACK
    {
        if ( g_pHardwareConfig->GetDXSupportLevel() < 95 )
            return "Water";
        return 0;
    }
    SHADER_INIT
    {
        LoadTexture( NORMALMAP, 0 );
        LoadTexture( REFLECTTEXTURE, 0 );
        LoadTexture( REFRACTTEXTURE, 0 );
    }
    SHADER_DRAW
    {
        SHADOW_STATE
        {
            pShaderShadow->EnableDepthTest( true );
            pShaderShadow->EnableDepthWrites( true );
            pShaderShadow->EnableBlending( false );
            pShaderShadow->EnableAlphaWrites( false );
            pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
            pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
            pShaderShadow->EnableTexture( SHADER_SAMPLER2, true );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, false );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER1, true );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER2, true );
            pShaderShadow->EnableSRGBWrite( g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE );
            pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION | VERTEX_NORMAL, 1, NULL, 0 );
            pShaderShadow->SetVertexShader( "dynamic_water_underwater_vs20", 0 );
            pShaderShadow->SetPixelShader( "dynamic_water_underwater_ps30", 0 );
        }
        DYNAMIC_STATE
        {
            BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, NORMALMAP, -1 );
            BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, REFLECTTEXTURE, -1 );
            BindTexture( SHADER_SAMPLER2, TEXTURE_BINDFLAGS_NONE, REFRACTTEXTURE, -1 );
            float c[3][4] = {};
            params[EYETIME]->GetVecValue( c[0], 4 );
            params[MEDIUMVISIBILITY]->GetVecValue( c[1], 4 );
            params[SUNDAY]->GetVecValue( c[2], 4 );
            // Integer HDR world fog is already exposure-scaled.
            if ( g_pHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER )
            {
                const float toneScale = pShaderAPI->GetToneMappingScaleLinear().x;
                for ( int i = 0; i < 3; ++i )
                    c[1][i] *= toneScale;
            }
            pShaderAPI->SetVertexShaderIndex( 0 );
            pShaderAPI->SetPixelShaderIndex( 0 );
            pShaderAPI->SetPixelShaderConstant( 0, &c[0][0], 3 );
        }
        Draw();
    }
END_SHADER
