//===== Copyright � 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#include "utlvector.h"
#include "ps4_gnm_renderer.h"
#include "ps4_gnm_textures.h"
#include "ps4/ps4_display.h"
#include "ps4/ps4_gpu_memory.h"
#include "materialsystem/imaterialsystem.h"
#include "IHardwareConfigInternal.h"
#include "shadersystem.h"
#include "shaderapi/ishaderutil.h"
#include "shaderapi/ishaderapi.h"
#include "materialsystem/imesh.h"
#include "tier0/dbg.h"
#include "materialsystem/idebugtextureinfo.h"
#include "materialsystem/deformations.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// The empty mesh
//-----------------------------------------------------------------------------
class CPS4Mesh : public IMesh
{
public:
	CPS4Mesh( bool bIsDynamic );
	virtual ~CPS4Mesh();
	void Configure( VertexFormat_t format, IMaterial *material = NULL );

	// FIXME: Make this work! Unsupported methods of IIndexBuffer + IVertexBuffer
	virtual bool Lock( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc );
	virtual void Unlock( int nWrittenIndexCount, IndexDesc_t& desc );
	virtual void ModifyBegin( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc );
	virtual void ModifyEnd( IndexDesc_t& desc );
	virtual void Spew( int nIndexCount, const IndexDesc_t & desc );
	virtual void ValidateData( int nIndexCount, const IndexDesc_t &desc );
	virtual bool Lock( int nVertexCount, bool bAppend, VertexDesc_t &desc );
	virtual void Unlock( int nVertexCount, VertexDesc_t &desc );
	virtual void Spew( int nVertexCount, const VertexDesc_t &desc );
	virtual void ValidateData( int nVertexCount, const VertexDesc_t & desc );
	virtual bool IsDynamic() const { return m_bIsDynamic; }
		virtual void BeginCastBuffer( VertexFormat_t format ) { Configure(format); }
	virtual void BeginCastBuffer( MaterialIndexFormat_t format ) {}
	virtual void EndCastBuffer( ) {}
		virtual int GetRoomRemaining() const { return m_vertexCapacity - m_vertexCount; }
		virtual MaterialIndexFormat_t IndexFormat() const { return MATERIAL_INDEX_FORMAT_16BIT; }

	void LockMesh( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void UnlockMesh( int numVerts, int numIndices, MeshDesc_t& desc );

	void ModifyBeginEx( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc );
	void ModifyBegin( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc );
	void ModifyEnd( MeshDesc_t& desc );

	// returns the # of vertices (static meshes only)
	int  VertexCount() const;

	// Sets the primitive type
	void SetPrimitiveType( MaterialPrimitiveType_t type );
	 
	// Draws the entire mesh
	void Draw(int firstIndex, int numIndices);
		void DrawModulated( const Vector4D &vecDiffuseModulation, int firstIndex, int numIndices) { Draw(firstIndex, numIndices); }

	void Draw(CPrimList *pPrims, int nPrims);

	// Copy verts and/or indices to a mesh builder. This only works for temp meshes!
	virtual void CopyToMeshBuilder( 
		int iStartVert,		// Which vertices to copy.
		int nVerts, 
		int iStartIndex,	// Which indices to copy.
		int nIndices, 
		int indexOffset,	// This is added to each index.
		CMeshBuilder &builder );

	// Spews the mesh data
	void Spew( int numVerts, int numIndices, const MeshDesc_t & desc );

	void ValidateData( int numVerts, int numIndices, const MeshDesc_t & desc );

	// gets the associated material
	IMaterial* GetMaterial();

	void SetColorMesh( IMesh *pColorMesh, int nVertexOffset )
	{
	}


	virtual int IndexCount() const
	{
			return m_indexCount;
	}

	virtual void SetFlexMesh( IMesh *pMesh, int nVertexOffset ) {}

	virtual void DisableFlexMesh() {}

	virtual void MarkAsDrawn() {}

		virtual VertexFormat_t GetVertexFormat() const { return m_format; }

	virtual IMesh *GetMesh()
	{
		return this;
	}

		virtual unsigned int ComputeMemoryUsed() { return static_cast<unsigned int>(m_vertexBuffer.allocatedBytes + m_indexBuffer.allocatedBytes + m_commandBuffer.allocatedBytes); }
		unsigned int PreparedDraws() const { return m_preparedDraws; }

	virtual void * AccessRawHardwareDataStream( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext ) { return NULL; }

	virtual ICachedPerFrameMeshData *GetCachedPerFrameMeshData() { return NULL; }
	virtual void ReconstructFromCachedPerFrameMeshData( ICachedPerFrameMeshData *pData ) {}

	private:
		int ComputeVertexStride(VertexFormat_t format) const;
		bool ReserveVertices(int capacity, bool preserve);
		bool ReserveIndices(int capacity, bool preserve);
		PS4GPUBuffer_t m_vertexBuffer;
		PS4GPUBuffer_t m_indexBuffer;
		PS4GPUBuffer_t m_commandBuffer;
		unsigned char m_dummyAttribute[64];
		VertexDesc_t m_lastVertexDesc;
		IndexDesc_t m_lastIndexDesc;
		bool m_hasVertexDesc, m_hasIndexDesc;
		VertexFormat_t m_format;
		IMaterial *m_material;
		MaterialPrimitiveType_t m_primitive;
		int m_vertexStride, m_vertexCapacity, m_vertexCount;
		int m_indexCapacity, m_indexCount;
		unsigned int m_preparedDraws;
		bool m_bIsDynamic;
};


//-----------------------------------------------------------------------------
// The empty shader shadow
//-----------------------------------------------------------------------------
class CShaderShadowPS4 : public IShaderShadow
{
public:
	CShaderShadowPS4();
	virtual ~CShaderShadowPS4();

	// Sets the default *shadow* state
	void SetDefaultState();

	// Methods related to depth buffering
	void DepthFunc( ShaderDepthFunc_t depthFunc );
	void EnableDepthWrites( bool bEnable );
	void EnableDepthTest( bool bEnable );
	void EnablePolyOffset( PolygonOffsetMode_t nOffsetMode );

	// Suppresses/activates color writing 
	void EnableColorWrites( bool bEnable );
	void EnableAlphaWrites( bool bEnable );

	// Methods related to alpha blending
	void EnableBlending( bool bEnable );
	void EnableBlendingForceOpaque( bool bEnable );
	void BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor );

	// Alpha testing
	void EnableAlphaTest( bool bEnable );
	void AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef /* [0-1] */ );

	// Wireframe/filled polygons
	void PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode );

	// Back face culling
	void EnableCulling( bool bEnable );
	
	// Indicates the vertex format for use with a vertex shader
	// The flags to pass in here come from the VertexFormatFlags_t enum
	// If pTexCoordDimensions is *not* specified, we assume all coordinates
	// are 2-dimensional
	void VertexShaderVertexFormat( unsigned int nFlags, 
		int nTexCoordCount, int* pTexCoordDimensions, int nUserDataSize );
	
	// Per texture unit stuff
	void EnableTexture( Sampler_t stage, bool bEnable ) {};
	void EnableVertexTexture( VertexTextureSampler_t stage, bool bEnable ) {};

	// Separate alpha blending
	void EnableBlendingSeparateAlpha( bool bEnable );
	void BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor );

	// Sets the vertex and pixel shaders
	void SetVertexShader( const char *pFileName, int vshIndex );
	void SetPixelShader( const char *pFileName, int pshIndex );

	// Convert from linear to gamma color space on writes to frame buffer.
	void EnableSRGBWrite( bool bEnable )
	{
	}

	void EnableSRGBRead( Sampler_t stage, bool bEnable )
	{
	}

	virtual void FogMode( ShaderFogMode_t fogMode, bool bVertexFog )
	{
	}

	virtual void DisableFogGammaCorrection( bool bDisable )
	{
	}

	virtual void ExecuteCommandBuffer( uint8 *pBuf ) 
	{
	}
	
	// Alpha to coverage
	void EnableAlphaToCoverage( bool bEnable );
	
	virtual void SetShadowDepthFiltering( Sampler_t stage )
	{
	}

	virtual void BlendOp( ShaderBlendOp_t blendOp )
	{
	}

	virtual void BlendOpSeparateAlpha( ShaderBlendOp_t blendOp )
	{
	}
	virtual float GetLightMapScaleFactor( void ) const
	{
		return 1.0;
	}


	bool m_IsTranslucent;
	bool m_ForceOpaque;
	bool m_IsAlphaTested;
	bool m_bIsDepthWriteEnabled;
	bool m_bUsesVertexAndPixelShaders;
};


//-----------------------------------------------------------------------------
// The DX8 implementation of the shader device
//-----------------------------------------------------------------------------
class CShaderDevicePS4 : public IShaderDevice
{
public:
	CShaderDevicePS4() : m_DynamicMesh( true ), m_Mesh( false ) {}

	// Methods of IShaderDevice
	virtual int GetCurrentAdapter() const { return 0; }
		virtual bool IsUsingGraphics() const { return PS4GnmRenderer::IsReady(); }
	virtual void SpewDriverInfo() const;
		virtual ImageFormat GetBackBufferFormat() const { return IMAGE_FORMAT_RGBA8888; }
	virtual void GetBackBufferDimensions( int& width, int& height ) const;
	virtual const AspectRatioInfo_t &GetAspectRatioInfo( void ) const
	{
		static AspectRatioInfo_t dummy;
		return dummy;
	}
	virtual int  StencilBufferBits() const { return 0; }
	virtual bool IsAAEnabled() const { return false; }
		virtual void Present( )
		{
			const int result = PS4GnmRenderer::Present();
			if ( result < 0 ) Warning( "PS4 VideoOut present failed: %d\n", result );
		}
	virtual void GetWindowSize( int &width, int &height ) const;
	virtual bool AddView( void* hwnd );
	virtual void RemoveView( void* hwnd );
	virtual void SetView( void* hwnd );
	virtual void ReleaseResources( bool bReleaseManagedResources = true );
	virtual void ReacquireResources();
	virtual IMesh* CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial * pMaterial = NULL, VertexStreamSpec_t *pStreamSpec = NULL );
	virtual void DestroyStaticMesh( IMesh* mesh );
	virtual IShaderBuffer* CompileShader( const char *pProgram, size_t nBufLen, const char *pShaderVersion ) { return NULL; }
	virtual VertexShaderHandle_t CreateVertexShader( IShaderBuffer* pShaderBuffer ) { return VERTEX_SHADER_HANDLE_INVALID; }
	virtual void DestroyVertexShader( VertexShaderHandle_t hShader ) {}
	virtual GeometryShaderHandle_t CreateGeometryShader( IShaderBuffer* pShaderBuffer ) { return GEOMETRY_SHADER_HANDLE_INVALID; }
	virtual void DestroyGeometryShader( GeometryShaderHandle_t hShader ) {}
	virtual PixelShaderHandle_t CreatePixelShader( IShaderBuffer* pShaderBuffer ) { return PIXEL_SHADER_HANDLE_INVALID; }
	virtual void DestroyPixelShader( PixelShaderHandle_t hShader ) {}
	virtual IVertexBuffer *CreateVertexBuffer( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount, const char *pBudgetGroup );
	virtual void DestroyVertexBuffer( IVertexBuffer *pVertexBuffer );
	virtual IIndexBuffer *CreateIndexBuffer( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt, int nIndexCount, const char *pBudgetGroup );
	virtual void DestroyIndexBuffer( IIndexBuffer *pIndexBuffer );
	virtual IVertexBuffer *GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered );
	virtual IIndexBuffer *GetDynamicIndexBuffer();
	virtual void SetHardwareGammaRamp( float fGamma, float fGammaTVRangeMin, float fGammaTVRangeMax, float fGammaTVExponent, bool bTVEnabled ) {}
	virtual void EnableNonInteractiveMode( MaterialNonInteractiveMode_t mode, ShaderNonInteractiveInfo_t *pInfo ) {}
	virtual void RefreshFrontBufferNonInteractive( ) {}
	virtual void HandleThreadEvent( uint32 threadEvent ) {}

#if defined( DX_TO_GL_ABSTRACTION )
	virtual void DoStartupShaderPreloading( void ) {}
#endif

private:
	CPS4Mesh m_Mesh;
	CPS4Mesh m_DynamicMesh;
};

static CShaderDevicePS4 s_ShaderDevicePS4;

// FIXME: Remove; it's for backward compat with the materialsystem only for now
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderDevicePS4, IShaderDevice, 
								  SHADER_DEVICE_INTERFACE_VERSION, s_ShaderDevicePS4 )


//-----------------------------------------------------------------------------
// The DX8 implementation of the shader device
//-----------------------------------------------------------------------------
class CShaderDeviceMgrPS4 : public CBaseAppSystem< IShaderDeviceMgr >
{
public:
	// Methods of IAppSystem
	virtual bool Connect( CreateInterfaceFn factory );
	virtual void Disconnect();
	virtual void *QueryInterface( const char *pInterfaceName );
	virtual InitReturnVal_t Init();
	virtual void Shutdown();

public:
	// Methods of IShaderDeviceMgr
	virtual int	 GetAdapterCount() const;
	virtual void GetAdapterInfo( int adapter, MaterialAdapterInfo_t& info ) const;
	virtual bool GetRecommendedVideoConfig( int nAdapter, KeyValues *pKeyValues );
	virtual bool GetRecommendedConfigurationInfo( int nAdapter, int nDXLevel, KeyValues *pKeyValues );
	virtual int	 GetModeCount( int adapter ) const;
	virtual void GetModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter, int mode ) const;
	virtual void GetCurrentModeInfo( ShaderDisplayMode_t* pInfo, int nAdapter ) const;
	virtual bool SetAdapter( int nAdapter, int nFlags );
	virtual CreateInterfaceFn SetMode( void *hWnd, int nAdapter, const ShaderDeviceInfo_t& mode );
	virtual void AddModeChangeCallback( ShaderModeChangeCallbackFunc_t func ) {}
	virtual void RemoveModeChangeCallback( ShaderModeChangeCallbackFunc_t func ) {}
	virtual void AddDeviceDependentObject( IShaderDeviceDependentObject *pObject ) {}
	virtual void RemoveDeviceDependentObject( IShaderDeviceDependentObject *pObject ) {}
};

