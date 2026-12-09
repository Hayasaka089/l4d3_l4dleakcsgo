//===========================================================================//
// Purpose: Native kernel services for the experimental OpenOrbis port.
//===========================================================================//
#ifndef PS4_PLATFORM_H
#define PS4_PLATFORM_H
#include "tier0/platform.h"

#if !defined( _PS4 )
#error "PS4 kernel services require the PS4 target."
#endif

// The sleep result is the kernel result. Callers must handle interruptions;
// returning success unconditionally would hide real platform failures.
int PS4_SleepMilliseconds( unsigned int nMilliseconds );
int PS4_GetCurrentCPU();

#endif // PS4_PLATFORM_H
