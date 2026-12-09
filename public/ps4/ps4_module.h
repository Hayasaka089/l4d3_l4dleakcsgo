//===========================================================================//
// Purpose: Native PS4 module lifetime and exported-symbol lookup.
//===========================================================================//
#ifndef PS4_MODULE_H
#define PS4_MODULE_H
#include "tier0/platform.h"

#ifdef _PS4
// Opaque tokens encode kernel module ID + 1. Zero remains the engine's invalid
// handle even when the kernel returns module ID zero. Never dereference them.
PLATFORM_INTERFACE void *PS4_LoadLibrary( const char *pName, int *pError = NULL );
PLATFORM_INTERFACE int PS4_UnloadLibrary( void *pModule );
PLATFORM_INTERFACE void *PS4_GetProcAddress( void *pModule, const char *pName );
// A borrowed handle: this does not load, start, or acquire the module.
PLATFORM_INTERFACE void *PS4_FindLoadedModule( const char *pName );
#endif
#endif // PS4_MODULE_H
