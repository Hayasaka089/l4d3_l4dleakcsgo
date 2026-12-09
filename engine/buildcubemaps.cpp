//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//===========================================================================//

// HDRFIXME: reduce the number of include files here.
#include "render_pch.h"
#include "client.h"
#include "cdll_int.h"
#include "lightcache.h"
#include "client_class.h"
#include "icliententitylist.h"
#include "traceinit.h"
#include "server.h"
#include "ispatialpartitioninternal.h"
#include "cdll_engine_int.h"
#include "filesystem.h"
#include "filesystem_engine.h"
#include "ivtex.h"
#include "materialsystem/itexture.h"
#include "view.h"
#include "tier0/dbg.h"
#include "tier2/fileutils.h"
#include "staticpropmgr.h"
#include "icliententity.h"
#include "gl_drawlights.h"
#include "Overlay.h"
#include "vmodes.h"
#include "gl_cvars.h"
#include "utlbuffer.h"
#include "vtf/vtf.h"
#include "bitmap/imageformat.h"
#include "cbenchmark.h"
#include "r_decal.h"
#include "ivideomode.h"
#include "tier0/icommandline.h"
#include "dmxloader/dmxelement.h"
#include "dmxloader/dmxloader.h"
#include "bitmap/floatbitmap.h"
#ifdef TERROR
#include "bitmap/bitmap.h"
#include "bitmap/tgaloader.h"
#endif
#include "tier2/tier2.h"
#include "../utils/common/bsplib.h"
#include "ibsppack.h"
#if defined( TERROR ) && defined( _WIN32 ) && !defined( _GAMECONSOLE )
#include <windows.h>
#include "terror_bsp_header.h"
#include "zip_utils.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// putting this here so that it is replicated to the client.dll and materialsystem.dll
ConVar dynamic_tonemap( "mat_dynamic_tonemapping", "1", FCVAR_CHEAT );
ConVar reload_materials( "reload_materials", "0" );
ConVar r_DrawBeams( "r_DrawBeams", "1", FCVAR_CHEAT, "0=Off, 1=Normal, 2=Wireframe" );

static ConVar mat_force_tonemap_scale( "mat_force_tonemap_scale", "0.0", FCVAR_CHEAT );

static const char *facingName[6] = { "rt", "lf", "bk", "ft", "up", "dn" };

//-----------------------------------------------------------------------------
// Load, unload vtex 
//-----------------------------------------------------------------------------
static IVTex* VTex_Load( CSysModule** pModule )
{
	// load the vtex dll
	IVTex *pIVTex = NULL;
	*pModule = FileSystem_LoadModule( "vtex_dll" );
	if ( *pModule )
	{
		CreateInterfaceFn factory = Sys_GetFactory( *pModule );
		if ( factory )
		{
			pIVTex = ( IVTex * )factory( IVTEX_VERSION_STRING, NULL );
		}
	}

	if ( !pIVTex )
	{
		ConMsg( "Can't load vtex_dll.dll\n" );
	}

	return pIVTex;
}

static void VTex_Unload( CSysModule *pModule )
{
	FileSystem_UnloadModule( pModule );
}


//-----------------------------------------------------------------------------
#ifdef TERROR
// The resamplers require power-of-two dimensions. Keep the traditional 512px
// supersample target where possible, and never upsample a reflection probe.
static int CubemapCaptureSize( int faceSize, bool bPFM )
{
	int width, height;
	materials->GetBackBufferDimensions( width, height );
	if ( bPFM && g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		ITexture *pFullFrame = materials->FindTexture( "_rt_FullFrameFB", TEXTURE_GROUP_RENDER_TARGET );
		width = MIN( width, pFullFrame->GetActualWidth() );
		height = MIN( height, pFullFrame->GetActualHeight() );
	}
	const int limit = MIN( MIN( width, height ), MAX( 512, faceSize ) );
	// FloatBitMap_t::WritePFM uses a scanline buffer for up to 2048 pixels.
	if ( faceSize <= 0 || ( faceSize & ( faceSize - 1 ) ) != 0 || faceSize > limit ||
		( bPFM && g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER && faceSize > 2048 ) )
		return 0;

	int captureSize = faceSize;
	while ( captureSize <= limit / 2 )
		captureSize *= 2;

	return captureSize;
}

static bool MergeCubemapExposure( const uint8 *pRGBA, float *pRGB, int pixels,
	const float *pLinear, float exposure, bool bLastExposure )
{
	bool bNeedsExposure = false;
	for ( int pixel = 0; pixel < pixels; ++pixel )
	{
		for ( int channel = 0; channel < 3; ++channel )
		{
			float &radiance = pRGB[3 * pixel + channel];
			if ( radiance >= 0.0f )
				continue;
			const uint8 value = pRGBA[4 * pixel + channel];
			if ( value >= 253 && !bLastExposure )
				bNeedsExposure = true;
			else
				radiance = pLinear[value] / exposure;
		}
	}
	return bNeedsExposure;
}

static void CaptureIntegerHDRCubemapFace( CMatRenderContextPtr &pRenderContext,
	const CViewSetup &view, int nFlags, int captureSize, FloatBitMap_t &face )
{
	const int faceSize = face.NumCols();
	const int pixels = captureSize * captureSize;
	CUtlMemory<uint8> rgba( 0, pixels * 4 );
	CUtlMemory<float> radiance( 0, pixels * 3 );
	CUtlMemory<float> filtered( 0, faceSize * faceSize * 3 );

	float linear[256];
	for ( int i = 0; i < 256; ++i )
		linear[i] = powf( i / 255.0f, 2.2f );
	for ( int i = 0; i < pixels * 3; ++i )
		radiance[i] = -1.0f;

	const float flSavedExposure = mat_force_tonemap_scale.GetFloat();
	for ( float exposure = 16.0f; ; exposure *= 0.75f )
	{
		mat_force_tonemap_scale.SetValue( exposure );
		g_ClientDLL->RenderView( view, nFlags, 0 );
		pRenderContext->ReadPixels( 0, 0, captureSize, captureSize, rgba.Base(), IMAGE_FORMAT_RGBA8888 );

		// Preserve the most precise unclipped exposure for each channel.
		// At the lowest exposure, retain the representable highlight floor.
		const bool bNeedsExposure = MergeCubemapExposure( rgba.Base(), radiance.Base(), pixels,
			linear, exposure, exposure * 0.75f <= 0.05f );
		materials->SwapBuffers();
		if ( !bNeedsExposure )
			break;
	}
	mat_force_tonemap_scale.SetValue( flSavedExposure );

	ImageLoader::ResampleInfo_t info;
	info.m_pSrc = reinterpret_cast<unsigned char *>( radiance.Base() );
	info.m_pDest = reinterpret_cast<unsigned char *>( filtered.Base() );
	info.m_nSrcWidth = info.m_nSrcHeight = captureSize;
	info.m_nDestWidth = info.m_nDestHeight = faceSize;
	info.m_flSrcGamma = info.m_flDestGamma = 1.0f;
	ImageLoader::ResampleRGB323232F( info );

	face.Clear( 0, 0, 0, 1 );
	for ( int y = 0; y < faceSize; ++y )
		for ( int x = 0; x < faceSize; ++x )
			for ( int c = 0; c < 3; ++c )
				face.Pixel( x, y, 0, c ) = filtered[3 * ( y * faceSize + x ) + c];
}
#endif

