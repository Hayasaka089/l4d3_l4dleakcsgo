// TerrorNavFile.cpp
// Save/Load functionality for the Terror nav mesh
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "nav_mesh.h"
#include "nav_pathfind.h"
#include "terrornav.h"
#include "terrorgamerules.h"
#ifdef TERROR
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "engine/IEngineTrace.h"
#endif

extern ConVar NavMaxViewDistance;
extern ConVar ZombiePopulation;

extern int AreaSortFunc(const TerrorNavArea::AreaBindInfo *pLeft, const TerrorNavArea::AreaBindInfo *pRight);

//--------------------------------------------------------------------------------------------------------------
//
// The 'place directory' is used to save and load places from
// nav files in a size-efficient manner that also allows for the 
// order of the place ID's to change without invalidating the
// nav files.
//
// The place directory is stored in the nav file as a list of 
// place name strings.  Each nav area then contains an index
// into that directory, or zero if no place has been assigned to 
// that area.
//
class TerrorPlaceDirectory
{
public:

	typedef unsigned short IndexType;	// Stored as UnsignedShort - change and you'll have to version

	void Reset( void )
	{
		m_directory.RemoveAll();
	}

	/// return true if this place is already in the directory
	bool IsKnown( Place place ) const
	{
		return m_directory.HasElement( place );
	}

	/// return the directory index corresponding to this Place (0 = no entry)
	IndexType GetIndex( Place place ) const
	{
		if (place == UNDEFINED_PLACE)
			return 0;

		int i = m_directory.Find( place );

		if (i < 0)
		{
			AssertMsg( false, "TerrorPlaceDirectory::GetIndex failure" );
			return 0;
		}

		return (IndexType)(i+1);
	}

	/// add the place to the directory if not already known
	void AddPlace( Place place )
	{
		if (place == UNDEFINED_PLACE)
			return;

		Assert( place < 1000 );

		if (IsKnown( place ))
			return;

		m_directory.AddToTail( place );
	}

	/// given an index, return the Place
	Place IndexToPlace( IndexType entry ) const
	{
		if (entry == 0)
			return UNDEFINED_PLACE;

		int i = entry-1;

		if (i >= m_directory.Count())
		{
			AssertMsg( false, "TerrorPlaceDirectory::IndexToPlace: Invalid entry" );
			return UNDEFINED_PLACE;
		}

		return m_directory[ i ];
	}

	/// store the directory
	void Save( CUtlBuffer &fileBuffer )
	{
		// store number of entries in directory
		IndexType count = (IndexType)m_directory.Count();
		fileBuffer.PutUnsignedShort( count );

		// store entries		
		for( int i=0; i<m_directory.Count(); ++i )
		{
			const char *placeName = TheTerrorNavMesh()->FogPlaceToName( m_directory[i] );
			if ( !placeName )
			{
				placeName = "";
			}

			// store string length followed by string itself
			unsigned short len = (unsigned short)(strlen( placeName ) + 1);
			fileBuffer.PutUnsignedShort( len );
			fileBuffer.Put( placeName, len );
		}
	}

	/// load the directory
	void Load( CUtlBuffer &fileBuffer )
	{
		// read number of entries
		IndexType count = fileBuffer.GetUnsignedShort();

		m_directory.RemoveAll();

		// read each entry
		char placeName[256];
		unsigned short len;
		for( int i=0; i<count; ++i )
		{
			len = fileBuffer.GetUnsignedShort();
			if ( !len || len > sizeof(placeName) )
			{
				Warning("Invalid NAV fog directory name length %u\n", unsigned(len));
				fileBuffer.SeekGet( CUtlBuffer::SEEK_HEAD, fileBuffer.TellMaxPut() + 1 );
				return;
			}
			fileBuffer.Get( placeName, len );
			if ( !fileBuffer.IsValid() || placeName[len-1] != '\0' )
			{
				fileBuffer.SeekGet( CUtlBuffer::SEEK_HEAD, fileBuffer.TellMaxPut() + 1 );
				return;
			}

			// Preserve disk index even when an imported fog name is absent.
			m_directory.AddToTail( TheTerrorNavMesh()->NameToFogPlace( placeName ) );
		}
	}

private:
	CUtlVector< Place > m_directory;
};

static TerrorPlaceDirectory fogPlaceDirectory;



