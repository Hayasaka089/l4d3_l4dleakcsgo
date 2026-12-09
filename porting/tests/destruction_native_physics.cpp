#include "vphysics_interface.h"
#include "vcollide_parse.h"
#include "tier0/dbg.h"
#include "mathlib/mathlib.h"
#include "gametrace.h"
#include "../../game/shared/terror/DestructionCollision.h"
#include <windows.h>
#include <cstdio>
#include <chrono>

using namespace DestructionGeometry;
static int failures = 0, assertions = 0;
class Logger : public ILoggingListener, public ILoggingResponsePolicy
{
  public:
	void Log( const LoggingContext_t *context, const tchar *message ) OVERRIDE
	{
		if ( context->m_Severity >= LS_ASSERT ) { ++assertions; std::fputs( message, stderr ); }
	}
	LoggingResponse_t OnLog( const LoggingContext_t * ) OVERRIDE { return LR_CONTINUE; }
} logger;
static void Check( bool passed, const char *name )
{
	std::printf( "%s: %s\n", passed ? "PASS" : "FAIL", name );
	if ( !passed ) ++failures;
}
static double Total( const std::vector<Solid> &solids )
{
	double total = 0;
	for ( const auto &solid : solids ) total += Volume( solid );
	return total;
}
static bool Trace( IPhysicsCollision *physics, CPhysCollide *shape,
                       Vector start, Vector end, bool player = false )
{
	Ray_t ray;
	if ( player ) ray.Init( start, end, Vector( -16, -16, -36 ), Vector( 16, 16, 36 ) );
	else ray.Init( start, end );
	trace_t trace;
	physics->TraceBox( ray, shape, vec3_origin, vec3_angle, &trace );
	return trace.DidHit();
}
int main( int argc, char **argv )
{
	if ( argc != 2 ) return 2;
	LoggingSystem_RegisterLoggingListener( &logger );
	LoggingSystem_SetLoggingResponsePolicy( &logger );
	SetAssertDialogDisabled( true );
	MathLib_Init();
	SetDllDirectoryA( argv[1] );
	char path[4096]; std::snprintf( path, sizeof( path ), "%s/vphysics.dll", argv[1] );
	HMODULE library = LoadLibraryA( path );
	if ( !library ) { std::printf( "DLL load failed: %lu\n", GetLastError() ); return 3; }
	auto factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( library, "CreateInterface" ) );
	if ( !factory ) return 4;
	auto *physics = static_cast<IPhysics *>( factory( VPHYSICS_INTERFACE_VERSION, NULL ) );
	auto *collision = static_cast<IPhysicsCollision *>( factory( VPHYSICS_COLLISION_INTERFACE_VERSION, NULL ) );
	auto *surfaces = static_cast<IPhysicsSurfaceProps *>( factory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, NULL ) );
	if ( !physics || !collision || !surfaces ) return 5;
	surfaces->ParseSurfaceData( "destruction_test", "default { density 2400 friction 0.8 elasticity 0.05 }" );
	int material = surfaces->GetSurfaceIndex( "default" );
	std::vector<Solid> wall{ Box( { -128, -8, 0 }, { 128, 8, 256 } ) };
	auto cut = Subtract( wall, { 0, 0, 100 }, 68, 19 );
	CPhysCollide *intact = DestructionCollision::Build( collision, wall );
	CPhysCollide *damaged = DestructionCollision::Build( collision, cut.remaining );
	Check( intact && damaged && cut.accepted, "production collision builder accepts fractured wall" );
	if ( !intact || !damaged ) return 6;
	Check( Trace( collision, intact, { 0,-80,100 }, { 0,80,100 } ), "intact wall stops a shot" );
	Check( !Trace( collision, damaged, { 0,-80,100 }, { 0,80,100 } ), "shot passes through actual fracture" );
	Check( !Trace( collision, damaged, { 0,-80,100 }, { 0,80,100 }, true ), "player hull passes through actual fracture" );
	Check( Trace( collision, damaged, { 110,-80,100 }, { 110,80,100 } ), "remaining wall still blocks shots" );
	Ray_t touching, embedded, inOpening;
	const Vector hullMins( -15.75f, -15.75f, -35.75f ), hullMaxs( 15.75f, 15.75f, 35.75f );
	const Vector wallContact( 0, -24, 100 ), wallOverlap( 0, -20, 100 );
	touching.Init( wallContact, wallContact, hullMins, hullMaxs );
	embedded.Init( wallOverlap, wallOverlap, hullMins, hullMaxs );
	inOpening.Init( {0, 0, 100}, {0, 0, 100}, hullMins, hullMaxs );
	Check( !DestructionCollision::OverlapsPlayerHull( collision, intact, vec3_origin, vec3_angle, touching ),
	       "touching the wall does not reject a replacement hull" );
	Check( DestructionCollision::OverlapsPlayerHull( collision, intact, vec3_origin, vec3_angle, embedded ),
	       "a new hull cannot become solid inside the player" );
	Check( !DestructionCollision::OverlapsPlayerHull( collision, damaged, vec3_origin, vec3_angle, inOpening ),
	       "the opening remains clear even when a player already occupies it" );
	double nativeVolume = collision->CollideVolume( damaged );
	Check( std::fabs( nativeVolume - Total( cut.remaining ) ) / Total( cut.remaining ) < .03,
	       "native collision volume matches visible remaining material" );
	collision->DestroyCollide( intact ); collision->DestroyCollide( damaged );
	// Separate convexes must not become an invisible bridge over the open gap.
	auto *gap = DestructionCollision::Build( collision, { Box( {-80,-8,0}, {-40,8,80} ), Box( {40,-8,0}, {80,8,80} ) } );
	Check( gap && !Trace( collision, gap, {0,-40,40}, {0,40,40}, true ), "compound hull preserves gaps between rubble" );
	if ( gap ) collision->DestroyCollide( gap );
	// The same shapes and damping as production, simulated without engine/game startup.
	auto *environment = physics->CreateEnvironment();
	environment->SetGravity( Vector( 0, 0, -600 ) );
	environment->SetSimulationTimestep( 1.0f / 60 );
	objectparams_t params = {};
	params.mass = 10; params.inertia = 1; params.damping = .35f; params.rotdamping = .6f;
	params.rotInertiaLimit = .05f; params.pName = "destruction_rubble_test"; params.enableCollisions = true;
	auto *floorShape = collision->BBoxToCollide( Vector( -1024,-1024,-32 ), Vector( 1024,1024,0 ) );
	auto *floor = environment->CreatePolyObjectStatic( floorShape, material, vec3_origin, vec3_angle, &params );
	std::vector<CPhysCollide *> shapes;
	std::vector<IPhysicsObject *> bodies;
	auto pieces = Fragments( { Box( {-128,-144,0}, {128,144,16} ) }, 4567, 32, 65536, 112 );
	Check( pieces.size() >= 12 && pieces.size() <= 32, "large slab is split into bounded rubble" );
	auto wallPieces = Fragments( cut.removed, 19 );
	pieces.insert( pieces.end(), wallPieces.begin(), wallPieces.end() );
	double worstCentroidError = 0;
	bool rubbleBlocksPlayer = true;
	for ( size_t i = 0; i < pieces.size(); ++i )
	{
		auto *shape = DestructionCollision::Build( collision, { pieces[i] } );
		if ( !shape ) { ++failures; continue; }
		Vector center;
		collision->CollideGetMassCenter( shape, &center );
		auto expected = Centroid( pieces[i] );
		Vector low, high;
		collision->CollideGetAABB( &low, &high, shape, vec3_origin, vec3_angle );
		rubbleBlocksPlayer = rubbleBlocksPlayer && Trace( collision, shape,
		    Vector(float(expected.x),float(expected.y),high.z+80),
		    Vector(float(expected.x),float(expected.y),low.z-80), true );
		double error = ( Point( center.x, center.y, center.z ) - expected ).length2();
		worstCentroidError = ( std::max )( worstCentroidError, std::sqrt( error ) );
		params.mass = float( ( std::max )( 1.0, Volume( pieces[i] ) * .000016387 * 2400 ) );
		Vector origin( ( i % 3 ) * 18.0f, ( i % 2 ) * 15.0f, 120 + ( i % 4 ) * 24.0f );
		auto *body = environment->CreatePolyObject( shape, material, origin, QAngle(0,0,0), &params );
		if ( !body ) { collision->DestroyCollide( shape ); ++failures; continue; }
		Vector velocity( ( int(i) % 5 - 2 ) * 7.0f, ( int(i) % 3 - 1 ) * 8.0f, 0 );
		AngularImpulse spin( ( int(i) % 3 - 1 ) * 6.0f, 4, -3 );
		body->SetVelocity( &velocity, &spin ); body->Wake();
		shapes.push_back( shape ); bodies.push_back( body );
	}
	Check( worstCentroidError < .5, "volume centroid agrees with native mass center" );
	Check( rubbleBlocksPlayer, "every physical rubble hull stops a player-sized trace" );
	auto started = std::chrono::steady_clock::now();
	for ( int tick = 0; tick < 1200; ++tick ) environment->Simulate( 1.0f / 60 );
	double milliseconds = std::chrono::duration<double,std::milli>( std::chrono::steady_clock::now() - started ).count();
	int stable = 0;
	bool finite = true, aboveFloor = true;
	double maximumSpeed = 0;
	for ( size_t i = 0; i < bodies.size(); ++i )
	{
		Vector position, velocity, angular; QAngle angles;
		bodies[i]->GetPosition( &position, &angles ); bodies[i]->GetVelocity( &velocity, &angular );
		finite = finite && position.IsValid() && velocity.IsValid() && angular.IsValid();
		Vector low, high;
		collision->CollideGetAABB( &low, &high, shapes[i], position, angles );
		aboveFloor = aboveFloor && low.z > -2;
		if ( velocity.Length() < 18 && angular.Length() < 25 ) ++stable;
		maximumSpeed = ( std::max )( maximumSpeed, double( velocity.Length() ) );
	}
	Check( finite && aboveFloor, "rubble remains finite and does not penetrate ground" );
	Check( stable == int( bodies.size() ), "all slab fragments reach stable rest after twenty simulated seconds" );
	// A sleeping chunk must resume falling when its floor is removed.
	auto *platform = environment->CreatePolyObjectStatic( floorShape, material,
	    Vector( 3000, 0, 128 ), vec3_angle, &params );
	auto *chunkShape = collision->BBoxToCollide( Vector( -8,-8,-8 ), Vector( 8,8,8 ) );
	auto *chunk = environment->CreatePolyObject( chunkShape, material, Vector( 3000, 0, 164 ), vec3_angle, &params );
	chunk->Wake();
	for ( int tick = 0; tick < 180; ++tick ) environment->Simulate( 1.0f / 60 );
	Check( DestructionCollision::HasDebrisSupport( chunk ), "settled chunk has a real contact below it" );
	environment->DestroyObject( platform ); environment->CleanupDeleteList();
	Check( !DestructionCollision::HasDebrisSupport( chunk ), "removing a platform removes the support contact" );
	if ( chunk->IsAsleep() && !DestructionCollision::HasDebrisSupport( chunk ) ) chunk->Wake();
	for ( int tick = 0; tick < 30; ++tick ) environment->Simulate( 1.0f / 60 );
	Vector fallen;
	chunk->GetPosition( &fallen, NULL );
	Check( fallen.z < 96, "settled chunk falls again after losing its platform" );
	environment->DestroyObject( chunk ); environment->CleanupDeleteList();
	collision->DestroyCollide( chunkShape );
	std::printf( "METRICS bodies=%zu stable=%d centroid_error=%.6f max_speed=%.6f simulation_ms=%.3f ms_per_tick=%.6f\n",
	             bodies.size(), stable, worstCentroidError, maximumSpeed, milliseconds, milliseconds / 1200 );
	for ( auto *body : bodies ) environment->DestroyObject( body );
	environment->DestroyObject( floor ); environment->CleanupDeleteList();
	physics->DestroyEnvironment( environment );
	for ( auto *shape : shapes ) collision->DestroyCollide( shape );
	collision->DestroyCollide( floorShape );
	Check( assertions == 0, "no native physics assertions" );
	std::printf( "RESULT failures=%d assertions=%d\n", failures, assertions );
	return failures ? 1 : 0;
}
