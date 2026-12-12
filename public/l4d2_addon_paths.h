#ifndef L4D2_ADDON_PATHS_H
#define L4D2_ADDON_PATHS_H

#include <string.h>
#include "filesystem.h"
#include "tier1/strtools.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlvector.h"

#define L4D2_ADDON_PATH_ID "L4D2_ADDONS"
#define L4D2_ADDON_KEY_PREFIX "l4d2/"

inline bool IsL4D2AddonKey( const char *key )
{
	return key && !V_strnicmp( key, "l4d2", 4 ) && ( key[4] == '/' || key[4] == '\\' );
}

inline bool ResolveAddonPath( IFileSystem *fs, const char *modPath, const char *key, char *path, int size )
{
	if ( !fs || !key || !path || size <= 0 ) return false;
	char root[MAX_PATH] = {};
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
	if ( !V_strnicmp( key, "workshop", 8 ) && ( key[8] == '/' || key[8] == '\\' ) )
	{
		V_AppendSlash( root, sizeof( root ) );
		V_strncat( root, "workshop", sizeof( root ) );
		key += 9;
	}
	if ( !key[0] || key[0] == '.' || strpbrk( key, "/\\:" ) )
		return false;

	V_ComposeFileName( root, key, path, size );
	V_FixSlashes( path );
	V_FixDoubleSlashes( path );
	return true;
}

inline bool L4D2_ParseAddonInfo( KeyValues *info, const char *filename, CUtlVector<char> &bytes )
{
	int size = bytes.Count() - 1;
	if ( size <= 0 )
		return false;

	const unsigned char *raw = reinterpret_cast<const unsigned char *>( bytes.Base() );
	CUtlVector<char> text;
	if ( size >= 2 && ( ( raw[0] == 0xFF && raw[1] == 0xFE ) ||
	                  ( raw[0] == 0xFE && raw[1] == 0xFF ) ) )
	{
		if ( size & 1 )
			return false;
		const bool littleEndian = raw[0] == 0xFF;
		CUtlVector<wchar_t> wide;
		for ( int i = 2; i < size; i += 2 )
		{
			const unsigned int unit = littleEndian ? raw[i] | (raw[i+1] << 8) :
			                                         (raw[i] << 8) | raw[i+1];
			if ( !unit )
			{
				for ( int j = i; j < size; ++j )
					if ( raw[j] )
						return false;
				break;
			}
			wide.AddToTail( static_cast<wchar_t>( unit ) );
		}
		wide.AddToTail( 0 );
		const int utf8Size = V_UnicodeToUTF8( wide.Base(), NULL, 0 );
		if ( utf8Size <= 1 )
			return false;
		text.SetCount( utf8Size + 1 );
		V_UnicodeToUTF8( wide.Base(), text.Base(), utf8Size );
		text[utf8Size] = 0;
		size = V_strlen( text.Base() );
	}
	else
	{
		int start = 0;
		if ( size >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF )
			start = 3;
		while ( size > start && !raw[size-1] )
			--size;
		if ( size <= start || memchr( raw + start, 0, size - start ) )
			return false;
		size -= start;
		text.SetCount( size + 1 );
		memcpy( text.Base(), raw + start, size );
		text[size] = 0;
	}

	    int depth = 0;
    bool wantValue[64] = {};
    bool rootSeen = false, rootClosed = false, rootName = false;
    for ( int i = 0; i < size; )
    {
        if ( V_isspace( text[i] ) ) { ++i; continue; }
        if ( text[i] == '/' && i + 1 < size && text[i+1] == '/' )
        {
            while ( i < size && text[i] != '\n' && text[i] != '\r' ) ++i;
            continue;
        }
        if ( rootClosed ) return false;
        if ( text[i] == '{' )
        {
            if ( depth == 0 )
            {
                if ( !rootName || rootSeen ) return false;
                rootSeen = true;
            }
            else
            {
                if ( !wantValue[depth-1] ) return false;
                wantValue[depth-1] = false;
            }
            if ( depth >= ARRAYSIZE( wantValue ) ) return false;
            wantValue[depth++] = false;
            ++i;
            continue;
        }
        if ( text[i] == '}' )
        {
            if ( depth == 0 || wantValue[depth-1] ) return false;
            if ( --depth == 0 ) rootClosed = true;
            ++i;
            continue;
        }
        const bool quoted = text[i] == '"';
        int start = i;
        if ( quoted )
        {
            start = ++i;
            while ( i < size && text[i] != '"' ) ++i;
            if ( i == size ) return false;
        }
        else
        {
            while ( i < size && !V_isspace( text[i] ) && text[i] != '{' &&
                    text[i] != '}' && text[i] != '"' ) ++i;
        }
        const int length = i - start;
        if ( quoted ) ++i;
        if ( !depth )
        {
            if ( rootName || length != 9 || V_strnicmp( text.Base() + start, "AddonInfo", 9 ) )
                return false;
            rootName = true;
            continue;
        }
        if ( !wantValue[depth-1] && !quoted && length > 2 && text[start] == '[' && text[start+length-1] == ']' )
            continue;
        if ( !wantValue[depth-1] && ( !length || text[start] == '#' ) ) return false;
        wantValue[depth-1] = !wantValue[depth-1];
    }
    if ( !rootSeen || depth > 1 || ( depth == 1 && wantValue[0] ) ) return false;
    if ( depth == 1 )
    {
        text.EnsureCount( size + 4 );
        text[size++] = '\n';
        text[size++] = '}';
        text[size++] = '\n';
        text[size] = 0;
    }

// Pass a bounded text buffer so KeyValues does not probe a short C string
	// for a BOM or stop at a premature NUL. Never resolve #include from disk.
	CUtlBuffer buffer( text.Base(), size, CUtlBuffer::READ_ONLY | CUtlBuffer::TEXT_BUFFER );
	return info->LoadFromBuffer( filename, buffer ) &&
	       !V_stricmp( info->GetName(), "AddonInfo" ) &&
	       info->GetFirstValue() && !info->GetNextKey();
}


#endif