//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::Save( CUtlBuffer &fileBuffer, unsigned int version ) const
{
	CNavArea::Save( fileBuffer, version );

	// save attribute flags
	unsigned int attributes = m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES;
	fileBuffer.PutUnsignedInt( attributes );
	
	// store fog place dictionary entry
	TerrorPlaceDirectory::IndexType entry = fogPlaceDirectory.GetIndex( GetFogPlace() );
	fileBuffer.PutUnsignedShort( entry );

	// save visible area set
	unsigned int visibleAreaCount = m_potentiallyVisibleAreas.Count();
	fileBuffer.PutUnsignedInt( visibleAreaCount );

	for ( int vit=0; vit<m_potentiallyVisibleAreas.Count(); ++vit )
	{
		TerrorNavArea *area = m_potentiallyVisibleAreas[ vit ].GetArea();
		
		unsigned int id = (area) ? area->GetIndex() : TheNavAreas.InvalidIndex();
		
		fileBuffer.PutUnsignedInt( id );
		fileBuffer.PutUnsignedChar( m_potentiallyVisibleAreas[ vit ].GetVisibilityType() );
	}

	// store area we inherit visibility from
	unsigned int id = ( m_pInheritVisibilityFrom ) ? m_pInheritVisibilityFrom->GetID() : 0;
	fileBuffer.PutUnsignedInt( id );
}


//--------------------------------------------------------------------------------------------------------
#include "memdbgoff.h" // for placement new to work
NavErrorType TerrorNavArea::Load( CUtlBuffer &fileBuffer, unsigned int version, unsigned int subVersion )
{
	if ( IsExternalArtBuild() )
	{
		return NAV_OK;
	}

	m_potentiallyVisibleAreas.RemoveAll();

	// load base class data
	const NavErrorType baseResult = CNavArea::Load( fileBuffer, version, subVersion );
	if ( baseResult != NAV_OK )
		return baseResult;

	if ( subVersion > TheNavMesh->GetSubVersionNumber() )
	{
		Warning( "Unknown NavArea sub-version number\n" );
		return NAV_INVALID_FILE;
	}
	else if ( subVersion == 0 )
	{
		// no data
		return NAV_OK;
	}

	m_spawnAttributes = fileBuffer.GetUnsignedInt();
	if ( !fileBuffer.IsValid() )
	{
		Warning( "Can't read spawn attributes\n" );
		return NAV_INVALID_FILE;
	}

	if ( subVersion >= 2 )
	{
		if ( subVersion <= 9 )
		{
			// skip past group mutex ID
			fileBuffer.GetUnsignedInt();
		}

		if ( subVersion >= 4 )
		{
			if ( subVersion <= 9 )
			{
				// skip past shuffle ID
				fileBuffer.GetUnsignedInt();
			}

			if ( subVersion >= 5 && subVersion < 13 )
			{
				// skip past older format TerrorNavArea-specific attributes
				fileBuffer.GetUnsignedInt();
			}
		}
	}

	// Remove NAV_TANK_ONLY and NAV_MOB_ONLY from the loaded data.  Entities are created prior
	// to loading the map, and we'll scan for them in PostLoadEntityScan.
	unsigned int maskToRemove = NAV_MOB_ONLY|NAV_TANK_ONLY;
	SetAttributes( GetAttributes() & (~(maskToRemove)) );

	// load fog data
	if ( subVersion >= 8 )
	{
		TerrorPlaceDirectory::IndexType entry = fileBuffer.GetUnsignedShort();

		// convert entry to actual Place
		SetFogPlace( fogPlaceDirectory.IndexToPlace( entry ) );
	}

	// Skip past obsolete generator data
	if ( HasSpawnAttributes( SPAWN_GENERATOR ) && subVersion <= 9 )
	{
		fileBuffer.GetInt();
		fileBuffer.GetInt();
		fileBuffer.GetFloat();
		fileBuffer.GetFloat();
		fileBuffer.GetInt();

		RemoveSpawnAttributes( SPAWN_GENERATOR );
	}
	
	// skip past trigger target IDs
	if ( subVersion >= 3 && subVersion <= 9 )
	{
		unsigned char count = fileBuffer.GetUnsignedChar();	
		
		int i;
		for( i=0; i<count; ++i )
		{
			fileBuffer.GetUnsignedInt();
		}
	}

	// load visibility information
	if ( subVersion >= 6 )
	{
		// read visible area set
		unsigned int visibleAreaCount = fileBuffer.GetUnsignedInt();
		const unsigned int recordBytes = subVersion >= 9 ? 5 : 4;
		if ( !fileBuffer.IsValid() || fileBuffer.GetBytesRemaining() < 0 ||
			visibleAreaCount > 250000U || visibleAreaCount > unsigned(fileBuffer.GetBytesRemaining()) / recordBytes )
			return NAV_INVALID_FILE;
		if ( !IsX360() )
		{
			m_potentiallyVisibleAreas.EnsureCapacity( visibleAreaCount );
		}
		else
		{
			size_t nBytes = visibleAreaCount * sizeof(AreaBindInfo); 
			m_potentiallyVisibleAreas.~CAreaBindInfoArray();
			new ( &m_potentiallyVisibleAreas ) CAreaBindInfoArray( (AreaBindInfo *)engine->AllocLevelStaticData( nBytes ), visibleAreaCount );
		}
		
		for( unsigned int j=0; j<visibleAreaCount; ++j )
		{
			AreaBindInfo info;
			int id;
			unsigned char attributes;
			id = fileBuffer.GetUnsignedInt();

			if ( subVersion >= 9 )
			{
				attributes = fileBuffer.GetUnsignedChar();
			}
			else
			{
				attributes = POTENTIALLY_VISIBLE;
			}
			
			if ( subVersion >= 14 )
			{
				if ( attributes > (POTENTIALLY_VISIBLE | COMPLETELY_VISIBLE) || id < -1 )
					return NAV_INVALID_FILE;
				m_potentiallyVisibleAreas.AddToTail( AreaBindInfo( id, (TerrorNavArea::VisibilityType)attributes ) );
			}
			else
			{
				TheTerrorNavMesh()->SetRequiresReanalyze();
			}
		}
	}

	if ( subVersion >= 11 )
	{
		// read area from which we inherit visibility
		m_idInheritVisibilityFrom = fileBuffer.GetUnsignedInt();
	}
	else
	{
		// no inheritance
		m_idInheritVisibilityFrom = 0;
	}

	return fileBuffer.IsValid() ? NAV_OK : NAV_INVALID_FILE;
}
#include "memdbgon.h"


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked after all areas have been loaded - for pointer binding, etc
 */
