#ifndef L4D2_ADDON_PATHS_H
#define L4D2_ADDON_PATHS_H

#include <string.h>
#include "filesystem.h"
#include "tier1/strtools.h"

#define L4D2_ADDON_PATH_ID "L4D2_ADDONS"
#define L4D2_ADDON_KEY_PREFIX "l4d2/"

inline bool IsL4D2AddonKey( const char *key )
{
	return !V_strnicmp( key, L4D2_ADDON_KEY_PREFIX, sizeof( L4D2_ADDON_KEY_PREFIX ) - 1 );
}

inline bool ResolveAddonPath( IFileSystem *fs, const char *modPath, const char *key, char *path, int size )
{
	char root[MAX_PATH];
	if ( IsL4D2AddonKey( key ) )
	{
		fs->GetSearchPath( L4D2_ADDON_PATH_ID, false, root, sizeof( root ) );
		if ( !root[0] )
			return false;
		key += sizeof( L4D2_ADDON_KEY_PREFIX ) - 1;
	}
	else
	{
		V_ComposeFileName( modPath, "addons", root, sizeof( root ) );
	}

	// Keys are direct children of addons or workshop.
	if ( !V_strnicmp( key, "workshop/", 9 ) )
	{
		V_strncat( root, "/workshop", sizeof( root ) );
		key += 9;
	}
	if ( !key[0] || key[0] == '.' || strpbrk( key, "/\\:" ) )
		return false;

	V_ComposeFileName( root, key, path, size );
	return true;
}

#endif
