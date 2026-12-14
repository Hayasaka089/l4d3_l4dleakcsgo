from pathlib import Path
D={}
def read(p):
 if p not in D:
  r=Path(p).read_bytes(); D[p]=[r,r.decode('latin1').replace('\r\n','\n')]
 return D[p][1]
def put(p,s): D[p][1]=s
def sub(p,a,b,n=1):
 s=read(p); assert s.count(a)==n,(p,a,s.count(a)); put(p,s.replace(a,b))
p='engine/spatialpartition.cpp'
sub(p,'#include "utlhash.h"','#include "utlhash.h"\n#include "tier1/utlhashtable.h"')
sub(p,'typedef CUtlHashFixed<intp, SPHASH_BUCKET_COUNT, CUtlHashFixedGenericHash<SPHASH_BUCKET_COUNT> > CHashTable;','typedef CUtlStableHashtable<uint32, intp, DefaultHashFunctor<uint32>, DefaultEqualFunctor<uint32>, uint32> CHashTable;')
s=read(p).replace('UtlHashFixedHandle_t','UtlHashHandle_t')
put(p,s)
sub(p,'m_aVoxelHash.FastInsert( voxel.uiVoxel, iEntity )','m_aVoxelHash.Insert( voxel.uiVoxel, iEntity )')
sub(p,'m_aVoxelHash.Remove( hHash );','m_aVoxelHash.Remove( m_aVoxelHash.Key( hHash ) );')
sub(p,'#define SPHASH_BUCKET_COUNT\t\t\t512\n','')
s=read(p); a=s.index('\tint nHashBucketCount = SPHASH_BUCKET_COUNT >> nLevel;'); b=s.index('\tm_nVoxelDelta[0]',a); put(p,s[:a]+s[b:])
s=read(p); a=s.index('\tint nBucketCount = SPHASH_BUCKET_COUNT;',s.index('int CVoxelHash::EntityCount()')); b=s.index('\treturn nCount;',a)
put(p,s[:a]+'''	FOR_EACH_HASHTABLE( m_aVoxelHash, hHash )
	{
		for ( intp iEntity = m_aVoxelHash.Element( hHash ); iEntity != m_aEntityList.InvalidIndex(); iEntity = m_aEntityList.Next( iEntity ) )
			++nCount;
	}
'''+s[b:])
s=read(p); a=s.index('\tint nBucketCount = SPHASH_BUCKET_COUNT;',s.index('void CVoxelHash::RenderAllObjectsInTree')); b=s.index('\tm_pTree->EndVisit( pPrevVisits );',a)
put(p,s[:a]+'''	CPartitionVisits *pPrevVisits = m_pTree->BeginVisit();
	CPartitionVisitor visitor( m_pTree );
	FOR_EACH_HASHTABLE( m_aVoxelHash, hHash )
	{
		for ( intp iEntity = m_aVoxelHash.Element( hHash ); iEntity != m_aEntityList.InvalidIndex(); iEntity = m_aEntityList.Next( iEntity ) )
			RenderObjectInVoxel( m_aEntityList[iEntity].m_handle, &visitor, flTime );
	}

'''+s[b:])
# A moved object can have the same packed coordinate at a different level.
sub(p,'if ( info.m_voxelMin.uiVoxel == voxelMin.uiVoxel && info.m_voxelMax.uiVoxel == voxelMax.uiVoxel )','if ( info.m_nLevel[m_TreeId] == nLevel && info.m_voxelMin.uiVoxel == voxelMin.uiVoxel && info.m_voxelMax.uiVoxel == voxelMax.uiVoxel )')
sub(p,'flDistStart = ray.m_Start[iAxis] - ( -MAX_COORD_FLOAT + 5.0f );\n\t\t\t\tflT = flDistStart / ray.m_Delta[iAxis];','flDistStart = ( MAX_COORD_FLOAT - 5.0f ) - ray.m_Start[iAxis];\n\t\t\t\tflT = flDistStart / ray.m_Delta[iAxis];')
# Replace opaque bit-mask with component-wise shifts, retaining packed 32-bit keys.
sub(p,'res.uiVoxel = ( ( v.uiVoxel >> SPHASH_LEVEL_SKIP ) & 0xFFCFF9FF );','res.bitsVoxel.x = v.bitsVoxel.x >> SPHASH_LEVEL_SKIP;\n\tres.bitsVoxel.y = v.bitsVoxel.y >> SPHASH_LEVEL_SKIP;\n\tres.bitsVoxel.z = v.bitsVoxel.z >> SPHASH_LEVEL_SKIP;')
# Correct misleading upper assertions: 11/11/10 bits and reserve space for positive boundary.
sub(p,'Assert( ( m_nVoxelDelta[0] >= 0 ) && ( m_nVoxelDelta[0] <= ( 1 << 10 ) ) );\n\tAssert( ( m_nVoxelDelta[1] >= 0 ) && ( m_nVoxelDelta[1] <= ( 1 << 10 ) ) );\n\tAssert( ( m_nVoxelDelta[2] >= 0 ) && ( m_nVoxelDelta[2] <= ( 1 << 9 ) ) );','Assert( m_nVoxelDelta[0] > 0 && m_nVoxelDelta[0] < ( 1 << 11 ) );\n\tAssert( m_nVoxelDelta[1] > 0 && m_nVoxelDelta[1] < ( 1 << 11 ) );\n\tAssert( m_nVoxelDelta[2] > 0 && m_nVoxelDelta[2] < ( 1 << 10 ) );')
# Actually increase only limits whose reference representation can already store them.
p='public/bspfile.h'
sub(p,'#define\tMAX_MAP_EDGES\t\t\t\t\t256000\n#define\tMAX_MAP_SURFEDGES\t\t\t\t512000','''#ifdef TERROR
// Surface-edge offsets and signed edge references are 32-bit in VBSP v21.
// Vertex IDs remain 16-bit; do not confuse these separate limits.
#define MAX_MAP_EDGES 1024000
#define MAX_MAP_SURFEDGES 2048000
#else
#define	MAX_MAP_EDGES				256000
#define	MAX_MAP_SURFEDGES				512000
#endif''')
sub(p,'#define MAX_MAP_LIGHTING 0x4000000','#define MAX_MAP_LIGHTING 0x10000000 // 256 MiB per lighting lump')
sub(p,'#define MAX_MAP_VISIBILITY 0x2000000','#define MAX_MAP_VISIBILITY 0x8000000 // 128 MiB compressed visibility')
# Validate surfedge indices before accessing temporary edge array.
p='engine/modelloader.cpp'
sub(p,'medge_t *Mod_LoadEdges ( void )','medge_t *Mod_LoadEdges ( int &edgeCount )')
sub(p,'count = lh.LumpSize() / sizeof(*in);\n\tmedge_t *pedges = new medge_t[count];','count = lh.LumpSize() / sizeof(*in);\n\tif ( count < 1 || count > MAX_MAP_EDGES )\n\t\tHost_Error( "Mod_LoadEdges: invalid edge count %d in %s", count, lh.GetMapPathName() );\n\tedgeCount = count;\n\tmedge_t *pedges = new medge_t[count];')
sub(p,'void Mod_LoadSurfedges( medge_t *pedges )','void Mod_LoadSurfedges( medge_t *pedges, int edgeCount )')
sub(p,'if (count < 1 || count >= MAX_MAP_SURFEDGES)','if (count < 1 || count > MAX_MAP_SURFEDGES)')
sub(p,'int edge = in[i];\n\t\tint index = 0;','int edge = in[i];\n\t\tif ( edge <= -edgeCount || edge >= edgeCount )\n\t\t\tHost_Error( "Mod_LoadSurfedges: invalid edge index %d in %s", edge, lh.GetMapPathName() );\n\t\tint index = 0;')
sub(p,'medge_t *pedges = Mod_LoadEdges();','int edgeCount = 0;\n\t\tmedge_t *pedges = Mod_LoadEdges( edgeCount );')
sub(p,'Mod_LoadSurfedges( pedges );','Mod_LoadSurfedges( pedges, edgeCount );')
# Prevent overflows in compiler's fixed arrays when reading enlarged or unsupported maps.
p='utils/common/bsplib.cpp'
s=read(p); a=s.index('//-----------------------------------------------------------------------------\n//\tAdd Lumps of integral types without datadescs')
put(p,s[:a]+'''// Fixed-array destinations must be checked before CopyLump writes to them.
// Vector/allocated destinations retain their existing allocation paths.
static void ValidateFixedLumpCapacity( int lump, size_t capacity )
{
	const size_t bytes = g_Lumps.bLumpFixed[lump] ? g_Lumps.size[lump] : g_pBSPHeader->lumps[lump].filelen;
	if ( bytes > capacity )
		Error( "BSP lump %d (%s) is too large for this compiler: %llu bytes, capacity %llu", lump, GetLumpName(lump),
		       static_cast<unsigned long long>(bytes), static_cast<unsigned long long>(capacity) );
}

'''+s[a:])
# target specific fixed arrays at call site; no overload ambiguity with pointers.
for name,arr in [('LUMP_MODELS','dmodels'),('LUMP_VERTEXES','dvertexes'),('LUMP_PLANES','dplanes'),('LUMP_NODES','dnodes'),('LUMP_FACES','dfaces'),('LUMP_EDGES','dedges')]:
 s=read(p); import re
 pat=r'(?m)^(\t[^\n]*CopyLump\(\s*'+name+r'\s*,\s*'+arr+r'\b[^\n]*);'
 mt=re.search(pat,s); assert mt,(name,arr)
 put(p,s[:mt.start()]+'\tValidateFixedLumpCapacity( '+name+', sizeof('+arr+') );\n'+s[mt.start():])