// Main entry point for taking cubemap snapshots
//-----------------------------------------------------------------------------
static void TakeCubemapSnapshot( const Vector &origin, const char *pFileNameBase, int screenBufSize,
						 int tgaSize, bool bPFM )
{
	if ( IsGameConsole() )
		return;

	if ( g_LostVideoMemory )
		return;

#ifdef TERROR
	screenBufSize = CubemapCaptureSize( tgaSize, bPFM );
	if ( !screenBufSize )
	{
		Warning( "Cubemap face size %d must be a power of two and fit the capture buffer.\n", tgaSize );
		return;
	}
#endif

	ITexture *pSaveRenderTarget = NULL;
	
	CMatRenderContextPtr pRenderContext( materials );

	// HDRFIXME: push/pop
	if( bPFM )
	{
		pSaveRenderTarget = pRenderContext->GetRenderTarget();
		pRenderContext->SetRenderTarget( NULL );
	}

#ifndef TERROR
	// HACK HACK HACK!!!!  
	// If this is lower than the size of the render target (I think) we don't get water.
	screenBufSize = 512;
#endif
	
	char	name[1024];
	CViewSetup	view;
	memset( &view, 0, sizeof(view) );
	view.origin = origin;
	view.m_flAspectRatio = 1.0f;
	view.m_bRenderToSubrectOfLargerScreen = true;

	// garymcthack
	view.zNear = 8.0f;
	view.zFar = 28400.0f;

	view.x = 0;
	view.y = 0;

	view.width = ( float )screenBufSize;
	view.height = ( float )screenBufSize;


	const char *pExtension = ".tga";
	if( bPFM )
	{
		pExtension = ".pfm";
	}

	Shader_BeginRendering();

	if( bPFM )
	{
		int backbufferWidth, backbufferHeight;
		materials->GetBackBufferDimensions( backbufferWidth, backbufferHeight );
		pRenderContext->Viewport( 0, 0, backbufferWidth, backbufferHeight );
		pRenderContext->ClearColor3ub( 128, 128, 128 );
		pRenderContext->ClearBuffers( true, true );
	}

	int nFlags = VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH;
	
	// NOTE: This is for a workaround on ATI with building cubemaps.  
	// Clearing just the viewport doesn't seem to work properly.
	nFlags |= VIEW_CLEAR_FULL_TARGET;
	
	static float angle0[6]={0, 0, 0, 0, - 90, 90};
	static float angle1[6]={0, 180, 90, 270, 0, 0};
	static CubeMapFaceIndex_t face_idx[6]={CUBEMAP_FACE_RIGHT, CUBEMAP_FACE_LEFT,
										CUBEMAP_FACE_BACK, CUBEMAP_FACE_FRONT,
										CUBEMAP_FACE_UP, CUBEMAP_FACE_DOWN};
	static int engine_cubemap_idx_to_fbm_idx[6]={4, 3, 0, 2, 5, 1};

	if (bPFM)
	{
		FloatCubeMap_t Envmap(tgaSize, tgaSize);
		for( int side = 0; side < 6; side++ )
		{
			view.angles[0] = angle0[side];
			view.angles[1] = angle1[side];
			view.angles[2] = 0;
			view.fov = 90;
			view.fovViewmodel = 90;
			view.origin = origin;
			if (g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER)
			{
				FloatBitMap_t &hdr_map = Envmap.face_maps[engine_cubemap_idx_to_fbm_idx[side]];
#ifdef TERROR
				CaptureIntegerHDRCubemapFace( pRenderContext, view, nFlags, screenBufSize, hdr_map );
#else
				hdr_map.Clear( 0, 0, 0, 1 );
				// we are going to need to render multiple exposures
				float exposure = 16.0;
				bool bOverExposedTexels = true;
				while( bOverExposedTexels && ( exposure > 0.05 ))
				{
					mat_force_tonemap_scale.SetValue( exposure );
					g_ClientDLL->RenderView( view, nFlags, 0 );
					uint8 * pImage = new uint8[ screenBufSize * screenBufSize * 4 ];
					uint8 * pImage1 = new uint8[ tgaSize * tgaSize * 4 ];

					// Get Bits from the material system
					pRenderContext->ReadPixels( 0, 0, screenBufSize, screenBufSize,
												 pImage, IMAGE_FORMAT_RGBA8888 );

					ImageLoader::ResampleInfo_t info;
					info.m_pSrc = pImage;
					info.m_pDest = pImage1;
					info.m_nSrcWidth = screenBufSize;
					info.m_nSrcHeight = screenBufSize;
					info.m_nDestWidth = tgaSize;
					info.m_nDestHeight = tgaSize;
					info.m_flSrcGamma = 1.0f;
					info.m_flDestGamma = 1.0f;

					if( ! ImageLoader::ResampleRGBA8888( info ) )
					{
						Sys_Error( "Can't resample\n" );
					}
					FloatBitMap_t ldr_map( tgaSize, tgaSize );
					for( int x1 = 0; x1 < tgaSize; x1++ )
						for( int y1 = 0; y1 < tgaSize; y1++ )
							for( int c = 0; c < 3; c++ )
								ldr_map.Pixel( x1, y1, 0, c ) = pImage1[c + 4 * ( x1 + tgaSize * y1 )]* ( 1 / 255.0 );
					delete[] pImage;
					delete[] pImage1;
					ldr_map.RaiseToPower( 2.2 );				// gamma to linear
					float scale = 1.0 / exposure;
					bOverExposedTexels = false;
					for( int x = 0; x < hdr_map.NumCols(); x++ )
						for( int y = 0; y < hdr_map.NumRows(); y++ )
							for( int c = 0; c < 3; c++ )
							{
								float texel = ldr_map.Pixel( x, y, 0, c );
								if ( texel > 0.98 )
									bOverExposedTexels = true;
								texel *= scale;
								hdr_map.Pixel( x, y, 0, c ) = MAX( hdr_map.Pixel( x, y, 0, c ), texel );
							}
					exposure *= 0.75;
					materials->SwapBuffers();
				}
				mat_force_tonemap_scale.SetValue( 0.0f );
#endif
			}
			else
			{
				g_ClientDLL->RenderView( view, nFlags, 0 );
				Q_snprintf( name, sizeof( name ), "%s%s%s", pFileNameBase, facingName[side],pExtension );
				Assert( strlen( name ) < 1023 );
				videomode->TakeSnapshotTGARect( name, 0, 0, screenBufSize, screenBufSize, tgaSize, tgaSize, bPFM, face_idx[side]);
			}
		}
		if (g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER)
		{
// 			FloatCubeMap_t OutEnvmap(tgaSize, tgaSize);
// 			for(int f=0;f<6;f++)
// 				OutEnvmap.face_maps[f].Clear(0,0,0,1);
// 			Envmap.Resample(OutEnvmap,15.0);
 			Q_snprintf( name, sizeof( name ), "%s", pFileNameBase);
 			Envmap.WritePFMs( name );
// 			Q_snprintf( name, sizeof( name ), "%s_filtered", pFileNameBase);
// 			OutEnvmap.WritePFMs( name );
		}

	}
	else
	{
		for(int side=0;side<6;side++)
		{
			view.angles[0] = angle0[side];
			view.angles[1] = angle1[side];
			view.angles[2] = 0;
			view.fov = 90;
			view.fovViewmodel = 90;
			view.origin = origin;
			
			
			g_ClientDLL->RenderView( view, nFlags, 0 );
			Q_snprintf( name, sizeof( name ), "%s%s%s", pFileNameBase, facingName[side],pExtension );
			Assert( strlen( name ) < 1023 );
			videomode->TakeSnapshotTGARect( name, 0, 0, screenBufSize, screenBufSize, tgaSize, tgaSize, bPFM, face_idx[side]);
		}
	}
		
	if( bPFM )
	{
		materials->SwapBuffers();
	}
	
	// HDRFIXME: push/pop
	if( bPFM )
	{
		pRenderContext->SetRenderTarget( pSaveRenderTarget );
	}
}


//-----------------------------------------------------------------------------
// Interface factory for VTex
//-----------------------------------------------------------------------------
void* CubemapsFSFactory( const char *pName, int *pReturnCode )
{
	if ( IsGameConsole() )
		return NULL;

	if ( Q_stricmp( pName, FILESYSTEM_INTERFACE_VERSION ) == 0 )
		return g_pFileSystem;

	return NULL;
}


class CCubemapCollection
{
public:
	bool Add( char const *szCubemapFile );
	void Purge() { m_arrEntries.RemoveAll(); }

protected:
	CUtlSymbolTable m_arrEntries;
};

//
// Adds a cubemap to the unique list of cubemaps,
// returns true when added a new unique cubemap,
// or false if the cubemap has already been added before.
//
bool CCubemapCollection::Add( char const *szCubemapFile )
{
	if ( m_arrEntries.Find( szCubemapFile ) != CUtlSymbol() )
	{
		return false;
	}
	else
	{
		m_arrEntries.AddString( szCubemapFile );
		return true;
	}
}


//-----------------------------------------------------------------------------
// Generates a cubemap .vtf from .TGA snapshots
//-----------------------------------------------------------------------------
#ifdef TERROR
static bool WriteCapturedCubemap( const char *pSource, const char *pOutput, int size, bool bHDR )
{
	IVTFTexture *pTexture = CreateVTFTexture();
	const ImageFormat sourceFormat = bHDR ? IMAGE_FORMAT_RGB323232F : IMAGE_FORMAT_RGBA8888;
	const ImageFormat outputFormat = bHDR ? IMAGE_FORMAT_RGBA16161616F : IMAGE_FORMAT_BGR888;
	const int flags = TEXTUREFLAGS_ENVMAP | TEXTUREFLAGS_TRILINEAR | TEXTUREFLAGS_ALL_MIPS;
	bool bOK = pTexture->Init( size, size, 1, sourceFormat, flags, 1 );
	for ( int face = 0; bOK && face < 6; ++face )
	{
		char path[MAX_PATH];
		V_snprintf( path, sizeof( path ), "%s%s.%s", pSource, facingName[face], bHDR ? "pfm" : "tga" );
		CUtlBuffer data;
		bOK = g_pFileSystem->ReadFile( path, NULL, data );
		if ( !bOK )
			break;

		unsigned char *pPixels = pTexture->ImageData( 0, face, 0 );
		if ( bHDR )
		{
			Bitmap_t image;
			bOK = PFMReadFileRGB323232F( data, image, 1.0f ) && image.Width() == size && image.Height() == size;
			if ( bOK )
				memcpy( pPixels, image.GetBits(), size * size * 3 * sizeof( float ) );
		}
		else
		{
			int width, height;
			ImageFormat format;
			float gamma;
			bOK = TGALoader::GetInfo( data, &width, &height, &format, &gamma ) && width == size && height == size;
			if ( bOK )
			{
				data.SeekGet( CUtlBuffer::SEEK_HEAD, 0 );
				bOK = TGALoader::Load( pPixels, data, size, size, sourceFormat, 2.2f, false );
				for ( int i = 0; bOK && i < size * size; ++i )
					pPixels[4 * i + 3] = 255;
			}
		}
	}
	if ( bOK )
	{
		pTexture->PostProcess( false, LOOK_DOWN_Z, true, false );
		pTexture->MatchCubeMapBorders( 1, outputFormat, false );
		pTexture->ConvertImageFormat( outputFormat, false );

		CUtlBuffer vtf;
		bOK = pTexture->Serialize( vtf ) && g_pFileSystem->WriteFile( pOutput, "DEFAULT_WRITE_PATH", vtf );
	}
	DestroyVTFTexture( pTexture );
	return bOK;
}
#endif

