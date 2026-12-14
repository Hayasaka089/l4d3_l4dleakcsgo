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
sub(p,'#define SPHASH_LEVEL_SKIP\t2','#define SPHASH_LEVEL_SKIP\t2\n#define SPHASH_MAX_LEVELS\t6 // up to a 256k-wide world with 256-unit finest voxels')
sub(p,'\t// Various optimizations I\'ve made require 4 levels\n\tAssert( m_nLevelCount == 4 );','\t// All traversals use m_nLevelCount. Four levels remain the legacy case.\n\tAssert( m_nLevelCount <= SPHASH_MAX_LEVELS );')
sub(p,'\t// Reset the enumeration id.\n\tmemset( m_pVisits, 0, sizeof( m_pVisits ) );','\t// Reset the enumeration id and recycled visit slots for the new map.\n\tmemset( m_pVisits, 0, sizeof( m_pVisits ) );\n\tm_nNextVisitBit = 0;\n\tm_AvailableVisitBits.RemoveAll();')
# Use the same order for all levels, without fixed four-level array accesses.
s=read(p); a=s.index('\tif ( !m_pVoxelHash[0].EnumerateElementsInBox(',s.index('void CVoxelTree::EnumerateElementsInBox')); b=s.index('\n\tm_lock.UnlockRead();\n\tEndVisit( pPrevVisits );\n}',a)
put(p,s[:a]+'''	for ( int level = 0; level < m_nLevelCount; ++level )
	{
		if ( !m_pVoxelHash[level].EnumerateElementsInBox( listMask, vs, ve, mins, maxs, pIterator ) )
			break;
		vs = ConvertToNextLevel( vs );
		ve = ConvertToNextLevel( ve );
	}
'''+s[b:])
s=read(p); a=s.index('\t\tif ( !m_pVoxelHash[0].EnumerateElementsInSingleVoxel(',s.index('bool CVoxelTree::EnumerateElementsAlongRay_Ray')); b=s.index('\n\t}',a)
put(p,s[:a]+'''		for ( int level = 0; level < m_nLevelCount; ++level )
		{
			if ( !m_pVoxelHash[level].EnumerateElementsInSingleVoxel( voxelStart, intersectRay, listMask, pIterator ) )
				return false;
			voxelStart = ConvertToNextLevel( voxelStart );
		}
		return true;'''+s[b:])
s=read(p); a=s.index('\t// Deal with all levels',s.index('bool CVoxelTree::EnumerateElementsAlongRay_Ray')); b=s.index('\n\t\tif ( tMax[0] >= 1.0f',a)
put(p,s[:a]+'''	// Visit a coarse voxel only when crossing into it. Preserve level ordering.
	Voxel_t previous[SPHASH_MAX_LEVELS];
	for ( int level = 0; level < m_nLevelCount; ++level )
		previous[level].uiVoxel = 0xFFFFFFFF;

	while ( 1 )
	{
		Voxel_t current = voxelCurrent;
		for ( int level = 0; level < m_nLevelCount; ++level )
		{
			if ( level == 0 || current.uiVoxel != previous[level].uiVoxel )
			{
				if ( !m_pVoxelHash[level].EnumerateElementsInVoxel( current, intersectRay, listMask, pIterator ) )
					return false;
				previous[level] = current;
			}
			current = ConvertToNextLevel( current );
		}
'''+s[b:])
sub(p,'\n\t\tov1 = v1; ov2 = v2; ov3 = v3;\n\t\tv1 = ConvertToNextLevel( voxelCurrent );\n\t\tv2 = ConvertToNextLevel( v1 );\n\t\tv3 = ConvertToNextLevel( v2 );','')
sub(p,'int voxelBounds[4][2][3]','int voxelBounds[SPHASH_MAX_LEVELS][2][3]',3)
s=read(p); a=s.index('\tint nLastVoxel1[3];',s.index('bool CVoxelTree::EnumerateElementsAlongRay_ExtrudedRay')); b=s.index('\n\t// Walk the voxels',a)
put(p,s[:a]+'''	int lastVoxel[SPHASH_MAX_LEVELS][3];
	for ( int level = 1; level < m_nLevelCount; ++level )
	{
		for ( int axis = 0; axis < 3; ++axis )
		{
			const int index = ( nStep[axis] > 0 ) ? 1 : 0;
			lastVoxel[level][axis] = voxelBounds[level][index][axis];
		}
	}
'''+s[b:])
for axis in ['iMinAxis','iAxis']:
 old='\n'.join('\t\t\tvoxelBounds['+str(k)+'][nIndex]['+axis+'] = voxelBounds[0][nIndex]['+axis+'] >> '+('SPHASH_LEVEL_SKIP' if k==1 else '('+str(k)+' * SPHASH_LEVEL_SKIP)')+';' for k in range(1,4))
 sub(p,old,'\t\t\tfor ( int level = 1; level < m_nLevelCount; ++level )\n\t\t\t\tvoxelBounds[level][nIndex]['+axis+'] = voxelBounds[0][nIndex]['+axis+'] >> ( level * SPHASH_LEVEL_SKIP );')
s=read(p); a=s.index('\t\t\tif ( nLastVoxel1[iAxis]',s.index('bool CVoxelTree::EnumerateElementsAlongRay_ExtrudedRay')); b=s.index('\n\t\t}\n\t}',a)
put(p,s[:a]+'''			for ( int level = 1; level < m_nLevelCount; ++level )
			{
				if ( lastVoxel[level][iAxis] != voxelBounds[level][nIndex][iAxis] )
				{
					lastVoxel[level][iAxis] = voxelBounds[level][nIndex][iAxis];
					if ( !m_pVoxelHash[level].EnumerateElementsAlongRay_ExtrudedRaySlice( listMask, pIterator, intersectSweptBox, voxelBounds[level][0], voxelBounds[level][1], iAxis, nStep ) )
						return false;
				}
			}'''+s[b:])
