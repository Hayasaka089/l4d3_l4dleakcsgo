#include "cbase.h"
#include "Destructible.h"
#include "terror/DestructionEngineGeometry.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "KeyValues.h"
#include "model_types.h"
#include "particles_simple.h"
#include "filesystem.h"
#include "bspfile.h"
#ifdef TERROR
#include "terror_bsp_header.h"
#endif
#include "bspflags.h"
#include "igamesystem.h"
#include "tier0/fasttimer.h"
#include "tier1/lzmaDecoder.h"
#include <map>
#include "tier0/memdbgon.h"

extern IMaterialSystemHardwareConfig *g_pMaterialSystemHardwareConfig;

namespace
{
struct AuthoredSurface
{
	DestructionGeometry::Face polygon;
	texinfo_t texture;
	int width, height;
	int lightOffset, luxelMins[2], luxelSizes[2];
	IMaterial *material;
};

// Physics convexes carry no render material or UVs. Read the original brush
// surfaces once per map instead of painting every damaged wall with material 0.
class CDestructionSurfaceCache : public CAutoGameSystem
{
  public:
	CDestructionSurfaceCache() : CAutoGameSystem( "DestructionSurfaceCache" ), loaded( false ) {}
	bool loaded;
	std::vector<dmodel_t> models;
	std::vector<dface_t> faces;
	std::vector<texinfo_t> textures;
	std::vector<dtexdata_t> textureData;
	std::vector<dvertex_t> vertices;
	std::vector<bspedge_t> edges;
	std::vector<int> surfedges, names;
	std::vector<char> strings;
	std::vector<ColorRGBExp32> lighting;
	std::map<int, std::vector<AuthoredSurface>> surfaces;
	std::map<std::pair<IMaterial *, int>, IMaterial *> fractureMaterials;
	IMaterial *crackMaterial = NULL;
	IMaterial *depthMaterials[2] = {};

