//===========================================================================//
// Purpose: PS4 game-user state and system language boundary.
//===========================================================================//
#ifndef PS4_SYSTEM_H
#define PS4_SYSTEM_H
#include "tier0/platform.h"
#ifdef _PS4
// Session-owned game users, not the number of signed-in OS accounts.
PLATFORM_INTERFACE unsigned PS4_GetNumGameUsers();
PLATFORM_INTERFACE bool PS4_SetNumGameUsers( unsigned nUsers );
// Game-session guest roles, independent of OS account classification. The match
// session sets these when assigning slots; this is not a UserService guest query.
PLATFORM_INTERFACE bool PS4_GetGameUserIsGuest( unsigned slot );
PLATFORM_INTERFACE bool PS4_SetGameUserIsGuest( unsigned slot, bool guest );
PLATFORM_INTERFACE bool PS4_GetPrimaryUserIsGuest();
PLATFORM_INTERFACE void PS4_SetPrimaryUserIsGuest( bool bGuest );
PLATFORM_INTERFACE const char *PS4_GetLanguageString( int *pKernelResult = NULL );
#endif
#endif
