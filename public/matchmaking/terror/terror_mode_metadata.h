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
	if ( original != FILESYSTEM_INVALID_HANDLE )
	{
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
	// Native rules must remain discoverable even with an older mounted catalog.
	if ( !catalog->FindKey( "survivorsvssurvivors" ) )
	{
		KeyValues *mode = catalog->FindKey( "survivorsvssurvivors", true );
		mode->SetString( "base", "survivorsvssurvivors" );
		mode->SetInt( "maxplayers", 8 );
		mode->SetInt( "singlechapter", 1 );
		mode->SetInt( "playercontrolledzombies", 0 );
		mode->SetInt( "hasdifficulty", 0 );
		mode->SetInt( "convar/sv_alltalk", 0 );
		mode->SetInt( "convar/survivor_allow_sprint", 1 );
		mode->SetFloat( "convar/survivor_sprint_multiplier", 1.35f );
		mode->SetInt( "convar/survivor_allow_dragincap", 1 );
		mode->SetInt( "convar/survivor_drag_type", 2 );
		mode->SetInt( "convar/survivor_drag_continuous_fire", 1 );
		mode->SetInt( "convar/svs_friendly_fire", 0 );
		mode->SetInt( "convar/svs_team_lives", 15 );
		mode->SetFloat( "convar/svs_respawn_delay", 8.0f );
		mode->SetFloat( "convar/svs_round_restart_delay", 8.0f );
		mode->SetInt( "convar/survivor_can_be_incapacitated", 1 );
		mode->SetFloat( "convar/molotov_direct_impact_damage", 400.0f );
		mode->SetFloat( "convar/inferno_damage", 40.0f );
		mode->SetFloat( "convar/pipe_bomb_timer_duration", 1.5f );
		mode->SetFloat( "convar/pipe_bomb_damage", 200.0f );
		mode->SetFloat( "convar/pipe_bomb_radius", 300.0f );
		mode->SetFloat( "convar/pipe_bomb_initial_beep_interval", 0.25f );
		mode->SetFloat( "convar/pipe_bomb_beep_interval_delta", 0.025f );
		mode->SetFloat( "convar/pipe_bomb_beep_min_interval", 0.1f );
		mode->SetFloat( "convar/vomitjar_radius", 110.0f );
		mode->SetFloat( "convar/vomitjar_radius_survivors", 110.0f );
		mode->SetInt( "convar/vomitjar_survivor_friendly_fire", 0 );
		mode->SetFloat( "convar/vomitjar_duration_survivor", 5.0f );
		mode->SetFloat( "convar/z_vomit_fade_start", 5.0f );
		mode->SetFloat( "convar/z_vomit_fade_duration", 5.0f );
		mode->SetInt( "convar/director_no_mobs", 1 );
		mode->SetInt( "convar/director_no_specials", 1 );
		mode->SetInt( "convar/director_no_bosses", 1 );
		mode->SetInt( "convar/z_common_limit", 0 );
		mode->SetFloat( "convar/z_wandering_density", 0.0f );
		mode->SetInt( "convar/z_max_player_zombies", 4 );
		mode->SetInt( "convar/z_smoker_limit", 1 );
		mode->SetInt( "convar/z_boomer_limit", 1 );
		mode->SetInt( "convar/z_hunter_limit", 1 );
		mode->SetInt( "convar/z_spitter_limit", 1 );
		mode->SetInt( "convar/z_jockey_limit", 1 );
		mode->SetInt( "convar/z_charger_limit", 1 );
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
