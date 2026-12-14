//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Responsible for drawing the scene
//
//===========================================================================//

#include "cbase.h"
#ifdef TERROR
#include "dynamic_water.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#endif
#ifdef TERROR
#include "c_env_cascade_light.h"
#include "terror/c_env_procedural_sky.h"
extern ConVar cl_csm_disable_culling;
extern ConVar cl_csm_world_shadows;
extern ConVar cl_csm_world_shadows_in_viewmodelcascade;
extern ConVar cl_csm_shadows;
extern ConVar cl_csm_translucent_shadows;
extern ConVar cl_csm_translucent_shadows_using_opaque_path;
extern ConVar cl_csm_rope_shadows;
static const int DF_TERROR_FAST_REFLECTION = 0x800000;
static ConVar r_flashlightdepth_drawtranslucents( "r_flashlightdepth_drawtranslucents", "0", FCVAR_RELEASE );
extern void BuildCSMRenderablesList( const struct SetupRenderInfo_t &info, const CVolumeCuller *pCuller );
#endif
#include "view.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "ivieweffects.h"
#include "iinput.h"
#include "model_types.h"
#include "clientsideeffects.h"
#include "particlemgr.h"
#include "viewrender.h"
#include "iclientmode.h"
#include "voice_status.h"
#include "glow_overlay.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterialsystem.h"
#include "detailobjectsystem.h"
#include "tier0/vprof.h"
#include "tier1/mempool.h"
#include "vstdlib/jobthread.h"
#include "datacache/imdlcache.h"
#include "engine/ienginetrace.h"
#include "engine/ivmodelinfo.h"
#include "tier0/icommandline.h"
#include "view_scene.h"
#include "particles_ez.h"
#include "engine/istaticpropmgr.h"
#include "engine/ivdebugoverlay.h"
#include "c_pixel_visibility.h"
#include "precache_register.h"
#include "c_rope.h"
#include "c_effects.h"
#include "smoke_fog_overlay.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "vgui_int.h"
#include "ienginevgui.h"
#include "screenspaceeffects.h"
#include "toolframework_client.h"
#include "c_func_reflective_glass.h"
#include "keyvalues.h"
#include "renderparm.h"
#include "modelrendersystem.h"
#include "vgui/isurface.h"

#if defined( LEFT4DEAD )
#include "zombiebot/clientinfected.h"
#include "infectedragdoll.h"
#endif

#ifdef PORTAL
//#include "c_portal_player.h"
#include "portal_render_targets.h"
#include "portalrender.h"
#endif
#if ( defined( HL2_CLIENT_DLL ) || defined( CSTRIKE_DLL ) || defined( INFESTED_DLL ) ) && !defined( TERROR )
#define USE_MONITORS
#endif
#include "rendertexture.h"
#include "viewpostprocess.h"
#include "viewdebug.h"

#ifdef USE_MONITORS
#include "c_point_camera.h"
#endif // USE_MONITORS

// Projective textures
#include "c_env_projected_texture.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


static void testfreezeframe_f( void )
{
	view->FreezeFrame( 3.0 );
}
static ConCommand test_freezeframe( "test_freezeframe", testfreezeframe_f, "Test the freeze frame code.", FCVAR_CHEAT );

//-----------------------------------------------------------------------------

static ConVar r_visocclusion( "r_visocclusion", "0", FCVAR_CHEAT );
extern ConVar r_flashlightdepthtexture;
extern ConVar vcollide_wireframe;
extern ConVar mat_motion_blur_enabled;
extern ConVar r_depthoverlay;
extern ConVar mat_viewportscale;
extern ConVar mat_viewportupscale;

static ConVar r_novis( "r_novis","0", FCVAR_CHEAT, "Turn off the PVS." ); // Copied from engine/mod_vis.cpp

//-----------------------------------------------------------------------------
// Convars related to controlling rendering
//-----------------------------------------------------------------------------
static ConVar cl_max_shadow_renderable_dist("cl_max_shadow_renderable_dist", "3000", FCVAR_CHEAT, "Max distance from the camera at which things will be rendered for shadows" );

ConVar r_entityclips( "r_entityclips", "1" ); //FIXME: Nvidia drivers before 81.94 on cards that support user clip planes will have problems with this, require driver update? Detect and disable?

// Matches the version in the engine
static ConVar r_drawopaqueworld( "r_drawopaqueworld", "1", FCVAR_CHEAT );
static ConVar r_drawtranslucentworld( "r_drawtranslucentworld", "1", FCVAR_CHEAT );
static ConVar r_3dsky( "r_3dsky","1", FCVAR_RELEASE, "Enable the rendering of 3d sky boxes" );
static ConVar r_3dskyonly( "r_3dskyonly", "0", FCVAR_CHEAT, "Only draw the 3d skybox. . skip the rest of the world." );
static ConVar r_skybox( "r_skybox","1", FCVAR_CHEAT, "Enable the rendering of sky boxes" );
ConVar r_drawviewmodel( "r_drawviewmodel","1", FCVAR_CHEAT );
static ConVar r_drawtranslucentrenderables( "r_drawtranslucentrenderables", "1", FCVAR_CHEAT );
static ConVar r_drawopaquerenderables( "r_drawopaquerenderables", "1", FCVAR_CHEAT );

ConVar r_flashlightvolumetrics( "r_flashlightvolumetrics", "1" );
ConVar r_flashlightvolumetricsdrawnatend( "r_flashlightvolumetricsdrawnatend", "1" );


// FIXME: This is not static because we needed to turn it off for TF2 playtests
ConVar r_DrawDetailProps( "r_DrawDetailProps", "1", FCVAR_RELEASE, "0=Off, 1=Normal, 2=Wireframe" );

ConVar r_worldlistcache( "r_worldlistcache", "1" , FCVAR_RELEASE);
static ConVar r_threaded_buildWRlist( "r_threaded_buildWRlist", "1", FCVAR_DEVELOPMENTONLY, "Thread world render-list construction per view" );

//-----------------------------------------------------------------------------
// Convars related to fog color
//-----------------------------------------------------------------------------
static void GetFogColor( fogparams_t *pFogParams, float *pColor, bool ignoreOverride = false, bool ignoreHDRColorScale = false );
static float GetFogMaxDensity( fogparams_t *pFogParams, bool ignoreOverride = false );
static bool GetFogEnable( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetFogStart( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetFogEnd( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetSkyboxFogStart( bool ignoreOverride = false );
static float GetSkyboxFogEnd( bool ignoreOverride = false );
static float GetSkyboxFogMaxDensity( bool ignoreOverride = false );
static void GetSkyboxFogColor( float *pColor, bool ignoreOverride = false, bool ignoreHDRColorScale = false );
static void FogOverrideCallback( IConVar *pConVar, char const *pOldString, float flOldValue );
static ConVar fog_override( "fog_override", "0", FCVAR_CHEAT, "Overrides the map's fog settings (-1 populates fog_ vars with map's values)", FogOverrideCallback );
// set any of these to use the maps fog
static ConVar fog_start( "fog_start", "-1", FCVAR_CHEAT );
static ConVar fog_end( "fog_end", "-1", FCVAR_CHEAT );
static ConVar fog_color( "fog_color", "-1 -1 -1", FCVAR_CHEAT );
static ConVar fog_enable( "fog_enable", "1", FCVAR_CHEAT );
static ConVar fog_startskybox( "fog_startskybox", "-1", FCVAR_CHEAT );
static ConVar fog_endskybox( "fog_endskybox", "-1", FCVAR_CHEAT );
static ConVar fog_maxdensityskybox( "fog_maxdensityskybox", "-1", FCVAR_CHEAT );
static ConVar fog_colorskybox( "fog_colorskybox", "-1 -1 -1", FCVAR_CHEAT );
static ConVar fog_enableskybox( "fog_enableskybox", "1", FCVAR_CHEAT );
static ConVar fog_maxdensity( "fog_maxdensity", "-1", FCVAR_CHEAT );
static ConVar fog_hdrcolorscale( "fog_hdrcolorscale", "-1", FCVAR_CHEAT );
static ConVar fog_hdrcolorscaleskybox( "fog_hdrcolorscaleskybox", "-1", FCVAR_CHEAT );

void SetupCurrentView( const Vector &vecOrigin, const QAngle &angles, view_id_t viewID, bool bDrawWorldNormal = false, bool bCullFrontFaces = false );
void FinishCurrentView();

static void FogOverrideCallback( IConVar *pConVar, char const *pOldString, float flOldValue )
{
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	ConVarRef var( pConVar );
	if ( var.GetInt() == -1 )
	{
		fogparams_t *pFogParams = localPlayer->GetFogParams();

		float fogColor[3];
		fog_start.SetValue( GetFogStart( pFogParams, true ) );
		fog_end.SetValue( GetFogEnd( pFogParams, true ) );
		GetFogColor( pFogParams, fogColor, true, true );
		fog_color.SetValue( VarArgs( "%.1f %.1f %.1f", fogColor[0]*255, fogColor[1]*255, fogColor[2]*255 ) );
		fog_enable.SetValue( GetFogEnable( pFogParams, true ) );
		fog_startskybox.SetValue( GetSkyboxFogStart( true ) );
		fog_endskybox.SetValue( GetSkyboxFogEnd( true ) );
		fog_maxdensityskybox.SetValue( GetSkyboxFogMaxDensity( true ) );
		GetSkyboxFogColor( fogColor, true, true );
		fog_colorskybox.SetValue( VarArgs( "%.1f %.1f %.1f", fogColor[0]*255, fogColor[1]*255, fogColor[2]*255 ) );
		fog_enableskybox.SetValue( localPlayer->m_Local.m_skybox3d.fog.enable.Get() );
		fog_maxdensity.SetValue( GetFogMaxDensity( pFogParams, true ) );
		fog_hdrcolorscale.SetValue( pFogParams->HDRColorScale );
		fog_hdrcolorscaleskybox.SetValue( localPlayer->m_Local.m_skybox3d.fog.HDRColorScale.Get() );
	}
}

//-----------------------------------------------------------------------------
// Water-related convars
//-----------------------------------------------------------------------------
static ConVar r_debugcheapwater( "r_debugcheapwater", "0", FCVAR_CHEAT );
#ifndef _X360
static ConVar r_waterforceexpensive( "r_waterforceexpensive", "0" , FCVAR_RELEASE);
#endif
static ConVar r_waterforcereflectentities( "r_waterforcereflectentities", "0" , FCVAR_RELEASE);
static ConVar r_WaterDrawRefraction( "r_WaterDrawRefraction", "1", FCVAR_RELEASE, "Enable water refraction" );
static ConVar r_WaterDrawReflection( "r_WaterDrawReflection", "1", FCVAR_RELEASE, "Enable water reflection" );
static ConVar r_ForceWaterLeaf( "r_ForceWaterLeaf", "1", FCVAR_RELEASE, "Enable for optimization to water - considers view in leaf under water for purposes of culling" );
static ConVar mat_drawwater( "mat_drawwater", "1", FCVAR_CHEAT );
static ConVar mat_clipz( "mat_clipz", "1" );


//-----------------------------------------------------------------------------
// Other convars
//-----------------------------------------------------------------------------
static ConVar cl_drawmonitors( "cl_drawmonitors", "1" );
static ConVar r_eyewaterepsilon( "r_eyewaterepsilon", "7.0f", FCVAR_CHEAT );

extern ConVar cl_leveloverview;

ConVar r_fastzreject( "r_fastzreject", "0", 0, "Activate/deactivates a fast z-setting algorithm to take advantage of hardware with fast z reject. Use -1 to default to hardware settings" );

//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
static Vector g_vecCurrentRenderOrigin(0,0,0);
static QAngle g_vecCurrentRenderAngles(0,0,0);
static Vector g_vecCurrentVForward(0,0,0), g_vecCurrentVRight(0,0,0), g_vecCurrentVUp(0,0,0);
static VMatrix g_matCurrentCamInverse;
bool s_bCanAccessCurrentView = false;
IntroData_t *g_pIntroData = NULL;
static bool	g_bRenderingView = false;			// For debugging...
static int g_CurrentViewID = VIEW_NONE;
bool g_bRenderingScreenshot = false;

static FrustumCache_t s_FrustumCache;
FrustumCache_t *FrustumCache( void )
{
	return &s_FrustumCache;
}


#define FREEZECAM_SNAPSHOT_FADE_SPEED 340
float g_flFreezeFlash[ MAX_SPLITSCREEN_PLAYERS ];

//-----------------------------------------------------------------------------

CON_COMMAND_F( r_cheapwaterstart, "Set cheap water start distance.", FCVAR_RELEASE )
{
	if( args.ArgC() == 2 )
	{
		float dist = atof( args[ 1 ] );
		view->SetCheapWaterStartDistance( dist );
	}
	else
	{
		float start, end;
		view->GetWaterLODParams( start, end );
		Warning( "r_cheapwaterstart: %f\n", start );
	}
}

CON_COMMAND_F( r_cheapwaterend, "Set cheap water end distance.", FCVAR_RELEASE )
{
	if( args.ArgC() == 2 )
	{
		float dist = atof( args[ 1 ] );
		view->SetCheapWaterEndDistance( dist );
	}
	else
	{
		float start, end;
		view->GetWaterLODParams( start, end );
		Warning( "r_cheapwaterend: %f\n", end );
	}
}


#ifdef PORTAL2
struct AperturePhotoViewQueue_t
{
	EHANDLE hEnt;
	ITexture *pTexture;
	int iFailedTries;
};
CUtlVector<AperturePhotoViewQueue_t> g_AperturePhotoQueue;

void Aperture_QueuePhotoView( EHANDLE hPhotoEntity, ITexture *pRenderTarget )
{
	if( pRenderTarget == NULL )
		return;

	AperturePhotoViewQueue_t temp;
	temp.hEnt = hPhotoEntity;
	temp.pTexture = pRenderTarget;
	temp.iFailedTries = 0;
	
	g_AperturePhotoQueue.AddToTail( temp );
}
#endif



//-----------------------------------------------------------------------------
// Describes a pruned set of leaves to be rendered this view. Reference counted
// because potentially shared by a number of views
//-----------------------------------------------------------------------------
struct ClientWorldListInfo_t : public CRefCounted1<WorldListInfo_t>
{
	ClientWorldListInfo_t() 
	{ 
		memset( (WorldListInfo_t *)this, 0, sizeof(WorldListInfo_t) ); 
		m_pOriginalLeafIndex = NULL;
		m_bPooledAlloc = false;
	}

	// Allocate a list intended for pruning
	static ClientWorldListInfo_t *AllocPooled( const ClientWorldListInfo_t &exemplar );

	// Because we remap leaves to eliminate unused leaves, we need a remap
	// when drawing translucent surfaces, which requires the *original* leaf index
	// using m_pOriginalLeafIndex[ remapped leaf index ] == actual leaf index
	uint16 *m_pOriginalLeafIndex;

private:
	virtual bool OnFinalRelease();

	bool m_bPooledAlloc;
	static CObjectPool<ClientWorldListInfo_t> gm_Pool;
};


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

class CWorldListCache
{
public:
	CWorldListCache()
	{

	}
	void Flush()
	{
		for ( int i = m_Entries.FirstInorder(); i != m_Entries.InvalidIndex(); i = m_Entries.NextInorder( i ) )
		{
			delete m_Entries[i];
		}
		m_Entries.RemoveAll();
	}

	bool Find( const CViewSetup &viewSetup, IWorldRenderList **ppList, ClientWorldListInfo_t **ppListInfo )
	{
		Entry_t lookup( viewSetup );

		int i = m_Entries.Find( &lookup );

		if ( i != m_Entries.InvalidIndex() )
		{
			Entry_t *pEntry = m_Entries[i];
			*ppList = InlineAddRef( pEntry->pList );
			*ppListInfo = InlineAddRef( pEntry->pListInfo );
			return true;
		}

		return false;
	}

	void Add( const CViewSetup &viewSetup, IWorldRenderList *pList, ClientWorldListInfo_t *pListInfo )
	{
		m_Entries.Insert( new Entry_t( viewSetup, pList, pListInfo ) );
	}

private:
	struct Entry_t
	{
		Entry_t( const CViewSetup &viewSetup, IWorldRenderList *pList = NULL, ClientWorldListInfo_t *pListInfo = NULL ) :
			pList( ( pList ) ? InlineAddRef( pList ) : NULL ),
			pListInfo( ( pListInfo ) ? InlineAddRef( pListInfo ) : NULL )
		{
            // @NOTE (toml 8/18/2006): because doing memcmp, need to fill all of the fields and the padding!
			memset( &m_bOrtho, 0, offsetof(Entry_t, pList ) - offsetof(Entry_t, m_bOrtho ) );
			m_bOrtho = viewSetup.m_bOrtho;			
			m_OrthoLeft = viewSetup.m_OrthoLeft;		
			m_OrthoTop = viewSetup.m_OrthoTop;
			m_OrthoRight = viewSetup.m_OrthoRight;
			m_OrthoBottom = viewSetup.m_OrthoBottom;
			fov = viewSetup.fov;				
			origin = viewSetup.origin;					
			angles = viewSetup.angles;				
			zNear = viewSetup.zNear;			
			zFar = viewSetup.zFar;			
			m_flAspectRatio = viewSetup.m_flAspectRatio;
			m_bOffCenter = viewSetup.m_bOffCenter;
			m_flOffCenterTop = viewSetup.m_flOffCenterTop;
			m_flOffCenterBottom = viewSetup.m_flOffCenterBottom;
			m_flOffCenterLeft = viewSetup.m_flOffCenterLeft;
			m_flOffCenterRight = viewSetup.m_flOffCenterRight;
		}

		~Entry_t()
		{
			if ( pList )
				pList->Release();
			if ( pListInfo )
				pListInfo->Release();
		}

		// The fields from CViewSetup that would actually affect the list
		float	m_OrthoLeft;		
		float	m_OrthoTop;
		float	m_OrthoRight;
		float	m_OrthoBottom;
		float	fov;				
		Vector	origin;					
		QAngle	angles;				
		float	zNear;			
		float	zFar;			
		float	m_flAspectRatio;
		float	m_flOffCenterTop;
		float	m_flOffCenterBottom;
		float	m_flOffCenterLeft;
		float	m_flOffCenterRight;
		bool	m_bOrtho;			
		bool	m_bOffCenter;

		IWorldRenderList *pList;
		ClientWorldListInfo_t *pListInfo;
	};

	class CEntryComparator
	{
	public:
		CEntryComparator( int ) {}
		bool operator!() const { return false; }
		bool operator()( const Entry_t *lhs, const Entry_t *rhs ) const 
		{ 
			return ( memcmp( lhs, rhs, sizeof(Entry_t) - ( sizeof(Entry_t) - offsetof(Entry_t, pList ) ) ) < 0 );
		}
	};

	CUtlRBTree<Entry_t *, unsigned short, CEntryComparator> m_Entries;
};

CWorldListCache g_WorldListCache;

// The engine's CBuildWorldListsJob keeps pointers into this data until it
// finishes. Each nested view therefore owns a stable slot until its job and
// main-thread epilogue have completed.
class CWorldListBuildTracker
{
public:
	struct ViewData_t
	{
		ViewData_t() :
			m_pJob( NULL ),
			m_pWorldRenderList( NULL ),
			m_pWorldListInfo( NULL ),
			m_bBuildPending( false ),
			m_bJobSubmitted( false ),
			m_bCachePending( false ),
			m_bShadowDepth( false )
		{
		}

		CJob *m_pJob;
		IWorldRenderList *m_pWorldRenderList;
		ClientWorldListInfo_t *m_pWorldListInfo;
		// Frustum_t is itself ALIGN16; do not append the MSVC prefix attribute.
		Frustum_t m_Frustum;
		CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > m_AreaFrustums;
		CViewSetup m_ViewSetup;
		bool m_bBuildPending;
		bool m_bJobSubmitted;
		bool m_bCachePending;
		bool m_bShadowDepth;
	};

	CWorldListBuildTracker() :
		m_nCurrentViewID( -1 ),
		m_nNextFreeViewID( 0 ),
		m_nRenderViewDepth( 0 ),
		m_bCurrentBuildJobSubmitted( false )
	{
	}

	void BeginRenderView()
	{
		if ( m_nRenderViewDepth++ == 0 )
		{
			FlushAll();
			m_ViewStack.RemoveAll();
			m_nCurrentViewID = -1;
			m_nNextFreeViewID = 0;
		}
	}

	void EndRenderView()
	{
		Assert( m_nRenderViewDepth > 0 );
		if ( --m_nRenderViewDepth == 0 )
		{
			FlushAll();
			m_ViewStack.RemoveAll();
			m_nCurrentViewID = -1;
			m_nNextFreeViewID = 0;
		}
	}

	int PushBuildView()
	{
		int viewID = -1;
		if ( m_nNextFreeViewID < MAX_CONCURRENT_BUILDVIEWS )
		{
			viewID = m_nNextFreeViewID++;
			Assert( !m_ViewData[viewID].m_bBuildPending );
		}
		else
		{
			Warning( "World-list build view limit exceeded; using the inline path for this nested view.\n" );
		}

		// Push even the invalid sentinel so a nested overflow cannot accidentally
		// queue work into its parent's slot.
		m_ViewStack.AddToTail( viewID );
		m_nCurrentViewID = viewID;
		return viewID;
	}

	void PopBuildView( int viewID )
	{
		Assert( m_ViewStack.Count() > 0 );
		Assert( m_ViewStack.Tail() == viewID );
		if ( viewID >= 0 )
		{
			// AddView normally completes the view before popping. Keep this barrier
			// as a safety net for paths that return before reaching a consumer.
			Complete( viewID, false );
		}
		m_ViewStack.Remove( m_ViewStack.Count() - 1 );
		m_nCurrentViewID = m_ViewStack.Count() ? m_ViewStack.Tail() : -1;
	}

	int BeginWorldListBuild( const CViewSetup &viewSetup, IWorldRenderList *pList, ClientWorldListInfo_t *pInfo, bool bShadowDepth, bool bCache )
	{
		m_bCurrentBuildJobSubmitted = false;
		if ( m_nCurrentViewID < 0 || m_nCurrentViewID >= MAX_CONCURRENT_BUILDVIEWS )
			return -1;

		ViewData_t &view = m_ViewData[m_nCurrentViewID];
		if ( view.m_bBuildPending || view.m_pJob )
		{
			Warning( "World-list slot reused before its previous job completed; draining it before reuse.\n" );
			Complete( m_nCurrentViewID, false );
		}

		Assert( pList && pInfo );
		view.m_pWorldRenderList = pList ? InlineAddRef( pList ) : NULL;
		view.m_pWorldListInfo = pInfo ? InlineAddRef( pInfo ) : NULL;
		if ( bCache )
		{
			view.m_ViewSetup = viewSetup;
			view.m_ViewSetup.m_pCSMVolumeCuller = NULL; // Cache keys never retain the view-owned culler.
		}
		view.m_bBuildPending = true;
		view.m_bJobSubmitted = false;
		view.m_bCachePending = bCache;
		view.m_bShadowDepth = bShadowDepth;
		return m_nCurrentViewID;
	}

	bool WasCurrentBuildJobSubmitted() const
	{
		return m_bCurrentBuildJobSubmitted;
	}

	bool IsThreaded() const
	{
		return m_nCurrentViewID >= 0 && m_nCurrentViewID < MAX_CONCURRENT_BUILDVIEWS &&
			m_ViewData[m_nCurrentViewID].m_bBuildPending && r_threaded_buildWRlist.GetBool() && g_pThreadPool != NULL;
	}

	void QueueBuildWorldListJob( CJob *pJob )
	{
		if ( !pJob )
			return;
		m_bCurrentBuildJobSubmitted = true;
		if ( m_nCurrentViewID >= 0 && m_nCurrentViewID < MAX_CONCURRENT_BUILDVIEWS && m_ViewData[m_nCurrentViewID].m_bBuildPending )
			m_ViewData[m_nCurrentViewID].m_bJobSubmitted = true;

		if ( !IsThreaded() )
		{
			pJob->Execute();
			return;
		}

		ViewData_t &view = m_ViewData[m_nCurrentViewID];
		if ( view.m_pJob )
		{
			Warning( "A world-list job is already queued for this view; executing the additional job inline.\n" );
			pJob->Execute();
			return;
		}

		// Keep one reference in the view slot. AddJob takes a queue reference
		// when worker threads are available; the engine releases its original
		// reference immediately after this callback returns.
		pJob->AddRef();
		view.m_pJob = pJob;
		pJob->SetFlags( pJob->GetFlags() | JF_QUEUE );
		g_pThreadPool->AddJob( pJob );
	}

	void CacheFrustumData( const Frustum_t &frustum,
		const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > &areaFrustums,
		Frustum_t *pFallbackFrustum,
		CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *pFallbackAreaFrustums )
	{
		if ( m_nCurrentViewID >= 0 && m_nCurrentViewID < MAX_CONCURRENT_BUILDVIEWS )
		{
			ViewData_t &view = m_ViewData[m_nCurrentViewID];
			view.m_Frustum = frustum;
			view.m_AreaFrustums.CopyArray( areaFrustums.Base(), areaFrustums.Count() );
		}
		else
		{
			if ( pFallbackFrustum )
				*pFallbackFrustum = frustum;
			if ( pFallbackAreaFrustums )
				pFallbackAreaFrustums->CopyArray( areaFrustums.Base(), areaFrustums.Count() );
		}
	}

	const Frustum_t *GetBuildViewFrustum( const Frustum_t *pFallbackFrustum ) const
	{
		if ( m_nCurrentViewID >= 0 && m_nCurrentViewID < MAX_CONCURRENT_BUILDVIEWS )
			return &m_ViewData[m_nCurrentViewID].m_Frustum;
		return pFallbackFrustum;
	}

	const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *GetBuildViewAreaFrustums(
		const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *pFallbackAreaFrustums ) const
	{
		if ( m_nCurrentViewID >= 0 && m_nCurrentViewID < MAX_CONCURRENT_BUILDVIEWS )
			return &m_ViewData[m_nCurrentViewID].m_AreaFrustums;
		return pFallbackAreaFrustums;
	}

	void Complete( int viewID, bool bPublishCache )
	{
		if ( viewID < 0 || viewID >= MAX_CONCURRENT_BUILDVIEWS )
			return;

		ViewData_t &view = m_ViewData[viewID];
		if ( !view.m_bBuildPending )
			return;

		if ( view.m_pJob )
		{
			CJob *pJob = view.m_pJob;
			pJob->WaitForFinish();
			AssertMsg( pJob->Executed(), "CBuildWorldListsJob did not complete successfully" );
			SafeRelease( view.m_pJob );
		}

		Assert( view.m_pWorldRenderList && view.m_pWorldListInfo );
		if ( view.m_pWorldRenderList && view.m_pWorldListInfo )
		{
			// AddDecalSurfs and dynamic-lightmap work are main-thread epilogue work.
			// R_BuildWorldLists can return early on lost video memory before starting
			// Shader_WorldBegin/queueing; in that case there is no epilogue to run.
			if ( view.m_bJobSubmitted )
				render->BuildWorldLists_Epilogue( view.m_pWorldRenderList, view.m_pWorldListInfo, view.m_bShadowDepth );
			if ( bPublishCache && view.m_bCachePending && r_worldlistcache.GetBool() )
				g_WorldListCache.Add( view.m_ViewSetup, view.m_pWorldRenderList, view.m_pWorldListInfo );
		}

		SafeRelease( view.m_pWorldRenderList );
		SafeRelease( view.m_pWorldListInfo );
		view.m_bBuildPending = false;
		view.m_bJobSubmitted = false;
		view.m_bCachePending = false;
		view.m_bShadowDepth = false;
	}

	void FlushAll()
	{
		for ( int i = 0; i < MAX_CONCURRENT_BUILDVIEWS; ++i )
			Complete( i, false );
	}

	void PurgeAll()
	{
		FlushAll();
		m_ViewStack.Purge();
		for ( int i = 0; i < MAX_CONCURRENT_BUILDVIEWS; ++i )
			m_ViewData[i].m_AreaFrustums.Purge();
		m_nCurrentViewID = -1;
		m_nNextFreeViewID = 0;
		m_nRenderViewDepth = 0;
		m_bCurrentBuildJobSubmitted = false;
	}

private:
	ViewData_t m_ViewData[MAX_CONCURRENT_BUILDVIEWS];
	CUtlVector<int> m_ViewStack;
	int m_nCurrentViewID;
	int m_nNextFreeViewID;
	int m_nRenderViewDepth;
	bool m_bCurrentBuildJobSubmitted;
};

static CWorldListBuildTracker g_WorldListBuildTracker;

bool ViewRender_IsBuildWRThreaded( void )
{
	return g_WorldListBuildTracker.IsThreaded();
}

void ViewRender_QueueBuildWorldListJob( CJob *pJob )
{
	g_WorldListBuildTracker.QueueBuildWorldListJob( pJob );
}

void ViewRender_CacheBuildFrustumData( const Frustum_t &frustum,
	const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > &areaFrustums,
	Frustum_t *pFallbackFrustum,
	CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *pFallbackAreaFrustums )
{
	g_WorldListBuildTracker.CacheFrustumData( frustum, areaFrustums, pFallbackFrustum, pFallbackAreaFrustums );
}

const Frustum_t *ViewRender_GetBuildViewFrustum( const Frustum_t *pFallbackFrustum )
{
	return g_WorldListBuildTracker.GetBuildViewFrustum( pFallbackFrustum );
}

const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *ViewRender_GetBuildViewAreaFrustums(
	const CUtlVector< Frustum_t, CUtlMemoryAligned< Frustum_t, 16 > > *pFallbackAreaFrustums )
{
	return g_WorldListBuildTracker.GetBuildViewAreaFrustums( pFallbackAreaFrustums );
}

void ViewRender_FlushBuildWorldListJobs( void )
{
	g_WorldListBuildTracker.PurgeAll();
	// Drop cached list/info references before R_LevelShutdown purges the pools.
	g_WorldListCache.Flush();
}

class CScopedWorldListBuildRender
{
public:
	CScopedWorldListBuildRender() { g_WorldListBuildTracker.BeginRenderView(); }
	~CScopedWorldListBuildRender() { g_WorldListBuildTracker.EndRenderView(); }
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CBaseWorldView : public CRendering3dView
{
	DECLARE_CLASS( CBaseWorldView, CRendering3dView );
protected:
	CBaseWorldView(CViewRender *pMainView) : CRendering3dView( pMainView ), m_flWaterFogFar( 0.0f ) {}

	virtual bool	AdjustView( float waterHeight );

	void			DrawSetup( float waterHeight, int flags, float waterZAdjust, int iForceViewLeaf = -1 );
	void			DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd );

	virtual void	PushView( float waterHeight );
	virtual void	PopView();

protected:
	void DrawWaterFogFarPlane( float flWaterFogEnd );

	float m_flWaterFogFar;
};

#ifdef TERROR
// Dynamic trigger volumes have no BSP water leaf. Build the standard Source
// water render targets explicitly instead of sampling an untouched texture.
static bool s_bDynamicWaterTargetsReady = false;

static bool IsEyeInsideDynamicWaterBody( int body, const Vector &eye, bool eyeInWater )
{
    if ( !eyeInWater )
        return false;

    Vector lo, hi;
    if ( !DynamicWaterBounds( body, lo, hi ) || eye.z < lo.z )
        return false;

    // Do not clamp the eye into a brush: standing on a low beach outside
    // the water volume must not switch its optical passes to underwater.
    return DynamicWaterBodyContents( body, eye, gpGlobals->curtime );
}

// The water brush has no native BSP fog volume. Use the actual wave surface
// and the same optical medium in the main view and the underwater reflection.
static bool GetDynamicUnderwaterOptics( const Vector &eye, Vector &tint, float &visibility )
{
    if ( !DynamicWaterContents( eye, gpGlobals->curtime ) )
        return false;

    float surface;
    Vector velocity, normal;
    if ( !DynamicWaterSample( eye, gpGlobals->curtime, surface, velocity, normal ) )
        return false;

    const float depth = MAX( 0.0f, surface - eye.z );
    const float attenuation = expf( -depth / 520.0f );
    const float disturbance = clamp( DynamicWaterDisturbance( eye, gpGlobals->curtime ), 0.0f, 1.0f );

    // A depth-dependent approximation to absorption and in-scattering.
    // Keep the near-surface medium luminous, without forcing daylight at night.
    const Vector shallow( 0.12f, 0.68f, 0.84f );
    const Vector deep( 0.018f, 0.14f, 0.29f );
    const Vector sediment( 0.23f, 0.35f, 0.33f );
    tint = deep + (shallow - deep) * attenuation;
    tint += (sediment - tint) * (disturbance * 0.45f);

    float day = 1.0f;
    Vector forward;
    AngleVectors( CurrentViewAngles(), &forward );
    // The mirrored camera sees the opposite vertical direction.
    if ( CurrentViewID() == VIEW_REFLECTION )
        forward.z = -forward.z;
    C_EnvProceduralSky *sky = C_EnvProceduralSky::GetActive();
    if ( sky && sky->IsEnabled() )
        day = clamp( sky->GetSunAlpha(), 0.0f, 1.0f );

    const float upwards = clamp( forward.z * 0.5f + 0.5f, 0.0f, 1.0f );
    tint *= 0.24f + 0.76f * day;
    tint += Vector( 0.025f, 0.13f, 0.15f ) * (upwards * attenuation * day * (1.0f - disturbance * 0.6f));
    for ( int c = 0; c < 3; ++c )
        tint[c] = clamp( tint[c], 0.0f, 1.0f );

    visibility = (300.0f + 1100.0f * attenuation) * (1.0f - 0.60f * disturbance);
    return true;
}

static bool ApplyDynamicUnderwaterFog( IMatRenderContext *context, const Vector &eye, bool clearTarget )
{
    Vector tint;
    float visibility;
    if ( !GetDynamicUnderwaterOptics( eye, tint, visibility ) )
        return false;
    context->FogMode( MATERIAL_FOG_LINEAR );
    context->FogColor3fv( tint.Base() );
    context->FogStart( 12.0f );
    context->FogEnd( visibility );
    context->FogMaxDensity( 1.0f );
    context->SetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR, 1.0f );
    context->SetVectorRenderingParameter( VECTOR_RENDERPARM_TERROR_SKYBOX_FOG_COLOR, tint );
    if ( clearTarget )
    {
        const float scale = g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER ?
            LinearToGammaFullRange( context->GetToneMappingScaleLinear().x ) : 1.0f;
        context->ClearColor4ub( (unsigned char)clamp(255.0f * tint.x * scale,0.f,255.f),
            (unsigned char)clamp(255.0f * tint.y * scale,0.f,255.f),
            (unsigned char)clamp(255.0f * tint.z * scale,0.f,255.f), 255 );
    }
    return true;
}
class CDynamicWaterTargetView : public CBaseWorldView
{
public:
    CDynamicWaterTargetView(CViewRender *mainView) : CBaseWorldView(mainView), m_height(0), m_reflect(false), m_underwater(false) {}
    void Setup(const CViewSetup &setup,float height,bool reflect,bool underwater,bool entities)
    {
        CRendering3dView::Setup(setup);
        m_height=height; m_reflect=reflect; m_underwater=underwater;
        m_ClearFlags=VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH;
        m_DrawFlags = DF_CLIP_Z | DF_NO_WATER_PLANE_FUDGE;
        // Reflection stays on the eye side; refraction looks across the surface.
        const bool renderAbove = reflect != underwater;
        m_DrawFlags |= renderAbove ? DF_RENDER_ABOVEWATER : ( DF_RENDER_ABOVEWATER | DF_RENDER_UNDERWATER );
        m_DrawFlags |= reflect ? DF_RENDER_REFLECTION : DF_RENDER_REFRACTION;
        if ( renderAbove )
            m_DrawFlags |= DF_CLIP_BELOW | DF_DRAWSKYBOX;
        if(entities) m_DrawFlags |= DF_DRAW_ENTITITES;
    }
    void Draw()
    {
        const Vector savedOrigin=CurrentViewOrigin();
        const QAngle savedAngles=CurrentViewAngles();
        const view_id_t savedID=CurrentViewID();
        const view_id_t id=m_reflect ? VIEW_REFLECTION : VIEW_REFRACTION;
        Vector actualOrigin=origin; QAngle actualAngles=angles;
        if(m_reflect){actualOrigin.z=2.f*m_height-origin.z;actualAngles.x=-actualAngles.x;actualAngles.z=-actualAngles.z;}
        g_CascadeLightManager.BeginReflectionView();
        SetupCurrentView(actualOrigin,actualAngles,id);
        { CMatRenderContextPtr ctx(materials); ctx->ClearColor4ub(18,48,65,255); }
        DrawSetup(m_height,m_DrawFlags,0.f);
        EnableWorldFog();
        if ( !m_reflect && m_underwater )
        {
            // The ray exits into air. Fill uncovered pixels with daylight
            // rather than black where the clipped sky geometry is absent.
            float day = 1.0f;
            C_EnvProceduralSky *sky = C_EnvProceduralSky::GetActive();
            if ( sky && sky->IsEnabled() )
                day = clamp( sky->GetSunAlpha(), 0.0f, 1.0f );
            CMatRenderContextPtr ctx( materials );
            ctx->ClearColor4ub( (unsigned char)(8 + 105 * day),
                (unsigned char)(16 + 157 * day), (unsigned char)(32 + 185 * day), 255 );
        }
        if ( m_reflect && m_underwater )
        {
            // The reflected camera is above the surface, but the optical path
            // is inside the water. Never reuse the previous above-water image.
            CMatRenderContextPtr ctx( materials );
            ApplyDynamicUnderwaterFog( ctx, savedOrigin, true );
        }
        DrawExecute(m_height,id,0.f,0.f);
        SetupCurrentView(savedOrigin,savedAngles,savedID);
        g_CascadeLightManager.EndReflectionView();
        { CMatRenderContextPtr ctx(materials); ctx->ClearColor4ub(0,0,0,255); }
    }
private:
    float m_height; bool m_reflect; bool m_underwater;
};
#endif


//-----------------------------------------------------------------------------
// Standard 3d skybox view
//-----------------------------------------------------------------------------
class CSkyboxView : public CBaseWorldView
{
	DECLARE_CLASS( CSkyboxView, CBaseWorldView );
public:
	CSkyboxView(CViewRender *pMainView) : 
		CBaseWorldView( pMainView ),
		m_pSky3dParams( NULL )
	  {
	  }

	bool			Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible );
	void			Draw();

protected:

#ifdef PORTAL
	virtual bool ShouldDrawPortals() { return false; }
#endif

	virtual SkyboxVisibility_t	ComputeSkyboxVisibility();

	bool			GetSkyboxFogEnable();

	void			Enable3dSkyboxFog( void );
	void			DrawInternal( view_id_t iSkyBoxViewID = VIEW_3DSKY, bool bInvokePreAndPostRender = true, ITexture *pRenderTarget = NULL );

	sky3dparams_t *	PreRender3dSkyboxWorld( SkyboxVisibility_t nSkyboxVisible );

	sky3dparams_t *m_pSky3dParams;
};

void TransformFromWorldToSkyboxSpace( const sky3dparams_t &skyboxParams, const Vector &worldPos, Vector &skyboxPos )
{
	if ( skyboxParams.scale > 0 )
	{
		float scale = 1.0f / skyboxParams.scale;
		VectorScale( worldPos, scale, skyboxPos );
	}
	VectorAdd( skyboxPos, skyboxParams.origin, skyboxPos );
}

float TransformZFromWorldToSkyboxSpace( const sky3dparams_t &skyboxParams, float worldZ )
{
	float skyboxZ;
	if ( skyboxParams.scale > 0 )
	{
		float scale = 1.0f / skyboxParams.scale;
		skyboxZ = worldZ * scale;
	}
	skyboxZ += skyboxParams.origin.GetZ();
	return skyboxZ;
}

unsigned char *SetAreaTo3dsky( const sky3dparams_t &skyboxParams )
{
	unsigned char **areabits = render->GetAreaBits();
	unsigned char *savebits;
	unsigned char tmpbits[ 32 ];
	savebits = *areabits;
	memset( tmpbits, 0, sizeof(tmpbits) );

	// set the sky area bit
	tmpbits[skyboxParams.area >> 3] |= 1 << ( skyboxParams.area & 7 );

	*areabits = tmpbits;

	return savebits;
}

ConVar mat_skybox_water_reflection( "mat_skybox_water_reflection", "1" , FCVAR_RELEASE);
ConVar mat_skybox_reflection_clip( "mat_skybox_reflection_clip", "0" );

class CAboveWaterSkyboxView : public CSkyboxView
{
	DECLARE_CLASS( CAboveWaterSkyboxView, CSkyboxView );
public:
	CAboveWaterSkyboxView( CViewRender *pMainView ) : BaseClass( pMainView ), m_SkyboxReflectionView( pMainView )
	{
	}

	bool Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, const VisibleFogVolumeInfo_t &fogInfo )
	{
		bool retVal = BaseClass::Setup( view, pClearFlags, pSkyboxVisible );
		// Override draw flags set by BaseClass::Setup
		// We don't care to render anything underwater here.
		m_DrawFlags &= ~( DF_RENDER_UNDERWATER | DF_DRAW_ENTITITES );
		m_fogInfo = fogInfo;
		return retVal;
	}

	void Draw()
	{
		if ( mat_skybox_water_reflection.GetBool() )
		{
#if PIX_ENABLE
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "SKYBOX WATER REFLECTION" );
#endif
			// render reflection of the skybox into the reflection render target.
			int nClearFlags = VIEW_CLEAR_DEPTH;
//			int nClearFlags = VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR;
			SkyboxVisibility_t skyboxVisibility;
			if ( m_SkyboxReflectionView.Setup( *this, &nClearFlags, &skyboxVisibility ) )
			{
				m_pMainView->AddViewToScene( &m_SkyboxReflectionView );
			}
		}
		BaseClass::Draw();
	}

	class CSkyboxReflectionView : public CSkyboxView
	{
		DECLARE_CLASS( CSkyboxReflectionView, CSkyboxView );
	public:
		CSkyboxReflectionView( CViewRender *pMainView ) : CSkyboxView( pMainView ) {}

		bool Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible )
		{
			BaseClass::Setup( view, pClearFlags, pSkyboxVisible );

			*pSkyboxVisible = ComputeSkyboxVisibility();
			m_pSky3dParams = PreRender3dSkyboxWorld( *pSkyboxVisible );

			if ( !m_pSky3dParams )
			{
				return false;
			}

			// At this point, we've cleared everything we need to clear
			// The next path will need to clear depth, though.
			m_ClearFlags = *pClearFlags;
			*pClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL | VIEW_CLEAR_FULL_TARGET );
			*pClearFlags |= VIEW_CLEAR_DEPTH; // Need to clear depth after rednering the skybox

			// NOTE: Clearing the color is unnecessary since we're drawing the skybox
			// and dest-alpha is never used in the reflection
			m_DrawFlags = DF_RENDER_REFLECTION | DF_NO_WATER_PLANE_FUDGE | DF_RENDER_ABOVEWATER;
			if ( mat_skybox_reflection_clip.GetBool() )
			{
				m_DrawFlags |= DF_CLIP_Z | DF_CLIP_BELOW;
			}
			// Don't do z prepass. . . it's a perf loss.
			m_DrawFlags |= DF_NO_Z_PREPASS;

			// NOTE: This will cause us to draw the 2d skybox in the reflection 
			if( r_skybox.GetBool() )
			{
				m_DrawFlags |= DF_DRAWSKYBOX;
			}

			bool bReflectEntities = true;
			if( bReflectEntities )
			{
				m_DrawFlags |= DF_DRAW_ENTITITES;
			}
			return true;
		}
		void Draw()
		{
			TransformFromWorldToSkyboxSpace( *m_pSky3dParams, origin, origin );

			Enable3dSkyboxFog();
			
			unsigned char *savebits = SetAreaTo3dsky( *m_pSky3dParams );

			// BUGBUG: Fix this!!!  We shouldn't need to call setup vis for the sky if we're connecting
			// the areas.  We'd have to mark all the clusters in the skybox area in the PVS of any 
			// cluster with sky.  Then we could just connect the areas to do our vis.
			//m_bOverrideVisOrigin could hose us here, so call direct
			render->ViewSetupVis( false, 1, &m_pSky3dParams->origin.Get() );

			// Store off view origin and angles and set the new view
			int nSaveViewID = CurrentViewID();
			SetupCurrentView( origin, angles, VIEW_REFLECTION );

			// Disable occlusion visualization in reflection
			bool bVisOcclusion = r_visocclusion.GetBool();
			r_visocclusion.SetValue( 0 );

			float waterZ = TransformZFromWorldToSkyboxSpace( *m_pSky3dParams, GetOuter()->m_fogInfo.m_flWaterHeight );

			DrawSetup( waterZ, m_DrawFlags, 0.0f, -1 ); //GetOuter()->m_fogInfo.m_nVisibleFogVolumeLeaf );

			DrawExecute( waterZ, VIEW_REFLECTION, 0.0f, 0.0f );

			r_visocclusion.SetValue( bVisOcclusion );

			// finish off the view and restore the previous view.
			SetupCurrentView( origin, angles, ( view_id_t )nSaveViewID );

			// This is here for multithreading
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->Flush();

			// restore old area bits
			unsigned char **areabits = render->GetAreaBits();
			*areabits = savebits;
		}

	private:
		CAboveWaterSkyboxView *GetOuter() { return GET_OUTER( CAboveWaterSkyboxView, m_SkyboxReflectionView ); }
	};

	friend class CSkyboxReflectionView;

	CSkyboxReflectionView m_SkyboxReflectionView;
	VisibleFogVolumeInfo_t m_fogInfo;
};

