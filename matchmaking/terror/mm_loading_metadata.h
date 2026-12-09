#include <string.h>
#pragma once
#include "tier1/strtools.h"
#include "tier1/KeyValues.h"

inline int GetTerrorMissionSurvivorSet( KeyValues *mission )
{
	if ( !mission )
		return 2;
	if ( mission->FindKey( "survivor_set" ) )
	{
		const int cast = mission->GetInt( "survivor_set" );
		return cast >= 1 && cast <= 3 ? cast : 2;
	}
	const char *order = mission->GetString( "poster/character_order" );
	const char *names[] = { "namvet", "teengirl", "biker", "manager" };
	for ( int i = 0; i < 4; ++i )
		if ( Q_stristr( order, names[i] ) )
			return 1;
	return mission->GetInt( "poster/l4d2_names", 1 ) ? 2 : 1;
}

// An invalid or incomplete poster order uses the natural survivor order.
inline void GetTerrorPosterCharacterOrder( const char *text, int order[4] )
{
	for ( int i = 0; i < 4; ++i )
		order[i] = i;
	if ( !text || !*text )
		return;
	const char *names[4][3] = { { "gambler", "namvet", "yusuke" },
	                            { "producer", "teengirl", "sara" },
	                            { "coach", "biker", "haruka" },
	                            { "mechanic", "manager", "blake" } };
	int parsed[4], count = 0;
	bool used[4] = { false, false, false, false };
	const char *cursor = text;
	while ( *cursor )
	{
		if ( count == 4 )
			return;
		const char *end = strchr( cursor, ';' );
		if ( !end )
			end = cursor + Q_strlen( cursor );
		int match = -1;
		for ( int i = 0; i < 4; ++i )
			for ( int alias = 0; alias < 3; ++alias )
				if ( end - cursor == Q_strlen( names[i][alias] ) &&
				     !Q_strnicmp( cursor, names[i][alias], end - cursor ) )
					match = i;
		if ( match < 0 || used[match] )
			return;
		parsed[count++] = match;
		used[match] = true;
		cursor = *end ? end + 1 : end;
	}
	if ( count == 4 )
		for ( int i = 0; i < 4; ++i )
			order[i] = parsed[i];
}


// Character slots retain a player's choice when switching campaign casts.
inline const char *GetTerrorAvatarForSurvivorSet( const char *avatar, int survivorSet, bool mixedCast = false )
{
	const char *casts[2][4] = { { "gambler", "producer", "coach", "mechanic" },
	                            { "namvet", "teengirl", "biker", "manager" } };
	if ( !avatar || !*avatar )
		return "random";
	if ( mixedCast )
		return avatar;
	for ( int slot = 0; slot < 4; ++slot )
		if ( !Q_stricmp( avatar, casts[0][slot] ) || !Q_stricmp( avatar, casts[1][slot] ) )
			return casts[survivorSet == 1 ? 1 : 0][slot];
	return avatar;
}

// Lobby override takes precedence; zero delegates to the selected campaign.
inline int GetTerrorSelectedSurvivorSet( KeyValues *settings, int campaignSet )
{
	const int overrideSet = settings ? settings->GetInt( "game/advanced/survivor_set", 0 ) : 0;
	if ( overrideSet >= 1 && overrideSet <= 3 )
		return overrideSet;
	return campaignSet >= 1 && campaignSet <= 3 ? campaignSet : 2;
}
