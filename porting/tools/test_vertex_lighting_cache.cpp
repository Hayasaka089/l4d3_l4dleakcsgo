#include "../../utils/vrad/terror_vertex_lighting_cache.h"
#include <cassert>
#include <cstring>
#include <cstdio>

int main()
{
	for ( int count : {0, 1, 7, 1024, 1000000} )
	{
		TerrorVertexLightingCache cache( count );
		assert( cache.Capacity() >= 1 && cache.Capacity() <= 1024 );
		TerrorVertexLightingKey key = {};
		assert( cache.Find( key ) == -1 );
		cache.Insert( key, 7 );
		assert( cache.Find( key ) == 7 );
		// Every position and all four normal bases participate in equality.
		for ( unsigned word = 0; word < 15; ++word )
		{
			TerrorVertexLightingKey changed = key;
			changed.words[word] = 0x80000000u;
			assert( cache.Find( changed ) == -1 );
		}
	}
	// Deliberate collisions in a one-entry cache can only evict, never alias.
	TerrorVertexLightingCache collision( 1 );
	for ( unsigned value = 0; value < 100000; ++value )
	{
		TerrorVertexLightingKey key = {};
		key.words[value % 15] = value + 1;
		collision.Insert( key, static_cast<int>( value ) );
		assert( collision.Find( key ) == static_cast<int>( value ) );
		TerrorVertexLightingKey other = key;
		other.words[( value + 1 ) % 15] ^= 1;
		assert( collision.Find( other ) == -1 );
	}
	std::puts( "PASS: exact position/basis keys, collisions and bounded capacity" );
}
