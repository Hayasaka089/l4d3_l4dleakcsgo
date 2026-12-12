#ifndef DESTRUCTION_GEOMETRY_H
#define DESTRUCTION_GEOMETRY_H
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include "DestructionMaterials.h"
namespace DestructionGeometry
{
struct Point
{
	double x, y, z;
	Point( double X = 0, double Y = 0, double Z = 0 ) : x( X ), y( Y ), z( Z ) {}
	Point operator+( const Point &b ) const
	{
		return Point( x + b.x, y + b.y, z + b.z );
	}
	Point operator-( const Point &b ) const
	{
		return Point( x - b.x, y - b.y, z - b.z );
	}
	Point operator*( double s ) const
	{
		return Point( x * s, y * s, z * s );
	}

	double dot( const Point &b ) const
	{
		return x * b.x + y * b.y + z * b.z;
	}

	Point cross( const Point &b ) const
	{
		return Point( y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x );
	}

	double length2() const
	{
		return dot( *this );
	}

	Point normalized() const
	{
		double l = std::sqrt( length2() );
		return l > 1e-12 ? ( *this ) * ( 1 / l ) : Point();
	}
};
struct Face
{
	std::vector<Point> vertices;
	bool interior;
	Face() : interior( false ) {}
};
struct Solid
{
	std::vector<Face> faces;
};
class RemovalHistory
{
	struct Entry { int cut; std::vector<Solid> solids; };
	std::vector<Entry> entries;
  public:
	void Clear() { entries.clear(); }
	bool Find( int cut, std::vector<Solid> &out ) const
	{
		for ( const auto &entry : entries )
			if ( entry.cut == cut ) { out = entry.solids; return true; }
		return false;
	}
	void Store( int cut, const std::vector<Solid> &solids )
	{
		for ( auto &entry : entries )
			if ( entry.cut == cut ) { entry.solids = solids; return; }
		if ( entries.size() == 4 ) entries.erase( entries.begin() );
		entries.push_back( { cut, solids } );
	}
};
struct Plane
{
	Point normal;
	double distance;
};
inline Point Normal( const Face &face )
{
	for ( size_t i = 1; i + 1 < face.vertices.size(); ++i )
	{
		Point n = ( face.vertices[i] - face.vertices[0] ).cross( face.vertices[i + 1] - face.vertices[0] );
		if ( n.length2() > 1e-14 )
			return n.normalized();
	}

	return Point();
}

inline void Unique( std::vector<Point> &points, const Point &p )
{
	for ( const auto &q : points )
		if ( ( q - p ).length2() < 1e-10 )
			return;
	points.push_back( p );
}

inline double Volume( const Solid &s )
{
	if ( s.faces.empty() || s.faces[0].vertices.empty() ) return 0;
	const Point origin = s.faces[0].vertices[0];
	double v = 0;
	for ( const auto &f : s.faces )
		for ( size_t i = 1; i + 1 < f.vertices.size(); ++i )
			v += ( f.vertices[0] - origin ).dot(
			    ( f.vertices[i] - origin ).cross( f.vertices[i + 1] - origin ) ) / 6;
	return std::fabs( v );
}

inline std::vector<Point> Vertices( const Solid &s )
{
	std::vector<Point> p;
	for ( const auto &f : s.faces )
		for ( const auto &v : f.vertices )
			Unique( p, v );
	return p;
}

inline Point Center( const Solid &s )
{
	auto p = Vertices( s );
	Point c;
	for ( const auto &v : p )
		c = c + v;
	return p.empty() ? c : c * ( 1.0 / p.size() );
}

inline Point Centroid( const Solid &s )
{
	Point origin = Center( s ), sum;
	double volume = 0;
	for ( const auto &face : s.faces )
		for ( size_t i = 1; i + 1 < face.vertices.size(); ++i )
		{
			Point a = face.vertices[0] - origin, b = face.vertices[i] - origin,
			      c = face.vertices[i + 1] - origin;
			double v = a.dot( b.cross( c ) ) / 6;
			volume += v;
			sum = sum + ( a + b + c ) * ( v * .25 );
		}
	return std::fabs( volume ) > 1e-12 ? origin + sum * ( 1 / volume ) : origin;
}

inline Point ClosestSegment( const Point &p, const Point &a, const Point &b )
{
	Point edge = b - a;
	double t = edge.length2() > 1e-16 ? edge.dot( p - a ) / edge.length2() : 0;
	return a + edge * ( std::max )( 0.0, ( std::min )( 1.0, t ) );
}

inline Point ClosestTriangle( const Point &p, const Point &a, const Point &b, const Point &c )
{
	Point ab = b - a, ac = c - a, ap = p - a;
	if ( ab.cross( ac ).length2() < 1e-16 )
	{
		Point best = ClosestSegment( p, a, b ), next = ClosestSegment( p, b, c );
		if ( ( next - p ).length2() < ( best - p ).length2() ) best = next;
		next = ClosestSegment( p, c, a );
		return ( next - p ).length2() < ( best - p ).length2() ? next : best;
	}
	double d1 = ab.dot( ap ), d2 = ac.dot( ap );
	if ( d1 <= 0 && d2 <= 0 ) return a;
	Point bp = p - b;
	double d3 = ab.dot( bp ), d4 = ac.dot( bp );
	if ( d3 >= 0 && d4 <= d3 ) return b;
	double vc = d1 * d4 - d3 * d2;
	if ( vc <= 0 && d1 >= 0 && d3 <= 0 ) return a + ab * ( d1 / ( d1 - d3 ) );
	Point cp = p - c;
	double d5 = ab.dot( cp ), d6 = ac.dot( cp );
	if ( d6 >= 0 && d5 <= d6 ) return c;
	double vb = d5 * d2 - d1 * d6;
	if ( vb <= 0 && d2 >= 0 && d6 <= 0 ) return a + ac * ( d2 / ( d2 - d6 ) );
	double va = d3 * d6 - d5 * d4;
	if ( va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0 )
		return b + ( c - b ) * ( ( d4 - d3 ) / ( d4 - d3 + d5 - d6 ) );
	double inverse = 1 / ( va + vb + vc );
	return a + ab * ( vb * inverse ) + ac * ( vc * inverse );
}

inline double DistanceSquared( const Solid &solid, const Point &point )
{
	bool inside = !solid.faces.empty();
	double best = 1e60;
	for ( const auto &face : solid.faces )
	{
		if ( face.vertices.size() < 3 ) continue;
		if ( Normal( face ).dot( point - face.vertices[0] ) > 1e-7 ) inside = false;
		for ( size_t i = 1; i + 1 < face.vertices.size(); ++i )
		{
			Point closest = ClosestTriangle( point, face.vertices[0], face.vertices[i], face.vertices[i + 1] );
			best = ( std::min )( best, ( closest - point ).length2() );
		}
	}
	return inside ? 0 : best;
}

// Remove duplicate/collinear boundary vertices before they multiply in CSG.
inline void CleanFace( Face &face )
{
	std::vector<Point> points;
	for ( const auto &p : face.vertices )
		if ( points.empty() || ( p - points.back() ).length2() > 1e-12 ) points.push_back( p );
	if ( points.size() > 1 && ( points.front() - points.back() ).length2() < 1e-12 ) points.pop_back();
	bool changed = true;
	while ( changed && points.size() > 3 )
	{
		changed = false;
		for ( size_t i = 0; i < points.size(); ++i )
		{
			Point a = points[i] - points[( i + points.size() - 1 ) % points.size()],
			      b = points[( i + 1 ) % points.size()] - points[i];
			if ( a.dot( b ) >= 0 && a.cross( b ).length2() <= 1e-12 * a.length2() * b.length2() )
			{
				points.erase( points.begin() + i ); changed = true; break;
			}
		}
	}
	face.vertices = std::move( points );
}

inline bool Valid( const Solid &s )
{
	// VPhysics cannot reliably represent sub-cubic-inch splinters generated by
	// repeated CSG. Exclude this numerical dust from BOTH drawing and collision.
	if ( s.faces.size() < 4 || Volume( s ) < 1.0 )
		return false;
	for ( const auto &f : s.faces )
	{
		if ( f.vertices.size() < 3 )
			return false;
		for ( const auto &p : f.vertices )
			if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) )
				return false;
	}
	return true;
}
// Clip a convex closed polyhedron. Caps use the SAME intersections as its faces.
inline Solid Clip( const Solid &s, const Plane &plane )
{
	Solid result;
	std::vector<Point> cap;
	bool hasInside = false, hasOutside = false;
	for ( const auto &f : s.faces )
		for ( const auto &p : f.vertices )
		{
			double d = plane.normal.dot( p ) - plane.distance;
			hasInside |= d <= 1e-7;
			hasOutside |= d > 1e-7;
		}
	if ( !hasOutside )
		return s;
	if ( !hasInside )
		return result;
	for ( const auto &f : s.faces )
	{
		Face out;
		out.interior = f.interior;
		for ( size_t i = 0; i < f.vertices.size(); ++i )
		{
			Point a = f.vertices[i], b = f.vertices[( i + 1 ) % f.vertices.size()];
			double da = plane.normal.dot( a ) - plane.distance, db = plane.normal.dot( b ) - plane.distance;
			if ( da <= 1e-7 )
				Unique( out.vertices, a );
			if ( ( da > 1e-7 && db < -1e-7 ) || ( da < -1e-7 && db > 1e-7 ) )
			{
				Point p = a + ( b - a ) * ( da / ( da - db ) );
				Unique( out.vertices, p );
				Unique( cap, p );
			}
			if ( std::fabs( da ) <= 1e-7 )
				Unique( cap, a );
		}
		CleanFace( out );
		if ( out.vertices.size() >= 3 && Normal( out ).length2() > .5 )
			result.faces.push_back( out );
	}
	if ( cap.size() >= 3 )
	{
		Point c;
		for ( const auto &p : cap )
			c = c + p;
		c = c * ( 1.0 / cap.size() );
		Point n = plane.normal.normalized(),
		      u = n.cross( std::fabs( n.z ) < .9 ? Point( 0, 0, 1 ) : Point( 0, 1, 0 ) ).normalized(),
		      v = n.cross( u );
		std::sort( cap.begin(), cap.end(), [&]( const Point &a, const Point &b ) {
			Point x = a - c, y = b - c;
			return std::atan2( x.dot( v ), x.dot( u ) ) < std::atan2( y.dot( v ), y.dot( u ) );
		} );
		// Add only when a real cut occurred; otherwise an original coplanar face
		// would be duplicated and would shimmer.
		bool outside = false, inside = false;
		for ( const auto &p : Vertices( s ) )
		{
			double d = plane.normal.dot( p ) - plane.distance;
			outside |= d > 1e-7;
			inside |= d < -1e-7;
		}
		if ( outside && inside )
		{
			Face f;
			f.vertices = cap;
			f.interior = true;
			CleanFace( f );
			result.faces.push_back( f );
		}
	}
	return result;
}