static CShaderDeviceMgrPS4 s_ShaderDeviceMgrPS4;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderDeviceMgrPS4, IShaderDeviceMgr, 
								  SHADER_DEVICE_MGR_INTERFACE_VERSION, s_ShaderDeviceMgrPS4 )


//-----------------------------------------------------------------------------
// The DX8 implementation of the shader API
//-----------------------------------------------------------------------------
class CShaderAPIPS4 : public IShaderAPI, public IHardwareConfigInternal, public IDebugTextureInfo
{
public:
	// constructor, destructor
	CShaderAPIPS4( );
	virtual ~CShaderAPIPS4();
		// Newer CS:GO shader interfaces have additional console/mesh methods.
		// Unsupported paths are explicit until the corresponding native render
		// resources and command encoders are implemented.
		virtual void EnablePredication( bool, bool ) {}
		virtual void DisablePredication() {}
		virtual void BeginConsoleZPass2( int ) {}
		virtual void EndConsoleZPass() {}
		virtual unsigned int GetConsoleZPassCounter() const { return 0; }
		virtual IMesh *GetExternalMesh( const ExternalMeshInfo_t& ) { return NULL; }
		virtual void SetExternalMeshData( IMesh *, const ExternalMeshData_t & ) {}
		virtual IIndexBuffer *GetExternalIndexBuffer( int, uint16 * ) { return NULL; }
		virtual void FlushGPUCache( void *, size_t ) {}

	// IDebugTextureInfo implementation.
public:

	virtual bool IsDebugTextureListFresh( int numFramesAllowed = 1 ) { return false; }
	virtual bool SetDebugTextureRendering( bool bEnable ) { return false; }
	virtual void EnableDebugTextureList( bool bEnable ) {}
	virtual void EnableGetAllTextures( bool bEnable ) {}
	virtual KeyValues* LockDebugTextureList( void ) { return NULL; }
	virtual void UnlockDebugTextureList( void ) {}
	virtual KeyValues* GetDebugTextureList() { return NULL; }
	virtual int GetTextureMemoryUsed( TextureMemoryType eTextureMemory ) { return 0; }
	virtual void SetVertexShaderViewProj() {}
	virtual void UpdateVertexShaderMatrix( int m ) {}
	virtual void SetVertexShaderModelViewProjAndModelView() {}
	virtual void SetVertexShaderCameraPos() {}
	virtual bool SetSkinningMatrices( const MeshInstanceData_t &instance ) { return false; }
	virtual void BeginGeneratingCSMs() {}
	virtual void EndGeneratingCSMs() {}
	virtual void PerpareForCascadeDraw( int cascade, float fShadowSlopeScaleDepthBias, float fShadowDepthBias ) {}

	// Methods of IShaderDynamicAPI
#ifdef _PS3
	virtual void ExecuteSingleCommandBuffer( uint8 *pCmdBuffer, int size ) {}


	virtual void ExecuteCommandBuffer( uint8 *pCmdBuffer1, int size1,
		uint8 *pCmdBuffer2, int size2) {}

	virtual void ExecuteCommandBuffer(  uint8 *pCmdBuffer1, int size1,
		uint8 *pCmdBuffer2, int size2,
		uint8 *pCmdBuffer3, int size3) {}
#endif
	virtual void GetBackBufferDimensions( int& width, int& height ) const
	{
		s_ShaderDevicePS4.GetBackBufferDimensions( width, height );
	}

	virtual const AspectRatioInfo_t &GetAspectRatioInfo( void ) const
	{
		static AspectRatioInfo_t dummy;
		return dummy;
	}

	// Get the dimensions of the current render target
	virtual void GetCurrentRenderTargetDimensions( int& nWidth, int& nHeight ) const
	{
		s_ShaderDevicePS4.GetBackBufferDimensions( nWidth, nHeight );
	}

	// Get the current viewport
	virtual void GetCurrentViewport( int& nX, int& nY, int& nWidth, int& nHeight ) const
	{
		nX = 0;
		nY = 0;
		s_ShaderDevicePS4.GetBackBufferDimensions( nWidth, nHeight );
	}

	virtual void GetCurrentColorCorrection( ShaderColorCorrectionInfo_t* pInfo )
	{
		pInfo->m_bIsEnabled = false;
		pInfo->m_nLookupCount = 0;
		pInfo->m_flDefaultWeight = 0.0f;
	}

	// Methods of IShaderAPI
public:
	virtual void SetViewports( int nCount, const ShaderViewport_t* pViewports, bool setImmediately = false );
	virtual int GetViewports( ShaderViewport_t* pViewports, int nMax ) const;
	virtual void ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil, int renderTargetWidth, int renderTargetHeight );
	virtual void ClearBuffersEx( bool bClearRed, bool bClearGreen, bool bClearBlue, bool bClearAlpha,
		unsigned char r, unsigned char g, unsigned char b, unsigned char a );	
	virtual void ClearColor3ub( unsigned char r, unsigned char g, unsigned char b );
	virtual void ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a );
	virtual void BindVertexShader( VertexShaderHandle_t hVertexShader ) {}
	virtual void BindGeometryShader( GeometryShaderHandle_t hGeometryShader ) {}
	virtual void BindPixelShader( PixelShaderHandle_t hPixelShader ) {}
	virtual void SetRasterState( const ShaderRasterState_t& state ) {}
	virtual void MarkUnusedVertexFields( unsigned int nFlags, int nTexCoordCount, bool *pUnusedTexCoords ) {}
#if defined( _GAMECONSOLE )
	virtual bool PostQueuedTexture( const void *pData, int nSize, ShaderAPITextureHandle_t *pHandles, int nHandles, int nWidth, int nHeight, int nDepth, int nMips, int *pRefCount )
	{ 
		return false;
	}
#endif
	virtual bool OwnGPUResources( bool bEnable ) { return false; }
	virtual void OnPresent( void ) {}

	virtual bool DoRenderTargetsNeedSeparateDepthBuffer() const;

	// Used to clear the transition table when we know it's become invalid.
	void ClearSnapshots();

	// Sets the mode...
	bool SetMode( void* hwnd, int nAdapter, const ShaderDeviceInfo_t &info )
	{
		return true;
	}

	void ChangeVideoMode( const ShaderDeviceInfo_t &info )
	{
	}

	// Called when the dx support level has changed
	virtual void DXSupportLevelChanged( int nDXLevel ) {}

	virtual void EnableUserClipTransformOverride( bool bEnable ) {}
	virtual void UserClipTransform( const VMatrix &worldToView ) {}

	// Sets the default *dynamic* state
	void SetDefaultState( );

	// Returns the snapshot id for the shader state
	StateSnapshot_t	 TakeSnapshot( );

	// Returns true if the state snapshot is transparent
	bool IsTranslucent( StateSnapshot_t id ) const;
	bool IsAlphaTested( StateSnapshot_t id ) const;
	bool UsesVertexAndPixelShaders( StateSnapshot_t id ) const;
	virtual bool IsDepthWriteEnabled( StateSnapshot_t id ) const;

	// Gets the vertex format for a set of snapshot ids
	VertexFormat_t ComputeVertexFormat( int numSnapshots, StateSnapshot_t* pIds ) const;

	// Gets the vertex format for a set of snapshot ids
	VertexFormat_t ComputeVertexUsage( int numSnapshots, StateSnapshot_t* pIds ) const;

	// Begins a rendering pass that uses a state snapshot
	void BeginPass( StateSnapshot_t snapshot  );

	// Uses a state snapshot
	void UseSnapshot( StateSnapshot_t snapshot );

	// Use this to get the mesh builder that allows us to modify vertex data
	CMeshBuilder* GetVertexModifyBuilder();

	// Sets the lights
	void SetLightingState( const MaterialLightingState_t &state ) {}
	void SetLights( int nCount, const LightDesc_t *pDesc );
	void SetLightingOrigin( Vector vLightingOrigin );
	void SetAmbientLightCube( Vector4D cube[6] );

	void CopyRenderTargetToTexture( ShaderAPITextureHandle_t texID ){}

	void CopyRenderTargetToTextureEx( ShaderAPITextureHandle_t texID, int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect ){}
	void CopyRenderTargetToTextureEx( ShaderAPITextureHandle_t textureHandle, int nRenderTargetID, Rect_t *pSrcRect = NULL, Rect_t *pDstRect = NULL, bool bUseBackBuffer = false ) {}

	void CopyTextureToRenderTargetEx( int nRenderTargetID, ShaderAPITextureHandle_t textureHandle, Rect_t *pSrcRect, Rect_t *pDstRect )
	{
	}

	// Set the number of bone weights
	void SetNumBoneWeights( int numBones );
	void EnableHWMorphing( bool bEnable );

	// Gets the dynamic mesh; note that you've got to render the mesh
	// before calling this function a second time. Clients should *not*
	// call DestroyStaticMesh on the mesh returned by this call.
	IMesh* GetDynamicMesh( IMaterial* pMaterial, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride );
	IMesh* GetDynamicMeshEx( IMaterial* pMaterial, VertexFormat_t fmt, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride );

	IMesh* GetFlexMesh();

	// Renders a single pass of a material
	void RenderPass( const unsigned char *pInstanceCommandBuffer, int nPass, int nPassCount );

	// stuff related to matrix stacks
	void MatrixMode( MaterialMatrixMode_t matrixMode );
	void PushMatrix();
	void PopMatrix();
	void LoadMatrix( float *m );
	void LoadBoneMatrix( int boneIndex, const float *m ) {}
	void MultMatrix( float *m );
	void MultMatrixLocal( float *m );
	void GetActualProjectionMatrix( float *pMatrix );
	void GetMatrix( MaterialMatrixMode_t matrixMode, float *dst );
	void LoadIdentity( void );
	void LoadCameraToWorld( void );
	void Ortho( double left, double top, double right, double bottom, double zNear, double zFar );
	void PerspectiveX( double fovx, double aspect, double zNear, double zFar );
	void PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom, double top, double left, double right );
	void PickMatrix( int x, int y, int width, int height );
	void Rotate( float angle, float x, float y, float z );
	void Translate( float x, float y, float z );
	void Scale( float x, float y, float z );
	void ScaleXY( float x, float y );

	// Fog methods...
	void FogMode( MaterialFogMode_t fogMode );
	void FogStart( float fStart );
	void FogEnd( float fEnd );
	void SetFogZ( float fogZ );
	void FogMaxDensity( float flMaxDensity );
	void GetFogDistances( float *fStart, float *fEnd, float *fFogZ );
	void FogColor3f( float r, float g, float b );
	void FogColor3fv( float const* rgb );
	void FogColor3ub( unsigned char r, unsigned char g, unsigned char b );
	void FogColor3ubv( unsigned char const* rgb );

	virtual void SceneFogColor3ub( unsigned char r, unsigned char g, unsigned char b );
	virtual void SceneFogMode( MaterialFogMode_t fogMode );
	virtual void GetSceneFogColor( unsigned char *rgb );
	virtual MaterialFogMode_t GetSceneFogMode( );
	virtual int GetPixelFogCombo( );

	void SetHeightClipZ( float z ); 
	void SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode ); 

	void SetClipPlane( int index, const float *pPlane );
	void EnableClipPlane( int index, bool bEnable );

	void SetFastClipPlane( const float *pPlane );
	void EnableFastClip( bool bEnable );
	
	// We use smaller dynamic VBs during level transitions, to free up memory
	virtual int  GetCurrentDynamicVBSize( void );
	virtual int  GetCurrentDynamicVBSize( int nIndex = 0 );
	virtual void DestroyVertexBuffers( bool bExitingLevel = false );

	// Get stats on GPU memory usage
	virtual void GetGPUMemoryStats( GPUMemoryStats &stats );

	// Sets the vertex and pixel shaders
	void SetVertexShaderIndex( int vshIndex );
	void SetPixelShaderIndex( int pshIndex );

	// Sets the constant register for vertex and pixel shaders
	void SetVertexShaderConstant( int var, float const* pVec, int numConst = 1, bool bForce = false );
	void SetBooleanVertexShaderConstant( int var, BOOL const* pVec, int numConst = 1, bool bForce = false );
	void SetIntegerVertexShaderConstant( int var, int const* pVec, int numConst = 1, bool bForce = false );
	void SetPixelShaderConstant( int var, float const* pVec, int numConst = 1, bool bForce = false );
	void SetBooleanPixelShaderConstant( int var, BOOL const* pVec, int numBools = 1, bool bForce = false );
	void SetIntegerPixelShaderConstant( int var, int const* pVec, int numIntVecs = 1, bool bForce = false );

	void InvalidateDelayedShaderConstants( void );

	// Gamma<->Linear conversions according to the video hardware we're running on
	float GammaToLinear_HardwareSpecific( float fGamma ) const;
	float LinearToGamma_HardwareSpecific( float fLinear ) const;

	//Set's the linear->gamma conversion textures to use for this hardware for both srgb writes enabled and disabled(identity)
	void SetLinearToGammaConversionTextures( ShaderAPITextureHandle_t hSRGBWriteEnabledTexture, ShaderAPITextureHandle_t hIdentityTexture );

	// Cull mode
	void CullMode( MaterialCullMode_t cullMode );
	void FlipCullMode( void );

	// Force writes only when z matches. . . useful for stenciling things out
	// by rendering the desired Z values ahead of time.
	void ForceDepthFuncEquals( bool bEnable );

	// Forces Z buffering on or off
	void OverrideDepthEnable( bool bEnable, bool bDepthWriteEnable, bool bDepthTestEnable = true );
	void OverrideAlphaWriteEnable( bool bOverrideEnable, bool bAlphaWriteEnable );
	void OverrideColorWriteEnable( bool bOverrideEnable, bool bColorWriteEnable );

	// Sets the shade mode
	void ShadeMode( ShaderShadeMode_t mode );

	// Binds a particular material to render with
	void Bind( IMaterial* pMaterial );

	// Returns the nearest supported format
	ImageFormat GetNearestSupportedFormat( ImageFormat fmt, bool bFilteringRequired = true ) const;
 	ImageFormat GetNearestRenderTargetFormat( ImageFormat fmt ) const;

	// Sets the texture state
	void BindTexture( Sampler_t stage, TextureBindFlags_t nBindFlags, ShaderAPITextureHandle_t textureHandle );

	void BindVertexTexture( VertexTextureSampler_t vtSampler, ShaderAPITextureHandle_t textureHandle );

	void SetRenderTarget( ShaderAPITextureHandle_t colorTextureHandle, ShaderAPITextureHandle_t depthTextureHandle )
	{
	}

	void SetRenderTargetEx( int nRenderTargetID, ShaderAPITextureHandle_t colorTextureHandle, ShaderAPITextureHandle_t depthTextureHandle )
	{
	}

	// Indicates we're going to be modifying this texture
	// TexImage2D, TexSubImage2D, TexWrap, TexMinFilter, and TexMagFilter
	// all use the texture specified by this function.
	void ModifyTexture( ShaderAPITextureHandle_t textureHandle );

	// Texture management methods
	void TexImage2D( int level, int cubeFace, ImageFormat dstFormat, int zOffset, int width, int height, 
							 ImageFormat srcFormat, bool bSrcIsTiled, void *imageData );
	void TexSubImage2D( int level, int cubeFace, int xOffset, int yOffset, int zOffset, int width, int height,
							 ImageFormat srcFormat, int srcStride, bool bSrcIsTiled, void *imageData );

	bool TexLock( int level, int cubeFaceID, int xOffset, int yOffset, 
									int width, int height, CPixelWriter& writer );
	void TexUnlock( );
	
	void UpdateTexture( int xOffset, int yOffset, int w, int h, ShaderAPITextureHandle_t hDstTexture, ShaderAPITextureHandle_t hSrcTexture );

	void *LockTex( ShaderAPITextureHandle_t hTexture );
	void UnlockTex( ShaderAPITextureHandle_t hTexture );

	void* GetD3DTexturePtr( ShaderAPITextureHandle_t hTexture ) { return NULL; }
	bool IsStandardTextureHandleValid( StandardTextureId_t textureId ) { return false; }

	// These are bound to the texture, not the texture environment
	void TexMinFilter( ShaderTexFilterMode_t texFilterMode );
	void TexMagFilter( ShaderTexFilterMode_t texFilterMode );
	void TexWrap( ShaderTexCoordComponent_t coord, ShaderTexWrapMode_t wrapMode );
	void TexSetPriority( int priority );	

	ShaderAPITextureHandle_t CreateTexture( 
		int width, 
		int height,
		int depth,
		ImageFormat dstImageFormat, 
		int numMipLevels, 
		int numCopies, 
		int flags, 
		const char *pDebugName,
		const char *pTextureGroupName );
	// Create a multi-frame texture (equivalent to calling "CreateTexture" multiple times, but more efficient)
	void CreateTextures( 
		ShaderAPITextureHandle_t *pHandles,
		int count,
		int width, 
		int height,
		int depth,
		ImageFormat dstImageFormat, 
		int numMipLevels, 
		int numCopies, 
		int flags, 
		const char *pDebugName,
		const char *pTextureGroupName );
	ShaderAPITextureHandle_t CreateDepthTexture( ImageFormat renderFormat, int width, int height, const char *pDebugName, bool bTexture, bool bAliasDepthTextureOverSceneDepthX360 );
	void DeleteTexture( ShaderAPITextureHandle_t textureHandle );
	bool IsTexture( ShaderAPITextureHandle_t textureHandle );
	bool IsTextureResident( ShaderAPITextureHandle_t textureHandle );

	// stuff that isn't to be used from within a shader
	void ClearBuffersObeyStencil( bool bClearColor, bool bClearDepth );
	void ClearBuffersObeyStencilEx( bool bClearColor, bool bClearAlpha, bool bClearDepth );
	void PerformFullScreenStencilOperation( void );
	void ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture = NULL );
	void ReadPixelsAsync( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture = NULL, CThreadEvent *pPixelsReadEvent = NULL );
	void ReadPixelsAsyncGetResult( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, CThreadEvent *pGetResultEvent = NULL );
	virtual void ReadPixels( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *data, ImageFormat dstFormat, int nDstStride );

	// Selection mode methods
	int SelectionMode( bool selectionMode );
	void SelectionBuffer( unsigned int* pBuffer, int size );
	void ClearSelectionNames( );
	void LoadSelectionName( int name );
	void PushSelectionName( int name );
	void PopSelectionName();

	void FlushHardware();
	void ResetRenderState( bool bFullReset = true );

	void SetScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom, const bool bEnableScissor );

	// Can we download textures?
	virtual bool CanDownloadTextures() const;

	// Board-independent calls, here to unify how shaders set state
	// Implementations should chain back to IShaderUtil->BindTexture(), etc.

	// Use this to begin and end the frame
	void BeginFrame();
	void EndFrame();

	// returns current time
	double CurrentTime() const;

	// Get the current camera position in world space.
	void GetWorldSpaceCameraPosition( float* pPos ) const;
	void GetWorldSpaceCameraDirection( float* pDir ) const;

	// Members of IMaterialSystemHardwareConfig
	bool HasDestAlphaBuffer() const;
	bool HasStencilBuffer() const;
	virtual int  MaxViewports() const;
	virtual void OverrideStreamOffsetSupport( bool bOverrideEnabled, bool bEnableSupport ) {}
	virtual ShadowFilterMode_t GetShadowFilterMode( bool bForceLowQualityShadows, bool bPS30 ) const;
	int  StencilBufferBits() const;
	int	 GetFrameBufferColorDepth() const;
	int  GetSamplerCount() const;
	int  GetVertexSamplerCount() const;
	bool HasSetDeviceGammaRamp() const;
	bool SupportsCompressedTextures() const;
	VertexCompressionType_t SupportsCompressedVertices() const;
	bool SupportsStaticControlFlow() const;
	int  MaximumAnisotropicLevel() const;
	int  MaxTextureWidth() const;
	int  MaxTextureHeight() const;
	int  MaxTextureAspectRatio() const;
	int  GetDXSupportLevel() const;
	int GetMinDXSupportLevel() const { return 90; }
	bool SupportsShadowDepthTextures( void ) const
	{
		return false;
	}

	ImageFormat GetShadowDepthTextureFormat( void ) const
	{
		return IMAGE_FORMAT_RGBA8888;
	}

	ImageFormat GetHighPrecisionShadowDepthTextureFormat( void ) const
	{
		return IMAGE_FORMAT_RGBA8888;
	}

	ImageFormat GetNullTextureFormat( void ) const
	{
		return IMAGE_FORMAT_RGBA8888;
	}

	const char *GetShaderDLLName() const
	{
		return "UNKNOWN";
	}
	int	 TextureMemorySize() const;
	bool SupportsMipmappedCubemaps() const;
	int  GetTextureStageCount() const;
	int	 NumVertexShaderConstants() const;
	int	 NumBooleanVertexShaderConstants() const;
	int	 NumIntegerVertexShaderConstants() const;
	int	 NumPixelShaderConstants() const;
	int	 MaxNumLights() const;
	bool SupportsHardwareLighting() const;
	int	 MaxBlendMatrices() const;
	int	 MaxBlendMatrixIndices() const;
	int	 MaxVertexShaderBlendMatrices() const;
	int	 MaxUserClipPlanes() const;
	bool UseFastClipping() const
	{
		return false;
	}
	bool SpecifiesFogColorInLinearSpace() const;
	virtual bool SupportsSRGB() const;
	virtual bool FakeSRGBWrite() const;
	virtual bool CanDoSRGBReadFromRTs() const;
	virtual bool SupportsGLMixedSizeTargets() const;

	const char *GetHWSpecificShaderDLLName() const;
	bool NeedsAAClamp() const
	{
		return false;
	}
	virtual int MaxHWMorphBatchCount() const { return 0; }

	// This is the max dx support level supported by the card
	virtual int	 GetMaxDXSupportLevel() const;

	bool ReadPixelsFromFrontBuffer() const;
	bool PreferDynamicTextures() const;
	void ForceHardwareSync( void );
	
	int GetCurrentNumBones( void ) const;
	bool IsHWMorphingEnabled( void ) const;
	void GetDX9LightState( LightState_t *state ) const;
	MaterialFogMode_t GetCurrentFogType( void ) const;

	void RecordString( const char *pStr );

	void EvictManagedResources();

	// Gets the lightmap dimensions
	virtual void GetLightmapDimensions( int *w, int *h );

	virtual void SyncToken( const char *pToken );

	// Setup standard vertex shader constants (that don't change)
	// This needs to be called anytime that overbright changes.
	virtual void SetStandardVertexShaderConstants( float fOverbright )
	{
	}
	
	// Level of anisotropic filtering
	virtual void SetAnisotropicLevel( int nAnisotropyLevel );

