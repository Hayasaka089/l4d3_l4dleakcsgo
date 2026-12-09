#ifndef MAP_ENVIRONMENT_SHARED_H
#define MAP_ENVIRONMENT_SHARED_H

namespace MapEnvironment
{
enum Preset
{
	Default = 0,
	Random,
	Day,
	Noon,
	Night,
	Rain,
	Dawn,
	Afternoon,
	Sunset,
	Dusk,
	PresetLimit
};

enum
{
	PresetCount = PresetLimit - Day,
	AllPresets = ( 1 << PresetCount ) - 1,
	ClearPresets = AllPresets & ~( 1 << ( Rain - Day ) )
};

inline int PresetBit( int preset )
{
	return preset >= Day && preset < PresetLimit ? 1 << ( preset - Day ) : 0;
}

inline bool CanSelect( int mask, int preset )
{
	return mask && ( preset == Default || preset == Random || ( mask & PresetBit( preset ) ) );
}

inline bool IsSkyName( const char *name )
{
	if ( !name || !*name )
		return false;
	int length = 0;
	for ( const char *p = name; *p; ++p )
	{
		const char c = *p;
		if ( ++length > 127 || !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
		     ( c >= '0' && c <= '9' ) || c == '_' || c == '-' ) )
			return false;
	}
	return true;
}
}

#endif