inline std::vector<Plane> Cutter( Point center, double radius, uint32_t seed )
{
	std::vector<Plane> planes;
	// Distributed normals, rather than six box faces. Small seeded variation
	// gives a rough convex impact volume without a grid-shaped silhouette.
	for ( int i = 0; i < 20; ++i )
	{
		double z = 1 - 2 * ( i + .5 ) / 20, angle = i * 2.399963229728653;
		Point n( std::sqrt( 1 - z * z ) * std::cos( angle ), std::sqrt( 1 - z * z ) * std::sin( angle ), z );
		seed = 1664525u * seed + 1013904223u;
		double r = radius * ( .90 + .10 * ( ( seed >> 8 ) & 65535 ) / 65535.0 );
		planes.push_back( { n, n.dot( center ) + r } );
	}
	return planes;
}
struct CutResult
{
	std::vector<Solid> remaining, removed;
	double dustVolume;
	bool accepted, budgetExceeded;
	CutResult() : dustVolume( 0 ), accepted( false ), budgetExceeded( false ) {}
};
inline CutResult Subtract( const std::vector<Solid> &source, Point position, double radius, uint32_t seed,
                           size_t maxSolids = 96 )
{
	CutResult result;
	if ( !std::isfinite( radius ) || radius <= 0 )
		return result;
	auto planes = Cutter( position, radius, seed );
	for ( const auto &s : source )
	{
		// Cheap separating-plane rejection avoids clipping untouched convexes.
		bool separated = false;
		for ( const auto &plane : planes )
		{
			bool allOutside = true;
			for ( const auto &f : s.faces )
			{
				for ( const auto &p : f.vertices )
					if ( plane.normal.dot( p ) - plane.distance <= 1e-7 )
					{
						allOutside = false;
						break;
					}
				if ( !allOutside )
					break;
			}
			if ( allOutside )
			{
				separated = true;
				break;
			}
		}
		if ( separated )
		{
			result.remaining.push_back( s );
			continue;
		}
		Solid inside = s;
		std::vector<Solid> outside;
		double dust = 0;
		for ( const auto &p : planes )
		{
			Solid piece = Clip( inside, { p.normal * ( -1 ), -p.distance } );
			if ( Valid( piece ) )
				outside.push_back( piece );
			else
				dust += Volume( piece );
			inside = Clip( inside, p );
			if ( !Valid( inside ) )
				break;
		}
		// A nonintersecting cutter must NOT tessellate unaffected material.
		if ( !Valid( inside ) )
		{
			result.remaining.push_back( s );
			continue;
		}
		result.dustVolume += dust;
		result.removed.push_back( inside );
		result.remaining.insert( result.remaining.end(), outside.begin(), outside.end() );
		if ( result.remaining.size() > maxSolids || result.removed.size() > 64 )
		{
			CutResult rejected;
			rejected.budgetExceeded = true;
			return rejected;
		}
	}
	result.accepted = !result.removed.empty();
	return result;
}