#ifdef _GAMECONSOLE
	// Vitaliy: need HDR to run with -noshaderapi on console
	bool SupportsHDR() const
	{
		return true;
	}
	HDRType_t GetHDRType() const
	{
		return HDR_TYPE_INTEGER;
	}
	HDRType_t GetHardwareHDRType() const
	{
		return HDR_TYPE_INTEGER;
	}
#else
	bool SupportsHDR() const
	{
		return false;
	}
	HDRType_t GetHDRType() const
	{
		return HDR_TYPE_NONE;
	}
	HDRType_t GetHardwareHDRType() const
	{
		return HDR_TYPE_NONE;
	}
#endif
	virtual bool NeedsATICentroidHack() const
	{
		return false;
	}
	virtual bool SupportsColorOnSecondStream() const
	{
		return false;
	}
	virtual bool SupportsStaticPlusDynamicLighting() const
	{
		return false;
	}
	virtual bool SupportsStreamOffset() const
	{
		return false;
	}
	void SetDefaultDynamicState()
	{
	}
	virtual void CommitPixelShaderLighting( int pshReg )
	{
	}

	ShaderAPIOcclusionQuery_t CreateOcclusionQueryObject( void )
	{
		return INVALID_SHADERAPI_OCCLUSION_QUERY_HANDLE;
	}

	void DestroyOcclusionQueryObject( ShaderAPIOcclusionQuery_t handle )
	{
	}

	void BeginOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t handle )
	{
	}

	void EndOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t handle )
	{
	}

	int OcclusionQuery_GetNumPixelsRendered( ShaderAPIOcclusionQuery_t handle, bool bFlush )
	{
		return 0;
	}


	virtual void AcquireThreadOwnership() {}
	virtual void ReleaseThreadOwnership() {}

	virtual bool SupportsBorderColor() const { return false; }
	virtual bool SupportsFetch4() const { return false; }
	virtual void EnableBuffer2FramesAhead( bool bEnable ) {}
	virtual float GetShadowDepthBias() const { return 0.0f; }
	virtual float GetShadowSlopeScaleDepthBias() const { return 0.0f; }
	virtual bool PreferZPrepass() const { return false; }
	virtual bool SuppressPixelShaderCentroidHackFixup() const { return true; }
	virtual bool PreferTexturesInHWMemory() const { return false; }
	virtual bool PreferHardwareSync() const { return false; }
	virtual bool IsUnsupported() const { return false; }

	virtual void SetDepthFeatheringShaderConstants( int iConstant, float fDepthBlendScale ) {}

	virtual TessellationMode_t GetTessellationMode() const { return TESSELLATION_MODE_DISABLED; }

	void SetPixelShaderFogParams( int reg )	{}

	virtual bool InFlashlightMode() const
	{
		return false;
	}
	virtual bool IsRenderingPaint() const
	{
		return false;
	}
	virtual bool InEditorMode() const
	{
		return false;
	}

	// Binds a standard texture
	virtual void BindStandardTexture( Sampler_t stage, TextureBindFlags_t nBindFlags, StandardTextureId_t id )
	{
	}

	virtual void BindStandardVertexTexture( VertexTextureSampler_t stage, StandardTextureId_t id )
	{
	}

	virtual void GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id )
	{
		*pWidth = *pHeight = 0;
	}

	virtual float GetSubDHeight()
	{
		return 0.0f;
	}

	virtual bool IsStereoActiveThisFrame() const
	{
		return false;
	}

	virtual void SetFlashlightState( const FlashlightState_t &state, const VMatrix &worldToTexture )
	{
	}

	virtual void SetFlashlightStateEx( const FlashlightState_t &state, const VMatrix &worldToTexture, ITexture *pFlashlightDepthTexture )
	{
	}
	
	virtual bool IsCascadedShadowMapping() const
	{
		return false;
	}
	
	virtual void SetCascadedShadowMapping( bool bEnable )
	{
		bEnable;
	}

	virtual void SetCascadedShadowMappingState( const CascadedShadowMappingState_t &state, ITexture *pDepthTextureAtlas )
	{
		state, pDepthTextureAtlas;
	}

	virtual const CascadedShadowMappingState_t &GetCascadedShadowMappingState( ITexture **pDepthTextureAtlas, bool bLightMapScale = false ) const
	{
		static CascadedShadowMappingState_t dummyState;
		return dummyState;
	}

	virtual const FlashlightState_t &GetFlashlightState( VMatrix &worldToTexture ) const 
	{
		static FlashlightState_t  blah;
		return blah;
	}

	virtual const FlashlightState_t &GetFlashlightStateEx( VMatrix &worldToTexture, ITexture **pFlashlightDepthTexture ) const 
	{
		static FlashlightState_t  blah;
		return blah;
	}

	virtual void GetFlashlightShaderInfo( bool *pShadowsEnabled, bool *pUberLight ) const
	{
		*pShadowsEnabled = false;
		*pUberLight = false;
	}
	
	virtual float GetFlashlightAmbientOcclusion( ) const { return 1.0f; }

	virtual void ClearVertexAndPixelShaderRefCounts()
	{
	}

	virtual void PurgeUnusedVertexAndPixelShaders()
	{
	}

	virtual void DrawInstances( int nCount, const MeshInstanceData_t *pInstanceData ) {}

	virtual bool IsAAEnabled() const
	{
		return false;
	}

	virtual int GetVertexTextureCount() const
	{
		return 0;
	}

	virtual int GetMaxVertexTextureDimension() const
	{
		return 0;
	}

	virtual int  MaxTextureDepth() const
	{
		return 0;
	}

	// Sets morph target factors
	virtual void SetFlexWeights( int nFirstWeight, int nCount, const MorphWeight_t* pWeights )
	{
	}

	// NOTE: Stuff after this is added after shipping HL2.
	ITexture *GetRenderTargetEx( int nRenderTargetID ) const
	{
		return NULL;
	}

	void SetToneMappingScaleLinear( const Vector &scale )
	{
	}

	const Vector &GetToneMappingScaleLinear( void ) const
	{
		static Vector dummy;
		return dummy;
	}

	// For dealing with device lost in cases where SwapBuffers isn't called all the time (Hammer)
	virtual void HandleDeviceLost()
	{
	}

	virtual void EnableLinearColorSpaceFrameBuffer( bool bEnable )
	{
	}

	// Lets the shader know about the full-screen texture so it can 
	virtual void SetFullScreenTextureHandle( ShaderAPITextureHandle_t h )
	{
	}

	void SetFloatRenderingParameter(int parm_number, float value)
	{
	}

	void SetIntRenderingParameter(int parm_number, int value)
	{
	}
	void SetTextureRenderingParameter(int parm_number, ITexture *pTexture)
	{
	}
	void SetVectorRenderingParameter(int parm_number, Vector const &value)
	{
	}

	float GetFloatRenderingParameter(int parm_number) const
	{
		return 0;
	}

	int GetIntRenderingParameter(int parm_number) const
	{
		return 0;
	}

	ITexture *GetTextureRenderingParameter(int parm_number) const
	{
		return NULL;
	}

	Vector GetVectorRenderingParameter(int parm_number) const
	{
		return Vector(0,0,0);
	}

	// Methods related to stencil
	void SetStencilState( const ShaderStencilState_t &state )
	{
	}

	void ClearStencilBufferRectangle( int xmin, int ymin, int xmax, int ymax,int value)
	{
	}

	virtual void GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices )
	{
		*pMaxVerts = 32768;
		*pMaxIndices = 32768;
	}

	// Returns the max possible vertices + indices to render in a single draw call
	virtual int GetMaxVerticesToRender( IMaterial *pMaterial )
	{
		return 32768;
	}

	virtual int GetMaxIndicesToRender( )
	{
		return 32768;
	}
	virtual int CompareSnapshots( StateSnapshot_t snapshot0, StateSnapshot_t snapshot1 ) { return 0; }

	virtual void DisableAllLocalLights() {}

	virtual bool SupportsMSAAMode( int nMSAAMode ) { return false; }

	virtual bool SupportsCSAAMode( int nNumSamples, int nQualityLevel ) { return false; }

	// Hooks for firing PIX events from outside the Material System...
	virtual void BeginPIXEvent( unsigned long color, const char *szName ) {}
	virtual void EndPIXEvent() {}
	virtual void SetPIXMarker( unsigned long color, const char *szName ) {}

	virtual void ComputeVertexDescription( unsigned char* pBuffer, VertexFormat_t vertexFormat, MeshDesc_t& desc ) const {}
	virtual int VertexFormatSize( VertexFormat_t vertexFormat ) const { return 0; }

	virtual bool SupportsShadowDepthTextures() { return false; }

	virtual bool SupportsFetch4() { return false; }

	virtual int NeedsShaderSRGBConversion(void) const { return 0; }
	virtual bool UsesSRGBCorrectBlending() const { return false; }

	virtual bool HasFastVertexTextures() const { return false; }
	virtual bool ActualHasFastVertexTextures() const { return false; }

	virtual void SetShadowDepthBiasFactors( float fShadowSlopeScaleDepthBias, float fShadowDepthBias ) {}

	virtual void SetDisallowAccess( bool ) {}
	virtual void EnableShaderShaderMutex( bool ) {}
	virtual void ShaderLock() {}
	virtual void ShaderUnlock() {}

