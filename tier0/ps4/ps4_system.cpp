//===========================================================================//
// Purpose: Native PS4 language and game/session-owned user state.
//===========================================================================//
#ifdef _PS4
#include <orbis/SystemService.h>
#include "ps4/ps4_system.h"

static unsigned s_nGameUsers = 0;
static bool s_bGameUserIsGuest[4] = {};

unsigned PS4_GetNumGameUsers()
{
	return __atomic_load_n( &s_nGameUsers, __ATOMIC_ACQUIRE );
}

bool PS4_SetNumGameUsers( unsigned nUsers )
{
	if ( nUsers > 4 )
		return false;
	__atomic_store_n( &s_nGameUsers, nUsers, __ATOMIC_RELEASE );
	return true;
}

bool PS4_GetPrimaryUserIsGuest()
{
	return PS4_GetGameUserIsGuest( 0 );
}

void PS4_SetPrimaryUserIsGuest( bool bGuest )
{
	PS4_SetGameUserIsGuest( 0, bGuest );
}

bool PS4_GetGameUserIsGuest( unsigned slot )
{
	// Invalid slots may never acquire the primary user's persistence privileges.
	return slot >= 4 || __atomic_load_n( &s_bGameUserIsGuest[slot], __ATOMIC_ACQUIRE );
}

bool PS4_SetGameUserIsGuest( unsigned slot, bool guest )
{
	if ( slot >= 4 ) return false;
	__atomic_store_n( &s_bGameUserIsGuest[slot], guest, __ATOMIC_RELEASE );
	return true;
}

const char *PS4_GetLanguageString( int *pKernelResult )
{
	int32_t language = ORBIS_SYSTEM_PARAM_LANG_ENGLISH_US;
	const int result = sceSystemServiceParamGetInt( ORBIS_SYSTEM_SERVICE_PARAM_ID_LANG, &language );
	if ( pKernelResult )
		*pKernelResult = result;
	// Preserve the engine's English resource fallback on query failure.
	if ( result != 0 )
		return "english";
	switch ( language )
	{
	case ORBIS_SYSTEM_PARAM_LANG_JAPANESE: return "japanese";
	case ORBIS_SYSTEM_PARAM_LANG_FRENCH:
	case ORBIS_SYSTEM_PARAM_LANG_FRENCH_CA: return "french";
	case ORBIS_SYSTEM_PARAM_LANG_SPANISH:
	case ORBIS_SYSTEM_PARAM_LANG_SPANISH_LA: return "spanish";
	case ORBIS_SYSTEM_PARAM_LANG_GERMAN: return "german";
	case ORBIS_SYSTEM_PARAM_LANG_ITALIAN: return "italian";
	case ORBIS_SYSTEM_PARAM_LANG_DUTCH: return "dutch";
	case ORBIS_SYSTEM_PARAM_LANG_PORTUGUESE_PT: return "portuguese";
	case ORBIS_SYSTEM_PARAM_LANG_PORTUGUESE_BR: return "brazilian";
	case ORBIS_SYSTEM_PARAM_LANG_RUSSIAN: return "russian";
	case ORBIS_SYSTEM_PARAM_LANG_KOREAN: return "korean";
	case ORBIS_SYSTEM_PARAM_LANG_CHINESE_T: return "tchinese";
	case ORBIS_SYSTEM_PARAM_LANG_CHINESE_S: return "schinese";
	case ORBIS_SYSTEM_PARAM_LANG_FINNISH: return "finnish";
	case ORBIS_SYSTEM_PARAM_LANG_SWEDISH: return "swedish";
	case ORBIS_SYSTEM_PARAM_LANG_DANISH: return "danish";
	case ORBIS_SYSTEM_PARAM_LANG_NORWEGIAN: return "norwegian";
	case ORBIS_SYSTEM_PARAM_LANG_POLISH: return "polish";
	case ORBIS_SYSTEM_PARAM_LANG_TURKISH: return "turkish";
	case ORBIS_SYSTEM_PARAM_LANG_ARABIC: return "arabic";
	case ORBIS_SYSTEM_PARAM_LANG_CZECH: return "czech";
	case ORBIS_SYSTEM_PARAM_LANG_HUNGARIAN: return "hungarian";
	case ORBIS_SYSTEM_PARAM_LANG_GREEK: return "greek";
	case ORBIS_SYSTEM_PARAM_LANG_ROMANIAN: return "romanian";
	case ORBIS_SYSTEM_PARAM_LANG_THAI: return "thai";
	case ORBIS_SYSTEM_PARAM_LANG_VIETNAMESE: return "vietnamese";
	case ORBIS_SYSTEM_PARAM_LANG_INDONESIAN: return "indonesian";
	default: return "english";
	}
}
#endif // _PS4
