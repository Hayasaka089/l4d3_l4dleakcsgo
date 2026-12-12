#ifndef TERROR_DESTRUCTION_COLLISION_H
#define TERROR_DESTRUCTION_COLLISION_H
#include "DestructionGeometry.h"
#include "gametrace.h"
#include "vphysics_interface.h"
#include "vphysics/friction.h"

namespace DestructionCollision
{
inline bool OverlapsPlayerHull( IPhysicsCollision *physics, const CPhysCollide *shape,
	const Vector &shapeOrigin, const QAngle &shapeAngles, const Ray_t &playerHull )
{
	trace_t overlap;
	physics->TraceBox( playerHull, shape, shapeOrigin, shapeAngles, &overlap );
	return overlap.startsolid || overlap.allsolid;
}

inline bool HasDebrisSupport( IPhysicsObject *body )
{
	IPhysicsFrictionSnapshot *contacts = body->CreateFrictionSnapshot();
	if ( !contacts ) return false;
	bool supported = false;
	while ( contacts->IsValid() )
	{
		Vector normal;
		contacts->GetSurfaceNormal( normal );
		if ( normal.z < -.25f )
		{
			supported = true;
			break;
		}
		contacts->NextFrictionData();
	}
	body->DestroyFrictionSnapshot( contacts );
	return supported;
}

// Shared by the game and the standalone native physics regression test.
inline CPhysCollide *Build( IPhysicsCollision *physics, const std::vector<DestructionGeometry::Solid> &solids )
{
	std::vector<CPhysConvex *> convexes;
	for ( const auto &solid : solids )
	{
		if ( !DestructionGeometry::Valid( solid ) )
		{
			for ( auto *convex : convexes ) physics->ConvexFree( convex );
			return NULL;
		}
		std::vector<float> planes;
		for ( const auto &face : solid.faces )
		{
			auto n = DestructionGeometry::Normal( face );
			float distance = float( n.dot( face.vertices[0] ) );
			bool duplicate = false;
			for ( size_t i = 0; i < planes.size(); i += 4 )
				if ( std::fabs( planes[i] - n.x ) < 1e-5 && std::fabs( planes[i+1] - n.y ) < 1e-5 &&
				     std::fabs( planes[i+2] - n.z ) < 1e-5 && std::fabs( planes[i+3] - distance ) < 1e-4 )
					duplicate = true;
			if ( !duplicate )
				planes.insert( planes.end(), { float( n.x ), float( n.y ), float( n.z ), distance } );
		}
		CPhysConvex *convex = physics->ConvexFromPlanes( planes.data(), int( planes.size() / 4 ), .0001f );
		if ( !convex )
		{
			std::vector<Vector> points;
			for ( const auto &p : DestructionGeometry::Vertices( solid ) )
				points.push_back( Vector( float( p.x ), float( p.y ), float( p.z ) ) );
			std::vector<Vector *> pointers;
			for ( auto &point : points ) pointers.push_back( &point );
			convex = physics->ConvexFromVerts( pointers.data(), int( pointers.size() ) );
		}
		if ( !convex )
		{
			for ( auto *old : convexes ) physics->ConvexFree( old );
			return NULL;
		}
		convexes.push_back( convex );
	}
	return convexes.empty() ? NULL : physics->ConvertConvexToCollide( convexes.data(), int( convexes.size() ) );
}
}
#endif
