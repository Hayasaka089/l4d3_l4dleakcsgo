#ifndef TERROR_MODE_METADATA_H
#define TERROR_MODE_METADATA_H

#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "tier1/fmtstr.h"
#include "tier1/strtools.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlstring.h"

inline bool IsTerrorModeName( const char *name )
{
	if ( !name || !*name )
		return false;
	for ( const char *c = name; *c; ++c )
		if ( !( ( *c >= 'a' && *c <= 'z' ) || ( *c >= 'A' && *c <= 'Z' ) ||
		        ( *c >= '0' && *c <= '9' ) || *c == '_' ) )
			return false;
	return true;
}

inline const char *GetTerrorCanonicalModeName( const char *name )
{
	if ( !Q_stricmp( name, "realismversus" ) )
		return "mutation12";
	if ( !Q_stricmp( name, "versussurvival" ) )
		return "mutation15";
	return name;
}

inline void LoadTerrorModeCatalog( IFileSystem *fs, KeyValues *catalog )
{
	if ( !fs )
		return;
	const char *path = "scripts/gamemodes.txt";
	catalog->LoadFromFile( fs, path, "GAME" );

	// Workshop may supply a partial catalog. Missing entries still come from
	// the game's next search layer, including L4D2's official update pack.
	FileHandle_t original = fs->OpenEx( path, "rb", FSOPEN_SKIP_HEAD_VPK, "GAME" );
	if ( original == FILESYSTEM_INVALID_HANDLE )
		return;
	CUtlBuffer text( 0, 0, CUtlBuffer::TEXT_BUFFER );
	const bool loaded = fs->ReadToBuffer( original, text );
	fs->Close( original );
	if ( loaded )
	{
		text.PutChar( 0 );
		KeyValues base( "GameModes" );
		if ( base.LoadFromBuffer( path, static_cast<const char *>( text.Base() ), fs, "GAME" ) )
			catalog->MergeResourceBase( &base );
	}
}

inline KeyValues *LoadTerrorModeDefinition( IFileSystem *fs, KeyValues *catalog, const char *name )
{
	if ( !IsTerrorModeName( name ) )
		return NULL;
	KeyValues *stock = catalog ? catalog->FindKey( name ) : NULL;
	if ( !stock && catalog )
		stock = catalog->FindKey( GetTerrorCanonicalModeName( name ) );
	KeyValues *mode = new KeyValues( name );
	if ( fs && mode->LoadFromFile( fs, CFmtStr( "modes/%s.txt", name ), "GAME" ) )
	{
		if ( stock )
			mode->MergeResourceBase( stock );
		mode->SetName( name );
		return mode;
	}
	mode->deleteThis();
	return stock ? stock->MakeCopy() : NULL;
}

// GameTypes has numeric slots for the five base modes. Resolve authored
// inheritance for that compatibility interface without changing the actual
// mutation name used by the Director and VScript.
inline const char *ResolveTerrorGameTypesBase( IFileSystem *fs, KeyValues *catalog, const char *name )
{
	static const char *const bases[] = { "coop", "versus", "survival", "scavenge", "realism" };
	if ( !IsTerrorModeName( name ) )
		return NULL;
	CUtlString current = name;
	for ( int depth = 0; depth < 16 && IsTerrorModeName( current.Get() ); ++depth )
	{
		for ( int i = 0; i < 5; ++i )
			if ( !Q_stricmp( current.Get(), bases[i] ) )
				return bases[i];
		KeyValues::AutoDelete definition( LoadTerrorModeDefinition( fs, catalog, current.Get() ) );
		KeyValues *mode = definition;
		if ( !mode )
			return NULL;
		const char *base = mode->GetString( "base", "coop" );
		if ( !*base || !Q_stricmp( base, current.Get() ) )
			return NULL;
		current = base;
	}
	return NULL;
}

#endif