//-----------------------------------------------------------------------------
// 3d skybox view when drawing portals
//-----------------------------------------------------------------------------
#ifdef PORTAL
class CPortalSkyboxView : public CSkyboxView
{
	DECLARE_CLASS( CPortalSkyboxView, CSkyboxView );
public:
	CPortalSkyboxView(CViewRender *pMainView) : 
	  CSkyboxView( pMainView ),
		  m_pRenderTarget( NULL )
	  {}

	  bool			Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget = NULL );

	  //Skybox drawing through portals with workarounds to fix area bits, position/scaling, view id's..........
	  void			Draw();

private:
	virtual SkyboxVisibility_t	ComputeSkyboxVisibility();

	ITexture *m_pRenderTarget;
};
#endif


//-----------------------------------------------------------------------------
// Shadow depth texture
//-----------------------------------------------------------------------------
class CShadowDepthView : public CRendering3dView
{
	DECLARE_CLASS( CShadowDepthView, CRendering3dView );
public:
	CShadowDepthView(CViewRender *pMainView) : CRendering3dView( pMainView ) {}

	void Setup( const CViewSetup &shadowViewIn, ITexture *pRenderTarget, ITexture *pDepthTexture, bool bRenderViewModels = false );
	void Draw();

private:
	ITexture *m_pRenderTarget;
	ITexture *m_pDepthTexture;
	bool m_bRenderViewModels;
};

//-----------------------------------------------------------------------------
// Freeze frame. Redraws the frame at which it was enabled.
//-----------------------------------------------------------------------------
class CFreezeFrameView : public CRendering3dView
{
	DECLARE_CLASS( CFreezeFrameView, CRendering3dView );
public:
	CFreezeFrameView(CViewRender *pMainView) : CRendering3dView( pMainView ) {}

	void Setup( const CViewSetup &view );
	void Draw();

private:
	CMaterialReference m_pFreezeFrame;
	CMaterialReference m_TranslucentSingleColor;

	int					m_nSubRect[ 4 ];
	int					m_nScreenSize[ 2 ];
};


//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
class CSimpleWorldView : public CBaseWorldView
{
	DECLARE_CLASS( CSimpleWorldView, CBaseWorldView );
public:
	CSimpleWorldView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

	void			Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& info, ViewCustomVisibility_t *pCustomVisibility = NULL );
	void			Draw();

private: 
	VisibleFogVolumeInfo_t m_fogInfo;

};


//-----------------------------------------------------------------------------
// Base class for scenes with water
//-----------------------------------------------------------------------------
class CBaseWaterView : public CBaseWorldView
{
	DECLARE_CLASS( CBaseWaterView, CBaseWorldView );
public:
	CBaseWaterView(CViewRender *pMainView) : 
		CBaseWorldView( pMainView ),
		m_SoftwareIntersectionView( pMainView )
	{}

	//	void Setup( const CViewSetup &, const WaterRenderInfo_t& info );

protected:
	void			CalcWaterEyeAdjustments( const VisibleFogVolumeInfo_t &fogInfo, float &newWaterHeight, float &waterZAdjust, bool bSoftwareUserClipPlane );

	class CSoftwareIntersectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CSoftwareIntersectionView, CBaseWorldView );
	public:
		CSoftwareIntersectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup( bool bAboveWater );
		void Draw();

	private: 
		CBaseWaterView *GetOuter() { return GET_OUTER( CBaseWaterView, m_SoftwareIntersectionView ); }
	};

	friend class CSoftwareIntersectionView;

	CSoftwareIntersectionView m_SoftwareIntersectionView;

	WaterRenderInfo_t m_waterInfo;
	float m_waterHeight;
	float m_waterZAdjust;
	bool m_bSoftwareUserClipPlane;
	VisibleFogVolumeInfo_t m_fogInfo;
};


//-----------------------------------------------------------------------------
// Scenes above water
//-----------------------------------------------------------------------------
class CAboveWaterView : public CBaseWaterView
{
	DECLARE_CLASS( CAboveWaterView, CBaseWaterView );
public:
	CAboveWaterView(CViewRender *pMainView) : 
		CBaseWaterView( pMainView ),
		m_ReflectionView( pMainView ),
		m_IntersectionView( pMainView ),
		m_WaterSurfaceView( pMainView ),
		m_TranslucentEntitiesAboveWaterView( pMainView )
	{}

	void Setup(  const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& waterInfo );
	void			Draw();

	class CReflectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CReflectionView, CBaseWorldView );
	public:
		CReflectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup( bool bReflectEntities, bool bReflect2DSkybox, bool bReflectOnlyMarkedEntities );
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_ReflectionView ); }
	};

	class CIntersectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CIntersectionView, CBaseWorldView );
	public:
		CIntersectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_IntersectionView ); }
	};

	class CWaterSurfaceView : public CBaseWorldView
	{
		DECLARE_CLASS( CWaterSurfaceView, CBaseWorldView );
	public:
		CWaterSurfaceView( CViewRender *pMainView ) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_WaterSurfaceView ); }
	};

	class CTranslucentEntitiesAboveWaterView : public CBaseWorldView
	{
		DECLARE_CLASS( CWaterSurfaceView, CBaseWorldView );
	public:
		CTranslucentEntitiesAboveWaterView( CViewRender *pMainView ) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

		void DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd );


	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_TranslucentEntitiesAboveWaterView ); }
	};

	friend class CReflectionView;
	friend class CIntersectionView;
	friend class CWaterSurfaceView;
	friend class CTranslucentEntitiesAboveWaterView;

	bool m_bViewIntersectsWater;

	CReflectionView m_ReflectionView;
	CIntersectionView m_IntersectionView;
	CWaterSurfaceView m_WaterSurfaceView;
	CTranslucentEntitiesAboveWaterView m_TranslucentEntitiesAboveWaterView;
};


//-----------------------------------------------------------------------------
// Scenes below water
//-----------------------------------------------------------------------------
class CUnderWaterView : public CBaseWaterView
{
	DECLARE_CLASS( CUnderWaterView, CBaseWaterView );
public:
	CUnderWaterView(CViewRender *pMainView) : 
		CBaseWaterView( pMainView ),
		m_RefractionView( pMainView )
	{}

	void			Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& info );
	void			Draw();

	class CRefractionView : public CBaseWorldView
	{
		DECLARE_CLASS( CRefractionView, CBaseWorldView );
	public:
		CRefractionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CUnderWaterView *GetOuter() { return GET_OUTER( CUnderWaterView, m_RefractionView ); }
	};

	friend class CRefractionView;

	bool m_bDrawSkybox; // @MULTICORE (toml 8/17/2006): remove after setup hoisted

	CRefractionView m_RefractionView;
};


//-----------------------------------------------------------------------------
// Scenes containing reflective glass
//-----------------------------------------------------------------------------
class CReflectiveGlassView : public CSimpleWorldView
{
	DECLARE_CLASS( CReflectiveGlassView, CSimpleWorldView );
public:
	CReflectiveGlassView( CViewRender *pMainView ) : BaseClass( pMainView )
	{
	}

	virtual bool AdjustView( float flWaterHeight );
	virtual void PushView( float waterHeight );
	virtual void PopView( );
	void Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane );
	void Draw();

	cplane_t m_ReflectionPlane;
};

class CRefractiveGlassView : public CSimpleWorldView
{
	DECLARE_CLASS( CRefractiveGlassView, CSimpleWorldView );
public:
	CRefractiveGlassView( CViewRender *pMainView ) : BaseClass( pMainView )
	{
	}

	virtual bool AdjustView( float flWaterHeight );
	virtual void PushView( float waterHeight );
	virtual void PopView( );
	void Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane );
	void Draw();

	cplane_t m_ReflectionPlane;
};




//-----------------------------------------------------------------------------
// view of a single entity by itself
//-----------------------------------------------------------------------------
#ifdef PORTAL2
class CAperturePhotoView : public CSimpleWorldView
{
	DECLARE_CLASS( CAperturePhotoView, CSimpleWorldView );
public:
	CAperturePhotoView(CViewRender *pMainView) : 
	  CSimpleWorldView( pMainView ),
		  m_pRenderTarget( NULL )
	  {}

	  bool			Setup( C_BaseEntity *pTargetEntity, const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget = NULL );

	  //Skybox drawing through portals with workarounds to fix area bits, position/scaling, view id's..........
	  void			Draw();

#ifdef PORTAL
	  virtual bool	ShouldDrawPortals() { return false; }
#endif

private:
	ITexture *m_pRenderTarget;
	C_BaseEntity *m_pTargetEntity;
};
#endif


//-----------------------------------------------------------------------------
// Computes draw flags for the engine to build its world surface lists
//-----------------------------------------------------------------------------
static inline unsigned long BuildEngineDrawWorldListFlags( unsigned nDrawFlags )
{
	unsigned long nEngineFlags = 0;

	if ( ( nDrawFlags & DF_SKIP_WORLD ) == 0 )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_WORLD_GEOMETRY;
	}

	if ( ( nDrawFlags & DF_SKIP_WORLD_DECALS_AND_OVERLAYS ) == 0 )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_DECALS_AND_OVERLAYS;
	}

	if ( nDrawFlags & DF_DRAWSKYBOX )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_SKYBOX;
	}

	if ( nDrawFlags & DF_RENDER_ABOVEWATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_STRICTLYABOVEWATER;
		nEngineFlags |= DRAWWORLDLISTS_DRAW_INTERSECTSWATER;
	}

	if ( nDrawFlags & DF_RENDER_UNDERWATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_STRICTLYUNDERWATER;
		nEngineFlags |= DRAWWORLDLISTS_DRAW_INTERSECTSWATER;
	}

	if ( nDrawFlags & DF_RENDER_WATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_WATERSURFACE;
	}

	if( nDrawFlags & DF_CLIP_SKYBOX )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_CLIPSKYBOX;
	}

	if( nDrawFlags & DF_SHADOW_DEPTH_MAP )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_SHADOWDEPTH;
		nEngineFlags &= ~DRAWWORLDLISTS_DRAW_DECALS_AND_OVERLAYS;
	}

	if( nDrawFlags & DF_RENDER_REFRACTION )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_REFRACTION;
	}

	if( nDrawFlags & DF_RENDER_REFLECTION )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_REFLECTION;
	}

	return nEngineFlags;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static void SetClearColorToFogColor()
{
	unsigned char ucFogColor[3];
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->GetFogColor( ucFogColor );
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER )
	{
		// @MULTICORE (toml 8/16/2006): Find a way to not do this twice in eye above water case
		float scale = LinearToGammaFullRange( pRenderContext->GetToneMappingScaleLinear().x );
		ucFogColor[0] *= scale;
		ucFogColor[1] *= scale;
		ucFogColor[2] *= scale;
	}
	pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
}

//-----------------------------------------------------------------------------
// Precache of necessary materials
//-----------------------------------------------------------------------------

#ifdef HL2_CLIENT_DLL
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheViewRender )
	PRECACHE( MATERIAL, "scripted/intro_screenspaceeffect" )
PRECACHE_REGISTER_END()
#endif

PRECACHE_REGISTER_BEGIN( GLOBAL, PrecachePostProcessingEffects )
	PRECACHE( MATERIAL, "dev/blurfiltery_and_add_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfilterx" )
	PRECACHE( MATERIAL, "dev/blurfilterx_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfiltery" )
	PRECACHE( MATERIAL, "dev/blurfiltery_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfiltery_nohdr_clear" )
	PRECACHE( MATERIAL, "dev/bloomadd" )
	PRECACHE( MATERIAL, "dev/downsample" )
	PRECACHE( MATERIAL, "dev/downsample_non_hdr" )
	PRECACHE( MATERIAL, "dev/no_pixel_write" )
	PRECACHE( MATERIAL, "dev/lumcompare" )
	PRECACHE( MATERIAL, "dev/floattoscreen_combine" )
	PRECACHE( MATERIAL, "dev/copyfullframefb_vanilla" )
	PRECACHE( MATERIAL, "dev/copyfullframefb" )
	PRECACHE( MATERIAL, "dev/engine_post" )
	PRECACHE( MATERIAL, "dev/engine_post_splitscreen" )
	PRECACHE( MATERIAL, "dev/motion_blur" )
	PRECACHE( MATERIAL, "dev/halo_add_to_screen" )
	PRECACHE( MATERIAL, "dev/depth_of_field" )
	PRECACHE( MATERIAL, "dev/blurgaussian_3x3" )
	PRECACHE( MATERIAL, "dev/fade_blur" )
	#ifdef LEFT4DEAD
		PRECACHE( MATERIAL, "dev/glow_color" )
		PRECACHE( MATERIAL, "dev/glow_downsample" )
		PRECACHE( MATERIAL, "dev/glow_blur_x" )
		PRECACHE( MATERIAL, "dev/glow_blur_y" )
	#endif
PRECACHE_REGISTER_END( )

//-----------------------------------------------------------------------------
// Accessors to return the current view being rendered
//-----------------------------------------------------------------------------
const Vector &CurrentViewOrigin()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentRenderOrigin;
}

// Used for debugging only!
const Vector &UnreliableCachedViewOrigin()
{
	return g_vecCurrentRenderOrigin;
}

const QAngle &CurrentViewAngles()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentRenderAngles;
}

const Vector &CurrentViewForward()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVForward;
}

// Used for debugging only!
const Vector &UnreliableCachedViewForward()
{
	return g_vecCurrentVForward;
}


const Vector &CurrentViewRight()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVRight;
}

const Vector &CurrentViewUp()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVUp;
}

// Used for debugging only!
const Vector &UnreliableCachedViewUp()
{
	return g_vecCurrentVUp;
}

const VMatrix &CurrentWorldToViewMatrix()
{
	Assert( s_bCanAccessCurrentView );
	return g_matCurrentCamInverse;
}


//-----------------------------------------------------------------------------
// Methods to set the current view/guard access to view parameters
//-----------------------------------------------------------------------------
void AllowCurrentViewAccess( bool allow )
{
	s_bCanAccessCurrentView = allow;
}

bool IsCurrentViewAccessAllowed()
{
	return s_bCanAccessCurrentView;
}

static ConVar mat_lpreview_mode( "mat_lpreview_mode", "-1", FCVAR_CHEAT );
void SetupCurrentView( const Vector &vecOrigin, const QAngle &angles, view_id_t viewID, bool bDrawWorldNormal, bool bCullFrontFaces )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// Store off view origin and angles
	g_vecCurrentRenderOrigin = vecOrigin;
	g_vecCurrentRenderAngles = angles;

	// Compute the world->main camera transform
	ComputeCameraVariables( vecOrigin, angles, 
		&g_vecCurrentVForward, &g_vecCurrentVRight, &g_vecCurrentVUp, &g_matCurrentCamInverse );

	g_CurrentViewID = viewID;
	AllowCurrentViewAccess( true );

	// Cache off fade distances
	float flScreenFadeMinSize, flScreenFadeMaxSize;
	view->GetScreenFadeDistances( &flScreenFadeMinSize, &flScreenFadeMaxSize );
	modelinfo->SetViewScreenFadeRange( flScreenFadeMinSize, flScreenFadeMaxSize );

	CMatRenderContextPtr pRenderContext( materials );

	if ( bDrawWorldNormal )
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, ENABLE_FIXED_LIGHTING_OUTPUTNORMAL_AND_DEPTH );

	if ( mat_lpreview_mode.GetInt() != -1 )
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, mat_lpreview_mode.GetInt() );

	if ( bCullFrontFaces )
	{
		pRenderContext->FlipCulling( true );
	}
}

view_id_t CurrentViewID()
{
	Assert( g_CurrentViewID != VIEW_ILLEGAL );
	return ( view_id_t )g_CurrentViewID;
}

//-----------------------------------------------------------------------------
// Purpose: Portal views are considered 'Main' views. This function tests a view id 
//			against all view ids used by portal renderables, as well as the main view.
//-----------------------------------------------------------------------------
bool IsMainView ( view_id_t id )
{
#if defined(PORTAL)
	return ( (id == VIEW_MAIN) || g_pPortalRender->IsPortalViewID( id ) );
#else
	return (id == VIEW_MAIN);
#endif
}