	void LevelShutdownPostEntity() OVERRIDE
	{
		models.clear(); faces.clear(); textures.clear(); textureData.clear();
		vertices.clear(); edges.clear(); surfedges.clear(); names.clear(); strings.clear();
		surfaces.clear(); lighting.clear(); loaded = false;
		for ( const auto &entry : fractureMaterials )
			entry.second->DecrementReferenceCount();
		fractureMaterials.clear();
		if ( crackMaterial )
		{
			crackMaterial->DecrementReferenceCount();
			crackMaterial = NULL;
		}
		for ( IMaterial *&material : depthMaterials )
			if ( material )
			{
				material->DecrementReferenceCount();
				material = NULL;
			}
	}
	IMaterial *ForDepth( bool ambient )
	{
		IMaterial *&material = depthMaterials[ambient ? 1 : 0];
		if ( !material )
		{
			KeyValues *params = new KeyValues( "DepthWrite" );
			params->SetInt( "$no_fullbright", 1 );
			params->SetInt( "$color_depth", ambient ? 1 : 0 );
			material = materials->FindProceduralMaterial(
			    ambient ? "__destruction_ssao" : "__destruction_shadow", TEXTURE_GROUP_OTHER, params );
			if ( material )
			{
				material->IncrementReferenceCount();
				material->GetNumPasses();
			}
		}
		return material;
	}
	IMaterial *ForCracks()
	{
		if ( !crackMaterial )
		{
			KeyValues *params = new KeyValues( "UnlitGeneric" );
			params->SetString( "$basetexture", "vgui/white" );
			params->SetInt( "$vertexcolor", 1 );
			params->SetInt( "$vertexalpha", 1 );
			params->SetInt( "$translucent", 1 );
			crackMaterial = materials->FindProceduralMaterial(
			    "__destruction_crack", TEXTURE_GROUP_OTHER, params );
			if ( crackMaterial )
			{
				crackMaterial->IncrementReferenceCount();
				crackMaterial->GetNumPasses();
			}
		}
		return crackMaterial;
	}
	IMaterial *ForFracture( IMaterial *source, int &gain )
	{
		if ( !source ) return NULL;
		const auto key = std::make_pair( source, gain );
		auto cached = fractureMaterials.find( key );
		if ( cached != fractureMaterials.end() ) return cached->second;
		bool found;
		IMaterialVar *base = source->FindVar( "$basetexture", &found, false );
		if ( !found || !base->IsTexture() || !base->GetTextureValue() )
		{
			gain = 1;
			return source;
		}

		// Supply the sampled map lighting as vertex color. HDR material gain
		// restores the range above 1.0 after the shader decodes that color.
		KeyValues *params = new KeyValues( "UnlitGeneric" );
		params->SetString( "$basetexture", base->GetTextureValue()->GetName() );
		params->SetInt( "$vertexcolor", 1 );
		params->SetFloat( "$hdrcolorscale", float( gain ) );
		if ( source->IsAlphaTested() )
		{
			params->SetInt( "$alphatest", 1 );
			IMaterialVar *reference = source->FindVar( "$alphatestreference", &found, false );
			if ( found ) params->SetFloat( "$alphatestreference", reference->GetFloatValue() );
		}
		char name[MAX_PATH];
		V_snprintf( name, sizeof( name ), "__destruction_surface/%d/%s", gain, source->GetName() );
		IMaterial *material = materials->FindProceduralMaterial( name, TEXTURE_GROUP_OTHER, params );
		if ( !material || material->IsErrorMaterial() )
		{
			gain = 1;
			return source;
		}
		material->IncrementReferenceCount();
		// Procedural materials have no render state until precached. The
		// queued renderer needs the format before it can allocate its mesh.
		material->GetNumPasses();
		fractureMaterials.emplace( key, material );
		return material;
	}
	template<class T> bool Lump( FileHandle_t file, const BSPHeader_t &header, int index, std::vector<T> &out )
	{
		const lump_t &lump = header.lumps[index];
		if ( lump.fileofs < int( sizeof( header ) ) || lump.filelen < 0 ||
		     lump.filelen > 64 * 1024 * 1024 ||
		     uint64( lump.fileofs ) + lump.filelen > filesystem->Size( file ) )
			return false;
		unsigned int decoded = 0;
		Q_memcpy( &decoded, lump.fourCC, sizeof( decoded ) );
		decoded = LittleLong( decoded );
		if ( decoded > 64*1024*1024 || ( decoded ? decoded : lump.filelen ) % sizeof(T) ) return false;
		filesystem->Seek( file, lump.fileofs, FILESYSTEM_SEEK_HEAD );
		if ( !decoded )
		{
			out.resize( lump.filelen / sizeof(T) );
			return !lump.filelen || filesystem->Read( out.data(), lump.filelen, file ) == lump.filelen;
		}
		std::vector<unsigned char> compressed( lump.filelen );
		if ( lump.filelen < sizeof(lzma_header_t) || filesystem->Read(compressed.data(),lump.filelen,file)!=lump.filelen ) return false;
		unsigned int payload = 0;
		Q_memcpy(&payload,compressed.data()+offsetof(lzma_header_t,lzmaSize),sizeof(payload));
		CLZMA decoder;
		if ( LittleLong(payload)>compressed.size()-sizeof(lzma_header_t) || !decoder.IsCompressed(compressed.data()) ||
		     decoder.GetActualSize(compressed.data()) != decoded ) return false;
		out.resize( decoded / sizeof(T) );
		return decoder.Uncompress(compressed.data(),reinterpret_cast<unsigned char *>(out.data())) == decoded;
	}
	bool LoadEdges( FileHandle_t file, const BSPHeader_t &header )
	{
#ifdef TERROR
		if ( header.lumps[LUMP_EDGES].version == LUMP_EDGES_VERTEX32_VERSION )
			return Lump( file, header, LUMP_EDGES, edges );
		if ( header.lumps[LUMP_EDGES].version != 0 )
			return false;
		std::vector<dedge_t> legacy;
		if ( !Lump( file, header, LUMP_EDGES, legacy ) ) return false;
		edges.resize( legacy.size() );
		for ( size_t i = 0; i < legacy.size(); ++i )
		{
			edges[i].v[0] = legacy[i].v[0];
			edges[i].v[1] = legacy[i].v[1];
		}
		return true;
#else
		return Lump( file, header, LUMP_EDGES, edges );
#endif
	}
	bool LoadFaces( FileHandle_t file, const BSPHeader_t &header, int lump )
	{
#ifdef TERROR
		if ( header.lumps[lump].version == LUMP_FACES_PLANE32_VERSION )
			return Lump( file, header, lump, faces );
		std::vector<dface_legacy_t> legacy;
		if ( !Lump( file, header, lump, legacy ) ) return false;
		faces.resize( legacy.size() );
		for ( size_t i = 0; i < legacy.size(); ++i )
			BSPConvertFace( faces[i], legacy[i] );
		return true;
#else
		return Lump( file, header, lump, faces );
#endif
	}
	void Load()
	{
		loaded = true;
		FileHandle_t file = filesystem->Open( engine->GetLevelName(), "rb", "GAME" );
		if ( file == FILESYSTEM_INVALID_HANDLE ) return;
		BSPHeader_t header;
		bool valid = filesystem->Read( &header, sizeof( header ), file ) == sizeof( header ) &&
		             header.ident == IDBSPHEADER && header.m_nVersion >= MINBSPVERSION && header.m_nVersion <= BSPVERSION;
#ifdef TERROR
		if ( valid ) valid = TerrorDecodeBSPHeader( header, filesystem->Size( file ) );
#endif
		const bool hdr = valid && g_pMaterialSystemHardwareConfig &&
		                 g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE &&
		                 header.lumps[LUMP_LIGHTING_HDR].filelen > 0;
		const int faceLump = valid && header.lumps[LUMP_FACES_HDR].filelen &&
		                     ( hdr || !header.lumps[LUMP_FACES].filelen ) ? LUMP_FACES_HDR : LUMP_FACES;
		if ( valid )
			valid = Lump( file, header, LUMP_MODELS, models ) &&
			        LoadFaces( file, header, faceLump ) &&
			        Lump( file, header, LUMP_TEXINFO, textures ) && Lump( file, header, LUMP_TEXDATA, textureData ) &&
			        Lump( file, header, LUMP_VERTEXES, vertices ) && LoadEdges( file, header ) &&
			        Lump( file, header, LUMP_SURFEDGES, surfedges ) &&
			        Lump( file, header, LUMP_TEXDATA_STRING_TABLE, names ) &&
			        Lump( file, header, LUMP_TEXDATA_STRING_DATA, strings );
		if ( valid && !Lump( file, header, hdr || faceLump == LUMP_FACES_HDR ? LUMP_LIGHTING_HDR : LUMP_LIGHTING, lighting ) )
			lighting.clear();
		filesystem->Close( file );
		if ( !valid ) models.clear(); // Invalid or unsupported maps use the profile fallback.
	}
	const std::vector<AuthoredSurface> &ForModel( const model_t *model )
	{
		if ( !loaded ) Load();
		const char *name = model ? modelinfo->GetModelName( model ) : "";
		int index = name && name[0] == '*' ? atoi( name + 1 ) : -1;
		auto found = surfaces.find( index );
		if ( found != surfaces.end() ) return found->second;
		auto &result = surfaces[index];
		if ( index < 0 || index >= int( models.size() ) ) return result;
		const auto &brush = models[index];
		if ( brush.firstface < 0 || brush.numfaces < 0 ||
		     uint64( brush.firstface ) + brush.numfaces > faces.size() ) return result;
		for ( int f = brush.firstface; f < brush.firstface + brush.numfaces; ++f )
		{
			const auto &face = faces[f];
			if ( face.texinfo < 0 || face.texinfo >= int( textures.size() ) || face.numedges < 3 ||
			     face.firstedge < 0 || uint64( face.firstedge ) + face.numedges > surfedges.size() ) continue;
			const auto &texture = textures[face.texinfo];
			if ( texture.flags & ( SURF_NODRAW | SURF_SKIP | SURF_HINT | SURF_SKY | SURF_SKY2D ) ) continue;
			if ( texture.texdata < 0 || texture.texdata >= int( textureData.size() ) ) continue;
			const auto &data = textureData[texture.texdata];
			if ( data.nameStringTableID < 0 || data.nameStringTableID >= int( names.size() ) ) continue;
			int offset = names[data.nameStringTableID];
			if ( offset < 0 || offset >= int( strings.size() ) ||
			     !memchr( strings.data() + offset, 0, strings.size() - offset ) ) continue;
			AuthoredSurface surface;
			surface.texture = texture;
			surface.width = MAX( 1, data.width ); surface.height = MAX( 1, data.height );
			// Only the constant lightstyle is used here. Animated lightstyles
			// and newly exposed faces fall back to the map's light probes.
			surface.lightOffset = face.styles[0] == 0 ? face.lightofs : -1;
			for ( int axis = 0; axis < 2; ++axis )
			{
				surface.luxelMins[axis] = face.m_LightmapTextureMinsInLuxels[axis];
				surface.luxelSizes[axis] = face.m_LightmapTextureSizeInLuxels[axis];
			}
			surface.material = materials->FindMaterial( strings.data() + offset, TEXTURE_GROUP_WORLD, false );
			if ( !surface.material || surface.material->IsErrorMaterial() ) continue;
			for ( int edge = face.firstedge; edge < face.firstedge + face.numedges; ++edge )
			{
				int signedEdge = surfedges[edge];
				if ( signedEdge == INT_MIN || abs( signedEdge ) >= int( edges.size() ) ) break;
				unsigned int vertex = edges[abs( signedEdge )].v[signedEdge < 0 ? 1 : 0];
				if ( vertex >= vertices.size() ) break;
				surface.polygon.vertices.push_back( DestructionEngineGeometry::Convert( vertices[vertex].point ) );
			}
			if ( int( surface.polygon.vertices.size() ) == face.numedges ) result.push_back( surface );
		}
		return result;
	}

