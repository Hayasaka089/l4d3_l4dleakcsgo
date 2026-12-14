//========= Copyright (c) Valve Corporation, All rights reserved. ============//
// DX9 procedural volumetric clouds and Hosek-Wilkie skybox shaders.
#include "BaseVSShader.h"
#include "renderparm.h"
#include "tier0/memdbgon.h"

static void GetProceduralPixelShaderName( char *pOut, int outBytes, const char *pBaseName )
{
    Q_strncpy( pOut, pBaseName ? pBaseName : "", outBytes );
    const int n = Q_strlen( pOut );
    if ( g_pHardwareConfig->GetDXSupportLevel() >= 95 && n >= 5 && !Q_stricmp( pOut + n - 5, "_ps20" ) )
    {
        Q_strncpy( pOut + n - 5, "_ps30", outBytes - ( n - 5 ) );
    }
    else if ( g_pHardwareConfig->SupportsPixelShaders_2_b() && n >= 5 && !Q_stricmp( pOut + n - 5, "_ps20" ) )
    {
        Q_strncpy( pOut + n - 5, "_ps20b", outBytes - ( n - 5 ) );
    }
}

static void ReadProceduralVec3( IMaterialVar **params, int var, float *pOut )
{
    pOut[0] = pOut[1] = pOut[2] = 0.0f;
    if ( params[var] && params[var]->IsDefined() )
        params[var]->GetVecValue( pOut, 3 );
}

static void ReadProceduralVec4( IMaterialVar **params, int var, float *pOut )
{
    pOut[0] = pOut[1] = pOut[2] = pOut[3] = 0.0f;
    if ( params[var] && params[var]->IsDefined() )
        params[var]->GetVecValue( pOut, 4 );
}