static bool BuildSingleCubemap( const char *pVTFName, const Vector &vecOrigin,
	int nSize, bool bHDR, const char *pGameDir, IVTex *ivt, CCubemapCollection *pCC
#ifdef TERROR
	, const char *pNativeOutput = NULL
#endif
	)
{
	if ( IsGameConsole() )
		return false;

#ifdef TERROR
	if ( g_LostVideoMemory || !CubemapCaptureSize( nSize, bHDR ) )
	{
		Warning( "Cannot capture cubemap '%s' at %d pixels per face.\n", pVTFName, nSize );
		return false;
	}
#endif
	if ( pCC && !pCC->Add( pVTFName ) )
		return true; // Already compiled

#ifdef TERROR
	int nScreenBufSize = 0; // Chosen from the available render targets by TakeCubemapSnapshot.
#else
	int nScreenBufSize = 4 * nSize;
#endif
	TakeCubemapSnapshot( vecOrigin, pVTFName, nScreenBufSize, nSize, bHDR );

	bool bOK = true;
#ifdef TERROR
	if ( pNativeOutput )
	{
		bOK = WriteCapturedCubemap( pVTFName, pNativeOutput, nSize, bHDR );
		if ( !bOK )
			Warning( "Could not write cubemap '%s'.\n", pNativeOutput );
	}
	else
#endif
	{
		char pTXTName[ MAX_PATH ];
		Q_strncpy( pTXTName, pVTFName, sizeof(pTXTName) );
		Q_SetExtension( pTXTName, ".txt", sizeof(pTXTName) );

		// HDRFIXME: Make this go to a buffer instead.
		FileHandle_t fp = g_pFileSystem->Open( pTXTName, "w" );
		if ( fp )
		{
			if( bHDR )
			{
				g_pFileSystem->FPrintf( fp, "\"pfm\" \"1\"\n" );
				// HDRFIXME: Make sure that we can mip and lod and get rid of this.
			}
			// don't let any dest alpha creep into the image
			g_pFileSystem->FPrintf( fp, "\"stripalphachannel\" \"1\"\n" );
			g_pFileSystem->Close( fp );

			if ( ivt )
			{
				char *argv[64];
				int iArg = 0;
				argv[iArg++] = "";
				argv[iArg++] = "-oldcubepath";		// Process one file per face (new authoring path uses one file per cubemap)
				argv[iArg++] = "-quiet";
				argv[iArg++] = "-UseStandardError";	// These are only here for the -currently released- version of vtex.dll.
				argv[iArg++] = "-WarningsAsErrors";
				argv[iArg++] = pTXTName;
				ivt->VTex( CubemapsFSFactory, pGameDir, iArg, argv );
			}

			g_pFileSystem->RemoveFile( pTXTName, NULL );
		}
		else
		{
			Warning( "Could not open cubemap settings '%s'.\n", pTXTName );
			bOK = false;
		}
	}

	const char *pSrcExtension = bHDR ? ".pfm" : ".tga";
	for( int i = 0; i < 6; i++ )
	{
		char pTempName[MAX_PATH];
		Q_snprintf( pTempName, sizeof( pTempName ), "%s%s", pVTFName, facingName[i] );
		Q_SetExtension( pTempName, pSrcExtension, sizeof(pTempName) );
		g_pFileSystem->RemoveFile( pTempName, NULL );
	}
	return bOK;
}


#if !defined( DEDICATED )

//-----------------------------------------------------------------------------
// Grab six views for environment mapping tests
//-----------------------------------------------------------------------------
CON_COMMAND( envmap, "" )
{
	if ( IsGameConsole() )
		return;

	char	base[ 256 ];
	IClientEntity *world = entitylist->GetClientEntity( 0 );

	if( world && world->GetModel() )
	{
		Q_FileBase( modelloader->GetName( ( model_t *)world->GetModel() ), base, sizeof( base ) );
	}
	else
	{
		Q_strncpy( base, "Env", sizeof( base ) );
	}

	int strLen = strlen( base ) + strlen( "cubemap_screenshots/" ) + 1;
	char *str = ( char * )stackalloc( strLen );
	Q_snprintf( str, strLen, "cubemap_screenshots/%s", base );
	g_pFileSystem->CreateDirHierarchy( "cubemap_screenshots", "DEFAULT_WRITE_PATH" );

	TakeCubemapSnapshot( MainViewOrigin(), str, mat_envmapsize.GetInt(), mat_envmaptgasize.GetInt(), 
		g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE );
}


//-----------------------------------------------------------------------------
// Write lighting information to a DMX file
//-----------------------------------------------------------------------------
static void WriteLightProbe( const char *pBasePath, const LightingState_t& state, bool bHDR )
{
	char pFullPath[MAX_PATH];
	Q_strncpy( pFullPath, pBasePath, sizeof(pFullPath) );
	Q_SetExtension( pFullPath, ".prb", sizeof(pFullPath) );

	DECLARE_DMX_CONTEXT();
	CDmxElement *pLightProbe = CreateDmxElement( "DmeElement" );

	const char *pCubemap = pBasePath + Q_strlen( "materials/" );
	CDmxElementModifyScope modify( pLightProbe );
	pLightProbe->SetValue( "name", "lightprobe" );
	pLightProbe->SetValue( "cubemap", pCubemap );

	if ( bHDR )
	{
		char pTemp[MAX_PATH];
		Q_snprintf( pTemp, sizeof(pTemp), "%s_hdr", pCubemap );
		pLightProbe->SetValue( "cubemapHdr", pTemp );
	}

	CDmxAttribute *pAmbientCube = pLightProbe->AddAttribute( "ambientCube" );
	CUtlVector< Vector >& vec = pAmbientCube->GetArrayForEdit<Vector>();
	for ( int i = 0; i < 6 ; ++i )
	{
		vec.AddToTail( state.r_boxcolor[i] );
	}

	CDmxAttribute *pLocalLightList = pLightProbe->AddAttribute( "localLights" );
	CUtlVector< CDmxElement* >& lights = pLocalLightList->GetArrayForEdit<CDmxElement*>();

	modify.Release();

	for ( int i = 0; i < state.numlights; ++i )
	{
		CDmxElement* pLight = CreateDmxElement( "DmeElement" );
		lights.AddToTail( pLight );

		CDmxElementModifyScope modify( pLight );

		const dworldlight_t &wl = *state.locallight[i];

		pLight->SetValue( "color", wl.intensity );
		switch( wl.type )
		{
		case emit_point:
			pLight->SetValue( "name", "Point" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "attenuation", Vector( wl.constant_attn, wl.linear_attn, wl.quadratic_attn ) );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_spotlight:
			pLight->SetValue( "name", "Spot" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "direction", wl.normal );
			pLight->SetValue( "attenuation", Vector( wl.constant_attn, wl.linear_attn, wl.quadratic_attn ) );
			pLight->SetValue( "theta", 2.0f * acos( wl.stopdot ) );
			pLight->SetValue( "phi", 2.0f * acos( wl.stopdot2 ) );
			pLight->SetValue( "exponent", wl.exponent ? wl.exponent : 1.0f );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_surface:
			pLight->SetValue( "name", "Spot" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "direction", wl.normal );
			pLight->SetValue( "attenuation", Vector( 0.0f, 0.0f, 1.0f ) );
			pLight->SetValue( "theta", 0.0f );
			pLight->SetValue( "phi", 0.0f );
			pLight->SetValue( "exponent", 1.0f );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_skylight:
			pLight->SetValue( "name", "Directional" );
			pLight->SetValue( "direction", wl.normal );
			break;
		}
	}

	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( SerializeDMX( buf, pLightProbe, pFullPath ) )
	{
		g_pFullFileSystem->WriteFile( pFullPath, "MOD", buf );
	}

	CleanupDMX( pLightProbe );
}