void FinishCurrentView()
{
	AllowCurrentViewAccess( false );
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
void CSimpleRenderExecutor::AddView( CRendering3dView *pView )
{
	int nBuildViewID = g_WorldListBuildTracker.PushBuildView();
	CBase3dView *pPrevRenderer = m_pMainView->SetActiveRenderer( pView );
	pView->Draw();
	pView->EnsureWorldListReady();
	m_pMainView->SetActiveRenderer( pPrevRenderer );
	g_WorldListBuildTracker.PopBuildView( nBuildViewID );
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CViewRender::CViewRender()
	: m_SimpleExecutor( this )
{
	m_flCheapWaterStartDistance = 0.0f;
	m_flCheapWaterEndDistance = 0.1f;
	m_BaseDrawFlags = 0;
	m_pActiveRenderer = NULL;
	m_pCurrentlyDrawingEntity = NULL;
	m_bAllowViewAccess = false;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
inline bool CViewRender::ShouldDrawEntities( void )
{
	return ( !m_pDrawEntities || (m_pDrawEntities->GetInt() != 0) );
}


//-----------------------------------------------------------------------------
// Purpose: Check all conditions which would prevent drawing the view model
// Input  : drawViewmodel - 
//			*viewmodel - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::ShouldDrawViewModel( bool bDrawViewmodel )
{
	if ( !bDrawViewmodel )
		return false;

	if ( !r_drawviewmodel.GetBool() )
		return false;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	if ( !C_BasePlayer::GetLocalPlayer() )
		return false;

	if ( C_BasePlayer::GetLocalPlayer()->ShouldDrawLocalPlayer() )
		return false;

	if ( !ShouldDrawEntities() )
		return false;

	if ( render->GetViewEntity() > gpGlobals->maxClients )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CViewRender::UpdateRefractIfNeededByList( CViewModelRenderablesList::RenderGroups_t &list )
{
	int nCount = list.Count();
	for( int i=0; i < nCount; ++i )
	{
		IClientRenderable *pRenderable = list[i].m_pRenderable;
		Assert( pRenderable );
		if ( pRenderable->GetRenderFlags() & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CViewRender::DrawRenderablesInList( CViewModelRenderablesList::RenderGroups_t &renderGroups, int flags )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#if defined( DBGFLAG_ASSERT )
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
#endif
	Assert( m_pCurrentlyDrawingEntity == NULL );
	int nCount = renderGroups.Count();
	for( int i=0; i < nCount; ++i )
	{
		IClientRenderable *pRenderable = renderGroups[i].m_pRenderable;
		Assert( pRenderable );

		// Non-view models wanting to render in view model list...
		if ( pRenderable->ShouldDraw() )
		{
			Assert( !IsSplitScreenSupported() || pRenderable->ShouldDrawForSplitScreenUser( nSlot ) );
			m_pCurrentlyDrawingEntity = pRenderable->GetIClientUnknown()->GetBaseEntity();
			pRenderable->DrawModel( STUDIO_RENDER | flags, renderGroups[i].m_InstanceData );
		}
	}
	m_pCurrentlyDrawingEntity = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Actually draw the view model
// Input  : drawViewModel - 
//-----------------------------------------------------------------------------
void CViewRender::DrawViewModels( const CViewSetup &view, bool drawViewmodel )
{
	VPROF( "CViewRender::DrawViewModel" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

#ifdef PORTAL //in portal, we'd like a copy of the front buffer without the gun in it for use with the depth doubler
	g_pPortalRender->UpdateDepthDoublerTexture( view );
#endif

	bool bShouldDrawPlayerViewModel = ShouldDrawViewModel( drawViewmodel );
	bool bShouldDrawToolViewModels = ToolsEnabled();

	if ( !bShouldDrawPlayerViewModel && !bShouldDrawToolViewModels )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	MDLCACHE_CRITICAL_SECTION();

	#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR DrawViewModels" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
	#endif

	PIXEVENT( pRenderContext, "DrawViewModels()" );

	// Restore the matrices
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();

	CViewSetup viewModelSetup( view );
	viewModelSetup.zNear = view.zNearViewmodel;
	viewModelSetup.zFar = view.zFarViewmodel;
	viewModelSetup.fov = view.fovViewmodel;
	viewModelSetup.m_flAspectRatio = engine->GetScreenAspectRatio( view.width, view.height );

	render->Push3DView( pRenderContext, viewModelSetup, 0, NULL, GetFrustum() );

#ifdef PORTAL //the depth range hack doesn't work well enough for the portal mod (and messing with the depth hack values makes some models draw incorrectly)
				//step up to a full depth clear if we're extremely close to a portal (in a portal environment)
	extern bool LocalPlayerIsCloseToPortal( void ); //defined in C_Portal_Player.cpp, abstracting to a single bool function to remove explicit dependence on c_portal_player.h/cpp, you can define the function as a "return true" in other build configurations at the cost of some perf
	bool bUseDepthHack = !LocalPlayerIsCloseToPortal();
	if( !bUseDepthHack )
		pRenderContext->ClearBuffers( false, true, false );
#else
	const bool bUseDepthHack = true;
#endif

	// FIXME: Add code to read the current depth range
	float depthmin = 0.0f;
	float depthmax = 1.0f;

	// HACK HACK:  Munge the depth range to prevent view model from poking into walls, etc.
	// Force clipped down range
	if( bUseDepthHack )
		pRenderContext->DepthRange( 0.0f, 0.1f );
	
	CViewModelRenderablesList list;
	ClientLeafSystem()->CollateViewModelRenderables( &list );
	CViewModelRenderablesList::RenderGroups_t &opaqueList = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_OPAQUE ];
	CViewModelRenderablesList::RenderGroups_t &translucentList = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_TRANSLUCENT ];

	if ( ToolsEnabled() && ( !bShouldDrawPlayerViewModel || !bShouldDrawToolViewModels ) )
	{
		int nOpaque = opaqueList.Count();
		for ( int i = nOpaque-1; i >= 0; --i )
		{
			IClientRenderable *pRenderable = opaqueList[ i ].m_pRenderable;
			bool bEntity = pRenderable->GetIClientUnknown()->GetBaseEntity() ? true : false;
			if ( ( bEntity && !bShouldDrawPlayerViewModel ) || ( !bEntity && !bShouldDrawToolViewModels ) )
			{
				opaqueList.FastRemove( i );
			}
		}

		int nTranslucent = translucentList.Count();
		for ( int i = nTranslucent-1; i >= 0; --i )
		{
			IClientRenderable *pRenderable = translucentList[ i ].m_pRenderable;
			bool bEntity = pRenderable->GetIClientUnknown()->GetBaseEntity() ? true : false;
			if ( ( bEntity && !bShouldDrawPlayerViewModel ) || ( !bEntity && !bShouldDrawToolViewModels ) )
			{
				translucentList.FastRemove( i );
			}
		}
	}

#ifdef TERROR
	g_CascadeLightManager.BeginViewModelRendering();
#endif
	// Update refract for opaque models & draw
	bool bUpdatedRefractForOpaque = UpdateRefractIfNeededByList( opaqueList );
	DrawRenderablesInList( opaqueList );

	// Update refract for translucent models (if we didn't already update it above) & draw
	if ( !bUpdatedRefractForOpaque ) // Only do this once for better perf
	{
		UpdateRefractIfNeededByList( translucentList );
	}
	DrawRenderablesInList( translucentList, STUDIO_TRANSPARENCY );
#ifdef TERROR
	g_CascadeLightManager.EndViewModelRendering();
#endif

	// Reset the depth range to the original values
	if( bUseDepthHack )
		pRenderContext->DepthRange( depthmin, depthmax );

	render->PopView( pRenderContext, GetFrustum() );

	// Restore the matrices
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();

	#if defined( _X360 )
		pRenderContext->PopVertexShaderGPRAllocation();
	#endif
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::ShouldDrawBrushModels( void )
{
	if ( m_pDrawBrushModels && !m_pDrawBrushModels->GetInt() )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Performs screen space effects, if any
//-----------------------------------------------------------------------------
void CViewRender::PerformScreenSpaceEffects( int x, int y, int w, int h )
{
	VPROF("CViewRender::PerformScreenSpaceEffects()");
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// FIXME: Screen-space effects are busted in the editor
	if ( engine->IsHammerRunning() )
		return;

	g_pScreenSpaceEffects->RenderEffects( x, y, w, h );
}


//-----------------------------------------------------------------------------
// Purpose: Sets the screen space effect material (can't be done during rendering)
//-----------------------------------------------------------------------------
void CViewRender::SetScreenOverlayMaterial( IMaterial *pMaterial )
{
	m_ScreenOverlayMaterial.Init( pMaterial );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
IMaterial *CViewRender::GetScreenOverlayMaterial( )
{
	return m_ScreenOverlayMaterial;
}


//-----------------------------------------------------------------------------
// Purpose: Performs screen space effects, if any
//-----------------------------------------------------------------------------
void CViewRender::PerformScreenOverlay( int x, int y, int w, int h )
{
	VPROF("CViewRender::PerformScreenOverlay()");

	if (m_ScreenOverlayMaterial)
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

		if ( m_ScreenOverlayMaterial->NeedsFullFrameBufferTexture() )
		{
			DrawScreenEffectMaterial( m_ScreenOverlayMaterial, x, y, w, h );
		}
		else if ( m_ScreenOverlayMaterial->NeedsPowerOfTwoFrameBufferTexture() )
		{
			// First copy the FB off to the offscreen texture
			UpdateRefractTexture( x, y, w, h, true );

			// Now draw the entire screen using the material...
			CMatRenderContextPtr pRenderContext( materials );
			ITexture *pTexture = GetPowerOfTwoFrameBufferTexture( );
			int sw = pTexture->GetActualWidth();
			int sh = pTexture->GetActualHeight();
			pRenderContext->DrawScreenSpaceRectangle( m_ScreenOverlayMaterial, x, y, w, h,
												 0, 0, sw-1, sh-1, sw, sh );
		}
		else
		{
			byte color[4] = { 255, 255, 255, 255 };
			render->ViewDrawFade( color, m_ScreenOverlayMaterial );
		}
	}
}

void CViewRender::DrawUnderwaterOverlay( void )
{
	IMaterial *pOverlayMat = m_UnderWaterOverlayMaterial;

	if ( pOverlayMat )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

		CMatRenderContextPtr pRenderContext( materials );

		int x, y, w, h;

		pRenderContext->GetViewport( x, y, w, h );
		if ( pOverlayMat->NeedsFullFrameBufferTexture() )
		{
			DrawScreenEffectMaterial( pOverlayMat, x, y, w, h );
		}
		else if ( pOverlayMat->NeedsPowerOfTwoFrameBufferTexture() )
		{
			// First copy the FB off to the offscreen texture
			UpdateRefractTexture( x, y, w, h, true );

			// Now draw the entire screen using the material...
			CMatRenderContextPtr pRenderContext( materials );
			ITexture *pTexture = GetPowerOfTwoFrameBufferTexture( );
			int sw = pTexture->GetActualWidth();
			int sh = pTexture->GetActualHeight();
			pRenderContext->DrawScreenSpaceRectangle( pOverlayMat, x, y, w, h,
													  0, 0, sw-1, sh-1, sw, sh );
		}
		else
		{
			pRenderContext->DrawScreenSpaceRectangle( pOverlayMat, x, y, w, h,
													  0, 0, 1, 1, 1, 1 );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the min/max fade distances
//-----------------------------------------------------------------------------
static ConVar r_fade360style( "r_fade360style", "1" );
void CViewRender::GetScreenFadeDistances( float *pMin, float *pMax )
{
	if ( pMin )
	{
		*pMin = m_FadeData.m_flPixelMin;
	}

	if ( pMax )
	{
		*pMax = m_FadeData.m_flPixelMax;
	}

	// A complete, brutal hack, necessitated by our next-week ship date. 
	// On the 360, we use fade distances to deal with splitscreen. 
	// The tuning is such that the numbers used are correct for 720p.
	// We are not doing this optimization to save on fillrate; instead we are doing it
	// to save on CPU. Therefore, specifying the fades in terms of pixels is not correct.
	// If we're not running @ 720p, then we will recompute a new number based on screen res ratio.
	if ( IsX360() || r_fade360style.GetInt() )
	{
		int screenWidth, screenHeight;
		g_pMaterialSystem->GetBackBufferDimensions( screenWidth, screenHeight );
		if ( screenHeight != 720 )
		{
			float flRatio = (float)screenHeight / 720.0f;
			if ( pMin )
			{
				*pMin *= flRatio;
			}
			if ( pMax )
			{
				*pMax *= flRatio;
			}
		}
	}

}

void CViewRender::OnScreenFadeMinSize( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		return;

	m_FadeData.m_flPixelMin = atof( args[1] ) * 1000.0f;
}

void CViewRender::OnScreenFadeMaxSize( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		return;

	m_FadeData.m_flPixelMax = atof( args[1] ) * 1000.0f;
}


//-----------------------------------------------------------------------------
// Purpose: Initialize the fade data.
//-----------------------------------------------------------------------------
void CViewRender::InitFadeData( void )
{
	// What system are we running.
	// GetActualCPULevel() returns the cpu_level convar value, even on the 360.
	// L4D knocks down this convar in splitscreen mode to control the fade distances.
	int nSystemLevel = GetActualCPULevel();
	m_FadeData = g_aFadeData[nSystemLevel+1];
}

C_BaseEntity *CViewRender::GetCurrentlyDrawingEntity()
{
	return m_pCurrentlyDrawingEntity;
}

void CViewRender::SetCurrentlyDrawingEntity( C_BaseEntity *pEnt )
{
	m_pCurrentlyDrawingEntity = pEnt;
}

bool CViewRender::UpdateShadowDepthTexture( ITexture *pRenderTarget, ITexture *pDepthTexture, const CViewSetup &shadowViewIn )
{
	VPROF_INCREMENT_COUNTER( "shadow depth textures rendered", 1 );

	CMatRenderContextPtr pRenderContext( materials );

#ifdef PIX_ENABLE
	char szPIXEventName[128];
	sprintf( szPIXEventName, "UpdateShadowDepthTexture (%s)", pDepthTexture->GetName() );
	PIXEVENT( pRenderContext, szPIXEventName );
#endif

	CRefPtr<CShadowDepthView> pShadowDepthView = new CShadowDepthView( this );
	pShadowDepthView->Setup( shadowViewIn, pRenderTarget, pDepthTexture );
	AddViewToScene( pShadowDepthView );

	return true;
}

#ifdef TERROR
// Keep the IViewRender ABI unchanged: only the CSM manager uses this entry point.
bool CViewRender::UpdateCSMShadowDepthTexture( ITexture *pRenderTarget, ITexture *pDepthTexture, const CViewSetup &shadowViewIn, bool bRenderViewModels )
{
	CRefPtr<CShadowDepthView> pShadowDepthView = new CShadowDepthView( this );
	pShadowDepthView->Setup( shadowViewIn, pRenderTarget, pDepthTexture, bRenderViewModels );
	AddViewToScene( pShadowDepthView );
	return true;
}

void CViewRender::DrawViewModelsShadowDepth()
{
	const bool bPlayer = ShouldDrawViewModel( true );
	const bool bTools = ToolsEnabled();
	if ( !bPlayer && !bTools )
		return;
	CViewModelRenderablesList list;
	ClientLeafSystem()->CollateViewModelRenderables( &list );
	CViewModelRenderablesList::RenderGroups_t &opaque = list.m_RenderGroups[CViewModelRenderablesList::VM_GROUP_OPAQUE];
	for ( int i = opaque.Count() - 1; i >= 0; --i )
	{
		IClientRenderable *pRenderable = opaque[i].m_pRenderable;
		const bool bEntity = pRenderable->GetIClientUnknown()->GetBaseEntity() != NULL;
		if ( ( bEntity && !bPlayer ) || ( !bEntity && !bTools ) )
			opaque.FastRemove( i );
	}
	DrawRenderablesInList( opaque, STUDIO_SHADOWDEPTHTEXTURE );
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Renders world and all entities, etc.
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene( bool bDrew3dSkybox, SkyboxVisibility_t nSkyboxVisible, const CViewSetup &view, int nClearFlags, view_id_t viewID, 
							     VisibleFogVolumeInfo_t &fogVolumeInfo, const WaterRenderInfo_t &waterRenderInfo, bool bDrawViewModel, int baseDrawFlags,  
							     ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::ViewDrawScene" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// this allows the refract texture to be updated once per *scene* on 360
	// (e.g. once for a monitor scene and once for the main scene)
	g_viewscene_refractUpdateFrame = gpGlobals->framecount - 1;

#ifdef TERROR
	g_CascadeLightManager.PreRender();
#endif
	g_pClientShadowMgr->PreRender();

	// Shadowed flashlights supported on ps_2_b and up...
	if ( ( viewID == VIEW_MAIN ) && ( !view.m_bDrawWorldNormal ) )
	{
		// On the 360, we call this even when we don't have shadow depth textures enabled, so that
		// the flashlight state gets set up properly
#ifdef TERROR
		// The manager resets state even on maps that only have baked lighting.
		g_CascadeLightManager.ComputeShadowDepthTextures( view );
#endif
		g_pClientShadowMgr->ComputeShadowDepthTextures( view );
	}

	m_BaseDrawFlags = baseDrawFlags;

	SetupCurrentView( view.origin, view.angles, viewID, view.m_bDrawWorldNormal, view.m_bCullFrontFaces );

	// Invoke pre-render methods
	IGameSystem::PreRenderAllSystems();

#ifdef TERROR
	// INTZ-only hardware needs a separate low-resolution opaque depth view.
	// Do it before the main scene, then restore its view and visibility state.
	if ( viewID == VIEW_MAIN && !building_cubemaps.GetBool() )
	{
		PrepareProceduralCloudDepth( *this, view );
		SetupCurrentView( view.origin, view.angles, viewID, view.m_bDrawWorldNormal, view.m_bCullFrontFaces );
	}
#endif

	// Start view
	unsigned int visFlags;
	SetupVis( view, visFlags, pCustomVisibility );

	if ( !bDrew3dSkybox && 
		( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) && ( visFlags & IVRenderView::VIEW_SETUP_VIS_EX_RETURN_FLAGS_USES_RADIAL_VIS ) )
	{
		// This covers the case where we don't see a 3dskybox, yet radial vis is clipping
		// the far plane.  Need to clear to fog color in this case.
		nClearFlags |= VIEW_CLEAR_COLOR;
		SetClearColorToFogColor( );
	}
	bool drawSkybox = r_skybox.GetBool();
	if ( bDrew3dSkybox || ( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) )
	{
		drawSkybox = false;
	}

	ParticleMgr()->IncrementFrameCode();

	DrawWorldAndEntities( drawSkybox, view, nClearFlags, fogVolumeInfo, waterRenderInfo, pCustomVisibility );
#ifdef TERROR
	// Composite clouds against the completed scene depth, before overlays and viewmodels.
	if ( viewID == VIEW_MAIN && !building_cubemaps.GetBool() &&
         !DynamicWaterContents( view.origin, gpGlobals->curtime ) )
		RenderProceduralCloudsForScene( view );
#endif

	// Disable fog for the rest of the stuff
	DisableFog();

	// UNDONE: Don't do this with masked brush models, they should probably be in a separate list
	// render->DrawMaskEntities()

	// Here are the overlays...

	if ( !view.m_bDrawWorldNormal )
	{
		CGlowOverlay::DrawOverlays( view.m_bCacheFullSceneState );
	}

	// issue the pixel visibility tests
	if ( IsMainView( CurrentViewID() ) && !view.m_bDrawWorldNormal )
	{
		PixelVisibility_EndCurrentView();
	}

	// Draw rain..
	DrawPrecipitation();


	// Draw volumetrics for shadowed flashlights
	if ( r_flashlightvolumetrics.GetBool() && r_flashlightvolumetricsdrawnatend.GetBool() && ( viewID != VIEW_SHADOW_DEPTH_TEXTURE ) && !view.m_bDrawWorldNormal )
	{
		g_pClientShadowMgr->DrawVolumetrics();
	}


	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	// Debugging info goes over the top
	CDebugViewRender::Draw3DDebuggingInfo( view );

	// Draw client side effects
	// NOTE: These are not sorted against the rest of the frame
	clienteffects->DrawEffects( gpGlobals->frametime );	

	// Mark the frame as locked down for client fx additions
	SetFXCreationAllowed( false );

	// Invoke post-render methods
	IGameSystem::PostRenderAllSystems();

	FinishCurrentView();

	// Free shadow depth textures for use in future view
	if ( ( viewID == VIEW_MAIN ) && ( !view.m_bDrawWorldNormal ) )
	{
#ifdef TERROR
		g_CascadeLightManager.UnlockAllShadowDepthTextures();
#endif
		g_pClientShadowMgr->UnlockAllShadowDepthTextures();
	}

	// Set int rendering parameters back to defaults
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, 0 );

	if ( view.m_bCullFrontFaces )
	{
		pRenderContext->FlipCulling( false );
	}
}

void CheckAndTransitionColor( float flPercent, float *pColor, float *pLerpToColor )
{
	if ( pLerpToColor[0] != pColor[0] || pLerpToColor[1] != pColor[1] || pLerpToColor[2] != pColor[2] )
	{
		float flDestColor[3];

		flDestColor[0] = pLerpToColor[0];
		flDestColor[1] = pLerpToColor[1];
		flDestColor[2] = pLerpToColor[2];

		pColor[0] = FLerp( pColor[0], flDestColor[0], flPercent );
		pColor[1] = FLerp( pColor[1], flDestColor[1], flPercent );
		pColor[2] = FLerp( pColor[2], flDestColor[2], flPercent );
	}
	else
	{
		pColor[0] = pLerpToColor[0];
		pColor[1] = pLerpToColor[1];
		pColor[2] = pLerpToColor[2];
	}
}

static void GetFogColorTransition( fogparams_t *pFogParams, float *pColorPrimary, float *pColorSecondary )
{
	if ( !pFogParams )
		return;

	if ( pFogParams->lerptime >= gpGlobals->curtime )
	{
		float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

		float flPrimaryColorLerp[3] = { pFogParams->colorPrimaryLerpTo.GetR(), pFogParams->colorPrimaryLerpTo.GetG(), pFogParams->colorPrimaryLerpTo.GetB() };
		float flSecondaryColorLerp[3] = { pFogParams->colorSecondaryLerpTo.GetR(), pFogParams->colorSecondaryLerpTo.GetG(), pFogParams->colorSecondaryLerpTo.GetB() };

		CheckAndTransitionColor( flPercent, pColorPrimary, flPrimaryColorLerp );
		CheckAndTransitionColor( flPercent, pColorSecondary, flSecondaryColorLerp );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the fog color to use in rendering the current frame.
//-----------------------------------------------------------------------------
static void GetFogColor( fogparams_t *pFogParams, float *pColor, bool ignoreOverride, bool ignoreHDRColorScale )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp || !pFogParams )
		return;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscale.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscale.GetFloat();
	}
	else
	{
		HDRColorScale = pFogParams->HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_color.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		float flPrimaryColor[3] = { pFogParams->colorPrimary.GetR(), pFogParams->colorPrimary.GetG(), pFogParams->colorPrimary.GetB() };
		float flSecondaryColor[3] = { pFogParams->colorSecondary.GetR(), pFogParams->colorSecondary.GetG(), pFogParams->colorSecondary.GetB() };

		GetFogColorTransition( pFogParams, flPrimaryColor, flSecondaryColor );

		if( pFogParams->blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );
			
			Vector vNormalized = pFogParams->dirPrimary;
			VectorNormalize( vNormalized );
			pFogParams->dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( pFogParams->dirPrimary ) + 0.5;

			// FIXME: convert to linear colorspace
			pColor[0] = flPrimaryColor[0] * flBlendFactor + flSecondaryColor[0] * ( 1 - flBlendFactor );
			pColor[1] = flPrimaryColor[1] * flBlendFactor + flSecondaryColor[1] * ( 1 - flBlendFactor );
			pColor[2] = flPrimaryColor[2] * flBlendFactor + flSecondaryColor[2] * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = flPrimaryColor[0];
			pColor[1] = flPrimaryColor[1];
			pColor[2] = flPrimaryColor[2];
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );
}


static float GetFogStart( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 0.0f;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_start.GetFloat() == -1.0f )
		{
			return pFogParams->start;
		}
		else
		{
			return fog_start.GetFloat();
		}
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->start != pFogParams->startLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->start, pFogParams->startLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->start != pFogParams->startLerpTo )
					{
						pFogParams->start = pFogParams->startLerpTo;
					}
				}
			}
		}

		return pFogParams->start;
	}
}

static float GetFogEnd( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 0.0f;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_end.GetFloat() == -1.0f )
		{
			return pFogParams->end;
		}
		else
		{
			return fog_end.GetFloat();
		}
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->end != pFogParams->endLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->end, pFogParams->endLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->end != pFogParams->endLerpTo )
					{
						pFogParams->end = pFogParams->endLerpTo;
					}
				}
			}
		}

		return pFogParams->end;
	}
}

static bool GetFogEnable( fogparams_t *pFogParams, bool ignoreOverride )
{
	if ( cl_leveloverview.GetFloat() > 0 )
		return false;

	// Ask the clientmode
	if ( GetClientMode()->ShouldDrawFog() == false )
		return false;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_enable.GetInt() )
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else
	{
		if( pFogParams )
			return pFogParams->enable != false;

		return false;
	}
}


static float GetFogMaxDensity( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 1.0f;

	if ( cl_leveloverview.GetFloat() > 0 )
		return 1.0f;

	// Ask the clientmode
	if ( !GetClientMode()->ShouldDrawFog() )
		return 1.0f;

	if ( fog_override.GetInt() && !ignoreOverride )
	{
		if ( fog_maxdensity.GetFloat() == -1.0f )
			return pFogParams->maxdensity;
		else
			return fog_maxdensity.GetFloat();
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->maxdensity != pFogParams->maxdensityLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->maxdensity, pFogParams->maxdensityLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->maxdensity != pFogParams->maxdensityLerpTo )
					{
						pFogParams->maxdensity = pFogParams->maxdensityLerpTo;
					}
				}
			}
		}

		return pFogParams->maxdensity;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the skybox fog color to use in rendering the current frame.
//-----------------------------------------------------------------------------
static void GetSkyboxFogColor( float *pColor, bool ignoreOverride, bool ignoreHDRColorScale )
{			   
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscaleskybox.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscaleskybox.GetFloat();
	}
	else
	{
		HDRColorScale = local->m_skybox3d.fog.HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_colorskybox.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	
	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		if( local->m_skybox3d.fog.blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );

			Vector vNormalized = local->m_skybox3d.fog.dirPrimary;
			VectorNormalize( vNormalized );
			local->m_skybox3d.fog.dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( local->m_skybox3d.fog.dirPrimary ) + 0.5;
						 
			// FIXME: convert to linear colorspace
			pColor[0] = local->m_skybox3d.fog.colorPrimary.GetR() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetR() * ( 1 - flBlendFactor );
			pColor[1] = local->m_skybox3d.fog.colorPrimary.GetG() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetG() * ( 1 - flBlendFactor );
			pColor[2] = local->m_skybox3d.fog.colorPrimary.GetB() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetB() * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = local->m_skybox3d.fog.colorPrimary.GetR();
			pColor[1] = local->m_skybox3d.fog.colorPrimary.GetG();
			pColor[2] = local->m_skybox3d.fog.colorPrimary.GetB();
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );







	/*C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp || !pFogParams )
		return;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscale.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscale.GetFloat();
	}
	else
	{
		HDRColorScale = pFogParams->HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_color.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		float flPrimaryColor[3] = { pFogParams->colorPrimary.GetR(), pFogParams->colorPrimary.GetG(), pFogParams->colorPrimary.GetB() };
		float flSecondaryColor[3] = { pFogParams->colorSecondary.GetR(), pFogParams->colorSecondary.GetG(), pFogParams->colorSecondary.GetB() };

		GetFogColorTransition( pFogParams, flPrimaryColor, flSecondaryColor );

		if( pFogParams->blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );

			Vector vNormalized = pFogParams->dirPrimary;
			VectorNormalize( vNormalized );
			pFogParams->dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( pFogParams->dirPrimary ) + 0.5;

			// FIXME: convert to linear colorspace
			pColor[0] = flPrimaryColor[0] * flBlendFactor + flSecondaryColor[0] * ( 1 - flBlendFactor );
			pColor[1] = flPrimaryColor[1] * flBlendFactor + flSecondaryColor[1] * ( 1 - flBlendFactor );
			pColor[2] = flPrimaryColor[2] * flBlendFactor + flSecondaryColor[2] * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = flPrimaryColor[0];
			pColor[1] = flPrimaryColor[1];
			pColor[2] = flPrimaryColor[2];
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );*/
}


static float GetSkyboxFogStart( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return 0.0f;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_startskybox.GetFloat() == -1.0f )
		{
			return local->m_skybox3d.fog.start;
		}
		else
		{
			return fog_startskybox.GetFloat();
		}
	}
	else
	{
		return local->m_skybox3d.fog.start;
	}
}

static float GetSkyboxFogEnd( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return 0.0f;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_endskybox.GetFloat() == -1.0f )
		{
			return local->m_skybox3d.fog.end;
		}
		else
		{
			return fog_endskybox.GetFloat();
		}
	}
	else
	{
		return local->m_skybox3d.fog.end;
	}
}


static float GetSkyboxFogMaxDensity( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp )
		return 1.0f;

	CPlayerLocalData *local = &pbp->m_Local;

	if ( cl_leveloverview.GetFloat() > 0 )
		return 1.0f;

	// Ask the clientmode
	if ( !GetClientMode()->ShouldDrawFog() )
		return 1.0f;

	if ( fog_override.GetInt() && !ignoreOverride )
	{
		if ( fog_maxdensityskybox.GetFloat() == -1.0f )
			return local->m_skybox3d.fog.maxdensity;
		else
			return fog_maxdensityskybox.GetFloat();
	}
	else
		return local->m_skybox3d.fog.maxdensity;
}

#ifdef TERROR
static void Set2DSkyboxFogRenderingParameters( IMatRenderContext *pRenderContext, fogparams_t *pFogParams )
{
	float factor = 0.0f;
	if ( pFogParams && GetFogEnable( pFogParams ) )
	{
		factor = pFogParams->skyboxFogFactor.Get();
		const float remaining = pFogParams->lerptime.Get() - gpGlobals->curtime;
		const float duration = pFogParams->duration.Get();
		if ( remaining > 0.0f && duration > 0.0f )
		{
			const float progress = clamp( 1.0f - remaining / duration, 0.0f, 1.0f );
			factor = Lerp( progress, factor, pFogParams->skyboxFogFactorLerpTo.Get() );
		}
		factor = clamp( factor, 0.0f, 1.0f );
	}
	pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR, factor );
	if ( factor > 0.0f )
	{
		float color[3] = { 0.0f, 0.0f, 0.0f };
		GetFogColor( pFogParams, color );
		pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_TERROR_SKYBOX_FOG_COLOR, Vector( color[0], color[1], color[2] ) );
	}
}
#endif

void CViewRender::DisableFog( void )
{
	VPROF("CViewRander::DisableFog()");

	CMatRenderContextPtr pRenderContext( materials );
#ifdef TERROR
	pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR, 0.0f );
#endif
	pRenderContext->FogMode( MATERIAL_FOG_NONE );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CViewRender::SetupVis( const CViewSetup& view, unsigned int &visFlags, ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::SetupVis" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	if ( pCustomVisibility && pCustomVisibility->m_nNumVisOrigins )
	{
		// Pass array or vis origins to merge
		render->ViewSetupVisEx( ShouldForceNoVis(), pCustomVisibility->m_nNumVisOrigins, pCustomVisibility->m_rgVisOrigins, visFlags );
	}
	else
	{
		// Use render origin as vis origin by default
		render->ViewSetupVisEx( ShouldForceNoVis(), 1, &view.origin, visFlags );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Renders voice feedback and other sprites attached to players
// Input  : none
//-----------------------------------------------------------------------------
void CViewRender::RenderPlayerSprites()
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	GetClientVoiceMgr()->DrawHeadLabels();
}

void CViewRender::DrawLetterBoxRectangles( int nSlot, const CUtlVector< vrect_t >& vecLetterBoxRectangles )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( m_WhiteMaterial );
	IMesh* pMesh = pRenderContext->GetDynamicMesh( true );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, vecLetterBoxRectangles.Count() );

	Color clr( 0, 0, 0, 255 );

	float zpos = -99999;

	for ( int i=0; i<vecLetterBoxRectangles.Count(); ++i )
	{
		const vrect_t &r = vecLetterBoxRectangles[ i ];

		meshBuilder.Position3f( r.x, r.y, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y + r.height, zpos  );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x, r.y + r.height, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

	}
	meshBuilder.End();
	pMesh->Draw();

	
}

/*

1, 2, 3 and 4 are the possible letter box rectangles, if any are needed

(x,y)------------------------------------
|		|			2		|			|
|		|(view.x,view.y)----|			|
|		|					|			|
|	1	|					|		4	|
|		|					|			|
|		|___________________|(vright,vbottom)
|		|			3		|			|
|---------------------------------------| (right, bottom)
|										|
|										|
|										|
|										|
-----------------------------------------
*/
void CViewRender::GetLetterBoxRectangles( int nSlot, const CViewSetup &view, CUtlVector< vrect_t >& vecLetterBoxRectangles )
{
	// This uses the full screen size, not the hud or 3d inset size
	int x, y, w, h;
	VGui_GetPanelBounds( nSlot, x, y, w, h );

	int right = x + w;
	int bottom = y + h;

	vrect_t r;

	int vbottom = view.y + view.height;
	int vright = view.x + view.width;

	// HACK:  Adding in one extra pixel of slop at the border with the inset here...

	// Need rect # 1?
	if ( view.x != x )
	{
		r.x = x;
		r.y = y;
		r.width = view.x + 1;
		r.height = h;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 2?
	if ( view.y != y )
	{
		r.x = view.x;
		r.y = y;
		r.width = view.width;
		r.height = view.y + 1;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 3?
	if ( bottom != vbottom )
	{
		r.x = view.x;
		r.y = vbottom - 1;
		r.width = view.width;
		r.height = bottom - vbottom + 1;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 4?
	if ( right != vright )
	{
		r.x = vright - 1;
		r.y = y;
		r.width = right - vright + 1;
		r.height = h;

		vecLetterBoxRectangles.AddToTail( r );
	}
}

//-----------------------------------------------------------------------------
// Sets up, cleans up the main 3D view
//-----------------------------------------------------------------------------
void CViewRender::SetupMain3DView( int nSlot, const CViewSetup &view, const CViewSetup &hudViewSetup, int &nClearFlags, ITexture *pRenderTarget )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );
	CMatRenderContextPtr pRenderContext( materials );

	// FIXME: I really want these fields removed from CViewSetup 
	// and passed in as independent flags
	// Clear the color here if requested.

	int nDepthStencilFlags = nClearFlags & ( VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL );
	nClearFlags &= ~( nDepthStencilFlags ); // Clear these flags
	if ( nClearFlags & VIEW_CLEAR_COLOR )
	{
		nClearFlags |= nDepthStencilFlags; // Add them back in if we're clearing color
	}

	// See if this view needs borders
	CUtlVector< vrect_t > letterbox;
	GetLetterBoxRectangles( nSlot, view, letterbox );
	if ( letterbox.Count() )
	{
		CViewSetup letterBoxViewSetup;
		letterBoxViewSetup.x = 0;
		letterBoxViewSetup.y = 0;
		VGui_GetTrueScreenSize( letterBoxViewSetup.width, letterBoxViewSetup.height );
		render->Push2DView( pRenderContext, letterBoxViewSetup, 0, pRenderTarget, GetFrustum() );
		
		DrawLetterBoxRectangles( nSlot, letterbox );

		render->PopView( pRenderContext, GetFrustum() );
	}

	// If we are using HDR, we render to the HDR backbuffer
	// instead of whatever was previously the render target
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		// Indicates that the render target is already HDR
		if ( view.m_bHDRTarget )
		{
			render->Push3DView( pRenderContext, view, nClearFlags, pRenderTarget, GetFrustum() );
		}
		else
		{
			pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_BACK_BUFFER_INDEX, BACK_BUFFER_INDEX_HDR );
			render->Push3DView( pRenderContext, view, nClearFlags, NULL, GetFrustum() );
		}
	}
	else
	{
		render->Push3DView( pRenderContext, view, nClearFlags, NULL, GetFrustum() );
	}

	// If we didn't clear the depth here, we'll need to clear it later
	nClearFlags ^= nDepthStencilFlags; // Toggle these bits
	if ( nClearFlags & VIEW_CLEAR_COLOR )
	{
		// If we cleared the color here, we don't need to clear it later
		nClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_FULL_TARGET );
	}
}

void CViewRender::CleanupMain3DView( const CViewSetup &view )
{
	CMatRenderContextPtr pRenderContext( materials );
	// Make sure we reset from the HDR rendertarget back to the main backbuffer
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_BACK_BUFFER_INDEX, BACK_BUFFER_INDEX_DEFAULT );
	}

	render->PopView( pRenderContext, GetFrustum() );
}


//-----------------------------------------------------------------------------
// Queues up an overlay rendering
//-----------------------------------------------------------------------------
void CViewRender::QueueOverlayRenderView( const CViewSetup &view, int nClearFlags, int whatToDraw )
{
	// Can't have 2 in a single scene
	Assert( !m_bDrawOverlay );

    m_bDrawOverlay = true;
	m_OverlayViewSetup = view;
	m_OverlayClearFlags = nClearFlags;
	m_OverlayDrawFlags = whatToDraw;
}

//-----------------------------------------------------------------------------
// Purpose: Force the view to freeze on the next frame for the specified time
//-----------------------------------------------------------------------------
void CViewRender::FreezeFrame( float flFreezeTime )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( flFreezeTime == 0 )
	{
		m_FreezeParams[ slot ].m_flFreezeFrameUntil = 0;
		m_FreezeParams[ slot ].m_bTakeFreezeFrame = false;
	}
	else
	{
		if ( m_FreezeParams[ slot ].m_flFreezeFrameUntil > gpGlobals->curtime )
		{
			m_FreezeParams[ slot ].m_flFreezeFrameUntil += flFreezeTime;
		}
		else
		{
			m_FreezeParams[ slot ].m_flFreezeFrameUntil = gpGlobals->curtime + flFreezeTime;
			m_FreezeParams[ slot ].m_bTakeFreezeFrame = true;	
		}
	}
}

const char *COM_GetModDirectory();

void PositionHudPanels( CUtlVector< vgui::VPANEL > &list, const CViewSetup &view )
{
	for ( int i = 0; i < list.Count(); ++i )
	{
		vgui::VPANEL root = list[ i ];
		if ( root != 0 )
		{
			vgui::ipanel()->SetPos( root, view.x, view.y );
			vgui::ipanel()->SetSize( root, view.width, view.height );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: This renders the entire 3D view and the in-game hud/viewmodel
// Input  : &view - 
//			whatToDraw - 
//-----------------------------------------------------------------------------
// This renders the entire 3D view.
void CViewRender::RenderView( const CViewSetup &view, const CViewSetup &hudViewSetup, int nClearFlags, int whatToDraw )
{
	CScopedWorldListBuildRender worldListBuildRenderScope;
	(void)worldListBuildRenderScope;
	m_UnderWaterOverlayMaterial.Shutdown();					// underwater view will set


	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	m_CurrentView = view;
#ifdef TERROR
	extern void PrepareDynamicTerrainForView( const Vector &viewOrigin );
	PrepareDynamicTerrainForView( view.origin );
#endif
	C_BaseAnimating::AutoAllowBoneAccess boneaccess( true, true );
	VPROF( "CViewRender::RenderView" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// Don't want Left4Dead running less than DX 9
	if ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() < 90 )
	{
		// We know they were running at least 9.0 when the game started...we check the 
		// value in ClientDLL_Init()...so they must be messing with their DirectX settings.
		if ( Q_stricmp( COM_GetModDirectory(), "left4dead2" ) == 0 )
		{
			static bool bFirstTime = true;
			if ( bFirstTime )
			{
				bFirstTime = false;
				Msg( "This game has a minimum requirement of Shader Model 2.0 to run properly.\n" );
			}
			return;
		}
	}

	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "weaponList" );

		// HACK: server-side weapons use the viewmodel model, and client-side weapons swap that out for
		// the world model in DrawModel.  This is too late for some bone setup work that happens before
		// DrawModel, so here we just iterate all weapons we know of and fix them up ahead of time.
		MDLCACHE_CRITICAL_SECTION();
		CUtlLinkedList< CBaseCombatWeapon * > &weaponList = C_BaseCombatWeapon::GetWeaponList();
		FOR_EACH_LL( weaponList, it )
		{
			C_BaseCombatWeapon *weapon = weaponList[it];
			if ( !weapon->IsDormant() )
			{
				weapon->EnsureCorrectRenderingModel();
			}
		}
	}

	CMatRenderContextPtr pRenderContext( materials );
	ITexture *saveRenderTarget = pRenderContext->GetRenderTarget();
	pRenderContext.SafeRelease(); // don't want to hold for long periods in case in a locking active share thread mode

	if ( !m_FreezeParams[ slot ].m_bTakeFreezeFrame && m_FreezeParams[ slot ].m_flFreezeFrameUntil > gpGlobals->curtime )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "FreezeFrameView" );

		CRefPtr<CFreezeFrameView> pFreezeFrameView = new CFreezeFrameView( this );
		pFreezeFrameView->Setup( view );
		AddViewToScene( pFreezeFrameView );

		g_bRenderingView = true;
		AllowCurrentViewAccess( true );
	}
	else
	{
		g_flFreezeFlash[ slot ] = 0.0f;

	#ifdef USE_MONITORS
		if ( cl_drawmonitors.GetBool() && 
			( ( whatToDraw & RENDERVIEW_SUPPRESSMONITORRENDERING ) == 0 ) )
		{
			DrawMonitors( view );	
		}
	#endif

	#ifdef PORTAL2
		if( g_AperturePhotoQueue.Count() != 0 )
		{
			for( int i = g_AperturePhotoQueue.Count(); --i >= 0; )
			{
				if( g_AperturePhotoQueue[i].hEnt != NULL )
				{
					ViewDrawPhoto( g_AperturePhotoQueue[i].pTexture, g_AperturePhotoQueue[i].hEnt );
					g_AperturePhotoQueue.FastRemove( i );
				}
				else
				{
					++g_AperturePhotoQueue[i].iFailedTries;
					if( g_AperturePhotoQueue[i].iFailedTries > 10 )
					{
						g_AperturePhotoQueue.FastRemove( i );
					}
				}
			}
		}
	#endif

		g_bRenderingView = true;

		// Must be first 
		render->SceneBegin();

		g_pColorCorrectionMgr->UpdateColorCorrection();

		// Send the current tonemap scalar to the material system
		UpdateMaterialSystemTonemapScalar();

		// clear happens here probably
		SetupMain3DView( slot, view, hudViewSetup, nClearFlags, saveRenderTarget );

		g_pClientShadowMgr->UpdateSplitscreenLocalPlayerShadowSkip();

		bool bDrew3dSkybox = false;
		SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;

		// This data is one frame behind, and the first frame in a map won't draw water.
		VisibleFogVolumeInfo_t &fogVolumeInfo = m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ];

		WaterRenderInfo_t waterRenderInfo;
		DetermineWaterRenderInfo( fogVolumeInfo, waterRenderInfo );

		// Don't bother with the skybox if we're drawing an ND buffer for the SFM
		if ( !view.m_bDrawWorldNormal )
		{
			// if the 3d skybox world is drawn, then don't draw the normal skybox
			if ( true ) // For pix event
			{
				#if PIX_ENABLE
					CMatRenderContextPtr pRenderContext( materials );
					PIXEVENT( pRenderContext, "Skybox Rendering" );
				#endif

				if ( waterRenderInfo.m_bReflectSkyboxOnly )
				{
					CAboveWaterSkyboxView *pSkyView = new CAboveWaterSkyboxView( this );
					if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible, fogVolumeInfo ) ) != false )
					{
						AddViewToScene( pSkyView );
					}
					SafeRelease( pSkyView );
				}
				else
				{
					CSkyboxView *pSkyView = new CSkyboxView( this );
					if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible ) ) != false )
					{
						AddViewToScene( pSkyView );
					}
					SafeRelease( pSkyView );
				}
			}
		}

		// Force it to clear the framebuffer if they're in solid space.
		if ( ( nClearFlags & VIEW_CLEAR_COLOR ) == 0 )
		{
			MDLCACHE_CRITICAL_SECTION();
			if ( enginetrace->GetPointContents( view.origin ) == CONTENTS_SOLID )
			{
				nClearFlags |= VIEW_CLEAR_COLOR;
			}
		}

		PreViewDrawScene( view );

		// Render world and all entities, particles, etc.
		if( !g_pIntroData )
		{
			#if PIX_ENABLE
				CMatRenderContextPtr pRenderContext( materials );
				PIXEVENT( pRenderContext, "ViewDrawScene()" );
			#endif
			if ( !r_3dskyonly.GetBool() )
			{
				ViewDrawScene( bDrew3dSkybox, nSkyboxVisible, view, nClearFlags, VIEW_MAIN, fogVolumeInfo, waterRenderInfo, whatToDraw & RENDERVIEW_DRAWVIEWMODEL );
			}
		}
		else
		{
			#if PIX_ENABLE
				CMatRenderContextPtr pRenderContext( materials );
				PIXEVENT( pRenderContext, "ViewDrawScene_Intro()" );
			#endif
			ViewDrawScene_Intro( view, nClearFlags, *g_pIntroData );
		}

			// Get the visible fog volume here. It'll be one frame delayed, but we need to call it after we're sure the vis is set up for this view.
		#ifdef PORTAL //in portal, we can't use the fog volume for the camera since it's almost never in the same fog volume as what's in front of the portal
			if( g_pPortalRender->GetViewRecursionLevel() == 0 )
			{
				render->GetVisibleFogVolume( view.origin, NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
			}
			else
			{
				render->GetVisibleFogVolume( g_pPortalRender->GetExitPortalFogOrigin(), NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
			}
		#else
			render->GetVisibleFogVolume( view.origin, NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
		#endif

		// We can still use the 'current view' stuff set up in ViewDrawScene
		AllowCurrentViewAccess( true );

		PostViewDrawScene( view );

		engine->DrawPortals();

		DisableFog();

		PhysicsDebugDraw();

		// Finish scene
		render->SceneEnd();

		// Draw lightsources if enabled
		render->DrawLights();

		RenderPlayerSprites();

		// Image-space motion blur and depth of field
		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "PushGPR Image-space motion blur and depth of field" );
			pRenderContext->PushVertexShaderGPRAllocation( 16 ); //Max out pixel shader threads
			pRenderContext.SafeRelease();
		}
		#endif

		if ( !building_cubemaps.GetBool() )
		{
			if ( IsDepthOfFieldEnabled() )
			{
				pRenderContext.GetFrom( materials );
				{
					PIXEVENT( pRenderContext, "DoDepthOfField()" );
					DoDepthOfField( view );
				}
				pRenderContext.SafeRelease();
			}

			if ( ( view.m_nMotionBlurMode != MOTION_BLUR_DISABLE ) && ( mat_motion_blur_enabled.GetInt() ) )
			{
				pRenderContext.GetFrom( materials );
				{
					PIXEVENT( pRenderContext, "DoImageSpaceMotionBlur()" );
					DoImageSpaceMotionBlur( view );
				}
				pRenderContext.SafeRelease();
			}
		}

		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->PopVertexShaderGPRAllocation();
			pRenderContext.SafeRelease();
		}
		#endif

		GetClientMode()->PreRenderViewModels( &view );

		// Now actually draw the viewmodel
		DrawViewModels( view, whatToDraw & RENDERVIEW_DRAWVIEWMODEL );

		DrawUnderwaterOverlay();

		PixelVisibility_EndScene();

		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "PushGPR RenderView sreen overlays" );
			pRenderContext->PushVertexShaderGPRAllocation( 16 ); //Max out pixel shader threads
			pRenderContext.SafeRelease();
		}
		#endif

		// Draw fade over entire screen if needed
		byte color[4];
		bool blend;
		GetViewEffects()->GetFadeParams( &color[0], &color[1], &color[2], &color[3], &blend );

		// Store off color fade params to be applied in fullscreen postprocess pass
		SetViewFadeParams( color[0], color[1], color[2], color[3], blend );

		// Draw an overlay to make it even harder to see inside smoke particle systems.
		DrawSmokeFogOverlay();

		// Overlay screen fade on entire screen
		PerformScreenOverlay( view.x, view.y, view.width, view.height );

		// Prevent sound stutter if going slow
		engine->Sound_ExtraUpdate();	

		if ( g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
		{
			pRenderContext.GetFrom( materials );
			pRenderContext->SetToneMappingScaleLinear(Vector(1,1,1));
			pRenderContext.SafeRelease();
		}

		if ( !building_cubemaps.GetBool() && view.m_bDoBloomAndToneMapping )
		{
			pRenderContext.GetFrom( materials );
			{
				static bool bAlreadyShowedLoadTime = false;
				
				if ( ! bAlreadyShowedLoadTime )
				{
					bAlreadyShowedLoadTime = true;
					if ( CommandLine()->CheckParm( "-timeload" ) )
					{
						Warning( "time to initial render = %f\n", Plat_FloatTime() );
					}
				}

				PIXEVENT( pRenderContext, "DoEnginePostProcessing()" );

				bool bFlashlightIsOn = false;
				C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
				if ( pLocal )
				{
					bFlashlightIsOn = pLocal->IsEffectActive( EF_DIMLIGHT );
				}
				DoEnginePostProcessing( view.x, view.y, view.width, view.height, bFlashlightIsOn );
			}
			pRenderContext.SafeRelease();
		}

		// And here are the screen-space effects

		if ( IsPC() )
		{
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "GrabPreColorCorrectedFrame" );

			// Grab the pre-color corrected frame for editing purposes
			engine->GrabPreColorCorrectedFrame( view.x, view.y, view.width, view.height );
		}

		PerformScreenSpaceEffects( view.x, view.y, view.width, view.height );


		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->PopVertexShaderGPRAllocation();
			pRenderContext.SafeRelease();
		}
		#endif

		// TERROR: Do a 2nd post-processing step after color correction and other screen space effects
		//         and after tone mapping scalar is reset to 1.0, effectively disabling the tonemapping scalar
		GetClientMode()->DoPostScreenSpaceEffects( &view );

		CleanupMain3DView( view );

		if ( m_FreezeParams[ slot ].m_bTakeFreezeFrame )
		{
			pRenderContext = materials->GetRenderContext();
			if ( IsX360() )
			{
				// 360 doesn't create the Fullscreen texture
				#ifdef TERROR
					pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 0 ), 0, NULL, NULL );
				#else
					pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 1 ), 0, NULL, NULL );
				#endif
			}
			else
			{
				pRenderContext->CopyRenderTargetToTextureEx( GetFullscreenTexture(), 0, NULL, NULL );
			}
			pRenderContext.SafeRelease();
			m_FreezeParams[ slot ].m_bTakeFreezeFrame = false;
		}

		pRenderContext = materials->GetRenderContext();
		pRenderContext->SetRenderTarget( saveRenderTarget );
		pRenderContext.SafeRelease();

		// Draw the overlay
		if ( m_bDrawOverlay )
		{	   
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "DrawOverlay" );

			// This allows us to be ok if there are nested overlay views
			CViewSetup currentView = m_CurrentView;
			CViewSetup tempView = m_OverlayViewSetup;
			tempView.fov = ScaleFOVByWidthRatio( tempView.fov, tempView.m_flAspectRatio / ( 4.0f / 3.0f ) );
			tempView.m_bDoBloomAndToneMapping = false;				// FIXME: Hack to get Mark up and running
			tempView.m_nMotionBlurMode = MOTION_BLUR_DISABLE;		// FIXME: Hack to get Mark up and running
			m_bDrawOverlay = false;
			RenderView( tempView, hudViewSetup, m_OverlayClearFlags, m_OverlayDrawFlags );
			m_CurrentView = currentView;
		}
	}