DEFINE_FALLBACK_SHADER( TerrorProceduralClouds, TerrorProceduralClouds_dx9 )
BEGIN_VS_SHADER( TerrorProceduralClouds_dx9, "Procedural volumetric cloud raymarch pass" )
    BEGIN_SHADER_PARAMS
        SHADER_PARAM( BASETEXTURE, SHADER_PARAM_TYPE_TEXTURE, "procedural/cloud_shape", "3D cloud shape density volume" )
        SHADER_PARAM( TEXTURE1, SHADER_PARAM_TYPE_TEXTURE, "procedural/cloud_erosion", "3D cloud erosion volume" )
        SHADER_PARAM( CLOUDCOVERAGE, SHADER_PARAM_TYPE_VEC3, "[0.4 0.4 0.4]", "Top, middle and bottom coverage" )
        SHADER_PARAM( CLOUDDENSITY, SHADER_PARAM_TYPE_FLOAT, "0.04", "Cloud extinction density" )
        SHADER_PARAM( CLOUDSIZE, SHADER_PARAM_TYPE_FLOAT, "1", "World-space cloud scale" )
        SHADER_PARAM( DETAILSCALE, SHADER_PARAM_TYPE_FLOAT, "1", "Erosion detail scale" )
        SHADER_PARAM( CLOUDTHICKNESS, SHADER_PARAM_TYPE_FLOAT, "512", "Cloud layer thickness" )
        SHADER_PARAM( CLOUDHEIGHT, SHADER_PARAM_TYPE_FLOAT, "1700", "Cloud layer base height" )
        SHADER_PARAM( WINDSPEED, SHADER_PARAM_TYPE_FLOAT, "0.01", "Wind speed" )
        SHADER_PARAM( WINDDIRECTION, SHADER_PARAM_TYPE_FLOAT, "0", "Wind direction in degrees" )
        SHADER_PARAM( RISINGFACTOR, SHADER_PARAM_TYPE_FLOAT, "0", "Vertical cloud drift" )
        SHADER_PARAM( SHADINGPERCENT, SHADER_PARAM_TYPE_FLOAT, "1", "Cloud shading strength" )
        SHADER_PARAM( EDGEDARKEN, SHADER_PARAM_TYPE_FLOAT, "1", "Cloud edge darkening" )
        SHADER_PARAM( CLOUDBRIGHTNESS, SHADER_PARAM_TYPE_FLOAT, "1", "Cloud brightness" )
        SHADER_PARAM( PRECIPITATION, SHADER_PARAM_TYPE_FLOAT, "0", "Precipitation amount" )
        SHADER_PARAM( CLOUDTYPE, SHADER_PARAM_TYPE_INTEGER, "0", "Cloud morphology preset" )
        SHADER_PARAM( QUALITY, SHADER_PARAM_TYPE_INTEGER, "1", "Raymarch quality preset" )
        SHADER_PARAM( TIME, SHADER_PARAM_TYPE_FLOAT, "0", "Animation time" )
        SHADER_PARAM( SUNDIRECTION, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "World-space sun direction" )
        SHADER_PARAM( SUNCOLOR, SHADER_PARAM_TYPE_VEC4, "[1 1 1 1]", "Direct cloud illumination and alpha" )
        SHADER_PARAM( AMBIENTCOLOR, SHADER_PARAM_TYPE_VEC3, "[0.3 0.4 0.6]", "Ambient cloud illumination" )
        SHADER_PARAM( VIEWORIGIN, SHADER_PARAM_TYPE_VEC3, "[0 0 0]", "Current view origin" )
        SHADER_PARAM( VIEWFORWARD, SHADER_PARAM_TYPE_VEC3, "[1 0 0]", "Current view forward vector" )
        SHADER_PARAM( VIEWRIGHT, SHADER_PARAM_TYPE_VEC3, "[0 -1 0]", "Current view right vector" )
        SHADER_PARAM( VIEWUP, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "Current view up vector" )
        SHADER_PARAM( TANHALFFOV, SHADER_PARAM_TYPE_VEC3, "[1 1 0]", "Horizontal and vertical tangent half-FOV" )
        SHADER_PARAM( SCENECLOUDMODE, SHADER_PARAM_TYPE_INTEGER, "0", "0 sky, 1 scene raymarch, 2 scene composite" )
        SHADER_PARAM( SCENEDEPTH, SHADER_PARAM_TYPE_TEXTURE, "_rt_TerrorProceduralCloudDepth", "Resolved hardware depth" )
        SHADER_PARAM( CLOUDBUFFER, SHADER_PARAM_TYPE_TEXTURE, "_rt_TerrorProceduralSkyClouds", "Premultiplied cloud buffer" )
        SHADER_PARAM( DEPTHRANGE, SHADER_PARAM_TYPE_VEC3, "[1 20000 0]", "Scene near and far planes" )
        SHADER_PARAM( DEPTHUV, SHADER_PARAM_TYPE_VEC4, "[1 1 0 0]", "Scene depth viewport scale and offset" )
        SHADER_PARAM( CLOUDBUFFERUV, SHADER_PARAM_TYPE_VEC4, "[1 1 0 0]", "Cloud buffer scale and half texel" )
        SHADER_PARAM( PIXSHADER, SHADER_PARAM_TYPE_STRING, "terror_procedural_clouds_ps20", "Dynamic DX9 pixel shader profile" )
    END_SHADER_PARAMS

    SHADER_INIT_PARAMS()
    {
        SET_FLAGS( MATERIAL_VAR_NOFOG );
    }

    SHADER_FALLBACK { return 0; }

    SHADER_INIT
    {
        if ( params[BASETEXTURE]->IsDefined() ) LoadTexture( BASETEXTURE, 0 );
        if ( params[TEXTURE1]->IsDefined() ) LoadTexture( TEXTURE1, 0 );
        if ( params[SCENECLOUDMODE]->GetIntValue() != 0 )
            LoadTexture( SCENEDEPTH, 0 );
        if ( params[SCENECLOUDMODE]->GetIntValue() == 2 )
            LoadTexture( CLOUDBUFFER, 0 );
    }

    SHADER_DRAW
    {
        SHADOW_STATE
        {
            pShaderShadow->EnableDepthTest( false );
            pShaderShadow->EnableDepthWrites( false );
            const int mode = params[SCENECLOUDMODE]->GetIntValue();
            pShaderShadow->EnableAlphaWrites( mode != 2 );
            pShaderShadow->EnableBlending( mode == 2 );
            if ( mode == 2 )
                pShaderShadow->BlendFunc( SHADER_BLEND_ONE, SHADER_BLEND_ONE_MINUS_SRC_ALPHA );
            pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
            pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, false );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER1, false );
            if ( mode != 0 )
            {
                pShaderShadow->EnableTexture( SHADER_SAMPLER2, true );
                pShaderShadow->EnableSRGBRead( SHADER_SAMPLER2, false );
            }
            if ( mode == 2 )
            {
                pShaderShadow->EnableTexture( SHADER_SAMPLER3, true );
                pShaderShadow->EnableSRGBRead( SHADER_SAMPLER3, false );
            }
            pShaderShadow->EnableSRGBWrite( mode == 2 && g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE );
            pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 1, NULL, 0 );
            pShaderShadow->SetVertexShader( "screenspaceeffect_vs20", 0 );
            char szPixelShader[128];
            GetProceduralPixelShaderName( szPixelShader, sizeof( szPixelShader ), params[PIXSHADER]->GetStringValue() );
            pShaderShadow->SetPixelShader( szPixelShader, 0 );
        }
        DYNAMIC_STATE
        {
            BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, BASETEXTURE, -1 );
            BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, TEXTURE1, -1 );
            const int mode = params[SCENECLOUDMODE]->GetIntValue();
            if ( mode != 0 )
                BindTexture( SHADER_SAMPLER2, TEXTURE_BINDFLAGS_NONE, SCENEDEPTH, -1 );
            if ( mode == 2 )
                BindTexture( SHADER_SAMPLER3, TEXTURE_BINDFLAGS_NONE, CLOUDBUFFER, -1 );
            float c[16][4] = {};
            ReadProceduralVec3( params, CLOUDCOVERAGE, c[0] );
            c[0][3] = params[CLOUDDENSITY]->GetFloatValue();
            c[1][0] = params[CLOUDSIZE]->GetFloatValue();
            c[1][1] = params[DETAILSCALE]->GetFloatValue();
            c[1][2] = params[CLOUDTHICKNESS]->GetFloatValue();
            c[1][3] = params[CLOUDHEIGHT]->GetFloatValue();
            c[2][0] = params[WINDSPEED]->GetFloatValue();
            c[2][1] = params[WINDDIRECTION]->GetFloatValue();
            c[2][2] = params[RISINGFACTOR]->GetFloatValue();
            c[2][3] = params[SHADINGPERCENT]->GetFloatValue();
            c[3][0] = params[EDGEDARKEN]->GetFloatValue();
            c[3][1] = params[CLOUDBRIGHTNESS]->GetFloatValue();
            c[3][2] = params[PRECIPITATION]->GetFloatValue();
            c[3][3] = (float)params[CLOUDTYPE]->GetIntValue();
            c[4][0] = (float)params[QUALITY]->GetIntValue();
            c[4][1] = params[TIME]->GetFloatValue();
            ReadProceduralVec3( params, SUNDIRECTION, c[5] );
            ReadProceduralVec4( params, SUNCOLOR, c[6] );
            ReadProceduralVec3( params, AMBIENTCOLOR, c[7] );
            ReadProceduralVec3( params, VIEWORIGIN, c[8] );
            ReadProceduralVec3( params, VIEWFORWARD, c[9] );
            ReadProceduralVec3( params, VIEWRIGHT, c[10] );
            ReadProceduralVec3( params, VIEWUP, c[11] );
            ReadProceduralVec3( params, TANHALFFOV, c[12] );
            c[13][0] = (float)mode;
            c[13][1] = params[DEPTHRANGE]->GetVecValue()[0];
            c[13][2] = params[DEPTHRANGE]->GetVecValue()[1];
            ReadProceduralVec4( params, DEPTHUV, c[14] );
            ReadProceduralVec4( params, CLOUDBUFFERUV, c[15] );
            pShaderAPI->SetVertexShaderIndex( 0 );
            pShaderAPI->SetPixelShaderIndex( 0 );
            pShaderAPI->SetPixelShaderConstant( 0, &c[0][0], ARRAYSIZE( c ) );
        }
        Draw();
    }