inline Solid Box( Point lo, Point hi )
{
	Solid s;
	Point p[8] = { { lo.x, lo.y, lo.z }, { hi.x, lo.y, lo.z }, { hi.x, hi.y, lo.z }, { lo.x, hi.y, lo.z },
	               { lo.x, lo.y, hi.z }, { hi.x, lo.y, hi.z }, { hi.x, hi.y, hi.z }, { lo.x, hi.y, hi.z } };
	const int indices[6][4] = { { 3, 2, 1, 0 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 },
	                            { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 } };
	for ( int i = 0; i < 6; ++i )
	{
		Face f;
		for ( int j = 0; j < 4; ++j )
			f.vertices.push_back( p[indices[i][j]] );
		s.faces.push_back( f );
	}
	return s;
}

inline std::vector<Solid> Fragments( std::vector<Solid> pieces, uint32_t seed, size_t maximum = 16,
                                    double targetVolume = 16384, double maximumLength = 96,
                                    int grainAxis = -1, double grainWidth = 14, bool fillBudget = false )
{
	targetVolume = ( std::max )( targetVolume, 8.0 );
	maximumLength = ( std::max )( maximumLength, 4.0 );
	// Split the worst piece first; a volume-only threshold leaves long, thin
	// cornices and floor panels intact even when their volume is quite small.
	while ( pieces.size() < maximum )
	{
		size_t i = pieces.size();
		double worst = fillBudget ? 0 : 1;
		Point splitNormal;
		for ( size_t j = 0; j < pieces.size(); ++j )
		{
			auto vertices = Vertices( pieces[j] );
			Point lo = vertices[0], hi = lo;
			for ( const auto &p : vertices )
			{
				lo.x = ( std::min )( lo.x, p.x ); lo.y = ( std::min )( lo.y, p.y ); lo.z = ( std::min )( lo.z, p.z );
				hi.x = ( std::max )( hi.x, p.x ); hi.y = ( std::max )( hi.y, p.y ); hi.z = ( std::max )( hi.z, p.z );
			}
			Point extent = hi - lo;
			double longest = ( std::max )( extent.x, ( std::max )( extent.y, extent.z ) );
			double score = ( std::max )( longest / maximumLength, Volume( pieces[j] ) / targetVolume );
			double dimensions[3] = { extent.x, extent.y, extent.z };
			int across = grainAxis == 0 ? ( extent.y >= extent.z ? 1 : 2 ) :
			             grainAxis == 1 ? ( extent.x >= extent.z ? 0 : 2 ) : ( extent.x >= extent.y ? 0 : 1 );
			if ( grainAxis >= 0 ) score = ( std::max )( score, dimensions[across] / grainWidth );
			if ( score > worst )
			{
				worst = score;
				i = j;
				splitNormal = extent.x >= extent.y && extent.x >= extent.z ? Point( 1, 0, 0 ) :
				              extent.y >= extent.z ? Point( 0, 1, 0 ) : Point( 0, 0, 1 );
				if ( grainAxis >= 0 && dimensions[across] > grainWidth )
					splitNormal = across == 0 ? Point(1,0,0) : across == 1 ? Point(0,1,0) : Point(0,0,1);
			}
		}
		if ( i == pieces.size() )
			break;
		seed = 1664525u * seed + 1013904223u;
		double a = ( seed & 65535 ) / 65535.0 - .5;
		seed = 1664525u * seed + 1013904223u;
		double b = ( seed & 65535 ) / 65535.0 - .5;
		Point tangent = splitNormal.cross( std::fabs( splitNormal.z ) < .9 ? Point( 0, 0, 1 ) : Point( 0, 1, 0 ) );
		Point n = ( splitNormal + tangent * ( a * .4 ) + splitNormal.cross( tangent ) * ( b * .4 ) ).normalized();
		double d = n.dot( Centroid( pieces[i] ) );
		Solid first = Clip( pieces[i], { n, d } ), second = Clip( pieces[i], { n * ( -1 ), -d } );
		if ( Valid( first ) && Valid( second ) && Volume( first ) > 8 && Volume( second ) > 8 )
		{
			pieces[i] = first;
			pieces.push_back( second );
		}
		else
			break;
	}
	return pieces;
}