#if defined( USE_SDL )
	if ( mat_viewportupscale.GetBool() && mat_viewportscale.GetFloat() < 1.0f ) 
	{
		CMatRenderContextPtr pRenderContext( materials );

		ITexture *pFullFrameFB1 = materials->FindTexture( "_rt_FullFrameFB1", TEXTURE_GROUP_RENDER_TARGET );

		Rect_t	DownscaleRect, UpscaleRect;

		DownscaleRect.x = view.x;
		DownscaleRect.y = view.y;
		DownscaleRect.width = view.width;
		DownscaleRect.height = view.height;

		UpscaleRect.x = view.m_nUnscaledX;
		UpscaleRect.y = view.m_nUnscaledY;
		UpscaleRect.width = view.m_nUnscaledWidth;
		UpscaleRect.height = view.m_nUnscaledHeight;

		pRenderContext->CopyRenderTargetToTextureEx( pFullFrameFB1, 0, &DownscaleRect, &DownscaleRect );
		pRenderContext->CopyTextureToRenderTargetEx( 0, pFullFrameFB1, &DownscaleRect, &UpscaleRect );
	}
#endif

	// Clear a row of pixels at the edge of the viewport if it isn't at the edge of the screen
	if ( VGui_IsSplitScreen() )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "VGui_IsSplitScreen", __FUNCTION__ );

		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->PushRenderTargetAndViewport();

		int nScreenWidth, nScreenHeight;
		g_pMaterialSystem->GetBackBufferDimensions( nScreenWidth, nScreenHeight );

		// NOTE: view.height is off by 1 on the PC in a release build, but debug is correct! I'm leaving this here to help track this down later.
		// engine->Con_NPrintf( 25 + hh, "view( %d, %d, %d, %d ) GetBackBufferDimensions( %d, %d )\n", view.x, view.y, view.width, view.height, nScreenWidth, nScreenHeight );

		if ( view.x != 0 ) // if left of viewport isn't at 0
		{
			pRenderContext->Viewport( view.x, view.y, 1, view.height );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( ( view.x + view.width ) != nScreenWidth ) // if right of viewport isn't at edge of screen
		{
			pRenderContext->Viewport( view.x + view.width - 1, view.y, 1, view.height );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( view.y != 0 ) // if top of viewport isn't at 0
		{
			pRenderContext->Viewport( view.x, view.y, view.width, 1 );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( ( view.y + view.height ) != nScreenHeight ) // if bottom of viewport isn't at edge of screen
		{
			pRenderContext->Viewport( view.x, view.y + view.height - 1, view.width, 1 );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		pRenderContext->PopRenderTargetAndViewport();
		pRenderContext->Release();
	}

	// Draw the 2D graphics
	m_CurrentView = hudViewSetup;
	pRenderContext = materials->GetRenderContext();
	if ( true )
	{
		PIXEVENT( pRenderContext, "2D Client Rendering" );
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "2D Client Rendering" );

			render->Push2DView( pRenderContext, hudViewSetup, 0, saveRenderTarget, GetFrustum() );

		Render2DEffectsPreHUD( hudViewSetup );

		if ( whatToDraw & RENDERVIEW_DRAWHUD )
		{
			VPROF_BUDGET( "VGui_DrawHud", VPROF_BUDGETGROUP_OTHER_VGUI );
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "VGui_DrawHud" );

			// paint the vgui screen
			VGui_PreRender();

			CUtlVector< vgui::VPANEL > vecHudPanels;

			vecHudPanels.AddToTail( VGui_GetClientDLLRootPanel() );

			// This block is suspect - why are we resizing fullscreen panels to be the size of the hudViewSetup
			// which is potentially only half the screen
			if ( GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
			{
				vecHudPanels.AddToTail( VGui_GetFullscreenRootVPANEL() );

#if defined( TOOLFRAMEWORK_VGUI_REFACTOR )
				vecHudPanels.AddToTail( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
#endif
				vecHudPanels.AddToTail( enginevgui->GetPanel( PANEL_CLIENTDLL_TOOLS ) );
			}

			PositionHudPanels( vecHudPanels, hudViewSetup );

			// The crosshair, etc. needs to get at the current setup stuff
			AllowCurrentViewAccess( true );

			// Draw the in-game stuff based on the actual viewport being used
			render->VGui_Paint( PAINT_INGAMEPANELS );

			AllowCurrentViewAccess( false );

			VGui_PostRender();

			GetClientMode()->PostRenderVGui();
			pRenderContext->Flush();
		}

		CDebugViewRender::Draw2DDebuggingInfo( hudViewSetup );

		Render2DEffectsPostHUD( hudViewSetup );

		g_bRenderingView = false;

		// We can no longer use the 'current view' stuff set up in ViewDrawScene
		AllowCurrentViewAccess( false );

		if ( IsPC() )
		{
			CDebugViewRender::GenerateOverdrawForTesting();
		}

			render->PopView( pRenderContext, GetFrustum() );
	}
	pRenderContext.SafeRelease();

	g_WorldListCache.Flush();

	m_CurrentView = view;
}

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CViewRender::Render2DEffectsPreHUD( const CViewSetup &view )
{
}

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CViewRender::Render2DEffectsPostHUD( const CViewSetup &view )
{
}



//-----------------------------------------------------------------------------
//
// NOTE: Below here is all of the stuff that needs to be done for water rendering
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Determines what kind of water we're going to use
//-----------------------------------------------------------------------------
void CViewRender::DetermineWaterRenderInfo( const VisibleFogVolumeInfo_t &fogVolumeInfo, WaterRenderInfo_t &info )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// By default, assume cheap water (even if there's no water in the scene!)
	info.m_bCheapWater = true;
	info.m_bRefract = false;
	info.m_bReflect = false;
	info.m_bReflectEntities = false;
	info.m_bReflectOnlyMarkedEntities = false;
	info.m_bDrawWaterSurface = false;
	info.m_bOpaqueWater = true;
	info.m_bReflectSkyboxOnly = false;
	info.m_bReflect2DSkybox = true;

	IMaterial *pWaterMaterial = fogVolumeInfo.m_pFogVolumeMaterial;
	if (( fogVolumeInfo.m_nVisibleFogVolume == -1 ) || !pWaterMaterial )
		return;


	// Use cheap water if mat_drawwater is set
	info.m_bDrawWaterSurface = mat_drawwater.GetBool();
	if ( !info.m_bDrawWaterSurface )
	{
		info.m_bOpaqueWater = false;
		return;
	}

	bool bForceReflectEntities = r_waterforcereflectentities.GetBool();

#ifdef PORTAL
	switch( g_pPortalRender->ShouldForceCheaperWaterLevel() )
	{
	case 0: //force cheap water
		info.m_bCheapWater = true;
		return;

	case 1: //downgrade level to "simple reflection"
		bForceExpensive = false;

	case 2: //downgrade level to "reflect world"
		bForceReflectEntities = false;
	
	default:
		break;
	};
#endif

	// Determine if the water surface is opaque or not
	info.m_bOpaqueWater = !pWaterMaterial->IsTranslucent();

	bool bForceCheap = false;

	// The material can override the default settings though
	IMaterialVar *pForceCheapVar = pWaterMaterial->FindVar( "$forcecheap", NULL, false );
	if ( pForceCheapVar && pForceCheapVar->IsDefined() )
	{
		bForceCheap = ( pForceCheapVar->GetIntValueFast() != 0 );
	}

	bool bDebugCheapWater = r_debugcheapwater.GetBool();
	if( bDebugCheapWater )
	{
		Msg( "Water material: %s dist to water: %f\nforcecheap: %s\n", 
			pWaterMaterial->GetName(), fogVolumeInfo.m_flDistanceToWater, 
			bForceCheap ? "true" : "false" );
	}

	// Unless expensive water is active, reflections are off.
	bool bLocalReflection;
	if( !r_WaterDrawReflection.GetBool() )
	{
		bLocalReflection = false;
	}
	else
	{
		IMaterialVar *pReflectTextureVar = pWaterMaterial->FindVar( "$reflecttexture", NULL, false );
		bLocalReflection = pReflectTextureVar && (pReflectTextureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE);
	}

	// Get the material that is for the water surface that is visible and check to see
	// what render targets need to be rendered, if any.
	if ( !r_WaterDrawRefraction.GetBool() )
	{
		info.m_bRefract = false;
	}
	else
	{
		IMaterialVar *pRefractVar = pWaterMaterial->FindVar( "$refract", NULL, false );
		info.m_bRefract = pRefractVar && ( pRefractVar->GetIntValue() != 0 );

		// Refractive water can be seen through
		if ( info.m_bRefract )
		{
			info.m_bOpaqueWater = false;
		}
	}

	info.m_bReflect = bLocalReflection;
	if ( info.m_bReflect )
	{
		if( bForceReflectEntities )
		{
			info.m_bReflectEntities = true;
		}
		else
		{
			IMaterialVar *pReflectEntitiesVar = pWaterMaterial->FindVar( "$reflectentities", NULL, false );
			info.m_bReflectEntities = pReflectEntitiesVar && (pReflectEntitiesVar->GetIntValueFast() != 0);
			if ( !info.m_bReflectEntities )
			{
				bool bFound = false;
				IMaterialVar *pMarked = pWaterMaterial->FindVar( "$reflectonlymarkedentities", &bFound, false );
				info.m_bReflectOnlyMarkedEntities = bFound && pMarked && pMarked->GetIntValueFast() != 0;
			}
		}

		IMaterialVar *pReflectSkyboxOnly = pWaterMaterial->FindVar( "$reflectskyboxonly", NULL, false );
		info.m_bReflectSkyboxOnly = pReflectSkyboxOnly && ( pReflectSkyboxOnly->GetIntValueFast() != 0 );

		bool bHasReflect2DSkyboxVar;
		IMaterialVar *pReflect2DSkybox = pWaterMaterial->FindVar( "$reflect2dskybox", &bHasReflect2DSkyboxVar, false );
		if ( bHasReflect2DSkyboxVar && pReflect2DSkybox )
		{
			info.m_bReflect2DSkybox = ( pReflect2DSkybox->GetIntValueFast() != 0 );
		}
	}

	info.m_bCheapWater = !info.m_bReflect && !info.m_bRefract;

	info.m_flWaterFogFar = 0.0f;

	IMaterialVar *pWaterFogEnableVar = pWaterMaterial->FindVar( "$fogenable", NULL, false );
	if ( pWaterFogEnableVar && pWaterFogEnableVar->GetIntValueFast() )
	{
		IMaterialVar *pWaterFogVar = pWaterMaterial->FindVar( "$fogend", NULL, false );
		if ( pWaterFogVar )
		{
			info.m_flWaterFogFar = pWaterFogVar->GetFloatValue();
		}
	}

	if( bDebugCheapWater )
	{
		Warning( "refract: %s reflect: %s\n", info.m_bRefract ? "true" : "false", info.m_bReflect ? "true" : "false" );
	}
}

//-----------------------------------------------------------------------------
// Draws the world and all entities
//-----------------------------------------------------------------------------
void CViewRender::DrawWorldAndEntities( bool bDrawSkybox, const CViewSetup &viewIn, int nClearFlags, VisibleFogVolumeInfo_t &fogVolumeInfo,
									    const WaterRenderInfo_t &waterRenderInfo, ViewCustomVisibility_t *pCustomVisibility )
{
	MDLCACHE_CRITICAL_SECTION();
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

#ifdef TERROR
    // Reset even when native BSP water is selected or r_novis is enabled.
    if ( CurrentViewID() == VIEW_MAIN )
        s_bDynamicWaterTargetsReady = false;
#endif

	if ( ( waterRenderInfo.m_bCheapWater ) && ( !r_novis.GetBool() ) )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "bCheapWater" );
		cplane_t glassReflectionPlane;
#ifdef TERROR
        if(!viewIn.m_bDrawWorldNormal && CurrentViewID()==VIEW_MAIN && DynamicWaterCount()>0)
        {
            float nearest=FLT_MAX,height=0.f;
            bool underwater=false;
            const bool eyeInWater = DynamicWaterContents( viewIn.origin, gpGlobals->curtime );
            for(int i=0;i<DynamicWaterCount();++i)
            {
                Vector lo,hi;if(!DynamicWaterBounds(i,lo,hi))continue;
                Vector renderLo, renderHi;
                if ( !DynamicWaterRenderBounds( i, renderLo, renderHi ) )
                    continue;
                // No planar passes when the entire body is outside the main
                // frustum. Keep them while immersed and for custom projections.
                if ( !eyeInWater && !viewIn.m_bCustomViewMatrix && !viewIn.m_bCustomProjMatrix &&
                    engine->CullBox( renderLo, renderHi ) )
                    continue;
                Vector p(clamp(viewIn.origin.x,lo.x,hi.x),clamp(viewIn.origin.y,lo.y,hi.y),viewIn.origin.z),v,n;
                float h;
                if(!DynamicWaterSampleBody(i,p,gpGlobals->curtime,h,v,n))continue;
                p.z=h;
                float dist=viewIn.origin.DistToSqr(p);
                const bool inside = IsEyeInsideDynamicWaterBody( i, viewIn.origin, eyeInWater );
                if ( (inside && !underwater) || (inside == underwater && dist < nearest) )
                {
                    nearest = dist;
                    // Submerged views must follow the local tide and wave height,
                    // not the original Hammer brush top.
                    height = inside ? h : hi.z;
                    underwater = inside;
                }
            }
            if(nearest<FLT_MAX)
            {
                static ConVarRef quality("cl_dynamic_water_quality",true);
                const bool entities=quality.IsValid()&&quality.GetInt()>1;
                // The underside Water shader also has a reflection texture.
                // Populate it every frame instead of sampling a stale exterior.
                CRefPtr<CDynamicWaterTargetView> reflection=new CDynamicWaterTargetView(this);
                reflection->Setup(viewIn,height,true,underwater,entities);
                AddViewToScene(reflection);
                CRefPtr<CDynamicWaterTargetView> refraction=new CDynamicWaterTargetView(this);
                refraction->Setup(viewIn,height,false,underwater,true);
                AddViewToScene(refraction);
                s_bDynamicWaterTargetsReady=true;
            }
        }
#endif

		// Add glass views if glass is in view and we're not drawing world normals for SSAO algorithm
		if (
#ifdef TERROR
            !s_bDynamicWaterTargetsReady &&
#endif
            IsReflectiveGlassInView( viewIn, glassReflectionPlane ) && !viewIn.m_bDrawWorldNormal )
		{								    
			CRefPtr<CReflectiveGlassView> pGlassReflectionView = new CReflectiveGlassView( this );
			pGlassReflectionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, bDrawSkybox, fogVolumeInfo, waterRenderInfo, glassReflectionPlane );
			AddViewToScene( pGlassReflectionView );

			CRefPtr<CRefractiveGlassView> pGlassRefractionView = new CRefractiveGlassView( this );
			pGlassRefractionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, bDrawSkybox, fogVolumeInfo, waterRenderInfo, glassReflectionPlane );
			AddViewToScene( pGlassRefractionView );
		}

		CRefPtr<CSimpleWorldView> pNoWaterView = new CSimpleWorldView( this );
		pNoWaterView->Setup( viewIn, nClearFlags, bDrawSkybox, fogVolumeInfo, waterRenderInfo, pCustomVisibility );
		AddViewToScene( pNoWaterView );
		return;
	}

	Assert( !pCustomVisibility );

	// Blat out the visible fog leaf if we're not going to use it
	if ( !r_ForceWaterLeaf.GetBool() )
	{
		fogVolumeInfo.m_nVisibleFogVolumeLeaf = -1;
	}

	// We can see water of some sort
	if ( !fogVolumeInfo.m_bEyeInFogVolume )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "CAboveWaterView" );
		CRefPtr<CAboveWaterView> pAboveWaterView = new CAboveWaterView( this );
		pAboveWaterView->Setup( viewIn, bDrawSkybox, fogVolumeInfo, waterRenderInfo );
		AddViewToScene( pAboveWaterView );
	}
	else
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "CUnderWaterView" );
		CRefPtr<CUnderWaterView> pUnderWaterView = new CUnderWaterView( this );
		pUnderWaterView->Setup( viewIn, bDrawSkybox, fogVolumeInfo, waterRenderInfo );
		AddViewToScene( pUnderWaterView );
	}
}


//-----------------------------------------------------------------------------
// Pushes a water render target
//-----------------------------------------------------------------------------
static Vector s_vSavedLinearLightMapScale(-1,-1,-1); // x<0 = no saved scale

static void SetLightmapScaleForWater(void)
{
	if (g_pMaterialSystemHardwareConfig->GetHDRType()==HDR_TYPE_INTEGER)
	{
		CMatRenderContextPtr pRenderContext( materials );
		s_vSavedLinearLightMapScale=pRenderContext->GetToneMappingScaleLinear();
		Vector t25=s_vSavedLinearLightMapScale;
		t25*=0.25;
		pRenderContext->SetToneMappingScaleLinear(t25);
	}
}

//-----------------------------------------------------------------------------
// Returns true if the view plane intersects the water
//-----------------------------------------------------------------------------
bool DoesViewPlaneIntersectWater( float waterZ, int leafWaterDataID )
{
	if ( leafWaterDataID == -1 )
		return false;

#ifdef PORTAL //when rendering portal views point/plane intersections just don't cut it.
	if( g_pPortalRender->GetViewRecursionLevel() != 0 )
		return g_pPortalRender->DoesExitPortalViewIntersectWaterPlane( waterZ, leafWaterDataID );
#endif

	CMatRenderContextPtr pRenderContext( materials );
	
	VMatrix viewMatrix, projectionMatrix, viewProjectionMatrix, inverseViewProjectionMatrix;
	pRenderContext->GetMatrix( MATERIAL_VIEW, &viewMatrix );
	pRenderContext->GetMatrix( MATERIAL_PROJECTION, &projectionMatrix );
	MatrixMultiply( projectionMatrix, viewMatrix, viewProjectionMatrix );
	MatrixInverseGeneral( viewProjectionMatrix, inverseViewProjectionMatrix );

	Vector mins, maxs;
	ClearBounds( mins, maxs );
	Vector testPoint[4];
	testPoint[0].Init( -1.0f, -1.0f, 0.0f );
	testPoint[1].Init( -1.0f, 1.0f, 0.0f );
	testPoint[2].Init( 1.0f, -1.0f, 0.0f );
	testPoint[3].Init( 1.0f, 1.0f, 0.0f );
	int i;
	bool bAbove = false;
	bool bBelow = false;
	float fudge = 7.0f;
	for( i = 0; i < 4; i++ )
	{
		Vector worldPos;
		Vector3DMultiplyPositionProjective( inverseViewProjectionMatrix, testPoint[i], worldPos );
		AddPointToBounds( worldPos, mins, maxs );
//		Warning( "viewplanez: %f waterZ: %f\n", worldPos.z, waterZ );
		if( worldPos.z + fudge > waterZ )
		{
			bAbove = true;
		}
		if( worldPos.z - fudge < waterZ )
		{
			bBelow = true;
		}
	}

	// early out if the near plane doesn't cross the z plane of the water.
	if( !( bAbove && bBelow ) )
		return false;

	Vector vecFudge( fudge, fudge, fudge );
	mins -= vecFudge;
	maxs += vecFudge;
	
	// the near plane does cross the z value for the visible water volume.  Call into
	// the engine to find out if the near plane intersects the water volume.
	return render->DoesBoxIntersectWaterVolume( mins, maxs, leafWaterDataID );
} 

#ifdef PORTAL 

//-----------------------------------------------------------------------------
// Purpose: Draw the scene during another draw scene call. We must draw our portals
//			after opaques but before translucents, so this ViewDrawScene resets the view
//			and doesn't flag the rendering as ended when it ends.
// Input  : bDrawSkybox - do we draw the skybox
//			&view - the camera view to render from
//			nClearFlags -  how to clear the buffer
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene_PortalStencil( const CViewSetup &viewIn, ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::ViewDrawScene_PortalStencil" );

	CViewSetup view( viewIn );

	// Record old view stats
	Vector vecOldOrigin = CurrentViewOrigin();
	QAngle vecOldAngles = CurrentViewAngles();

	int iCurrentViewID = g_CurrentViewID;
	int iRecursionLevel = g_pPortalRender->GetViewRecursionLevel();
	Assert( iRecursionLevel > 0 );

	//get references to reflection textures
	CTextureReference pPrimaryWaterReflectionTexture;
	pPrimaryWaterReflectionTexture.Init( GetWaterReflectionTexture() );
	CTextureReference pReplacementWaterReflectionTexture;
	pReplacementWaterReflectionTexture.Init( portalrendertargets->GetWaterReflectionTextureForStencilDepth( iRecursionLevel ) );

	//get references to refraction textures
	CTextureReference pPrimaryWaterRefractionTexture;
	pPrimaryWaterRefractionTexture.Init( GetWaterRefractionTexture() );
	CTextureReference pReplacementWaterRefractionTexture;
	pReplacementWaterRefractionTexture.Init( portalrendertargets->GetWaterRefractionTextureForStencilDepth( iRecursionLevel ) );


	//swap texture contents for the primary render targets with those we set aside for this recursion level
	if( pReplacementWaterReflectionTexture != NULL )
		pPrimaryWaterReflectionTexture->SwapContents( pReplacementWaterReflectionTexture );

	if( pReplacementWaterRefractionTexture != NULL )
		pPrimaryWaterRefractionTexture->SwapContents( pReplacementWaterRefractionTexture );

	bool bDrew3dSkybox = false;
	SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;
	int iClearFlags = 0;

	Draw3dSkyboxworld_Portal( view, iClearFlags, bDrew3dSkybox, nSkyboxVisible );

	bool drawSkybox = r_skybox.GetBool();
	if ( bDrew3dSkybox || ( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) )
	{
		drawSkybox = false;
	}

	//generate unique view ID's for each stencil view
	view_id_t iNewViewID = (view_id_t)g_pPortalRender->GetCurrentViewId();
	SetupCurrentView( view.origin, view.angles, (view_id_t)iNewViewID );
	
	// update vis data
	unsigned int visFlags;
	SetupVis( view, visFlags, pCustomVisibility );

	VisibleFogVolumeInfo_t fogInfo;
	if( g_pPortalRender->GetViewRecursionLevel() == 0 )
	{
		render->GetVisibleFogVolume( view.origin, NULL, &fogInfo );
	}
	else
	{
		render->GetVisibleFogVolume( g_pPortalRender->GetExitPortalFogOrigin(), &pCustomVisibility->m_VisData, &fogInfo );
	}

	WaterRenderInfo_t waterInfo;
	DetermineWaterRenderInfo( fogInfo, waterInfo );

	if ( waterInfo.m_bCheapWater )
	{		     
		cplane_t glassReflectionPlane;
		if ( IsReflectiveGlassInView( viewIn, glassReflectionPlane ) )
		{								    
			CRefPtr<CReflectiveGlassView> pGlassReflectionView = new CReflectiveGlassView( this );
			pGlassReflectionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, glassReflectionPlane );
			AddViewToScene( pGlassReflectionView );

			CRefPtr<CRefractiveGlassView> pGlassRefractionView = new CRefractiveGlassView( this );
			pGlassRefractionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, glassReflectionPlane );
			AddViewToScene( pGlassRefractionView );
		}

		CSimpleWorldView *pClientView = new CSimpleWorldView( this );
		pClientView->Setup( view, VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, pCustomVisibility );
		AddViewToScene( pClientView );
		SafeRelease( pClientView );
	}
	else
	{
		// We can see water of some sort
		if ( !fogInfo.m_bEyeInFogVolume )
		{
			CRefPtr<CAboveWaterView> pAboveWaterView = new CAboveWaterView( this );
			pAboveWaterView->Setup( viewIn, drawSkybox, fogInfo, waterInfo );
			AddViewToScene( pAboveWaterView );
		}
		else
		{
			CRefPtr<CUnderWaterView> pUnderWaterView = new CUnderWaterView( this );
			pUnderWaterView->Setup( viewIn, drawSkybox, fogInfo, waterInfo );
			AddViewToScene( pUnderWaterView );
		}
	}

	// Disable fog for the rest of the stuff
	DisableFog();

	CGlowOverlay::DrawOverlays( view.m_bCacheFullSceneState );

	// Draw rain..
	DrawPrecipitation();

	//prerender version only
	// issue the pixel visibility tests
	PixelVisibility_EndCurrentView();

	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	// Debugging info goes over the top
	CDebugViewRender::Draw3DDebuggingInfo( view );

	// Return to the previous view
	SetupCurrentView( vecOldOrigin, vecOldAngles, (view_id_t)iCurrentViewID );
	g_CurrentViewID = iCurrentViewID; //just in case the cast to view_id_t screwed up the id #


	//swap back the water render targets
	if( pReplacementWaterReflectionTexture != NULL )
		pPrimaryWaterReflectionTexture->SwapContents( pReplacementWaterReflectionTexture );

	if( pReplacementWaterRefractionTexture != NULL )
		pPrimaryWaterRefractionTexture->SwapContents( pReplacementWaterRefractionTexture );
}

void CViewRender::Draw3dSkyboxworld_Portal( const CViewSetup &view, int &nClearFlags, bool &bDrew3dSkybox, SkyboxVisibility_t &nSkyboxVisible, ITexture *pRenderTarget ) 
{ 
	CRefPtr<CPortalSkyboxView> pSkyView = new CPortalSkyboxView( this ); 
	if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible, pRenderTarget ) ) == true )
	{
		AddViewToScene( pSkyView );
	}
}

#endif //PORTAL



#ifdef PORTAL2
void CViewRender::ViewDrawPhoto( ITexture *pRenderTarget, C_BaseEntity *pTargetEntity )
{
	CRefPtr<CAperturePhotoView> pPhotoView = new CAperturePhotoView( this ); 
	int nClearFlags = VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL;
	SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;

	CMatRenderContextPtr pRenderContext( materials );
	// pRenderContext->SetStencilEnable( false ); // FIXME: JDW

	//bool bIsDormant = pTargetEntity->IsDormant();
	//pTargetEntity->m_bDormant = false;

	//IClientRenderable *pEntRenderable = pTargetEntity->GetClientRenderable();

	bool bNoDraw = pTargetEntity->IsEffectActive( EF_NODRAW );
	if( bNoDraw )
	{
		pTargetEntity->RemoveEffects( EF_NODRAW );
	}

	bool bHandle = pTargetEntity->GetRenderHandle() == INVALID_CLIENT_RENDER_HANDLE;
	if( bHandle )
	{
		ClientLeafSystem()->AddRenderable( pTargetEntity, RENDER_GROUP_OPAQUE_ENTITY );
		ClientLeafSystem()->RenderableChanged( pTargetEntity->m_hRender );
		ClientLeafSystem()->PreRender();
	}

	//bool bShouldDraw = pEntRenderable->ShouldDraw();
	//bool bIsVisible = pTargetEntity->IsVisible();

	Assert( pTargetEntity->ShouldDraw() && pTargetEntity->IsVisible() );

	CViewSetup photoview = m_CurrentView;
	photoview.width = pRenderTarget->GetActualWidth();
	photoview.height = pRenderTarget->GetActualHeight();
	photoview.x = 0;
	photoview.y = 0;
	//photoview.origin = pCameraEnt->GetAbsOrigin();
	//photoview.angles = pCameraEnt->GetAbsAngles();
	//photoview.fov = pCameraEnt->GetFOV();
	photoview.m_bOrtho = false;
	//photoview.m_flAspectRatio = 0.0f;
	//(*this) = photoview;

	SetupCurrentView( photoview.origin, photoview.angles, VIEW_MONITOR );

	Frustum frustum;
	render->Push3DView( pRenderContext, photoview, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, pRenderTarget, (VPlane *)frustum );

	//HACKHACK: need to setup a proper view
	if( pPhotoView->Setup( pTargetEntity, photoview, &nClearFlags, &nSkyboxVisible, pRenderTarget ) == true )
	{
		AddViewToScene( pPhotoView );
	}

	render->PopView( pRenderContext, frustum );

	//pTargetEntity->m_bDormant = bIsDormant;

	if( bHandle )
	{
		ClientLeafSystem()->RemoveRenderable( pTargetEntity->GetRenderHandle() );
	}

	if( bNoDraw )
	{
		pTargetEntity->AddEffects( EF_NODRAW );
	}
}
#endif

//-----------------------------------------------------------------------------
// Methods related to controlling the cheap water distance
//-----------------------------------------------------------------------------
void CViewRender::SetCheapWaterStartDistance( float flCheapWaterStartDistance )
{
	m_flCheapWaterStartDistance = flCheapWaterStartDistance;
}

void CViewRender::SetCheapWaterEndDistance( float flCheapWaterEndDistance )
{
	m_flCheapWaterEndDistance = flCheapWaterEndDistance;
}

void CViewRender::GetWaterLODParams( float &flCheapWaterStartDistance, float &flCheapWaterEndDistance )
{
	flCheapWaterStartDistance = m_flCheapWaterStartDistance;
	flCheapWaterEndDistance = m_flCheapWaterEndDistance;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &view - 
//			&introData - 
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene_Intro( const CViewSetup &view, int nClearFlags, const IntroData_t &introData )
{
	Assert( 0 ); // unsupported in L4D. . can bring back as necessary.
}

//-----------------------------------------------------------------------------
// Purpose: Sets up scene and renders camera view
// Input  : cameraNum - 
//			&cameraView
//			*localPlayer - 
//			x - 
//			y - 
//			width - 
//			height - 
//			highend - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::DrawOneMonitor( ITexture *pRenderTarget, int cameraNum, C_PointCamera *pCameraEnt, 
	const CViewSetup &cameraView, C_BasePlayer *localPlayer, int x, int y, int width, int height )
{
#ifdef USE_MONITORS
	CMatRenderContextPtr pRenderContext( materials );
	VPROF_INCREMENT_COUNTER( "cameras rendered", 1 );
	// Setup fog state for the camera.
	fogparams_t oldFogParams;
	float flOldZFar = 0.0f;

	bool fogEnabled = pCameraEnt->IsFogEnabled();

	CViewSetup monitorView = cameraView;

	fogparams_t *pFogParams = NULL;

	if ( fogEnabled )
	{	
		if ( !localPlayer )
			return false;

		pFogParams = localPlayer->GetFogParams();

		// Save old fog data.
		oldFogParams = *pFogParams;
		flOldZFar = cameraView.zFar;

		pFogParams->enable = true;
		pFogParams->start = pCameraEnt->GetFogStart();
		pFogParams->end = pCameraEnt->GetFogEnd();
		pFogParams->farz = pCameraEnt->GetFogEnd();
		pFogParams->maxdensity = pCameraEnt->GetFogMaxDensity();
		pFogParams->skyboxFogFactor = pCameraEnt->GetSkyboxFogFactor();

		unsigned char r, g, b;
		pCameraEnt->GetFogColor( r, g, b );
		pFogParams->colorPrimary.SetR( r );
		pFogParams->colorPrimary.SetG( g );
		pFogParams->colorPrimary.SetB( b );

		monitorView.zFar = pCameraEnt->GetFogEnd();
	}

	monitorView.width = width;
	monitorView.height = height;
	monitorView.x = x;
	monitorView.y = y;
	monitorView.origin = pCameraEnt->GetAbsOrigin();
	monitorView.angles = pCameraEnt->GetAbsAngles();
	monitorView.fov = pCameraEnt->GetFOV();
	monitorView.m_bOrtho = false;
	monitorView.m_flAspectRatio = pCameraEnt->UseScreenAspectRatio() ? 0.0f : 1.0f;

	// @MULTICORE (toml 8/11/2006): this should be a renderer....
	Frustum frustum;
	render->Push3DView( pRenderContext, monitorView, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, pRenderTarget, (VPlane *)frustum );
	ViewDrawScene( false, SKYBOX_2DSKYBOX_VISIBLE, monitorView, 0, VIEW_MONITOR );
	render->PopView( pRenderContext, frustum );

	// Reset the world fog parameters.
	if ( fogEnabled )
	{
		if ( pFogParams )
		{
			*pFogParams = oldFogParams;
		}
		monitorView.zFar = flOldZFar;
	}
#endif // USE_MONITORS
	return true;
}