	Vector SampleBakedLight( const AuthoredSurface &surface, const Vector &position ) const
	{
		const int width = surface.luxelSizes[0], height = surface.luxelSizes[1];
		if ( surface.lightOffset < 0 || surface.lightOffset % sizeof( ColorRGBExp32 ) ||
		     width < 0 || height < 0 || width > 1024 || height > 1024 )
			return Vector( -1, 0, 0 );
		const size_t offset = surface.lightOffset / sizeof( ColorRGBExp32 );
		const size_t stride = width + 1;
		if ( offset + stride * ( height + 1 ) > lighting.size() ) return Vector( -1, 0, 0 );

		float luxel[2];
		for ( int i = 0; i < 2; ++i )
		{
			const auto &axis = surface.texture.lightmapVecsLuxelsPerWorldUnits[i];
			luxel[i] = clamp( position.x*axis[0] + position.y*axis[1] + position.z*axis[2] +
			                  axis[3] - surface.luxelMins[i], 0.0f, float( surface.luxelSizes[i] ) );
		}
		const int x = int( luxel[0] ), y = int( luxel[1] );
		const float u = luxel[0] - x, v = luxel[1] - y;
		Vector light( 0, 0, 0 );
		for ( int dy = 0; dy < 2; ++dy )
			for ( int dx = 0; dx < 2; ++dx )
			{
				const auto &sample = lighting[offset + MIN( y + dy, height )*stride + MIN( x + dx, width )];
				const float weight = ( dx ? u : 1 - u ) * ( dy ? v : 1 - v );
				light.x += weight * TexLightToLinear( sample.r, sample.exponent );
				light.y += weight * TexLightToLinear( sample.g, sample.exponent );
				light.z += weight * TexLightToLinear( sample.b, sample.exponent );
			}
		return light;
	}
} s_surfaceCache;

const AuthoredSurface *NearestSurface( const std::vector<AuthoredSurface> &surfaces,
                                       const DestructionGeometry::Face &face )
{
	using namespace DestructionGeometry;
	Point center;
	for ( const auto &p : face.vertices ) center = center + p;
	center = center * ( 1.0 / face.vertices.size() );
	const AuthoredSurface *nearest = NULL;
	double nearestDistance = 1e30;
	for ( const auto &surface : surfaces )
	{
		const auto &p = surface.polygon.vertices;
		for ( size_t i = 1; i + 1 < p.size(); ++i )
		{
			double distance = ( ClosestTriangle( center, p[0], p[i], p[i+1] ) - center ).length2();
			if ( distance < nearestDistance )
			{
				nearestDistance = distance;
				nearest = &surface;
			}
		}
	}
	return nearest;
}

struct SurfacePatch
{
	DestructionGeometry::Face face;
	const AuthoredSurface *surface;
	bool authoredUV;
};

// Partition a hull polygon by the BSP's coplanar painted polygons. Matching a
// whole physics triangle by its center can paint over the adjacent brush face.
void CollectSurfacePatches( const std::vector<AuthoredSurface> &surfaces,
                            const DestructionGeometry::Face &face, std::vector<SurfacePatch> &out )
{
	using namespace DestructionGeometry;
	std::vector<Face> uncovered{ face };
	if ( !face.interior )
	{
		Point normal = Normal( face );
		for ( const auto &surface : surfaces )
		{
			const auto &polygon = surface.polygon;
			const Point n = Normal( polygon );
			if ( std::fabs( n.dot( normal ) ) < .999 ||
			     std::fabs( n.dot( face.vertices[0] - polygon.vertices[0] ) ) > .5 ) continue;
			std::vector<Face> next;
			for ( const auto &part : uncovered )
			{
				Face inside = part;
				std::vector<Face> outside;
				for ( size_t i = 0; i < polygon.vertices.size(); ++i )
				{
					const Point &a = polygon.vertices[i];
					const Point &b = polygon.vertices[( i+1 ) % polygon.vertices.size()];
					Point edge = ( b - a ).cross( n ).normalized();
					double distance = edge.dot( a );
					Face strip = ClipFace( inside, { edge * -1, -distance } );
					if ( Area( strip ) > 1e-6 ) outside.push_back( std::move( strip ) );
					inside = ClipFace( inside, { edge, distance } );
					if ( Area( inside ) <= 1e-6 ) break;
				}
				if ( Area( inside ) > 1e-6 )
				{
					out.push_back( { std::move( inside ), &surface, true } );
					next.insert( next.end(), outside.begin(), outside.end() );
				}
				else next.push_back( part );
			}
			uncovered.swap( next );
			if ( uncovered.empty() || uncovered.size() > 32 ) break;
		}
	}
	for ( auto &part : uncovered )
	{
		const AuthoredSurface *source = NearestSurface( surfaces, part );
		bool planar = !part.interior && source &&
		              std::fabs( Normal( part ).dot( Normal( source->polygon ) ) ) >= .999;
		out.push_back( { std::move( part ), source, planar } );
	}
}

static ConVar destruction_client_build_ms( "destruction_client_build_ms", "2", FCVAR_CHEAT,
                                          "Soft budget for new destruction meshes per rendered frame." );
static int s_buildFrame = -1;
static float s_clientBuildMS = 0;
}
IMPLEMENT_CLIENTCLASS_DT( C_Destructible, DT_Destructible, CDestructible )
RecvPropInt( RECVINFO( m_state ) ), RecvPropInt( RECVINFO( m_version ) ), RecvPropInt( RECVINFO( m_cellID ) ),
    RecvPropInt( RECVINFO( m_cutCount ) ),
    RecvPropArray3( RECVINFO_ARRAY( m_cutPosition ), RecvPropVector( RECVINFO( m_cutPosition[0] ) ) ),
    RecvPropArray3( RECVINFO_ARRAY( m_cutRadius ), RecvPropFloat( RECVINFO( m_cutRadius[0] ) ) ),
    RecvPropArray3( RECVINFO_ARRAY( m_cutSeed ), RecvPropInt( RECVINFO( m_cutSeed[0] ) ) ),
    RecvPropEHandle( RECVINFO( m_fragmentParent ) ), RecvPropInt( RECVINFO( m_fragmentCut ) ),
    RecvPropInt( RECVINFO( m_fragmentOrdinal ) ), RecvPropInt( RECVINFO( m_fragmentSpan ) ),
    RecvPropInt( RECVINFO( m_profile ) ), RecvPropBool( RECVINFO( m_burning ) ),
    RecvPropBool( RECVINFO( m_unstable ) ), RecvPropVector( RECVINFO( m_warningPosition ) ),
    RecvPropFloat( RECVINFO( m_fragmentSize ) ), RecvPropInt( RECVINFO( m_interiorIndex ) ), RecvPropInt( RECVINFO( m_exteriorIndex ) ),
    RecvPropFloat( RECVINFO( m_charAmount ) ),
    RecvPropVector( RECVINFO( m_burnPosition ) ),
    RecvPropInt( RECVINFO( m_woodGrain ) ),
    RecvPropInt( RECVINFO( m_fragmentCount ) ),
    RecvPropInt( RECVINFO( m_crackStage ) ),
    RecvPropVector( RECVINFO( m_crackPosition ) ),
    RecvPropVector( RECVINFO( m_crackNormal ) ),
    RecvPropFloat( RECVINFO( m_crackRadius ) ),
    END_RECV_TABLE() C_Destructible::C_Destructible()
    : m_state( 0 ), m_version( 0 ), m_cellID( 0 ), m_cutCount( 0 ), m_fragmentCut( 0 ),
      m_fragmentOrdinal( 0 ), m_fragmentSpan( 1 ), m_profile( 0 ), m_burning( false ), m_collision( NULL ),
      m_cachedVersion( -1 ), m_cachedParentVersion( -1 )
{
	m_unstable = false;
	m_fragmentSize = 1; m_interiorIndex = m_exteriorIndex = -1;
	m_warningPosition.Init();
	m_lightOrigin.Init();
	m_crackPosition.Init();
	m_crackNormal.Init();
	m_cachedCrackPosition.Init();
	m_cachedCrackNormal.Init();
	m_burnPosition.Init();
	for ( Vector &light : m_lightCube ) light.Init( 1, 1, 1 );
	for ( Vector &light : m_dynamicCube ) light.Init();
	m_ambientFill.Init( .18f, .18f, .18f );
	m_geometryMins.Init(); m_geometryMaxs.Init();
	for ( int i = 0; i < DESTRUCTION_MAX_CUTS; ++i )
	{
		m_cutPosition[i].Init();
		m_cutRadius[i] = 0;
		m_cutSeed[i] = 0;
	}
}
C_Destructible::~C_Destructible()
{
	ReleaseRenderMeshes();
	AUTO_LOCK( m_collisionMutex );
	if ( m_collision )
		physcollision->DestroyCollide( m_collision );
}

