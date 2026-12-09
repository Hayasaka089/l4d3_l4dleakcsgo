//===========================================================================//
// Purpose: OpenOrbis SPRX constructor/destructor lifetime for engine modules.
// Module parameter layout follows the installed OpenOrbis crtlib.c.
//===========================================================================//
#ifdef _PS4
#include <stdint.h>
#include <stddef.h>

extern "C"
{
	typedef void (*PS4InitializerFn)();
	// These are linker boundaries, not tentative arrays in BSS. Defining
	// storage here would make module_start call a NULL pointer instead of
	// the constructor array (including the engine allocator constructor).
	extern PS4InitializerFn __init_array_start[];
	extern PS4InitializerFn __init_array_end[];
	extern void __cxa_finalize( void * );
	__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
	void *_sceLibc = NULL;

	struct PS4ModuleParameters_t
	{
		uint64_t size;
		uint64_t magic;
		uint64_t sdkVersion;
	};
	__attribute__((section(".data.sce_module_param"), used, aligned(8)))
	PS4ModuleParameters_t _sceProcessParam = { 0x18, 0x13C13F4BF, 0x1000051 };

	static bool s_bModuleStarted = false;
	int32_t module_start( size_t, const void * )
	{
		if ( s_bModuleStarted )
			return 0;
		for ( PS4InitializerFn *entry = __init_array_start; entry != __init_array_end; ++entry )
			(*entry)();
		s_bModuleStarted = true;
		return 0;
	}

	int32_t module_stop( size_t, const void * )
	{
		if ( s_bModuleStarted )
		{
			__cxa_finalize( &__dso_handle );
			s_bModuleStarted = false;
		}
		return 0;
	}
}
#endif // _PS4