//-----------------------------------------------------------------------------
// Grab an envmap @ the view position + write lighting information
//-----------------------------------------------------------------------------
CON_COMMAND( lightprobe, 
	"Samples the lighting environment.\n"
	"Creates a cubemap and a file indicating the local lighting in a subdirectory called 'materials/lightprobes'\n."
	"The lightprobe command requires you specify a base file name.\n" )
{
	if ( IsGameConsole() )
		return;

	if ( args.ArgC() < 2 ) 
	{
		ConMsg( "sample_lighting usage: lightprobe <base file name> [cubemap dimension]\n" );
		return;
	}

	int nTGASize = mat_envmaptgasize.GetInt();
	if ( args.ArgC() >= 3 )
	{
		nTGASize = atoi( args[2] );
	}

	CSysModule *pModule;
	IVTex *pIVTex = VTex_Load( &pModule );
	if ( !pIVTex )
		return;

	char pBasePath[MAX_PATH];
	Q_snprintf( pBasePath, sizeof(pBasePath), "materials/lightprobes/%s", args[1] );
	Q_StripFilename( pBasePath );
	g_pFileSystem->CreateDirHierarchy( pBasePath, "DEFAULT_WRITE_PATH" );

	char pTemp[MAX_PATH];
	char pMaterialSrcPath[MAX_PATH];
	Q_snprintf( pTemp, sizeof(pTemp), "materialsrc/lightprobes/%s", args[1] );
	GetModContentSubdirectory( pTemp, pMaterialSrcPath, sizeof(pMaterialSrcPath) );
	Q_StripFilename( pMaterialSrcPath );
	g_pFileSystem->CreateDirHierarchy( pMaterialSrcPath, NULL );

	char pGameDir[MAX_OSPATH];
	COM_GetGameDir( pGameDir, sizeof( pGameDir ) );

	bool bHDR = g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
	if ( bHDR )
	{
		char pTemp2[MAX_PATH];
		Q_snprintf( pTemp2, sizeof(pTemp2), "materialsrc/lightprobes/%s_hdr", args[1] );

		GetModContentSubdirectory( pTemp2, pMaterialSrcPath, sizeof(pMaterialSrcPath) );
		BuildSingleCubemap( pMaterialSrcPath, MainViewOrigin(), nTGASize, true, pGameDir, pIVTex, NULL );
	}

	GetModContentSubdirectory( pTemp, pMaterialSrcPath, sizeof(pMaterialSrcPath) );
	BuildSingleCubemap( pMaterialSrcPath, MainViewOrigin(), nTGASize, false, pGameDir, pIVTex, NULL );

	VTex_Unload( pModule );

	// Get the lighting at the point
	LightingState_t lightingState;
	LightcacheGetDynamic_Stats stats;
	LightcacheGetDynamic( MainViewOrigin(), lightingState, stats, NULL );

	Q_snprintf( pBasePath, sizeof(pBasePath), "materials/lightprobes/%s", args[1] );
	WriteLightProbe( pBasePath, lightingState, bHDR );
}


static bool LoadSrcVTFFiles( IVTFTexture *pSrcVTFTextures[6], const char *pSkyboxBaseName )
{
	if ( IsGameConsole() )
	{
		return false;
	}
	else
	{
		int i;
		for( i = 0; i < 6; i++ )
		{
			// !!! FIXME: This needs to open the vmt (or some other method) to find the correct LDR or HDR set of skybox textures! Look in vbsp\cubemap.cpp!
			char srcVTFFileName[1024];
			Q_snprintf( srcVTFFileName, sizeof( srcVTFFileName ), "materials/skybox/%s%s.vtf", pSkyboxBaseName, facingName[i] );

			CUtlBuffer buf;
			if ( !g_pFileSystem->ReadFile( srcVTFFileName, NULL, buf ) )
				return false;

			pSrcVTFTextures[i] = CreateVTFTexture();
			if (!pSrcVTFTextures[i]->Unserialize(buf))
			{
				Warning("*** Error unserializing skybox texture: %s\n", pSkyboxBaseName );
				return false;
			}

			// NOTE: texture[0] is a side texture that could be 1/2 height, so allow this and also allow 4x4 faces
			if ( ( ( pSrcVTFTextures[i]->Width() != pSrcVTFTextures[0]->Width() ) && ( pSrcVTFTextures[i]->Width() != 4 ) ) ||
				 ( ( pSrcVTFTextures[i]->Height() != pSrcVTFTextures[0]->Height() ) && ( pSrcVTFTextures[i]->Height() != pSrcVTFTextures[0]->Height()*2 )  && ( pSrcVTFTextures[i]->Height() != 4 ) ) ||
				 ( pSrcVTFTextures[i]->Flags() != pSrcVTFTextures[0]->Flags() ) )
			{
				Warning("*** Error: Skybox vtf files for %s weren't compiled with the same size texture and/or same flags!\n", pSkyboxBaseName );
				return false;
			}
		}

		return true;
	}
}

#define DEFAULT_CUBEMAP_SIZE 32

void Cubemap_CreateDefaultCubemap( const char *pMapName, IBSPPack *iBSPPack )
{
	if ( IsGameConsole() )
		return;

#ifndef _GAMECONSOLE
	// NOTE: This implementation depends on the fact that all VTF files contain
	// all mipmap levels
	ConVarRef skyboxBaseNameConVar( "sv_skyname" );

	IVTFTexture *pSrcVTFTextures[6];

	if ( !skyboxBaseNameConVar.IsValid() || !skyboxBaseNameConVar.GetString() )
	{
		Warning( "Couldn't create default cubemap\n" );
		return;
	}

	const char *pSkyboxBaseName = skyboxBaseNameConVar.GetString();

	if( !LoadSrcVTFFiles( pSrcVTFTextures, pSkyboxBaseName ) )
	{
		Warning( "Can't load skybox file %s to build the default cubemap!\n", pSkyboxBaseName );
		return;
	}
	Msg( "Creating default cubemaps for env_cubemap using skybox %s...\n", pSkyboxBaseName );
			
	// Figure out the mip differences between the two textures
	int iMipLevelOffset = 0;
	int tmp = pSrcVTFTextures[0]->Width();
	while( tmp > DEFAULT_CUBEMAP_SIZE )
	{
		iMipLevelOffset++;
		tmp >>= 1;
	}

	// Create the destination cubemap
	IVTFTexture *pDstCubemap = CreateVTFTexture();
	pDstCubemap->Init( DEFAULT_CUBEMAP_SIZE, DEFAULT_CUBEMAP_SIZE, 1,
		pSrcVTFTextures[0]->Format(), pSrcVTFTextures[0]->Flags() | TEXTUREFLAGS_ENVMAP, 
		pSrcVTFTextures[0]->FrameCount() );

	// First iterate over all frames
	for (int iFrame = 0; iFrame < pDstCubemap->FrameCount(); ++iFrame)
	{
		// Next iterate over all normal cube faces (we know there's 6 cause it's an envmap)
		for (int iFace = 0; iFace < 6; ++iFace )
		{
			// Finally, iterate over all mip levels in the *destination*
			for (int iMip = 0; iMip < pDstCubemap->MipCount(); ++iMip )
			{
				// Copy the bits from the source images into the cube faces
				unsigned char *pSrcBits = pSrcVTFTextures[iFace]->ImageData( iFrame, 0, iMip + iMipLevelOffset );
				unsigned char *pDstBits = pDstCubemap->ImageData( iFrame, iFace, iMip );
				int iSize = pDstCubemap->ComputeMipSize( iMip );
				int iSrcMipSize = pSrcVTFTextures[iFace]->ComputeMipSize( iMip + iMipLevelOffset );

				// !!! FIXME: Set this to black until the LDR/HDR issues are fixed on line ~563 in this file
				memset( pDstBits, 0, iSize );
				continue;

				if ( ( pSrcVTFTextures[iFace]->Width() == 4 ) && ( pSrcVTFTextures[iFace]->Height() == 4 ) ) // If texture is 4x4 square
				{
					// Force mip level 2 to get the 1x1 face
					unsigned char *pSrcBits = pSrcVTFTextures[iFace]->ImageData( iFrame, 0, 2 );
					int iSrcMipSize = pSrcVTFTextures[iFace]->ComputeMipSize( 2 );

					// Replicate 1x1 mip level across entire face
					//memset( pDstBits, 0, iSize ); 
					for ( int i = 0; i < ( iSize / iSrcMipSize ); i++ )
					{
						memcpy( pDstBits + ( i * iSrcMipSize ), pSrcBits, iSrcMipSize ); 
					}
				}
				else if ( pSrcVTFTextures[iFace]->Width() == pSrcVTFTextures[iFace]->Height() ) // If texture is square
				{
					if ( iSrcMipSize != iSize )
					{
						Warning( "%s - ERROR! Cannot copy square face for default cubemap! iSrcMipSize(%d) != iSize(%d)\n", pSkyboxBaseName, iSrcMipSize, iSize );
						memset( pDstBits, 0, iSize );
					}
					else
					{
						// Just copy the mip level
						memcpy( pDstBits, pSrcBits, iSize ); 
					}
				}
				else if ( pSrcVTFTextures[iFace]->Width() == pSrcVTFTextures[iFace]->Height()*2 ) // If texture is rectangle 2x wide
				{
					int iMipWidth, iMipHeight, iMipDepth;
					pDstCubemap->ComputeMipLevelDimensions( iMip, &iMipWidth, &iMipHeight, &iMipDepth );
					if ( ( iMipHeight > 1 ) && ( iSrcMipSize*2 != iSize ) )
					{
						Warning( "%s - ERROR building default cube map! %d*2 != %d\n", pSkyboxBaseName, iSrcMipSize, iSize );
						memset( pDstBits, 0, iSize );
					}
					else
					{
						// Copy row at a time and repeat last row
						memcpy( pDstBits, pSrcBits, iSize/2 ); 
						//memcpy( pDstBits + iSize/2, pSrcBits, iSize/2 );
						int nSrcRowSize = pSrcVTFTextures[iFace]->RowSizeInBytes( iMip + iMipLevelOffset );
						int nDstRowSize = pDstCubemap->RowSizeInBytes( iMip );
						if ( nSrcRowSize != nDstRowSize )
						{
							Warning( "%s - ERROR building default cube map! nSrcRowSize(%d) != nDstRowSize(%d)!\n", pSkyboxBaseName, nSrcRowSize, nDstRowSize );
							memset( pDstBits, 0, iSize );
						}
						else
						{
							for ( int i = 0; i < ( iSize/2 / nSrcRowSize ); i++ )
							{
								memcpy( pDstBits + iSize/2 + i*nSrcRowSize, pSrcBits + iSrcMipSize - nSrcRowSize, nSrcRowSize );
							}
						}
					}
				}
				else
				{
					// ERROR! This code only supports square and rectangluar 2x wide
					Warning( "%s - Couldn't create default cubemap because texture res is %dx%d\n", pSkyboxBaseName, pSrcVTFTextures[iFace]->Width(), pSrcVTFTextures[iFace]->Height() );
					memset( pDstBits, 0, iSize );
					return;
				}
			}
		}
	}

	int flagUnion = 0;
	int i;
	for( i = 0; i < 6; i++ )
	{
		flagUnion |= pSrcVTFTextures[i]->Flags();
	}
	bool bHasAlpha = 
		( ( flagUnion & ( TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA ) ) != 0 );
	
	// Convert the cube to format that we can apply tools to it...
//	ImageFormat originalFormat = pDstCubemap->Format();
	pDstCubemap->ConvertImageFormat( IMAGE_FORMAT_DEFAULT, false );

	if( !bHasAlpha )
	{
		// set alpha to zero since the source doesn't have any alpha in it
		unsigned char *pImageData = pDstCubemap->ImageData();
		int size = pDstCubemap->ComputeTotalSize(); // in bytes!
		unsigned char *pEnd = pImageData + size;
		for( ; pImageData < pEnd; pImageData += 4 )
		{
			pImageData[3] = ( unsigned char )0;
		}
	}

	// Fixup the cubemap facing
	pDstCubemap->FixCubemapFaceOrientation();

	// Now that the bits are in place, compute the spheremaps...
	pDstCubemap->GenerateSpheremap();

	// Convert the cubemap to the final format
	pDstCubemap->ConvertImageFormat( IMAGE_FORMAT_DXT5, false );

	// Write the puppy out!
	char dstVTFFileName[1024];
	Q_snprintf( dstVTFFileName, sizeof( dstVTFFileName ), "materials/maps/%s/cubemapdefault.vtf", pMapName );

	CUtlBuffer outputBuf;
	if (!pDstCubemap->Serialize( outputBuf ))
	{
		Warning( "Error serializing default cubemap %s\n", dstVTFFileName );
		return;
	}

	// spit out the default one.
	iBSPPack->AddBufferToPack( dstVTFFileName, outputBuf.Base(), outputBuf.TellPut(), false );

	// Clean up the textures
	for( i = 0; i < 6; i++ )
	{
		DestroyVTFTexture( pSrcVTFTextures[i] );
	}
	DestroyVTFTexture( pDstCubemap );
#endif
}	

