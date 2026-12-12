#ifndef DESTRUCTION_ENGINE_GEOMETRY_H
#define DESTRUCTION_ENGINE_GEOMETRY_H
#include "DestructionGeometry.h"
#include "DestructionCollision.h"
#include "physics_shared.h"
#include "engine/ivmodelinfo.h"
namespace DestructionEngineGeometry
{
using namespace DestructionGeometry;
inline Point Convert( const Vector &v )
{
	return Point( v.x, v.y, v.z );
}

inline Vector Convert( const Point &p )
{
	return Vector( float( p.x ), float( p.y ), float( p.z ) );
}

inline std::vector<Solid> Read( int modelIndex )
{
	std::vector<Solid> result;
	vcollide_t *vc = modelinfo->GetVCollide( modelIndex );
	if ( !vc )
		return result;
	for ( int k = 0; k < vc->solidCount; ++k )
	{
		ICollisionQuery *q = physcollision->CreateQueryModel( vc->solids[k] );
		if ( !q )
			continue;
		for ( int c = 0; c < q->ConvexCount(); ++c )
		{
			Solid s;
			for ( int t = 0; t < q->TriangleCount( c ); ++t )
			{
				Vector v[3];
				q->GetTriangleVerts( c, t, v );
				Face f;
				for ( int i = 0; i < 3; ++i )
					f.vertices.push_back( Convert( v[i] ) );
				s.faces.push_back( f );
			}
			Point center = Center( s );
			for ( auto &f : s.faces )
			{
				Point n = ( f.vertices[1] - f.vertices[0] ).cross( f.vertices[2] - f.vertices[0] );
				if ( n.dot( f.vertices[0] - center ) < 0 )
					std::reverse( f.vertices.begin(), f.vertices.end() );
			}
			if ( Valid( s ) )
				result.push_back( s );
		}
		physcollision->DestroyQueryModel( q );
	}
	return result;
}
// Tiny birth clearance is applied identically to fragment rendering and collision.
inline std::vector<Solid> DebrisSlice( const std::vector<Solid> &source, int ordinal, int span )
{
	if ( ordinal < 0 || ordinal >= int( source.size() ) )
		return {};
	std::vector<Solid> result( source.begin() + ordinal,
	                           source.begin() + MIN( int( source.size() ), ordinal + MAX( 1, span ) ) );
	for ( auto &solid : result )
	{
		Point center = Center( solid );
		double radius = 0;
		for ( const auto &p : Vertices( solid ) )
			radius = ( std::max )( radius, std::sqrt( ( p - center ).length2() ) );
		// Leave enough clearance for the solver to start cleanly when several
		// neighboring convexes are released on the same tick.
		double scale = radius > 0 ? ( std::max )( .96, 1 - .55 / radius ) : 1;
		for ( auto &face : solid.faces )
			for ( auto &p : face.vertices )
				p = center + ( p - center ) * scale;
	}
	return result;
}

inline CPhysCollide *Collision( const std::vector<Solid> &solids )
{
	return DestructionCollision::Build( physcollision, solids );
}

inline std::vector<Solid> Operation( const std::vector<Solid> &source, Vector position, float radius,
                                     int seed, std::vector<Solid> *removed = NULL, int material = 0,
                                     float fragmentSize = 1, int woodGrain = -1, int fragmentCount = 0 )
{
	return DestructionGeometry::ReplayOperation( source, Convert( position ), radius, uint32_t( seed ),
	                                            removed, material, fragmentSize, woodGrain, fragmentCount );
}
}
#endif
