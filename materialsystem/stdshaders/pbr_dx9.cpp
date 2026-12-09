//==================================================================================================
//
// Physically Based Rendering shader for brushes and models
//
//==================================================================================================

// Includes for all shaders
// Thexa4/source-pbr, b8c4b76882241ea8cb506e89a61a1f5448d24e71.
// Source SDK shader adapted to this DX9 branch.
#include "BaseVSShader.h"
#include "cpp_shader_constant_register_map.h"

// Includes for PS30
#include "pbr_vs30.inc"
#include "pbr_ps30.inc"

// Includes for PS20b
#include "pbr_vs20b.inc"
#include "pbr_ps20b.inc"

// Defining samplers
const Sampler_t SAMPLER_BASETEXTURE = SHADER_SAMPLER0;
const Sampler_t SAMPLER_NORMAL = SHADER_SAMPLER1;
const Sampler_t SAMPLER_ENVMAP = SHADER_SAMPLER2;
const Sampler_t SAMPLER_SHADOWDEPTH = SHADER_SAMPLER4;
const Sampler_t SAMPLER_RANDOMROTATION = SHADER_SAMPLER5;
const Sampler_t SAMPLER_FLASHLIGHT = SHADER_SAMPLER6;
const Sampler_t SAMPLER_LIGHTMAP = SHADER_SAMPLER7;
const Sampler_t SAMPLER_MRAO = SHADER_SAMPLER10;
const Sampler_t SAMPLER_EMISSIVE = SHADER_SAMPLER11;
const Sampler_t SAMPLER_SPECULAR = SHADER_SAMPLER12;

// Convars
static ConVar mat_pbr_force_20b("mat_pbr_force_20b", "0", FCVAR_CHEAT);
static ConVar mat_pbr_parallaxmap("mat_pbr_parallaxmap", "1");

// Variables for this shader
struct PBR_Vars_t
{
    PBR_Vars_t()
    {
        memset(this, 0xFF, sizeof(*this));
    }

    int baseTexture;
    int baseColor;
    int normalTexture;
    int bumpMap;
    int envMap;
    int baseTextureFrame;
    int baseTextureTransform;
    int useParallax;
    int parallaxDepth;
    int parallaxCenter;
    int alphaTestReference;
    int flashlightTexture;
    int flashlightTextureFrame;
    int emissionTexture;
    int mraoTexture;
    int useEnvAmbient;
    int specularTexture;
};