static void AddSampleToBSPFile( bool bHDR, mcubemapsample_t *pSample, const char *matDir, IBSPPack *iBSPPack, CCubemapCollection *pCC )
{
	if ( IsGameConsole() )
		return;

	char inputTextureName[512] = {};
	const char *pHDRSuffix = bHDR ? "_hdr" : "";
	Q_snprintf( inputTextureName, sizeof( inputTextureName ), "%s/c%d_%d_%d%s.vtf", matDir, ( int )pSample->origin[0], 
		( int )pSample->origin[1], ( int )pSample->origin[2], pHDRSuffix );

	if ( pCC && !pCC->Add( inputTextureName ) )
		return; // Already added earlier

	char localPath[1024] = {};
	if ( !g_pFileSystem->RelativePathToFullPath( inputTextureName, "DEFAULT_WRITE_PATH", localPath, sizeof( localPath ) ) || !*localPath )
	{
		Warning( "vtex failed to compile cubemap '%s'!\n", inputTextureName );
	}
	else
	{
		// Rename the cubemap for storage in the BPS ( "blah_hdr.vtf" -> "blah.hdr.vtf" )
		char outputTextureName[512];
		const char *pHDRExtension = bHDR ? ".hdr" : "";
		Q_snprintf( outputTextureName, sizeof( outputTextureName ), "%s/c%d_%d_%d%s.vtf", matDir, ( int )pSample->origin[0], 
			( int )pSample->origin[1], ( int )pSample->origin[2], pHDRExtension );
		Q_FixSlashes( localPath );
		iBSPPack->AddFileToPack( outputTextureName, localPath );
	}
	g_pFileSystem->RemoveFile( inputTextureName, "DEFAULT_WRITE_PATH" );
}


/*
===============
R_BuildCubemapSamples

Take a cubemap at each "cubemap" entity in the current map.
===============
*/
// HOLY CRAP THIS NEEDS TO BE CLEANED UP