inline std::vector<Solid> MaterialPieces( const std::vector<Solid> &source, uint32_t seed,
                                         int material = 0, double size = 1, bool collapse = false, int woodGrain = -1,
                                         int fragmentCount = 0 )
{
	size = ( std::max )( .25, ( std::min )( 4.0, size ) );
	const auto &profile = DestructionMaterials::Get( material );
	int grain = -1;
	if ( material == DestructionMaterials::WOOD && woodGrain >= 0 && woodGrain <= 2 )
		grain = woodGrain;
	else if ( material == DestructionMaterials::WOOD && !source.empty() )
	{
		Point lo(1e30,1e30,1e30), hi(-1e30,-1e30,-1e30);
		for ( const auto &solid : source ) for ( const auto &p : Vertices(solid) )
		{
			lo.x=(std::min)(lo.x,p.x); lo.y=(std::min)(lo.y,p.y); lo.z=(std::min)(lo.z,p.z);
			hi.x=(std::max)(hi.x,p.x); hi.y=(std::max)(hi.y,p.y); hi.z=(std::max)(hi.z,p.z);
		}
		Point extent=hi-lo;
		grain = extent.x>=extent.y && extent.x>=extent.z ? 0 : extent.y>=extent.z ? 1 : 2;
	}
	const size_t automatic = collapse ? (std::max)(size_t(32),source.size()*2) : size_t(16);
	const size_t target = fragmentCount > 0 ? size_t( (std::min)( fragmentCount, 32 ) ) : automatic;
	auto pieces = Fragments( source, seed, target,
	    profile.fragmentVolume * size*size*size * (collapse ? 4 : 1),
	    profile.fragmentLength * size * (collapse ? 7.0/6 : 1), grain, 14*size, fragmentCount > 0 );
	// Keep the full replay geometry. If a cut already contains more convexes
	// than the requested count, spawn the largest ones first.
	if ( fragmentCount > 0 && pieces.size() > target )
		std::stable_sort( pieces.begin(), pieces.end(), []( const Solid &a, const Solid &b ) {
			return Volume( a ) > Volume( b );
		} );
	return pieces;
}

