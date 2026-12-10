#ifndef TERROR_SERVER_RULES_H
#define TERROR_SERVER_RULES_H
#include "terror_advanced_options.h"
namespace TerrorAdvanced
{
// Keep this order identical to options[]. The engine publishes the snapshot
// as Steam server metadata.
inline int ServerValue( int index )
{
	static const char *variables[] = { "survivor_use_ragdoll_corpse",
	                                   "survivor_can_swin",
	                                   "z_can_swim",
	                                   "director_allow_cs_weapons",
	                                   "survivor_friendly_fire_mode",
	                                   "survivor_set_override",
	                                   "director_no_survivor_bots",
	                                   "survivor_can_pass_throwers",
	                                   "survivor_can_be_incapacitated",
	                                   "survivor_allow_crawling",
	                                   "survivor_can_hang",
	                                   "survivor_limp_enabled",
	                                   "sv_rescue_disabled",
	                                   "survivor_permanent_death",
	                                   "vomitjar_radius_survivors",
	                                   "sv_voice_proximity",
	                                   "survivor_voice_mouth",
	                                   "survivor_hitgroup_damage",
	                                   "ammo_magazine_system",
	                                   "survivor_realistic_injuries",
	                                   "survivor_limit",
	                                   "survivor_limit",
	                                   "sv_addonconfig_override",
	                                   "sv_thirdpersonshoulder",
	                                   "survivor_use_realistic_ragdolls",
	                                   "sv_allow_votes",
	                                   "sv_vote_issue_kick_allowed",
	                                   "sv_weapon_recoil",
	                                   "director_cinematic_camera",
	                                   "sv_environment_preset",
	                                   "survivor_active_ragdoll",
	                                   "sv_vote_calls_before_cooldown",
	                                   "sv_vote_global",
	                                   "sv_vote_count_spectator_votes",
	                                   "sv_vote_improved",
	                                   "director_allow_all_melee_weapons",
                                   "sv_anticheatz" };
	COMPILE_TIME_ASSERT( ARRAYSIZE( variables ) == ARRAYSIZE( options ) );
	// The mouth animation option is a client preference, not a server rule.
	if ( index == 16 )
		return -1;
	// Reuse the native independent bot controls rather than a duplicate rule.
	if ( index == 6 )
	{
		ConVarRef survivors( "director_no_survivor_bots", true );
		ConVarRef infected( "director_allow_infected_bots", true );
		if ( !survivors.IsValid() || !infected.IsValid() )
			return -1;
		return !survivors.GetBool() && infected.GetBool();
	}
	ConVarRef value( variables[index], true );
	if ( !value.IsValid() )
		return -1; // Unknown must never masquerade as a default.
	int result = value.GetInt();
	if ( index == 12 )
		result = !value.GetBool();
	if ( index == 14 )
		result = value.GetFloat() > 0.0f;
	if ( index == 22 )
		result += 1;
	if ( index == 31 )
		result -= 1; // The menu stores the zero-based selection.
	if ( index == 4 )
	{
		ConVarRef master( "mp_friendlyfire", true );
		if ( master.IsValid() && !master.GetBool() )
			result = 0;
	}
	return result >= 0 && result <= options[index].maximum ? result : -1;
}

inline bool DecodeServerRules( const char *text, KeyValues *details )
{
	// Version 2 is append-only. Older snapshots omit newer trailing rules.
	if ( !text )
		return false;
	const int count = Q_strlen( text ) - 2;
	if ( count < 24 || count > ARRAYSIZE( options ) || text[0] != '2' || text[1] != ':' )
		return false;
	for ( int i = 0; i < count; ++i )
		if ( text[i + 2] != '-' && ( text[i + 2] < '0' || text[i + 2] > '0' + options[i].maximum ) )
			return false;
	for ( int i = 0; i < count; ++i )
	{
		char key[128];
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", options[i].key );
		const char value = text[i + 2];
		if ( value != '-' && ( value < '0' || value > '0' + options[i].maximum ) )
			return false;
		if ( value != '-' )
			details->SetInt( key, value - '0' );
	}
	return true;
}
}
#endif
