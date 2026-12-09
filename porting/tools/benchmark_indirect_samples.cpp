#include "../../utils/vrad/terror_indirect_samples.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <atomic>

static bool Compare( int count )
{
	const auto &cached = TerrorIndirectSamples( count );
	DirectionalSampler_t original;
	for ( int i = 0; i < count; ++i )
	{
		Vector next = original.NextValue();
		if ( memcmp( &next, &cached[i], sizeof( Vector ) ) != 0 ) return false;
	}
	return true;
}

int main()
{
	std::atomic<bool> equal( true );
	std::thread workers[4];
	for ( auto &worker : workers ) worker = std::thread( [&]() {
		for ( int count : { 162, 648, 2592, 162, 648 } )
			if ( !Compare( count ) ) equal = false;
	} );
	for ( auto &worker : workers ) worker.join();
	if ( !equal ) return 1;
	const int count = 648, vertices = 50000;
	volatile float baselineSum = 0, cachedSum = 0;
	auto start = std::chrono::steady_clock::now();
	for ( int v = 0; v < vertices; ++v )
	{
		DirectionalSampler_t original;
		for ( int i = 0; i < count; ++i ) baselineSum += original.NextValue().x;
	}
	auto middle = std::chrono::steady_clock::now();
	for ( int v = 0; v < vertices; ++v )
	{
		const auto &cached = TerrorIndirectSamples( count );
		for ( int i = 0; i < count; ++i ) cachedSum += cached[i].x;
	}
	auto end = std::chrono::steady_clock::now();
	double originalMs = std::chrono::duration<double, std::milli>(middle-start).count();
	double cachedMs = std::chrono::duration<double, std::milli>(end-middle).count();
	printf("{\"bit_exact_directions\":true,\"threads_checked\":4,\"samples\":%d,"
	       "\"vertices\":%d,\"original_ms\":%.3f,\"cached_ms\":%.3f,"
	       "\"direction_generation_speedup\":%.3f,\"sums_equal\":%s}\n",
	       count, vertices, originalMs, cachedMs, originalMs/cachedMs,
	       baselineSum == cachedSum ? "true" : "false");
	return baselineSum == cachedSum ? 0 : 2;
}