s=read(p); a=s.index('\tif ( !m_pVoxelHash[0].EnumerateElementsAtPoint(',s.index('void CVoxelTree::EnumerateElementsAtPoint')); b=s.index('\n\tm_lock.UnlockRead();\n}',a)
put(p,s[:a]+'''	for ( int level = 0; level < m_nLevelCount; ++level )
	{
		if ( !m_pVoxelHash[level].EnumerateElementsAtPoint( listMask, v, pt, pIterator ) )
			break;
		v = ConvertToNextLevel( v );
	}'''+s[b:])
# Adaptive large-box enumeration: only occupied voxels; sort the keys to retain
# exactly the same x/y/z visitation order. Leave the small-volume hot path alone.
s=read(p); a=s.index('bool CVoxelHash::EnumerateElementsInBox(')
# comparator must precede function; use sort key whose numeric order is x-major
put(p,s[:a]+'''static int CompareSpatialVoxelOrder( const uint32 *a, const uint32 *b )
{
	return *a < *b ? -1 : ( *a > *b ? 1 : 0 );
}

'''+s[a:])
s=read(p); a=s.index('\n\t// Hijack what can feel like infinite iteration over voxels',s.index('bool CVoxelHash::EnumerateElementsInBox('))
put(p,s[:a]+'''
	// Wide queries should not walk millions of empty cells. Sparse enumeration
	// uses the same intersection tests and deterministic x/y/z callback order.
	const uint64 volume = ( uint64(cx) + 1 ) * ( uint64(cy) + 1 ) * ( uint64(cz) + 1 );
	if ( volume > 4096 && volume > uint64( m_aVoxelHash.Count() ) * 8 )
	{
		CUtlVector<uint32> occupied;
		FOR_EACH_HASHTABLE( m_aVoxelHash, handle )
		{
			Voxel_t v;
			v.uiVoxel = m_aVoxelHash.Key( handle );
			if ( v.bitsVoxel.x >= vmin.bitsVoxel.x && v.bitsVoxel.x <= vmax.bitsVoxel.x &&
			     v.bitsVoxel.y >= vmin.bitsVoxel.y && v.bitsVoxel.y <= vmax.bitsVoxel.y &&
			     v.bitsVoxel.z >= vmin.bitsVoxel.z && v.bitsVoxel.z <= vmax.bitsVoxel.z )
			{
				occupied.AddToTail( ( v.bitsVoxel.x << 21 ) | ( v.bitsVoxel.y << 10 ) | v.bitsVoxel.z );
			}
		}
		occupied.Sort( &CompareSpatialVoxelOrder );
		FOR_EACH_VEC( occupied, i )
		{
			Voxel_t v;
			v.bitsVoxel.x = occupied[i] >> 21;
			v.bitsVoxel.y = ( occupied[i] >> 10 ) & 0x7FF;
			v.bitsVoxel.z = occupied[i] & 0x3FF;
			if ( !EnumerateElementsInVoxel( v, rect, listMask, pIterator ) )
				return false;
		}
		return true;
	}
'''+s[a:])
# Avoid overflowing packed coordinates for sweeps with extents outside the world.
# Do not widen global coordinate protocol yet.
sub(p,'// up to a 256k-wide world with 256-unit finest voxels','// reserved hierarchy depth; world coordinate protocol remains unchanged')
# Improve compiler memory usage: centroids are indexed by faces not edges.
for p in ['utils/vrad/lightmap.cpp','utils/vrad/vrad.h']:
 sub(p,'face_centroids[MAX_MAP_EDGES]','face_centroids[MAX_MAP_FACES]')
p='utils/common/bsplib.cpp'
sub(p,'\tif ( HasLump( LUMP_FACES_HDR ) )\n\t\tnumfaces_hdr = CopyLump( LUMP_FACES_HDR, dfaces_hdr, LUMP_FACES_VERSION );','\tif ( HasLump( LUMP_FACES_HDR ) )\n\t{\n\t\tValidateFixedLumpCapacity( LUMP_FACES_HDR, sizeof(dfaces_hdr) );\n\t\tnumfaces_hdr = CopyLump( LUMP_FACES_HDR, dfaces_hdr, LUMP_FACES_VERSION );\n\t}')
sub(p,'\t\t\tint count = length / size;\n\n\t\t\tvoid *pSrcBase','\t\t\tint count = length / size;\n\t\t\tif ( count > MAX_MAP_LEAFS )\n\t\t\t\tError( "Too many legacy BSP leaves: %d (limit %d)", count, MAX_MAP_LEAFS );\n\n\t\t\tvoid *pSrcBase')
sub(p,'\tcase 1:\n\t\treturn CopyLump( LUMP_LEAFS, dleafs );','\tcase 1:\n#if !defined( _X360 ) && !defined( BSP_USE_LESS_MEMORY )\n\t\tValidateFixedLumpCapacity( LUMP_LEAFS, sizeof(dleafs) );\n#endif\n\t\treturn CopyLump( LUMP_LEAFS, dleafs );')
for p,(r,s) in D.items():
 Path(p).write_bytes((s.replace('\n','\r\n') if b'\r\n' in r else s).encode('latin1')); print('updated',p)

