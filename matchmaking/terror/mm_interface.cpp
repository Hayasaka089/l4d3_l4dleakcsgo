// Keep this module's factory distinct from the game DLL factories when linked
// through the matchmaking import library.
#define CreateInterface TerrorMatchmakingCreateInterface
#include "../../tier1/interface.cpp"

#undef CreateInterface
// The engine loads every app-system module through the standard export.
DLL_EXPORT void *CreateInterface( const char *name, int *status )
{
	return TerrorMatchmakingCreateInterface( name, status );
}