void C_Destructible::ReleaseRenderMeshes()
{
	// CPU data only. No GPU buffers are created/deleted from network updates.
	m_renderBatches.clear();
	m_renderReady = false;
}

std::vector<DestructionGeometry::Solid> C_Destructible::Geometry(
    int count, std::vector<DestructionGeometry::Solid> *removed )
{
	if ( m_fragmentParent.IsValid() && !m_fragmentParent.Get() )
		return {};
	if ( m_fragmentParent.Get() )
	{
		std::vector<DestructionGeometry::Solid> debris;
		m_fragmentParent->RemovedGeometry( m_fragmentCut, debris );
		return DestructionEngineGeometry::DebrisSlice( debris, m_fragmentOrdinal, m_fragmentSpan );
	}
	if ( m_replayModel != GetModelIndex() ) m_removedHistory.Clear();
	int n = count < 0 ? m_cutCount : MIN( count, m_cutCount );
	if ( m_replayModel != GetModelIndex() || m_replayCount < 0 || n < m_replayCount )
	{
		m_replayGeometry = DestructionEngineGeometry::Read( GetModelIndex() );
		m_replayRemoved.clear();
		m_replayCount = 0;
		m_replayModel = GetModelIndex();
	}
	for ( int i = m_replayCount; i < n; ++i )
	{
		m_replayGeometry = DestructionEngineGeometry::Operation(
		    m_replayGeometry, m_cutPosition[i], m_cutRadius[i], m_cutSeed[i], &m_replayRemoved,
		    m_profile, m_fragmentSize, m_woodGrain, m_fragmentCount );
		m_removedHistory.Store( i, m_replayRemoved );
	}
	m_replayCount = n;
	if ( removed )
		*removed = m_replayRemoved;
	return m_replayGeometry;
}

void C_Destructible::RemovedGeometry( int cut, std::vector<DestructionGeometry::Solid> &out )
{
	if ( !m_removedHistory.Find( cut, out ) ) Geometry( cut + 1, &out );
}

void C_Destructible::EnsureGeometry( bool collision )
{
	Assert( ThreadInMainThread() );
	if ( !ThreadInMainThread() ) return;
	AUTO_LOCK( m_collisionMutex );
	int parentVersion = m_fragmentParent.Get() ? m_fragmentParent->m_version : -1;
	bool current = m_cachedVersion == m_version &&
	               ( m_cachedParentVersion == parentVersion ||
	                 ( m_fragmentParent.Get() && !m_geometry.empty() ) );
	if ( !current )
	{
		m_collisionAttempted = false;
		m_cachedVersion = m_version;
		m_cachedParentVersion = parentVersion;
		if ( m_collision )
		{
			physcollision->DestroyCollide( m_collision );
			m_collision = NULL;
		}
		m_geometry = Geometry();
		m_geometryMins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
		m_geometryMaxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
		for ( const auto &solid : m_geometry )
			for ( const auto &face : solid.faces )
				for ( const auto &p : face.vertices )
				{
					Vector vertex = DestructionEngineGeometry::Convert( p );
					VectorMin( m_geometryMins, vertex, m_geometryMins );
					VectorMax( m_geometryMaxs, vertex, m_geometryMaxs );
				}
		if ( m_geometry.empty() ) { m_geometryMins.Init(); m_geometryMaxs.Init(); }
		m_drawGeometry.clear();
		m_boundaryReady = false;
	}
	if ( collision && !m_collisionAttempted && !m_geometry.empty() )
	{
		m_collisionAttempted = true;
		m_collision = DestructionEngineGeometry::Collision( m_geometry );
	}
	if ( !collision && !m_boundaryReady )
	{
		m_drawGeometry = DestructionGeometry::Boundary( m_geometry );
		m_boundaryReady = true;
	}
}