void CViewRender::DrawMonitors( const CViewSetup &cameraView )
{
#ifdef PORTAL
	g_pPortalRender->DrawPortalsToTextures( this, cameraView );
#endif

#ifdef USE_MONITORS

	// Early out if no cameras
	C_PointCamera *pCameraEnt = GetPointCameraList();
	if ( !pCameraEnt )
		return;

    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

#ifdef _DEBUG
	g_bRenderingCameraView = true;
#endif

	// FIXME: this should check for the ability to do a render target maybe instead.
	// FIXME: shouldn't have to truck through all of the visible entities for this!!!!
	ITexture *pCameraTarget = GetCameraTexture();
	int width = pCameraTarget->GetActualWidth();
	int height = pCameraTarget->GetActualHeight();

	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	
	int cameraNum;
	for ( cameraNum = 0; pCameraEnt != NULL; pCameraEnt = pCameraEnt->m_pNext )
	{
		if ( !pCameraEnt->IsActive() || pCameraEnt->IsDormant() )
			continue;

		if ( !DrawOneMonitor( pCameraTarget, cameraNum, pCameraEnt, cameraView, player, 0, 0, width, height ) )
			continue;

		++cameraNum;
	}

	if ( IsX360() && cameraNum > 0 )
	{
		// resolve render target to system memory texture
		// resolving *after* all monitors drawn to ensure a single blit using fastest resolve path
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->PushRenderTargetAndViewport( pCameraTarget );
		pRenderContext->CopyRenderTargetToTextureEx( pCameraTarget, 0, NULL, NULL );
		pRenderContext->PopRenderTargetAndViewport();
	}

#ifdef _DEBUG
	g_bRenderingCameraView = false;
#endif

#endif // USE_MONITORS
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

ClientWorldListInfo_t *ClientWorldListInfo_t::AllocPooled( const ClientWorldListInfo_t &exemplar )
{
	ClientWorldListInfo_t *pResult = gm_Pool.GetObject();

	size_t nBytes = AlignValue( ( exemplar.m_LeafCount * (sizeof(WorldListLeafData_t) + sizeof(exemplar.m_pLeafDataList[0]))), 4096 );
	byte *pMemory = (byte *)pResult->m_pLeafDataList;

	if ( pMemory )
	{
		// Previously allocated, add a reference. Otherwise comes out of GetObject as a new object with a refcount of 1
		pResult->AddRef();
	}

	if ( !pMemory || _msize( pMemory ) < nBytes )
	{
		pMemory = (byte *)realloc( pMemory, nBytes );
	}

	pResult->m_pLeafDataList = (WorldListLeafData_t*)pMemory;
	pResult->m_pOriginalLeafIndex = (uint16*)( (byte *)( pResult->m_pLeafDataList ) + exemplar.m_LeafCount * sizeof(exemplar.m_pLeafDataList[0]) );

	pResult->m_bPooledAlloc = true;

	return pResult;
}

bool ClientWorldListInfo_t::OnFinalRelease()
{
	if ( m_bPooledAlloc )
	{
		Assert( m_pLeafDataList );
		gm_Pool.PutObject( this );
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CBase3dView::CBase3dView( CViewRender *pMainView ) :
	m_pMainView( pMainView ),
	m_Frustum( pMainView->m_Frustum ),
	m_nSlot( GET_ACTIVE_SPLITSCREEN_SLOT() )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pEnt - 
// Output : int
//-----------------------------------------------------------------------------
VPlane* CBase3dView::GetFrustum()
{
	// The frustum is only valid while in a RenderView call.
	// @MULTICORE (toml 8/11/2006): reimplement this when ready -- Assert(g_bRenderingView || g_bRenderingCameraView || g_bRenderingScreenshot);	
	return m_Frustum;
}


CObjectPool<ClientWorldListInfo_t> ClientWorldListInfo_t::gm_Pool;


//-----------------------------------------------------------------------------
// Base class for 3d views
//-----------------------------------------------------------------------------
CRendering3dView::CRendering3dView(CViewRender *pMainView) :
	CBase3dView( pMainView ),
	m_DrawFlags( 0 ),
	m_ClearFlags( 0 ),
	m_pWorldRenderList( NULL ), 
	m_pRenderablesList( NULL ), 
	m_pWorldListInfo( NULL ), 
	m_pCustomVisibility( NULL ),
	m_nWorldListBuildViewID( -1 ),
	m_bInlineWorldListEpiloguePending( false ),
	m_bInlineWorldListCachePending( false ),
	m_bInlineWorldListShadowDepth( false )
{
}


//-----------------------------------------------------------------------------
// Sort entities in a back-to-front ordering
//-----------------------------------------------------------------------------
void CRendering3dView::Setup( const CViewSetup &setup )
{
	// @MULTICORE (toml 8/15/2006): don't reset if parameters don't require it. For now, just reset
	memcpy( static_cast<CViewSetup *>(this), &setup, sizeof( setup ) );
	ReleaseLists();

	m_pRenderablesList = new CClientRenderablesList; 
	m_pCustomVisibility = NULL;
}


//-----------------------------------------------------------------------------
// Sort entities in a back-to-front ordering
//-----------------------------------------------------------------------------
void CRendering3dView::ReleaseLists()
{
	EnsureWorldListReady( false );
	SafeRelease( m_pWorldRenderList );
	SafeRelease( m_pRenderablesList );
	SafeRelease( m_pWorldListInfo );
	m_pCustomVisibility = NULL;
}

void CRendering3dView::EnsureWorldListReady( bool bPublishCache )
{
	if ( m_nWorldListBuildViewID >= 0 )
	{
		g_WorldListBuildTracker.Complete( m_nWorldListBuildViewID, bPublishCache );
		m_nWorldListBuildViewID = -1;
	}

	if ( m_bInlineWorldListEpiloguePending || m_bInlineWorldListCachePending )
	{
		if ( m_bInlineWorldListEpiloguePending && m_pWorldRenderList && m_pWorldListInfo )
			render->BuildWorldLists_Epilogue( m_pWorldRenderList, m_pWorldListInfo, m_bInlineWorldListShadowDepth );
		if ( bPublishCache && m_bInlineWorldListCachePending && r_worldlistcache.GetBool() && m_pWorldRenderList && m_pWorldListInfo )
			g_WorldListCache.Add( *this, m_pWorldRenderList, m_pWorldListInfo );
		m_bInlineWorldListEpiloguePending = false;
		m_bInlineWorldListCachePending = false;
		m_bInlineWorldListShadowDepth = false;
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::SetupRenderablesList( int viewID )
{
	EnsureWorldListReady();
//	VPROF( "CViewRender::SetupRenderablesList" );

	VPROF_BUDGET( "SetupRenderablesList", VPROF_BUDGETGROUP_CLIENTLEAFSYSTEM );

	// Clear the list.
	int i;
	for( i=0; i < RENDER_GROUP_COUNT; i++ )
	{
		m_pRenderablesList->m_RenderGroupCounts[i] = 0;
	}

	// Now collate the entities in the leaves.
	if( !m_pMainView->ShouldDrawEntities() )
		return;

	m_pMainView->IncRenderablesListsNumber();

	// Precache information used commonly in CollateRenderables
	SetupRenderInfo_t setupInfo;
	setupInfo.m_pWorldListInfo = m_pWorldListInfo;
	setupInfo.m_nRenderFrame = m_pMainView->BuildRenderablesListsNumber();	// only one incremented?
	setupInfo.m_nDetailBuildFrame = m_pMainView->BuildWorldListsNumber();	//
	setupInfo.m_pRenderList = m_pRenderablesList;
	setupInfo.m_bDrawDetailObjects = GetClientMode()->ShouldDrawDetailObjects() && r_DrawDetailProps.GetInt();
#ifdef TERROR
	setupInfo.m_bFastEntityRendering = ( m_DrawFlags & DF_TERROR_FAST_REFLECTION ) != 0;
	if ( setupInfo.m_bFastEntityRendering )
		setupInfo.m_bDrawDetailObjects = false;
#endif
	setupInfo.m_bDrawTranslucentObjects = (viewID != VIEW_SHADOW_DEPTH_TEXTURE);
#ifdef TERROR
	setupInfo.m_bDrawTranslucentObjects = r_flashlightdepth_drawtranslucents.GetBool() || ( viewID != VIEW_SHADOW_DEPTH_TEXTURE );
	if ( m_bCSMView )
	{
		setupInfo.m_bDrawTranslucentObjects = cl_csm_translucent_shadows.GetBool() &&
			g_CascadeLightManager.GetCSMQualityMode() >= CSMQUALITY_MEDIUM;
		BuildCSMRenderablesList( setupInfo, m_pCSMVolumeCuller );
		return;
	}
#endif
	setupInfo.m_nViewID = viewID;
	setupInfo.m_vecRenderOrigin = origin;
	setupInfo.m_vecRenderForward = CurrentViewForward();

	float fMaxDist = cl_max_shadow_renderable_dist.GetFloat();

	// Shadowing light typically has a smaller farz than cl_maxrenderable_dist
	setupInfo.m_flRenderDistSq = (viewID == VIEW_SHADOW_DEPTH_TEXTURE) ? MIN(zFar, fMaxDist) : zFar;
	setupInfo.m_flRenderDistSq *= setupInfo.m_flRenderDistSq;

	ClientLeafSystem()->BuildRenderablesList( setupInfo );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
// Kinda awkward...three optional parameters at the end...
void CRendering3dView::BuildWorldRenderLists( bool bDrawEntities, int iForceViewLeaf /* = -1 */, 
	bool bUseCacheIfEnabled /* = true */, bool bShadowDepth /* = false */, float *pReflectionWaterHeight /*= NULL*/ )
{
	VPROF_BUDGET( "BuildWorldRenderLists", VPROF_BUDGETGROUP_WORLD_RENDERING );
	EnsureWorldListReady();

    // @MULTICORE (toml 8/18/2006): to address....
	extern void UpdateClientRenderableInPVSStatus();
	UpdateClientRenderableInPVSStatus();

	Assert( !m_pWorldRenderList && !m_pWorldListInfo);

	m_pMainView->IncWorldListsNumber();
	// Override vis data if specified this render, otherwise use default behavior with NULL
	VisOverrideData_t* pVisData = ( m_pCustomVisibility && m_pCustomVisibility->m_VisData.m_fDistToAreaPortalTolerance != FLT_MAX ) ?  &m_pCustomVisibility->m_VisData : NULL;
	bool bUseCache = ( bUseCacheIfEnabled && r_worldlistcache.GetBool() );
	if ( !bUseCache || pVisData || !g_WorldListCache.Find( *this, &m_pWorldRenderList, &m_pWorldListInfo ) )
	{
		m_pWorldRenderList =  render->CreateWorldList();
		m_pWorldListInfo = new ClientWorldListInfo_t;
		m_nWorldListBuildViewID = g_WorldListBuildTracker.BeginWorldListBuild(
			*this, m_pWorldRenderList, m_pWorldListInfo, bShadowDepth, bUseCache && !pVisData );
		m_bInlineWorldListEpiloguePending = false;
		m_bInlineWorldListCachePending = ( m_nWorldListBuildViewID < 0 ) && bUseCache && !pVisData;
		m_bInlineWorldListShadowDepth = bShadowDepth;

		render->BuildWorldLists( m_pWorldRenderList, m_pWorldListInfo, 
			( m_pCustomVisibility ) ? m_pCustomVisibility->m_iForceViewLeaf : iForceViewLeaf, 
			pVisData, bShadowDepth, pReflectionWaterHeight );

		// Without a per-view slot, the engine job ran inline. Check whether
		// R_BuildWorldLists actually queued/executed a job before running its
		// epilogue (the lost-video-memory early return skips Shader_WorldBegin).
		if ( m_nWorldListBuildViewID < 0 )
		{
			m_bInlineWorldListEpiloguePending = g_WorldListBuildTracker.WasCurrentBuildJobSubmitted();
			if ( m_bInlineWorldListEpiloguePending || m_bInlineWorldListCachePending )
				EnsureWorldListReady();
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Computes the actual world list info based on the render flags
//-----------------------------------------------------------------------------
void CRendering3dView::PruneWorldListInfo()
{
	EnsureWorldListReady();
	// Drawing everything? Just return the world list info as-is 
	int nWaterDrawFlags = m_DrawFlags & (DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER);
	if ( nWaterDrawFlags == (DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER) )
	{
		return;
	}

	if ( nWaterDrawFlags == DF_RENDER_ABOVEWATER && !m_pWorldListInfo->m_bHasWater )
		return;
	ClientWorldListInfo_t *pNewInfo;
	// Only allocate memory if actually will draw something
	if ( m_pWorldListInfo->m_LeafCount > 0 && nWaterDrawFlags )
	{
		pNewInfo = ClientWorldListInfo_t::AllocPooled( *m_pWorldListInfo );
	}
	else
	{
		pNewInfo = new ClientWorldListInfo_t;
	}

	pNewInfo->m_ViewFogVolume = m_pWorldListInfo->m_ViewFogVolume;
	pNewInfo->m_bHasWater = m_pWorldListInfo->m_bHasWater;
	pNewInfo->m_LeafCount = 0;

	if ( nWaterDrawFlags != DF_RENDER_UNDERWATER || m_pWorldListInfo->m_bHasWater )
	{
		// Not drawing anything? Then don't bother with renderable lists
		if ( nWaterDrawFlags != 0 )
		{
			// Create a sub-list based on the actual leaves being rendered
			bool bRenderingUnderwater = (nWaterDrawFlags & DF_RENDER_UNDERWATER) != 0;
			for ( int i = 0; i < m_pWorldListInfo->m_LeafCount; ++i )
			{
				bool bLeafIsUnderwater = ( m_pWorldListInfo->m_pLeafDataList[i].waterData != -1 );
				if ( bRenderingUnderwater == bLeafIsUnderwater )
				{
					pNewInfo->m_pLeafDataList[ pNewInfo->m_LeafCount ] = m_pWorldListInfo->m_pLeafDataList[ i ];
					pNewInfo->m_pOriginalLeafIndex[ pNewInfo->m_LeafCount ] = i;
					++pNewInfo->m_LeafCount;
				}
			}
		}
	}

	m_pWorldListInfo->Release();
	m_pWorldListInfo = pNewInfo;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static inline void UpdateBrushModelLightmap( IClientRenderable *pEnt )
{
	model_t *pModel = ( model_t * )pEnt->GetModel();
	render->UpdateBrushModelLightmap( pModel, pEnt );
}

void CRendering3dView::BuildRenderableRenderLists( int viewID )
{
	EnsureWorldListReady();
	MDLCACHE_CRITICAL_SECTION();

	if ( viewID != VIEW_SHADOW_DEPTH_TEXTURE )
	{
		render->BeginUpdateLightmaps();
	}

	SetupRenderablesList( viewID );

	if ( viewID != VIEW_SHADOW_DEPTH_TEXTURE )
	{
		// update lightmap on brush models if necessary
		for ( int i = 0; i < RENDER_GROUP_COUNT; ++i )
		{
			CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[i];
			int nCount = m_pRenderablesList->m_RenderGroupCounts[i];
			for( int j=0; j < nCount; ++j )
			{
				if ( pEntities[j].m_nModelType != RENDERABLE_MODEL_BRUSH )
					continue;
				Assert(pEntities[j].m_TwoPass==0);
				UpdateBrushModelLightmap( pEntities[j].m_pRenderable );
			}
		}

		render->EndUpdateLightmaps();
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
#ifdef TERROR
void CRendering3dView::DrawWorld( float waterZAdjust, const Vector *pSkyWorldOrigin )
#else
void CRendering3dView::DrawWorld( float waterZAdjust )
#endif
{
#ifdef TERROR
	if ( r_drawopaqueworld.GetBool() && ( m_DrawFlags & DF_DRAWSKYBOX ) &&
		!( m_DrawFlags & ( DF_SKIP_WORLD | DF_SHADOW_DEPTH_MAP ) ) &&
		IsCurrentViewAccessAllowed() && CurrentViewID() != VIEW_SHADOW_DEPTH_TEXTURE )
	{
		RenderProceduralSkyForCurrentView( pSkyWorldOrigin );
	}
#endif
	EnsureWorldListReady();
	VPROF_INCREMENT_COUNTER( "RenderWorld", 1 );
	VPROF_BUDGET( "DrawWorld", VPROF_BUDGETGROUP_WORLD_RENDERING );
	if( !r_drawopaqueworld.GetBool() )
	{
		return;
	}
	CMatRenderContextPtr pRenderContext( materials );

	unsigned long engineFlags = BuildEngineDrawWorldListFlags( m_DrawFlags );

	render->DrawWorldLists( pRenderContext, m_pWorldRenderList, engineFlags, waterZAdjust );
}

//-----------------------------------------------------------------------------
// Sets up automatic z-prepass on the 360. No-op on PC.
//-----------------------------------------------------------------------------
void CRendering3dView::Begin360ZPass()
{
	EnsureWorldListReady();
#ifdef _X360
	{
		// set up command buffer-based fast z rejection for 360
		if ( r_fastzreject.GetBool() && !( m_DrawFlags & ( DF_SHADOW_DEPTH_MAP | DF_NO_Z_PREPASS ) ) )
		{
			CMatRenderContextPtr pRenderContext( materials );
			int nNumIndices = render->GetNumIndicesForWorldLists( m_pWorldRenderList, BuildEngineDrawWorldListFlags( m_DrawFlags ) );
			pRenderContext->Begin360ZPass( nNumIndices );
		}
	}
#endif
}

//-----------------------------------------------------------------------------
// Finishes automatic z-prepass on the 360. Will kick of Z render and color
// render passes. No-op on PC.
//-----------------------------------------------------------------------------
void CRendering3dView::End360ZPass()
{
#ifdef _X360
	if ( r_fastzreject.GetBool() && !( m_DrawFlags & ( DF_SHADOW_DEPTH_MAP | DF_NO_Z_PREPASS ) ) )
	{
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->End360ZPass();
	}
#endif
}


CMaterialReference g_material_WriteZ; //init'ed on by CViewRender::Init()

//-----------------------------------------------------------------------------
// Fakes per-entity clip planes on cards that don't support user clip planes.
//  Achieves the effect by drawing an invisible box that writes to the depth buffer
//  around the clipped area. It's not perfect, but better than nothing.
//-----------------------------------------------------------------------------
static void DrawClippedDepthBox( IClientRenderable *pEnt, float *pClipPlane )
{
//#define DEBUG_DRAWCLIPPEDDEPTHBOX //uncomment to draw the depth box as a colorful box

	static const int iQuads[6][5] = {	{ 0, 4, 6, 2, 0 }, //always an extra copy of first index at end to make some algorithms simpler
										{ 3, 7, 5, 1, 3 },
										{ 1, 5, 4, 0, 1 },
										{ 2, 6, 7, 3, 2 },
										{ 0, 2, 3, 1, 0 },
										{ 5, 7, 6, 4, 5 } };

	static const int iLines[12][2] = {	{ 0, 1 },
										{ 0, 2 },
										{ 0, 4 },
										{ 1, 3 },
										{ 1, 5 },
										{ 2, 3 },
										{ 2, 6 },
										{ 3, 7 },
										{ 4, 6 },
										{ 4, 5 },
										{ 5, 7 },
										{ 6, 7 } };


#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
	static const float fColors[6][3] = {	{ 1.0f, 0.0f, 0.0f },
											{ 0.0f, 1.0f, 1.0f },
											{ 0.0f, 1.0f, 0.0f },
											{ 1.0f, 0.0f, 1.0f },
											{ 0.0f, 0.0f, 1.0f },
											{ 1.0f, 1.0f, 0.0f } };
#endif

	
	

	Vector vNormal = *(Vector *)pClipPlane;
	float fPlaneDist = pClipPlane[3];

	Vector vMins, vMaxs;
	pEnt->GetRenderBounds( vMins, vMaxs );

	Vector vOrigin = pEnt->GetRenderOrigin();
	QAngle qAngles = pEnt->GetRenderAngles();
	
	Vector vForward, vUp, vRight;
	AngleVectors( qAngles, &vForward, &vRight, &vUp );

	Vector vPoints[8];
	vPoints[0] = vOrigin + (vForward * vMins.x) + (vRight * vMins.y) + (vUp * vMins.z);
	vPoints[1] = vOrigin + (vForward * vMaxs.x) + (vRight * vMins.y) + (vUp * vMins.z);
	vPoints[2] = vOrigin + (vForward * vMins.x) + (vRight * vMaxs.y) + (vUp * vMins.z);
	vPoints[3] = vOrigin + (vForward * vMaxs.x) + (vRight * vMaxs.y) + (vUp * vMins.z);
	vPoints[4] = vOrigin + (vForward * vMins.x) + (vRight * vMins.y) + (vUp * vMaxs.z);
	vPoints[5] = vOrigin + (vForward * vMaxs.x) + (vRight * vMins.y) + (vUp * vMaxs.z);
	vPoints[6] = vOrigin + (vForward * vMins.x) + (vRight * vMaxs.y) + (vUp * vMaxs.z);
	vPoints[7] = vOrigin + (vForward * vMaxs.x) + (vRight * vMaxs.y) + (vUp * vMaxs.z);

	int iClipped[8];
	float fDists[8];
	for( int i = 0; i != 8; ++i )
	{
		fDists[i] = vPoints[i].Dot( vNormal ) - fPlaneDist;
		iClipped[i] = (fDists[i] > 0.0f) ? 1 : 0;
	}

	Vector vSplitPoints[8][8]; //obviously there are only 12 lines, not 64 lines or 64 split points, but the indexing is way easier like this
	int iLineStates[8][8]; //0 = unclipped, 2 = wholly clipped, 3 = first point clipped, 4 = second point clipped

	//categorize lines and generate split points where needed
	for( int i = 0; i != 12; ++i )
	{
		const int *pPoints = iLines[i];
		int iLineState = (iClipped[pPoints[0]] + iClipped[pPoints[1]]);
		if( iLineState != 1 ) //either both points are clipped, or neither are clipped
		{
			iLineStates[pPoints[0]][pPoints[1]] = 
				iLineStates[pPoints[1]][pPoints[0]] = 
					iLineState;
		}
		else
		{
			//one point is clipped, the other is not
			if( iClipped[pPoints[0]] == 1 )
			{
				//first point was clipped, index 1 has the negative distance
				float fInvTotalDist = 1.0f / (fDists[pPoints[0]] - fDists[pPoints[1]]);
				vSplitPoints[pPoints[0]][pPoints[1]] = 
					vSplitPoints[pPoints[1]][pPoints[0]] =
						(vPoints[pPoints[1]] * (fDists[pPoints[0]] * fInvTotalDist)) - (vPoints[pPoints[0]] * (fDists[pPoints[1]] * fInvTotalDist));
				
				Assert( fabs( vNormal.Dot( vSplitPoints[pPoints[0]][pPoints[1]] ) - fPlaneDist ) < 0.01f );

				iLineStates[pPoints[0]][pPoints[1]] = 3;
				iLineStates[pPoints[1]][pPoints[0]] = 4;
			}
			else
			{
				//second point was clipped, index 0 has the negative distance
				float fInvTotalDist = 1.0f / (fDists[pPoints[1]] - fDists[pPoints[0]]);
				vSplitPoints[pPoints[0]][pPoints[1]] = 
					vSplitPoints[pPoints[1]][pPoints[0]] =
						(vPoints[pPoints[0]] * (fDists[pPoints[1]] * fInvTotalDist)) - (vPoints[pPoints[1]] * (fDists[pPoints[0]] * fInvTotalDist));

				Assert( fabs( vNormal.Dot( vSplitPoints[pPoints[0]][pPoints[1]] ) - fPlaneDist ) < 0.01f );

				iLineStates[pPoints[0]][pPoints[1]] = 4;
				iLineStates[pPoints[1]][pPoints[0]] = 3;
			}
		}
	}


	CMatRenderContextPtr pRenderContext( materials );
	
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
	pRenderContext->Bind( materials->FindMaterial( "debug/debugvertexcolor", TEXTURE_GROUP_OTHER ), NULL );
#else
	pRenderContext->Bind( g_material_WriteZ, NULL );
#endif

	CMeshBuilder meshBuilder;
	IMesh* pMesh = pRenderContext->GetDynamicMesh( false );
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, 18 ); //6 sides, possible one cut per side. Any side is capable of having 3 tri's. Lots of padding for things that aren't possible

	//going to draw as a collection of triangles, arranged as a triangle fan on each side
	for( int i = 0; i != 6; ++i )
	{
		const int *pPoints = iQuads[i];

		//can't start the fan on a wholly clipped line, so seek to one that isn't
		int j = 0;
		do
		{
			if( iLineStates[pPoints[j]][pPoints[j+1]] != 2 ) //at least part of this line will be drawn
				break;

			++j;
		} while( j != 3 );

		if( j == 3 ) //not enough lines to even form a triangle
			continue;

		float *pStartPoint;
		float *pTriangleFanPoints[4]; //at most, one of our fans will have 5 points total, with the first point being stored separately as pStartPoint
		int iTriangleFanPointCount = 1; //the switch below creates the first for sure
		
		//figure out how to start the fan
		switch( iLineStates[pPoints[j]][pPoints[j+1]] )
		{
		case 0: //uncut
			pStartPoint = &vPoints[pPoints[j]].x;
			pTriangleFanPoints[0] = &vPoints[pPoints[j+1]].x;
			break;

		case 4: //second index was clipped
			pStartPoint = &vPoints[pPoints[j]].x;
			pTriangleFanPoints[0] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			break;

		case 3: //first index was clipped
			pStartPoint = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			pTriangleFanPoints[0] = &vPoints[pPoints[j + 1]].x;
			break;

		default:
			Assert( false );
			break;
		};

		for( ++j; j != 3; ++j ) //add end points for the rest of the indices, we're assembling a triangle fan
		{
			switch( iLineStates[pPoints[j]][pPoints[j+1]] )
			{
			case 0: //uncut line, normal endpoint
				pTriangleFanPoints[iTriangleFanPointCount] = &vPoints[pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			case 2: //wholly cut line, no endpoint
				break;

			case 3: //first point is clipped, normal endpoint
				//special case, adds start and end point
				pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
				++iTriangleFanPointCount;

				pTriangleFanPoints[iTriangleFanPointCount] = &vPoints[pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			case 4: //second point is clipped
				pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			default:
				Assert( false );
				break;
			};
		}
		
		//special case endpoints, half-clipped lines have a connecting line between them and the next line (first line in this case)
		switch( iLineStates[pPoints[j]][pPoints[j+1]] )
		{
		case 3:
		case 4:
			pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			++iTriangleFanPointCount;
			break;
		};

		Assert( iTriangleFanPointCount <= 4 );

		//add the fan to the mesh
		int iLoopStop = iTriangleFanPointCount - 1;
		for( int k = 0; k != iLoopStop; ++k )
		{
			meshBuilder.Position3fv( pStartPoint );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			float fHalfColors[3] = { fColors[i][0] * 0.5f, fColors[i][1] * 0.5f, fColors[i][2] * 0.5f };
			meshBuilder.Color3fv( fHalfColors );
#endif
			meshBuilder.AdvanceVertex();
			
			meshBuilder.Position3fv( pTriangleFanPoints[k] );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			meshBuilder.Color3fv( fColors[i] );
#endif
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3fv( pTriangleFanPoints[k+1] );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			meshBuilder.Color3fv( fColors[i] );
#endif
			meshBuilder.AdvanceVertex();
		}
	}

	meshBuilder.End();
	pMesh->Draw();
	pRenderContext->Flush( false );
}


//-----------------------------------------------------------------------------
// Unified bit of draw code for opaque and translucent renderables
//-----------------------------------------------------------------------------
static inline void DrawRenderable( IClientRenderable *pEnt, int flags, const RenderableInstance_t &instance )
{
	Assert( view->GetCurrentlyDrawingEntity() == NULL );
	view->SetCurrentlyDrawingEntity( pEnt->GetIClientUnknown()->GetBaseEntity() );
	pEnt->DrawModel( flags, instance );
	view->SetCurrentlyDrawingEntity( NULL );
}

//-----------------------------------------------------------------------------
// Draws all opaque renderables in leaves that were rendered
//-----------------------------------------------------------------------------
static inline void DrawOpaqueRenderable( IClientRenderable *pEnt, bool bTwoPass, bool bShadowDepth )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	float color[3];

	Assert( !IsSplitScreenSupported() || pEnt->ShouldDrawForSplitScreenUser( GET_ACTIVE_SPLITSCREEN_SLOT() ) );
	Assert( (pEnt->GetIClientUnknown() == NULL) || (pEnt->GetIClientUnknown()->GetIClientEntity() == NULL) || (pEnt->GetIClientUnknown()->GetIClientEntity()->IsBlurred() == false) );

	int flags = STUDIO_RENDER;
	if ( bTwoPass )
	{
		flags |= STUDIO_TWOPASS;
	}

	if ( bShadowDepth )
	{
		flags |= STUDIO_SHADOWDEPTHTEXTURE;
	}
	else
	{
		pEnt->GetColorModulation( color );
		render->SetColorModulation(	color );
	}
	
	RenderableInstance_t instance;
	instance.m_nAlpha = 255;
	DrawRenderable( pEnt, flags, instance );
}

//-------------------------------------


static void SetupBonesOnBaseAnimating( C_BaseAnimating *&pBaseAnimating )
{
	pBaseAnimating->SetupBones( NULL, -1, -1, gpGlobals->curtime );
}


#ifdef TERROR
// Original CS:GO control and default.
static ConVar cl_brushfastpath( "cl_brushfastpath", "1", FCVAR_CHEAT );

static bool TerrorBrushBatchEligible( CClientRenderablesList::CEntry *pEntry )
{
    if ( !pEntry || !pEntry->m_pRenderable || pEntry->m_TwoPass ||
         pEntry->m_InstanceData.m_nAlpha != 255 )
        return false;
    IClientRenderable *pRenderable = pEntry->m_pRenderable;
    IClientUnknown *pUnknown = pRenderable->GetIClientUnknown();
    C_BaseEntity *pEntity = pUnknown ? pUnknown->GetBaseEntity() : NULL;
    return pEntity && pRenderable == pEntity->GetClientRenderable() &&
        pEntity->CanUseTerrorBrushBatch();
}

static void DrawTerrorBrushBatch( int nCount, CClientRenderablesList::CEntry **ppEntries )
{
    // Match CModelRenderSystem::DrawBrushModels debug semantics.
    static ConVarRef skipFastPath( "cl_skipfastpath" );
    if ( skipFastPath.IsValid() && skipFastPath.GetBool() )
        return;

    CMatRenderContextPtr context( materials );
    CMatRenderDataReference lock( context );
    CMatRenderData< BrushArrayInstanceData_t > instances( context, nCount );
    CMatRenderData< matrix3x4a_t > matrices( context, nCount );
    if ( !instances.IsValid() || !matrices.IsValid() )
    {
        for ( int i = 0; i < nCount; ++i )
            DrawOpaqueRenderable( ppEntries[i]->m_pRenderable, false, false );
        return;
    }
    float white[3] = { 1.0f, 1.0f, 1.0f };
    render->SetColorModulation( white );
    render->SetBlend( 1.0f );
    for ( int i = 0; i < nCount; ++i )
    {
        IClientRenderable *pRenderable = ppEntries[i]->m_pRenderable;
        C_BaseEntity *pEntity = pRenderable->GetIClientUnknown()->GetBaseEntity();
        AngleMatrix( pEntity->GetAbsAngles(), pEntity->GetAbsOrigin(), matrices[i] );
        instances[i].m_pBrushToWorld = &matrices[i];
        instances[i].m_pBrushModel = pRenderable->GetModel();
        instances[i].m_DiffuseModulation.Init( 1, 1, 1, 1 );
        instances[i].m_pStencilState = NULL;
    }
    render->DrawBrushModelArray( context, nCount, instances.Base(), STUDIO_RENDER | STUDIO_TWOPASS );
}
#endif

static void DrawOpaqueRenderables_DrawBrushModels( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
#ifdef TERROR
    static ConVarRef drawBrushModels( "r_drawbrushmodels" );
    if ( cl_brushfastpath.GetBool() && !bShadowDepth && !ToolsEnabled() &&
         drawBrushModels.IsValid() && drawBrushModels.GetInt() == 1 )
    {
        // Only consecutive eligible entities are reordered. Keep all complex
        // and special renderables on the existing draw path.
        const int maxBatch = 128;
        for ( int i = 0; i < nCount; )
        {
            int count = 0;
            while ( i + count < nCount && count < maxBatch &&
                    TerrorBrushBatchEligible( ppEntities[i + count] ) )
                ++count;
            if ( count >= 2 )
            {
                DrawTerrorBrushBatch( count, ppEntities + i );
                i += count;
            }
            else
            {
                DrawOpaqueRenderable( ppEntities[i]->m_pRenderable, false, false );
                ++i;
            }
        }
        return;
    }
#endif
	for( int i = 0; i < nCount; ++i )
	{
		Assert( !ppEntities[i]->m_TwoPass );
		DrawOpaqueRenderable( ppEntities[i]->m_pRenderable, false, bShadowDepth );
	}
}

static void DrawOpaqueRenderables_DrawStaticProps( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	if ( nCount == 0 )
		return;

	float one[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	render->SetColorModulation(	one );
	render->SetBlend( 1.0f );
	
	const int MAX_STATICS_PER_BATCH = 512;
	IClientRenderable *pStatics[ MAX_STATICS_PER_BATCH ];
	RenderableInstance_t pInstances[ MAX_STATICS_PER_BATCH ];
	
	int numScheduled = 0, numAvailable = MAX_STATICS_PER_BATCH;

	for( int i = 0; i < nCount; ++i )
	{
		CClientRenderablesList::CEntry *itEntity = ppEntities[i];
		if ( itEntity->m_pRenderable )
			NULL;
		else
			continue;

		pInstances[ numScheduled ] = itEntity->m_InstanceData;
		pStatics[ numScheduled ++ ] = itEntity->m_pRenderable;
		if ( -- numAvailable > 0 )
			continue; // place a hint for compiler to predict more common case in the loop
		
		staticpropmgr->DrawStaticProps( pStatics, pInstances, numScheduled, bShadowDepth, vcollide_wireframe.GetBool() );
		numScheduled = 0;
		numAvailable = MAX_STATICS_PER_BATCH;
	}
	
	if ( numScheduled )
		staticpropmgr->DrawStaticProps( pStatics, pInstances, numScheduled, bShadowDepth, vcollide_wireframe.GetBool() );
}

static void DrawOpaqueRenderables_Range( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	for ( int i = 0; i < nCount; ++i )
	{
		CClientRenderablesList::CEntry *itEntity = ppEntities[i]; 
		if ( itEntity->m_pRenderable )
		{
			DrawOpaqueRenderable( itEntity->m_pRenderable, ( itEntity->m_TwoPass != 0 ), bShadowDepth );
		}
	}
}

ConVar cl_modelfastpath( "cl_modelfastpath", "1" );
ConVar cl_skipslowpath( "cl_skipslowpath", "0", FCVAR_CHEAT, "Set to 1 to skip any models that don't go through the model fast path" );
extern ConVar r_drawothermodels;
static void	DrawOpaqueRenderables_ModelRenderables( int nCount, ModelRenderSystemData_t* pModelRenderables, bool bShadowDepth )
{
	g_pModelRenderSystem->DrawModels( pModelRenderables, nCount, bShadowDepth ? MODEL_RENDER_MODE_SHADOW_DEPTH : MODEL_RENDER_MODE_NORMAL );
}

static void	DrawOpaqueRenderables_NPCs( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	DrawOpaqueRenderables_Range( nCount, ppEntities, bShadowDepth );
}

void CRendering3dView::DrawOpaqueRenderables( bool bShadowDepth )
{
	VPROF("CViewRender::DrawOpaqueRenderables" );

	if( !r_drawopaquerenderables.GetBool() )
		return;

	if( !m_pMainView->ShouldDrawEntities() )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	MDLCACHE_CRITICAL_SECTION();

	render->SetBlend( 1 );

	//
	// Prepare to iterate over all leaves that were visible, and draw opaque things in them.	
	//
	RopeManager()->ResetRenderCache();
	g_pParticleSystemMgr->ResetRenderCache();

	// Categorize models by type
	int nOpaqueRenderableCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_OPAQUE];
	CUtlVector< CClientRenderablesList::CEntry* > brushModels( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CUtlVector< CClientRenderablesList::CEntry* > staticProps( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CUtlVector< CClientRenderablesList::CEntry* > otherRenderables( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CClientRenderablesList::CEntry *pOpaqueList = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_OPAQUE];
	for ( int i = 0; i < nOpaqueRenderableCount; ++i )
	{
		switch( pOpaqueList[i].m_nModelType )
		{
		case RENDERABLE_MODEL_BRUSH:		brushModels.AddToTail( &pOpaqueList[i] ); break; 
		case RENDERABLE_MODEL_STATIC_PROP:	staticProps.AddToTail( &pOpaqueList[i] ); break; 
		default:							otherRenderables.AddToTail( &pOpaqueList[i] ); break; 
		}
	}

	//
	// First do the brush models
	//
	DrawOpaqueRenderables_DrawBrushModels( brushModels.Count(), brushModels.Base(), bShadowDepth );

	// Move all static props to modelrendersystem
	bool bUseFastPath = ( cl_modelfastpath.GetInt() != 0 );

	//
	// Sort everything that's not a static prop
	//
	int nStaticPropCount = staticProps.Count();
	int numOpaqueEnts = otherRenderables.Count();
	CUtlVector< CClientRenderablesList::CEntry* > arrRenderEntsNpcsFirst( (CClientRenderablesList::CEntry **)stackalloc( numOpaqueEnts * sizeof( CClientRenderablesList::CEntry ) ), numOpaqueEnts );
	CUtlVector< ModelRenderSystemData_t > arrModelRenderables( (ModelRenderSystemData_t *)stackalloc( ( numOpaqueEnts + nStaticPropCount ) * sizeof( ModelRenderSystemData_t ) ), numOpaqueEnts + nStaticPropCount );

	// Queue up RENDER_GROUP_OPAQUE_ENTITY entities to be rendered later.
	CClientRenderablesList::CEntry *itEntity;
	if( r_drawothermodels.GetBool() )
	{
		for ( int i = 0; i < numOpaqueEnts; ++i )
		{
			itEntity = otherRenderables[i];
			if ( !itEntity->m_pRenderable )
				continue;

			IClientUnknown *pUnknown = itEntity->m_pRenderable->GetIClientUnknown();
			IClientModelRenderable *pModelRenderable = itEntity->m_pRenderable->GetClientModelRenderable();
			C_BaseEntity *pEntity = pUnknown->GetBaseEntity();

			// FIXME: Strangely, some static props are in the non-static prop bucket
			// which is what the last case in this if statement is for
			if ( bUseFastPath && pModelRenderable )
			{
				ModelRenderSystemData_t data;
				data.m_pRenderable = itEntity->m_pRenderable;
				data.m_pModelRenderable = pModelRenderable;
				data.m_InstanceData = itEntity->m_InstanceData;
				arrModelRenderables.AddToTail( data );
				otherRenderables.FastRemove( i );
				--i; --numOpaqueEnts;
				continue;
			}

			if ( !pEntity )
				continue;

			if ( pEntity->IsNPC() )
			{
				arrRenderEntsNpcsFirst.AddToTail( itEntity );
				otherRenderables.FastRemove( i );
				--i; --numOpaqueEnts;
				continue;
			}
		}
	}

	// Queue up the static props to be rendered later.
	if ( !vcollide_wireframe.GetBool() || !g_pPhysics2 )
	{
		for ( int i = 0; i < nStaticPropCount; ++i )
		{
			itEntity = staticProps[i];
			if ( !itEntity->m_pRenderable )
				continue;

			IClientUnknown *pUnknown = itEntity->m_pRenderable->GetIClientUnknown();
			IClientModelRenderable *pModelRenderable = itEntity->m_pRenderable->GetClientModelRenderable();
			if ( !bUseFastPath || !pModelRenderable )
				continue;

			ModelRenderSystemData_t data;
			data.m_pRenderable = itEntity->m_pRenderable;
			data.m_pModelRenderable = pModelRenderable;
			data.m_InstanceData = itEntity->m_InstanceData;
			arrModelRenderables.AddToTail( data );

			staticProps.FastRemove( i );
			--i; --nStaticPropCount;
		}
	}

	//
	// Draw model renderables now (ie. models that use the fast path)
	//					 
	DrawOpaqueRenderables_ModelRenderables( arrModelRenderables.Count(), arrModelRenderables.Base(), bShadowDepth );

	// Turn off z pass here. Don't want non-fastpath models with potentially large dynamic VB requirements overwrite
	// stuff in the dynamic VB ringbuffer. We're calling End360ZPass again in DrawExecute, but that's not a problem.
	// Begin360ZPass/End360ZPass don't have to be matched exactly.
	End360ZPass();

	//
	// Draw static props + opaque entities that aren't using the fast path.
	//
	DrawOpaqueRenderables_Range( otherRenderables.Count(), otherRenderables.Base(), bShadowDepth );
	DrawOpaqueRenderables_DrawStaticProps( staticProps.Count(), staticProps.Base(), bShadowDepth );

	//
	// Draw NPCs now
	//
	DrawOpaqueRenderables_NPCs( arrRenderEntsNpcsFirst.Count(), arrRenderEntsNpcsFirst.Base(), bShadowDepth );

	//
	// Ropes and particles
	//
#ifdef TERROR
	if ( !m_bCSMView || ( cl_csm_rope_shadows.GetBool() && cl_csm_shadows.GetBool() ) )
#endif
		RopeManager()->DrawRenderCache( bShadowDepth );
	g_pParticleSystemMgr->DrawRenderCache( pRenderContext, bShadowDepth );
}


//-----------------------------------------------------------------------------
// Renders all translucent world + detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentWorldInLeaves( bool bShadowDepth )
{
	if ( bShadowDepth )
		return;
	EnsureWorldListReady();

	CMatRenderContextPtr pRenderContext( materials );
	VPROF_BUDGET( "CViewRender::DrawTranslucentWorldInLeaves", VPROF_BUDGETGROUP_WORLD_RENDERING );
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;
	CUtlVectorFixedGrowable<int, 32> transSortIndexList;
	for( int iCurLeafIndex = info.m_LeafCount - 1; iCurLeafIndex >= 0; iCurLeafIndex-- )
	{
		if ( info.m_pLeafDataList[iCurLeafIndex].translucentSurfaceCount )
		{
			int nActualLeafIndex = info.m_pOriginalLeafIndex ? info.m_pOriginalLeafIndex[ iCurLeafIndex ] : iCurLeafIndex;
			Assert( nActualLeafIndex != INVALID_LEAF_INDEX );
			transSortIndexList.AddToTail(nActualLeafIndex);
		}
	}
	if ( transSortIndexList.Count() )
	{
		// Now draw the surfaces in this leaf
		render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), m_DrawFlags );
	}
}


//-----------------------------------------------------------------------------
// Renders all translucent world + detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentWorldAndDetailPropsInLeaves( int iCurLeafIndex, int iFinalLeafIndex, int nEngineDrawFlags, int &nDetailLeafCount, LeafIndex_t* pDetailLeafList, bool bShadowDepth )
{
	if ( bShadowDepth )
		return;
	EnsureWorldListReady();

	CMatRenderContextPtr pRenderContext( materials );
	CUtlVectorFixedGrowable<int, 32> transSortIndexList;
	VPROF_BUDGET( "CViewRender::DrawTranslucentWorldAndDetailPropsInLeaves", VPROF_BUDGETGROUP_WORLD_RENDERING );
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;
	for( ; iCurLeafIndex >= iFinalLeafIndex; iCurLeafIndex-- )
	{
		if ( info.m_pLeafDataList[iCurLeafIndex].translucentSurfaceCount )
		{
			int nActualLeafIndex = info.m_pOriginalLeafIndex ? info.m_pOriginalLeafIndex[ iCurLeafIndex ] : iCurLeafIndex;
			Assert( nActualLeafIndex != INVALID_LEAF_INDEX );
			// First draw any queued-up detail props from previously visited leaves
			if ( nDetailLeafCount )
			{
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );
				nDetailLeafCount = 0;
			}
			transSortIndexList.AddToTail(nActualLeafIndex);
		}

		// Queue up detail props that existed in this leaf
		if ( ClientLeafSystem()->ShouldDrawDetailObjectsInLeaf( info.m_pLeafDataList[iCurLeafIndex].leafIndex, m_pMainView->BuildWorldListsNumber() ) )
		{
			if ( transSortIndexList.Count() )
			{
				// Now draw the surfaces in this leaf
				render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), nEngineDrawFlags );
			}
			pDetailLeafList[nDetailLeafCount] = info.m_pLeafDataList[iCurLeafIndex].leafIndex;
			++nDetailLeafCount;
		}
	}
	if ( transSortIndexList.Count() )
	{
		// Now draw the surfaces in this leaf
		render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), nEngineDrawFlags );
	}
}

//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list
//-----------------------------------------------------------------------------
static inline void DrawTranslucentRenderable( IClientRenderable *pEnt, const RenderableInstance_t &instance, bool twoPass, bool bShadowDepth )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	Assert( !IsSplitScreenSupported() || pEnt->ShouldDrawForSplitScreenUser( GET_ACTIVE_SPLITSCREEN_SLOT() ) );

	// Renderable list building should already have caught this
	Assert( instance.m_nAlpha > 0 );

	// Determine blending amount and tell engine
	float blend = (float)( instance.m_nAlpha / 255.0f );

	// Tell engine
	render->SetBlend( blend );

	float color[3];
	pEnt->GetColorModulation( color );
	render->SetColorModulation(	color );

	int flags = STUDIO_RENDER | STUDIO_TRANSPARENCY;
	if ( twoPass )
		flags |= STUDIO_TWOPASS;

	if ( bShadowDepth )
		flags |= STUDIO_SHADOWDEPTHTEXTURE;

	DrawRenderable( pEnt, flags, instance );
}


//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentRenderablesNoWorld( bool bInSkybox )
{
	VPROF( "CViewRender::DrawTranslucentRenderablesNoWorld" );

	if ( !m_pMainView->ShouldDrawEntities() || !r_drawtranslucentrenderables.GetBool() )
		return;

	// Draw the particle singletons.
	DrawParticleSingletons( bInSkybox );

	bool bShadowDepth = (m_DrawFlags & DF_SHADOW_DEPTH_MAP ) != 0;

	CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
	int iCurTranslucentEntity = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT] - 1;

	while( iCurTranslucentEntity >= 0 )
	{
		IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;
		int nRenderFlags = pRenderable->GetRenderFlags();
		
		if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
		}

		if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
		{
			UpdateScreenEffectTexture();
		}

		DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData, 
			pEntities[iCurTranslucentEntity].m_TwoPass != 0, bShadowDepth );
		--iCurTranslucentEntity;
	}

	// Reset the blend state.
	render->SetBlend( 1 );
}


//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list that ignore the Z buffer
//-----------------------------------------------------------------------------
void CRendering3dView::DrawNoZBufferTranslucentRenderables( void )
{
	VPROF( "CViewRender::DrawNoZBufferTranslucentRenderables" );

	if ( !m_pMainView->ShouldDrawEntities() || !r_drawtranslucentrenderables.GetBool() )
		return;

	bool bShadowDepth = (m_DrawFlags & DF_SHADOW_DEPTH_MAP ) != 0;

	// FIXME: This ignores Z. We don't need to sort it at all? Not sure about refraction here...
	// Could use fast path
	CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT_IGNOREZ];
	int iCurTranslucentEntity = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT_IGNOREZ] - 1;

	while( iCurTranslucentEntity >= 0 )
	{
		IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;
		int nRenderFlags = pRenderable->GetRenderFlags();
		if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
		}

		if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
		{
			UpdateScreenEffectTexture();
		}

		DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
			pEntities[iCurTranslucentEntity].m_TwoPass != 0, bShadowDepth );
		--iCurTranslucentEntity;
	}

	// Reset the blend state.
	render->SetBlend( 1 );
}