//Added these to seperate from R_BuildCubemapSamples to a) clean it up abit and b) fix the issue where if it fails, mouse is disabled.
static bool saveShadows = true;
static bool bDrawWater = true;
static int nSaveLightStyle = -1;
static int bSaveDrawBeams = true;
static bool bSaveMatSpecular = true;
static int nOldOcclusionVal = 1;
static int nOldBloomDisable = 0;
static int originaldrawMRMModelsVal = 1; 
void R_BuildCubemapSamples_PreBuild()
{
	if ( IsGameConsole() )
		return;

	FORCE_DEFAULT_SPLITSCREEN_PLAYER_GUARD;

	// Make sure that the file is writable before building cubemaps.
	Assert( g_pFileSystem->FileExists( GetBaseLocalClient().m_szLevelName, "GAME" ) );
	if( !g_pFileSystem->IsFileWritable( GetBaseLocalClient().m_szLevelName, "GAME" ) )
	{
		Warning( "%s is not writable!!!  Check it out before running buildcubemaps.\n", GetBaseLocalClient().m_szLevelName );
		return;
	}

	// disable the mouse so that it won't be recentered all the bloody time.
	ConVarRef cl_mouseenable( "cl_mouseenable" );
	if( cl_mouseenable.IsValid() )
	{
		cl_mouseenable.SetValue( 0 );
	}
	
	ConVarRef r_shadows( "r_shadows" );
	saveShadows = true;
	if ( r_shadows.IsValid() )
	{
		saveShadows = r_shadows.GetBool();
		r_shadows.SetValue( 0 );
	}
	// Clear the water surface.
	ConVarRef mat_drawwater( "mat_drawwater" );
	bDrawWater = true;
	if ( mat_drawwater.IsValid() )
	{
		bDrawWater = mat_drawwater.GetBool();
		mat_drawwater.SetValue( 0 );
	} 
	nSaveLightStyle = -1;
	ConVarRef r_lightstyle( "r_lightstyle" );
	if ( r_lightstyle.IsValid() )
	{
		nSaveLightStyle = r_lightstyle.GetInt();
		r_lightstyle.SetValue( 0 );
		R_RedownloadAllLightmaps();
	}

	bSaveDrawBeams = r_DrawBeams.GetInt();
	r_DrawBeams.SetValue( 0 );

	bSaveMatSpecular = mat_fastspecular.GetBool();

//	ConVar *r_drawtranslucentworld = ( ConVar * )cv->FindVar( "r_drawtranslucentworld" );
//	ConVar *r_drawtranslucentrenderables = ( ConVar * )cv->FindVar( "r_drawtranslucentrenderables" );

//	bool bSaveDrawTranslucentWorld = true;
//	bool bSaveDrawTranslucentRenderables = true;
//	if( r_drawtranslucentworld )
//	{
//		bSaveDrawTranslucentWorld = r_drawtranslucentworld->GetBool();
		// NOTE! : We use to set this to 0 for HDR.
		//		r_drawtranslucentworld->SetValue( 0 );
//	}
//	if( r_drawtranslucentrenderables )
//	{
//		bSaveDrawTranslucentRenderables = r_drawtranslucentrenderables->GetBool();
		// NOTE! : We use to set this to 0 for HDR.
//		r_drawtranslucentrenderables->SetValue( 0 );
//	}

	static ConVarRef building_cubemaps( "building_cubemaps" );
	if ( building_cubemaps.IsValid() )
	{
		building_cubemaps.SetValue( 1 );
	}
	
	ConVarRef r_portalsopenall( "r_portalsopenall" );
	if( r_portalsopenall.IsValid() )
	{
		r_portalsopenall.SetValue( 1 );
	}

	nOldOcclusionVal = 1;
	ConVarRef r_occlusion( "r_occlusion" );
	if( r_occlusion.IsValid() )
	{
		nOldOcclusionVal = r_occlusion.GetInt();
		r_occlusion.SetValue( 0 );
	}
	
	ConVarRef mat_disable_bloom( "mat_disable_bloom" );
	nOldBloomDisable = 0;
	if ( mat_disable_bloom.IsValid() )
	{
		nOldBloomDisable = mat_disable_bloom.GetInt();
		mat_disable_bloom.SetValue( 1 );
	}
	ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
	if( drawMRMModelsCVar.IsValid() )
		originaldrawMRMModelsVal = drawMRMModelsCVar.GetInt();


}
void R_BuildCubemapSamples_PostBuild()
{
	// re-enable the mouse.
	ConVarRef cl_mouseenable( "cl_mouseenable" );
	if( cl_mouseenable.IsValid() )
	{
		cl_mouseenable.SetValue( 1 );
	}
	ConVarRef r_shadows( "r_shadows" );
	if( r_shadows.IsValid() )
	{
		r_shadows.SetValue( saveShadows );
	}
	ConVarRef mat_drawwater( "mat_drawwater" );
	if ( mat_drawwater.IsValid() )
	{
		mat_drawwater.SetValue( bDrawWater );
	}
	if( bSaveMatSpecular )
	{
		mat_fastspecular.SetValue( "1" );
	}
	else
	{
		mat_fastspecular.SetValue( "0" );
	}

	ConVarRef r_lightstyle( "r_lightstyle" );
	if( r_lightstyle.IsValid() )
	{
		r_lightstyle.SetValue( nSaveLightStyle );
		R_RedownloadAllLightmaps();
	}

	ConVarRef r_portalsopenall( "r_portalsopenall" );
	if( r_portalsopenall.IsValid() )
	{
		r_portalsopenall.SetValue( 0 );
	}
	ConVarRef r_occlusion( "r_occlusion" );
	if( r_occlusion.IsValid() )
	{
		r_occlusion.SetValue( nOldOcclusionVal );
	}
	ConVarRef mat_disable_bloom( "mat_disable_bloom" );
	if ( mat_disable_bloom.IsValid() )
	{
		mat_disable_bloom.SetValue( nOldBloomDisable);
	}

	r_DrawBeams.SetValue( bSaveDrawBeams );
	
	ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
	if( drawMRMModelsCVar.IsValid() )
	{ 
		drawMRMModelsCVar.SetValue( originaldrawMRMModelsVal );
	}

	static ConVarRef building_cubemaps( "building_cubemaps" );
	if ( building_cubemaps.IsValid() )
	{
		building_cubemaps.SetValue( 0 );
	}

}
#ifdef TERROR
static int MapCubemapFaceSize( const mcubemapsample_t &sample, int profile )
{
	// A profile bake keeps all artistic probe positions and caps only the face resolution.
	if ( profile >= 0 )
		return Min( sample.size && sample.size <= 31 ? 1 << ( sample.size - 1 ) : mat_envmaptgasize.GetInt(), 32 );

	if ( !sample.size )
		return mat_envmaptgasize.GetInt();

	// The encoded size comes from the BSP. Reject values outside the
	// shift range before attempting to interpret the exponent.
	return sample.size <= 31 ? 1 << ( sample.size - 1 ) : 0;
}
#endif

#if defined( TERROR ) && defined( _WIN32 ) && !defined( _GAMECONSOLE )
static bool CopyCubemapPackEntries( IZip &zip, const byte *pPak, int nBytes )
{
	const int nEndSize = sizeof( ZIP_EndOfCentralDirRecord );
	for ( int end = nBytes - nEndSize; end >= MAX( 0, nBytes - nEndSize - 65535 ); --end )
	{
		const ZIP_EndOfCentralDirRecord &directory = *reinterpret_cast<const ZIP_EndOfCentralDirRecord *>( pPak + end );
		if ( directory.signature != PKID( 5, 6 ) || directory.commentLength != nBytes - end - nEndSize )
			continue;
		if ( directory.numberOfThisDisk || directory.numberOfTheDiskWithStartOfCentralDirectory ||
			directory.nCentralDirectoryEntries_ThisDisk != directory.nCentralDirectoryEntries_Total ||
			directory.startOfCentralDirOffset > static_cast<unsigned int>( end ) ||
			directory.centralDirectorySize != end - directory.startOfCentralDirOffset )
			return false;

		unsigned int cursor = directory.startOfCentralDirOffset;
		for ( int i = 0; i < directory.nCentralDirectoryEntries_Total; ++i )
		{
			if ( end - cursor < sizeof( ZIP_FileHeader ) )
				return false;
			const ZIP_FileHeader &entry = *reinterpret_cast<const ZIP_FileHeader *>( pPak + cursor );
			cursor += sizeof( ZIP_FileHeader );
			const unsigned int nFields = entry.fileNameLength + entry.extraFieldLength + entry.fileCommentLength;
			if ( entry.signature != PKID( 1, 2 ) || entry.compressionMethod != 0 || ( entry.flags & 1 ) ||
				entry.diskNumberStart || !entry.fileNameLength || entry.fileNameLength >= MAX_PATH ||
				entry.compressedSize != entry.uncompressedSize || nFields > end - cursor ||
				entry.relativeOffsetOfLocalHeader > directory.startOfCentralDirOffset ||
				directory.startOfCentralDirOffset - entry.relativeOffsetOfLocalHeader < sizeof( ZIP_LocalFileHeader ) )
				return false;

			const ZIP_LocalFileHeader &local = *reinterpret_cast<const ZIP_LocalFileHeader *>( pPak + entry.relativeOffsetOfLocalHeader );
			const unsigned int nLocalName = entry.relativeOffsetOfLocalHeader + sizeof( ZIP_LocalFileHeader );
			const uint64 nData = uint64( nLocalName ) + local.fileNameLength + local.extraFieldLength;
			if ( local.signature != PKID( 3, 4 ) || local.compressionMethod != 0 ||
				local.fileNameLength != entry.fileNameLength ||
				nData + entry.uncompressedSize > directory.startOfCentralDirOffset ||
				V_memcmp( pPak + nLocalName, pPak + cursor, local.fileNameLength ) )
				return false;

			char name[MAX_PATH];
			V_memcpy( name, pPak + cursor, entry.fileNameLength );
			name[entry.fileNameLength] = 0;
			if ( V_strlen( name ) != entry.fileNameLength || !V_stricmp( name, PRELOAD_SECTION_NAME ) ||
				zip.FileExistsInZip( name ) )
				return false;
			zip.AddBufferToZip( name, const_cast<byte *>( pPak + nData ), entry.uncompressedSize, false );
			cursor += nFields;
		}
		return cursor == static_cast<unsigned int>( end );
	}
	return false;
}

static bool AddCapturedCubemaps( IZip &zip, const char *pMaterialDir, const worldbrushdata_t &world, bool bHDR )
{
	for ( int i = 0; i < world.m_nCubemapSamples; ++i )
	{
		const Vector &origin = world.m_pCubemapSamples[i].origin;
		char texture[MAX_PATH];
		V_snprintf( texture, sizeof( texture ), "%s/c%d_%d_%d%s.vtf", pMaterialDir,
			int( origin.x ), int( origin.y ), int( origin.z ), bHDR ? "_hdr" : "" );
		CUtlBuffer capture;
		if ( !g_pFileSystem->ReadFile( texture, "DEFAULT_WRITE_PATH", capture ) ||
			capture.TellPut() < 64 || V_memcmp( capture.Base(), "VTF\0", 4 ) )
			return false;
		V_snprintf( texture, sizeof( texture ), "%s/c%d_%d_%d%s.vtf", pMaterialDir,
			int( origin.x ), int( origin.y ), int( origin.z ), bHDR ? ".hdr" : "" );
		zip.AddBufferToZip( texture, capture.Base(), capture.TellPut(), false );
	}
	return true;
}