END_SHADER

DEFINE_FALLBACK_SHADER( TerrorProceduralCloudTemporal, TerrorProceduralCloudTemporal_dx9 )
BEGIN_VS_SHADER( TerrorProceduralCloudTemporal_dx9, "Quarter resolution cloud history resolve" )
    BEGIN_SHADER_PARAMS
        SHADER_PARAM( BASETEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_TerrorProceduralSkyClouds", "Current cloud buffer" )
        SHADER_PARAM( HISTORYTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_TerrorCloudHistory0", "Previous cloud buffer" )
        SHADER_PARAM( CURRENTUV, SHADER_PARAM_TYPE_VEC4, "[1 1 0 0]", "Current scale and half texel" )
        SHADER_PARAM( HISTORYUV, SHADER_PARAM_TYPE_VEC4, "[1 1 0 0]", "Previous scale and half texel" )
        SHADER_PARAM( CURRENTFORWARD, SHADER_PARAM_TYPE_VEC4, "[1 0 0 1]", "Current direction and horizontal FOV tangent" )
        SHADER_PARAM( CURRENTRIGHT, SHADER_PARAM_TYPE_VEC4, "[0 -1 0 1]", "Current right and vertical FOV tangent" )
        SHADER_PARAM( CURRENTUP, SHADER_PARAM_TYPE_VEC4, "[0 0 1 0]", "Current up" )
        SHADER_PARAM( PREVFORWARD, SHADER_PARAM_TYPE_VEC4, "[1 0 0 1]", "Previous direction and horizontal FOV tangent" )
        SHADER_PARAM( PREVRIGHT, SHADER_PARAM_TYPE_VEC4, "[0 -1 0 1]", "Previous right and vertical FOV tangent" )
        SHADER_PARAM( PREVUP, SHADER_PARAM_TYPE_VEC4, "[0 0 1 0]", "Previous up" )
        SHADER_PARAM( HISTORYWEIGHT, SHADER_PARAM_TYPE_FLOAT, "0", "History confidence" )
    END_SHADER_PARAMS
    SHADER_INIT_PARAMS()
    {
        SET_FLAGS( MATERIAL_VAR_NOFOG );
    }
    SHADER_FALLBACK
    {
        return g_pHardwareConfig->SupportsPixelShaders_3_0() ? 0 : "Wireframe";
    }
    SHADER_INIT
    {
        LoadTexture( BASETEXTURE, 0 );
        LoadTexture( HISTORYTEXTURE, 0 );
    }
    SHADER_DRAW
    {
        SHADOW_STATE
        {
            pShaderShadow->EnableDepthTest( false );
            pShaderShadow->EnableDepthWrites( false );
            pShaderShadow->EnableAlphaWrites( true );
            pShaderShadow->EnableBlending( false );
            pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
            pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, false );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER1, false );
            pShaderShadow->EnableSRGBWrite( false );
            pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 1, NULL, 0 );
            pShaderShadow->SetVertexShader( "screenspaceeffect_vs20", 0 );
            pShaderShadow->SetPixelShader( "terror_procedural_cloud_temporal_ps30", 0 );
        }
        DYNAMIC_STATE
        {
            BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, BASETEXTURE, -1 );
            BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, HISTORYTEXTURE, -1 );
            float c[9][4] = {};
            ReadProceduralVec4( params, CURRENTUV, c[0] );
            ReadProceduralVec4( params, HISTORYUV, c[1] );
            ReadProceduralVec4( params, CURRENTFORWARD, c[2] );
            ReadProceduralVec4( params, CURRENTRIGHT, c[3] );
            ReadProceduralVec4( params, CURRENTUP, c[4] );
            ReadProceduralVec4( params, PREVFORWARD, c[5] );
            ReadProceduralVec4( params, PREVRIGHT, c[6] );
            ReadProceduralVec4( params, PREVUP, c[7] );
            c[8][0] = params[HISTORYWEIGHT]->GetFloatValue();
            pShaderAPI->SetVertexShaderIndex( 0 );
            pShaderAPI->SetPixelShaderIndex( 0 );
            pShaderAPI->SetPixelShaderConstant( 0, &c[0][0], ARRAYSIZE( c ) );
        }
        Draw();
    }
