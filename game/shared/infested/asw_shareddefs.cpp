#include "cbase.h"
#include "asw_shareddefs.h"

//-----------------------------------------------------------------------------
//PREITEMHACK
//-----------------------------------------------------------------------------
// Until we have the steam backend, we just store the player's ability 
// to use the unlockable weapons based on the achievements.
const char *g_pszAchievementsForUnlockables[NUM_UNLOCKABLE_WEAPONS] =
{
	"DUMMY",	// UNLOCKWPN_DUMMY,
};
const char *g_pszUnlockableWeaponItemNames[NUM_UNLOCKABLE_WEAPONS] =
{
	"Dummy",	// UNLOCKWPN_DUMMY,
};

const char *g_szLoadoutStrings[LOADOUT_POSITION_COUNT] = 
{
	"primary",		// LOADOUT_POSITION_PRIMARY = 0,
	"extra",		// LOADOUT_POSITION_EXTRA,
};

const char *g_szWeaponTypeSubstrings[ASW_WPN_TYPE_COUNT] =
{
	"PRIMARY",
	"EXTRA",
};

bool ClassHasUnlockableWeapons( int iClass )
{
	return false;
}
