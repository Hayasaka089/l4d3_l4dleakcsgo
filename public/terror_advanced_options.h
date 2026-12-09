#ifndef TERROR_ADVANCED_OPTIONS_H
#define TERROR_ADVANCED_OPTIONS_H
#include "tier1/convar.h"
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"
#include "matchmaking/terror/mm_title_gamesettingsmgr.h"
namespace TerrorAdvanced
{
struct AdvancedOption
{
	const char *name;
	const char *key;
	int initial;
	int maximum;
};
const AdvancedOption options[] = { { "SurvivorRagdolls", "survivor_ragdolls", 0, 1 },
                                   { "SurvivorSwim", "survivor_can_swin", 0, 1 },
                                   { "InfectedSwim", "z_can_swim", 0, 1 },
                                   { "CSSWeapons", "css_weapons", 1, 1 },
                                   { "FriendlyFire", "friendly_fire", 1, 4 },
                                   { "SurvivorSet", "survivor_set", 0, 3 },
                                   { "FillBots", "fill_bots", 1, 1 },
                                   { "PassThrowables", "pass_throwables", 0, 1 },
                                   { "AllowIncap", "allow_incap", 1, 1 },
                                   { "AllowCrawling", "allow_crawling", 0, 1 },
                                   { "AllowLedge", "allow_ledge", 1, 1 },
                                   { "LowHealthSlow", "low_health_slow", 1, 1 },
                                   { "AllowRescue", "allow_rescue", 1, 1 },
                                   { "PermanentDeath", "permanent_death", 0, 1 },
                                   { "VomitTeammates", "vomit_teammates", 0, 1 },
                                   { "ProximityVoice", "proximity_voice", 0, 2 },
                                   { "VoiceMouth", "voice_mouth", 0, 1 },
                                   { "SurvivorHitgroups", "survivor_hitgroups", 0, 1 },
                                   { "MagazineAmmo", "magazine_ammo", 0, 1 },
                                   { "RealisticInjuries", "realistic_injuries", 0, 1 },
                                   { "CampaignSlots", "campaign_slots", 0, 8 },
                                   { "TeamSlots", "team_slots", 0, 4 },
                                   { "Mods", "mods", 0, 2 },
                                   { "ThirdPersonShoulder", "thirdperson_shoulder", 0, 1 },
                                   { "RealisticRagdolls", "realistic_ragdolls", 0, 1 },
                                   { "PlayerVotes", "player_votes", 1, 1 },
                                   { "KickVotes", "kick_votes", 1, 1 },
                                   { "WeaponRecoil", "weapon_recoil", 0, 1 },
                                   { "CinematicCamera", "cinematic_camera", 0, 1 },
                                   { "Environment", "environment", 0, 9 },
                                   { "ActiveRagdoll", "active_ragdoll", 0, 1 },
                                   { "VoteCalls", "vote_calls", 1, 3 }, // Selection index: one through four calls.
                                   { "GlobalVotes", "global_votes", 0, 1 },
                                   { "SpectatorVotes", "spectator_votes", 0, 1 },
                                   { "ImprovedVotes", "improved_votes", 1, 1 },
                                   { "AllMeleeWeapons", "all_melee_weapons", 0, 1 },
                                   { "AntiCheatz", "anticheatz", 0, 1 } };
// Preferences are private archived client ConVars, never host lobby settings.
inline bool IsModified( KeyValues *settings )
{
	if ( !settings )
		return false;
	for ( int i = 0; i < ARRAYSIZE( options ); ++i )
	{
		char key[128];
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", options[i].key );
		if ( settings->GetInt( key, options[i].initial ) == options[i].initial )
			continue;
		if ( !Q_stricmp( options[i].key, "campaign_slots" ) || !Q_stricmp( options[i].key, "team_slots" ) )
		{
			const bool campaign =
			    TerrorModeSupportsExtraSurvivors( settings->GetString( "game/mode", "coop" ) );
			if ( ( !Q_stricmp( options[i].key, "campaign_slots" ) && !campaign ) ||
			     ( !Q_stricmp( options[i].key, "team_slots" ) && campaign ) )
				continue;
		}
		return true;
	}
	return false;
}

inline bool Matches( KeyValues *details )
{
	ConVarRef vanilla( "ui_public_lobby_filter_advanced_vanilla", true );
	const bool vanillaOnly = vanilla.IsValid() && vanilla.GetInt() == 0;
	if ( vanillaOnly && ( !details || !details->GetInt( "game/missioninfo/builtin" ) ||
	                     !*details->GetString( "game/mode" ) ) )
		return false;
	for ( int i = 0; i < ARRAYSIZE( options ); ++i )
	{
		char name[128], key[128];
		Q_snprintf( name, sizeof( name ), "ui_public_lobby_filter_advanced_%s", options[i].key );
		ConVarRef preference( name, true );
		const int required = vanillaOnly ? options[i].initial :
		                     ( preference.IsValid() ? preference.GetInt() : -1 );
		if ( required < 0 || required > options[i].maximum )
			continue;
		if ( !Q_stricmp( options[i].key, "campaign_slots" ) || !Q_stricmp( options[i].key, "team_slots" ) )
		{
			const char *mode = details ? details->GetString( "game/mode", "" ) : "";
			if ( !*mode )
				return false;
			const bool campaign = TerrorModeSupportsExtraSurvivors( mode );
			if ( ( !Q_stricmp( options[i].key, "campaign_slots" ) && !campaign ) ||
			     ( !Q_stricmp( options[i].key, "team_slots" ) && campaign ) )
				continue;
		}
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", options[i].key );
		// Missing metadata is unknown, even if the option's default happens to match.
		const char *value = details ? details->GetString( key, "" ) : "";
		if ( !*value )
			return false;
		for ( const char *p = value; *p; ++p )
			if ( *p < '0' || *p > '9' )
				return false;
		// Dedicated rules publish effective counts; lobbies may retain Default
		// (zero). Compare their meaning for this mode, rather than their encoding.
		if ( !Q_stricmp( options[i].key, "campaign_slots" ) || !Q_stricmp( options[i].key, "team_slots" ) )
		{
			KeyValues *wanted = details->MakeCopy();
			wanted->SetInt( key, required );
			const int expected = GetTerrorConfiguredSurvivorLimit( wanted );
			wanted->deleteThis();
			if ( GetTerrorConfiguredSurvivorLimit( details ) != expected )
				return false;
			continue;
		}
		if ( details->GetInt( key, -2 ) != required )
			return false;
	}
	return true;
}
}
#endif
