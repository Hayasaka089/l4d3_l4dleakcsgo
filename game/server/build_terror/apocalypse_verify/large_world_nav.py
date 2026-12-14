from pathlib import Path
D={}
def get(p):
 if p not in D:
  raw=Path(p).read_bytes(); D[p]=[raw,raw.decode('latin1').replace('\r\n','\n')]
 return D[p][1]
def put(p,s): D[p][1]=s
def sub(p,a,b,n=1):
 s=get(p); assert s.count(a)==n,(p,a,s.count(a)); put(p,s.replace(a,b))
b='game/server/'
h=b+'nav_mesh.h'; m=b+'nav_mesh.cpp'; a=b+'nav_area.cpp'
src=get(h)
idx=src.index('#include ')
put(h,src[:idx]+'#include "tier1/utlhashtable.h"\n'+src[idx:])
src=get(h); start=src.index('\tenum { HASH_TABLE_SIZE = 256 };'); end=src.index('\n\n',start)
put(h,src[:start]+'''	// ID lookups must remain close to constant time as campaigns grow.
	CUtlHashtable<unsigned int, CNavArea *> m_areaByID;
	void RebuildAreaIDIndex();
'''+src[end:])
src=get(h); start=src.index('inline int CNavMesh::ComputeHashKey('); end=src.index('\n}',start)+2
put(h,src[:start]+src[end:])
# Keep original 300 unit cells for existing maps. Bound dense grid memory on very large maps.
sub(m,'''	m_grid.RemoveAll();

	m_minX = minX;
	m_minY = minY;

	m_gridSizeX = (int)((maxX - minX) / m_gridCellSize) + 1;
	m_gridSizeY = (int)((maxY - minY) / m_gridCellSize) + 1;

	m_grid.SetCount( m_gridSizeX * m_gridSizeY );''','''	m_grid.RemoveAll();
	m_areaByID.RemoveAll();
	m_transientAreas.RemoveAll();
	m_areaCount = 0;

	// Empty meshes use a single cell. Ordinary maps retain the original grid.
	if ( !IsFinite( minX ) || !IsFinite( maxX ) || maxX < minX )
		minX = maxX = 0.0f;
	if ( !IsFinite( minY ) || !IsFinite( maxY ) || maxY < minY )
		minY = maxY = 0.0f;
	m_minX = minX;
	m_minY = minY;

	const double spanX = static_cast<double>( maxX ) - minX;
	const double spanY = static_cast<double>( maxY ) - minY;
	const int maxGridCells = 256 * 1024;
	m_gridCellSize = 300.0f;
	// Check in double before converting to int or multiplying dimensions.
	while ( ( floor( spanX / m_gridCellSize ) + 1.0 ) *
	        ( floor( spanY / m_gridCellSize ) + 1.0 ) > maxGridCells )
		m_gridCellSize *= 2.0f;

	m_gridSizeX = static_cast<int>( spanX / m_gridCellSize ) + 1;
	m_gridSizeY = static_cast<int>( spanY / m_gridCellSize ) + 1;
	m_grid.SetCount( m_gridSizeX * m_gridSizeY );
	if ( m_gridCellSize > 300.0f )
		Msg( "[NAV] Large-world grid: %d x %d cells, %.0f units per cell\\n",
		     m_gridSizeX, m_gridSizeY, m_gridCellSize );''')
sub(m,'''	// clear the hash table
	for( int i=0; i<HASH_TABLE_SIZE; ++i )
	{
		m_hashTable[i] = NULL;
	}''','''	// Incremental generation keeps the old areas live until AllocateGrid rebuilds the index.
	if ( !incremental )
		m_areaByID.Purge();''')
src=get(m); start=src.index('\t// add to hash table',src.index('void CNavMesh::AddNavArea')); end=src.index('\n\tif ( area->GetAttributes()',start)
put(m,src[:start]+'''	// Duplicate IDs are invalid, but retain the last inserted area as the old hash did.
	const UtlHashHandle_t handle = m_areaByID.Insert( area->GetID(), area );
	m_areaByID.Element( handle ) = area;
'''+src[end:])
src=get(m); start=src.index('\t// remove from hash table',src.index('void CNavMesh::RemoveNavArea')); end=src.index('\n\tif ( area->GetAttributes()',start)
put(m,src[:start]+'''	const UtlHashHandle_t handle = m_areaByID.Find( area->GetID() );
	if ( handle != m_areaByID.InvalidHandle() && m_areaByID.Element( handle ) == area )
		m_areaByID.Remove( area->GetID() );
'''+src[end:])
src=get(m); start=src.index('\tint key = ComputeHashKey( id );',src.index('CNavArea *CNavMesh::GetNavAreaByID')); end=src.index('\n}',start)
put(m,src[:start]+'''	const UtlHashHandle_t handle = m_areaByID.Find( id );
	return handle != m_areaByID.InvalidHandle() ? m_areaByID.Element( handle ) : NULL;'''+src[end:])