// Canonical deterministic operation replay shared by server, client and tests.
inline std::vector<Solid> ReplayOperation( const std::vector<Solid> &source, Point position, double radius,
                                          uint32_t seed, std::vector<Solid> *removed = NULL,
                                          int material = 0, double fragmentSize = 1, int woodGrain = -1,
                                          int fragmentCount = 0 )
{
	if ( removed )
		removed->clear();
	if ( !std::isfinite( radius ) ) return source;
	// Radius zero is a deterministic full collapse, not a spherical subtraction.
	if ( radius == 0 )
	{
		if ( removed )
			*removed = seed ? MaterialPieces( source, seed, material, fragmentSize, true, woodGrain, fragmentCount ) : source;
		return {};
	}
	if ( radius < 0 )
	{
		if ( -radius > double( source.size() ) || radius > -1 ) return source;
		int index = int( -radius ) - 1;
		auto result = source;
		if ( index >= 0 && index < int( result.size() ) )
		{
			if ( removed )
				*removed = seed ? MaterialPieces( { result[index] }, seed, material, fragmentSize, true, woodGrain, fragmentCount ) :
				                  std::vector<Solid>{ result[index] };
			result.erase( result.begin() + index );
		}
		return result;
	}
	auto cut = Subtract( source, position, radius, seed );
	if ( !cut.accepted )
		return source;
	if ( removed )
		*removed = MaterialPieces( cut.removed, seed, material, fragmentSize, false, woodGrain, fragmentCount );
	return cut.remaining;
}