END_SHADER

DEFINE_FALLBACK_SHADER( TerrorProceduralSky, TerrorProceduralSky_dx9 )
BEGIN_VS_SHADER( TerrorProceduralSky_dx9, "Hosek-Wilkie procedural skybox shader" )
    BEGIN_SHADER_PARAMS
        SHADER_PARAM( CLOUDTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "_rt_TerrorProceduralSkyClouds", "Rendered volumetric cloud layer" )
        SHADER_PARAM( CLOUDUVSCALE, SHADER_PARAM_TYPE_VEC3, "[1 1 0]", "Cloud RT UV scale" )
        SHADER_PARAM( VIEWFORWARD, SHADER_PARAM_TYPE_VEC3, "[1 0 0]", "Current view forward vector" )
        SHADER_PARAM( VIEWRIGHT, SHADER_PARAM_TYPE_VEC3, "[0 -1 0]", "Current view right vector" )
        SHADER_PARAM( VIEWUP, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "Current view up vector" )
        SHADER_PARAM( TANHALFFOV, SHADER_PARAM_TYPE_VEC3, "[1 1 0]", "Horizontal and vertical tangent half-FOV" )
        SHADER_PARAM( SUNDIRECTION, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "World-space sun direction" )
        SHADER_PARAM( SUNCOLOR, SHADER_PARAM_TYPE_VEC4, "[1 1 1 1]", "Sun radiance and alpha" )
        SHADER_PARAM( AMBIENTCOLOR, SHADER_PARAM_TYPE_VEC4, "[0.3 0.4 0.6 0]", "Ambient sky radiance; alpha carries blue color bias" )
        SHADER_PARAM( MOONCOLOR, SHADER_PARAM_TYPE_VEC4, "[0.68 0.78 1 1]", "Moon radiance and alpha" )
        SHADER_PARAM( COLORBIAS, SHADER_PARAM_TYPE_VEC3, "[0 0 0]", "Linear RGB atmospheric color bias" )
        SHADER_PARAM( MIEDIRECTION, SHADER_PARAM_TYPE_VEC3, "[0 0 1]", "World-space Mie lobe direction" )
        SHADER_PARAM( ATMOSPHEREINTENSITY, SHADER_PARAM_TYPE_FLOAT, "1", "Atmosphere intensity" )
        SHADER_PARAM( TURBIDITY, SHADER_PARAM_TYPE_FLOAT, "2", "Atmospheric turbidity" )
        SHADER_PARAM( RAYLEIGH, SHADER_PARAM_TYPE_FLOAT, "1", "Rayleigh scattering multiplier" )
        SHADER_PARAM( MIE, SHADER_PARAM_TYPE_FLOAT, "1", "Mie scattering multiplier" )
        SHADER_PARAM( MIEG, SHADER_PARAM_TYPE_FLOAT, "0.76", "Mie anisotropy" )
        SHADER_PARAM( GROUNDALBEDO, SHADER_PARAM_TYPE_FLOAT, "0.2", "Ground albedo" )
        SHADER_PARAM( STARINTENSITY, SHADER_PARAM_TYPE_FLOAT, "0", "Night sky star intensity" )
        SHADER_PARAM( MOONPHASE, SHADER_PARAM_TYPE_FLOAT, "0", "Moon phase" )
        SHADER_PARAM( MOONSIZE, SHADER_PARAM_TYPE_FLOAT, "0.0045", "Moon angular size" )
        SHADER_PARAM( SUNSIZE, SHADER_PARAM_TYPE_FLOAT, "0.00465", "Sun angular size" )
        SHADER_PARAM( MOONDIRECTION, SHADER_PARAM_TYPE_VEC3, "[0 0 -1]", "World-space moon direction" )
        SHADER_PARAM( HOSEK0, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie red coefficients 0-3" )
        SHADER_PARAM( HOSEK1, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie red coefficients 4-7" )
        SHADER_PARAM( HOSEK2, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie red radiance" )
        SHADER_PARAM( HOSEK3, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie green coefficients 0-3" )
        SHADER_PARAM( HOSEK4, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie green coefficients 4-7" )
        SHADER_PARAM( HOSEK5, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie green radiance" )
        SHADER_PARAM( HOSEK6, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie blue coefficients 0-3" )
        SHADER_PARAM( HOSEK7, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie blue coefficients 4-7" )
        SHADER_PARAM( HOSEK8, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Hosek-Wilkie blue radiance" )
        SHADER_PARAM( PIXSHADER, SHADER_PARAM_TYPE_STRING, "terror_procedural_sky_ps20", "Dynamic DX9 pixel shader profile" )
    END_SHADER_PARAMS

    SHADER_INIT_PARAMS()
    {
        SET_FLAGS( MATERIAL_VAR_NOFOG );
        SET_FLAGS( MATERIAL_VAR_IGNOREZ );
    }

    SHADER_FALLBACK { return 0; }

    SHADER_INIT
    {
        if ( params[CLOUDTEXTURE]->IsDefined() ) LoadTexture( CLOUDTEXTURE, 0 );
    }

    SHADER_DRAW
    {
        SHADOW_STATE
        {
            pShaderShadow->EnableDepthTest( false );
            pShaderShadow->EnableDepthWrites( false );
            pShaderShadow->EnableAlphaWrites( false );
            pShaderShadow->EnableBlending( false );
            pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
            pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, false );
            pShaderShadow->EnableSRGBWrite( g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE );
            pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 0, NULL, 0 );
            pShaderShadow->SetVertexShader( "terror_procedural_sky_vs20", 0 );
            char szPixelShader[128];
            GetProceduralPixelShaderName( szPixelShader, sizeof( szPixelShader ), params[PIXSHADER]->GetStringValue() );
            pShaderShadow->SetPixelShader( szPixelShader, 0 );
        }
        DYNAMIC_STATE
        {
            BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, CLOUDTEXTURE, -1 );
            float c[24][4] = {};
            for ( int i = 0; i < 9; ++i ) ReadProceduralVec4( params, HOSEK0 + i, c[i] );
            c[9][0] = params[ATMOSPHEREINTENSITY]->GetFloatValue();
            c[9][1] = params[TURBIDITY]->GetFloatValue();
            c[9][2] = params[RAYLEIGH]->GetFloatValue();
            c[9][3] = params[MIE]->GetFloatValue();
            c[10][0] = params[MIEG]->GetFloatValue();
            c[10][1] = params[GROUNDALBEDO]->GetFloatValue();
            c[10][2] = params[STARINTENSITY]->GetFloatValue();
            c[10][3] = params[MOONPHASE]->GetFloatValue();
            c[11][0] = params[MOONSIZE]->GetFloatValue();
            c[11][1] = params[SUNSIZE]->GetFloatValue();
            params[CLOUDUVSCALE]->GetVecValue( c[11] + 2, 2 );
            ReadProceduralVec3( params, VIEWFORWARD, c[12] );
            c[12][3] = params[TANHALFFOV]->GetVecValue()[0];
            ReadProceduralVec3( params, VIEWRIGHT, c[13] );
            c[13][3] = params[TANHALFFOV]->GetVecValue()[1];
            ReadProceduralVec3( params, VIEWUP, c[14] );
            ReadProceduralVec3( params, SUNDIRECTION, c[15] );
            ReadProceduralVec4( params, SUNCOLOR, c[16] );
            ReadProceduralVec4( params, AMBIENTCOLOR, c[17] );
            ReadProceduralVec3( params, MOONDIRECTION, c[18] );
            const Vector skyFogColor = pShaderAPI->GetVectorRenderingParameter( VECTOR_RENDERPARM_TERROR_SKYBOX_FOG_COLOR );
            const float toneScale = g_pHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER ? pShaderAPI->GetToneMappingScaleLinear().x : 1.0f;
            for ( int i = 0; i < 3; ++i )
                c[19][i] = toneScale * SrgbGammaToLinear( ( 1.0f / 255.0f ) * clamp( (int)( skyFogColor[i] * 255.0f ), 0, 255 ) );
            c[19][3] = pShaderAPI->GetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR );
            pShaderAPI->GetWorldSpaceCameraPosition( c[20] );
            ReadProceduralVec4( params, MOONCOLOR, c[21] );
            float colorBias[4] = {};
            ReadProceduralVec3( params, COLORBIAS, colorBias );
            c[16][3] = colorBias[0];
            c[17][3] = colorBias[2];
            c[21][3] = colorBias[1];
            ReadProceduralVec3( params, MIEDIRECTION, c[23] );
            pShaderAPI->SetVertexShaderIndex( 0 );
            pShaderAPI->SetPixelShaderIndex( 0 );
            pShaderAPI->SetPixelShaderConstant( 0, &c[0][0], ARRAYSIZE( c ) );
        }
        Draw();
    }
END_SHADER