// ------------ New Vertex/Index Buffer interface ----------------------------
	void BindVertexBuffer( int streamID, IVertexBuffer *pVertexBuffer, int nOffsetInBytes, int nFirstVertex, int nVertexCount, VertexFormat_t fmt, int nRepetitions1 )
	{
	}
	void BindIndexBuffer( IIndexBuffer *pIndexBuffer, int nOffsetInBytes )
	{
	}
	void Draw( MaterialPrimitiveType_t primitiveType, int firstIndex, int numIndices )
	{
	}
// ------------ End ----------------------------

	virtual int  GetVertexBufferCompression( void ) const { return 0; };

	virtual bool ShouldWriteDepthToDestAlpha( void ) const { return false; };
#ifdef _GAMECONSOLE
	// Vitaliy: need HDR to run with -noshaderapi on console
	virtual bool SupportsHDRMode( HDRType_t nMode ) const { return nMode == HDR_TYPE_NONE || nMode == HDR_TYPE_INTEGER; }
#else
	virtual bool SupportsHDRMode( HDRType_t nMode ) const { return false; }
#endif
	virtual bool IsDX10Card() const { return false; };

	void PushDeformation( const DeformationBase_t *pDeformation )
	{
	}

	virtual void PopDeformation( )
	{
	}

	int GetNumActiveDeformations( ) const
	{
		return 0;
	}

	// for shaders to set vertex shader constants. returns a packed state which can be used to set the dynamic combo
	int GetPackedDeformationInformation( int nMaskOfUnderstoodDeformations,
										 float *pConstantValuesOut,
										 int nBufferSize,
										 int nMaximumDeformations,
										 int *pNumDefsOut ) const
	{
		*pNumDefsOut = 0;
		return 0;
	}

	void SetStandardTextureHandle(StandardTextureId_t,ShaderAPITextureHandle_t)
	{
	}

	virtual void ExecuteCommandBuffer( uint8 *pData )
	{
	}
	virtual bool GetHDREnabled( void ) const { return true; }
	virtual void SetHDREnabled( bool bEnable ) {}

	virtual void SetTextureFilterMode( Sampler_t sampler, TextureFilterMode_t nMode )
	{
	}

	virtual void SetScreenSizeForVPOS( int pshReg ) {}
	virtual void SetVSNearAndFarZ( int vshReg ) {}
	virtual float GetFarZ() { return 1000.0f; }
	
	virtual void EnableSinglePassFlashlightMode( bool bEnable ) {}
	virtual bool SinglePassFlashlightModeEnabled( void ) { return false; }
	virtual void FlipCulling( bool bFlipCulling ) {}

	virtual void UpdateGameTime( float flTime ) {}
	
	virtual bool IsStereoSupported() const { return false; }
	virtual void UpdateStereoTexture( ShaderAPITextureHandle_t texHandle, bool *pStereoActiveThisFrame ) {}
	virtual void SetSRGBWrite( bool bState ) {}

	void PrintfVA( char *fmt, va_list vargs ) {}
	void Printf( char *fmt, ... ) {}
	float Knob( char *knobname, float *setvalue = NULL ) { return 0.0f; };
	void AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics ) {}
	
	virtual void SpinPresent( uint nFrames ){}
	virtual void AntiAliasingHint( int nHint ) {}

	virtual bool SupportsCascadedShadowMapping() const { return true; }
	virtual CSMQualityMode_t GetCSMQuality() const { return CSMQUALITY_VERY_LOW; }
	virtual bool SupportsBilinearPCFSampling() const { return true; }
	virtual CSMShaderMode_t GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const { nQualityLevel; return CSMSHADERMODE_LOW_OR_VERY_LOW; }
	virtual void SetCSMAccurateBlending( bool bEnable ) {}
	virtual bool GetCSMAccurateBlending() const { return true; }

	virtual bool SupportsResolveDepth() const {	return false; }
	virtual bool HasFullResolutionDepthTexture() const { return false; }

private:
	enum
	{
		TRANSLUCENT = 0x1,
		ALPHATESTED = 0x2,
		VERTEX_AND_PIXEL_SHADERS = 0x4,
		DEPTHWRITE = 0x8,
	};

	CPS4Mesh m_Mesh;

	void EnableAlphaToCoverage() {} ;
	void DisableAlphaToCoverage() {} ;

	ImageFormat GetShadowDepthTextureFormat() { return IMAGE_FORMAT_UNKNOWN; };
	ImageFormat GetHighPrecisionShadowDepthTextureFormat() { return IMAGE_FORMAT_UNKNOWN; };
	ImageFormat GetNullTextureFormat() { return IMAGE_FORMAT_UNKNOWN; };

	float GetLightMapScaleFactor() const { return 1.0f; }
	ShaderAPITextureHandle_t FindTexture( const char *pDebugName ) { return INVALID_SHADERAPI_TEXTURE_HANDLE;};
	void GetTextureDimensions( ShaderAPITextureHandle_t hTexture, int &nWidth, int &nHeight, int &nDepth ) {};

	ShaderAPITextureHandle_t GetStandardTextureHandle(StandardTextureId_t id) { return INVALID_SHADERAPI_TEXTURE_HANDLE; }
};


//-----------------------------------------------------------------------------
// Class Factory
//-----------------------------------------------------------------------------

static CShaderAPIPS4 g_ShaderAPIPS4;
static CShaderShadowPS4 g_ShaderShadow;

// FIXME: Remove; it's for backward compat with the materialsystem only for now
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIPS4, IShaderAPI, 
									SHADERAPI_INTERFACE_VERSION, g_ShaderAPIPS4 )

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderShadowPS4, IShaderShadow, 
								SHADERSHADOW_INTERFACE_VERSION, g_ShaderShadow )

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIPS4, IMaterialSystemHardwareConfig, 
				MATERIALSYSTEM_HARDWARECONFIG_INTERFACE_VERSION, g_ShaderAPIPS4 )

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIPS4, IDebugTextureInfo, 
				DEBUG_TEXTURE_INFO_VERSION, g_ShaderAPIPS4 )


//-----------------------------------------------------------------------------
// The main GL Shader util interface
//-----------------------------------------------------------------------------
IShaderUtil* g_pShaderUtil;
static uint32 s_PS4ClearColor = 0xff000000u;
static uint32 s_PS4ModifyTexture = 0;
static unsigned s_PS4IndexedRasterizedPixels = 0;


//-----------------------------------------------------------------------------
// Factory to return from SetMode
//-----------------------------------------------------------------------------
static void* ShaderInterfaceFactory( const char *pInterfaceName, int *pReturnCode )
{
	if ( pReturnCode )
	{
		*pReturnCode = IFACE_OK;
	}
	if ( !Q_stricmp( pInterfaceName, SHADER_DEVICE_INTERFACE_VERSION ) )
		return static_cast< IShaderDevice* >( &s_ShaderDevicePS4 );
	if ( !Q_stricmp( pInterfaceName, SHADERAPI_INTERFACE_VERSION ) )
		return static_cast< IShaderAPI* >( &g_ShaderAPIPS4 );
	if ( !Q_stricmp( pInterfaceName, SHADERSHADOW_INTERFACE_VERSION ) )
		return static_cast< IShaderShadow* >( &g_ShaderShadow );

	if ( pReturnCode )
	{
		*pReturnCode = IFACE_FAILED;
	}
	return NULL;
}


//-----------------------------------------------------------------------------
//
// CShaderDeviceMgrPS4
//
//-----------------------------------------------------------------------------
bool CShaderDeviceMgrPS4::Connect( CreateInterfaceFn factory )
{
	// So others can access it
	g_pShaderUtil = (IShaderUtil*)factory( SHADER_UTIL_INTERFACE_VERSION, NULL );

	return true;
}

void CShaderDeviceMgrPS4::Disconnect()
{
	g_pShaderUtil = NULL;
}

void *CShaderDeviceMgrPS4::QueryInterface( const char *pInterfaceName )
{
	if ( !Q_stricmp( pInterfaceName, SHADER_DEVICE_MGR_INTERFACE_VERSION ) )
		return static_cast< IShaderDeviceMgr* >( this );
	if ( !Q_stricmp( pInterfaceName, MATERIALSYSTEM_HARDWARECONFIG_INTERFACE_VERSION ) )
		return static_cast< IMaterialSystemHardwareConfig* >( &g_ShaderAPIPS4 );
	return NULL;
}

InitReturnVal_t CShaderDeviceMgrPS4::Init()
{
	const int result = PS4GnmRenderer::Initialize();
	if ( result < 0 )
	{
		Warning( "PS4 ShaderDeviceMgr: VideoOut/GNM initialization failed: %d\n", result );
		return INIT_FAILED;
	}
	return INIT_OK;
}

void CShaderDeviceMgrPS4::Shutdown()
{
	const int result = PS4GnmRenderer::Shutdown();
	if ( result < 0 ) Warning( "PS4 ShaderDeviceMgr: GPU/display retirement failed: %d\n", result );
}

// Sets the adapter
bool CShaderDeviceMgrPS4::SetAdapter( int nAdapter, int nFlags )
{
	return nAdapter == 0;
}

// FIXME: Is this a public interface? Might only need to be private to shaderapi
CreateInterfaceFn CShaderDeviceMgrPS4::SetMode( void *hWnd, int nAdapter, const ShaderDeviceInfo_t& mode ) 
{
	if ( nAdapter != 0 || !PS4GnmRenderer::IsReady() ) return NULL;
	int width = 0, height = 0;
	if ( !PS4GnmRenderer::Dimensions( width, height ) ) return NULL;
	if ( ( mode.m_DisplayMode.m_nWidth && mode.m_DisplayMode.m_nWidth != width ) ||
	     ( mode.m_DisplayMode.m_nHeight && mode.m_DisplayMode.m_nHeight != height ) ||
	     mode.m_nAASamples > 1 ) return NULL;
	return ShaderInterfaceFactory;
}

// Gets the number of adapters...
int	 CShaderDeviceMgrPS4::GetAdapterCount() const
{
	return 1;
}

bool CShaderDeviceMgrPS4::GetRecommendedVideoConfig( int nAdapter, KeyValues *pKeyValues ) 
{
	return true;
}

bool CShaderDeviceMgrPS4::GetRecommendedConfigurationInfo( int nAdapter, int nDXLevel, KeyValues *pKeyValues ) 
{
	return true;
}

// Returns info about each adapter
void CShaderDeviceMgrPS4::GetAdapterInfo( int adapter, MaterialAdapterInfo_t& info ) const
{
	memset( &info, 0, sizeof( info ) );
	info.m_nDXSupportLevel = 90;
}

// Returns the number of modes
int	 CShaderDeviceMgrPS4::GetModeCount( int nAdapter ) const
{
	return nAdapter == 0 && PS4GnmRenderer::IsReady() ? 1 : 0;
}

