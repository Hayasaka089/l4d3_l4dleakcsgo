//===========================================================================//
// Purpose: PS4 monotonic timing and basic kernel services via OpenOrbis.
//===========================================================================//
#ifdef _PS4

#include <orbis/libkernel.h>
#include "ps4/ps4_platform.h"

// Capture the epoch during module initialization, before worker threads run.
// PS3's sys_time_get_system_time and PPU timebase cannot be used on PS4.
static const uint64 s_nClockStart = sceKernelGetProcessTime();
static bool s_bBenchmarkMode = false;
static double s_flBenchmarkSeconds = 0.0;

bool Plat_IsInBenchmarkMode()
{
	return s_bBenchmarkMode;
}

void Plat_SetBenchmarkMode( bool bBenchmark )
{
	s_bBenchmarkMode = bBenchmark;
}

static double PS4_ClockSeconds()
{
	if ( s_bBenchmarkMode )
	{
		// Preserve the engine's deterministic one-tick-per-clock-call mode.
		s_flBenchmarkSeconds += 1.0 / 66.0;
		return s_flBenchmarkSeconds;
	}
	return static_cast<double>( sceKernelGetProcessTime() - s_nClockStart ) / 1000000.0;
}

uint64 Plat_GetClockStart()
{
	return s_nClockStart;
}

uint64 Plat_USTime()
{
	if ( s_bBenchmarkMode )
		return static_cast<uint64>( PS4_ClockSeconds() * 1000000.0 );
	return sceKernelGetProcessTime() - s_nClockStart;
}

double Plat_FloatTime()
{
	return PS4_ClockSeconds();
}

uint32 Plat_MSTime()
{
	// Deliberately retain the engine's unsigned 32-bit millisecond wrap.
	if ( s_bBenchmarkMode )
		return static_cast<uint32>( PS4_ClockSeconds() * 1000.0 );
	return static_cast<uint32>( Plat_USTime() / 1000 );
}

int PS4_SleepMilliseconds( unsigned int nMilliseconds )
{
	// Some hosts resume a nominally successful wait slightly early. Recheck
	// against the native monotonic clock without hiding interrupted waits.
	if ( !nMilliseconds ) return sceKernelUsleep( 0 );
	const uint64 deadline = sceKernelGetProcessTime() + static_cast<uint64>( nMilliseconds ) * 1000;
	for ( ;; )
	{
		const uint64 now = sceKernelGetProcessTime();
		if ( now >= deadline ) return 0;
		const uint64 remaining = deadline - now;
		const int result = sceKernelUsleep( static_cast<unsigned>( remaining > 1000000 ? 1000000 : remaining ) );
		if ( result != 0 ) return result;
	}
}

int PS4_GetCurrentCPU()
{
	return sceKernelGetCurrentCpu();
}

#endif // _PS4
