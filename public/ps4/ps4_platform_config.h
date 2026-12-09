//===========================================================================//
// Purpose: OpenOrbis target selection for the experimental PS4 port.
//===========================================================================//
#ifndef PS4_PLATFORM_CONFIG_H
#define PS4_PLATFORM_CONFIG_H

#if !defined( _PS4 )
#error "PS4 platform configuration requires _PS4."
#endif
#if !defined( __clang__ ) || !defined( __x86_64__ ) || ( !defined( __FreeBSD__ ) && !defined( __PS4_OPENORBIS_TARGET__ ) )
#error "Compile PS4 sources with Clang targeting x86_64-pc-freebsd12-elf."
#endif
// OpenOrbis libc++ deliberately undefines __FreeBSD__ in __config. The
// build-driver target marker survives a standard header included before us.
#if defined( _WIN32 ) || defined( _PS3 ) || defined( _X360 ) || defined( LINUX ) || defined( OSX )
#error "PS4 must not inherit the host, PS3, Xbox 360, Linux or macOS target."
#endif

// PS3 uses PPU/SPU and big endian data. PS4 uses the x86-64 SysV ABI;
// defining _PS3 here would select incompatible intrinsics and PRX exports.
#define PLATFORM_PS4 1
#define COMPILER_PS4 1
#define COMPILER_CLANG 1
#ifndef _DLL_EXT
#define _DLL_EXT .sprx
#endif
// PS4 uses the SysV calling convention; MSVC vectorcall is not its ABI.
#ifndef VECTORCALL
#define VECTORCALL
#endif
#ifndef COMPILER_GCC
#define COMPILER_GCC 1 // Shared GCC-compatible attributes in tier0/platform.h.
#endif
#ifndef POSIX
#define POSIX 1
#endif
#ifndef PLATFORM_64BITS
#define PLATFORM_64BITS 1
#endif

#endif // PS4_PLATFORM_CONFIG_H