// Returns mode information..
void CShaderDeviceMgrPS4::GetModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter, int nMode ) const
{
	if ( nAdapter == 0 && nMode == 0 ) GetCurrentModeInfo( pInfo, nAdapter );
}

void CShaderDeviceMgrPS4::GetCurrentModeInfo( ShaderDisplayMode_t* pInfo, int nAdapter ) const
{
	if ( !pInfo || nAdapter != 0 ) return;
	int width = 0, height = 0;
	if ( !PS4GnmRenderer::Dimensions( width, height ) ) return;
	pInfo->m_nWidth = width;
	pInfo->m_nHeight = height;
	pInfo->m_Format = IMAGE_FORMAT_RGBA8888;
	PS4DisplayInfo_t info = {};
	if ( PS4_GetDisplayInfo( &info ) >= 0 )
	{
		if ( info.refreshCode == 3 ) { pInfo->m_nRefreshRateNumerator = 60000; pInfo->m_nRefreshRateDenominator = 1001; }
		else if ( info.refreshCode == 2 ) { pInfo->m_nRefreshRateNumerator = 50; pInfo->m_nRefreshRateDenominator = 1; }
	}
}


//-----------------------------------------------------------------------------
//
// Shader device empty
//
//-----------------------------------------------------------------------------
void CShaderDevicePS4::GetWindowSize( int &width, int &height ) const
{
	PS4GnmRenderer::Dimensions( width, height );
}

void CShaderDevicePS4::GetBackBufferDimensions( int& width, int& height ) const
{
	PS4GnmRenderer::Dimensions( width, height );
}

// Use this to spew information about the 3D layer 
void CShaderDevicePS4::SpewDriverInfo() const
{
	Warning("PS4 native GNM + VideoOut device (clear/present path)\n");
}

// Creates/ destroys a child window
bool CShaderDevicePS4::AddView( void* hwnd )
{
	return true;
}

void CShaderDevicePS4::RemoveView( void* hwnd )
{
}

// Activates a view
void CShaderDevicePS4::SetView( void* hwnd )
{
}

void CShaderDevicePS4::ReleaseResources( bool bReleaseManagedResources /*= true*/ )
{
}

void CShaderDevicePS4::ReacquireResources()
{
}

// Creates/destroys Mesh
IMesh* CShaderDevicePS4::CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial * pMaterial, VertexStreamSpec_t *pStreamSpec )
{
	CPS4Mesh *mesh = new CPS4Mesh(false);
	mesh->Configure(fmt, pMaterial);
	return mesh;
}

void CShaderDevicePS4::DestroyStaticMesh( IMesh* mesh )
{
	if (mesh && mesh != &m_Mesh && mesh != &m_DynamicMesh)
		delete static_cast<CPS4Mesh *>(mesh);
}

// Creates/destroys static vertex + index buffers
IVertexBuffer *CShaderDevicePS4::CreateVertexBuffer( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount, const char *pTextureBudgetGroup )
{
	CPS4Mesh &mesh = ( type == SHADER_BUFFER_TYPE_STATIC || type == SHADER_BUFFER_TYPE_STATIC_TEMP ) ? m_Mesh : m_DynamicMesh;
	mesh.Configure(fmt);
	return &mesh;
}

void CShaderDevicePS4::DestroyVertexBuffer( IVertexBuffer *pVertexBuffer )
{

}

IIndexBuffer *CShaderDevicePS4::CreateIndexBuffer( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt, int nIndexCount, const char *pTextureBudgetGroup )
{
	switch( bufferType )
	{
	case SHADER_BUFFER_TYPE_STATIC:
	case SHADER_BUFFER_TYPE_STATIC_TEMP:
		return &m_Mesh;
	default:
		Assert( 0 );
	case SHADER_BUFFER_TYPE_DYNAMIC:
	case SHADER_BUFFER_TYPE_DYNAMIC_TEMP:
		return &m_DynamicMesh;
	}
}

void CShaderDevicePS4::DestroyIndexBuffer( IIndexBuffer *pIndexBuffer )
{

}

IVertexBuffer *CShaderDevicePS4::GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered )
{
	m_DynamicMesh.Configure(vertexFormat);
	return &m_DynamicMesh;
}

IIndexBuffer *CShaderDevicePS4::GetDynamicIndexBuffer()
{
	return &m_DynamicMesh;
}



//-----------------------------------------------------------------------------
//
// The empty mesh...
//
//-----------------------------------------------------------------------------
CPS4Mesh::CPS4Mesh( bool bIsDynamic ) : m_format( VERTEX_POSITION ),
	m_material( NULL ), m_primitive( MATERIAL_TRIANGLES ),
	m_vertexStride( 12 ), m_vertexCapacity( 0 ), m_vertexCount( 0 ),
	m_indexCapacity( 0 ), m_indexCount( 0 ), m_hasVertexDesc(false),
	m_hasIndexDesc(false), m_preparedDraws(0), m_bIsDynamic( bIsDynamic )
{
	memset( m_dummyAttribute, 0, sizeof(m_dummyAttribute) );
	memset( &m_lastVertexDesc, 0, sizeof(m_lastVertexDesc) );
	memset( &m_lastIndexDesc, 0, sizeof(m_lastIndexDesc) );
}

CPS4Mesh::~CPS4Mesh()
{
	// Indexed PM4 is only encoded at this stage. Once the renderer starts
	// submitting Source draws, a retirement fence must precede these releases.
	PS4_ReleaseGPUBuffer( &m_commandBuffer );
	PS4_ReleaseGPUBuffer( &m_indexBuffer );
	PS4_ReleaseGPUBuffer( &m_vertexBuffer );
}

void CPS4Mesh::Configure( VertexFormat_t format, IMaterial *material )
{
	if ( m_format != format )
	{
		m_vertexCount = m_indexCount = 0;
		m_hasVertexDesc = m_hasIndexDesc = false;
		m_vertexStride = ComputeVertexStride( format );
		m_format = format;
	}
	if ( material ) m_material = material;
}

int CPS4Mesh::ComputeVertexStride( VertexFormat_t format ) const
{
	// Validated native linear layout for a small Source vertex subset. Complex
	// skinning, packed normals, tangents and secondary UVs require GNM layouts.
	if ( !( format & VERTEX_POSITION ) ||
		( VertexFlags(format) & ~( VERTEX_POSITION | VERTEX_NORMAL | VERTEX_COLOR |
		   VERTEX_SPECULAR | VERTEX_FORMAT_USE_EXACT_FORMAT ) ) ||
		NumBoneWeights(format) || UserDataSize(format) ||
		CompressionType(format) != VERTEX_COMPRESSION_NONE ) return 0;
	for (int i=1; i<VERTEX_MAX_TEXTURE_COORDINATES; ++i)
		if (TexCoordSize(i,format)) return 0;
	const int uv = TexCoordSize(0,format);
	if (uv > 4) return 0;
	return 12 + ((format & VERTEX_NORMAL) ? 12 : 0) +
	       ((format & VERTEX_COLOR) ? 4 : 0) +
	       ((format & VERTEX_SPECULAR) ? 4 : 0) + uv * 4;
}

bool CPS4Mesh::ReserveVertices(int capacity, bool preserve)
{
	if ( capacity <= m_vertexCapacity && m_vertexBuffer.address ) return true;
	if ( capacity <= 0 || capacity > 65536 || m_vertexStride <= 0 ||
		static_cast<size_t>(capacity) * m_vertexStride > 4u * 1024u * 1024u ) return false;
	PS4GPUBuffer_t replacement;
	if ( PS4_AllocateGPUBuffer( &replacement, static_cast<size_t>(capacity) * m_vertexStride,
		16384, false ) < 0 ) return false;
	if ( preserve && m_vertexBuffer.address && m_vertexCount > 0 )
		memcpy(replacement.address, m_vertexBuffer.address,
			static_cast<size_t>(m_vertexCount) * m_vertexStride);
	if ( PS4_ReleaseGPUBuffer( &m_vertexBuffer ) < 0 )
	{
		PS4_ReleaseGPUBuffer(&replacement);
		return false;
	}
	m_vertexBuffer.address = replacement.address;
	m_vertexBuffer.directOffset = replacement.directOffset;
	m_vertexBuffer.requestedBytes = replacement.requestedBytes;
	m_vertexBuffer.allocatedBytes = replacement.allocatedBytes;
	m_vertexCapacity = capacity;
	return true;
}

bool CPS4Mesh::ReserveIndices(int capacity, bool preserve)
{
	if ( capacity <= m_indexCapacity && m_indexBuffer.address ) return true;
	if ( capacity <= 0 || capacity > 262144 ) return false;
	PS4GPUBuffer_t replacement;
	if ( PS4_AllocateGPUBuffer( &replacement, static_cast<size_t>(capacity) * sizeof(uint16),
		16384, false ) < 0 ) return false;
	if ( preserve && m_indexBuffer.address && m_indexCount > 0 )
		memcpy(replacement.address, m_indexBuffer.address,
			static_cast<size_t>(m_indexCount) * sizeof(uint16));
	if ( PS4_ReleaseGPUBuffer( &m_indexBuffer ) < 0 )
	{
		PS4_ReleaseGPUBuffer(&replacement);
		return false;
	}
	m_indexBuffer.address = replacement.address;
	m_indexBuffer.directOffset = replacement.directOffset;
	m_indexBuffer.requestedBytes = replacement.requestedBytes;
	m_indexBuffer.allocatedBytes = replacement.allocatedBytes;
	m_indexCapacity = capacity;
	return true;
}

bool CPS4Mesh::Lock( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc )
{
	memset( &desc, 0, sizeof(desc) );
	if ( nMaxIndexCount <= 0 || nMaxIndexCount > 262144 ) return false;
	const int first = bAppend ? m_indexCount : 0;
	if ( first > 262144 - nMaxIndexCount ||
		!ReserveIndices( first + nMaxIndexCount, bAppend ) ) return false;
	if ( !bAppend ) m_indexCount = 0;
	desc.m_nFirstIndex = first;
	desc.m_nOffset = first * sizeof(uint16);
	desc.m_nIndexSize = 1; // Source convention: active index buffer, not byte size.
	desc.m_pIndices = reinterpret_cast<unsigned short *>(
		static_cast<unsigned char *>(m_indexBuffer.address) + desc.m_nOffset);
	m_lastIndexDesc = desc;
	m_hasIndexDesc = true;
	return true;
}

void CPS4Mesh::Unlock( int nWrittenIndexCount, IndexDesc_t& desc )
{
	if (!desc.m_nIndexSize || nWrittenIndexCount < 0 ||
		nWrittenIndexCount > m_indexCapacity - static_cast<int>(desc.m_nFirstIndex))
	{
		Warning("PS4 invalid mesh index unlock\n");
		return;
	}
	m_indexCount = static_cast<int>(desc.m_nFirstIndex) + nWrittenIndexCount;
}

void CPS4Mesh::ModifyBegin( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc )
{
	Lock( nIndexCount, false, desc );
}

void CPS4Mesh::ModifyEnd( IndexDesc_t& desc )
{
}

void CPS4Mesh::Spew( int nIndexCount, const IndexDesc_t & desc )
{
}

void CPS4Mesh::ValidateData( int nIndexCount, const IndexDesc_t &desc )
{
}

bool CPS4Mesh::Lock( int nVertexCount, bool bAppend, VertexDesc_t &desc )
{
	memset( &desc, 0, sizeof(desc) );
	if ( nVertexCount <= 0 || nVertexCount > 65536 || m_vertexStride <= 0 )
		return false;
	const int first = bAppend ? m_vertexCount : 0;
	if ( first > 65536 - nVertexCount ||
		!ReserveVertices( first + nVertexCount, bAppend ) ) return false;
	if ( !bAppend ) m_vertexCount = 0;
	unsigned char *vertex = static_cast<unsigned char *>(m_vertexBuffer.address) +
		static_cast<size_t>(first) * m_vertexStride;
	unsigned char *dummy = m_dummyAttribute;
	int offset = 0;
	desc.m_pPosition = reinterpret_cast<float *>(vertex + offset);
	desc.m_VertexSize_Position = m_vertexStride;
	offset += 3 * sizeof(float);
	desc.m_pNormal = reinterpret_cast<float *>(dummy);
	if (m_format & VERTEX_NORMAL)
	{
		desc.m_pNormal = reinterpret_cast<float *>(vertex + offset);
		desc.m_VertexSize_Normal = m_vertexStride;
		offset += 3 * sizeof(float);
	}
	desc.m_pColor = dummy;
	if (m_format & VERTEX_COLOR)
	{
		desc.m_pColor = vertex + offset;
		desc.m_VertexSize_Color = m_vertexStride;
		offset += 4;
	}
	desc.m_pSpecular = dummy;
	if (m_format & VERTEX_SPECULAR)
	{
		desc.m_pSpecular = vertex + offset;
		desc.m_VertexSize_Specular = m_vertexStride;
		offset += 4;
	}
	for (int i=0; i<VERTEX_MAX_TEXTURE_COORDINATES; ++i)
	{
		desc.m_pTexCoord[i] = reinterpret_cast<float *>(dummy);
		if (i == 0 && TexCoordSize(i,m_format) > 0)
		{
			desc.m_pTexCoord[i] = reinterpret_cast<float *>(vertex + offset);
			desc.m_VertexSize_TexCoord[i] = m_vertexStride;
			offset += TexCoordSize(i,m_format) * sizeof(float);
		}
	}
	desc.m_pBoneWeight = reinterpret_cast<float *>(dummy);
	desc.m_pBoneMatrixIndex = dummy;
	desc.m_pTangentS = reinterpret_cast<float *>(dummy);
	desc.m_pTangentT = reinterpret_cast<float *>(dummy);
	desc.m_pUserData = reinterpret_cast<float *>(dummy);
	desc.m_pWrinkle = reinterpret_cast<float *>(dummy);
	desc.m_NumBoneWeights = 0;
	desc.m_CompressionType = VERTEX_COMPRESSION_NONE;
	desc.m_ActualVertexSize = m_vertexStride;
	desc.m_nFirstVertex = first;
	desc.m_nOffset = static_cast<unsigned int>(first * m_vertexStride);
	m_lastVertexDesc = desc;
	m_hasVertexDesc = true;
	return true;
}