inline Face ClipFace( const Face &face, const Plane &plane )
{
	Face out;
	out.interior = face.interior;
	for ( size_t i = 0; i < face.vertices.size(); ++i )
	{
		Point a = face.vertices[i], b = face.vertices[( i + 1 ) % face.vertices.size()];
		double da = plane.normal.dot( a ) - plane.distance, db = plane.normal.dot( b ) - plane.distance;
		if ( da <= 1e-7 )
			Unique( out.vertices, a );
		if ( ( da > 1e-7 && db < -1e-7 ) || ( da < -1e-7 && db > 1e-7 ) )
			Unique( out.vertices, a + ( b - a ) * ( da / ( da - db ) ) );
	}
	CleanFace( out );
	return out;
}

inline double Area( const Face &face )
{
	double area = 0;
	for ( size_t i = 1; i + 1 < face.vertices.size(); ++i )
		area += std::sqrt( ( face.vertices[i] - face.vertices[0] )
		                      .cross( face.vertices[i + 1] - face.vertices[0] ).length2() ) * .5;
	return area;
}

struct ContactFace
{
	Point normal, low, high;
	double distance, area;
	std::vector<Plane> borders;
};
using ContactFaces = std::vector<ContactFace>;

inline ContactFaces PrepareContacts( const Solid &solid )
{
	ContactFaces result;
	for ( const auto &face : solid.faces )
	{
		ContactFace prepared;
		prepared.normal = Normal( face );
		prepared.distance = prepared.normal.dot( face.vertices[0] );
		prepared.area = Area( face );
		prepared.low = prepared.high = face.vertices[0];
		for ( size_t i = 0; i < face.vertices.size(); ++i )
		{
			const Point &point = face.vertices[i];
			prepared.low.x = ( std::min )( prepared.low.x, point.x );
			prepared.low.y = ( std::min )( prepared.low.y, point.y );
			prepared.low.z = ( std::min )( prepared.low.z, point.z );
			prepared.high.x = ( std::max )( prepared.high.x, point.x );
			prepared.high.y = ( std::max )( prepared.high.y, point.y );
			prepared.high.z = ( std::max )( prepared.high.z, point.z );
			Point outward = ( face.vertices[( i + 1 ) % face.vertices.size()] - point ).cross( prepared.normal ).normalized();
			prepared.borders.push_back( { outward, outward.dot( point ) } );
		}
		result.push_back( std::move( prepared ) );
	}
	return result;
}