static ConVar r_unlimitedrefract( "r_unlimitedrefract", "0" );

static void UpdateNecessaryRenderTargets( int nRenderFlags )
{
	if ( nRenderFlags )
	{
		CMatRenderContextPtr pRenderContext( materials );
		ITexture *rt = pRenderContext->GetRenderTarget();

		// supress refract update
		if (
			( nRenderFlags & ERENDERFLAGS_REFRACT_ONLY_ONCE_PER_FRAME ) &&
			( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB ) &&
			( gpGlobals->framecount == g_viewscene_refractUpdateFrame ) &&
			( r_unlimitedrefract.GetInt() == 0 ) )
		{
			nRenderFlags &= ~( ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB );
		}
		if ( rt )
		{
			if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
			{
				UpdateScreenEffectTexture( 0, 0, 0, rt->GetActualWidth(), rt->GetActualHeight(), true );
			}
			else if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
			{
				UpdateRefractTexture(0, 0, rt->GetActualWidth(), rt->GetActualHeight());
			}
		}
		else
		{
			if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
			{
				UpdateRefractTexture();
			}
		}

		pRenderContext.SafeRelease();
	}
}

//-----------------------------------------------------------------------------
// Renders all translucent world, entities, and detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
ConVar cl_tlucfastpath( "cl_tlucfastpath", "1" );
extern ConVar cl_colorfastpath;