static bool PackTerrorCubemaps( const char *pMapName, const char *pMaterialDir, const worldbrushdata_t &world, bool bHDR )
{
	char relativeMap[MAX_PATH], map[MAX_OSPATH], staged[MAX_OSPATH];
	V_snprintf( relativeMap, sizeof( relativeMap ), "maps/%s.bsp", pMapName );
	if ( !g_pFileSystem->RelativePathToFullPath( relativeMap, "DEFAULT_WRITE_PATH", map, sizeof( map ), FILTER_CULLPACK ) ||
		V_strlen( map ) + 32 >= sizeof( staged ) )
		return false;

	const long nOriginalTime = g_pFileSystem->GetFileTime( map );
	CUtlBuffer original;
	if ( !g_pFileSystem->ReadFile( map, NULL, original ) || original.TellPut() < sizeof( BSPHeader_t ) )
		return false;
	const byte *pBytes = static_cast<const byte *>( original.Base() );
	BSPHeader_t header = *reinterpret_cast<const BSPHeader_t *>( pBytes );
	if ( !TerrorDecodeBSPHeader( header, original.TellPut() ) )
		return false;
	const bool bVersionFirst = header.lumps[LUMP_ENTITIES].fileofs !=
		reinterpret_cast<const BSPHeader_t *>( pBytes )->lumps[LUMP_ENTITIES].fileofs;
	lump_t &pak = header.lumps[LUMP_PAKFILE];
	const int nOldPakSize = pak.filelen;
	const int nPakStart = nOldPakSize ? pak.fileofs : AlignValue( original.TellPut(), 4 );
	const int nPakEnd = nOldPakSize ? nPakStart + nOldPakSize : original.TellPut();
	if ( nPakStart < sizeof( BSPHeader_t ) || world.m_nCubemapSamples <= 0 )
		return false;

	IZip *pZip = IZip::CreateZip();
	if ( !pZip )
		return false;
	pZip->ForceAlignment( false, true );
	CUtlBuffer newPak;
	const bool bPacked = ( !nOldPakSize || CopyCubemapPackEntries( *pZip, pBytes + nPakStart, nOldPakSize ) ) &&
		AddCapturedCubemaps( *pZip, pMaterialDir, world, bHDR );
	if ( bPacked )
		pZip->SaveToBuffer( newPak );
	IZip::ReleaseZip( pZip );
	if ( !bPacked || !newPak.IsValid() || newPak.TellPut() <= 0 )
		return false;

	const bool bHasSuffix = nPakEnd < original.TellPut();
	const int nPadding = bHasSuffix ? ( ( nOldPakSize - newPak.TellPut() ) & 3 ) : 0;
	const uint64 nResultSize = uint64( nPakStart ) + newPak.TellPut() + nPadding + original.TellPut() - nPakEnd;
	if ( nResultSize >= INT_MAX )
		return false;
	const int nShift = newPak.TellPut() + nPadding - nOldPakSize;
	pak.fileofs = nPakStart;
	pak.filelen = newPak.TellPut();
	CUtlBuffer result( 0, static_cast<int>( nResultSize ) );
	result.Put( pBytes, MIN( nPakStart, original.TellPut() ) );
	for ( int i = original.TellPut(); i < nPakStart; ++i )
		result.PutUnsignedChar( 0 );
	result.Put( newPak.Base(), newPak.TellPut() );
	for ( int i = 0; i < nPadding; ++i )
		result.PutUnsignedChar( 0 );
	if ( bHasSuffix )
		result.Put( pBytes + nPakEnd, original.TellPut() - nPakEnd );
	if ( !result.IsValid() )
		return false;

	for ( int i = 0; i < HEADER_LUMPS; ++i )
	{
		lump_t &lump = header.lumps[i];
		if ( i == LUMP_PAKFILE )
			continue;
		if ( !lump.filelen )
		{
			lump.fileofs = 0;
			continue;
		}
		if ( lump.fileofs + lump.filelen <= nPakStart )
			continue;
		if ( lump.fileofs < nPakEnd )
			return false;
		const int nOldOffset = lump.fileofs;
		lump.fileofs += nShift;
		if ( i != LUMP_GAME_LUMP )
			continue;
		if ( lump.filelen < sizeof( dgamelumpheader_t ) )
			return false;
		byte *pGameLump = static_cast<byte *>( result.Base() ) + lump.fileofs;
		const int count = reinterpret_cast<const dgamelumpheader_t *>( pGameLump )->lumpCount;
		if ( count < 0 || static_cast<unsigned int>( count ) > ( lump.filelen - sizeof( dgamelumpheader_t ) ) / sizeof( dgamelump_t ) )
			return false;
		dgamelump_t *pChildren = reinterpret_cast<dgamelump_t *>( pGameLump + sizeof( dgamelumpheader_t ) );
		for ( int child = 0; child < count; ++child )
		{
			dgamelump_t &entry = pChildren[child];
			if ( entry.fileofs < nOldOffset || entry.fileofs > nOldOffset + lump.filelen ||
				entry.filelen < 0 || entry.filelen > nOldOffset + lump.filelen - entry.fileofs )
				return false;
			entry.fileofs += nShift;
		}
	}
	if ( bVersionFirst )
	{
		for ( int i = 0; i < HEADER_LUMPS; ++i )
		{
			lump_t &lump = header.lumps[i];
			const int version = lump.version;
			lump.version = lump.filelen;
			lump.filelen = lump.fileofs;
			lump.fileofs = version;
		}
	}
	V_memcpy( result.Base(), &header, sizeof( header ) );

	V_snprintf( staged, sizeof( staged ), "%s.cubemaps.%lu.tmp", map, GetCurrentProcessId() );
	if ( !g_pFileSystem->WriteFile( staged, NULL, result ) )
		return false;
	g_pFileSystem->AsyncFinishAll( -1 );
	if ( g_pFileSystem->GetFileTime( map ) != nOriginalTime ||
		g_pFileSystem->Size( map ) != static_cast<unsigned int>( original.TellPut() ) )
	{
		g_pFileSystem->RemoveFile( staged );
		return false;
	}
	const bool bWasMounted = g_pFileSystem->RemoveSearchPath( map, "GAME" );
	const bool bInstalled = MoveFileExA( staged, map, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) != 0;
	if ( bWasMounted )
		g_pFileSystem->AddSearchPath( map, "GAME", PATH_ADD_TO_HEAD );
	if ( !bInstalled )
		g_pFileSystem->RemoveFile( staged );
	return bInstalled;
}
#endif

