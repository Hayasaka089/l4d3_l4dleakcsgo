//===========================================================================//
// Purpose: PS4 equivalent of the PS3 PRX loading boundary.
//===========================================================================//
#ifdef _PS4
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include "ps4/ps4_module.h"

static void *PS4_EncodeModule( uint32 nModule )
{
	return reinterpret_cast<void *>( static_cast<uintp>( nModule ) + 1 );
}

static uint32 PS4_DecodeModule( void *pModule )
{
	return static_cast<uint32>( reinterpret_cast<uintp>( pModule ) - 1 );
}

static const char *PS4_ModuleBaseName( const char *pName )
{
	const char *pSlash = strrchr( pName, '/' );
	return pSlash ? pSlash + 1 : pName;
}

static size_t PS4_ModuleNameLength( const char *pBaseName )
{
	const size_t nLength = strlen( pBaseName );
	if ( nLength >= 5 && strcmp( pBaseName + nLength - 5, ".sprx" ) == 0 )
		return nLength - 5;
	if ( nLength >= 4 && strcmp( pBaseName + nLength - 4, ".prx" ) == 0 )
		return nLength - 4;
	return nLength;
}

void *PS4_LoadLibrary( const char *pName, int *pError )
{
	if ( pError )
		*pError = 0;
	if ( !pName || !pName[0] )
	{
		if ( pError )
			*pError = static_cast<int>( ORBIS_KERNEL_ERROR_EINVAL );
		return NULL;
	}

	// Like PS3, PS4 needs a console module path and extension. Do not use
	// getcwd(), a host PATH search, or append desktop .so/.dll suffixes.
	const char *pPrefix = pName[0] == '/' ? "" :
		( strncmp( pName, "bin/", 4 ) == 0 ? "/app0/" : "/app0/bin/" );
	const char *pSuffix = strchr( PS4_ModuleBaseName( pName ), '.' ) ? "" : ".sprx";
	char path[1024];
	const int nLength = snprintf( path, sizeof( path ), "%s%s%s", pPrefix, pName, pSuffix );
	if ( nLength < 0 || static_cast<size_t>( nLength ) >= sizeof( path ) )
	{
		if ( pError )
			*pError = static_cast<int>( ORBIS_KERNEL_ERROR_ENAMETOOLONG );
		return NULL;
	}

	int nStartResult = 0;
	// OpenOrbis declares this return type unsigned. Interpret kernel errors
	// as signed before constructing a handle; do not turn an error into one.
	const int32 nModule = static_cast<int32>( sceKernelLoadStartModule(
		path, 0, NULL, 0, NULL, &nStartResult ) );
	if ( nModule < 0 )
	{
		if ( pError )
			*pError = nModule;
		return NULL;
	}
	// The entry-point result belongs to the module, not the loader status.
	return PS4_EncodeModule( static_cast<uint32>( nModule ) );
}

int PS4_UnloadLibrary( void *pModule )
{
	if ( !pModule )
		return static_cast<int>( ORBIS_KERNEL_ERROR_EINVAL );
	int nStopResult = 0;
	return sceKernelStopUnloadModule( PS4_DecodeModule( pModule ), 0, NULL, 0, NULL, &nStopResult );
}

void *PS4_GetProcAddress( void *pModule, const char *pName )
{
	if ( !pModule || !pName || !pName[0] )
		return NULL;
	void *pAddress = NULL;
	if ( sceKernelDlsym( PS4_DecodeModule( pModule ), pName, &pAddress ) != 0 )
		return NULL;
	return pAddress;
}

void *PS4_FindLoadedModule( const char *pName )
{
	if ( !pName || !pName[0] )
		return NULL;
	// Query the native module table instead of loading and immediately
	// unloading a library, which could invalidate its factory pointer.
	OrbisKernelModule modules[512];
	size_t nCount = 0;
	if ( sceKernelGetModuleList( modules, sizeof( modules ) / sizeof( modules[0] ), &nCount ) != 0 ||
		nCount > sizeof( modules ) / sizeof( modules[0] ) )
		return NULL;
	for ( size_t i = 0; i < nCount; ++i )
	{
		OrbisKernelModuleInfo info = {};
		info.size = sizeof( info );
		if ( sceKernelGetModuleInfo( modules[i], &info ) != 0 )
			continue;
		info.name[sizeof( info.name ) - 1] = 0;
		const char *pRequestedName = PS4_ModuleBaseName( pName );
		const char *pLoadedName = PS4_ModuleBaseName( info.name );
		const size_t nRequestedLength = PS4_ModuleNameLength( pRequestedName );
		if ( nRequestedLength == PS4_ModuleNameLength( pLoadedName ) &&
			strncmp( pRequestedName, pLoadedName, nRequestedLength ) == 0 )
			return PS4_EncodeModule( modules[i] );
	}
	return NULL;
}
#endif // _PS4