void C_Destructible::GetRenderBounds( Vector &mins, Vector &maxs )
{
	if ( !UsesFractureMesh() )
	{
		BaseClass::GetRenderBounds( mins, maxs );
		return;
	}
	if ( m_cachedVersion == m_version )
	{
		mins = m_geometryMins; maxs = m_geometryMaxs;
	}
	else
	{
		// Bounds from the authoritative collision are available before mesh upload.
		mins = CollisionProp()->OBBMins(); maxs = CollisionProp()->OBBMaxs();
	}
	if ( m_renderReady )
	{
		VectorMin( mins, m_renderMins, mins );
		VectorMax( maxs, m_renderMaxs, maxs );
	}
}

void C_Destructible::OnDataChanged( DataUpdateType_t update )
{
	BaseClass::OnDataChanged( update );
	if ( update == DATA_UPDATE_CREATED ) m_lightOrigin = GetAbsOrigin();
	if ( m_cutCount < m_effectCutCount )
	{
		m_removedHistory.Clear(); m_replayCount = -1; m_renderVersion = -1;
		AUTO_LOCK( m_collisionMutex );
		m_cachedVersion = -1;
	}
	// Full geometry is reconstructed on creation, but historical explosions must
	// not replay for clients joining late or entities entering their PVS.
	if ( update != DATA_UPDATE_CREATED && !m_fragmentParent.IsValid() )
		for ( int i = MAX( m_effectCutCount, m_cutCount - 4 ); i < m_cutCount; ++i )
			if ( m_cutRadius[i] > 0 )
				EmitFractureDust( m_cutPosition[i], m_cutRadius[i], false );
			else if ( m_cutRadius[i] == 0 )
				EmitFractureDust( m_cutPosition[i], 40, false );
	m_effectCutCount = m_cutCount;
	SetNextClientThink( m_unstable && !m_state ? gpGlobals->curtime : CLIENT_THINK_NEVER );
}

void C_Destructible::EmitFractureDust( const Vector &localPosition, float radius, bool warning )
{
	Vector origin;
	VectorTransform( localPosition, EntityToWorldTransform(), origin );
	C_BasePlayer *viewer = C_BasePlayer::GetLocalPlayer();
	if ( !viewer || ( viewer->EyePosition() - origin ).LengthSqr() > Square( 1800.0f ) )
		return;
	static int frame = -1, emitted = 0;
	if ( frame != gpGlobals->framecount )
	{
		frame = gpGlobals->framecount;
		emitted = 0;
	}
	const int profile = clamp( m_profile, 0, int( DestructionMaterials::COUNT ) - 1 );
	static const float dustAmount[] = { .6f, .7f, .32f, .12f, .08f, .9f };
	int count = MIN( warning ? 3 : clamp( int( radius * dustAmount[profile] ), 2, 40 ), 96 - emitted );
	if ( count <= 0 )
		return;
	CSmartPtr<CSimpleEmitter> emitter = CSimpleEmitter::Create( "DestructionDust" );
	if ( !emitter )
		return;
	emitter->SetSortOrigin( origin );
	PMaterialHandle material = emitter->GetPMaterial( "particle/particle_smokegrenade" );
	Vector light = engine->GetLightForPoint( origin, true );
	static const Vector dustTint[] = {
		Vector( .72f, .70f, .65f ), Vector( .68f, .42f, .29f ), Vector( .59f, .46f, .29f ),
		Vector( .55f, .56f, .57f ), Vector( .76f, .84f, .85f ), Vector( .85f, .82f, .75f )
	};
	const Vector tint = m_charAmount > .15f ? Vector( .31f, .29f, .25f ) : dustTint[profile];
	for ( int i = 0; i < count; ++i )
	{
		Vector direction = RandomVector( -1, 1 );
		VectorNormalize( direction );
		Vector position = origin + direction * RandomFloat( 0, radius * ( warning ? .25f : .8f ) );
		SimpleParticle *particle = static_cast<SimpleParticle *>(
		    emitter->AddParticle( sizeof( SimpleParticle ), material, position ) );
		if ( !particle )
			break;
		++emitted;
		particle->m_flLifetime = 0;
		particle->m_flDieTime = RandomFloat( warning ? .6f : 1.4f, warning ? 1.2f : 3.2f );
		particle->m_vecVelocity = direction * RandomFloat( 8, warning ? 18 : 65 );
		particle->m_vecVelocity.z += warning ? -18 : 22;
		for ( int k = 0; k < 3; ++k )
			particle->m_uchColor[k] = byte( 255 * tint[k] * clamp( light[k], .25f, 1.0f ) );
		particle->m_uchStartAlpha = warning ? 65 : 115;
		particle->m_uchEndAlpha = 0;
		particle->m_uchStartSize = byte( clamp( radius * .16f, 3.0f, warning ? 8.0f : 22.0f ) );
		particle->m_uchEndSize = byte( MIN( 120, particle->m_uchStartSize * ( warning ? 3 : 5 ) ) );
		particle->m_flRoll = RandomFloat( 0, 360 );
		particle->m_flRollDelta = RandomFloat( -25, 25 );
	}
}

void C_Destructible::ClientThink()
{
	if ( m_unstable && !m_state )
	{
		EmitFractureDust( m_warningPosition, 16, true );
		SetNextClientThink( gpGlobals->curtime + .15f );
	}
	else
		SetNextClientThink( CLIENT_THINK_NEVER );
}

bool C_Destructible::TestCollision( const Ray_t &ray, unsigned int mask, trace_t &trace )
{
	if ( m_cellID )
		return BaseClass::TestCollision( ray, mask, trace );
	if ( !( mask & CONTENTS_SOLID ) )
		return false;
	if ( !m_cutCount && !m_fragmentParent.IsValid() )
	{
		vcollide_t *original = modelinfo->GetVCollide( GetModelIndex() );
		if ( !original || !original->solidCount )
			return false;
		physcollision->TraceBox( ray, original->solids[0], GetAbsOrigin(), GetAbsAngles(), &trace );
		if ( trace.DidHit() )
		{
			trace.m_pEnt = this;
			trace.contents = CONTENTS_SOLID;
			return true;
		}
		return false;
	}
	// Particle workers can trace a published shape, but must never run Qhull
	// or mutate the replay cache. A pending shape is a miss for that worker.
	if ( ThreadInMainThread() )
		EnsureGeometry( true );
	AUTO_LOCK( m_collisionMutex );
	if ( !m_collision || m_cachedVersion != m_version )
		return false;
	physcollision->TraceBox( ray, m_collision, GetAbsOrigin(), GetAbsAngles(), &trace );
	if ( trace.DidHit() )
	{
		trace.m_pEnt = this;
		trace.contents = CONTENTS_SOLID;
		return true;
	}
	return false;
}