void R_BuildCubemapSamples( int numIterations
#ifdef TERROR
	, int profile = -1
#endif
	)
{
	if ( IsGameConsole() )
		return;

	// Make sure that the file is writable before building cubemaps.
	Assert( g_pFileSystem->FileExists( GetBaseLocalClient().m_szLevelName, "GAME" ) );
	if( !g_pFileSystem->IsFileWritable( GetBaseLocalClient().m_szLevelName, "GAME" ) )
	{
		Warning( "%s is not writable!!!  Check it out before running buildcubemaps.\n", GetBaseLocalClient().m_szLevelName );
		return;
	}
	
	R_BuildCubemapSamples_PreBuild();

	int bounce;
	for( bounce = 0; bounce < numIterations; bounce++ )
	{
		if( bounce == 0 )
		{
			mat_fastspecular.SetValue( "0" );
		}
		else
		{
			mat_fastspecular.SetValue( "1" );
		}
		UpdateMaterialSystemConfig();
		
		char	mapName[ 256 ];
		IClientEntity *world = entitylist->GetClientEntity( 0 );

		if( world && world->GetModel() )
		{
			const model_t *pModel = world->GetModel();
			const char *pModelName = modelloader->GetName( pModel );
			
			// This handles the case where you have a map in a directory under maps. 
			// We need to keep everything after "maps/" so it looks for the BSP file in the right place.
			if ( Q_stristr( pModelName, "maps/" ) == pModelName ||
				Q_stristr( pModelName, "maps\\" ) == pModelName )
			{
				Q_strncpy( mapName, &pModelName[5], sizeof( mapName ) );
				Q_StripExtension( mapName, mapName, sizeof( mapName ) );
			}
			else
			{
				Q_FileBase( pModelName, mapName, sizeof( mapName ) );
			}
		}
		else
		{
			ConDMsg( "R_BuildCubemapSamples: No map loaded!\n" );
			R_BuildCubemapSamples_PostBuild(); 
			return;
		}
		
		int oldDrawMRMModelsVal = 1;
		ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
		if( drawMRMModelsCVar.IsValid() )
		{
			oldDrawMRMModelsVal = drawMRMModelsCVar.GetInt();
			drawMRMModelsCVar.SetValue( 0 );
		}

		bool bOldLightSpritesActive = ActivateLightSprites( true );

		CSysModule *pModule = NULL;
#ifdef TERROR
		// Use the engine's VTF writer for map probes on all builds of Terror.
		IVTex *ivt = NULL;
#else
		IVTex *ivt = VTex_Load( &pModule );
		if ( !ivt )
			return;
#endif
		
		char matDir[MAX_PATH];
		Q_snprintf( matDir, sizeof(matDir), "materials/maps/%s", mapName );
#ifdef TERROR
		if ( profile >= 0 )
		{
			ConVarRef activeProfile( "sv_environment_cubemap_set", true );
			if ( profile > 9 || profile == 1 || !activeProfile.IsValid() || activeProfile.GetInt() != profile )
			{
				Warning( "Cubemap capture requested profile %d, but the scene is using %d.\n",
					profile, activeProfile.IsValid() ? activeProfile.GetInt() : -1 );
				ActivateLightSprites( bOldLightSpritesActive );
				R_BuildCubemapSamples_PostBuild();
				return;
			}
			V_snprintf( matDir, sizeof( matDir ), "materials/maps/%s/cubemaps/%d", mapName, profile );
		}
#endif
		g_pFileSystem->CreateDirHierarchy( matDir, "DEFAULT_WRITE_PATH" );

		char pTemp[MAX_PATH];
		Q_snprintf( pTemp, sizeof(pTemp), "materialsrc/maps/%s", mapName );

		char pMaterialSrcDir[MAX_PATH];
		GetModContentSubdirectory( pTemp, pMaterialSrcDir, sizeof(pMaterialSrcDir) );

		g_pFileSystem->CreateDirHierarchy( pMaterialSrcDir, NULL );
		
		char gameDir[MAX_OSPATH];
		COM_GetGameDir( gameDir, sizeof( gameDir ) );
		
		model_t *pWorldModel = ( model_t *)world->GetModel();
		const bool bSupportsHDR = g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
		int i;
		for( i = 0; i < pWorldModel->brush.pShared->m_nCubemapSamples; i++ )
		{
			mcubemapsample_t  *pCubemapSample = &pWorldModel->brush.pShared->m_pCubemapSamples[i];

#ifdef TERROR
			const int faceSize = MapCubemapFaceSize( *pCubemapSample, profile );
			if ( !CubemapCaptureSize( faceSize, bSupportsHDR ) )
			{
				Warning( "Cubemap %d requests %d pixels per face, which must be a power of two and fit the capture buffer.\n", i + 1, faceSize );
				ActivateLightSprites( bOldLightSpritesActive );
				R_BuildCubemapSamples_PostBuild();
				return;
			}
#else
			int tgaSize = ( pCubemapSample->size == 0 ) ? mat_envmaptgasize.GetInt() : 1 << ( pCubemapSample->size-1 );
			int screenBufSize = 4 * tgaSize;
			if ( (screenBufSize > videomode->GetModeWidth()) || (screenBufSize > videomode->GetModeHeight()) )
			{
				Warning( "Cube map buffer size %d x %d is bigger than screen!\nRun at a higher resolution! or reduce your cubemap resolution (needs 4X)\n", screenBufSize, screenBufSize );
				// BUGBUG: We'll leak DLLs/handles if we break out here, but this should be infrequent.
				R_BuildCubemapSamples_PostBuild(); 
				return;
			}
#endif
		}

		CCubemapCollection uniqueCubemaps;

		for( i = 0; i < pWorldModel->brush.pShared->m_nCubemapSamples; i++ )
		{
			Warning( "bounce: %d/%d sample: %d/%d\n", bounce+1, numIterations, i+1, pWorldModel->brush.pShared->m_nCubemapSamples );
			mcubemapsample_t  *pCubemapSample = &pWorldModel->brush.pShared->m_pCubemapSamples[i];

			char pVTFName[ MAX_PATH ];
			const char *pHDRSuffix = bSupportsHDR ? "_hdr" : "";
			Q_snprintf( pVTFName, sizeof( pVTFName ), "%s/c%d_%d_%d%s", pMaterialSrcDir, 
				( int )pCubemapSample->origin[0], ( int )pCubemapSample->origin[1],	
				( int )pCubemapSample->origin[2], pHDRSuffix );

#ifdef TERROR
			const int nTgaSize = MapCubemapFaceSize( *pCubemapSample, profile );
			char pNativeOutput[MAX_PATH];
			char pCubemapBase[MAX_PATH];
			V_FileBase( pVTFName, pCubemapBase, sizeof( pCubemapBase ) );
			V_snprintf( pNativeOutput, sizeof( pNativeOutput ), "%s/%s.vtf", matDir, pCubemapBase );
			if ( !BuildSingleCubemap( pVTFName, pCubemapSample->origin, nTgaSize, bSupportsHDR, gameDir, ivt, &uniqueCubemaps, pNativeOutput ) )
			{
				ActivateLightSprites( bOldLightSpritesActive );
				R_BuildCubemapSamples_PostBuild();
				return;
			}
#else
			int nTgaSize = ( pCubemapSample->size == 0 ) ? mat_envmaptgasize.GetInt() : 1 << ( pCubemapSample->size-1 );
			BuildSingleCubemap( pVTFName, pCubemapSample->origin, nTgaSize, bSupportsHDR, gameDir, ivt, &uniqueCubemaps );
#endif
		}
		uniqueCubemaps.Purge(); // Finished compiling cubemaps

		ActivateLightSprites( bOldLightSpritesActive );

		if ( pModule )
			VTex_Unload( pModule );

#ifdef TERROR
		if ( profile >= 0 )
		{
			ConMsg( "Captured %d cubemaps for profile %d in %s.\n",
				pWorldModel->brush.pShared->m_nCubemapSamples, profile, matDir );
			break;
		}
#endif
#if defined( TERROR ) && defined( _WIN32 ) && !defined( _GAMECONSOLE )
		if ( !PackTerrorCubemaps( mapName, matDir, *pWorldModel->brush.pShared, bSupportsHDR ) )
		{
			Warning( "Could not embed cubemaps in maps/%s.bsp. The captured textures are in %s.\n", mapName, matDir );
			R_BuildCubemapSamples_PostBuild();
			return;
		}
		ConMsg( "Embedded %d %s cubemaps in maps/%s.bsp.\n",
			pWorldModel->brush.pShared->m_nCubemapSamples, bSupportsHDR ? "HDR" : "LDR", mapName );
#else
		// load the bsppack dll
		IBSPPack *iBSPPack = NULL;
		pModule = FileSystem_LoadModule( "bsppack" );
		if ( pModule )
		{
			CreateInterfaceFn factory = Sys_GetFactory( pModule );
			if ( factory )
			{
				iBSPPack = ( IBSPPack * )factory( IBSPPACK_VERSION_STRING, NULL );
			}
		}
		if( !iBSPPack )
		{
#ifdef TERROR
			ConMsg( "Cubemaps exported to %s. A compatible bsppack.dll is required to embed them in the BSP.\n", matDir );
			if ( pModule )
				FileSystem_UnloadModule( pModule );
#else
			ConMsg( "Can't load bsppack.dll\n" );
#endif
			R_BuildCubemapSamples_PostBuild(); 
			return;
		}

		iBSPPack->SetHDRMode( bSupportsHDR );

		char mapPath[1024];
		Q_snprintf( mapPath, sizeof( mapPath ), "maps/%s.bsp", mapName );
		iBSPPack->LoadBSPFile( g_pFileSystem, mapPath );
		
		// Cram the textures into the bsp.
		Q_snprintf( matDir, sizeof(matDir), "materials/maps/%s", mapName );

		for ( i=0 ; i < pWorldModel->brush.pShared->m_nCubemapSamples ; i++ )
		{
			mcubemapsample_t *pSample = &pWorldModel->brush.pShared->m_pCubemapSamples[i];
			AddSampleToBSPFile( bSupportsHDR, pSample, matDir, iBSPPack, &uniqueCubemaps );
		}
		uniqueCubemaps.Purge(); // Finished adding cubemaps to BSP file

		Cubemap_CreateDefaultCubemap( mapName, iBSPPack );
		
		iBSPPack->WriteBSPFile( mapPath );
		iBSPPack->ClearPackFile();
		FileSystem_UnloadModule( pModule );
#endif

		if ( Host_IsSinglePlayerGame() )
		{
			// use restart setpos to back to the same point in the same map
			Cbuf_AddText( Cbuf_GetCurrentPlayer(), "restart setpos\n" );
		}
		else
		{
			// can't use restart in a multiplayer game, so just load the map in listen server mode.
			// FIXME: Could add a setpos x y z setang a b c to end of the map command to reset the location, but l4d stomps it with a spawn point. 
			Cbuf_AddText( Cbuf_GetCurrentPlayer(), va( "map %s\n", mapName ) );
		}
	}

	R_BuildCubemapSamples_PostBuild(); 

	UpdateMaterialSystemConfig();

	// after map reloads, run any state that had to wait for map to reload
	reload_materials.SetValue( 1 );
}

#if !defined( DEDICATED ) && !defined( _GAMECONSOLE )
CON_COMMAND( buildcubemaps, "Rebuild cubemaps." )
{
	extern void V_RenderVGuiOnly();

	bool bAllow = Host_AllowQueuedMaterialSystem(false);

	// do this to force a frame to render so the material system syncs up to single thread mode
	V_RenderVGuiOnly();
#ifdef TERROR
	if ( args.ArgC() == 3 && CommandLine()->HasParm( "-buildcubemaps" ) )
	{
		R_BuildCubemapSamples( 1, atoi( args[2] ) );
	}
	else
#endif
	if ( args.ArgC() == 1 )
	{
		R_BuildCubemapSamples( 1 );
	}
	else if( args.ArgC() == 2 )
	{
		R_BuildCubemapSamples( atoi( args[ 1 ] ) );
	}
	else
	{
		ConMsg( "Usage: buildcubemaps [numBounces]\n" );
	}
	Host_AllowQueuedMaterialSystem(bAllow);
}
#endif // DEDICATED

#endif
