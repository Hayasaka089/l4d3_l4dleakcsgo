#include "../../game/shared/terror/DestructionGeometry.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace DestructionGeometry;

static void Require( bool condition, const char *message )
{
	if ( !condition )
	{
		std::fprintf( stderr, "FAIL: %s\n", message );
		std::exit( 1 );
	}
}
static double Total( const std::vector<Solid> &solids )
{
	double volume = 0;
	for ( const auto &solid : solids )
	{
		Require( Valid( solid ), "closed valid convex geometry" );
		auto vertices = Vertices( solid );
		for ( const auto &face : solid.faces )
			for ( const auto &point : vertices )
				Require( Normal( face ).dot( point - face.vertices[0] ) < 1e-5,
				         "every debris hull is convex with outward faces" );
		volume += Volume( solid );
	}
	return volume;
}
static Solid Rotate( Solid solid )
{
	for ( auto &face : solid.faces )
		for ( auto &p : face.vertices )
		{
			double x = p.x, y = p.y;
			p.x = x * .8 - y * .6 + 137;
			p.y = x * .6 + y * .8 - 53;
			p.z += 401;
		}
	return solid;
}
int main()
{
	auto started = std::chrono::steady_clock::now();
	using namespace DestructionMaterials;
	Require( Resistance(BRICK,25,0) < Resistance(BRICK,100,0) &&
	         Resistance(BRICK,100,0) < Resistance(BRICK,300,0), "mapper hardness scales material strength" );
	Require( Resistance(WOOD,0,0)==1 && Resistance(BRICK,1000,350)==350 &&
	         Resistance(METAL,1000,50000)==10000, "strength zero, override and upper limit are bounded" );
	std::vector<Solid> panel = {Box({0,0,0},{240,16,160})};
	std::vector<Solid> plaster,metal,wood;
	ReplayOperation(panel,{0,0,0},0,712,&plaster,PLASTER);
	ReplayOperation(panel,{0,0,0},0,712,&metal,METAL);
	ReplayOperation(panel,{0,0,0},0,712,&wood,WOOD);
	Require(plaster.size()>metal.size(),"plaster crumbles finer than metal plates");
	double longest=0;
	for(const auto &s:wood)
	{
		Point lo(1e30,1e30,1e30),hi(-1e30,-1e30,-1e30);
		for(const auto &p:Vertices(s))
		{
			lo.x=(std::min)(lo.x,p.x); lo.y=(std::min)(lo.y,p.y); lo.z=(std::min)(lo.z,p.z);
			hi.x=(std::max)(hi.x,p.x); hi.y=(std::max)(hi.y,p.y); hi.z=(std::max)(hi.z,p.z);
		}
		Point e=hi-lo;
		longest=(std::max)(longest,e.x/(std::max)(e.y,e.z));
	}
	Require(longest>2,"wood retains long splinters along its grain");
	std::vector<Solid> verticalWood;
	ReplayOperation( panel, {}, 0, 712, &verticalWood, WOOD, 1, 2 );
	Require( !verticalWood.empty() && std::fabs( Total( verticalWood ) - Total( panel ) ) < 1e-6 &&
	         ( Centroid( verticalWood[0] ) - Centroid( wood[0] ) ).length2() > 1,
	         "mapper wood grain changes the cut pattern without losing material" );
	for ( int count : { 1, 5, 24, 32 } )
	{
		std::vector<Solid> specified;
		ReplayOperation( panel, {}, 0, 712, &specified, WOOD, 1, 0, count );
		Require( int( specified.size() ) == count && std::fabs( Total( specified ) - Total( panel ) ) < 1e-6,
		         "mapper count produces requested physical pieces while conserving panel volume" );
	}
	std::vector<Solid> multiBrush = {Box({0,0,0},{8,8,8}), Box({16,0,0},{48,16,16})};
	auto prioritized = MaterialPieces( multiBrush, 101, BRICK, 1, false, -1, 1 );
	Require( prioritized.size() == 2 && Volume( prioritized.front() ) > Volume( prioritized.back() ),
	         "count limit prioritizes large chunks without deleting the replay geometry" );
	for(int material=0;material<COUNT;++material)
	{
		std::vector<Solid> a,b;
		auto leftA=ReplayOperation(panel,{110,8,85},45,621,&a,material,.75);
		auto leftB=ReplayOperation(panel,{110,8,85},45,621,&b,material,.75);
		Require(a.size()==b.size() && std::fabs(Total(a)-Total(b))<1e-6 &&
		         std::fabs(Total(leftA)-Total(leftB))<1e-6,"all six profiles have deterministic closed fragments");
	}
	Solid base = Box( { 0, 0, 0 }, { 16, 16, 16 } );
	Solid supported = Box( { 0, 0, 16 }, { 16, 16, 32 } );
	Require( std::fabs( ContactArea( base, supported ) - 256 ) < 1e-6, "full face support" );
	Require( ContactArea( base, Box( { 16, 16, 0 }, { 32, 32, 16 } ) ) < 1e-6,
	         "corner proximity cannot suspend a wall" );
	Require( ContactArea( base, Box( { 16, 0, 16 }, { 32, 16, 32 } ) ) < 1e-6,
	         "edge contact cannot support a slab" );
	Require( ContactArea( base, Box( { 0, 0, 18 }, { 16, 16, 34 } ) ) < 1e-6,
	         "air gap disconnects support" );
	Require( std::fabs( ContactArea( base, Box( { 8, 0, 16 }, { 24, 16, 32 } ) ) - 128 ) < 1e-6,
	         "partial contact retains its actual area" );
	Require( std::fabs( ContactArea( Rotate( base ), Rotate( supported ) ) - 256 ) < 1e-5,
	         "rotated translated buildings retain real contacts" );
	// Coplanar triangulated VPhysics faces must have the same area as quads.
	Solid triangles;
	for ( const auto &face : supported.faces )
		for ( size_t j = 1; j + 1 < face.vertices.size(); ++j )
		{
			Face f;
			f.vertices = { face.vertices[0], face.vertices[j], face.vertices[j + 1] };
			triangles.faces.push_back( f );
		}
	Require( std::fabs( ContactArea( base, triangles ) - 256 ) < 1e-6, "triangle contact area" );
	Require( DistanceSquared( base, {8,8,8} ) == 0, "interior anchor distance" );
	Require( std::fabs( DistanceSquared( base, {20,20,20} ) - 48 ) < 1e-6,
	         "diagonal corner proximity does not create a false anchor" );
	Require( ( ClosestTriangle( {4,3,0}, {0,0,0}, {8,0,0}, {8,0,0} ) - Point(4,0,0) ).length2() < 1e-10,
	         "degenerate contact triangle still has a valid closest point" );
	Solid translated = base;
	for ( auto &face : translated.faces ) for ( auto &p : face.vertices ) p = p + Point(1e7,-1e7,1e7);
	Require( std::fabs( Volume( translated ) - 4096 ) < 1e-6, "volume is stable far from map origin" );
	Require( ( Centroid( translated ) - Point(10000008,-9999992,10000008) ).length2() < 1e-8,
	         "true mass centroid is translation invariant" );
	auto shared = SolveSupport( {10,10,100}, {true,true,false}, {{0,2,1},{1,2,1}} );
	Require( std::fabs( shared.load[0] - 60 ) < 1e-6 && std::fabs( shared.load[1] - 60 ) < 1e-6,
	         "two columns share floor load" );
	auto unequal = SolveSupport( {10,10,100}, {true,true,false}, {{0,2,3},{1,2,1}} );
	Require( std::fabs( unequal.load[0] - 85 ) < 1e-6 && std::fabs( unequal.load[1] - 35 ) < 1e-6,
	         "load distribution respects actual contact area" );
	auto single = SolveSupport( {10,10,100}, {true,false,false}, {{0,2,1},{1,2,1}} );
	Require( std::fabs( single.load[0] - 120 ) < 1e-6 && single.distance[2] > 0,
	         "one surviving column retains the supported component" );
	auto unsupported = SolveSupport( {10,10,100}, {false,false,false}, {{0,2,1},{1,2,1}} );
	Require( unsupported.distance[0] < 0 && unsupported.distance[1] < 0 && unsupported.distance[2] < 0,
	         "removing both anchors disconnects the floor" );
	auto boundary = Boundary( { base, Box({16,0,0},{32,16,16}) } );
	double outerArea = 0;
	for ( const auto &solid : boundary ) for ( const auto &face : solid.faces ) outerArea += Area( face );
	Require( std::fabs( outerArea - 2560 ) < 1e-5, "internal faces do not appear between touching chunks" );
	auto cornice = Fragments( {Box({-416,-6,0},{416,6,12})}, 123, 32, 65536, 112 );
	Require( cornice.size() >= 8 && std::fabs( Total(cornice) - 832*12*12 ) < 1e-4,
	         "long cornice fractures without losing material" );
	for ( const auto &piece : cornice )
	{
		auto points = Vertices(piece);
		double low = 1e30, high = -1e30;
		for ( const auto &p : points ) { low = (std::min)(low,p.x); high = (std::max)(high,p.x); }
		Require( high-low < 125, "no intact beam-length flying splinter" );
	}
	std::vector<Solid> wall{ Box( { -128, -8, 0 }, { 128, 8, 256 } ) };
	double original = Total( wall );
	for ( uint32_t seed = 1; seed <= 12; ++seed )
	{
		auto cut = Subtract( wall, { 0, 0, 100 }, 62, seed );
		Require( cut.accepted && !cut.budgetExceeded, "impact opens wall" );
		auto fragments = Fragments( cut.removed, seed );
		Require( fragments.size() > cut.removed.size() && fragments.size() <= 64,
		         "impact creates bounded varied chunks" );
		double material = Total( cut.remaining ) + Total( fragments ) + cut.dustVolume;
		Require( std::fabs( material - original ) / original < 1e-5, "fracture conserves material" );
		auto replay = Fragments( Subtract( wall, { 0, 0, 100 }, 62, seed ).removed, seed );
		Require( replay.size() == fragments.size(), "server and client replay chunk count" );
		for ( size_t i = 0; i < replay.size(); ++i )
			Require( ( Center( replay[i] ) - Center( fragments[i] ) ).length2() < 1e-12,
			         "server and client replay chunk identity" );
	}
	Require( !Subtract( wall, { 1000, 1000, 1000 }, 32, 1 ).accepted, "miss leaves wall unchanged" );
	auto firstBreach = Subtract( wall, { 0, 0, 100 }, 54, 420 );
	Require( firstBreach.accepted, "first aimed breach removes material" );
	auto repeatedBreach = Subtract( firstBreach.remaining, { 0, 0, 100 }, 54, 420 );
	Require( !repeatedBreach.accepted && repeatedBreach.removed.empty(),
	         "same deterministic cutter cannot spawn more pieces in the old hole" );
	std::vector<Solid> intactFall;
	auto empty = ReplayOperation( firstBreach.remaining, {}, 0, 0, &intactFall );
	Require( empty.empty() && intactFall.size() == firstBreach.remaining.size() &&
	         std::fabs( Total( intactFall ) - Total( firstBreach.remaining ) ) < 1e-6,
	         "preserved-section fall retains the exact remaining compound volume" );
	Require( !Subtract( wall, { 0, 0, 100 }, -1, 1 ).accepted, "invalid radius rejected" );
	auto overBudget = Subtract( wall, { 0, 0, 100 }, 62, 1, 1 );
	Require( overBudget.budgetExceeded && !overBudget.accepted, "over-budget fracture is atomic" );
	// Many rapid hits must replay to exactly the same material, with no 33rd cut.
	struct Operation { Point p; double radius; uint32_t seed; };
	std::vector<Operation> operations;
	auto spam = wall;
	RemovalHistory history;
	int accepted = 0;
	for ( int hit = 0; hit < 512; ++hit )
	{
		Point p( (hit * 37 % 240)-120, 0, 8+(hit * 53 % 240) );
		double radius = 14 + hit % 29;
		uint32_t seed = uint32_t(hit + 444);
		auto impact = Subtract( spam, p, radius, seed );
		if ( accepted == 31 || impact.budgetExceeded ) radius = 0;
		if ( radius || !spam.empty() )
		{
			std::vector<Solid> removed;
			auto next = ReplayOperation( spam, p, radius, seed, &removed );
			if ( !removed.empty() )
			{
				double dust = radius > 0 ? impact.dustVolume : 0;
				Require( std::fabs( Total(next)+Total(removed)+dust-Total(spam) ) < 1e-3,
				         "rapid repeated cuts conserve remaining material and closed debris" );
				history.Store( int(operations.size()), removed );
				operations.push_back({p,radius,seed});
				spam = next; ++accepted;
			}
		}
		auto replayed = wall;
		for ( const auto &op : operations ) replayed = ReplayOperation(replayed,op.p,op.radius,op.seed);
		Require( std::fabs( Total(replayed)-Total(spam) ) < 1e-5,
		         "512-command burst leaves client and server on the same geometry" );
	}
	Require( operations.size() <= 32, "cut history keeps the final collapse within its network capacity" );
	std::vector<Solid> cached;
	Require( history.Find(int(operations.size())-1,cached), "last fragment birth operation remains cached" );
	Require( !history.Find(-10,cached), "unknown historical operation is not confused with a current one" );
	// Outward mathematical normals and Source's clockwise drawing are distinct.
	for ( const auto &face : base.faces )
	{
		Point a=face.vertices[0], b=face.vertices[2], c=face.vertices[1];
		Require( (b-a).cross(c-a).dot(Normal(face)) < 0, "render winding follows Source RenderBox rather than drawing insides" );
	}
	std::vector<Solid> grid;
	std::vector<ContactFaces> prepared;
	for ( int y=0; y<8; ++y ) for ( int x=0; x<16; ++x )
	{
		grid.push_back(Box({x*16.0,y*16.0,0},{x*16.0+16,y*16.0+16,16}));
		prepared.push_back(PrepareContacts(grid.back()));
	}
	int edges = 0;
	auto contactStart=std::chrono::steady_clock::now();
	for ( size_t i=0; i<grid.size(); ++i ) for ( size_t j=i+1; j<grid.size(); ++j )
		if (ContactArea(grid[i],prepared[i],grid[j],prepared[j])>1) ++edges;
	Require(edges==232,"prepared contacts retain all and only real grid-face connections");
	double contactMS=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-contactStart).count();
	std::printf("METRICS prepared_nodes=128 pairs=8128 true_edges=%d contact_ms=%.3f burst_commands=512 accepted_operations=%zu\n",edges,contactMS,operations.size());
	double milliseconds = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
	std::printf( "PASS: exact contacts, multiple supports, centroids, closed convex fragments, visible boundaries, conservation, deterministic replay, budgets (%.3f ms)\n", milliseconds );
}