void CPS4Mesh::Unlock( int nVertexCount, VertexDesc_t &desc )
{
	if ( nVertexCount < 0 || desc.m_ActualVertexSize != m_vertexStride ||
		nVertexCount > m_vertexCapacity - desc.m_nFirstVertex )
	{
		Warning("PS4 invalid mesh vertex unlock\n");
		return;
	}
	m_vertexCount = desc.m_nFirstVertex + nVertexCount;
}

void CPS4Mesh::Spew( int nVertexCount, const VertexDesc_t &desc ) 
{
}

void CPS4Mesh::ValidateData( int nVertexCount, const VertexDesc_t & desc )
{
}

void CPS4Mesh::LockMesh( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings )
{
	Lock( numVerts, false, *static_cast<VertexDesc_t*>( &desc ) );
	Lock( numIndices, false, *static_cast<IndexDesc_t*>( &desc ) );
}

void CPS4Mesh::UnlockMesh( int numVerts, int numIndices, MeshDesc_t& desc )
{
	Unlock(numVerts, *static_cast<VertexDesc_t *>(&desc));
	Unlock(numIndices, *static_cast<IndexDesc_t *>(&desc));
}

void CPS4Mesh::ModifyBeginEx( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )
{
	memset( &desc, 0, sizeof(desc) );
	if ( !m_hasVertexDesc || !m_hasIndexDesc || firstVertex < 0 || numVerts < 0 ||
		firstIndex < 0 || numIndices < 0 || firstVertex > m_vertexCount ||
		numVerts > m_vertexCount - firstVertex || firstIndex > m_indexCount ||
		numIndices > m_indexCount - firstIndex )
	{
		Warning("PS4 invalid mesh modify range\n");
		return;
	}
	VertexDesc_t &v = *static_cast<VertexDesc_t *>(&desc);
	IndexDesc_t &i = *static_cast<IndexDesc_t *>(&desc);
	v = m_lastVertexDesc;
	i = m_lastIndexDesc;
	const ptrdiff_t vdelta = static_cast<ptrdiff_t>(firstVertex - v.m_nFirstVertex) * m_vertexStride;
#define PS4_SHIFT_VERTEX_FIELD( ptr, field ) do { if (v.field) \
	ptr = reinterpret_cast<decltype(ptr)>(reinterpret_cast<unsigned char *>(ptr) + vdelta); } while(0)
	PS4_SHIFT_VERTEX_FIELD(v.m_pPosition, m_VertexSize_Position);
	PS4_SHIFT_VERTEX_FIELD(v.m_pNormal, m_VertexSize_Normal);
	PS4_SHIFT_VERTEX_FIELD(v.m_pColor, m_VertexSize_Color);
	PS4_SHIFT_VERTEX_FIELD(v.m_pSpecular, m_VertexSize_Specular);
	for (int t = 0; t < VERTEX_MAX_TEXTURE_COORDINATES; ++t)
		if (v.m_VertexSize_TexCoord[t])
			v.m_pTexCoord[t] = reinterpret_cast<float *>(reinterpret_cast<unsigned char *>(v.m_pTexCoord[t]) + vdelta);
#undef PS4_SHIFT_VERTEX_FIELD
	v.m_nFirstVertex = firstVertex;
	v.m_nOffset = firstVertex * m_vertexStride;
	i.m_pIndices += (firstIndex - static_cast<int>(i.m_nFirstIndex));
	i.m_nFirstIndex = firstIndex;
	i.m_nOffset = firstIndex * sizeof(uint16);
}

void CPS4Mesh::ModifyBegin( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )
{
	ModifyBeginEx( false, firstVertex, numVerts, firstIndex, numIndices, desc );
}

void CPS4Mesh::ModifyEnd( MeshDesc_t& desc )
{
}

// returns the # of vertices (static meshes only)
int CPS4Mesh::VertexCount() const
{
	return m_vertexCount;
}

// Sets the primitive type
void CPS4Mesh::SetPrimitiveType( MaterialPrimitiveType_t type )
{
	m_primitive = type;
}

// Draws the entire mesh
void CPS4Mesh::Draw( int firstIndex, int numIndices )
{
	// IMesh::Draw(-1,0) is Source's normal 'draw entire mesh' convention.
	if (firstIndex == -1) firstIndex = 0;
	if (!m_indexBuffer.address || !m_vertexBuffer.address || m_vertexCount <= 0 ||
	    m_primitive != MATERIAL_TRIANGLES || firstIndex < 0 ||
	    firstIndex > m_indexCount) return;
	const int requested = numIndices <= 0 ? m_indexCount - firstIndex : numIndices;
	if (requested < 3 || requested > m_indexCount - firstIndex || requested % 3) return;
	const uint16 *indices = reinterpret_cast<const uint16 *>(m_indexBuffer.address);
	for (int j = 0; j < requested; ++j)
		if (indices[firstIndex + j] >= m_vertexCount) return;
	if (!m_commandBuffer.address &&
		PS4_AllocateGPUBuffer(&m_commandBuffer, 16384, 16384, false) < 0) return;
	const int encoded = PS4_EncodeDrawIndexed16(static_cast<uint32 *>(m_commandBuffer.address),
		12, &m_indexBuffer, static_cast<size_t>(firstIndex) * sizeof(uint16), requested);
	if (encoded < 0) Warning("PS4 indexed Source mesh packet failed: %d\n", encoded);
	else ++m_preparedDraws;
	if (encoded == 0 && PS4GnmRenderer::IndexedDiagnosticEnabled())
	{
		unsigned rasterized = 0;
		const int status = PS4GnmRenderer::DrawIndexedDiagnostic(&m_indexBuffer,
			static_cast<size_t>(firstIndex) * sizeof(uint16), requested, &rasterized);
		if (status < 0)
			Warning("PS4 native Source-indexed diagnostic draw failed: %d\n", status);
		else
			s_PS4IndexedRasterizedPixels += rasterized;
	}
	// An encoded draw is not submitted until a GNM pipeline with a Source
	// vertex-fetch shader, descriptor layout and material PSO has been bound.
	// Normal game draws remain gated. The opt-in diagnostic explicitly binds
	// an embedded non-Source shader and its RG32F offscreen target instead.
}

void CPS4Mesh::Draw(CPrimList *pPrims, int nPrims)
{
	if (!pPrims || nPrims < 0) return;
	for(int p=0; p<nPrims; ++p)
		Draw(pPrims[p].m_FirstIndex, pPrims[p].m_NumIndices);
}

// Copy verts and/or indices to a mesh builder. This only works for temp meshes!
void CPS4Mesh::CopyToMeshBuilder( 
	int iStartVert,		// Which vertices to copy.
	int nVerts, 
	int iStartIndex,	// Which indices to copy.
	int nIndices, 
	int indexOffset,	// This is added to each index.
	CMeshBuilder &builder )
{
}

// Spews the mesh data
void CPS4Mesh::Spew( int numVerts, int numIndices, const MeshDesc_t & desc )
{
}

void CPS4Mesh::ValidateData( int numVerts, int numIndices, const MeshDesc_t & desc )
{
}

// gets the associated material
IMaterial* CPS4Mesh::GetMaterial()
{
	return m_material;
}

//-----------------------------------------------------------------------------
// The shader shadow interface
//-----------------------------------------------------------------------------
CShaderShadowPS4::CShaderShadowPS4()
{
	m_IsTranslucent = false;
	m_ForceOpaque = false;
	m_IsAlphaTested = false;
	m_bIsDepthWriteEnabled = true;
	m_bUsesVertexAndPixelShaders = false;
}

CShaderShadowPS4::~CShaderShadowPS4()
{
}

// Sets the default *shadow* state
void CShaderShadowPS4::SetDefaultState()
{
	m_IsTranslucent = false;
	m_ForceOpaque = false;
	m_IsAlphaTested = false;
	m_bIsDepthWriteEnabled = true;
	m_bUsesVertexAndPixelShaders = false;
}

// Methods related to depth buffering
void CShaderShadowPS4::DepthFunc( ShaderDepthFunc_t depthFunc )
{
}

void CShaderShadowPS4::EnableDepthWrites( bool bEnable )
{
	m_bIsDepthWriteEnabled = bEnable;
}

void CShaderShadowPS4::EnableDepthTest( bool bEnable )
{
}

void CShaderShadowPS4::EnablePolyOffset( PolygonOffsetMode_t nOffsetMode )
{
}

// Suppresses/activates color writing 
void CShaderShadowPS4::EnableColorWrites( bool bEnable )
{
}

// Suppresses/activates alpha writing 
void CShaderShadowPS4::EnableAlphaWrites( bool bEnable )
{
}

// Methods related to alpha blending
void CShaderShadowPS4::EnableBlending( bool bEnable )
{
	m_IsTranslucent = bEnable;
	m_ForceOpaque = false;
}

void CShaderShadowPS4::EnableBlendingForceOpaque( bool bEnable )
{
	m_IsTranslucent = bEnable;
	m_ForceOpaque = true;
}

void CShaderShadowPS4::BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}

// Alpha testing
void CShaderShadowPS4::EnableAlphaTest( bool bEnable )
{
	m_IsAlphaTested = bEnable;
}

void CShaderShadowPS4::AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef /* [0-1] */ )
{
}


// Wireframe/filled polygons
void CShaderShadowPS4::PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode )
{
}


// Back face culling
void CShaderShadowPS4::EnableCulling( bool bEnable )
{
}


// Alpha to coverage
void CShaderShadowPS4::EnableAlphaToCoverage( bool bEnable )
{
}

// Indicates the vertex format for use with a vertex shader
// The flags to pass in here come from the VertexFormatFlags_t enum
// If pTexCoordDimensions is *not* specified, we assume all coordinates
// are 2-dimensional
void CShaderShadowPS4::VertexShaderVertexFormat( unsigned int nFlags, 
												   int nTexCoordCount,
												   int* pTexCoordDimensions,
												   int nUserDataSize )
{
}

// Sets the vertex and pixel shaders
void CShaderShadowPS4::SetVertexShader( const char *pShaderName, int vshIndex )
{
	m_bUsesVertexAndPixelShaders = ( pShaderName != NULL );
}

void CShaderShadowPS4::EnableBlendingSeparateAlpha( bool bEnable )
{
}
void CShaderShadowPS4::SetPixelShader( const char *pShaderName, int pshIndex )
{
	m_bUsesVertexAndPixelShaders = ( pShaderName != NULL );
}

void CShaderShadowPS4::BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}



//-----------------------------------------------------------------------------
//
// Shader API Empty
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------

CShaderAPIPS4::CShaderAPIPS4()  : m_Mesh( true )
{
}

CShaderAPIPS4::~CShaderAPIPS4()
{
}


bool CShaderAPIPS4::DoRenderTargetsNeedSeparateDepthBuffer() const
{
	return false;
}

// Can we download textures?
bool CShaderAPIPS4::CanDownloadTextures() const
{
	return false;
}

// Used to clear the transition table when we know it's become invalid.
void CShaderAPIPS4::ClearSnapshots()
{
}

// Members of IMaterialSystemHardwareConfig
bool CShaderAPIPS4::HasDestAlphaBuffer() const
{
	return false;
}

bool CShaderAPIPS4::HasStencilBuffer() const
{
	return false;
}

int CShaderAPIPS4::MaxViewports() const
{
	return 1;
}

ShadowFilterMode_t CShaderAPIPS4::GetShadowFilterMode( bool bForceLowQualityShadows, bool bPS30 ) const
{
	bForceLowQualityShadows;
	bPS30;
	return SHADOWFILTERMODE_DEFAULT;
}

int CShaderAPIPS4::StencilBufferBits() const
{
	return 0;
}

int CShaderAPIPS4::GetFrameBufferColorDepth() const
{
	return 0;
}

int  CShaderAPIPS4::GetSamplerCount() const
{
	return 4;
}


int CShaderAPIPS4::GetVertexSamplerCount() const
{
	return 0;
}


bool CShaderAPIPS4::HasSetDeviceGammaRamp() const
{
	return false;
}

bool CShaderAPIPS4::SupportsCompressedTextures() const
{
	return false;
}

bool CShaderAPIPS4::SupportsStaticControlFlow() const
{
	// Yes, unconditionally unless we're on POSIX
	return !IsOpenGL();
}

VertexCompressionType_t CShaderAPIPS4::SupportsCompressedVertices() const
{
	return VERTEX_COMPRESSION_NONE;
}

int  CShaderAPIPS4::MaximumAnisotropicLevel() const
{
	return 0;
}

void CShaderAPIPS4::SetAnisotropicLevel( int nAnisotropyLevel )
{
}

int  CShaderAPIPS4::MaxTextureWidth() const
{
	// Should be big enough to cover all cases
	return 16384;
}

int  CShaderAPIPS4::MaxTextureHeight() const
{
	// Should be big enough to cover all cases
	return 16384;
}

int  CShaderAPIPS4::MaxTextureAspectRatio() const
{
	// Should be big enough to cover all cases
	return 16384;
}


int	 CShaderAPIPS4::TextureMemorySize() const
{
	// fake it
	return 1024 * 1024 * 1024;
}

int  CShaderAPIPS4::GetDXSupportLevel() const 
{ 
	return 95; 
}

bool CShaderAPIPS4::SupportsMipmappedCubemaps() const
{
	return true;
}

int	 CShaderAPIPS4::NumVertexShaderConstants() const
{
	return 128;
}

int	 CShaderAPIPS4::NumBooleanVertexShaderConstants() const
{
	return 0;
}

int	 CShaderAPIPS4::NumIntegerVertexShaderConstants() const
{
	return 0;
}

int	 CShaderAPIPS4::NumPixelShaderConstants() const
{
	return 8;
}

int	 CShaderAPIPS4::MaxNumLights() const
{
	return 4;
}

// This is the max dx support level supported by the card
int	CShaderAPIPS4::GetMaxDXSupportLevel() const
{
	return 90;
}

int	 CShaderAPIPS4::MaxVertexShaderBlendMatrices() const
{
	return 0;
}

int	CShaderAPIPS4::MaxUserClipPlanes() const
{
	return 0;
}

bool CShaderAPIPS4::SpecifiesFogColorInLinearSpace() const
{
	return false;
}

bool CShaderAPIPS4::SupportsSRGB() const
{
	return false;
}

bool CShaderAPIPS4::FakeSRGBWrite() const
{
	return false;
}