void C_Destructible::DrawCracks( int flags )
{
	if ( !m_crackStage || m_state || !( flags & STUDIO_RENDER ) ||
	     ( flags & ( STUDIO_SHADOWDEPTHTEXTURE | STUDIO_SSAODEPTHTEXTURE ) ) ||
	     m_crackNormal.LengthSqr() < .5f ) return;

	if ( m_cachedCrackStage != m_crackStage || m_cachedCrackVersion != m_version ||
	     m_cachedCrackRadius != m_crackRadius || m_cachedCrackPosition != m_crackPosition ||
	     m_cachedCrackNormal != m_crackNormal )
	{
		m_cachedCrackStage = m_crackStage;
		m_cachedCrackVersion = m_version;
		m_cachedCrackPosition = m_crackPosition;
		m_cachedCrackNormal = m_crackNormal;
		m_cachedCrackRadius = m_crackRadius;
		m_crackTriangles.clear();

		const Vector &normal = m_crackNormal;
		Vector u = CrossProduct( normal, fabsf( normal.z ) < .9f ? Vector( 0, 0, 1 ) : Vector( 0, 1, 0 ) );
		VectorNormalize( u );
		const Vector v = CrossProduct( normal, u );
		Vector worldNormal;
		VectorRotate( normal, EntityToWorldTransform(), worldNormal );
		auto project = [&]( const Vector &point, Vector &projected ) {
			Vector start, end;
			EntityToWorldSpace( point + normal * 3, &start );
			EntityToWorldSpace( point - normal * 3, &end );
			Ray_t ray;
			ray.Init( start, end );
			trace_t hit;
			if ( !TestCollision( ray, MASK_SOLID, hit ) || hit.startsolid ||
			     DotProduct( hit.plane.normal, worldNormal ) < .85f ) return false;
			WorldToEntitySpace( hit.endpos + worldNormal * .06f, &projected );
			return true;
		};

		const float width = .10f + m_crackStage * .025f;
		auto stroke = [&]( const Vector &a, const Vector &b, float startWidth, float endWidth ) {
			Vector side = CrossProduct( normal, b - a );
			if ( VectorNormalize( side ) < .05f ) return;
			const int divisions = clamp( int( ceilf( ( b - a ).Length() / 4.0f ) ), 1, 16 );
			for ( int i = 0; i < divisions; ++i )
			{
				const float first = float( i ) / divisions;
				const float last = float( i + 1 ) / divisions;
				Vector start, end, middle;
				if ( !project( Lerp( first, a, b ), start ) || !project( Lerp( last, a, b ), end ) ||
				     !project( Lerp( ( first + last ) * .5f, a, b ), middle ) )
					continue;
				const Vector startSide = side * Lerp( first, startWidth, endWidth );
				const Vector endSide = side * Lerp( last, startWidth, endWidth );
				m_crackTriangles.insert( m_crackTriangles.end(), {
				    start - startSide, start + startSide, end - endSide,
				    end - endSide, start + startSide, end + endSide
				} );
			}
		};

		// Keep the same seed and early segments as the crack grows. Project each
		// segment onto the current hull, so it cannot stretch across a breach.
		uint32_t seed = uint32_t( entindex() ) * 1664525u;
		auto randomUnit = [&]() {
			seed = seed * 1664525u + 1013904223u;
			return float( ( seed >> 8 ) & 65535u ) / 65535.0f;
		};
		const int steps = clamp( m_crackStage + 1, 2, 7 );
		for ( int spoke = 0; spoke < 6; ++spoke )
		{
			const float angle = spoke * ( 6.2831853f / 6 ) + randomUnit() * .75f;
			const Vector direction = u * cosf( angle ) + v * sinf( angle );
			const Vector lateral = CrossProduct( normal, direction );
			const float step = m_crackRadius * ( .65f + .35f * randomUnit() ) / 7.0f;
			Vector previous = m_crackPosition;
			for ( int i = 1; i <= 7; ++i )
			{
				const Vector next = m_crackPosition + direction * ( step * i ) +
				                    lateral * ( ( randomUnit() - .5f ) * step * 1.5f );
				if ( i <= steps )
					stroke( previous, next, width * ( steps - i + 1 ) / steps, width * ( steps - i ) / steps );
				if ( i == 3 && steps >= 5 )
					stroke( next, next + direction * step + lateral * ( step * .8f ), width * .4f, 0.0f );
				previous = next;
			}
		}
	}
	if ( m_crackTriangles.empty() ) return;

	IMaterial *material = s_surfaceCache.ForCracks();
	if ( !material || material->IsErrorMaterial() ) return;
	const VertexFormat_t format = material->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED;
	if ( !( VertexFlags( format ) & VERTEX_POSITION ) ) return;
	CMatRenderContextPtr context( materials );
	int count = MIN( int( m_crackTriangles.size() ),
	                 MIN( context->GetMaxVerticesToRender( material ), context->GetMaxIndicesToRender() ) );
	count -= count % 3;
	if ( count < 3 ) return;
	context->Bind( material );
	context->MatrixMode( MATERIAL_MODEL );
	context->PushMatrix();
	context->LoadMatrix( EntityToWorldTransform() );
	const int previousBones = context->GetCurrentNumBones();
	context->SetNumBoneWeights( 0 );
	if ( IMesh *mesh = context->GetDynamicMeshEx( format, true, NULL, NULL, material ) )
	{
		CMeshBuilder builder;
		builder.Begin( mesh, MATERIAL_TRIANGLES, count / 3 );
		for ( int i = 0; i < count; ++i )
		{
			builder.Position3fv( m_crackTriangles[i].Base() );
			if ( VertexFlags( format ) & VERTEX_NORMAL ) builder.Normal3fv( m_crackNormal.Base() );
			builder.Color4ub( 27, 22, 18, byte( 48 + 14 * m_crackStage ) );
			if ( TexCoordSize( 0, format ) >= 2 ) builder.TexCoord2f( 0, .5f, .5f );
			builder.AdvanceVertex();
		}
		builder.End();
		mesh->Draw();
	}
	context->SetNumBoneWeights( previousBones );
	context->PopMatrix();
}