NavErrorType TerrorNavArea::PostLoad( void )
{
	const NavErrorType baseResult = CNavArea::PostLoad();
	if ( baseResult != NAV_OK )
		return baseResult;
	
	// convert visible ID's to pointers to actual areas
	for ( int it=0; it<m_potentiallyVisibleAreas.Count(); ++it )
	{
		AreaBindInfo &info = m_potentiallyVisibleAreas[ it ];
		info.PostLoad();		
	}

	m_pInheritVisibilityFrom = (TerrorNavArea *)TheNavMesh->GetNavAreaByID( m_idInheritVisibilityFrom );
	if ( m_pInheritVisibilityFrom == this )
	{
		m_pInheritVisibilityFrom = NULL;
		TheTerrorNavMesh()->SetRequiresReanalyze();
	}

	// remove any invalid areas from the list
	for ( int i = m_potentiallyVisibleAreas.Count() - 1; i >= 0; --i )
	{
		if ( !m_potentiallyVisibleAreas[i].GetArea() )
			m_potentiallyVisibleAreas.FastRemove( i );
	}

	if ( !TheDirector->AllowSurvivorRescue() )
	{
		RemoveSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
	}

	if ( m_potentiallyVisibleAreas.Count() )
	{
		m_potentiallyVisibleAreas.Sort( &AreaSortFunc );
	}

	return NAV_OK;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load navigation data from a file
 */
NavErrorType TerrorNavMesh::Load( void )
{
	if ( IsExternalArtBuild() )
	{
		return NAV_OK;
	}

	TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();

	// revert maximum visibility range - the mesh load will override if one is stored
	NavMaxViewDistance.SetValue( 0.0f );	

	LoadFogPlaceDatabase();
	fogPlaceDirectory.Reset();

	return CNavMesh::Load();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked after all areas have been loaded - for pointer binding, etc
 */
#ifdef TERROR
namespace
{
	// Sidecar is optional and generated from the same merged NAV. Ordinary
	// campaigns have no sidecar and keep the original loading behavior.
	bool ReadSeamCenter( KeyValues *kv, const char *key, Vector &center )
	{
		return sscanf( kv->GetString( key, "" ), "%f %f %f", &center.x, &center.y, &center.z ) == 3 && center.IsValid();
	}

	bool CheckSeamPortal( CNavArea *a, CNavArea *b, NavDirType dir )
	{
		if ( a == b || a->IsDegenerate() || b->IsDegenerate() )
			return false;
		Vector from, to;
		float w1, w2;
		a->ComputePortal( b, dir, &from, &w1 );
		b->ComputePortal( a, OppositeDirection( dir ), &to, &w2 );
		if ( w1 < 6.0f || w2 < 6.0f || (from-to).Length2D() > 32.1f || fabsf(from.z-to.z) > 18.0f )
			return false;

		// Move slightly inside each area so even coincident edges require a
		// real traversable opening. World and static props are stable during
		// map load; don't let a player or moving physics prop veto the seam.
		Vector inwardA = a->GetCenter() - from;
		Vector inwardB = b->GetCenter() - to;
		inwardA.z = inwardB.z = 0.0f;
		if ( inwardA.Length2D() > 4.0f ) { VectorNormalize(inwardA); inwardA *= 4.0f; }
		if ( inwardB.Length2D() > 4.0f ) { VectorNormalize(inwardB); inwardB *= 4.0f; }
		from += inwardA;
		to += inwardB;
		from.z = a->GetZ( from.x, from.y );
		to.z = b->GetZ( to.x, to.y );

		// Include solid doors and dynamic props, but ignore actors occupying the passage.
		CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT );
		trace_t tr;
		// Sample the floor across the short join; reject voids, steep ground,
		// and surfaces whose height no longer agrees with the imported NAV.
		for ( int sample = 0; sample <= 4; ++sample )
		{
			Vector p = from + (to-from) * ( sample * 0.25f );
			UTIL_TraceLine( p + Vector(0,0,24), p - Vector(0,0,24), MASK_PLAYERSOLID, &filter, &tr );
			if ( tr.startsolid || tr.allsolid || tr.fraction >= 1.0f || tr.plane.normal.z < 0.7f ||
				 fabsf(tr.endpos.z-p.z) > 18.0f )
				return false;
		}
		// Step-height sweep, plus standing clearance at both endpoints.
		const Vector mins(-16,-16,0), maxs(16,16,70);
		for ( int endpoint = 0; endpoint < 2; ++endpoint )
		{
			Vector p = ( endpoint ? to : from ) + Vector(0,0,2);
			UTIL_TraceHull( p, p, mins, maxs, MASK_PLAYERSOLID, &filter, &tr );
			if ( tr.startsolid || tr.allsolid )
				return false;
		}
		UTIL_TraceHull( from + Vector(0,0,18), to + Vector(0,0,18), mins, maxs, MASK_PLAYERSOLID, &filter, &tr );
		return !tr.startsolid && !tr.allsolid && tr.fraction >= 1.0f;
	}

	void ConnectContinuousNavSeams( TerrorNavMesh *mesh )
	{
		char path[MAX_PATH];
		V_snprintf( path, sizeof(path), "maps/%s.seams.txt", STRING(gpGlobals->mapname) );
		if ( !filesystem->FileExists( path, "GAME" ) )
			return;
		KeyValues *root = new KeyValues( "ContinuousNavSeams" );
		if ( !root->LoadFromFile( filesystem, path, "GAME" ) ||
			 root->GetInt("area_count", -1) != TheNavAreas.Count() )
		{
			Warning("[NAV] Ignoring mismatched seam file %s\n", path);
			root->deleteThis();
			return;
		}
		int accepted = 0, added = 0, groups = 0, disconnected = 0, checked = 0;
		for ( KeyValues *group = root->GetFirstTrueSubKey(); group; group = group->GetNextTrueSubKey() )
		{
			int linked = 0;
			++groups;
			for ( KeyValues *entry = group->GetFirstTrueSubKey(); entry; entry = entry->GetNextTrueSubKey() )
			{
				if ( ++checked > 4096 )
					break;
				const int rawDir = entry->GetInt("dir", -1);
				if ( rawDir < 0 || rawDir >= NUM_DIRECTIONS )
					continue;
				CNavArea *a = mesh->GetNavAreaByID( entry->GetInt("a", 0) );
				CNavArea *b = mesh->GetNavAreaByID( entry->GetInt("b", 0) );
				Vector ac, bc;
				if ( !a || !b || !ReadSeamCenter(entry,"a_center",ac) || !ReadSeamCenter(entry,"b_center",bc) ||
					(a->GetCenter()-ac).LengthSqr() > 0.25f || (b->GetCenter()-bc).LengthSqr() > 0.25f )
					continue;
				const NavDirType dir = (NavDirType)rawDir, back = OppositeDirection(dir);
				if ( !CheckSeamPortal(a,b,dir) )
					continue;
				const bool hadForward = a->IsConnected(b,dir);
				const bool hadBack = b->IsConnected(a,back);
				if (!hadForward) a->ConnectTo(b,dir);
				if (!hadBack) b->ConnectTo(a,back);
				if ( a->IsConnected(b,dir) && b->IsConnected(a,back) )
				{
					++linked;
					DevMsg( 2, "[NAV] %s accepted %d -> %d\n", group->GetName(), entry->GetInt("a"), entry->GetInt("b") );
					if (!hadForward || !hadBack) ++added;
				}
				else
				{
					// Do not leave a newly created one-way join behind.
					if (!hadForward && a->IsConnected(b,dir)) a->Disconnect(b);
					if (!hadBack && b->IsConnected(a,back)) b->Disconnect(a);
				}
			}
			accepted += linked;
			if (!linked) ++disconnected;
			Msg("[NAV] %s: %d collision-checked seam links\n", group->GetName(), linked);
		}
		root->deleteThis();
		if (added)
			mesh->SetRequiresReanalyze();
		if ( disconnected || !groups )
			Warning("[NAV] Continuous mesh: %d/%d seam groups disconnected; do not trust campaign flow\n", disconnected, groups);
		else
			Msg("[NAV] Continuous mesh: %d links across %d seams; run nav_analyze before final gameplay validation\n", accepted, groups);
	}
}
#endif

NavErrorType TerrorNavMesh::PostLoad( unsigned int version )
{
	// extend
	NavErrorType result = CNavMesh::PostLoad( version );
	if ( result != NAV_OK )
		return result;

	// Nav mesh gets loaded after entities are created - look up entities we care about
	PostLoadEntityScan();

	// Paint spawn attributes from any func_nav_attribute_region entities in the map
	CBaseEntity *attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "func_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}
	attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "point_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}
	attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "script_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}
#ifdef TERROR
	ConnectContinuousNavSeams( this );
#endif

	return result;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns sub-version number of data format used by derived classes
 */
unsigned int TerrorNavMesh::GetSubVersionNumber( void ) const
{
	// 1: Initial version
	// 2: Added mutex group IDs
	// 3: Added target area IDs
	// 4: Added shuffle group IDs
	// 5: Added navigation attributes
	// 6: Added visible area sets
	// 7: Added maximum range for visible area sets
	// 8: Added fog Place names
	// 9: Added attribute bits to intra-area visibility data
	// 10: Removed shuffle groups, generators, mutex groups, triggers
	// 11: Added visibility inheritance to decrease visibility memory usage
	// 12: Added a default population
	// 13: Removed attributes from TerrorNavArea, made them extra attributes bits on NavArea instead, widened NavArea attribute bits from unsigned short to int
	// 14: changed visibility to encode as offset into nav areas rather than by area ID

	// IMPORTANT: If this sub-version changes, the swap function in makegamedata 
	// must be updated to match. If not, this will break the Xbox 360.
	return 14;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Store custom mesh data for derived classes
 */
void TerrorNavMesh::SaveCustomData( CUtlBuffer &fileBuffer ) const
{
	// store current max visibility range
	float range = NavMaxViewDistance.GetFloat();
	fileBuffer.PutFloat( range );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load custom mesh data for derived classes
 */
void TerrorNavMesh::LoadCustomData( CUtlBuffer &fileBuffer, unsigned int subVersion )
{
	if ( subVersion < 7 )
		return;

	float range = fileBuffer.GetFloat();

	NavMaxViewDistance.SetValue( range );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Store custom mesh data for derived classes
 */
void TerrorNavMesh::SaveCustomDataPreArea( CUtlBuffer &fileBuffer ) const
{
	// Store the default population
	fileBuffer.PutString( ZombiePopulation.GetString() );

	//
	// Build a directory of the Fog Places in this map
	//
	fogPlaceDirectory.Reset();

	FOR_EACH_VEC( TheNavAreas, nit )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

		Place place = area->GetFogPlace();

		if (place)
		{
			fogPlaceDirectory.AddPlace( place );
		}
	}

	fogPlaceDirectory.Save( fileBuffer );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load custom mesh data for derived classes
 */
void TerrorNavMesh::LoadCustomDataPreArea( CUtlBuffer &fileBuffer, unsigned int subVersion )
{
	if ( subVersion < 8 )
		return;

	if ( subVersion >= 12 )
	{
		char buffer[64];
		fileBuffer.GetString( buffer, sizeof( buffer ) );
		ZombiePopulation.SetValue( buffer );
	}
	else
	{
		ZombiePopulation.Revert();
	}


	fogPlaceDirectory.Load( fileBuffer );
}



//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::Dump( CUtlBuffer &fileBuffer ) const
{
	CNavArea::Dump( fileBuffer );

	fileBuffer.Printf( "Terror Spawn Attribute Flags: 0x%08x\n", m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES );
}


//--------------------------------------------------------------------------------------------------------