bool CShaderAPIPS4::CanDoSRGBReadFromRTs() const
{
	return true;
}

bool CShaderAPIPS4::SupportsGLMixedSizeTargets() const
{
	return false;
}

const char *CShaderAPIPS4::GetHWSpecificShaderDLLName() const
{
	return 0;
}

// Sets the default *dynamic* state
void CShaderAPIPS4::SetDefaultState()
{
}


// Returns the snapshot id for the shader state
StateSnapshot_t	 CShaderAPIPS4::TakeSnapshot( )
{
	StateSnapshot_t id = 0;
	if (g_ShaderShadow.m_IsTranslucent && !g_ShaderShadow.m_ForceOpaque)
		id |= TRANSLUCENT;
	if (g_ShaderShadow.m_IsAlphaTested)
		id |= ALPHATESTED;
	if (g_ShaderShadow.m_bUsesVertexAndPixelShaders)
		id |= VERTEX_AND_PIXEL_SHADERS;
	if (g_ShaderShadow.m_bIsDepthWriteEnabled)
		id |= DEPTHWRITE;
	return id;
}

// Returns true if the state snapshot is transparent
bool CShaderAPIPS4::IsTranslucent( StateSnapshot_t id ) const
{
	return (id & TRANSLUCENT) != 0; 
}

bool CShaderAPIPS4::IsAlphaTested( StateSnapshot_t id ) const
{
	return (id & ALPHATESTED) != 0; 
}

bool CShaderAPIPS4::IsDepthWriteEnabled( StateSnapshot_t id ) const
{
	return (id & DEPTHWRITE) != 0; 
}

bool CShaderAPIPS4::UsesVertexAndPixelShaders( StateSnapshot_t id ) const
{
	return (id & VERTEX_AND_PIXEL_SHADERS) != 0; 
}

// Gets the vertex format for a set of snapshot ids
VertexFormat_t CShaderAPIPS4::ComputeVertexFormat( int numSnapshots, StateSnapshot_t* pIds ) const
{
	return 0;
}

// Gets the vertex format for a set of snapshot ids
VertexFormat_t CShaderAPIPS4::ComputeVertexUsage( int numSnapshots, StateSnapshot_t* pIds ) const
{
	return 0;
}

// Uses a state snapshot
void CShaderAPIPS4::UseSnapshot( StateSnapshot_t snapshot )
{
}

// The shade mode
void CShaderAPIPS4::ShadeMode( ShaderShadeMode_t mode )
{
}

// Binds a particular material to render with
void CShaderAPIPS4::Bind( IMaterial* pMaterial )
{
}

// Cull mode
void CShaderAPIPS4::CullMode( MaterialCullMode_t cullMode )
{
}

void CShaderAPIPS4::FlipCullMode( void )
{
}

void CShaderAPIPS4::ForceDepthFuncEquals( bool bEnable )
{
}

// Forces Z buffering on or off
void CShaderAPIPS4::OverrideDepthEnable( bool bEnable, bool bDepthWriteEnable, bool bDepthTestEnable )
{
}

void CShaderAPIPS4::OverrideAlphaWriteEnable( bool bOverrideEnable, bool bAlphaWriteEnable )
{
}

void CShaderAPIPS4::OverrideColorWriteEnable( bool bOverrideEnable, bool bColorWriteEnable )
{
}

//legacy fast clipping linkage
void CShaderAPIPS4::SetHeightClipZ( float z )
{
}

void CShaderAPIPS4::SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode )
{
}

// Sets the lights
void CShaderAPIPS4::SetLights( int nCount, const LightDesc_t *pDesc )
{
}

// Sets lighting origin for the current model
void CShaderAPIPS4::SetLightingOrigin( Vector vLightingOrigin )
{
}

void CShaderAPIPS4::SetAmbientLightCube( Vector4D cube[6] )
{
}

// Gets the lightmap dimensions
void CShaderAPIPS4::GetLightmapDimensions( int *w, int *h )
{
	g_pShaderUtil->GetLightmapDimensions( w, h );
}

// Gets the dynamic mesh; note that you've got to render the mesh
// before calling this function a second time. Clients should *not*
// call DestroyStaticMesh on the mesh returned by this call.
IMesh* CShaderAPIPS4::GetDynamicMesh( IMaterial* pMaterial, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride )
{
	m_Mesh.Configure(VERTEX_POSITION, pMaterial);
	return &m_Mesh;
}

IMesh* CShaderAPIPS4::GetDynamicMeshEx( IMaterial* pMaterial, VertexFormat_t fmt, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride )
{
	m_Mesh.Configure(fmt, pMaterial);
	return &m_Mesh;
}

IMesh* CShaderAPIPS4::GetFlexMesh()
{
	return &m_Mesh;
}

// Begins a rendering pass that uses a state snapshot
void CShaderAPIPS4::BeginPass( StateSnapshot_t snapshot  )
{
}

// Renders a single pass of a material
void CShaderAPIPS4::RenderPass( const unsigned char *pInstanceCommandBuffer, int nPass, int nPassCount )
{
}

// stuff related to matrix stacks
void CShaderAPIPS4::MatrixMode( MaterialMatrixMode_t matrixMode )
{
}

void CShaderAPIPS4::PushMatrix()
{
}

void CShaderAPIPS4::PopMatrix()
{
}

void CShaderAPIPS4::LoadMatrix( float *m )
{
}

void CShaderAPIPS4::MultMatrix( float *m )
{
}

void CShaderAPIPS4::MultMatrixLocal( float *m )
{
}

void CShaderAPIPS4::GetActualProjectionMatrix( float *pMatrix )
{
}

void CShaderAPIPS4::GetMatrix( MaterialMatrixMode_t matrixMode, float *dst )
{
}

void CShaderAPIPS4::LoadIdentity( void )
{
}

void CShaderAPIPS4::LoadCameraToWorld( void )
{
}

void CShaderAPIPS4::Ortho( double left, double top, double right, double bottom, double zNear, double zFar )
{
}

void CShaderAPIPS4::PerspectiveX( double fovx, double aspect, double zNear, double zFar )
{
}

void CShaderAPIPS4::PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom, double top, double left, double right )
{
}

void CShaderAPIPS4::PickMatrix( int x, int y, int width, int height )
{
}

void CShaderAPIPS4::Rotate( float angle, float x, float y, float z )
{
}

void CShaderAPIPS4::Translate( float x, float y, float z )
{
}

void CShaderAPIPS4::Scale( float x, float y, float z )
{
}

void CShaderAPIPS4::ScaleXY( float x, float y )
{
}

// Fog methods...
void CShaderAPIPS4::FogMode( MaterialFogMode_t fogMode )
{
}

void CShaderAPIPS4::FogStart( float fStart )
{
}

void CShaderAPIPS4::FogEnd( float fEnd )
{
}

void CShaderAPIPS4::SetFogZ( float fogZ )
{
}
	
void CShaderAPIPS4::FogMaxDensity( float flMaxDensity )
{
}

void CShaderAPIPS4::GetFogDistances( float *fStart, float *fEnd, float *fFogZ )
{
}


void CShaderAPIPS4::SceneFogColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}


void CShaderAPIPS4::SceneFogMode( MaterialFogMode_t fogMode )
{
}

void CShaderAPIPS4::GetSceneFogColor( unsigned char *rgb )
{
}

MaterialFogMode_t CShaderAPIPS4::GetSceneFogMode( )
{
	return MATERIAL_FOG_NONE;
}

int CShaderAPIPS4::GetPixelFogCombo( )
{
	return 0;
}

void CShaderAPIPS4::FogColor3f( float r, float g, float b )
{
}

void CShaderAPIPS4::FogColor3fv( float const* rgb )
{
}

void CShaderAPIPS4::FogColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}

void CShaderAPIPS4::FogColor3ubv( unsigned char const* rgb )
{
}

void CShaderAPIPS4::SetViewports( int nCount, const ShaderViewport_t* pViewports, bool setImmediately /* = false*/ )
{
}

int CShaderAPIPS4::GetViewports( ShaderViewport_t* pViewports, int nMax ) const
{
	return 1;
}

// Sets the vertex and pixel shaders
void CShaderAPIPS4::SetVertexShaderIndex( int vshIndex )
{
}

void CShaderAPIPS4::SetPixelShaderIndex( int pshIndex )
{
}

// Sets the constant registers for vertex and pixel shaders
void CShaderAPIPS4::SetVertexShaderConstant( int var, float const* pVec, int numConst, bool bForce )
{
}

void CShaderAPIPS4::SetBooleanVertexShaderConstant( int var, BOOL const* pVec, int numConst, bool bForce )
{
}

void CShaderAPIPS4::SetIntegerVertexShaderConstant( int var, int const* pVec, int numConst, bool bForce )
{
}

void CShaderAPIPS4::SetPixelShaderConstant( int var, float const* pVec, int numConst, bool bForce )
{
}

void CShaderAPIPS4::SetBooleanPixelShaderConstant( int var, BOOL const* pVec, int numBools, bool bForce )
{
}

void CShaderAPIPS4::SetIntegerPixelShaderConstant( int var, int const* pVec, int numIntVecs, bool bForce )
{
}

void CShaderAPIPS4::InvalidateDelayedShaderConstants( void )
{
}

float CShaderAPIPS4::GammaToLinear_HardwareSpecific( float fGamma ) const
{
	return 0.0f;
}

float CShaderAPIPS4::LinearToGamma_HardwareSpecific( float fLinear ) const
{
	return 0.0f;
}

void CShaderAPIPS4::SetLinearToGammaConversionTextures( ShaderAPITextureHandle_t hSRGBWriteEnabledTexture, ShaderAPITextureHandle_t hIdentityTexture )
{
}


// Returns the nearest supported format
ImageFormat CShaderAPIPS4::GetNearestSupportedFormat( ImageFormat fmt, bool bFilteringRequired /* = true */ ) const
{
	switch ( fmt )
	{
	case IMAGE_FORMAT_RGBA8888:
	case IMAGE_FORMAT_BGRA8888:
	case IMAGE_FORMAT_DXT1:
	case IMAGE_FORMAT_DXT1_ONEBITALPHA:
	case IMAGE_FORMAT_DXT3:
	case IMAGE_FORMAT_DXT5:
	case IMAGE_FORMAT_ATI1N:
	case IMAGE_FORMAT_ATI2N:
		return fmt;
	default:
		return IMAGE_FORMAT_UNKNOWN;
	}
}

ImageFormat CShaderAPIPS4::GetNearestRenderTargetFormat( ImageFormat fmt ) const
{
	// GPU render-target descriptor setup is separate from linear texture staging.
	return IMAGE_FORMAT_UNKNOWN;
}

// Sets the texture state
void CShaderAPIPS4::BindTexture( Sampler_t stage, TextureBindFlags_t nBindFlags, ShaderAPITextureHandle_t textureHandle )
{
}

void CShaderAPIPS4::BindVertexTexture( VertexTextureSampler_t vtSampler, ShaderAPITextureHandle_t textureHandle )
{
}

void CShaderAPIPS4::ClearColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
	ClearColor4ub( r, g, b, 255 );
}

void CShaderAPIPS4::ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	s_PS4ClearColor = ( uint32(a) << 24 ) | ( uint32(b) << 16 ) |
	                 ( uint32(g) << 8 ) | uint32(r);
}

// Indicates we're going to be modifying this texture
// TexImage2D, TexSubImage2D, TexWrap, TexMinFilter, and TexMagFilter
// all use the texture specified by this function.
void CShaderAPIPS4::ModifyTexture( ShaderAPITextureHandle_t textureHandle )
{
	s_PS4ModifyTexture = PS4GnmTextures::Exists(textureHandle) ? textureHandle : 0;
}

// Texture management methods
void CShaderAPIPS4::TexImage2D( int level, int cubeFace, ImageFormat dstFormat, int zOffset, int width, int height, 
						 ImageFormat srcFormat, bool bSrcIsTiled, void *imageData )
{
	if ( !s_PS4ModifyTexture || level < 0 || cubeFace != 0 || zOffset ||
	     width <= 0 || height <= 0 || srcFormat != dstFormat || bSrcIsTiled || !imageData )
		return;
	PS4LinearMipLayout_t layout = {};
	if ( PS4_ComputeLinearMipLayout(srcFormat, width, height, 1, 0, 1, 1, &layout) < 0 ) return;
	const size_t bytes = layout.rowBytes * layout.rows;
	const int result = PS4GnmTextures::UploadMip(s_PS4ModifyTexture,
	     static_cast<unsigned>(level), imageData, bytes, srcFormat);
	if ( result < 0 ) Warning( "PS4 texture staging failed: %d\n", result );
}

void CShaderAPIPS4::TexSubImage2D( int level, int cubeFace, int xOffset, int yOffset, int zOffset, int width, int height,
						 ImageFormat srcFormat, int srcStride, bool bSrcIsTiled, void *imageData )
{
}

bool CShaderAPIPS4::TexLock( int level, int cubeFaceID, int xOffset, int yOffset, 
								int width, int height, CPixelWriter& writer )
{
	return false;
}

void CShaderAPIPS4::TexUnlock( )
{
}

void CShaderAPIPS4::UpdateTexture( int xOffset, int yOffset, int w, int h, ShaderAPITextureHandle_t hDstTexture, ShaderAPITextureHandle_t hSrcTexture )
{
}
void *CShaderAPIPS4::LockTex( ShaderAPITextureHandle_t hTexture )
{
	return NULL;
}
void CShaderAPIPS4::UnlockTex( ShaderAPITextureHandle_t hTexture )
{
}

// These are bound to the texture, not the texture environment
void CShaderAPIPS4::TexMinFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void CShaderAPIPS4::TexMagFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void CShaderAPIPS4::TexWrap( ShaderTexCoordComponent_t coord, ShaderTexWrapMode_t wrapMode )
{
}

void CShaderAPIPS4::TexSetPriority( int priority )
{
}

ShaderAPITextureHandle_t CShaderAPIPS4::CreateTexture( 
	int width, 
	int height,
	int depth,
	ImageFormat dstImageFormat, 
	int numMipLevels, 
	int numCopies, 
	int flags, 
	const char *pDebugName,
	const char *pTextureGroupName )
{
	if ( width <= 0 || height <= 0 || depth <= 0 || numMipLevels <= 0 || numCopies != 1 )
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	int result = 0;
	const uint32 handle = PS4GnmTextures::Create(width, height, depth,
	    dstImageFormat, numMipLevels, &result);
	if ( !handle ) Warning( "PS4 native texture allocation failed: %d\n", result );
	return handle ? handle : INVALID_SHADERAPI_TEXTURE_HANDLE;
}