void CRendering3dView::DrawTranslucentRenderables( bool bInSkybox, bool bShadowDepth )
{
	EnsureWorldListReady();
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;

#ifdef PORTAL //if we're in the portal mod, we need to make a detour so we can render portal views using stencil areas
	if( ShouldDrawPortals() ) //no recursive stencil views during skybox rendering (although we might be drawing a skybox while already in a recursive stencil view)
	{
		int iDrawFlagsBackup = m_DrawFlags;

		if( g_pPortalRender->DrawPortalsUsingStencils( (CViewRender *)m_pMainView ) )// @MULTICORE (toml 8/10/2006): remove this hack cast
		{
			m_DrawFlags = iDrawFlagsBackup;

			//reset visibility
			unsigned int iVisFlags = 0;
			m_pMainView->SetupVis( *this, iVisFlags, m_pCustomVisibility );		

			//recreate drawlists (since I can't find an easy way to backup the originals)
			{
				SafeRelease( m_pWorldRenderList );
				SafeRelease( m_pWorldListInfo );
				BuildWorldRenderLists( ((m_DrawFlags & DF_DRAW_ENTITITES) != 0), m_pCustomVisibility ? m_pCustomVisibility->m_iForceViewLeaf : -1, false );
				EnsureWorldListReady();

				AssertMsg( m_DrawFlags & DF_DRAW_ENTITITES, "It shouldn't be possible to get here if this wasn't set, needs special case investigation" );
			}

			if( r_depthoverlay.GetBool() )
			{
				CMatRenderContextPtr pRenderContext( materials );
				ITexture *pDepthTex = GetFullFrameDepthTexture();

				if ( pDepthTex )
				{
					IMaterial *pMaterial = materials->FindMaterial( "debug/showz", TEXTURE_GROUP_OTHER, true );
					IMaterialVar *BaseTextureVar = pMaterial->FindVar( "$basetexture", NULL, false );
					IMaterialVar *pDepthInAlpha = NULL;
					if( IsPC() )
					{
						pDepthInAlpha = pMaterial->FindVar( "$ALPHADEPTH", NULL, false );
						pDepthInAlpha->SetIntValue( 1 );
					}

					BaseTextureVar->SetTextureValue( pDepthTex );

					pRenderContext->OverrideDepthEnable( true, false ); //don't write to depth, or else we'll never see translucents
					pRenderContext->DrawScreenSpaceQuad( pMaterial );
					pRenderContext->OverrideDepthEnable( false, true );
				}
			}
		}
		else
		{
			//done recursing in, time to go back out and do translucents
			CMatRenderContextPtr pRenderContext( materials );		

			UpdateFullScreenDepthTexture();
		}
	}
#else
	{
		//opaques generally write depth, and translucents generally don't.
		//So immediately after opaques are done is the best time to snap off the depth buffer to a texture.
		switch ( g_CurrentViewID )
		{				 
		case VIEW_MAIN:
#ifdef _X360
		case VIEW_INTRO_CAMERA:
		case VIEW_INTRO_PLAYER:
#endif
			UpdateFullScreenDepthTexture();
			break;

		default:
			materials->GetRenderContext()->SetFullScreenDepthTextureValidityFlag( false );
			break;
		}
	}
#endif

	if ( !r_drawtranslucentworld.GetBool() )
	{
		DrawTranslucentRenderablesNoWorld( bInSkybox );
		return;
	}

	VPROF( "CViewRender::DrawTranslucentRenderables" );
	int iPrevLeaf = info.m_LeafCount - 1;
	int nDetailLeafCount = 0;
	LeafIndex_t *pDetailLeafList = (LeafIndex_t*)stackalloc( info.m_LeafCount * sizeof(LeafIndex_t) );

// 	bool bDrawUnderWater = (nFlags & DF_RENDER_UNDERWATER) != 0;
// 	bool bDrawAboveWater = (nFlags & DF_RENDER_ABOVEWATER) != 0;
// 	bool bDrawWater = (nFlags & DF_RENDER_WATER) != 0;
// 	bool bClipSkybox = (nFlags & DF_CLIP_SKYBOX ) != 0;
	unsigned long nEngineDrawFlags = BuildEngineDrawWorldListFlags( m_DrawFlags & ~DF_DRAWSKYBOX );

	DetailObjectSystem()->BeginTranslucentDetailRendering();

	if ( m_pMainView->ShouldDrawEntities() && r_drawtranslucentrenderables.GetBool() )
	{
		MDLCACHE_CRITICAL_SECTION();
		// Draw the particle singletons.
		DrawParticleSingletons( bInSkybox );

		int nTranslucentRenderableCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT];
		CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
		int iCurTranslucentEntity = nTranslucentRenderableCount - 1;

		int *pFastPathIndex = (int*)stackalloc( nTranslucentRenderableCount * sizeof( int ) );
		CUtlVector< ModelRenderSystemData_t > fastPathData( (ModelRenderSystemData_t *)stackalloc( nTranslucentRenderableCount * sizeof( ModelRenderSystemData_t ) ), nTranslucentRenderableCount );
		TranslucentInstanceRenderData_t *pRenderData = (TranslucentInstanceRenderData_t*)stackalloc( nTranslucentRenderableCount * sizeof( TranslucentInstanceRenderData_t ) );
		TranslucentTempData_t tempData;
		tempData.m_pColorMeshHandles = ( DataCacheHandle_t * )stackalloc( nTranslucentRenderableCount * sizeof( DataCacheHandle_t ) );
		bool bDoFastPath = cl_tlucfastpath.GetBool();
		bool bColorizeFastPath = cl_colorfastpath.GetBool();
		IMaterial *pFastPathColorMaterial = g_pModelRenderSystem->GetFastPathColorMaterial();
		if ( bDoFastPath )
		{
			for ( int i = 0; i < nTranslucentRenderableCount; ++i )
			{
				Assert( pEntities[i].m_pRenderable );
				IClientRenderable *pRenderable = pEntities[i].m_pRenderable;
				IClientModelRenderable *pModelRenderable = pRenderable->GetClientModelRenderable();
				if ( pModelRenderable )
				{
					int j = fastPathData.AddToTail( );
					ModelRenderSystemData_t &data = fastPathData[j];
					data.m_pRenderable = pRenderable;
					data.m_pModelRenderable = pModelRenderable;
					data.m_InstanceData = pEntities[i].m_InstanceData;
					pFastPathIndex[i] = j;
				}
				else
				{
					pFastPathIndex[i] = -1;
				}
			}

			g_pModelRenderSystem->ComputeTranslucentRenderData( fastPathData.Base(), fastPathData.Count(), nTranslucentRenderableCount, pRenderData, &tempData );
		}

		bool bRenderingWaterRenderTargets = ( m_DrawFlags & ( DF_RENDER_REFRACTION | DF_RENDER_REFLECTION ) ) ? true : false;

		while( iCurTranslucentEntity >= 0 )
		{
			// Seek the current leaf up to our current translucent-entity leaf.
			int iThisLeaf = pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf;

			// First draw the translucent parts of the world up to and including those in this leaf
			DrawTranslucentWorldAndDetailPropsInLeaves( iPrevLeaf, iThisLeaf, nEngineDrawFlags, nDetailLeafCount, pDetailLeafList, bShadowDepth );

			// We're traversing the leaf list backwards to get the appropriate sort ordering (back to front)
			iPrevLeaf = iThisLeaf - 1;

			// Draw all the translucent entities with this leaf.			    
			int nLeaf = info.m_pLeafDataList[iThisLeaf].leafIndex;

			bool bDrawDetailProps = ClientLeafSystem()->ShouldDrawDetailObjectsInLeaf( nLeaf, m_pMainView->BuildWorldListsNumber() );
			if ( bDrawDetailProps )
			{
				// Draw detail props up to but not including this leaf
				Assert( nDetailLeafCount > 0 ); 
				--nDetailLeafCount;
				Assert( pDetailLeafList[nDetailLeafCount] == nLeaf );
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

				// Draw translucent renderables in the leaf interspersed with detail props
				for( ;pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf == iThisLeaf && iCurTranslucentEntity >= 0; --iCurTranslucentEntity )
				{
					IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;

					// Draw any detail props in this leaf that's farther than the entity
					const Vector &vecRenderOrigin = pRenderable->GetRenderOrigin();
					DetailObjectSystem()->RenderTranslucentDetailObjectsInLeaf( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nLeaf, &vecRenderOrigin );

					int nRenderFlags = pRenderable->GetRenderFlags();
					
					if ( ( nRenderFlags & ( ERENDERFLAGS_NEEDS_FULL_FB | ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB ) ) && !bShadowDepth )
					{
						if( bRenderingWaterRenderTargets )
						{
							continue;
						}

						UpdateNecessaryRenderTargets( nRenderFlags );
					}

					// Then draw the translucent renderable
					if ( bDoFastPath && pFastPathIndex[iCurTranslucentEntity] >= 0 )
					{
						if ( bColorizeFastPath )
						{
							g_pStudioRender->ForcedMaterialOverride( pFastPathColorMaterial );
						}
						TranslucentInstanceRenderData_t &renderData = pRenderData[ pFastPathIndex[iCurTranslucentEntity] ]; 
						if ( !renderData.m_pModelInfo )
						{
							continue; // there was an error with this model
						}
						int nDrawFlags = pEntities[iCurTranslucentEntity].m_TwoPass ? STUDIORENDER_DRAW_TRANSLUCENT_ONLY : STUDIORENDER_DRAW_ENTIRE_MODEL;
						g_pStudioRender->DrawModelArray( *renderData.m_pModelInfo, 1, renderData.m_pInstanceData, sizeof(StudioArrayInstanceData_t), nDrawFlags );
						g_pStudioRender->ForcedMaterialOverride( NULL );
					}
					else
					{
						DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
							(pEntities[iCurTranslucentEntity].m_TwoPass != 0), bShadowDepth );
					}
				}

				// Draw all remaining props in this leaf
				DetailObjectSystem()->RenderTranslucentDetailObjectsInLeaf( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nLeaf, NULL );
			}
			else
			{
				// Draw queued up detail props (we know that the list of detail leaves won't include this leaf, since ShouldDrawDetailObjectsInLeaf is false)
				// Therefore no fixup on nDetailLeafCount is required as in the above section
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

				for( ;pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf == iThisLeaf && iCurTranslucentEntity >= 0; --iCurTranslucentEntity )
				{
					IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;

					int nRenderFlags = pRenderable->GetRenderFlags();

					if ( ( nRenderFlags & ( ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB | ERENDERFLAGS_NEEDS_FULL_FB ) ) && !bShadowDepth )
					{
						if( bRenderingWaterRenderTargets )
						{
							continue;
						}
						UpdateNecessaryRenderTargets( nRenderFlags );
					}

					if ( bDoFastPath && pFastPathIndex[iCurTranslucentEntity] >= 0 )
					{
						if ( bColorizeFastPath )
						{
							g_pStudioRender->ForcedMaterialOverride( pFastPathColorMaterial );
						}
						TranslucentInstanceRenderData_t &renderData = pRenderData[ pFastPathIndex[iCurTranslucentEntity] ]; 
						if ( !renderData.m_pModelInfo )
						{
							continue; // there was an error with this model
						}
						int nDrawFlags = pEntities[iCurTranslucentEntity].m_TwoPass ? STUDIORENDER_DRAW_TRANSLUCENT_ONLY : STUDIORENDER_DRAW_ENTIRE_MODEL;
						g_pStudioRender->DrawModelArray( *renderData.m_pModelInfo, 1, renderData.m_pInstanceData, sizeof(StudioArrayInstanceData_t), nDrawFlags );
						g_pStudioRender->ForcedMaterialOverride( NULL );
					}
					else
					{
						DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
							(pEntities[iCurTranslucentEntity].m_TwoPass != 0), bShadowDepth );
					}
				}
			}

			nDetailLeafCount = 0;
		}

		if ( bDoFastPath )
		{
			g_pModelRenderSystem->CleanupTranslucentTempData( &tempData );
		}
	}

	// Draw the rest of the surfaces in world leaves
	DrawTranslucentWorldAndDetailPropsInLeaves( iPrevLeaf, 0, nEngineDrawFlags, nDetailLeafCount, pDetailLeafList, bShadowDepth );

	// Draw any queued-up detail props from previously visited leaves
	DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

	// Reset the blend state.
	render->SetBlend( 1 );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::EnableWorldFog( int nFogVolumeID )
{
	VPROF("CViewRender::EnableWorldFog");
	CMatRenderContextPtr pRenderContext( materials );

	fogparams_t *pFogParams = NULL;
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( pbp )
	{
		pFogParams = pbp->GetFogParams();
	}

	if ( nFogVolumeID != -1 )
	{
		render->SetFogVolumeState( nFogVolumeID, true );
	}

#ifdef TERROR
	Set2DSkyboxFogRenderingParameters( pRenderContext, pFogParams );
	// Use the camera, not the player hull (noclip, spectator, and split screen).
	if ( CurrentViewID() != VIEW_REFLECTION && CurrentViewID() != VIEW_REFRACTION &&
		ApplyDynamicUnderwaterFog( pRenderContext, origin, false ) )
		return;
#endif
	if( GetFogEnable( pFogParams ) )
	{
		float fogColor[3];
		GetFogColor( pFogParams, fogColor );
		pRenderContext->FogMode( MATERIAL_FOG_LINEAR );
		pRenderContext->FogColor3fv( fogColor );
		pRenderContext->FogStart( GetFogStart( pFogParams ) );
		pRenderContext->FogEnd( GetFogEnd( pFogParams ) );
		pRenderContext->FogMaxDensity( GetFogMaxDensity( pFogParams ) );
	}
	else
	{
		pRenderContext->FogMode( MATERIAL_FOG_NONE );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int CRendering3dView::GetDrawFlags()
{
	return m_DrawFlags;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::SetFogVolumeState( const VisibleFogVolumeInfo_t &fogInfo, bool bUseHeightFog )
{
	render->SetFogVolumeState( fogInfo.m_nVisibleFogVolume, bUseHeightFog );

#ifdef PORTAL

	//the idea behind fog shifting is this...
	//Normal fog simulates the effect of countless tiny particles between your viewpoint and whatever geometry is rendering.
	//But, when rendering to a portal view, there's a large space between the virtual camera and the portal exit surface.
	//This space isn't supposed to exist, and therefore has none of the tiny particles that make up fog.
	//So, we have to shift fog start/end out to align the distances with the portal exit surface instead of the virtual camera to eliminate fog simulation in the non-space
	if( g_pPortalRender->GetViewRecursionLevel() == 0 )
		return; //rendering one of the primary views, do nothing

	g_pPortalRender->ShiftFogForExitPortalView();

#endif //#ifdef PORTAL
}


//-----------------------------------------------------------------------------
// Standard 3d skybox view
//-----------------------------------------------------------------------------
SkyboxVisibility_t CSkyboxView::ComputeSkyboxVisibility()
{
	return engine->IsSkyboxVisibleFromPoint( origin );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CSkyboxView::GetSkyboxFogEnable()
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return false;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() )
	{
		if( fog_enableskybox.GetInt() )
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else
	{
		return !!local->m_skybox3d.fog.enable;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::Enable3dSkyboxFog( void )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
#ifdef TERROR
	CMatRenderContextPtr skyFogContext( materials );
	Set2DSkyboxFogRenderingParameters( skyFogContext, pbp ? pbp->GetFogParams() : NULL );
#endif
	if( !pbp )
	{
		return;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;
	
	CMatRenderContextPtr pRenderContext( materials );

	if( GetSkyboxFogEnable() )
	{
		float fogColor[3];
		GetSkyboxFogColor( fogColor );
		float scale = 1.0f;
		if ( local->m_skybox3d.scale > 0.0f )
		{
			scale = 1.0f / local->m_skybox3d.scale;
		}
		pRenderContext->FogMode( MATERIAL_FOG_LINEAR );
		pRenderContext->FogColor3fv( fogColor );
		pRenderContext->FogStart( GetSkyboxFogStart() * scale );
		pRenderContext->FogEnd( GetSkyboxFogEnd() * scale );
		pRenderContext->FogMaxDensity( GetSkyboxFogMaxDensity() );
	}
	else
	{
		pRenderContext->FogMode( MATERIAL_FOG_NONE );
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
sky3dparams_t *CSkyboxView::PreRender3dSkyboxWorld( SkyboxVisibility_t nSkyboxVisible )
{
	if ( ( nSkyboxVisible != SKYBOX_3DSKYBOX_VISIBLE ) && r_3dsky.GetInt() != 2 )
		return NULL;

	// render the 3D skybox
	if ( !r_3dsky.GetInt() )
		return NULL;

	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();

	// No local player object yet...
	if ( !pbp )
		return NULL;

	CPlayerLocalData* local = &pbp->m_Local;
	if ( local->m_skybox3d.area == 255 )
		return NULL;

	return &local->m_skybox3d;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
static float GetWorldFogEnd()
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	Assert( localPlayer );
	if ( localPlayer )
	{
		fogparams_t *pFogParams = localPlayer->GetFogParams();
		return GetFogEnd( pFogParams );
	}
	return 0.0f;
}

static ConVar r_clip3Dskyboxneartoworldfar( "r_clip3Dskyboxneartoworldfar", "-1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "-1: do whatever the sky_camera clip_3D_skybox_near_to_world_far says, 0: force no clip, 1: force clip" );
static ConVar r_clip3Dskyboxneartoworldfarfudge( "r_clip3Dskyboxneartoworldfarfudge", "0.0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "offset to pull the near clip plane in for the 3dskybox when using r_clip3Dskyboxneartoworldfar.  This ensures that there is some overlap between the 3dskybox and the world,  PROFIT!" );

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::DrawInternal( view_id_t iSkyBoxViewID, bool bInvokePreAndPostRender, ITexture *pRenderTarget )
{
	unsigned char **areabits = render->GetAreaBits();
	unsigned char *savebits;
	unsigned char tmpbits[ 32 ];
	savebits = *areabits;
	memset( tmpbits, 0, sizeof(tmpbits) );

	// set the sky area bit
	tmpbits[m_pSky3dParams->area>>3] |= 1 << (m_pSky3dParams->area&7);

	*areabits = tmpbits;

	// if you can get really close to the skybox geometry it's possible that you'll be able to clip into it
	// with this near plane.  If so, move it in a bit.  It's at 2.0 to give us more precision.  That means you 
	// need to keep the eye position at least 2 * scale away from the geometry in the skybox
	zNear = 2.0f;
	zFar = MAX_TRACE_LENGTH;

	// Tweak the zNear for the 3d skybox based on what the zFar is for the world so that we don't doubly render things that are both in the 3d skybox and the world.
	if ( m_pSky3dParams->scale > 0.0f )
	{
		bool bDoClip = m_pSky3dParams->bClip3DSkyBoxNearToWorldFar;
		// Override the map setting for whether or not to clip via r_clip3Dskyboxneartoworldfar
		switch( r_clip3Dskyboxneartoworldfar.GetInt() )
		{
		case 0:
			bDoClip = false;
			break;
		case 1:
			bDoClip = true;
			break;
		default:
			break;
		}
		if ( bDoClip )
		{
			float flWorldSpaceOffset = m_pSky3dParams->flClip3DSkyBoxNearToWorldFarOffset;
			flWorldSpaceOffset += r_clip3Dskyboxneartoworldfarfudge.GetFloat();
			// Use the far plane in the world to deduce a near plane in 3d skybox space.
			float flSkyboxZNearFromWorldFogZFar = ( 1.0f / m_pSky3dParams->scale ) * ( GetWorldFogEnd() + flWorldSpaceOffset );
			zNear = MAX( flSkyboxZNearFromWorldFogZFar, zNear );
		}
	}

#ifdef TERROR
	// Cloud altitudes and noise coordinates are defined in full-size map units.
	// Preserve this view's eye position before entering scaled 3D-sky space.
	const Vector skyWorldOrigin = origin;
#endif
	// scale origin by sky scale
	if ( m_pSky3dParams->scale > 0 )
	{
		float scale = 1.0f / m_pSky3dParams->scale;
		VectorScale( origin, scale, origin );
	}
	Enable3dSkyboxFog();
	VectorAdd( origin, m_pSky3dParams->origin, origin );

	// BUGBUG: Fix this!!!  We shouldn't need to call setup vis for the sky if we're connecting
	// the areas.  We'd have to mark all the clusters in the skybox area in the PVS of any 
	// cluster with sky.  Then we could just connect the areas to do our vis.
	//m_bOverrideVisOrigin could hose us here, so call direct
	render->ViewSetupVis( false, 1, &m_pSky3dParams->origin.Get() );
	CMatRenderContextPtr pViewRenderContext( materials );
	render->Push3DView( pViewRenderContext, (*this), m_ClearFlags, pRenderTarget, GetFrustum() );
	pViewRenderContext.SafeRelease();

	// Store off view origin and angles
	SetupCurrentView( origin, angles, iSkyBoxViewID );

#if defined( _X360 )
	CMatRenderContextPtr pRenderContext( materials );
	{
		PIXEVENT( pRenderContext, "PushGPR CSkyboxView::DrawInternal" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
	pRenderContext.SafeRelease();
#endif

	// Invoke pre-render methods
	if ( bInvokePreAndPostRender )
	{
		IGameSystem::PreRenderAllSystems();
	}

	render->BeginUpdateLightmaps();
	BuildWorldRenderLists( true, -1, true );
	BuildRenderableRenderLists( iSkyBoxViewID );
	render->EndUpdateLightmaps();


#ifdef TERROR
	DrawWorld( 0.0f, &skyWorldOrigin );
#else
	DrawWorld( 0.0f );
#endif

	// Iterate over all leaves and render objects in those leaves
	DrawOpaqueRenderables( false );

	// Iterate over all leaves and render objects in those leaves
	DrawTranslucentRenderables( true, false );
	DrawNoZBufferTranslucentRenderables();

	m_pMainView->DisableFog();

	CGlowOverlay::UpdateSkyOverlays( zFar, m_bCacheFullSceneState );

	PixelVisibility_EndCurrentView();

	// restore old area bits
	*areabits = savebits;

	// Invoke post-render methods
	if( bInvokePreAndPostRender )
	{
		IGameSystem::PostRenderAllSystems();
		FinishCurrentView();
	}

	// FIXME: Workaround to 3d skybox not depth-of-fielding properly. The real fix is for the 3d skybox dest alpha depth values
	// to be biased. Currently all I do is clear alpha to 1 after the 3D skybox path. This avoids the skybox being unblurred.
	if( IsDepthOfFieldEnabled() )
	{
		// draw a fullscreen quad setting destalpha to 1

		IMaterial *pMat = materials->FindMaterial( "dev/clearalpha", TEXTURE_GROUP_OTHER, true );
		if ( pMat != NULL )
		{
			int nWidth = 0;
			int nHeight = 0;
			int nDummy = 0;
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->GetViewport( nDummy, nDummy, nWidth, nHeight );

			pRenderContext->DrawScreenSpaceRectangle(
				pMat,
				0, 0, nWidth, nHeight,
				0, 0, nWidth-1, nHeight-1,
				nWidth, nHeight, NULL /*GetClientWorldEntity()->GetClientRenderable()*/ );
		}
	}

	pViewRenderContext.GetFrom( materials );
	render->PopView( pViewRenderContext, GetFrustum() );
	pViewRenderContext.SafeRelease();

#if defined( _X360 )
	pRenderContext.GetFrom( materials );
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CSkyboxView::Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible )
{
	BaseClass::Setup( view );

	// The skybox might not be visible from here
	*pSkyboxVisible = ComputeSkyboxVisibility();
	m_pSky3dParams = PreRender3dSkyboxWorld( *pSkyboxVisible );

	if ( !m_pSky3dParams )
	{
		return false;
	}

	// move in the near plane to account for smaller collision deltas in scaled skyboxes
	if ( m_pSky3dParams->scale > 1 )
	{
		// note: In testing it appears that we only need to move the near plane in a little bit to solve
		// the problems we have.  Clamp this to a scale of 4 so it is less likely to cause precision problems
		float flScale = clamp( m_pSky3dParams->scale.Get(), 1, 4 );
		zNear = view.zNear / flScale;
	}
	// At this point, we've cleared everything we need to clear
	// The next path will need to clear depth, though.
	m_ClearFlags = *pClearFlags;
	*pClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL | VIEW_CLEAR_FULL_TARGET );
	*pClearFlags |= VIEW_CLEAR_DEPTH; // Need to clear depth after rednering the skybox

	m_DrawFlags = DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_RENDER_WATER;
	if( r_skybox.GetBool() )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	return true;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::Draw()
{
	VPROF_BUDGET( "CViewRender::Draw3dSkyboxworld", "3D Skybox" );

	DrawInternal();
}


#ifdef PORTAL
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CPortalSkyboxView::Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget )
{
	if ( !BaseClass::Setup( view, pClearFlags, pSkyboxVisible ) )
		return false;

	m_pRenderTarget = pRenderTarget;
	return true;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
SkyboxVisibility_t CPortalSkyboxView::ComputeSkyboxVisibility()
{
	return g_pPortalRender->IsSkyboxVisibleFromExitPortal();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CPortalSkyboxView::Draw()
{
	AssertMsg( (g_pPortalRender->GetViewRecursionLevel() != 0) && g_pPortalRender->IsRenderingPortal(), "This is designed for through-portal views. Use the regular skybox drawing code for primary views" );

	VPROF_BUDGET( "CViewRender::Draw3dSkyboxworld_Portal", "3D Skybox (portal view)" );

	int iCurrentViewID = g_CurrentViewID;

	Frustum FrustumBackup;
	memcpy( FrustumBackup, GetFrustum(), sizeof( Frustum ) );

	CMatRenderContextPtr pRenderContext( materials );

	bool bClippingEnabled = pRenderContext->EnableClipping( false );

	//NOTE: doesn't magically map to VIEW_3DSKY at (0,0) like PORTAL_VIEWID maps to VIEW_MAIN
	view_id_t iSkyBoxViewID = (view_id_t)g_pPortalRender->GetCurrentSkyboxViewId();

	bool bInvokePreAndPostRender = ( g_pPortalRender->ShouldUseStencilsToRenderPortals() == false );

	DrawInternal( iSkyBoxViewID, bInvokePreAndPostRender, m_pRenderTarget );

	pRenderContext->ClearBuffersObeyStencil( false, true );

	pRenderContext->EnableClipping( bClippingEnabled );

	memcpy( GetFrustum(), FrustumBackup, sizeof( Frustum ) );
	render->OverrideViewFrustum( FrustumBackup );

	g_CurrentViewID = iCurrentViewID;
}
#endif // PORTAL



#ifdef PORTAL2
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CAperturePhotoView::Setup( C_BaseEntity *pTargetEntity, const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget )
{
	if( pTargetEntity == NULL )
		return false;

	IClientRenderable *pEntRenderable = pTargetEntity->GetClientRenderable();

	if( pEntRenderable == NULL )
		return false;

	m_pTargetEntity = pTargetEntity;

	VisibleFogVolumeInfo_t fogInfo;
	WaterRenderInfo_t waterInfo;

	memset( &fogInfo, 0, sizeof( VisibleFogVolumeInfo_t ) );
	memset( &waterInfo, 0, sizeof( WaterRenderInfo_t ) );
	waterInfo.m_bCheapWater = true;
	BaseClass::Setup( view, *pClearFlags, false, fogInfo, waterInfo, NULL );
	
	m_pRenderTarget = pRenderTarget;
	return true;
}

ConVar cl_camera_minimal_photos( "cl_camera_minimal_photos", "1", 0, "Draw just the targetted entity when taking a camera photo" );


void AddIClientRenderableToRenderList( IClientRenderable *pRenderable, CClientRenderablesList *pRenderablesList )
{
	CClientRenderablesList::CEntry renderableEntry;
	RenderGroup_t group = ClientLeafSystem()->GenerateRenderListEntry( pRenderable, renderableEntry );
	if( group == RENDER_GROUP_COUNT )
		return;

	for( int i = 0; i != pRenderablesList->m_RenderGroupCounts[group]; ++i )
	{
		if( pRenderablesList->m_RenderGroups[group][i].m_pRenderable == pRenderable )
			return; //already in the list
	}

	int iAddIndex = pRenderablesList->m_RenderGroupCounts[group];
	++pRenderablesList->m_RenderGroupCounts[group];
	pRenderablesList->m_RenderGroups[group][iAddIndex] = renderableEntry;
}

void GetAllChildRenderables( C_BaseEntity *pEntity, IClientRenderable **pKeepers, int &iKeepCount, int iKeepArraySize )
{
	IClientRenderable *pThisRenderable = pEntity->GetClientRenderable();
	
	//avoid duplicates and infinite recursion
	for( int i = 0; i != iKeepCount; ++i )
	{
		if( pThisRenderable == pKeepers[i] )
			return;
	}

	pKeepers[iKeepCount++] = pThisRenderable;

	if( pEntity->ParticleProp() )
	{
		iKeepCount += pEntity->ParticleProp()->GetAllParticleEffectRenderables( &pKeepers[iKeepCount], iKeepArraySize - iKeepCount );
	}
	if( pEntity->GetEffectEntity() != NULL )
	{
		GetAllChildRenderables( pEntity->GetEffectEntity(), pKeepers, iKeepCount, iKeepArraySize );
	}
	for( C_BaseEntity *pMoveChild = pEntity->FirstMoveChild(); pMoveChild != NULL; pMoveChild = pMoveChild->NextMovePeer() )
	{
		GetAllChildRenderables( pMoveChild, pKeepers, iKeepCount, iKeepArraySize );
	}
}

ConVar cl_blur_test( "cl_blur_test", "0", 0, "Blurs entities that have had their photo taken" );
ConVar cl_photo_disable_model_alpha_writes( "cl_photo_disable_model_alpha_writes", "1", FCVAR_ARCHIVE, "Disallows the target entity in photos from writing to the photo's alpha channel" );
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAperturePhotoView::Draw()
{
	CMatRenderContextPtr pRenderContext( materials );

	Vector vDiff = m_pTargetEntity->GetRenderOrigin() - origin;
	Vector vMins, vMaxs;
	m_pTargetEntity->GetRenderBounds( vMins, vMaxs );
	float fGoodDist = max((vMaxs - vMins).Length() * (1.5f/2.0f), 20.0f );
	float fLength = vDiff.Length();
	if( fLength > fGoodDist )
	{
		//move the camera closer for a better view
#if 1 //use camera forward as offset direction
		Vector vCameraForward;
		AngleVectors( angles, &vCameraForward );

		origin = m_pTargetEntity->WorldSpaceCenter() - (vCameraForward * fGoodDist); 
#else //use existing offset direction, but shorter
		origin = m_pTargetEntity->WorldSpaceCenter() - (vDiff * (fGoodDist / fLength));
#endif
		//Vector vCameraForward;
		//AngleVectors( angles, &vCameraForward );
		//origin += vCameraForward * ((fLength - fGoodDist) * vCameraForward.Dot( vDiff / fLength ));
	}

	render->Push3DView( pRenderContext, *this, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_STENCIL, m_pRenderTarget, GetFrustum() );
	SetupCurrentView( origin, angles, VIEW_MONITOR );


	MDLCACHE_CRITICAL_SECTION();

	bool bDrawEverything = !cl_camera_minimal_photos.GetBool();
	//Build the world list for now because I don't want to track down crash bugs and this doesn't happen often.
	BuildWorldRenderLists( true, -1, true, false ); // @MULTICORE (toml 8/9/2006): Portal problem, not sending custom vis down
	if( !bDrawEverything )
	{
		memset( m_pRenderablesList->m_RenderGroupCounts, 0, sizeof( m_pRenderablesList->m_RenderGroupCounts ) );
	}
	
	BuildRenderableRenderLists( CurrentViewID() );

	IClientRenderable *keepHandles[MAX_EDICTS];
	int iKeepChildren = 0;
	GetAllChildRenderables( m_pTargetEntity, keepHandles, iKeepChildren, MAX_EDICTS );

	//set the target entity as the only entity in the renderables list
	{
		if( !bDrawEverything )
			memset( m_pRenderablesList->m_RenderGroupCounts, 0, sizeof( m_pRenderablesList->m_RenderGroupCounts ) );

		for( int i = 0; i != iKeepChildren; ++i )
		{
			AddIClientRenderableToRenderList( keepHandles[i], m_pRenderablesList );
		}
	}

	engine->Sound_ExtraUpdate();	// Make sure sound doesn't stutter

	m_DrawFlags = m_pMainView->GetBaseDrawFlags() | DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;	// Don't draw water surface...

	IMaterial *pPhotoBackground = materials->FindMaterial( "photos/photo_background", TEXTURE_GROUP_CLIENT_EFFECTS, false );
	pRenderContext->DrawScreenSpaceQuad( pPhotoBackground );

	if( cl_photo_disable_model_alpha_writes.GetBool() )
		pRenderContext->OverrideAlphaWriteEnable( true, false );

	if( bDrawEverything )
		DrawWorld( 0.0f );

	DrawOpaqueRenderables( false );
	if( bDrawEverything )
	{
		DrawTranslucentRenderables( false, false );
	}
	else
	{
		DrawTranslucentRenderablesNoWorld( false );
	}

	if( cl_photo_disable_model_alpha_writes.GetBool() )
		pRenderContext->OverrideAlphaWriteEnable( false, false );

	IMaterial *pPhotoForeground = materials->FindMaterial( "photos/photo_foreground", TEXTURE_GROUP_CLIENT_EFFECTS, false );
	pRenderContext->DrawScreenSpaceQuad( pPhotoForeground );

	m_DrawFlags = 0;
	render->PopView( pRenderContext, GetFrustum() );

	if( cl_blur_test.GetBool() )
		m_pTargetEntity->SetBlurState( true );
}
#endif


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CShadowDepthView::Setup( const CViewSetup &shadowViewIn, ITexture *pRenderTarget, ITexture *pDepthTexture, bool bRenderViewModels )
{
	BaseClass::Setup( shadowViewIn );
	m_pRenderTarget = pRenderTarget;
	m_pDepthTexture = pDepthTexture;
	m_bRenderViewModels = bRenderViewModels;
}


bool DrawingShadowDepthView( void ) //for easy externing
{
	return (CurrentViewID() == VIEW_SHADOW_DEPTH_TEXTURE);
}
						  
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CShadowDepthView::Draw()
{
	VPROF_BUDGET( "CShadowDepthView::Draw", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );

	// Start view
	unsigned int visFlags;
	m_pMainView->SetupVis( (*this), visFlags );  // @MULTICORE (toml 8/9/2006): Portal problem, not sending custom vis down

	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->ClearColor3ub(0xFF, 0xFF, 0xFF);

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CShadowDepthView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 112 ); //almost all work is done in vertex shaders for depth rendering, max out their threads
	}
#endif

	pRenderContext.SafeRelease();

	pRenderContext.GetFrom( materials );
	if( IsPC() )
	{
		render->Push3DView( pRenderContext, (*this), VIEW_CLEAR_DEPTH, m_pRenderTarget, GetFrustum(), m_pDepthTexture );
	}
	else if( IsX360() )
	{
		//for the 360, the dummy render target has a separate depth buffer which we Resolve() from afterward
		render->Push3DView( pRenderContext, (*this), VIEW_CLEAR_DEPTH, m_pRenderTarget, GetFrustum() );
	}
	pRenderContext.SafeRelease();

	SetupCurrentView( origin, angles, VIEW_SHADOW_DEPTH_TEXTURE );

	MDLCACHE_CRITICAL_SECTION();

	{
		VPROF_BUDGET( "BuildWorldRenderLists", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
#ifdef TERROR
		if ( m_bCSMView )
		{
			render->DrawTopView( true );
			render->TopViewNoBackfaceCulling( true );
			render->TopViewNoVisCheck( true );
			render->TopViewBounds( Vector2D( -MAX_COORD_FLOAT, -MAX_COORD_FLOAT ),
			                       Vector2D( MAX_COORD_FLOAT, MAX_COORD_FLOAT ) );
			render->SetTopViewVolumeCuller( cl_csm_disable_culling.GetBool() ? NULL : m_pCSMVolumeCuller );
		}
#endif
		BuildWorldRenderLists( true, -1, !m_bCSMView, true );
#ifdef TERROR
		if ( m_bCSMView )
		{
			// Finish the queued world-list job before resetting the engine's top-view state.
			EnsureWorldListReady();
			render->SetTopViewVolumeCuller( NULL );
			render->TopViewNoBackfaceCulling( false );
			render->TopViewNoVisCheck( false );
			render->DrawTopView( false );
		}
#endif
	}

	{
		VPROF_BUDGET( "BuildRenderableRenderLists", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		BuildRenderableRenderLists( CurrentViewID() );
	}

	engine->Sound_ExtraUpdate();	// Make sure sound doesn't stutter

	m_DrawFlags = m_pMainView->GetBaseDrawFlags() | DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_SHADOW_DEPTH_MAP;	// Don't draw water surface...

	{
		VPROF_BUDGET( "DrawWorld", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
#ifdef TERROR
		if ( m_bCSMView )
			render->DrawTopView( true );
#endif
#ifdef TERROR
		if ( !m_bCSMView || ( cl_csm_shadows.GetBool() && cl_csm_world_shadows.GetBool() &&
			( !m_bRenderViewModels || cl_csm_world_shadows_in_viewmodelcascade.GetBool() ) ) )
#endif
			DrawWorld( 0.0f );
#ifdef TERROR
		if ( m_bCSMView )
			render->DrawTopView( false );
#endif
	}

	// Draw opaque and translucent renderables with appropriate override materials
	// OVERRIDE_DEPTH_WRITE is OK with a NULL material pointer
	modelrender->ForcedMaterialOverride( NULL, OVERRIDE_DEPTH_WRITE );	

	{
		VPROF_BUDGET( "DrawOpaqueRenderables", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		DrawOpaqueRenderables( true );
	}

#ifdef TERROR
	if ( m_bCSMView )
	{
		if ( m_bRenderViewModels && cl_csm_shadows.GetBool() )
			m_pMainView->DrawViewModelsShadowDepth();

	}
	// Depth passes do not need screen-effect copies or particle singletons.
	const bool bDrawTranslucentDepth = m_bCSMView ?
		( cl_csm_translucent_shadows.GetBool() && g_CascadeLightManager.GetCSMQualityMode() >= CSMQUALITY_MEDIUM ) :
		r_flashlightdepth_drawtranslucents.GetBool();
	if ( bDrawTranslucentDepth )
	{
		const int nCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT];
		CClientRenderablesList::CEntry *pEntries = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
		CUtlVector< ModelRenderSystemData_t > modelCasters;
		if ( m_bCSMView && cl_csm_translucent_shadows_using_opaque_path.GetBool() )
			modelCasters.EnsureCapacity( nCount );
		for ( int i = 0; i < nCount; ++i )
		{
			IClientRenderable *pRenderable = pEntries[i].m_pRenderable;
			if ( !pRenderable )
				continue;
			IClientModelRenderable *pModelRenderable = pRenderable->GetClientModelRenderable();
			if ( m_bCSMView && cl_csm_translucent_shadows_using_opaque_path.GetBool() &&
				cl_modelfastpath.GetBool() && pModelRenderable &&
				pEntries[i].m_nModelType != RENDERABLE_MODEL_BRUSH )
			{
				ModelRenderSystemData_t data;
				data.m_pRenderable = pRenderable;
				data.m_pModelRenderable = pModelRenderable;
				data.m_InstanceData = pEntries[i].m_InstanceData;
				modelCasters.AddToTail( data );
				continue;
			}
			DrawTranslucentRenderable( pRenderable, pEntries[i].m_InstanceData, pEntries[i].m_TwoPass != 0, true );
		}
		if ( modelCasters.Count() )
			g_pModelRenderSystem->DrawModels( modelCasters.Base(), modelCasters.Count(), MODEL_RENDER_MODE_CSM_TRANSLUCENT_DEPTH );
		render->SetBlend( 1 );
	}
#endif

	modelrender->ForcedMaterialOverride( 0 );

	m_DrawFlags = 0;

	pRenderContext.GetFrom( materials );

	if( IsX360() )
	{
		//Resolve() the depth texture here. Before the pop so the copy will recognize that the resolutions are the same
		pRenderContext->CopyRenderTargetToTextureEx( m_pDepthTexture, -1, NULL, NULL );
	}

	render->PopView( pRenderContext, GetFrustum() );

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CFreezeFrameView::Setup( const CViewSetup &shadowViewIn )
{
	BaseClass::Setup( shadowViewIn );

	MEM_ALLOC_CREDIT();
	VGui_GetTrueScreenSize( m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );
	VGui_GetPanelBounds( GET_ACTIVE_SPLITSCREEN_SLOT(), m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 2 ], m_nSubRect[ 3 ] );

	KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
#ifdef TERROR
	pVMTKeyValues->SetString( "$basetexture", IsX360() ? "_rt_FullFrameFB" : "_rt_FullScreen" );
#else
	pVMTKeyValues->SetString( "$basetexture", IsX360() ? "_rt_FullFrameFB1" : "_rt_FullScreen" );
#endif
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	m_pFreezeFrame.Init( "FreezeFrame_FullScreen", TEXTURE_GROUP_OTHER, pVMTKeyValues );
	m_pFreezeFrame->Refresh();

	m_TranslucentSingleColor.Init( "debug/debugtranslucentsinglecolor", TEXTURE_GROUP_OTHER );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFreezeFrameView::Draw( void )
{
	CMatRenderContextPtr pRenderContext( materials );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CFreezeFrameView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 16 ); //max out pixel shader threads
	}
#endif

	pRenderContext->DrawScreenSpaceRectangle( m_pFreezeFrame, x, y, width, height,
		m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 0 ] + m_nSubRect[ 2 ] - 1, m_nSubRect[ 1 ] + m_nSubRect[ 3 ] - 1, m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );

	//Fake a fade during freezeframe view.
	if ( g_flFreezeFlash[ m_nSlot ] >= gpGlobals->curtime && 
		engine->IsTakingScreenshot() == false )
	{
		// Overlay screen fade on entire screen
		IMaterial* pMaterial = m_TranslucentSingleColor;

		int iFadeAlpha = FREEZECAM_SNAPSHOT_FADE_SPEED * ( g_flFreezeFlash[ m_nSlot ] - gpGlobals->curtime );
		
		iFadeAlpha = MIN( iFadeAlpha, 255 );
		iFadeAlpha = MAX( 0, iFadeAlpha );
		
		pMaterial->AlphaModulate( iFadeAlpha * ( 1.0f / 255.0f ) );
		pMaterial->ColorModulate( 1.0f,	1.0f, 1.0f );
		pMaterial->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, true );

		pRenderContext->DrawScreenSpaceRectangle( pMaterial, x, y, width, height, m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 0 ] + m_nSubRect[ 2 ] - 1, m_nSubRect[ 1 ] + m_nSubRect[ 3 ] - 1, m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );
	}

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
bool CBaseWorldView::AdjustView( float waterHeight )
{
	if( m_DrawFlags & DF_RENDER_REFRACTION )
	{
		ITexture *pTexture = GetWaterRefractionTexture();

		// Use the aspect ratio of the main view! So, don't recompute it here
		x = y = 0;
		width = pTexture->GetActualWidth();
		height = pTexture->GetActualHeight();

		return true;
	}

	if( m_DrawFlags & DF_RENDER_REFLECTION )
	{
		ITexture *pTexture = GetWaterReflectionTexture();

		// Use the aspect ratio of the main view! So, don't recompute it here
		x = y = 0;
		width = pTexture->GetActualWidth();
		height = pTexture->GetActualHeight();
		angles[0] = -angles[0];
		angles[2] = -angles[2];
		origin[2] -= 2.0f * ( origin[2] - (waterHeight));
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
void CBaseWorldView::PushView( float waterHeight )
{
	float spread = 2.0f;
	if ( !( m_DrawFlags & DF_NO_WATER_PLANE_FUDGE ) )
	{
		if( m_DrawFlags & DF_FUDGE_UP )
		{
			waterHeight += spread;
		}
		else
		{
			waterHeight -= spread;
		}
	}

	MaterialHeightClipMode_t clipMode = MATERIAL_HEIGHTCLIPMODE_DISABLE;
	if ( ( m_DrawFlags & DF_CLIP_Z ) && mat_clipz.GetBool() )
	{
		if( m_DrawFlags & DF_CLIP_BELOW )
		{
			clipMode = MATERIAL_HEIGHTCLIPMODE_RENDER_ABOVE_HEIGHT;
		}
		else
		{
			clipMode = MATERIAL_HEIGHTCLIPMODE_RENDER_BELOW_HEIGHT;
		}
	}

	CMatRenderContextPtr pRenderContext( materials );

	if( m_DrawFlags & DF_RENDER_REFRACTION )
	{
		pRenderContext->SetFogZ( waterHeight );
		pRenderContext->SetHeightClipZ( waterHeight );
		pRenderContext->SetHeightClipMode( clipMode );

		// Have to re-set up the view since we reset the size
		render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterRefractionTexture(), GetFrustum() );

		return;
	}

	if( m_DrawFlags & DF_RENDER_REFLECTION )
	{
		ITexture *pTexture = GetWaterReflectionTexture();

		pRenderContext->SetFogZ( waterHeight );

		bool bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();
		if( bSoftwareUserClipPlane &&
#ifdef TERROR
            // Dynamic underwater reflections clip the opposite half-space.
            !( ( m_DrawFlags & DF_NO_WATER_PLANE_FUDGE ) && !( m_DrawFlags & DF_CLIP_BELOW ) ) &&
#endif
            ( origin[2] > waterHeight - r_eyewaterepsilon.GetFloat() ) )
		{
			waterHeight = origin[2] + r_eyewaterepsilon.GetFloat();
		}

		pRenderContext->SetHeightClipZ( waterHeight );
		pRenderContext->SetHeightClipMode( clipMode );

		render->Push3DView( pRenderContext, *this, m_ClearFlags, pTexture, GetFrustum() );

		SetLightmapScaleForWater();
		return;
	}

	if ( m_ClearFlags & ( VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_STENCIL ) )
	{
		if ( ( m_ClearFlags & VIEW_CLEAR_OBEY_STENCIL ) )
		{
			pRenderContext->ClearBuffersObeyStencil( ( m_ClearFlags & VIEW_CLEAR_COLOR ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_DEPTH ) ? true : false );
		}
		else
		{
			pRenderContext->ClearBuffers( ( m_ClearFlags & VIEW_CLEAR_COLOR ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_DEPTH ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_STENCIL ) ? true : false );
		}
	}

	pRenderContext->SetHeightClipMode( clipMode );
	if ( clipMode != MATERIAL_HEIGHTCLIPMODE_DISABLE )
	{   
		if ( m_flWaterFogFar > 0.0f )
		{
			// Adjust clip plane to make an underwater clip plane that clips everything beyond the full water fog range for perf.
			waterHeight -= m_flWaterFogFar;
		}
		pRenderContext->SetHeightClipZ( waterHeight );
	}
}


//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
void CBaseWorldView::PopView()
{
	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->SetHeightClipMode( MATERIAL_HEIGHTCLIPMODE_DISABLE );
	if( m_DrawFlags & (DF_RENDER_REFRACTION | DF_RENDER_REFLECTION) )
	{
		if ( IsX360() )
		{
			// these renders paths used their surfaces, so blit their results
			if ( m_DrawFlags & DF_RENDER_REFRACTION )
			{
				pRenderContext->CopyRenderTargetToTextureEx( GetWaterRefractionTexture(), NULL, NULL );
			}
			if ( m_DrawFlags & DF_RENDER_REFLECTION )
			{
				pRenderContext->CopyRenderTargetToTextureEx( GetWaterReflectionTexture(), NULL, NULL );
			}
		}

		render->PopView( pRenderContext, GetFrustum() );
		if (s_vSavedLinearLightMapScale.x>=0)
		{
			pRenderContext->SetToneMappingScaleLinear(s_vSavedLinearLightMapScale);
			s_vSavedLinearLightMapScale.x=-1;
		}
	}
}


//-----------------------------------------------------------------------------
// Draws the world + entities
//-----------------------------------------------------------------------------
void CBaseWorldView::DrawSetup( float waterHeight, int nSetupFlags, float waterZAdjust, int iForceViewLeaf )
{
	CMatRenderContextPtr pRenderContext( materials );
	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = VIEW_ILLEGAL;

	bool bViewChanged = AdjustView( waterHeight );

	if ( bViewChanged )
	{
		render->Push3DView( pRenderContext, *this, 0, NULL, GetFrustum() );
	}

	render->BeginUpdateLightmaps();

	bool bDrawEntities = ( nSetupFlags & DF_DRAW_ENTITITES ) != 0;
	bool bDrawReflection = ( nSetupFlags & DF_RENDER_REFLECTION ) != 0;
	BuildWorldRenderLists( bDrawEntities, iForceViewLeaf, true, false, bDrawReflection ? &waterHeight : NULL );

	PruneWorldListInfo();

	if ( bDrawEntities )
	{
		BuildRenderableRenderLists( savedViewID );
	}

	render->EndUpdateLightmaps();

	if ( bViewChanged )
	{
		render->PopView( pRenderContext, GetFrustum() );
	}

	g_CurrentViewID = savedViewID;
}

static ConVar r_drawunderwaterfogblocker( "r_drawunderwaterfogblocker", "1", FCVAR_DEVELOPMENTONLY );
// Draw a big quad at the far fog plane under water so that we don't have to worry about geometry getting clipped away at the far plane.
void CBaseWorldView::DrawWaterFogFarPlane( float flWaterFogEnd )
{
	if ( !r_drawunderwaterfogblocker.GetBool() )
	{
		return;
	}

#if 0
	// Need to draw the far plane of the frustum ending at the water fog end.
	// Compute view bases
	const Vector &vOrigin = CurrentViewOrigin();
	const Vector &vForward = CurrentViewForward();
	const Vector &vUp = CurrentViewUp();
	const Vector &vRight = CurrentViewRight();
#else
	// Compensate for the bull crap that is cylindrical fog.  Use the path above once it is gone.
	// Need to calculate a basis based on the view basis, but where up is 0, 0, 1.
	const Vector &vOrigin = CurrentViewOrigin();

	Vector vRight = CurrentViewRight();
	vRight.z = 0.0f;
	if ( vRight.IsZero() )
	{
		// avoid the case where we are looking straight up or down.
		return;
	}
	vRight.NormalizeInPlace();

	const Vector vUp( 0.0f, 0.0f, 1.0f );

	Vector vForward;
	CrossProduct( vUp, vRight, vForward );
	vForward.NormalizeInPlace();

	CrossProduct( vForward, vUp, vRight );
	vRight.NormalizeInPlace();
#endif

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( m_pMainView->GetBlackCheap() );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	float flScale = 2.0f;

	Vector pos;
	pos = vOrigin + ( vForward * flWaterFogEnd ) - ( vRight * flScale * flWaterFogEnd ) + ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) + ( vRight * flScale * flWaterFogEnd ) + ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) + ( vRight * flScale * flWaterFogEnd ) - ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) - ( vRight * flScale * flWaterFogEnd ) - ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();
	meshBuilder.End();

	pMesh->Draw();
}

#ifdef TERROR
// One warped lattice per view. Shared rows across detail bands avoid T junctions.
static ConVar cl_dynamic_water_quality( "cl_dynamic_water_quality", "1", FCVAR_ARCHIVE,
    "Dynamic water mesh: 0 low, 1 medium, 2 high. Does not affect movement.", true, 0, true, 2 );

// Read old archived configs without exposing a second independent setting.
CON_COMMAND_F( cl_t3_water_quality, "Legacy alias for cl_dynamic_water_quality.", FCVAR_HIDDEN )
{
    if ( args.ArgC() > 1 )
        cl_dynamic_water_quality.SetValue( atoi( args.Arg(1) ) );
    else
        Msg( "cl_dynamic_water_quality = %d\n", cl_dynamic_water_quality.GetInt() );
}

namespace
{
struct WaterSurfaceVertex
{
    Vector p, n;
    float u, v;
    color32 rgba;
    bool wet;
};

struct WaterBedCacheEntry
{
    int x, y;
    float base, bed;
    bool valid;
};

class CDynamicWaterRenderResources : public CAutoGameSystem
{
public:
    CDynamicWaterRenderResources() : CAutoGameSystem( "DynamicWaterRenderResources" ) {}
    CMaterialReference refract, beneath, foam, underwaterOptical;
    WaterBedCacheEntry cache[65536];

    void InitUnderwaterMaterial()
    {
        // Use the dedicated optical interface on PS 3.0 hardware. If shader
        // loading fails, the original Water material below remains available.
        if ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() >= 95 )
        {
            KeyValues *optics = new KeyValues( "DynamicWaterUnderwater" );
            optics->SetString( "$normalmap", "nature/water_frame01_normal" );
            optics->SetString( "$reflecttexture", "_rt_WaterReflection" );
            optics->SetString( "$refracttexture", "_rt_WaterRefraction" );
            underwaterOptical.Init( "__dynamic_water_optical_surface", optics );
            if ( underwaterOptical.IsValid() && underwaterOptical->IsErrorMaterial() )
                underwaterOptical.Shutdown();
        }
        // Clone the mounted retail VMT into a private runtime material.
        // Do not edit the VPK or affect normal BSP water using the original.
        KeyValues *kv = new KeyValues( "Water" );
        if ( kv->LoadFromFile( g_pFullFileSystem,
                "materials/lighthouse/water/water_estuary_beneath.vmt", "GAME" ) &&
            !Q_stricmp( kv->GetName(), "Water" ) )
        {
            // These are normalized screen UV offsets, not world distances.
            // Retail 1.0 is far too strong for our direct planar targets.
            kv->SetFloat( "$refractamount", 0.035f );
            kv->SetFloat( "$reflectamount", 0.025f );
            kv->SetString( "$refracttint", "[0.53 0.88 0.99]" );
            kv->SetString( "$reflecttint", "[0.34 0.65 0.82]" );
            kv->SetInt( "$abovewater", 0 );
            // Our pass supplies depth-dependent world fog independently.
            // Keep the native material's texture scrolling and WaterLOD proxies.
            beneath.Init( "__dynamic_water_underwater", kv );
            if ( beneath.IsValid() && !beneath->IsErrorMaterial() )
                return;
            beneath.Shutdown();
        }
        else
        {
            kv->deleteThis();
        }
        beneath.Init( "lighthouse/water/water_estuary_beneath", TEXTURE_GROUP_WORLD );
    }
    void LevelShutdownPostEntity() override
    {
        refract.Shutdown();
        beneath.Shutdown();
        foam.Shutdown();
        underwaterOptical.Shutdown();
        Q_memset( cache, 0, sizeof( cache ) );
    }
    float Bed( const Vector &p, float base, int &budget )
    {
        const int ix = (int)floorf( p.x / 32.0f ), iy = (int)floorf( p.y / 32.0f );
        WaterBedCacheEntry &e = cache[( (unsigned)ix * 73856093u ^ (unsigned)iy * 19349663u ) & 65535u];
        if ( e.valid && e.x == ix && e.y == iy && e.base == base )
            return e.bed;
        if ( budget <= 0 )
            return base - 512.0f;
        --budget;
        Vector start( ix * 32.0f + 16, iy * 32.0f + 16, base + 256 );
        trace_t hit;
        UTIL_TraceLine( start, start - Vector( 0, 0, 768 ), MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &hit );
        e.x = ix; e.y = iy; e.base = base; e.valid = true;
        e.bed = hit.startsolid ? base + 256 : hit.endpos.z;
        return e.bed;
    }
};
CDynamicWaterRenderResources s_DynamicWaterRender;

unsigned char WaterColorByte( float x )
{
    return (unsigned char)clamp( x, 0.0f, 255.0f );
}

void ShadeWaterSurfaceVertex( int body, WaterSurfaceVertex &v, const Vector &eye, const Vector &sun, float daylight, float base, int &budget, bool drawFoam )
{
    Vector velocity;
    float height;
    DynamicWaterTextureUV(body,v.p,v.u,v.v);
    v.wet = DynamicWaterSampleRenderSurface( body, v.p, gpGlobals->curtime, height, velocity, v.n );
    if ( v.wet ) v.p.z = height;
    if ( !v.wet )
    {
        v.n.Init( 0,0,1 );
        v.rgba.r = v.rgba.g = v.rgba.b = v.rgba.a = 0;
        return;
    }
    // Foam is never drawn from below. Skip all seabed traces and mask work.
    if ( !drawFoam )
    {
        v.rgba.r = v.rgba.g = v.rgba.b = 255;
        v.rgba.a = 0;
        return;
    }
    const float depth = v.p.z - s_DynamicWaterRender.Bed( v.p, base, budget );
    // Native Water owns optical shading; this mask only places the retail foam.
    float shore = depth >= -4.0f ? clamp( 1.0f - fabsf(depth) / 52.0f, 0.0f, 1.0f ) : 0.0f;
    float crest = clamp( (1.0f-v.n.z)*2.0f - 0.38f, 0.0f, 0.38f );
    float disturbed=DynamicWaterDisturbance(v.p,gpGlobals->curtime);
    float foam = clamp( shore*0.85f + crest + disturbed*.8f, 0.0f, 0.95f );
    float light = (0.38f + 0.62f * daylight) * (0.75f + 0.25f * MAX( 0.0f, DotProduct( sun, v.n ) ));
    v.rgba.r = WaterColorByte( (245.0f-50.f*disturbed) * light );
    v.rgba.g = WaterColorByte( (248.0f-65.f*disturbed) * light );
    v.rgba.b = WaterColorByte( (255.0f-105.f*disturbed) * light );
    v.rgba.a = WaterColorByte( 255.0f * foam );
}

void DrawWaterSurfacePass( IMatRenderContext *ctx, IMaterial *mat, const WaterSurfaceVertex *v, int count,
    const unsigned short *indices, int nIndices, bool foam, bool beneath )
{
    ctx->Bind( mat );
    // Generated geometry has no baked lightmap. Use the neutral page.
    ctx->BindLightmapPage( MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE );
    const VertexFormat_t fmt = mat->GetVertexFormat();
    IMesh *mesh = ctx->GetDynamicMesh( true );
    CMeshBuilder mb;
    mb.Begin( mesh, MATERIAL_TRIANGLES, count, nIndices );
    for ( int i = 0; i < count; ++i )
    {
        Vector p = v[i].p;
        if ( foam ) p.z += 0.2f;
        mb.Position3fv( p.Base() );
        Vector normal = beneath ? -v[i].n : v[i].n;
        if ( fmt & VERTEX_NORMAL )
            mb.Normal3fv( normal.Base() );
        if ( fmt & ( VERTEX_TANGENT_S | VERTEX_TANGENT_T ) )
        {
            Vector s( v[i].n.z, 0, -v[i].n.x ), t;
            VectorNormalize( s );
            CrossProduct( normal, s, t );
            if ( fmt & VERTEX_TANGENT_S ) mb.TangentS3fv( s.Base() );
            if ( fmt & VERTEX_TANGENT_T ) mb.TangentT3fv( t.Base() );
        }
        if ( fmt & VERTEX_COLOR )
        {
            const color32 &c = v[i].rgba;
            if ( foam ) mb.Color4ub( c.r, c.g, c.b, c.a );
            else mb.Color4ub( 255, 255, 255, 255 );
        }
        // Foam is independent of the Hammer projection for the normal map.
        if ( foam )
            mb.TexCoord2f( 0, (p.x + p.y * .37f) / 240.f, (p.y - p.x * .37f) / 240.f );
        else
            mb.TexCoord2f( 0, v[i].u, v[i].v );
        if ( TexCoordSize( 1, fmt ) >= 2 ) mb.TexCoord2f( 1, .5f, .5f );
        if ( TexCoordSize( 2, fmt ) >= 2 ) mb.TexCoord2f( 2, 0.f, 0.f );
        mb.AdvanceVertex();
    }
    for ( int i = 0; i < nIndices; i += 3 )
    {
        mb.FastIndex( indices[i] );
        mb.FastIndex( indices[i+(beneath ? 2 : 1)] );
        mb.FastIndex( indices[i+(beneath ? 1 : 2)] );
    }
    mb.End();
    mesh->Draw();
}
}

void DrawDynamicWater()
{
    int bodies = DynamicWaterCount();
    if ( !bodies )
        return;
    VPROF( "DrawDynamicWater" );
    const Vector eye = CurrentViewOrigin();
    int quality = cl_dynamic_water_quality.GetInt();
    // All material paths resolve directly from the mounted L4D2 VPKs.
    if ( !s_DynamicWaterRender.refract.IsValid() )
        s_DynamicWaterRender.refract.Init( "lighthouse/water/water_estuary", TEXTURE_GROUP_WORLD );
    if ( !s_DynamicWaterRender.beneath.IsValid() )
        s_DynamicWaterRender.InitUnderwaterMaterial();
    if ( !s_DynamicWaterRender.foam.IsValid() )
        s_DynamicWaterRender.foam.Init( "effects/splashwake1", TEXTURE_GROUP_WORLD );
    // The targets are rendered directly by CDynamicWaterTargetView; no scaled
    // StretchRect/MSAA resolve from the main framebuffer is needed.
    if ( !s_bDynamicWaterTargetsReady || !s_DynamicWaterRender.refract.IsValid() ||
        s_DynamicWaterRender.refract->IsErrorMaterial() || !s_DynamicWaterRender.beneath.IsValid() ||
        s_DynamicWaterRender.beneath->IsErrorMaterial() )
        return; // Never sample a stale planar target or the wrong side material.
    const bool foam = s_DynamicWaterRender.foam.IsValid() && !s_DynamicWaterRender.foam->IsErrorMaterial() &&
        (s_DynamicWaterRender.foam->GetVertexFormat() & VERTEX_COLOR);
    Vector sun = C_CascadeLight::Get() ? -g_CascadeLightManager.GetShadowDirectionForSky() : Vector( 0.55f,0.25f,0.80f );
    VectorNormalize( sun );
    C_EnvProceduralSky *sky = C_EnvProceduralSky::GetActive();
    float day = clamp( sun.z*3.0f, 0.0f, 1.0f );
    if ( sky && sky->IsEnabled() )
    {
        if ( sky->GetSunPitch() >= 0 && sky->GetSunYaw() >= 0 )
        {
            AngleVectors( QAngle( sky->GetSunPitch(), sky->GetSunYaw(), 0 ), &sun );
            sun = -sun;
        }
        day = clamp( sky->GetSunAlpha(), 0.0f, 1.0f );
    }
    CMatRenderContextPtr ctx( materials );
    int budget = 32 + 32 * quality;
    const bool eyeInWater = DynamicWaterContents( eye, gpGlobals->curtime );
    bool opticalReady = false;
    if ( eyeInWater && s_DynamicWaterRender.underwaterOptical.IsValid() )
    {
        Vector tint;
        float visibility;
        if ( GetDynamicUnderwaterOptics( eye, tint, visibility ) )
        {
            IMaterial *mat = s_DynamicWaterRender.underwaterOptical;
            bool foundEye, foundMedium, foundSun;
            IMaterialVar *eyeVar = mat->FindVar( "$eyetime", &foundEye, false );
            IMaterialVar *mediumVar = mat->FindVar( "$mediumvisibility", &foundMedium, false );
            IMaterialVar *sunVar = mat->FindVar( "$sunday", &foundSun, false );
            if ( foundEye && foundMedium && foundSun )
            {
                eyeVar->SetVecValue( eye.x, eye.y, eye.z, gpGlobals->curtime );
                // World fog is in display RGB; the new shader writes sRGB.
                mediumVar->SetVecValue( SrgbGammaToLinear(tint.x), SrgbGammaToLinear(tint.y), SrgbGammaToLinear(tint.z), visibility );
                sunVar->SetVecValue( sun.x, sun.y, sun.z, day );
                opticalReady = true;
            }
        }
    }
    for ( int body = 0; body < bodies; ++body )
    {
        Vector lo, hi;
        if ( !DynamicWaterBounds( body, lo, hi ) || hi.x <= lo.x || hi.y <= lo.y )
            continue;
        const bool beneath = IsEyeInsideDynamicWaterBody( body, eye, eyeInWater );
        Vector renderLo, renderHi;
        if ( !DynamicWaterRenderBounds( body, renderLo, renderHi ) ||
            ( !beneath && engine->CullBox( renderLo, renderHi ) ) )
            continue;
        // Immutable body-space grid. Camera movement cannot change topology,
        // texture coordinates or the apparent height of a triangle.
        const float step=MAX(quality==0?128.f:(quality==1?80.f:64.f),MAX(hi.x-lo.x,hi.y-lo.y)/256.f);
        int nx=MAX(2,(int)ceilf((hi.x-lo.x)/step)+1);
        int ny=MAX(2,(int)ceilf((hi.y-lo.y)/step)+1);
        DynamicWaterPrepareRenderSurface( body, nx * ny );
        auto X=[&](int i){return MIN(hi.x,lo.x+i*step);};
        auto Y=[&](int j){return MIN(hi.y,lo.y+j*step);};
        for ( int j = 0; j < ny-1; j += 12 )
        for ( int i = 0; i < nx-1; i += 12 )
        {
            int cols = MIN( 13, nx-i ), rows = MIN( 13, ny-j );
            if ( engine->CullBox( Vector( X(i), Y(j), renderLo.z ), Vector( X(i+cols-1), Y(j+rows-1), renderHi.z ) ) )
                continue;
            WaterSurfaceVertex vertices[13*13];
            unsigned short indices[12*12*6];
            int nIndices = 0;
            for ( int b = 0; b < rows; ++b )
            for ( int a = 0; a < cols; ++a )
            {
                int k = b*cols + a;
                WaterSurfaceVertex &v = vertices[k];
                v.p.Init( X(i+a), Y(j+b), hi.z );
                ShadeWaterSurfaceVertex( body, v, eye, sun, day, hi.z, budget, foam && !beneath );
                if ( !a || !b || !v.wet || !vertices[k-cols-1].wet )
                    continue;
                if ( vertices[k-1].wet )
                {
                    indices[nIndices++] = k-cols-1; indices[nIndices++] = k-1; indices[nIndices++] = k;
                }
                if ( vertices[k-cols].wet )
                {
                    indices[nIndices++] = k-cols-1; indices[nIndices++] = k; indices[nIndices++] = k-cols;
                }
            }
            if ( !nIndices )
                continue;
            IMaterial *water = beneath ? ( opticalReady ?
                static_cast<IMaterial *>(s_DynamicWaterRender.underwaterOptical) :
                static_cast<IMaterial *>(s_DynamicWaterRender.beneath) ) :
                static_cast<IMaterial *>(s_DynamicWaterRender.refract);
            DrawWaterSurfacePass( ctx, water, vertices, cols*rows, indices, nIndices, false, beneath );
            if ( foam && !beneath )
            {
                unsigned short foamIndices[12*12*6]; int foamCount = 0;
                for ( int k = 0; k < nIndices; k += 3 )
                {
                    if ( MAX( vertices[indices[k]].rgba.a, MAX( vertices[indices[k+1]].rgba.a, vertices[indices[k+2]].rgba.a ) ) > 20 )
                    {
                        foamIndices[foamCount++] = indices[k];
                        foamIndices[foamCount++] = indices[k+1];
                        foamIndices[foamCount++] = indices[k+2];
                    }
                }
                if ( foamCount )
                    DrawWaterSurfacePass( ctx, s_DynamicWaterRender.foam, vertices, cols*rows, foamIndices, foamCount, true, false );
            }
        }
    }
}
#endif

void CBaseWorldView::DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd )
{
	EnsureWorldListReady();
	// @MULTICORE (toml 8/16/2006): rethink how, where, and when this is done...
	if ( ( viewID == VIEW_MAIN ) || ( viewID == VIEW_MONITOR ) )
	{
		g_pClientShadowMgr->ComputeShadowTextures( *this, m_pWorldListInfo->m_LeafCount, m_pWorldListInfo->m_pLeafDataList );
	}

	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = viewID;

	CMatRenderContextPtr pRenderContext( materials );

	// Update our render view flags.
	int iDrawFlagsBackup = m_DrawFlags;
	m_DrawFlags |= m_pMainView->GetBaseDrawFlags();

	PushView( waterHeight );

#if defined( _X360 )
	pRenderContext->PushVertexShaderGPRAllocation( 32 );
#endif

	ITexture *pSaveFrameBufferCopyTexture = pRenderContext->GetFrameBufferCopyTexture( 0 );
	pRenderContext->SetFrameBufferCopyTexture( GetPowerOfTwoFrameBufferTexture() );
	pRenderContext.SafeRelease();

	Begin360ZPass();
	m_DrawFlags |= DF_SKIP_WORLD_DECALS_AND_OVERLAYS;
	DrawWorld( waterZAdjust );
	m_DrawFlags &= ~DF_SKIP_WORLD_DECALS_AND_OVERLAYS;

	bool bUnderWaterView = ( ( m_DrawFlags & DF_CLIP_Z ) && !( m_DrawFlags & DF_CLIP_BELOW ) );

	if ( bUnderWaterView
#ifdef TERROR
        && ( !( m_DrawFlags & DF_NO_WATER_PLANE_FUDGE ) || flWaterFogEnd > 0.0f )
#endif
        )
	{
		DrawWaterFogFarPlane( flWaterFogEnd );
	}

	if ( m_DrawFlags & DF_DRAW_ENTITITES )
	{
		DrawOpaqueRenderables( false );
	}
	End360ZPass();		// DrawOpaqueRenderables currently already calls End360ZPass. No harm in calling it again to make sure we're always ending it

	// Only draw decals on opaque surfaces after now. Benefit is two-fold: Early Z benefits on PC, and
	// we're pulling out stuff that uses the dynamic VB from the 360 Z pass
	// (which can lead to rendering corruption if we overflow the dyn. VB ring buffer).
	m_DrawFlags |= DF_SKIP_WORLD;
	DrawWorld( waterZAdjust );
	m_DrawFlags &= ~DF_SKIP_WORLD;
	
	if ( m_DrawFlags & DF_ABOVEWATER_RENDERING_HACK )
	{
		pRenderContext.GetFrom( materials );

		Rect_t viewportRect;
		viewportRect.x = x; viewportRect.y = y; viewportRect.width = width; viewportRect.height = height;

		static bool bToolsMode = !IsX360() && ( CommandLine()->CheckParm( "-tools" ) != NULL );

		// copy the backbuffer to the refract render target.
		if ( bToolsMode )
		{
			// Copy from the SFM subrect to the whole power of two frame buffer texture.
			pRenderContext->CopyRenderTargetToTextureEx( GetPowerOfTwoFrameBufferTexture(), 0, &viewportRect, NULL );
		}
		else
		{
			pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 0 ), 0, &viewportRect, &viewportRect );
		}

		pRenderContext.SafeRelease( );
	
		// Render the water surface only here.
		int nSaveDrawFlags = m_DrawFlags;
		m_DrawFlags = DF_RENDER_WATER | DF_FUDGE_UP | DF_NO_Z_PREPASS;
		shadowmgr->PushSinglePassFlashlightStateEnabled( true );
		DrawWorld( waterZAdjust );
		shadowmgr->PopSinglePassFlashlightStateEnabled();
		m_DrawFlags = nSaveDrawFlags;
	}

#ifdef TERROR
    if ( viewID == VIEW_MAIN && !m_bDrawWorldNormal && ( m_DrawFlags & DF_DRAW_ENTITITES ) )
        DrawDynamicWater();
#endif

	// Draw volumetrics for shadowed flashlights
	if ( r_flashlightvolumetrics.GetBool() && !r_flashlightvolumetricsdrawnatend.GetBool() && ( viewID != VIEW_SHADOW_DEPTH_TEXTURE ) && !m_bDrawWorldNormal )
	{
		g_pClientShadowMgr->DrawVolumetrics();
	}

	if ( !m_bDrawWorldNormal )
	{
		if ( m_DrawFlags & DF_DRAW_ENTITITES )
		{
			DrawTranslucentRenderables( false, false );
			DrawNoZBufferTranslucentRenderables();
		}
		else
		{
			// Draw translucent world brushes only, no entities
			DrawTranslucentWorldInLeaves( false );
		}
	}

	// issue the pixel visibility tests for sub-views
	if ( !IsMainView( CurrentViewID() ) && CurrentViewID() != VIEW_INTRO_CAMERA )
	{
		PixelVisibility_EndCurrentView();
	}

	pRenderContext.GetFrom( materials );
	pRenderContext->SetFrameBufferCopyTexture( pSaveFrameBufferCopyTexture );
	PopView();

	m_DrawFlags = iDrawFlagsBackup;

	g_CurrentViewID = savedViewID;

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
void CSimpleWorldView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, ViewCustomVisibility_t *pCustomVisibility )
{
	BaseClass::Setup( view );

	m_ClearFlags = nClearFlags;
	m_DrawFlags = DF_DRAW_ENTITITES;

	if ( !waterInfo.m_bOpaqueWater )
	{
		m_DrawFlags |= DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;
	}
	else
	{
		bool bViewIntersectsWater = DoesViewPlaneIntersectWater( fogInfo.m_flWaterHeight, fogInfo.m_nVisibleFogVolume );
		if( bViewIntersectsWater )
		{
			// have to draw both sides if we can see both.
			m_DrawFlags |= DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;
		}
		else if ( fogInfo.m_bEyeInFogVolume )
		{
			m_DrawFlags |= DF_RENDER_UNDERWATER;
		}
		else
		{
			m_DrawFlags |= DF_RENDER_ABOVEWATER;
		}
	}
	if ( waterInfo.m_bDrawWaterSurface )
	{
		m_DrawFlags |= DF_RENDER_WATER;
	}

	if ( !fogInfo.m_bEyeInFogVolume && bDrawSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	m_pCustomVisibility = pCustomVisibility;
	m_fogInfo = fogInfo;
}


//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
void CSimpleWorldView::Draw()
{
	VPROF( "CViewRender::ViewDrawScene_NoWater" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CSimpleWorldView::Draw" );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CSimpleWorldView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 ); //lean toward pixel shader threads
	}
#endif

	pRenderContext.SafeRelease();

#ifdef TERROR
    // The main submerged view must show the sea medium in empty pixels,
    // not a second, un-refracted procedural sky or black background.
    if ( CurrentViewID() == VIEW_MAIN && DynamicWaterContents( origin, gpGlobals->curtime ) )
    {
        m_DrawFlags &= ~DF_DRAWSKYBOX;
        m_ClearFlags |= VIEW_CLEAR_COLOR;
    }
#endif

	DrawSetup( 0, m_DrawFlags, 0 );

	if ( !m_fogInfo.m_bEyeInFogVolume )
	{
		EnableWorldFog();
#ifdef TERROR
        if ( CurrentViewID() == VIEW_MAIN && DynamicWaterContents( origin, gpGlobals->curtime ) )
        {
            pRenderContext.GetFrom( materials );
            ApplyDynamicUnderwaterFog( pRenderContext, origin, true );
        }
#endif
	}
	else
	{
		m_ClearFlags |= VIEW_CLEAR_COLOR;

		SetFogVolumeState( m_fogInfo, false );

		pRenderContext.GetFrom( materials );

		unsigned char ucFogColor[3];
		pRenderContext->GetFogColor( ucFogColor );
		pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
	}

	pRenderContext.SafeRelease();

	DrawExecute( 0, CurrentViewID(), 0, 0.0f );

	pRenderContext.GetFrom( materials );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CalcWaterEyeAdjustments( const VisibleFogVolumeInfo_t &fogInfo,
											 float &newWaterHeight, float &waterZAdjust, bool bSoftwareUserClipPlane )
{
	if( !bSoftwareUserClipPlane )
	{
		newWaterHeight = fogInfo.m_flWaterHeight;
		waterZAdjust = 0.0f;
		return;
	}

	newWaterHeight = fogInfo.m_flWaterHeight;
	float eyeToWaterZDelta = origin[2] - fogInfo.m_flWaterHeight;
	float epsilon = r_eyewaterepsilon.GetFloat();
	waterZAdjust = 0.0f;
	if( fabs( eyeToWaterZDelta ) < epsilon )
	{
		if( eyeToWaterZDelta > 0 )
		{
			newWaterHeight = origin[2] - epsilon;
		}
		else
		{
			newWaterHeight = origin[2] + epsilon;
		}
		waterZAdjust = newWaterHeight - fogInfo.m_flWaterHeight;
	}

	//	Warning( "view.origin[2]: %f newWaterHeight: %f fogInfo.m_flWaterHeight: %f waterZAdjust: %f\n", 
	//		( float )view.origin[2], newWaterHeight, fogInfo.m_flWaterHeight, waterZAdjust );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CSoftwareIntersectionView::Setup( bool bAboveWater )
{
	BaseClass::Setup( *GetOuter() );

	m_DrawFlags = 0;
	m_DrawFlags = ( bAboveWater ) ? DF_RENDER_UNDERWATER : DF_RENDER_ABOVEWATER;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CSoftwareIntersectionView::Draw()
{
	DrawSetup( GetOuter()->m_waterHeight, m_DrawFlags, GetOuter()->m_waterZAdjust );
	DrawExecute( GetOuter()->m_waterHeight, CurrentViewID(), GetOuter()->m_waterZAdjust, GetOuter()->m_flWaterFogFar );
}

//-----------------------------------------------------------------------------
// Draws the scene when the view point is above the level of the water
//-----------------------------------------------------------------------------
void CAboveWaterView::Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& waterInfo )
{
	BaseClass::Setup( view );

	m_bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();

	CalcWaterEyeAdjustments( fogInfo, m_waterHeight, m_waterZAdjust, m_bSoftwareUserClipPlane );

	// BROKEN STUFF!
	if ( m_waterZAdjust == 0.0f )
	{
		m_bSoftwareUserClipPlane = false;
	}

	m_DrawFlags = DF_DRAW_ENTITITES;
	m_ClearFlags = VIEW_CLEAR_DEPTH;

#ifdef PORTAL
	if( g_pPortalRender->ShouldObeyStencilForClears() )
		m_ClearFlags |= VIEW_CLEAR_OBEY_STENCIL;
#endif

	if ( bDrawSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	m_flWaterFogFar = 0.0f;

	// draw above and beneath water, but don't draw the water surface.
	m_DrawFlags |= ( DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_FUDGE_UP );

	/* // Disabling for now...not sure we want to do this since it might cause geometry downhill of the water surface to get clipped
	if ( ( waterInfo.m_flWaterFogFar > 0.0f ) && ( !r_novis.GetBool() ) )
	{
		m_DrawFlags |= ( DF_CLIP_Z | DF_CLIP_BELOW );
		m_flWaterFogFar = waterInfo.m_flWaterFogFar * 1.1f;	// Magic fudge factor to avoid a seam with the current water shader.
	}
	*/

	m_fogInfo = fogInfo;
	m_waterInfo = waterInfo;
}

		 
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::Draw()
{
	VPROF( "CViewRender::ViewDrawScene_EyeAboveWater" );

	// eye is outside of water
	
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CAboveWaterView::Draw" );
	
	// render the reflection
	if( m_waterInfo.m_bReflect )
	{
		if ( !m_waterInfo.m_bReflectSkyboxOnly )
		{
			m_ReflectionView.Setup( m_waterInfo.m_bReflectEntities, m_waterInfo.m_bReflect2DSkybox, m_waterInfo.m_bReflectOnlyMarkedEntities );
			m_pMainView->AddViewToScene( &m_ReflectionView );
		}
	}
	
	// This is the new path that uses a blit of the backbuffer to do water refraction.
	m_DrawFlags |= DF_ABOVEWATER_RENDERING_HACK;

	// render the world without the water surface.
	DrawSetup( m_waterHeight, m_DrawFlags, m_waterZAdjust );
	EnableWorldFog( m_fogInfo.m_nVisibleFogVolume );
	DrawExecute( m_waterHeight, CurrentViewID(), m_waterZAdjust, 0.0f );
	
	m_DrawFlags &= ~DF_ABOVEWATER_RENDERING_HACK;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CReflectionView::Setup( bool bReflectEntities, bool bReflect2DSkybox, bool bReflectOnlyMarkedEntities )
{
	BaseClass::Setup( *GetOuter() );

	// Change to this line to visualize water that is in the 3d skybox.
//	m_ClearFlags = VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR;
	m_ClearFlags = VIEW_CLEAR_DEPTH;

	// NOTE: Clearing the color is unnecessary since we're drawing the skybox
	// and dest-alpha is never used in the reflection
	m_DrawFlags = DF_RENDER_REFLECTION | DF_CLIP_Z | DF_CLIP_BELOW | 
		DF_RENDER_ABOVEWATER;

	// NOTE: This will cause us to draw the 2d skybox in the reflection 
	// (which we want to do instead of drawing the 3d skybox)
	if ( bReflect2DSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	if( bReflectEntities )
	{
		m_DrawFlags |= DF_DRAW_ENTITITES;
	}
#ifdef TERROR
	else if ( bReflectOnlyMarkedEntities )
	{
		m_DrawFlags |= DF_DRAW_ENTITITES | DF_TERROR_FAST_REFLECTION;
	}
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CReflectionView::Draw()
{
#ifdef PORTAL
	g_pPortalRender->WaterRenderingHandler_PreReflection();
#endif

#ifdef TERROR
	g_CascadeLightManager.BeginReflectionView();
	const Vector vecOldOrigin = CurrentViewOrigin();
	const QAngle vecOldAngles = CurrentViewAngles();
#endif
	// Store off view origin and angles and set the new view
	int nSaveViewID = CurrentViewID();
	SetupCurrentView( origin, angles, VIEW_REFLECTION );

	// Disable occlusion visualization in reflection
	bool bVisOcclusion = r_visocclusion.GetBool();
	r_visocclusion.SetValue( 0 );

	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, m_DrawFlags, 0.0f, GetOuter()->m_fogInfo.m_nVisibleFogVolumeLeaf );

	EnableWorldFog();
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_REFLECTION, 0.0f, 0.0f );

	r_visocclusion.SetValue( bVisOcclusion );
	
#ifdef PORTAL
	// deal with stencil
	g_pPortalRender->WaterRenderingHandler_PostReflection();
#endif

	// finish off the view and restore the previous view.
#ifdef TERROR
	SetupCurrentView( vecOldOrigin, vecOldAngles, ( view_id_t )nSaveViewID );
	g_CascadeLightManager.EndReflectionView();
#else
	SetupCurrentView( origin, angles, ( view_id_t )nSaveViewID );
#endif

	// This is here for multithreading
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Flush();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CIntersectionView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_RENDER_UNDERWATER | DF_CLIP_Z | DF_DRAW_ENTITITES;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CIntersectionView::Draw()
{
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, m_DrawFlags, 0 );

	SetFogVolumeState( GetOuter()->m_fogInfo, true );
	SetClearColorToFogColor( );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_NONE, 0, 0.0f );
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CWaterSurfaceView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_RENDER_WATER | DF_FUDGE_UP | DF_NO_Z_PREPASS;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CWaterSurfaceView::Draw()
{
	shadowmgr->PushSinglePassFlashlightStateEnabled( true );
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, m_DrawFlags, 0 );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_NONE, 0, 0.0f );
	shadowmgr->PopSinglePassFlashlightStateEnabled();
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CTranslucentEntitiesAboveWaterView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_DRAW_ENTITITES | DF_RENDER_ABOVEWATER;
}

void CAboveWaterView::CTranslucentEntitiesAboveWaterView::DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd )
{
	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = viewID;

	// Update our render view flags.
	int iDrawFlagsBackup = m_DrawFlags;
	m_DrawFlags |= m_pMainView->GetBaseDrawFlags();

	PushView( waterHeight );

	CMatRenderContextPtr pRenderContext( materials );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CAboveWaterView::CTranslucentEntitiesAboveWaterView::DrawExecute" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
#endif

	ITexture *pSaveFrameBufferCopyTexture = pRenderContext->GetFrameBufferCopyTexture( 0 );
	pRenderContext->SetFrameBufferCopyTexture( GetPowerOfTwoFrameBufferTexture() );
	pRenderContext.SafeRelease();

	if ( !m_bDrawWorldNormal )
	{
		if ( m_DrawFlags & DF_DRAW_ENTITITES )
		{
			CMatRenderContextPtr pRenderContext( materials );
			DrawTranslucentRenderables( false, false );
			DrawNoZBufferTranslucentRenderables();
		}
		else
		{
			// Draw translucent world brushes only, no entities
			DrawTranslucentWorldInLeaves( false );
		}
	}

	// issue the pixel visibility tests for sub-views
	if ( !IsMainView( CurrentViewID() ) && CurrentViewID() != VIEW_INTRO_CAMERA )
	{
		PixelVisibility_EndCurrentView();
	}

	pRenderContext.GetFrom( materials );
	pRenderContext->SetFrameBufferCopyTexture( pSaveFrameBufferCopyTexture );
	PopView();

	m_DrawFlags = iDrawFlagsBackup;

	g_CurrentViewID = savedViewID;

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CTranslucentEntitiesAboveWaterView::Draw()
{
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, m_DrawFlags, 0 );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_MAIN, 0, 0.0f );
}

//-----------------------------------------------------------------------------
// Draws the scene when the view point is under the level of the water
//-----------------------------------------------------------------------------
void CUnderWaterView::Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& waterInfo )
{
	BaseClass::Setup( view );

	m_bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();

	CalcWaterEyeAdjustments( fogInfo, m_waterHeight, m_waterZAdjust, m_bSoftwareUserClipPlane );

	IMaterial *pWaterMaterial = fogInfo.m_pFogVolumeMaterial;
		IMaterialVar *pScreenOverlayVar = pWaterMaterial->FindVar( "$underwateroverlay", NULL, false );
		if ( pScreenOverlayVar && ( pScreenOverlayVar->IsDefined() ) )
		{
			char const *pOverlayName = pScreenOverlayVar->GetStringValue();
			if ( pOverlayName[0] != '0' )						// fixme!!!
			{
				IMaterial *pOverlayMaterial = materials->FindMaterial( pOverlayName,  TEXTURE_GROUP_OTHER );
				m_pMainView->SetWaterOverlayMaterial( pOverlayMaterial );
			}
		}
	// NOTE: We're not drawing the 2d skybox under water since it's assumed to not be visible.

	// render the world underwater
	// Clear the color to get the appropriate underwater fog color
	m_DrawFlags = DF_FUDGE_UP | DF_RENDER_UNDERWATER | DF_DRAW_ENTITITES;
	m_ClearFlags = VIEW_CLEAR_DEPTH;

	if( !m_bSoftwareUserClipPlane )
	{
		m_DrawFlags |= DF_CLIP_Z;
	}
	if ( waterInfo.m_bDrawWaterSurface )
	{
		m_DrawFlags |= DF_RENDER_WATER;
	}
	if ( !waterInfo.m_bRefract && !waterInfo.m_bOpaqueWater )
	{
		m_DrawFlags |= DF_RENDER_ABOVEWATER;
	}

	m_fogInfo = fogInfo;
	m_waterInfo = waterInfo;
	m_bDrawSkybox = bDrawSkybox;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::Draw()
{
	// FIXME: The 3d skybox shouldn't be drawn when the eye is under water

	VPROF( "CViewRender::ViewDrawScene_EyeUnderWater" );

	CMatRenderContextPtr pRenderContext( materials );

	if ( m_waterInfo.m_bRefract )
	{
		// render refraction (out of water)
		m_RefractionView.Setup( );
		m_pMainView->AddViewToScene( &m_RefractionView );
	}

	if ( !m_waterInfo.m_bRefract )
	{
		// clear to water fog color if we aren't rendering refraction.
		SetFogVolumeState( m_fogInfo, true );
		unsigned char ucFogColor[3];
		pRenderContext->GetFogColor( ucFogColor );
		pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
	}

	DrawSetup( m_waterHeight, m_DrawFlags, m_waterZAdjust );
	SetFogVolumeState( m_fogInfo, false );
	DrawExecute( m_waterHeight, CurrentViewID(), m_waterZAdjust, m_waterInfo.m_flWaterFogFar );
	m_ClearFlags = 0;

	if( m_waterZAdjust != 0.0f && m_bSoftwareUserClipPlane && m_waterInfo.m_bRefract )
	{
		m_SoftwareIntersectionView.Setup( false );
		m_SoftwareIntersectionView.Draw( );
	}
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

}



//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::CRefractionView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	// NOTE: Refraction renders into the back buffer, over the top of the 3D skybox
	// It is then blitted out into the refraction target. This is so that
	// we only have to set up 3d sky vis once, and only render it once also!
	m_DrawFlags = DF_CLIP_Z | 
		DF_CLIP_BELOW | DF_RENDER_ABOVEWATER | 
		DF_DRAW_ENTITITES;

	m_ClearFlags = VIEW_CLEAR_DEPTH;
	if ( GetOuter()->m_bDrawSkybox )
	{
		m_ClearFlags |= VIEW_CLEAR_COLOR;
		m_DrawFlags |= DF_DRAWSKYBOX | DF_CLIP_SKYBOX;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::CRefractionView::Draw()
{
	CMatRenderContextPtr pRenderContext( materials );
	SetFogVolumeState( GetOuter()->m_fogInfo, true );
	unsigned char ucFogColor[3];
	pRenderContext->GetFogColor( ucFogColor );
	pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );

	DrawSetup( GetOuter()->m_waterHeight, m_DrawFlags, GetOuter()->m_waterZAdjust );

	EnableWorldFog();
	DrawExecute( GetOuter()->m_waterHeight, VIEW_REFRACTION, GetOuter()->m_waterZAdjust, GetOuter()->m_flWaterFogFar );

	Rect_t viewportRect;
	pRenderContext->GetViewport( viewportRect.x, viewportRect.y, viewportRect.width, viewportRect.height );

	static bool bToolsMode = !IsX360() && ( CommandLine()->CheckParm( "-tools" ) != NULL );

	// copy the backbuffer to the refract render target.
	if ( bToolsMode )
	{
		// Copy from the SFM subrect to the whole power of two frame buffer texture.
		pRenderContext->CopyRenderTargetToTextureEx( GetPowerOfTwoFrameBufferTexture(), 0, &viewportRect, NULL );
	}
	else
	{
		pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 0 ), 0, &viewportRect, &viewportRect );
	}

}


//-----------------------------------------------------------------------------
//
// Reflective glass view starts here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Draws the scene when the view contains reflective glass
//-----------------------------------------------------------------------------
void CReflectiveGlassView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, 
	const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane )
{
	BaseClass::Setup( view, nClearFlags, bDrawSkybox, fogInfo, waterInfo, NULL );
	m_ReflectionPlane = reflectionPlane;
}


bool CReflectiveGlassView::AdjustView( float flWaterHeight )
{
	ITexture *pTexture = GetWaterReflectionTexture();
		   
	// Use the aspect ratio of the main view! So, don't recompute it here
	x = y = 0;
	width = pTexture->GetActualWidth();
	height = pTexture->GetActualHeight();

	// Reflect the camera origin + vectors around the reflection plane 
	float flDist = DotProduct( origin, m_ReflectionPlane.normal ) - m_ReflectionPlane.dist;
	VectorMA( origin, - 2.0f * flDist, m_ReflectionPlane.normal, origin );

	Vector vecForward, vecUp;
	AngleVectors( angles, &vecForward, NULL, &vecUp );

	float flDot = DotProduct( vecForward, m_ReflectionPlane.normal );
	VectorMA( vecForward, - 2.0f * flDot, m_ReflectionPlane.normal, vecForward );

	flDot = DotProduct( vecUp, m_ReflectionPlane.normal );
	VectorMA( vecUp, - 2.0f * flDot, m_ReflectionPlane.normal, vecUp );

	VectorAngles( vecForward, vecUp, angles );
	return true;
}

void CReflectiveGlassView::PushView( float waterHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterReflectionTexture(), GetFrustum() );
	 
	Vector4D plane;
	VectorCopy( m_ReflectionPlane.normal, plane.AsVector3D() );
	plane.w = m_ReflectionPlane.dist + 0.1f;

	pRenderContext->PushCustomClipPlane( plane.Base() );
}

void CReflectiveGlassView::PopView( )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PopCustomClipPlane( );
	render->PopView( pRenderContext, GetFrustum() );
}