src=get(m); start=src.index('\n}',src.index('CNavArea *CNavMesh::GetNavAreaByID'))+2
put(m,src[:start]+'''

// Rebuild only the ID lookup after renumbering, not the spatial grid or actor lists.
void CNavMesh::RebuildAreaIDIndex()
{
	m_areaByID.RemoveAll();
	FOR_EACH_VEC( TheNavAreas, it )
	{
		CNavArea *area = TheNavAreas[it];
		const UtlHashHandle_t handle = m_areaByID.Insert( area->GetID(), area );
		m_areaByID.Element( handle ) = area;
	}
}
'''+src[start:])
sub(a,'''		// remove and re-add the area from the nav mesh to update the hashed ID
		TheNavMesh->RemoveNavArea( area );
		TheNavMesh->AddNavArea( area );
	}
}''','''	}
	// Rebuild once after all IDs have changed. Removing using the new ID could
	// otherwise leave a stale bucket or evict a different area.
	TheNavMesh->RebuildAreaIDIndex();
}''')
# Preserve the original visit order, but enumerate only the outer ring, not its interior.
sub(m,'''	int shiftLimit = ceil(maxDist / m_gridCellSize);''','''	const int maxRing = MAX( MAX( originX, m_gridSizeX - 1 - originX ),
	                         MAX( originY, m_gridSizeY - 1 - originY ) );
	int shiftLimit = static_cast<int>( MIN( static_cast<double>( maxRing ),
	                                      ceil( static_cast<double>( maxDist ) / m_gridCellSize ) ) );''')
src=get(m); start=src.index('\t\tfor( int x = originX - shift;',src.index('CNavArea *CNavMesh::GetNearestNavArea( const Vector')); end=src.index('\n\t\t\t\tNavAreaVector *areaVector',start)
put(m,src[:start]+'''		const int left = originX - shift, right = originX + shift;
		const int bottom = originY - shift, top = originY + shift;
		const int xBegin = MAX( 0, left ), xEnd = MIN( m_gridSizeX - 1, right );
		const int yBegin = MAX( 0, bottom ), yEnd = MIN( m_gridSizeY - 1, top );
		for ( int x = xBegin; x <= xEnd; ++x )
		{
			const bool verticalEdge = ( x == left || x == right );
			// Keep the same x-major traversal and tie-breaking. Interior columns
			// visit only the two horizontal edges, if those are within the grid.
			const int firstY = verticalEdge ? yBegin : bottom;
			const int lastY = verticalEdge ? yEnd : top;
			const int stepY = verticalEdge ? 1 : MAX( 1, top - bottom );
			for ( int y = firstY; y <= lastY; y += stepY )
			{
				if ( y < yBegin || y > yEnd )
					continue;
'''+src[end:])
sub(m,'shiftLimit = shift+1;','shiftLimit = MIN( shift+1, maxRing );')
# cache invariant start trace per call, lazy so no added work when no candidate qualifies
sub(m,'\tsource.z += HalfHumanHeight;','\tsource.z += HalfHumanHeight;\n\tVector safePos;\n\tbool safePosKnown = false;')
src=get(m); start=src.index('\t\t\t\t\t\tVector safePos;',src.index('CNavArea *CNavMesh::GetNearestNavArea( const Vector')); end=src.index('\n\n\t\t\t\t\t\t// Don\'t bother tracing',start)
put(m,src[:start]+'''						if ( !safePosKnown )
						{
							UTIL_TraceLine( pos, pos + Vector( 0, 0, StepHeight ), MASK_ZOMBIESOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &result );
							safePos = result.startsolid ? result.endpos + Vector( 0, 0, 1.0f ) : pos;
							safePosKnown = true;
						}'''+src[end:])
# No format or load logic changes.
for p,(raw,s) in D.items():
 Path(p).write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode('latin1')); print('updated',p)