// Both solids must be in the same coordinate space. Precompute the face data
// once per structural revision, rather than rebuilding it for every node pair.
inline double ContactArea( const Solid &a, const ContactFaces &af, const Solid &b,
                           const ContactFaces &bf, double gap = 1.5 )
{
	double area = 0;
	for ( size_t i = 0; i < a.faces.size(); ++i )
	{
		const auto &fa = a.faces[i];
		const auto &pa = af[i];
		if ( fa.vertices.size() < 3 || pa.normal.length2() < .5 )
			continue;
		for ( size_t j = 0; j < b.faces.size(); ++j )
		{
			const auto &fb = b.faces[j];
			const auto &pb = bf[j];
			if ( fb.vertices.size() < 3 || pa.normal.dot( pb.normal ) > -.9999 )
				continue;
			if ( std::fabs( pa.normal.dot( fb.vertices[0] ) - pa.distance ) > gap ||
			     pa.low.x > pb.high.x + gap || pb.low.x > pa.high.x + gap ||
			     pa.low.y > pb.high.y + gap || pb.low.y > pa.high.y + gap ||
			     pa.low.z > pb.high.z + gap || pb.low.z > pa.high.z + gap )
				continue;
			bool contained = true;
			for ( const auto &border : pb.borders )
				for ( const auto &point : fa.vertices )
					if ( border.normal.dot( point ) - border.distance > 1e-7 ) contained = false;
			if ( contained ) { area += pa.area; continue; }
			Face patch = fa;
			for ( const auto &border : pb.borders )
			{
				if ( patch.vertices.size() < 3 ) break;
				patch = ClipFace( patch, border );
			}
			area += Area( patch );
		}
	}
	return area;
}

inline double ContactArea( const Solid &a, const Solid &b, double gap = 1.5 )
{
	return ContactArea( a, PrepareContacts( a ), b, PrepareContacts( b ), gap );
}

struct SupportEdge
{
	int a, b;
	double area;
};
struct SupportResult
{
	std::vector<int> distance;
	std::vector<double> load;
};