//-----------------------------------------------------------------------------
// Renders reflective or refractive parts of glass
//-----------------------------------------------------------------------------
void CReflectiveGlassView::Draw()
{
	VPROF( "CReflectiveGlassView::Draw" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CReflectiveGlassView::Draw" );

	// Disable occlusion visualization in reflection
	bool bVisOcclusion = r_visocclusion.GetBool();
	r_visocclusion.SetValue( 0 );
				   
	BaseClass::Draw();

	r_visocclusion.SetValue( bVisOcclusion );

	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->Flush();
}



//-----------------------------------------------------------------------------
// Draws the scene when the view contains reflective glass
//-----------------------------------------------------------------------------
void CRefractiveGlassView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, 
	const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane )
{
	BaseClass::Setup( view, nClearFlags, bDrawSkybox, fogInfo, waterInfo, NULL );
	m_ReflectionPlane = reflectionPlane;
}


bool CRefractiveGlassView::AdjustView( float flWaterHeight )
{
	ITexture *pTexture = GetWaterRefractionTexture();

	// Use the aspect ratio of the main view! So, don't recompute it here
	x = y = 0;
	width = pTexture->GetActualWidth();
	height = pTexture->GetActualHeight();
	return true;
}


void CRefractiveGlassView::PushView( float waterHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterRefractionTexture(), GetFrustum() );

	Vector4D plane;
	VectorMultiply( m_ReflectionPlane.normal, -1, plane.AsVector3D() );
	plane.w = -m_ReflectionPlane.dist + 0.1f;

	pRenderContext->PushCustomClipPlane( plane.Base() );
}


void CRefractiveGlassView::PopView( )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PopCustomClipPlane( );
	render->PopView( pRenderContext, GetFrustum() );
}



//-----------------------------------------------------------------------------
// Renders reflective or refractive parts of glass
//-----------------------------------------------------------------------------
void CRefractiveGlassView::Draw()
{
	VPROF( "CRefractiveGlassView::Draw" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CRefractiveGlassView::Draw" );

	BaseClass::Draw();

	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->Flush();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void FrustumCache_t::Add( const CViewSetup *pView, int iSlot )
{
	// Check for a valid view setup.
	if ( !pView )
		return;

	// Create the perspective frustum.
	GeneratePerspectiveFrustum( pView->origin, pView->angles, pView->zNear, pView->zFar, pView->fov, pView->m_flAspectRatio, m_Frustums[iSlot] );
}