for name,arr in [('LUMP_SURFEDGES','dsurfedges'),('LUMP_VISIBILITY','dvisdata'),('LUMP_LEAFFACES','dleaffaces'),('LUMP_LEAFBRUSHES','dleafbrushes')]:
 s=read(p); pat=r'(?m)^(\t[^\n]*CopyLump\s*\(\s*FIELD_\w+\s*,\s*'+name+r'\s*,\s*'+arr+r'\b[^\n]*);'
 mt=re.search(pat,s); assert mt,(name,arr)
 put(p,s[:mt.start()]+'\tValidateFixedLumpCapacity( '+name+', sizeof('+arr+') );\n'+s[mt.start():])
# Guard plane emission before indexing fixed arrays; no change to valid maps.
p='utils/vbsp/writebsp.cpp'
sub(p,'\tmp = g_MainMap->mapplanes;\n\tfor (i=0 ; i<g_MainMap->nummapplanes ; i++, mp++)','\tif ( g_MainMap->nummapplanes > MAX_MAP_PLANES - numplanes )\n\t\tError( "Too many BSP planes (%d, limit %d). Legacy face/brushside references are 16-bit.", numplanes + g_MainMap->nummapplanes, MAX_MAP_PLANES );\n\tmp = g_MainMap->mapplanes;\n\tfor (i=0 ; i<g_MainMap->nummapplanes ; i++, mp++)')
for p,(raw,s) in D.items():
 Path(p).write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode('latin1')); print('updated',p)

