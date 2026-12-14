//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: L4D mod render targets are specified by and accessable through this singleton
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "terrorrendertargets.h"
#include "materialsystem/imaterialsystem.h"
#include "rendertexture.h"
#include "tier1/convar.h"
#include "tier0/icommandline.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Purpose: InitClientRenderTargets, interface called by the engine at material system init in the engine
// Input  : pMaterialSystem - the interface to the material system from the engine (our singleton hasn't been set up yet)
//			pHardwareConfig - the user's hardware config, useful for conditional render targets setup
//-----------------------------------------------------------------------------
void CTerrorRenderTargets::InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig )
{
	// Water effects. No camera texture needed.
	// The cloud pass selects a reduced viewport based on the quality setting.
	// Keep the allocation tied to the backbuffer so high quality can exceed quarter resolution.
	ImageFormat proceduralSkyCloudFormat = IMAGE_FORMAT_RGBA8888;
	int proceduralSkyCloudFlags = 0;
	if ( pHardwareConfig && pHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		// Preserve cloud radiance above 1.0 until the sky composite/tone mapper.
		proceduralSkyCloudFormat = IMAGE_FORMAT_RGBA16161616F;
		proceduralSkyCloudFlags = CREATERENDERTARGETFLAGS_HDR;
	}
	m_ProceduralSkyCloudsTexture.Init( pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_TerrorProceduralSkyClouds",
		1, 1, RT_SIZE_FULL_FRAME_BUFFER,
		proceduralSkyCloudFormat, MATERIAL_RT_DEPTH_NONE,
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, proceduralSkyCloudFlags ) );

	// Quarter-resolution ping-pong history, independent of the world cloud pass.
	// On unsupported profiles no history buffers are allocated.
	if ( pHardwareConfig && pHardwareConfig->GetDXSupportLevel() >= 95 )
	{
		for ( int i = 0; i < 2; ++i )
		{
			m_ProceduralCloudHistory[i].Init( pMaterialSystem->CreateNamedRenderTargetTextureEx2(
				i == 0 ? "_rt_TerrorCloudHistory0" : "_rt_TerrorCloudHistory1",
				1, 1, RT_SIZE_HDR, proceduralSkyCloudFormat, MATERIAL_RT_DEPTH_NONE,
				TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, proceduralSkyCloudFlags ) );
		}
	}
	SetupClientRenderTargets( pMaterialSystem, pHardwareConfig, 1024, 0 );
	// Separate hardware depth from Source's existing particle depth/alpha copy.
	ConVarRef cloudDepthSupported( "mat_terror_cloud_depth_supported", true );
	if ( pHardwareConfig && pHardwareConfig->GetDXSupportLevel() >= 95 &&
		cloudDepthSupported.IsValid() && cloudDepthSupported.GetBool() &&
		!CommandLine()->FindParm( "-nodepthtexture" ) )
	{
		// Isolate the scene pass from the sky buffer. Quarter-size RGBA8 is sufficient
		// because the cloud radiance is bounded and premultiplied.
		m_ProceduralSceneCloudsTexture.Init( pMaterialSystem->CreateNamedRenderTargetTextureEx2(
			"_rt_TerrorProceduralSceneClouds", 1, 1, RT_SIZE_HDR,
			IMAGE_FORMAT_RGBA8888, MATERIAL_RT_DEPTH_NONE,
			TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, 0 ) );
		m_ProceduralCloudDepthTexture.Init( pMaterialSystem->CreateNamedRenderTargetTextureEx2(
			"_rt_TerrorProceduralCloudDepth", 1, 1,
			cloudDepthSupported.GetInt() == 2 ? RT_SIZE_HDR : RT_SIZE_FULL_FRAME_BUFFER,
			IMAGE_FORMAT_INTZ, MATERIAL_RT_DEPTH_NONE,
			TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_POINTSAMPLE,
			CREATERENDERTARGETFLAGS_NOEDRAM ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Shutdown client render targets. This gets called during shutdown in the engine
// Input  :  - 
//-----------------------------------------------------------------------------
void CTerrorRenderTargets::ShutdownClientRenderTargets()
{
	// Water effects
	m_WaterReflectionTexture.Shutdown();
	m_WaterRefractionTexture.Shutdown();
	m_ProceduralSkyCloudsTexture.Shutdown();
	m_ProceduralSceneCloudsTexture.Shutdown();
	m_ProceduralCloudDepthTexture.Shutdown();
	for ( int i = 0; i < 2; ++i ) m_ProceduralCloudHistory[i].Shutdown();

	// NOTE: Do not chain! we don't want the camera render target
}


static CTerrorRenderTargets g_TerrorRenderTargets;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CTerrorRenderTargets, IClientRenderTargets, 
	CLIENTRENDERTARGETS_INTERFACE_VERSION, g_TerrorRenderTargets );
CTerrorRenderTargets* g_pTerrorRenderTargets = &g_TerrorRenderTargets;