// Tributary loads, not a finite-element stress model. Every path towards an
// anchor participates, so an intact second column can carry a shared floor.
inline SupportResult SolveSupport( const std::vector<double> &mass, const std::vector<bool> &anchors,
                                    const std::vector<SupportEdge> &edges )
{
	SupportResult result;
	result.distance.assign( mass.size(), -1 );
	result.load = mass;
	std::vector<std::vector<std::pair<int, double>>> links( mass.size() );
	for ( const auto &edge : edges )
		if ( edge.a >= 0 && edge.b >= 0 && edge.a < int( mass.size() ) && edge.b < int( mass.size() ) &&
		     edge.a != edge.b && std::isfinite( edge.area ) && edge.area > 0 )
		{
			links[edge.a].push_back( { edge.b, edge.area } );
			links[edge.b].push_back( { edge.a, edge.area } );
		}
	std::vector<int> queue;
	for ( size_t i = 0; i < mass.size() && i < anchors.size(); ++i )
		if ( anchors[i] ) { result.distance[i] = 0; queue.push_back( int( i ) ); }
	for ( size_t head = 0; head < queue.size(); ++head )
	{
		int node = queue[head];
		for ( const auto &link : links[node] )
			if ( result.distance[link.first] < 0 )
			{
				result.distance[link.first] = result.distance[node] + 1;
				queue.push_back( link.first );
			}
	}
	for ( int i = int( queue.size() ) - 1; i >= 0; --i )
	{
		int node = queue[i];
		double area = 0;
		for ( const auto &link : links[node] )
			if ( result.distance[link.first] < result.distance[node] ) area += link.second;
		if ( area <= 0 ) continue;
		for ( const auto &link : links[node] )
			if ( result.distance[link.first] < result.distance[node] )
				result.load[link.first] += result.load[node] * link.second / area;
	}
	return result;
}

inline std::vector<Solid> Boundary( const std::vector<Solid> &solids )
{
	std::vector<Solid> draw( solids.size() );
	std::vector<Point> low( solids.size() ), high( solids.size() );
	std::vector<std::vector<Plane>> planes( solids.size() );
	for ( size_t i = 0; i < solids.size(); ++i )
	{
		low[i] = Point( 1e30, 1e30, 1e30 ); high[i] = Point( -1e30, -1e30, -1e30 );
		for ( const auto &face : solids[i].faces )
		{
			Point normal = Normal( face );
			planes[i].push_back( { normal, normal.dot( face.vertices[0] ) } );
			for ( const auto &p : face.vertices )
			{
				low[i].x = ( std::min )( low[i].x, p.x ); low[i].y = ( std::min )( low[i].y, p.y ); low[i].z = ( std::min )( low[i].z, p.z );
				high[i].x = ( std::max )( high[i].x, p.x ); high[i].y = ( std::max )( high[i].y, p.y ); high[i].z = ( std::max )( high[i].z, p.z );
			}
		}
	}
	for ( size_t i = 0; i < solids.size(); ++i )
		for ( const auto &face : solids[i].faces )
		{
			Point outward = Normal( face ) * .002;
			std::vector<Face> visible{ face };
			for ( size_t j = 0; j < solids.size() && !visible.empty(); ++j )
				if ( j != i )
				{
					if ( low[i].x > high[j].x + .003 || high[i].x < low[j].x - .003 ||
					     low[i].y > high[j].y + .003 || high[i].y < low[j].y - .003 ||
					     low[i].z > high[j].z + .003 || high[i].z < low[j].z - .003 )
						continue;
					std::vector<Face> next;
					for ( const auto &patch : visible )
					{
						Face inside = patch;
						std::vector<Face> outside;
						for ( const auto &other : planes[j] )
						{
							Plane p{ other.normal, other.distance - other.normal.dot( outward ) };
							Face piece = ClipFace( inside, { p.normal * ( -1 ), -p.distance } );
							if ( piece.vertices.size() >= 3 && Normal( piece ).length2() > .5 )
								outside.push_back( piece );
							inside = ClipFace( inside, p );
							if ( inside.vertices.size() < 3 || Normal( inside ).length2() < .5 )
								break;
						}
						if ( inside.vertices.size() >= 3 && Normal( inside ).length2() > .5 )
							next.insert( next.end(), outside.begin(), outside.end() );
						else
							next.push_back( patch );
					}
					visible.swap( next );
				}
			draw[i].faces.insert( draw[i].faces.end(), visible.begin(), visible.end() );
		}
	return draw;
}
}
#endif