// Create a multi-frame texture (equivalent to calling "CreateTexture" multiple times, but more efficient)
void CShaderAPIPS4::CreateTextures( 
							ShaderAPITextureHandle_t *pHandles,
							int count,
							int width, 
							int height,
							int depth,
							ImageFormat dstImageFormat, 
							int numMipLevels, 
							int numCopies, 
							int flags, 
							const char *pDebugName,
							const char *pTextureGroupName )
{
	for ( int k = 0; k < count; ++k )
		pHandles[k] = CreateTexture(width, height, depth, dstImageFormat,
		    numMipLevels, numCopies, flags, pDebugName, pTextureGroupName);
}


ShaderAPITextureHandle_t CShaderAPIPS4::CreateDepthTexture( ImageFormat renderFormat, int width, int height, const char *pDebugName, bool bTexture, bool bAliasDepthTextureOverSceneDepthX360 )
{
	return 0;
}

void CShaderAPIPS4::DeleteTexture( ShaderAPITextureHandle_t textureHandle )
{
	if (s_PS4ModifyTexture == textureHandle) s_PS4ModifyTexture = 0;
	const int status = PS4GnmTextures::Delete(textureHandle);
	if (status < 0) Warning("PS4 native texture release failed: %d\n",status);
}

bool CShaderAPIPS4::IsTexture( ShaderAPITextureHandle_t textureHandle )
{
	return PS4GnmTextures::Exists(textureHandle);
}

bool CShaderAPIPS4::IsTextureResident( ShaderAPITextureHandle_t textureHandle )
{
	return false;
}

// stuff that isn't to be used from within a shader
void CShaderAPIPS4::ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil, int renderTargetWidth, int renderTargetHeight )
{
	if ( bClearColor )
	{
		const int result = PS4GnmRenderer::ClearColor( s_PS4ClearColor );
		if ( result < 0 ) Warning( "PS4 clear failed: %d\n", result );
	}
	// Depth/stencil clear commands are still required for native scene drawing.
}

void CShaderAPIPS4::ClearBuffersEx( bool bClearRed, bool bClearGreen, bool bClearBlue, bool bClearAlpha,
									unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{

}

void CShaderAPIPS4::ClearBuffersObeyStencil( bool bClearColor, bool bClearDepth )
{
}

void CShaderAPIPS4::ClearBuffersObeyStencilEx( bool bClearColor, bool bClearAlpha, bool bClearDepth )
{
}

void CShaderAPIPS4::PerformFullScreenStencilOperation( void )
{
}

void CShaderAPIPS4::SetScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom, const bool bEnableScissor )
{
}

void CShaderAPIPS4::ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture )
{
}

void CShaderAPIPS4::ReadPixelsAsync( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture, CThreadEvent *pPixelsReadEvent )
{
}

void CShaderAPIPS4::ReadPixelsAsyncGetResult( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, CThreadEvent *pGetResultEvent )
{
}

void CShaderAPIPS4::ReadPixels( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *data, ImageFormat dstFormat, int nDstStride )
{
}

void CShaderAPIPS4::FlushHardware()
{
}

void CShaderAPIPS4::ResetRenderState( bool bFullReset )
{
}

// Set the number of bone weights
void CShaderAPIPS4::SetNumBoneWeights( int numBones )
{
}

void CShaderAPIPS4::EnableHWMorphing( bool bEnable )
{
}

// Selection mode methods
int CShaderAPIPS4::SelectionMode( bool selectionMode )
{
	return 0;
}

void CShaderAPIPS4::SelectionBuffer( unsigned int* pBuffer, int size )
{
}

void CShaderAPIPS4::ClearSelectionNames( )
{
}

void CShaderAPIPS4::LoadSelectionName( int name )
{
}

void CShaderAPIPS4::PushSelectionName( int name )
{
}

void CShaderAPIPS4::PopSelectionName()
{
}


// Use this to get the mesh builder that allows us to modify vertex data
CMeshBuilder* CShaderAPIPS4::GetVertexModifyBuilder()
{
	return 0;
}

// Board-independent calls, here to unify how shaders set state
// Implementations should chain back to IShaderUtil->BindTexture(), etc.

// Use this to begin and end the frame
void CShaderAPIPS4::BeginFrame()
{
	const int result = PS4GnmRenderer::BeginFrame();
	if ( result < 0 ) Warning( "PS4 BeginFrame failed: %d\n", result );
}

void CShaderAPIPS4::EndFrame()
{
}

// returns the current time in seconds....
double CShaderAPIPS4::CurrentTime() const
{
	return Sys_FloatTime();
}

// Get the current camera position in world space.
void CShaderAPIPS4::GetWorldSpaceCameraPosition( float* pPos ) const
{
}

void CShaderAPIPS4::GetWorldSpaceCameraDirection( float* pDir ) const
{
}

void CShaderAPIPS4::ForceHardwareSync( void )
{
}

void CShaderAPIPS4::SetClipPlane( int index, const float *pPlane )
{
}

void CShaderAPIPS4::EnableClipPlane( int index, bool bEnable )
{
}

void CShaderAPIPS4::SetFastClipPlane( const float *pPlane )
{
}

void CShaderAPIPS4::EnableFastClip( bool bEnable )
{
}

int CShaderAPIPS4::GetCurrentNumBones( void ) const
{
	return 0;
}

bool CShaderAPIPS4::IsHWMorphingEnabled( void ) const
{
	return false;
}

void CShaderAPIPS4::GetDX9LightState( LightState_t *state ) const
{
	state->m_nNumLights = 0;
	state->m_bAmbientLight = false;
	state->m_bStaticLight = false;
	state->m_bStaticLightIndirectOnly = false;
}

MaterialFogMode_t CShaderAPIPS4::GetCurrentFogType( void ) const
{
	Assert( 0 ); // deprecated
	return MATERIAL_FOG_NONE;
}

void CShaderAPIPS4::RecordString( const char *pStr )
{
}

bool CShaderAPIPS4::ReadPixelsFromFrontBuffer() const
{
	return true;
}

bool CShaderAPIPS4::PreferDynamicTextures() const
{
	return false;
}

int  CShaderAPIPS4::GetCurrentDynamicVBSize( void )
{
	return 0;
}

int  CShaderAPIPS4::GetCurrentDynamicVBSize( int nIndex )
{
	return 0;
}

void CShaderAPIPS4::DestroyVertexBuffers( bool bExitingLevel )
{
}

void CShaderAPIPS4::EvictManagedResources()
{
}

void CShaderAPIPS4::GetGPUMemoryStats( GPUMemoryStats &stats )
{
}

void CShaderAPIPS4::SyncToken( const char *pToken )
{
}

// Native integration contract exercising Source interfaces through their
// virtual tables (not just resolving a CreateInterface symbol). The shader
// backend still lacks mesh and sampled-texture rendering.
extern "C" int PS4_ShaderAPIPS4_SourceFrameProbe()
{
	IShaderDeviceMgr *manager = static_cast<IShaderDeviceMgr *>( &s_ShaderDeviceMgrPS4 );
	IShaderDevice *device = static_cast<IShaderDevice *>( &s_ShaderDevicePS4 );
	IShaderAPI *shader = static_cast<IShaderAPI *>( &g_ShaderAPIPS4 );
	if ( !manager || !device || !shader || manager->GetAdapterCount() != 1 )
		return -1;
	if ( manager->Init() != INIT_OK ) return -2;
	int result = 0;
	ShaderDisplayMode_t mode;
	manager->GetCurrentModeInfo( &mode, 0 );
	if ( mode.m_nWidth <= 0 || mode.m_nHeight <= 0 ||
	     manager->GetModeCount(0) != 1 || !device->IsUsingGraphics() )
		result = -3;
	if ( result == 0 )
	{
		ShaderDeviceInfo_t info;
		info.m_DisplayMode.m_nWidth = mode.m_nWidth;
		info.m_DisplayMode.m_nHeight = mode.m_nHeight;
		if ( !manager->SetMode( NULL, 0, info ) ) result = -4;
	}
	for (unsigned frame = 0; frame < 2 && result == 0; ++frame)
	{
		shader->BeginFrame();
		shader->ClearColor4ub(frame ? 255 : 0, 64, frame ? 0 : 255, 255);
		shader->ClearBuffers(true, false, false, mode.m_nWidth, mode.m_nHeight);
		device->Present();
		if (PS4GnmRenderer::PresentedFrames() != frame + 1) result = -5;
	}
	manager->Shutdown();
	if (PS4GnmRenderer::IsReady() && result == 0) result = -6;
	return result;
}

// Executes the real Source IMesh/IVertexBuffer/IIndexBuffer write path against
// native mapped GPU memory. The draw gate validates actual 16-bit indices and
// encodes sceGnmDrawIndex packets. Material/VS vertex fetching and command
// submission remain distinct upcoming integration gates.
extern "C" int PS4_ShaderAPIPS4_MeshProbe()
{
	CPS4Mesh mesh(false);
	mesh.Configure(VERTEX_POSITION | VERTEX_COLOR | VERTEX_TEXCOORD_SIZE(0,2));
	MeshDesc_t d = {};
	mesh.LockMesh(3, 3, d);
	if (!d.m_pIndices || !d.m_pPosition || !d.m_pColor ||
	    !d.m_pTexCoord[0] || d.m_ActualVertexSize != 24 ||
	    d.m_VertexSize_Position != 24 || d.m_VertexSize_Color != 24 ||
	    d.m_VertexSize_TexCoord[0] != 24 || d.m_nFirstVertex != 0 ||
	    d.m_nFirstIndex != 0 || d.m_nIndexSize != 1) return -1;
	for (int i=0; i<3; ++i)
	{
		float *p = reinterpret_cast<float *>(reinterpret_cast<unsigned char *>(d.m_pPosition) + i*d.m_VertexSize_Position);
		p[0] = (i == 0) ? -0.75f : 0.75f;
		p[1] = (i == 2) ? 0.75f : -0.75f;
		p[2] = 0.0f;
		unsigned char *color = d.m_pColor + i*d.m_VertexSize_Color;
		color[0] = 255; color[1] = i == 1 ? 128 : 0; color[2] = i == 2 ? 255 : 0; color[3] = 255;
		float *uv = reinterpret_cast<float *>(reinterpret_cast<unsigned char *>(d.m_pTexCoord[0]) + i*d.m_VertexSize_TexCoord[0]);
		uv[0] = i == 1 ? 1.0f : 0.0f; uv[1] = i == 2 ? 1.0f : 0.0f;
		d.m_pIndices[i] = static_cast<uint16>(i);
	}
	mesh.UnlockMesh(3,3,d);
	if (mesh.VertexCount() != 3 || mesh.IndexCount() != 3 ||
	    mesh.ComputeMemoryUsed() < 2*16384) return -2;
	mesh.SetPrimitiveType(MATERIAL_TRIANGLES);
	mesh.Draw(0,3);
	if (mesh.PreparedDraws() != 1) return -3;
	VertexDesc_t appendedVertex = {};
	if (!mesh.Lock(1,true,appendedVertex) || appendedVertex.m_nFirstVertex != 3)
		return -4;
	appendedVertex.m_pPosition[0] = 0.2f;
	appendedVertex.m_pPosition[1] = 0.2f;
	appendedVertex.m_pPosition[2] = 0.0f;
	mesh.Unlock(1, appendedVertex);
	IndexDesc_t appendedIndex = {};
	if (!mesh.Lock(3,true,appendedIndex) || appendedIndex.m_nFirstIndex != 3)
		return -5;
	appendedIndex.m_pIndices[0] = 0;
	appendedIndex.m_pIndices[1] = 2;
	appendedIndex.m_pIndices[2] = 3;
	mesh.Unlock(3, appendedIndex);
	if (mesh.VertexCount() != 4 || mesh.IndexCount() != 6) return -6;
	mesh.Draw(3,3);
	if (mesh.PreparedDraws() != 2) return -7;
	return 0;
}

// Hardware/emulator-only raster proof: a real Source IMesh produces a native
// indexed GNM draw, the GPU RG32F output is read back after EOP, then shown
// on the VideoOut buffer. The embedded VS intentionally ignores vertex data;
// this must not be reported as Source geometry/material rendering parity.
extern "C" int PS4_ShaderAPIPS4_IndexedFrameProbe()
{
	s_PS4IndexedRasterizedPixels = 0;
	if (s_ShaderDeviceMgrPS4.Init() != INIT_OK) return -1;
	int result = 0;
	PS4GnmRenderer::EnableIndexedDiagnostic(true);
	g_ShaderAPIPS4.BeginFrame();
	g_ShaderAPIPS4.ClearColor4ub(0,0,0,255);
	g_ShaderAPIPS4.ClearBuffers(true,false,false,0,0);
	{
		CPS4Mesh mesh(false);
		mesh.Configure(VERTEX_POSITION);
		MeshDesc_t desc = {};
		mesh.LockMesh(3,3,desc);
		if (!desc.m_pPosition || !desc.m_pIndices ||
		    desc.m_VertexSize_Position != 12) result = -2;
		if (!result)
		{
			for (int v=0;v<3;++v)
			{
				float *p = reinterpret_cast<float *>(reinterpret_cast<unsigned char *>(desc.m_pPosition) + v*12);
				p[0] = v == 1 ? 0.8f : -0.8f;
				p[1] = v == 2 ? 0.8f : -0.8f;
				p[2] = 0.0f;
				desc.m_pIndices[v] = v;
			}
			mesh.UnlockMesh(3,3,desc);
			mesh.SetPrimitiveType(MATERIAL_TRIANGLES);
			mesh.Draw(0,3);
			if (mesh.PreparedDraws() != 1 || !s_PS4IndexedRasterizedPixels)
				result = -3;
		}
	}
	PS4GnmRenderer::EnableIndexedDiagnostic(false);
	if (!result) s_ShaderDevicePS4.Present();
	const int shutdown = PS4GnmRenderer::Shutdown();
	if (!result && shutdown < 0) result = shutdown;
	return result;
}