// Beginning the shader
BEGIN_VS_SHADER(PBR, "PBR shader")

    // Setting up vmt parameters
    BEGIN_SHADER_PARAMS;
        SHADER_PARAM(ALPHATESTREFERENCE, SHADER_PARAM_TYPE_FLOAT, "0", "");
        SHADER_PARAM(ENVMAP, SHADER_PARAM_TYPE_ENVMAP, "", "Set the cubemap for this material.");
        SHADER_PARAM(MRAOTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "", "Texture with metalness in R, roughness in G, ambient occlusion in B.");
        SHADER_PARAM(EMISSIONTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "", "Emission texture");
        SHADER_PARAM(NORMALTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "", "Normal texture (deprecated, use $bumpmap)");
        SHADER_PARAM(BUMPMAP, SHADER_PARAM_TYPE_TEXTURE, "", "Normal texture");
        SHADER_PARAM(USEENVAMBIENT, SHADER_PARAM_TYPE_BOOL, "0", "Use the cubemaps to compute ambient light.");
        SHADER_PARAM(SPECULARTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "", "Specular F0 RGB map");
        SHADER_PARAM(PARALLAX, SHADER_PARAM_TYPE_BOOL, "0", "Use Parallax Occlusion Mapping.");
        SHADER_PARAM(USEPARALLAX, SHADER_PARAM_TYPE_BOOL, "0", "Alias for $parallax used by the authoring guide.");
        SHADER_PARAM(PARALLAXDEPTH, SHADER_PARAM_TYPE_FLOAT, "0.0030", "Depth of the Parallax Map");
        SHADER_PARAM(PARALLAXCENTER, SHADER_PARAM_TYPE_FLOAT, "0.5", "Center depth of the Parallax Map");
    END_SHADER_PARAMS;

    // Setting up variables for this shader
    void SetupVars(PBR_Vars_t &info)
    {
        info.baseTexture = BASETEXTURE;
        info.baseColor = COLOR;
        info.normalTexture = NORMALTEXTURE;
        info.bumpMap = BUMPMAP;
        info.baseTextureFrame = FRAME;
        info.baseTextureTransform = BASETEXTURETRANSFORM;
        info.alphaTestReference = ALPHATESTREFERENCE;
        info.flashlightTexture = FLASHLIGHTTEXTURE;
        info.flashlightTextureFrame = FLASHLIGHTTEXTUREFRAME;
        info.envMap = ENVMAP;
        info.emissionTexture = EMISSIONTEXTURE;
        info.mraoTexture = MRAOTEXTURE;
        info.useEnvAmbient = USEENVAMBIENT;
        info.specularTexture = SPECULARTEXTURE;
        info.useParallax = PARALLAX;
        info.parallaxDepth = PARALLAXDEPTH;
        info.parallaxCenter = PARALLAXCENTER;
    };

    // Initializing parameters
    SHADER_INIT_PARAMS()
    {
        // Fallback for changed parameter
        if (!params[BUMPMAP]->IsDefined() && params[NORMALTEXTURE]->IsDefined())
            params[BUMPMAP]->SetStringValue(params[NORMALTEXTURE]->GetStringValue());

        // Set a good default mrao texture
        if (!params[MRAOTEXTURE]->IsDefined())
            params[MRAOTEXTURE]->SetStringValue("dev/pbr_mraotexture");

        // PBR relies heavily on envmaps
        if (!params[ENVMAP]->IsDefined())
            params[ENVMAP]->SetStringValue("env_cubemap");

        // Check if the hardware supports flashlight border color
        if (g_pHardwareConfig->SupportsBorderColor())
        {
            params[FLASHLIGHTTEXTURE]->SetStringValue("effects/flashlight_border");
        }
        else
        {
            params[FLASHLIGHTTEXTURE]->SetStringValue("effects/flashlight001");
        }
    };

    // Define shader fallback
    SHADER_FALLBACK
    {
        return 0;
    };

    SHADER_INIT
    {
        PBR_Vars_t info;
        SetupVars(info);

        Assert(info.flashlightTexture >= 0);
        LoadTexture(info.flashlightTexture, TEXTUREFLAGS_SRGB);

        if (params[info.bumpMap]->IsDefined())
            LoadBumpMap(info.bumpMap);

        Assert(info.envMap >= 0);
        int envMapFlags = g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE ? TEXTUREFLAGS_SRGB : 0;
        envMapFlags |= TEXTUREFLAGS_ALL_MIPS;
        LoadCubeMap(info.envMap, envMapFlags);

        if (info.emissionTexture >= 0 && params[EMISSIONTEXTURE]->IsDefined())
            LoadTexture(info.emissionTexture, TEXTUREFLAGS_SRGB);

        Assert(info.mraoTexture >= 0);
        LoadTexture(info.mraoTexture, 0);

        if (params[info.baseTexture]->IsDefined())
        {
            LoadTexture(info.baseTexture, TEXTUREFLAGS_SRGB);
        }

        if (params[info.specularTexture]->IsDefined())
        {
            LoadTexture(info.specularTexture, TEXTUREFLAGS_SRGB);
        }

        if (IS_FLAG_SET(MATERIAL_VAR_MODEL)) // Set material var2 flags specific to models
        {
            SET_FLAGS2(MATERIAL_VAR2_SUPPORTS_HW_SKINNING);             // Required for skinning
            SET_FLAGS2(MATERIAL_VAR2_DIFFUSE_BUMPMAPPED_MODEL);         // Required for dynamic lighting
            SET_FLAGS2(MATERIAL_VAR2_NEEDS_TANGENT_SPACES);             // Required for dynamic lighting
            SET_FLAGS2(MATERIAL_VAR2_LIGHTING_VERTEX_LIT);              // Required for dynamic lighting
            SET_FLAGS2(MATERIAL_VAR2_SUPPORTS_FLASHLIGHT);              // Required for flashlight
            SET_FLAGS2(MATERIAL_VAR2_USE_FLASHLIGHT);                   // Required for flashlight
        }
        else // Set material var2 flags specific to brushes
        {
            SET_FLAGS2(MATERIAL_VAR2_LIGHTING_LIGHTMAP);                // Required for lightmaps
            if (params[info.bumpMap]->IsTexture())
                SET_FLAGS2(MATERIAL_VAR2_LIGHTING_BUMPED_LIGHTMAP);
            SET_FLAGS2(MATERIAL_VAR2_SUPPORTS_FLASHLIGHT);              // Required for flashlight
            SET_FLAGS2(MATERIAL_VAR2_USE_FLASHLIGHT);                   // Required for flashlight
        }
    };

    // Drawing the shader
    SHADER_DRAW
    {
        PBR_Vars_t info;
        SetupVars(info);

        // Setting up booleans
        bool bHasBaseTexture = (info.baseTexture != -1) && params[info.baseTexture]->IsTexture();
        bool bHasNormalTexture = (info.bumpMap != -1) && params[info.bumpMap]->IsTexture();
        bool bHasMraoTexture = (info.mraoTexture != -1) && params[info.mraoTexture]->IsTexture();
        bool bHasEmissionTexture = (info.emissionTexture != -1) && params[info.emissionTexture]->IsTexture();
        bool bHasEnvTexture = (info.envMap != -1) && params[info.envMap]->IsTexture();
        bool bIsAlphaTested = IS_FLAG_SET(MATERIAL_VAR_ALPHATEST) != 0;
        bool bHasFlashlight = UsingFlashlight(params);
        bool bHasColor = (info.baseColor != -1) && params[info.baseColor]->IsDefined();
        bool bLightMapped = !IS_FLAG_SET(MATERIAL_VAR_MODEL);
        const bool bBumpedLightmap = bLightMapped && bHasNormalTexture;
        const int lightmapMode = bLightMapped ? (bBumpedLightmap ? 2 : 1) : 0;
        bool bUseEnvAmbient = (info.useEnvAmbient != -1) && (params[info.useEnvAmbient]->GetIntValue() == 1);
        bool bHasSpecularTexture = (info.specularTexture != -1) && params[info.specularTexture]->IsTexture();
        const bool bShaderModel3 = g_pHardwareConfig->SupportsPixelShaders_3_0() && !mat_pbr_force_20b.GetBool();
        const bool bHDR = g_pHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
        const bool bSupportsCsm = bLightMapped && bShaderModel3 && !bHasFlashlight &&
            g_pHardwareConfig->SupportsCascadedShadowMapping();

        // Determining whether we're dealing with a fully opaque material
        BlendType_t nBlendType = EvaluateBlendRequirements(info.baseTexture, true);
        bool bFullyOpaque = (nBlendType != BT_BLENDADD) && (nBlendType != BT_BLEND) && !bIsAlphaTested;

        if (IsSnapshotting())
        {
            SetInitialShadowState();

            // If alphatest is on, enable it
            pShaderShadow->EnableAlphaTest(bIsAlphaTested);

            if (info.alphaTestReference != -1 && params[info.alphaTestReference]->GetFloatValue() > 0.0f)
            {
                pShaderShadow->AlphaFunc(SHADER_ALPHAFUNC_GEQUAL, params[info.alphaTestReference]->GetFloatValue());
            }

            if (bHasFlashlight )
            {
                pShaderShadow->EnableBlending(true);
                pShaderShadow->BlendFunc(SHADER_BLEND_ONE, SHADER_BLEND_ONE); // Additive blending
                pShaderShadow->EnableDepthWrites(false);
            }
            else
            {
                SetDefaultBlendingShadowState(info.baseTexture, true);
            }

            int nShadowFilterMode = bHasFlashlight ? g_pHardwareConfig->GetShadowFilterMode(false, bShaderModel3) : 0;

            // Setting up samplers
            pShaderShadow->EnableTexture(SAMPLER_BASETEXTURE, true);    // Basecolor texture
            pShaderShadow->EnableSRGBRead(SAMPLER_BASETEXTURE, true);   // Basecolor is sRGB
            pShaderShadow->EnableTexture(SAMPLER_EMISSIVE, true);       // Emission texture
            pShaderShadow->EnableSRGBRead(SAMPLER_EMISSIVE, true);      // Emission is sRGB
            pShaderShadow->EnableTexture(SAMPLER_LIGHTMAP, true);       // Lightmap texture
            pShaderShadow->EnableSRGBRead(SAMPLER_LIGHTMAP, false);     // Lightmaps aren't sRGB
            pShaderShadow->EnableTexture(SAMPLER_MRAO, true);           // MRAO texture
            pShaderShadow->EnableSRGBRead(SAMPLER_MRAO, false);         // MRAO isn't sRGB
            pShaderShadow->EnableTexture(SAMPLER_NORMAL, true);         // Normal texture
            pShaderShadow->EnableSRGBRead(SAMPLER_NORMAL, false);       // Normals aren't sRGB
            pShaderShadow->EnableTexture(SAMPLER_SPECULAR, true);       // Specular F0 texture
            pShaderShadow->EnableSRGBRead(SAMPLER_SPECULAR, true);      // Specular F0 is sRGB

            // If the flashlight is on, set up its textures
            if (bHasFlashlight)
            {
                pShaderShadow->EnableTexture(SAMPLER_SHADOWDEPTH, true);        // Shadow depth map
                pShaderShadow->EnableSRGBRead(SAMPLER_SHADOWDEPTH, false);
                pShaderShadow->EnableTexture(SAMPLER_RANDOMROTATION, true);     // Noise map
                pShaderShadow->EnableTexture(SAMPLER_FLASHLIGHT, true);         // Flashlight cookie
                pShaderShadow->EnableSRGBRead(SAMPLER_FLASHLIGHT, true);
            }

            pShaderShadow->EnableTexture(SAMPLER_ENVMAP, true);
            pShaderShadow->EnableSRGBRead(SAMPLER_ENVMAP, !bHDR);
            pShaderShadow->EnableSRGBWrite(true);
            if (bSupportsCsm)
                pShaderShadow->EnableTexture(SHADER_SAMPLER15, true);

            if (!bLightMapped)
            {
                const unsigned int flags = VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED;
                pShaderShadow->VertexShaderVertexFormat(flags, 1, NULL, bShaderModel3 ? 0 : 4);
            }
            else
            {
                const unsigned int flags = VERTEX_POSITION | VERTEX_NORMAL |
                    (bShaderModel3 ? 0 : VERTEX_TANGENT_S);
                pShaderShadow->VertexShaderVertexFormat(flags, bBumpedLightmap ? 3 : 2, NULL, 0);
            }

            const bool bParallax = bHasNormalTexture && mat_pbr_parallaxmap.GetBool() &&
                (params[info.useParallax]->GetIntValue() || params[USEPARALLAX]->GetIntValue());

            if (!bShaderModel3)
            {
                // Setting up static vertex shader
                DECLARE_STATIC_VERTEX_SHADER(pbr_vs20b);
                SET_STATIC_VERTEX_SHADER_COMBO(LIGHTMAPPED, lightmapMode);
                SET_STATIC_VERTEX_SHADER(pbr_vs20b);

                // Setting up static pixel shader
                DECLARE_STATIC_PIXEL_SHADER(pbr_ps20b);
                SET_STATIC_PIXEL_SHADER_COMBO(FLASHLIGHT, bHasFlashlight);
                SET_STATIC_PIXEL_SHADER_COMBO(FLASHLIGHTDEPTHFILTERMODE, nShadowFilterMode);
                SET_STATIC_PIXEL_SHADER_COMBO(LIGHTMAPPED, lightmapMode);
                SET_STATIC_PIXEL_SHADER_COMBO(EMISSIVE, bHasEmissionTexture);
                SET_STATIC_PIXEL_SHADER_COMBO(SPECULAR, 0);
                SET_STATIC_PIXEL_SHADER(pbr_ps20b);
            }
            else
            {
                // Setting up static vertex shader
                DECLARE_STATIC_VERTEX_SHADER(pbr_vs30);
                SET_STATIC_VERTEX_SHADER_COMBO(LIGHTMAPPED, lightmapMode);
                SET_STATIC_VERTEX_SHADER(pbr_vs30);

                // Setting up static pixel shader
                DECLARE_STATIC_PIXEL_SHADER(pbr_ps30);
                SET_STATIC_PIXEL_SHADER_COMBO(FLASHLIGHT, bHasFlashlight);
                SET_STATIC_PIXEL_SHADER_COMBO(FLASHLIGHTDEPTHFILTERMODE, nShadowFilterMode);
                SET_STATIC_PIXEL_SHADER_COMBO(LIGHTMAPPED, lightmapMode);
                SET_STATIC_PIXEL_SHADER_COMBO(CSM_MODE, bSupportsCsm ? g_pHardwareConfig->GetCSMShaderMode(
                    materials->GetCurrentConfigForVideoCard().GetCSMQualityMode()) : 0);
                SET_STATIC_PIXEL_SHADER_COMBO(USEENVAMBIENT, bUseEnvAmbient);
                SET_STATIC_PIXEL_SHADER_COMBO(EMISSIVE, bHasEmissionTexture);
                SET_STATIC_PIXEL_SHADER_COMBO(SPECULAR, bHasSpecularTexture);
                SET_STATIC_PIXEL_SHADER_COMBO(PARALLAXOCCLUSION, bParallax);
                SET_STATIC_PIXEL_SHADER(pbr_ps30);
            }

            if (bHasFlashlight)
                FogToBlack();
            else
                DefaultFog();

            pShaderShadow->EnableAlphaWrites(bFullyOpaque && !bHasFlashlight);
            PI_BeginCommandBuffer();
            if (!bLightMapped && !bHasFlashlight)
            {
                PI_SetPixelShaderAmbientLightCube(PSREG_AMBIENT_CUBE);
                PI_SetPixelShaderLocalLighting(PSREG_LIGHT_INFO_ARRAY);
            }
            PI_SetModulationPixelShaderDynamicState_LinearColorSpace_LinearScale(
                PSREG_DIFFUSE_MODULATION, bLightMapped ? pShaderShadow->GetLightMapScaleFactor() : 1.0f);
            PI_EndCommandBuffer();
        }
        else // Not snapshotting -- begin dynamic state
        {
            pShaderAPI->SetDefaultState();
            static ConVarRef mat_fullbright("mat_fullbright", true);
            static ConVarRef mat_specular("mat_specular", true);
            bool bLightingOnly = mat_fullbright.IsValid() && mat_fullbright.GetInt() == 2 &&
                !IS_FLAG_SET(MATERIAL_VAR_NO_DEBUG_OVERRIDE);
            const bool bLocalCubemap = bHasEnvTexture && params[info.envMap]->IsTextureValueInternalEnvCubemap();
            const TextureBindFlags_t colorBind = TEXTURE_BINDFLAGS_SRGBREAD;
            const TextureBindFlags_t envBind = bHDR ? TEXTURE_BINDFLAGS_NONE : colorBind;

            // Setting up albedo texture
            if (bHasBaseTexture)
            {
                BindTexture(SAMPLER_BASETEXTURE, colorBind, info.baseTexture, info.baseTextureFrame);
            }
            else
            {
                pShaderAPI->BindStandardTexture(SAMPLER_BASETEXTURE, colorBind, TEXTURE_GREY);
            }

            // Setting up vmt color
            float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
            if (bHasColor)
                params[info.baseColor]->GetVecValue(color, 3);
            pShaderAPI->SetPixelShaderConstant(PSREG_SELFILLUMTINT, color);

            // Setting up environment map
            if (!bHasEnvTexture || (mat_specular.IsValid() && !mat_specular.GetBool()))
                pShaderAPI->BindStandardTexture(SAMPLER_ENVMAP, envBind, TEXTURE_BLACK);
            else if (bLocalCubemap)
                pShaderAPI->BindStandardTexture(SAMPLER_ENVMAP, envBind, TEXTURE_LOCAL_ENV_CUBEMAP);
            else
                BindTexture(SAMPLER_ENVMAP, envBind, info.envMap);

            // Setting up emissive texture
            if (bHasEmissionTexture)
            {
                BindTexture(SAMPLER_EMISSIVE, colorBind, info.emissionTexture);
            }
            else
            {
                pShaderAPI->BindStandardTexture(SAMPLER_EMISSIVE, colorBind, TEXTURE_BLACK);
            }

            // Setting up normal map
            if (bHasNormalTexture)
            {
                BindTexture(SAMPLER_NORMAL, TEXTURE_BINDFLAGS_NONE, info.bumpMap);
            }
            else
            {
                pShaderAPI->BindStandardTexture(SAMPLER_NORMAL, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALMAP_FLAT);
            }

            // Setting up mrao map
            if (bHasMraoTexture)
            {
                BindTexture(SAMPLER_MRAO, TEXTURE_BINDFLAGS_NONE, info.mraoTexture);
            }
            else
            {
                pShaderAPI->BindStandardTexture(SAMPLER_MRAO, TEXTURE_BINDFLAGS_NONE, TEXTURE_WHITE);
            }

            if (bHasSpecularTexture)
            {
                BindTexture(SAMPLER_SPECULAR, colorBind, info.specularTexture);
            }
            else
            {
                pShaderAPI->BindStandardTexture(SAMPLER_SPECULAR, colorBind, TEXTURE_BLACK);
            }

            LightState_t lightState = {};
            if (!bLightMapped && !bHasFlashlight)
                pShaderAPI->GetDX9LightState(&lightState);
            const int numLights = clamp(lightState.m_nNumLights, 0, 4);

            bool bFlashlightShadows = false;
            if (bHasFlashlight)
            {
                VMatrix worldToTexture;
                ITexture *pDepthTexture = NULL;
                const FlashlightState_t &flashlight = pShaderAPI->GetFlashlightStateEx(worldToTexture, &pDepthTexture);
                bFlashlightShadows = flashlight.m_bEnableShadows && pDepthTexture;
                SetFlashLightColorFromState(flashlight, pShaderAPI, false, PSREG_FLASHLIGHT_COLOR);
                if (flashlight.m_pSpotlightTexture)
                    BindTexture(SAMPLER_FLASHLIGHT, colorBind, flashlight.m_pSpotlightTexture, flashlight.m_nSpotlightTextureFrame);
                else
                    BindTexture(SAMPLER_FLASHLIGHT, colorBind, info.flashlightTexture, info.flashlightTextureFrame);

                const float attenuation[4] = { flashlight.m_fConstantAtten, flashlight.m_fLinearAtten,
                    flashlight.m_fQuadraticAtten, flashlight.m_FarZ };
                const float origin[4] = { flashlight.m_vecLightOrigin.x, flashlight.m_vecLightOrigin.y,
                    flashlight.m_vecLightOrigin.z, 0.0f };
                pShaderAPI->SetPixelShaderConstant(PSREG_FLASHLIGHT_ATTENUATION, attenuation);
                pShaderAPI->SetPixelShaderConstant(PSREG_FLASHLIGHT_POSITION_RIM_BOOST, origin);
                pShaderAPI->SetPixelShaderConstant(PSREG_FLASHLIGHT_TO_WORLD_TEXTURE, worldToTexture.Base(), 4);

                if (bFlashlightShadows)
                {
                    BindTexture(SAMPLER_SHADOWDEPTH, TEXTURE_BINDFLAGS_SHADOWDEPTH, pDepthTexture);
                    pShaderAPI->BindStandardTexture(SAMPLER_RANDOMROTATION, TEXTURE_BINDFLAGS_NONE, TEXTURE_SHADOW_NOISE_2D);
                    float tweaks[4] = { ShadowFilterFromState(flashlight), ShadowAttenFromState(flashlight), 0.0f, 0.0f };
                    HashShadow2DJitter(flashlight.m_flShadowJitterSeed, &tweaks[2], &tweaks[3]);
                    pShaderAPI->SetPixelShaderConstant(PSREG_ENVMAP_TINT__SHADOW_TWEAKS, tweaks);

                    int width, height;
                    pShaderAPI->GetBackBufferDimensions(width, height);
                    const float screenScale[4] = { width / 32.0f, height / 32.0f, 0.0f, 0.0f };
                    pShaderAPI->SetPixelShaderConstant(PSREG_FLASHLIGHT_SCREEN_SCALE, screenScale);
                }
            }

            // Getting fog info
            MaterialFogMode_t fogType = pShaderAPI->GetSceneFogMode();
            int fogIndex = (fogType == MATERIAL_FOG_LINEAR_BELOW_FOG_Z) ? 1 : 0;

            // Getting skinning info
            // Lightmapped BSP meshes use the brush transform and plain vertex data.
            const bool bSkinning = !bLightMapped && pShaderAPI->GetCurrentNumBones() > 0;
            const bool bCompressedVerts = !bLightMapped && vertexCompression == VERTEX_COMPRESSION_ON;

            // Some debugging stuff
            bool bWriteDepthToAlpha = false;
            bool bWriteWaterFogToAlpha = false;
            if (bFullyOpaque && !bHasFlashlight)
            {
                bWriteDepthToAlpha = pShaderAPI->ShouldWriteDepthToDestAlpha();
                bWriteWaterFogToAlpha = (fogType == MATERIAL_FOG_LINEAR_BELOW_FOG_Z);
                bWriteDepthToAlpha = bWriteDepthToAlpha && !bWriteWaterFogToAlpha;
            }

            float vEyePos_SpecExponent[4];
            pShaderAPI->GetWorldSpaceCameraPosition(vEyePos_SpecExponent);

            // Determining the max level of detail for the envmap
            int iEnvMapLOD = 6;
            auto envTexture = params[info.envMap]->GetTextureValue();
            if (envTexture)
            {
                // Get power of 2 of texture width
                int width = envTexture->GetMappingWidth();
                int mips = 0;
                while (width >>= 1)
                    ++mips;

                // Cubemap has 4 sides so 2 mips less
                iEnvMapLOD = mips;
            }

            // Dealing with very high and low resolution cubemaps
            if (iEnvMapLOD > 12)
                iEnvMapLOD = 12;
            if (iEnvMapLOD < 4)
                iEnvMapLOD = 4;

            // This has some spare space
            vEyePos_SpecExponent[3] = iEnvMapLOD;
            pShaderAPI->SetPixelShaderConstant(PSREG_EYEPOS_SPEC_EXPONENT, vEyePos_SpecExponent, 1);

            if (bLightMapped && !bHasFlashlight)
            {
                pShaderAPI->BindStandardTexture(SAMPLER_LIGHTMAP, TEXTURE_BINDFLAGS_NONE,
                    bBumpedLightmap ? TEXTURE_LIGHTMAP_BUMPED : TEXTURE_LIGHTMAP);
                // Brushes use the baked lightmap for diffuse irradiance.
                const float emptyAmbientCube[24] = {};
                pShaderAPI->SetPixelShaderConstant(PSREG_AMBIENT_CUBE, emptyAmbientCube, 6);
            }

            if (bShaderModel3 && bLightMapped && !bHasFlashlight)
            {
                BOOL csmEnabled = FALSE;
                if (bSupportsCsm && pShaderAPI->IsCascadedShadowMapping() &&
                    (!mat_fullbright.IsValid() || mat_fullbright.GetInt() != 1))
                {
                    ITexture *atlas = NULL;
                    const CascadedShadowMappingState_t &state = pShaderAPI->GetCascadedShadowMappingState(&atlas, true);
                    if (atlas)
                    {
                        csmEnabled = TRUE;
                        BindTexture(SHADER_SAMPLER15, TEXTURE_BINDFLAGS_SHADOWDEPTH, atlas);
                        pShaderAPI->SetPixelShaderConstant(64, &state.m_vLightColor.x,
                            CASCADED_SHADOW_MAPPING_CONSTANT_BUFFER_SIZE);
                        pShaderAPI->SetPixelShaderConstant(90, &state.m_vEnvironmentSun.x);
                        const float csmConfig[4] = { g_pHardwareConfig->GetCSMAccurateBlending() ? 1.0f : 0.0f,
                            0.0f, 0.0f, 0.0f };
                        pShaderAPI->SetPixelShaderConstant(91, csmConfig);
                    }
                }
                pShaderAPI->SetBooleanPixelShaderConstant(0, &csmEnabled, 1);
            }

            if (!bShaderModel3)
            {
                // Setting up dynamic vertex shader
                DECLARE_DYNAMIC_VERTEX_SHADER(pbr_vs20b);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(DOWATERFOG, fogIndex);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(SKINNING, bSkinning);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(LIGHTING_PREVIEW, pShaderAPI->GetIntRenderingParameter(INT_RENDERPARM_ENABLE_FIXED_LIGHTING) != 0);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(COMPRESSED_VERTS, bCompressedVerts);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(NUM_LIGHTS, numLights);
                SET_DYNAMIC_VERTEX_SHADER(pbr_vs20b);

                // Setting up dynamic pixel shader
                DECLARE_DYNAMIC_PIXEL_SHADER(pbr_ps20b);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(NUM_LIGHTS, numLights);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(WRITEWATERFOGTODESTALPHA, bWriteWaterFogToAlpha);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(WRITE_DEPTH_TO_DESTALPHA, bWriteDepthToAlpha);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(PIXELFOGTYPE, pShaderAPI->GetPixelFogCombo());
                SET_DYNAMIC_PIXEL_SHADER_COMBO(FLASHLIGHTSHADOWS, bFlashlightShadows);
                SET_DYNAMIC_PIXEL_SHADER(pbr_ps20b);
            }
            else
            {
                // Setting up dynamic vertex shader
                DECLARE_DYNAMIC_VERTEX_SHADER(pbr_vs30);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(DOWATERFOG, fogIndex);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(SKINNING, bSkinning);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(LIGHTING_PREVIEW, pShaderAPI->GetIntRenderingParameter(INT_RENDERPARM_ENABLE_FIXED_LIGHTING) != 0);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(COMPRESSED_VERTS, bCompressedVerts);
                SET_DYNAMIC_VERTEX_SHADER_COMBO(NUM_LIGHTS, numLights);
                SET_DYNAMIC_VERTEX_SHADER(pbr_vs30);

                // Setting up dynamic pixel shader
                DECLARE_DYNAMIC_PIXEL_SHADER(pbr_ps30);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(NUM_LIGHTS, numLights);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(WRITEWATERFOGTODESTALPHA, bWriteWaterFogToAlpha);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(WRITE_DEPTH_TO_DESTALPHA, bWriteDepthToAlpha);
                SET_DYNAMIC_PIXEL_SHADER_COMBO(PIXELFOGTYPE, pShaderAPI->GetPixelFogCombo());
                SET_DYNAMIC_PIXEL_SHADER_COMBO(FLASHLIGHTSHADOWS, bFlashlightShadows);
                SET_DYNAMIC_PIXEL_SHADER(pbr_ps30);
            }

            // Setting up base texture transform
            SetVertexShaderTextureTransform(VERTEX_SHADER_SHADER_SPECIFIC_CONST_0, info.baseTextureTransform);

            if (bLightingOnly)
                pShaderAPI->BindStandardTexture(SAMPLER_BASETEXTURE, colorBind, TEXTURE_GREY);

            pShaderAPI->SetPixelShaderFogParams(PSREG_FOG_PARAMS);
            float flParams[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            // Parallax Depth (the strength of the effect)
            flParams[0] = GetFloatParam(info.parallaxDepth, params, 0.003f);
            // Parallax Center (the height at which it's not moved)
            flParams[1] = GetFloatParam(info.parallaxCenter, params, 0.5f);
            pShaderAPI->SetPixelShaderConstant(PSREG_SHADER_CONTROLS, flParams);

        }

        // Actually draw the shader
        Draw();
    };

// Closing it off
END_SHADER;