int C_Destructible::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( m_fragmentParent.IsValid() && !m_fragmentParent.Get() ) return 0;
	if ( !UsesFractureMesh() )
	{
		const int drawn = BaseClass::DrawModel( flags, instance );
		if ( drawn ) DrawCracks( flags );
		return drawn;
	}
	if ( !( flags & STUDIO_RENDER ) || IsEffectActive( EF_NODRAW ) ) return 0;
	const bool shadowDepth = ( flags & STUDIO_SHADOWDEPTHTEXTURE ) != 0;
	const bool ambientDepth = ( flags & STUDIO_SSAODEPTHTEXTURE ) != 0;
	if ( shadowDepth && IsEffectActive( EF_NOSHADOW ) ) return 0;
	if ( s_buildFrame != gpGlobals->framecount )
	{
		s_buildFrame = gpGlobals->framecount;
		s_clientBuildMS = 0;
	}
	bool needsBuild = !m_renderReady || m_renderVersion != m_version ||
	                  m_renderProfile != m_profile ||
	                  m_renderInterior != m_interiorIndex || m_renderExterior != m_exteriorIndex;
	if ( needsBuild && s_clientBuildMS >= MAX( .1f, destruction_client_build_ms.GetFloat() ) )
		return 0; // A stale surface would cover the new hole (and cast its old shadow).
	if ( needsBuild )
	{
		CFastTimer timer;
		timer.Start();
		EnsureGeometry();
		std::vector<RenderBatch> replacement;
		IMaterial *interior = NULL;
		IMaterial *exteriorOverride = NULL;
		if ( m_interiorIndex >= 0 )
		{
			const char *name = GetMaterialNameFromIndex(m_interiorIndex);
			IMaterial *custom = name ? materials->FindMaterial(name,TEXTURE_GROUP_WORLD,false) : NULL;
			if ( custom && !custom->IsErrorMaterial() ) interior = custom;
		}
		if ( m_exteriorIndex >= 0 )
		{
			const char *name = GetMaterialNameFromIndex(m_exteriorIndex);
			IMaterial *custom = name ? materials->FindMaterial(name,TEXTURE_GROUP_WORLD,false) : NULL;
			if ( custom && !custom->IsErrorMaterial() ) exteriorOverride = custom;
		}
		const auto &authored = s_surfaceCache.ForModel( GetModel() );
		IMaterial *fallback = NULL;
		if ( authored.empty() && GetModel() )
		{
			IMaterial *brushMaterials[64] = {};
			int count = clamp( modelinfo->GetModelMaterialCount( GetModel() ), 0, 64 );
			if ( count ) modelinfo->GetModelMaterials( GetModel(), count, brushMaterials );
			for ( int i = 0; i < count && !fallback; ++i )
				if ( brushMaterials[i] && !brushMaterials[i]->IsErrorMaterial() &&
				     V_strnicmp( brushMaterials[i]->GetName(), "tools/", 6 ) )
					fallback = brushMaterials[i];
		}
		std::map<IMaterial *, std::vector<SurfacePatch>> groups;
		for ( const auto &solid : m_drawGeometry )
			for ( const auto &face : solid.faces )
			{
				std::vector<SurfacePatch> patches;
				CollectSurfacePatches( authored, face, patches );
				for ( auto &patch : patches )
				{
					IMaterial *source = patch.surface ? patch.surface->material : fallback;
					if ( face.interior && interior ) source = interior;
					if ( !face.interior && exteriorOverride ) source = exteriorOverride;
					if ( source ) groups[source].push_back( std::move( patch ) );
				}
			}
		for ( const auto &group : groups )
		{
			RenderBatch batch;
			batch.material = group.first;
			for ( const auto &patch : group.second )
			{
				const auto &face = patch.face;
				auto normal = DestructionGeometry::Normal( face );
				auto u = normal.cross( std::fabs( normal.z ) < .9 ? DestructionGeometry::Point( 0, 0, 1 ) :
				                                                     DestructionGeometry::Point( 0, 1, 0 ) ).normalized();
				auto v = normal.cross( u );
				for ( size_t j = 1; j + 1 < face.vertices.size(); ++j )
				{
					// Geometry uses outward CCW faces. Source's RenderBoxInternal emits
					// p0,p2,p1 for those same faces; keep physics normals outward.
					size_t triangle[3] = { 0, j + 1, j };
					for ( int corner = 0; corner < 3; ++corner )
					{
						const auto &p = face.vertices[triangle[corner]];
						RenderVertex vertex;
						vertex.position = DestructionEngineGeometry::Convert( p );
						vertex.normal = DestructionEngineGeometry::Convert( normal );
						vertex.authoredUV = patch.authoredUV;
						vertex.interior = face.interior;
						vertex.bakedLight = patch.surface ? s_surfaceCache.SampleBakedLight( *patch.surface, vertex.position ) :
						                                      Vector( -1, 0, 0 );
						batch.bakedPeak = MAX( batch.bakedPeak,
						    MAX( vertex.bakedLight.x, MAX( vertex.bakedLight.y, vertex.bakedLight.z ) ) );
						if ( patch.authoredUV )
						{
							const auto &t = patch.surface->texture.textureVecsTexelsPerWorldUnits;
							vertex.u = float( ( p.x*t[0][0] + p.y*t[0][1] + p.z*t[0][2] + t[0][3] ) / patch.surface->width );
							vertex.v = float( ( p.x*t[1][0] + p.y*t[1][1] + p.z*t[1][2] + t[1][3] ) / patch.surface->height );
						}
						else
						{
							double scaleU = 1.0 / 64, scaleV = 1.0 / 64;
							if ( patch.surface )
							{
								const auto &tex = patch.surface->texture.textureVecsTexelsPerWorldUnits;
								scaleU = Vector( tex[0][0], tex[0][1], tex[0][2] ).Length() / patch.surface->width;
								scaleV = Vector( tex[1][0], tex[1][1], tex[1][2] ).Length() / patch.surface->height;
							}
							vertex.u = float( p.dot( u ) * scaleU );
							vertex.v = float( p.dot( v ) * scaleV );
						}
						batch.vertices.push_back( vertex );
					}
				}
			}
			if ( !batch.vertices.empty() ) replacement.push_back( std::move( batch ) );
		}
		m_renderBatches.swap( replacement );
		m_renderMins = m_geometryMins; m_renderMaxs = m_geometryMaxs;
		m_renderReady = true;
		m_renderVersion = m_version;
		m_renderInterior = m_interiorIndex; m_renderExterior = m_exteriorIndex;
		m_renderProfile = m_profile;
		timer.End();
		s_clientBuildMS += timer.GetDuration().GetMillisecondsF();
	}
	if ( m_renderBatches.empty() ) return 0;
	if ( !shadowDepth && !ambientDepth && gpGlobals->curtime >= m_nextLightSample )
	{
		const Vector samplePoint = WorldSpaceCenter() + Vector( 0, 0, 8 );
		engine->ComputeLightingCube( samplePoint, false, m_lightCube );
		Vector average( 0, 0, 0 );
		for ( const Vector &side : m_lightCube ) average += side;
		average *= 1.0f / 6;
		if ( !m_fragmentParent.IsValid() && !m_state )
		{
			Vector staticCube[6], ignored;
			engine->ComputeLighting( samplePoint, NULL, false, ignored, staticCube );
			for ( int side = 0; side < 6; ++side )
				for ( int k = 0; k < 3; ++k )
					m_dynamicCube[side][k] = MAX( 0.0f, m_lightCube[side][k] - staticCube[side][k] );
		}
		for ( int k = 0; k < 3; ++k )
			m_ambientFill[k] = clamp( average[k] * .24f, .06f, .22f );
		m_nextLightSample = gpGlobals->curtime + ( m_state == 2 ? .75f : .25f );
	}
	IMaterial *depthMaterial = ( shadowDepth || ambientDepth ) ? s_surfaceCache.ForDepth( ambientDepth ) : NULL;
	if ( ( shadowDepth || ambientDepth ) && ( !depthMaterial || depthMaterial->IsErrorMaterial() ) ) return 0;
	CMatRenderContextPtr context( materials );
	context->MatrixMode( MATERIAL_MODEL );
	context->PushMatrix();
	context->LoadMatrix( EntityToWorldTransform() );
	const int previousBones = context->GetCurrentNumBones();
	context->SetNumBoneWeights( 0 );
	context->BindLightmapPage( MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE );
	const float charProgress = clamp( m_charAmount, 0.0f, 1.0f );
	const float charRadius = 24.0f + 72.0f * charProgress;
	const float cutLightLimit = clamp( m_ambientFill.x + m_ambientFill.y + m_ambientFill.z, .16f, .60f );
	const bool attached = !m_fragmentParent.IsValid() && !m_state;
	const C_Destructible *parent = m_fragmentParent.Get();
	const Vector &sourceOrigin = parent ? parent->m_lightOrigin : m_lightOrigin;
	const float travel = ( GetAbsOrigin() - sourceOrigin ).Length();
	const float sourceLight = attached ? 1.0f : clamp( 1.0f - travel / 192.0f, 0.0f, 1.0f );
	const bool hdr = g_pMaterialSystemHardwareConfig && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
	float probePeak = 1.0f, dynamicPeak = 0;
	if ( !depthMaterial )
		for ( int side = 0; side < 6; ++side )
			for ( int k = 0; k < 3; ++k )
			{
				probePeak = MAX( probePeak, m_lightCube[side][k] );
				if ( attached ) dynamicPeak = MAX( dynamicPeak, m_dynamicCube[side][k] );
			}
	// Stream cached CPU triangles through the render context. The queued context
	// owns these buffers, avoiding one static D3D allocation per debris mesh.
	for ( const auto &batch : m_renderBatches )
	{
		const float peak = MAX( probePeak, batch.bakedPeak * sourceLight + dynamicPeak );
		int lightGain = 1;
		if ( hdr && !depthMaterial )
			while ( lightGain < 16 && lightGain < peak ) lightGain *= 2;
		IMaterial *material = depthMaterial ? depthMaterial : s_surfaceCache.ForFracture( batch.material, lightGain );
		if ( !material || material->IsErrorMaterial() ) continue;
		const VertexFormat_t format = material->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED;
		const int vertexFlags = VertexFlags( format );
		if ( !( vertexFlags & VERTEX_POSITION ) ) continue;
		context->Bind( material );
		int capacity = MIN( 1536, MIN( context->GetMaxVerticesToRender( material ), context->GetMaxIndicesToRender() ) );
		capacity -= capacity % 3;
		if ( capacity < 3 ) continue;
		for ( size_t first = 0; first < batch.vertices.size(); first += capacity )
		{
			int vertices = MIN( capacity, int( batch.vertices.size() - first ) );
			if ( vertices < 3 || vertices % 3 ) break;
			IMesh *mesh = context->GetDynamicMeshEx( format, true, NULL, NULL, material );
			if ( !mesh ) break;
			CMeshBuilder builder;
			builder.Begin( mesh, MATERIAL_TRIANGLES, vertices / 3 );
			for ( int i = 0; i < vertices; ++i )
			{
				const auto &vertex = batch.vertices[first + i];
				builder.Position3fv( vertex.position.Base() );
				if ( vertexFlags & VERTEX_NORMAL ) builder.Normal3fv( vertex.normal.Base() );
				if ( vertexFlags & VERTEX_COLOR )
				{
					Vector normal;
					VectorRotate( vertex.normal, EntityToWorldTransform(), normal );
					const bool baked = attached && vertex.authoredUV && vertex.bakedLight.x >= 0;
					const Vector *cube = baked ? m_dynamicCube : m_lightCube;
					Vector light = cube[normal.x < 0 ? 1 : 0] * Square( normal.x ) +
					               cube[normal.y < 0 ? 3 : 2] * Square( normal.y ) +
					               cube[normal.z < 0 ? 5 : 4] * Square( normal.z );
					if ( baked ) light += vertex.bakedLight;
					else if ( vertex.bakedLight.x >= 0 )
					{
						// A fresh break inherits the lighting around its source.
						// Blend it out as rubble travels into another light probe.
						const float inherit = sourceLight * ( vertex.authoredUV ? .75f : .35f );
						light += ( vertex.bakedLight - light ) * inherit;
					}
					if ( vertex.interior )
					{
						// New cut faces lack baked occlusion. Keep direct light from
						// the source face from lighting the inside of the slab.
						const float brightest = MAX( light.x, MAX( light.y, light.z ) );
						if ( brightest > cutLightLimit )
							light *= cutLightLimit / brightest;
					}
					float charLight = 1.0f;
					if ( charProgress > 0 )
					{
						const float distance = ( vertex.position - m_burnPosition ).Length();
						const float soot = clamp( ( charRadius - distance ) / 24.0f, 0.0f, 1.0f );
						charLight -= .78f * charProgress * soot;
					}
					for ( int k = 0; k < 3; ++k )
					{
						const float floor = baked ? 0.0f : m_ambientFill[k];
						light[k] = clamp( MAX( light[k], floor ) * charLight / lightGain, 0.0f, 1.0f );
					}
					// UnlitGeneric decodes vertex RGB with GammaToLinear.
					builder.Color4ub( byte( RoundFloatToInt( 255 * LinearToGamma( light.x ) ) ),
					                  byte( RoundFloatToInt( 255 * LinearToGamma( light.y ) ) ),
					                  byte( RoundFloatToInt( 255 * LinearToGamma( light.z ) ) ), 255 );
				}
				if ( TexCoordSize( 0, format ) >= 2 ) builder.TexCoord2f( 0, vertex.u, vertex.v );
				if ( TexCoordSize( 1, format ) >= 2 ) builder.TexCoord2f( 1, .5f, .5f );
				if ( TexCoordSize( 2, format ) >= 2 ) builder.TexCoord2f( 2, 0, 0 );
				builder.AdvanceVertex();
			}
			builder.End();
			mesh->Draw();
		}
	}
	context->SetNumBoneWeights( previousBones );
	context->PopMatrix();
	DrawCracks( flags );
	return 1;
}
