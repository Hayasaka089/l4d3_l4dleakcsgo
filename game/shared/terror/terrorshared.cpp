// TerrorShared.cpp
// Data types and declarations for survival horror game
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "filesystem.h"
#include "keyvalues.h"
#include "physics_shared.h"
#include "vphysics_interface.h"
#include "terrorshared.h"
#include "vphysics/friction.h"
#ifdef GAME_DLL
#include "te_effect_dispatch.h"
#include "recipientfilter.h"
#endif
#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
	#include <vgui/ilocalize.h>
	#include "fmtstr.h"
#else
	#include "terrorplayer.h"
	#include "zombiebot/infected/infected.h"
	#include "nextbot.h"
	#include "props.h"
	#include "util.h"
#endif

#include "terrorgamerules.h"

#include <ctype.h>

#include "terrorgamerules.h"

#include "weapons/terrorweapon.h"
#include "weapons/terrorgun.h"
#include "terrorammodef.h"

#include "weapons/meleeweaponinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar z_infected_damage_cutouts( "z_infected_damage_cutouts", "1", FCVAR_REPLICATED | FCVAR_RELEASE );
ConVar z_infected_tinting( "z_infected_tinting", "1", FCVAR_REPLICATED | FCVAR_RELEASE );

// Convars used to control Realism mode
ConVar sv_disable_glow_survivors( "sv_disable_glow_survivors", "0", FCVAR_REPLICATED | FCVAR_RELEASE, "Disable glows around Survivors." );
ConVar sv_disable_glow_faritems( "sv_disable_glow_faritems", "0", FCVAR_REPLICATED | FCVAR_RELEASE, "Disable glows around items that are too far away to pickup." );
#ifdef GAME_DLL
ConVar sv_gameinstructor_disable( "sv_gameinstructor_disable", "0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY, "Force all clients to disable their game instructors." );
#endif

ConVar z_gun_swing_vs_cooldown( "z_gun_swing_vs_cooldown", "1.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_min_penalty( "z_gun_swing_vs_min_penalty", "3", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_max_penalty( "z_gun_swing_vs_max_penalty", "6", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_amt_penalty( "z_gun_swing_vs_amt_penalty", "1.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_restore_time( "z_gun_swing_vs_restore_time", "4.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

ConVar z_gun_swing_coop_min_penalty( "z_gun_swing_coop_min_penalty", "5", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_coop_max_penalty( "z_gun_swing_coop_max_penalty", "8", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

bool IsASurvivorTeam( int iTeam )
{
	return ( iTeam == TEAM_SURVIVOR || iTeam == TEAM_L4D1_SURVIVOR ||
		( iTeam == TEAM_SURVIVOR2 && CTerrorGameRules::IsSurvivorsVsSurvivorsMode() ) );
}

bool IsInfectedTargetTeam( int team )
{
 return team == TEAM_SURVIVOR ||
  ( team == TEAM_SURVIVOR2 && CTerrorGameRules::IsSurvivorsVsSurvivorsMode() );
}

bool AreOpposingSurvivorTeams( int firstTeam, int secondTeam )
{
	return CTerrorGameRules::IsSurvivorsVsSurvivorsMode() &&
		( ( firstTeam == TEAM_SURVIVOR1 && secondTeam == TEAM_SURVIVOR2 ) ||
		  ( firstTeam == TEAM_SURVIVOR2 && secondTeam == TEAM_SURVIVOR1 ) );
}

//----------------------------------------------------------------------------------------------------
sFallenAttachment gFallenAttachmentInfo[MAX_FALLEN_ITEMS] =
{
	{
		"models/w_models/weapons/w_eq_molotov.mdl",
		"models/infected/cim_fallen_survivor_pocket02.mdl",
		"molotov",
		WEAPON_MOLOTOV
	},
	{
		"models/w_models/Weapons/w_eq_pipebomb.mdl",
		"models/infected/cim_fallen_survivor_pocket01.mdl",
		"pipebomb",
		WEAPON_PIPE_BOMB
	},
	{
		"models/w_models/Weapons/w_eq_painpills.mdl",
		"models/infected/cim_fallen_survivor_pocket03.mdl",
		"pills",
		WEAPON_PAIN_PILLS
	},
	{
		"models/w_models/Weapons/w_eq_medkit.mdl",
		"",
		"medkit",
		WEAPON_FIRST_AID_KIT
	}
};

sFallenAttachment gCEDAGuyAttachmentInfo[MAX_CEDAGUY_ITEMS] =
{
	{
		"models/w_models/Weapons/w_eq_bile_flask.mdl",
		"",
		"grenade",
		WEAPON_VOMITJAR
	}
};

sFallenAttachment gRiotControlAttachmentInfo[MAX_RIOT_CONTROL_ITEMS] =
{
	{
		"models/weapons/melee/w_tonfa.mdl",
		"",
		"baton",
		WEAPON_MELEE
	}
};

//----------------------------------------------------------------------------------------------------
static const char *sDifficultyStrings[ DIFFICULTY_MAX ] =
{
	"Easy",
	"Normal",
	"Hard",
	"Impossible",
	"Apocalypse"
};

//----------------------------------------------------------------------------------------------------
const char *GetDifficultyDisplayString( DifficultyType difficulty )
{
	switch ( difficulty )
	{
	case DIFFICULTY_EASY:
		return "#L4D_DifficultyEasy";
	case DIFFICULTY_NORMAL:
		return "#L4D_DifficultyNormal";
	case DIFFICULTY_HARD:
		return "#L4D_DifficultyHard";
	case DIFFICULTY_IMPOSSIBLE:
		return "#L4D_DifficultyImpossible";
	case DIFFICULTY_APOCALYPSE:
		return "#L4D_DifficultyApocalypse";
	}

	return "Unknown";
}

//----------------------------------------------------------------------------------------------------
const char *GetDifficultyString( DifficultyType difficulty )
{
	if ( difficulty >= 0 && difficulty < DIFFICULTY_MAX )
	{
		return sDifficultyStrings[ difficulty ];
	}

	return "Unknown";
}

//----------------------------------------------------------------------------------------------------
DifficultyType GetDifficultyFromString( const char *s )
{
	for ( int i = 0; i < DIFFICULTY_MAX; ++i )
	{
		if ( s && !Q_stricmp( s, sDifficultyStrings[i] ) )
		{
			return static_cast< DifficultyType >( i );
		}
	}

	return DIFFICULTY_NORMAL;
}

//----------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
static DifficultyType s_difficulty = DIFFICULTY_NORMAL;
static void DifficultyChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );

	const char *pNewValue = c.GetString();
	DifficultyType newDifficulty = GetDifficultyFromString( pNewValue );
	DifficultyType oldDifficulty = s_difficulty;

	// Slam to normal if not configurable
	if ( newDifficulty != DIFFICULTY_NORMAL && !CTerrorGameRules::HasConfigurableDifficultySetting() )
	{
		newDifficulty = DIFFICULTY_NORMAL;
	}
	
	if ( newDifficulty == oldDifficulty )
	{
		// Canonicalize unknown names and reset unsupported difficulty settings.
		if ( Q_strcmp( pNewValue, GetDifficultyString( newDifficulty ) ) )
			c.SetValue( GetDifficultyString( newDifficulty ) );
		return;
	}

	s_difficulty = newDifficulty;

	// Apply the difficulty default on a real difficulty transition. Console/scripts
	// can still override the general Witch quota until the next difficulty change.
	ConVarRef witchKillQuota( "z_witch_kill_quota", true );
	if ( witchKillQuota.IsValid() )
		witchKillQuota.SetValue( newDifficulty == DIFFICULTY_APOCALYPSE ? 2 : 1 );

	// Apply a difficulty profile to existing/general gameplay controls.
	// Leave ordinary difficulty transitions alone; restore defaults on leaving Apocalypse.
	if ( ( oldDifficulty == DIFFICULTY_APOCALYPSE ) != ( newDifficulty == DIFFICULTY_APOCALYPSE ) )
	{
		static const struct { const char *name; const char *apocalypseValue; } profile[] =
		{
			{ "z_pounce_damage_delay", "0.8" },
			{ "z_pounce_damage_interval", "0.45" },
			{ "z_jockey_ride_damage_interval", "0.85" },
			{ "tongue_choke_damage_interval", "0.85" },
			{ "z_charger_pound_dmg", "20" },
			{ "z_hit_from_behind_factor", "1" },
			{ "z_smoker_ledge_grab", "0" },
			{ "z_jockey_ledge_grab", "0" },
			{ "z_special_damage_scale", "1" },
			{ "spit_damage_scale", "1.2" },
			{ "spit_incap_damage_scale", "-1" },
			{ "spit_bot_damage_scale", "0.6" },
			{ "spit_scaling_min_scale", "0.45" },
			{ "survivor_melee_friendly_fire_factor", "0.2" },
			{ "tank_punch_instant_kill", "1" },
			{ "director_special_respawn_interval", "33.75" },
			{ "z_common_attack_damage_override", "24" },
			{ "director_pressure_min_interval_scale", "0.60" },
			{ "director_kit_spawn_chance", "0.25" },
			{ "director_medicine_density_scale", "0.45" },
			{ "director_ammo_density_scale", "0.5" },
			{ "z_common_run_speed_override", "225" },
		};
		for ( int i = 0; i < ARRAYSIZE( profile ); ++i )
		{
			ConVarRef setting( profile[i].name, true );
			if ( setting.IsValid() )
				setting.SetValue( newDifficulty == DIFFICULTY_APOCALYPSE ? profile[i].apocalypseValue : setting.GetDefault() );
		}
	}

	if ( gameeventmanager )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "difficulty_changed" );
		if ( event )
		{
			event->SetInt( "newDifficulty", newDifficulty );
			event->SetInt( "oldDifficulty", oldDifficulty );
			event->SetString( "strDifficulty", GetDifficultyString( newDifficulty ) );
			gameeventmanager->FireEvent( event );
		}
	}

	c.SetValue( GetDifficultyString( newDifficulty ) );
}
#endif // GAME_DLL

ConVar ZombieDifficulty( "z_difficulty", "Normal", FCVAR_REPLICATED | FCVAR_RELEASE, "Difficulty of the current game (Easy, Normal, Hard, Impossible, Apocalypse)", false, 0.0f, false, 0.0f
#ifdef GAME_DLL
						 , DifficultyChanged 
#endif // GAME_DLL
						 );

//----------------------------------------------------------------------------------------------------
DifficultyType GetDifficulty( void )
{
	const DifficultyType selected = GetSelectedDifficulty();
	return selected == DIFFICULTY_APOCALYPSE ? DIFFICULTY_IMPOSSIBLE : selected;
}

DifficultyType GetSelectedDifficulty( void )
{
#ifdef GAME_DLL
	return s_difficulty;
#else
	return GetDifficultyFromString( ZombieDifficulty.GetString() );
#endif
}

//----------------------------------------------------------------------------------------------------
const Vector& GetIncapacitatedMins( void )
{
	static Vector s_incapMins( -36, -36, 0 );
	return s_incapMins;
}


//----------------------------------------------------------------------------------------------------
const Vector& GetIncapacitatedMaxs( void )
{
	static Vector s_incapMaxs( 36, 36, 55 );
	return s_incapMaxs;
}


//----------------------------------------------------------------------------------------------------
const char *ZombieClassName( ZombieClassType zombieClass )
{
	static const char *classNames[NUM_ZOMBIE_CLASSES] =
	{
		ZOMBIE_NAME_NORMAL,
		ZOMBIE_NAME_SMOKER,
		ZOMBIE_NAME_BOOMER,
		ZOMBIE_NAME_HUNTER,
		ZOMBIE_NAME_SPITTER,
		ZOMBIE_NAME_JOCKEY,
		ZOMBIE_NAME_CHARGER,
		ZOMBIE_NAME_WITCH,
		ZOMBIE_NAME_TANK,
		"SIWI",
	};

	COMPILE_TIME_ASSERT( ARRAYSIZE(classNames) == NUM_ZOMBIE_CLASSES );

	if ( zombieClass < 0 || zombieClass >= NUM_ZOMBIE_CLASSES )
	{
		zombieClass = ZOMBIE_NORMAL;
	}

	return classNames[ zombieClass ];
}


//----------------------------------------------------------------------------------------------------
const char *ZombieClassLocalizedName( ZombieClassType zombieClass )
{
	switch( zombieClass )
	{
	case ZOMBIE_TANK:		return "#L4D_class_tank_name";
	case ZOMBIE_BOOMER:		return "#L4D_class_boomer_name";
	case ZOMBIE_SMOKER:		return "#L4D_class_smoker_name";
	case ZOMBIE_WITCH:		return "#L4D_class_witch_name";
	case ZOMBIE_HUNTER:		return "#L4D_class_hunter_name";
	case ZOMBIE_SPITTER:	return "#L4D_class_spitter_name";
	case ZOMBIE_JOCKEY:		return "#L4D_class_jockey_name";
	case ZOMBIE_CHARGER:	return "#L4D_class_charger_name";
	case ZOMBIE_SIWI:       return "SIWI";
	default:				return ZOMBIE_NAME_NORMAL;
	}
}


//----------------------------------------------------------------------------------------------------
ZombieClassType GetZombieClassFromName( const char *name )
{
	if ( !Q_stricmp( "Tank", name ) )
	{
		return ZOMBIE_TANK;
	}
	if ( !Q_stricmp( "Spitter", name ) )
	{
		return ZOMBIE_SPITTER;
	}
	if ( !Q_stricmp( "Hunter", name ) )
	{
		return ZOMBIE_HUNTER;
	}
	if ( !Q_stricmp( "Infected", name ) )
	{
		return ZOMBIE_NORMAL;
	}
	if ( !Q_stricmp( "Witch", name ) )
	{
		return ZOMBIE_WITCH;
	}
	if ( !Q_stricmp( "Boomer", name ) || !Q_stricmp( "Exploding", name ) )
	{
		return ZOMBIE_BOOMER;
	}
	if ( !Q_stricmp( "Smoker", name ) || !Q_stricmp( "Gas", name ) )
	{
		return ZOMBIE_SMOKER;
	}
	if ( !Q_stricmp( "Charger", name ) )
	{
		return ZOMBIE_CHARGER;
	}
	if ( !Q_stricmp( "Jockey", name ) )
	{
		return ZOMBIE_JOCKEY;
	}

	return NUM_ZOMBIE_CLASSES;
}


//--------------------------------------------------------------------------------------------------------
bool IsZombieClassHumanControlable( ZombieClassType zombieClass )
{
	switch( zombieClass )
	{
		case ZOMBIE_TANK:		return true;
		case ZOMBIE_BOOMER:		return true;
		case ZOMBIE_SMOKER:		return true;
		case ZOMBIE_HUNTER:		return true;
		case ZOMBIE_JOCKEY:		return true;
		case ZOMBIE_SPITTER:	return true;
		case ZOMBIE_CHARGER:	return true;
		case ZOMBIE_SIWI:       return true;
		default:				return false;
	}
}


//--------------------------------------------------------------------------------------------------------
// Whether playing L4D1 or L4D2 survivors, the the inner-workings of the code always use the
// L4D2 character, and only the visual representation of the models, skins, names, etc. are converted to
// the L4D1 characters.  It's up to the calling code to know which result it's looking for, the internal
// representation or the external representation. It's not necessary to know whether the input is internal
// or external, as long as you know which one the result should be.
//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType ConvertToInternalCharacter( SurvivorCharacterType iCharacter )
{
	if ( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
	{
		switch( iCharacter )
		{
			case SURVIVOR_NAMVET:		return SURVIVOR_GAMBLER;
			case SURVIVOR_TEENGIRL:		return SURVIVOR_PRODUCER;
			case SURVIVOR_MANAGER:		return SURVIVOR_COACH;
			case SURVIVOR_BIKER:		return SURVIVOR_MECHANIC;
		}
	}
	return iCharacter;
}

//--------------------------------------------------------------------------------------------------------
// See ConvertToInternalCharacter() comment above
//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType ConvertToExternalCharacter( SurvivorCharacterType iCharacter )
{
	if ( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
	{
		switch( iCharacter )
		{
		case SURVIVOR_GAMBLER:		return SURVIVOR_NAMVET;
		case SURVIVOR_PRODUCER:		return SURVIVOR_TEENGIRL;
		case SURVIVOR_COACH:		return SURVIVOR_MANAGER;
		case SURVIVOR_MECHANIC:		return SURVIVOR_BIKER;
		}
	}
	return iCharacter;
}


//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterLocalizedDisplayName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "#L4D360UI_Gambler";
	case SURVIVOR_PRODUCER:		return "#L4D360UI_Producer";
	case SURVIVOR_COACH:		return "#L4D360UI_Coach";
	case SURVIVOR_MECHANIC:		return "#L4D360UI_Mechanic";

	case SURVIVOR_NAMVET:		return "#L4D360UI_NamVet";
	case SURVIVOR_TEENGIRL:		return "#L4D360UI_TeenGirl";
	case SURVIVOR_BIKER:		return "#L4D360UI_Biker";
	case SURVIVOR_MANAGER:		return "#L4D360UI_Manager";

	default:					return "Survivor";
	}
}


//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterDisplayName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "Nick";
	case SURVIVOR_PRODUCER:		return "Rochelle";
	case SURVIVOR_COACH:		return "Coach";
	case SURVIVOR_MECHANIC:		return "Ellis";

	case SURVIVOR_NAMVET:		return "Bill";
	case SURVIVOR_TEENGIRL:		return "Zoey";
	case SURVIVOR_BIKER:		return "Francis";
	case SURVIVOR_MANAGER:		return "Louis";

	default:					return "Survivor";
	}
}

//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "Gambler";
	case SURVIVOR_PRODUCER:		return "Producer";
	case SURVIVOR_COACH:		return "Coach";
	case SURVIVOR_MECHANIC:		return "Mechanic";

	case SURVIVOR_NAMVET:		return "NamVet";
	case SURVIVOR_TEENGIRL:		return "TeenGirl";
	case SURVIVOR_BIKER:		return "Biker";
	case SURVIVOR_MANAGER:		return "Manager";

	default:					return "Unknown";
	}
}


//----------------------------------------------------------------------------------------------------
SurvivorCharacterType GetCharacterFromName( const char *name )
{
	if ( !Q_stricmp( "Coach", name ) )
	{
		return SURVIVOR_COACH;
	}
	if ( !Q_stricmp( "Mechanic", name ) || !Q_stricmp( "Ellis", name ) )
	{
		return SURVIVOR_MECHANIC;
	}
	if ( !Q_stricmp( "Gambler", name ) || !Q_stricmp( "Nick", name ) )
	{
		return SURVIVOR_GAMBLER;
	}
	if ( !Q_stricmp( "Producer", name ) || !Q_stricmp( "Rochelle", name ) )
	{
		return SURVIVOR_PRODUCER;
	}
	if ( !Q_stricmp( "NamVet", name ) || !Q_stricmp( "Bill", name ) )
	{
		return SURVIVOR_NAMVET;
	}
	if ( !Q_stricmp( "TeenGirl", name ) || !Q_stricmp( "Zoey", name ) || !Q_stricmp( "TeenAngst", name ) )
	{
		return SURVIVOR_TEENGIRL;
	}
	if ( !Q_stricmp( "Biker", name ) || !Q_stricmp( "Francis", name ) )
	{
		return SURVIVOR_BIKER;
	}
	if ( !Q_stricmp( "Manager", name ) || !Q_stricmp( "Louis", name ) )
	{
		return SURVIVOR_MANAGER;
	}
	
	return INVALID_SURVIVOR_CHARACTER;
}

float GetCharacterScale( SurvivorCharacterType survivorCharacter )
{
	switch ( ConvertToExternalCharacter( survivorCharacter ) )
	{
		case SURVIVOR_COACH:	return 1.05f;
		case SURVIVOR_PRODUCER: return 0.888f;
		case SURVIVOR_MECHANIC: return 0.955f;

		case SURVIVOR_TEENGIRL: return 0.888f;
	}

	return 1.0f;
}

//--------------------------------------------------------------------------------------------------------
const char *GetCharacterImage( SurvivorCharacterType iCharacter )
{		
	switch( ConvertToExternalCharacter( iCharacter ) )
	{
		case SURVIVOR_GAMBLER:		return "s_panel_gambler";
		case SURVIVOR_COACH:		return "s_panel_coach";
		case SURVIVOR_MECHANIC:		return "s_panel_mechanic";
		case SURVIVOR_PRODUCER:		return "s_panel_producer";

		case SURVIVOR_NAMVET:		return "s_panel_namvet";
		case SURVIVOR_TEENGIRL:		return "s_panel_teenangst";
		case SURVIVOR_BIKER:		return "s_panel_biker";
		case SURVIVOR_MANAGER:		return "s_panel_manager";
	}

	Assert( 0 );

	return "";
}

//--------------------------------------------------------------------------------------------------------
const char *GetCharacterIncapacitatedImage( SurvivorCharacterType iCharacter )
{
	switch( ConvertToExternalCharacter( iCharacter ) )
	{
		case SURVIVOR_GAMBLER:		return "s_panel_gambler_incap";
		case SURVIVOR_COACH:		return "s_panel_coach_incap";
		case SURVIVOR_MECHANIC:		return "s_panel_mechanic_incap";
		case SURVIVOR_PRODUCER:		return "s_panel_producer_incap";

		case SURVIVOR_NAMVET:		return "s_panel_namvet_incap";
		case SURVIVOR_TEENGIRL:		return "s_panel_teenangst_incap";
		case SURVIVOR_BIKER:		return "s_panel_biker_incap";
		case SURVIVOR_MANAGER:		return "s_panel_manager_incap";
	}

	Assert( 0 );

	return "";

}


//--------------------------------------------------------------------------------------------------------
Color g_ColorSurvivor( 138, 182, 220, 255 );
Color g_ColorZombie( 209, 21, 24, 255 );

#ifdef CLIENT_DLL
// Color iteration
static void ColorChangeCallback( IConVar *var, const char *oldString, float oldFloat )
{
	ConVarRef colorVar( var->GetName() );

	// Xbox compiler needs these to be in this explicit form
	// likely due to sscanf expecting word aligned boundaries
	int r, g, b;
	sscanf( colorVar.GetString(), "%d %d %d", &r, &g, &b );

	Color *color = &g_ColorSurvivor;
	if ( FStrEq( var->GetName(), "cl_color_zombie" ) )
	{
		color = &g_ColorZombie;
	}
	(*color)[0] = r;
	(*color)[1] = g;
	(*color)[2] = b;
}
static ConVar SurvivorColor( "cl_color_survivor", "138 182 220", FCVAR_RELEASE, "", ColorChangeCallback );
static ConVar ZombieColor( "cl_color_zombie", "209 199 151", FCVAR_RELEASE, "", ColorChangeCallback );
#endif

//--------------------------------------------------------------------------------------------------------
Color GetClientColor( CTerrorPlayer *player )
{
	if ( !player || !player->IsOnASurvivorTeam() )
	{
		return g_ColorZombie;
	}

	return g_ColorSurvivor;
}


//----------------------------------------------------------------------------------------------------
bool CTraceFilterNoIncapacitated::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( !CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
		return false;

	CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
	if ( !pEntity->IsPlayer() )
		return true;

	CTerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( !player || !player->IsOnASurvivorTeam() )
		return true;

	if ( player->IsIncapacitatedRevivable() )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTraceFilterSimpleListNoGhosts::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( CTraceFilterSimpleList::ShouldHitEntity( pHandleEntity, contentsMask ) )
	{
		CTerrorPlayer *player = ToTerrorPlayer( EntityFromEntityHandle( pHandleEntity ) );
		if ( player )
		{
			if ( player->IsGhost() )
				return false;
		}

		return true;
	}

	return false;
}


//----------------------------------------------------------------------------------------------------
const char *GetMissionName( void )
{
	static char missionName[MAX_MAP_NAME];

#ifdef CLIENT_DLL
	char mapName[MAX_MAP_NAME];
	V_FileBase( engine->GetLevelName(), mapName, sizeof(mapName) );
#else
	const char *mapName = STRING( gpGlobals->mapname );
#endif

	V_strncpy( missionName, mapName, sizeof(missionName) );
	int len = V_strlen( missionName );
	if ( len > 3 )
	{
		// Eat possible trailing char
		if ( V_isalpha( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}

		// Eat trailing digit
		if ( V_isdigit( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}
		else
		{
			Assert( false );
			V_strncpy( missionName, mapName, sizeof(missionName) );
			return missionName;
		}

		// Eat trailing digit
		if ( V_isdigit( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}
		else
		{
			Assert( false );
		}
	}

	return missionName;
}

//--------------------------------------------------------------------------------------------------------
const tokenset_t< SurvivorUpgradeType > s_upgradeNames[] =
{
	{ "INCENDIARY_AMMO", UPGRADE_WEAPON_INCENDIARY_AMMO },							
	{ "EXPLOSIVE_AMMO", UPGRADE_WEAPON_EXPLOSIVE_AMMO },											
	{ "LASER_SIGHT", UPGRADE_WEAPON_LASER_SIGHT },													
	//{ "AMMO_CAPACITY", UPGRADE_WEAPON_AMMO_CAPACITY },
	{ NULL, UPGRADE_NONE }
};

//--------------------------------------------------------------------------------------------------------
/**
 * Given an upgrade, return it as a printable string
 */
const char *UpgradeToString( SurvivorUpgradeType upgrade )
{
	return s_upgradeNames->GetNameByToken( upgrade );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Given a string, return the upgrade enum it describes
 */
SurvivorUpgradeType StringToUpgrade( const char *string )
{
	return s_upgradeNames->GetTokenI( string  );
}

#define MUTEX_AMMO	1

//---------------------------------------------------------
//---------------------------------------------------------

#ifdef GAME_DLL

//---------------------------------------------------------
bool CanHaveUpgradedAmmo( CTerrorWeapon *pWeapon )
{
	if( !pWeapon->UsesPrimaryAmmo() || !pWeapon->UsesClipsForAmmo1() )
	{
		return false;
	}

	return true;
}

//---------------------------------------------------------
bool CanHaveWeaponUpgrade( CTerrorWeapon *pWeapon )
{
	Assert( pWeapon->GetSlot() == WEAPON_SLOT_PRIMARY );
	Assert( pWeapon->UsesPrimaryAmmo() );

	return true;
}

//---------------------------------------------------------
void OnStartUpgradedAmmo( CTerrorWeapon *pWeapon, SurvivorUpgradeType upgrade )
{
	// Adding upgraded ammo passes checks that we use primary ammo in clips, in CanHaveUpgradedAmmo

	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();
	if ( !pOwner )
		return;

	// Different behavior for this gun as it has no reserve ammo.
	// Convert all existing ammo into upgraded and be done.
	if ( pWeapon->GetWeaponID() == WEAPON_RIFLE_M60 )
	{
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->Clip1() );
		return;
	}

	if( pWeapon->HasUpgrade( upgrade ) )
	{
		// This weapon already has this upgrade. Top off the clip with incendiary ammo.
		int nAmmoToAdd = pWeapon->Clip1() - pWeapon->GetUpgradedPrimaryAmmoCount();
		pOwner->GiveAmmo( nAmmoToAdd, pWeapon->GetPrimaryAmmoType(), true );
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->GetMaxClip1() );
	}
	else
	{
		// Save their regular ammo back into the ammo pool
		// do some extra work to let us give the player more than their 'max' ammo, like a reload does
		int iAmmoIndex = pWeapon->GetPrimaryAmmoType();
		int maxAmmo = GetAmmoDef()->MaxCarry( iAmmoIndex, pOwner ) + pWeapon->GetMaxClip1();
		int playerAmmo = pOwner->GetAmmoCount( iAmmoIndex ) + pWeapon->m_iClip1;
		pOwner->SetAmmoCount( MIN( maxAmmo, playerAmmo ), iAmmoIndex );

		// now fill up their clip for free with magic bullets
		pWeapon->m_iClip1 = pWeapon->GetMaxClip1();

		// Now mark this entire clip as incendiary ammo
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->GetMaxClip1() );
	}
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartIncendiaryAmmo( CTerrorWeapon *pWeapon )
{
	OnStartUpgradedAmmo( pWeapon, UPGRADE_WEAPON_INCENDIARY_AMMO );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartExplosiveAmmo( CTerrorWeapon *pWeapon )
{
	OnStartUpgradedAmmo( pWeapon, UPGRADE_WEAPON_EXPLOSIVE_AMMO );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnAmmoUpgradeRemoved( CTerrorWeapon *pWeapon )
{
	if ( pWeapon->GetWeaponID() == WEAPON_RIFLE_M60 )
	{
		pWeapon->m_iClip1 = pWeapon->GetUpgradedPrimaryAmmoCount();
		return;
	}

	pWeapon->m_iClip1 -= MAX( 0, pWeapon->GetUpgradedPrimaryAmmoCount() );		
	pWeapon->SetUpgradedPrimaryAmmoCount( 0 );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartLaserSight( CTerrorWeapon *pWeapon )
{
	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();
	if ( pOwner )
	{
		pOwner->EmitSound( "Player.LaserOn" );
	}
}

// The strings are loaded from left4dead2_english.txt. Look for "Upgrade strings"
// If you add upgrades here, make sure you add the corresponding strings in the left4dead2_english.txt file.
UpgradeInfo UpgradeDatabase[] =
{
	{ UPGRADE_WEAPON_INCENDIARY_AMMO,	1, false, CanHaveUpgradedAmmo, OnStartIncendiaryAmmo,		OnAmmoUpgradeRemoved,	MUTEX_AMMO,			true, "IncendiaryAmmo" },
	{ UPGRADE_WEAPON_EXPLOSIVE_AMMO,	1, false, CanHaveUpgradedAmmo, OnStartExplosiveAmmo,		OnAmmoUpgradeRemoved,	MUTEX_AMMO,			true, "ExplosiveAmmo" },
	{ UPGRADE_WEAPON_LASER_SIGHT,		1, false, CanHaveWeaponUpgrade, OnStartLaserSight,			NULL,					UPGRADE_MUTEX_NONE, false, "LaserSight" },
	//{ UPGRADE_WEAPON_AMMO_CAPACITY,		1, false, CanHaveWeaponUpgrade, NULL,						NULL,					UPGRADE_MUTEX_NONE, false, "AmmoCapacity" },

	{ UPGRADE_NONE,						0, false, NULL },
};

const UpgradeInfo *GetUpgradeInfo( SurvivorUpgradeType upgrade )
{
	for( int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
	{
		if ( UpgradeDatabase[i].m_upgrade == upgrade )
		{
			return &UpgradeDatabase[i];
		}
	}

	return NULL;
}
#endif // GAME_DLL


#ifdef GAME_DLL
//----------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity is breakable and "flimsy" - very low health and easily breakable
 */
bool IsFlimsy( CBaseEntity *entity )
{
	const float flimsyHealth = 10.0f;

	if ( entity->GetCollisionGroup() != COLLISION_GROUP_BREAKABLE_GLASS && entity->GetCollisionGroup() != COLLISION_GROUP_NONE )
		return false;

	if ( entity->m_takedamage == DAMAGE_YES && entity->GetHealth() <= flimsyHealth )
	{
		if ( FClassnameIs( entity, "func_breakable_surf" ) )
		{
			return true;
		}

		if ( FClassnameIs( entity, "func_breakable" ) )
		{
			return true;
		}

		if ( dynamic_cast< CBreakableProp * >( entity ) != NULL )
		{
			// a breakable prop of some kind with very low health - break it
			return true;
		}
	}

	return false;
}
#endif

//--------------------------------------------------------------------------------------------------------
// uniform mapping of uncommon common genders to their strings
//--------------------------------------------------------------------------------------------------------

// Returns empty string "" ***NOT NULL*** if you feed it a gender that isn't an uncommon common.
// So, to catch the case "wasn't uncommon", do 
// if ( UncommonGenderToString()[0] == 0 )
// not 
// if ( UncommonGenderToString == NULL )
const char *UncommonGenderToString( const gender_t &gender )
{
	// from enum gender_t
	/*
	GENDER_CEDA,
	GENDER_CRAWLER,
	GENDER_UNDISTRACTABLE,
	GENDER_FALLEN,
	GENDER_RIOT_CONTROL,
	GENDER_CLOWN,
	GENDER_JIMMY,
	*/
	static const char * const szUncommonNames[] =
	{
		"ceda", 
		"crawler", 
		"undistractable", 
		"fallen",
		"riot_control", 
		"clown",
		"jimmy",
		"hospital_patient",
	};

	if ( gender < GENDER_CEDA || gender > GENDER_HOSPITAL_PATIENT )
	{
		return "";
	}
	else
	{
		return szUncommonNames[gender - GENDER_CEDA];
	}
}


//--------------------------------------------------------------------------------------------------------
// Location-specific damage cutouts that reveal gross innards

//--------------------------------------------------------------------------------------------------------

static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArray;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayFemale;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayCEDA;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayRiot;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayJimmy;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayHospitalPatient;

static CUtlVector<int> gDamageCutoutHalfBodyWounds;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsFemale;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsCEDA;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsRiot;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsJimmy;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsHospitalPatient;

CUtlVector<sDamageCutoutInfo> &GetDamageCutoutInfoArray( gender_t gender )
{
	switch ( gender )
	{
		case GENDER_FEMALE:				return gDamageCutoutInfoArrayFemale;
		case GENDER_CEDA:				return gDamageCutoutInfoArrayCEDA;
		case GENDER_RIOT_CONTROL:		return gDamageCutoutInfoArrayRiot;
		case GENDER_JIMMY:				return gDamageCutoutInfoArrayJimmy;
		case GENDER_HOSPITAL_PATIENT:	return gDamageCutoutInfoArrayHospitalPatient;
		case GENDER_MALE:
		default:						return gDamageCutoutInfoArray;
	}
}

CUtlVector<int> &GetDamageCutoutHalfBodyWounds( gender_t gender )
{
	switch ( gender )
	{
		case GENDER_FEMALE:				return gDamageCutoutHalfBodyWoundsFemale;
		case GENDER_CEDA:				return gDamageCutoutHalfBodyWoundsCEDA;
		case GENDER_RIOT_CONTROL:		return gDamageCutoutHalfBodyWoundsRiot;
		case GENDER_JIMMY:				return gDamageCutoutHalfBodyWoundsJimmy;
		case GENDER_HOSPITAL_PATIENT:	return gDamageCutoutHalfBodyWoundsHospitalPatient;
		case GENDER_MALE:
		default:						return gDamageCutoutHalfBodyWounds;
	}
}

void ParseStringToVector( const char *pString, Vector &vector )
{
	char buffer[1024];
	Q_strncpy( buffer, pString, 1024 );
	
	char *pBuffer = buffer;
	char *pSpace = Q_stristr( pBuffer, " " );

	if ( pSpace )
	{
		*pSpace = '\0';
		vector.x = Q_atof( pBuffer );

		pBuffer = pSpace + 1;
		pSpace = Q_stristr( pBuffer, " " );

		if ( pSpace )
		{
			*pSpace = '\0';
			vector.y = Q_atof( pBuffer );

			pBuffer = pSpace + 1;
			vector.z = Q_atof( pBuffer );
		}
	}
}

int ParseStringToIntArray( const char *pString, int *pIntArray, int nMaxArray )
{
	int nInts = 0;

	char buffer[1024];
	Q_strncpy( buffer, pString, 1024 );

	char *pBuffer = buffer;
	char *pSpace = Q_stristr( pBuffer, " " );

	while ( pSpace && ( nInts < ( nMaxArray - 1) ) )
	{
		*pSpace = '\0';
		pIntArray[nInts++] = Q_atoi( pBuffer );

		pBuffer = pSpace + 1;
		pSpace = Q_stristr( pBuffer, " " );
	}

	if ( *pBuffer )
	{
		pIntArray[nInts++] = Q_atoi( pBuffer );
	}
	return nInts;
}

int ParseStringToExclusionArray( const char *pString, char ppStringArray[MAX_EXCLUDED_WOUNDS][128], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_strncpy( ppStringArray[nStrings++], pBuffer, 128 );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );
		}

		Q_strcpy(ppStringArray[nStrings++], pBuffer);
	}

	return nStrings;
}

int ParseStringToGibArray( const char *pString, char ppStringArray[MAX_GIBS][128], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_snprintf( ppStringArray[nStrings++], 128, "models/infected/limbs/%s.mdl", pBuffer );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );
		}

		Q_snprintf( ppStringArray[nStrings++], 128, "models/infected/limbs/%s.mdl", pBuffer );
	}

	return nStrings;
}

int ParseStringToEffectArray( const char *pString, char ppEffectArray[MAX_PARTICLE_EFFECTS][128], int pChanceArray[MAX_PARTICLE_EFFECTS], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_strncpy( ppEffectArray[nStrings], pBuffer, 128 );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );

			if ( pSpace )
			{
				*pSpace = '\0';
				pChanceArray[nStrings] = Q_atoi( pBuffer );
			
				pBuffer = pSpace + 1;
				pSpace = Q_stristr( pBuffer, " " );
			}
			else
			{
				pChanceArray[nStrings] = Q_atoi( pBuffer );
			}

			nStrings++;
		}
	}

	return nStrings;
}

void ReadMaterialValues( KeyValues *pKeyValues, int index, sDamageCutoutInfo &newInfo )
{
	KeyValues *pMatValue;

	// center
	pMatValue = pKeyValues->FindKey( "Center", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vCenter );
	}

	// scale
	pMatValue = pKeyValues->FindKey( "Scale", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vScale );
	}

	// lookat
	pMatValue = pKeyValues->FindKey( "Lookat", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vLookat );
	}
	// up
	pMatValue = pKeyValues->FindKey( "Up", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vUp );
	}
}

int ParseStringToSwingDirection( const char *pString )
{

	if ( Q_stricmp( pString, "N" ) == 0 )	return SWING_N;
	if ( Q_stricmp( pString, "S" ) == 0 )	return SWING_S;
	if ( Q_stricmp( pString, "E" ) == 0 )	return SWING_E;
	if ( Q_stricmp( pString, "W" ) == 0 )	return SWING_W;

	if ( Q_stricmp( pString, "NW" ) == 0 ) return SWING_NW;
	if ( Q_stricmp( pString, "NE" ) == 0 ) return SWING_NE;
	if ( Q_stricmp( pString, "SW" ) == 0 ) return SWING_SW;
	if ( Q_stricmp( pString, "SE" ) == 0 ) return SWING_SE;

	return SWING_INVALID;
}

bool ReadDamageCutoutDataFromFile( CUtlVector<sDamageCutoutInfo> &damageCutoutInfoArray, CUtlVector<int> &halfBodyWoundList, IFileSystem* filesystem, const char *szCutoutDataFilename, const unsigned char *pICEKey )
{
	if ( damageCutoutInfoArray.Count() > 0 )
		return false;

	MEM_ALLOC_CREDIT();
	KeyValues *pKV = ReadEncryptedKVFile( filesystem, szCutoutDataFilename, pICEKey );
	if ( !pKV )
		return false;

	for ( int i = 0; i < 50; i++ )
	{
		char kv[256];
		Q_snprintf( kv, 256, "DamageCutout%d", i + 1 );
		KeyValues *pMainCutoutKeyValues = pKV->FindKey( kv, false );

		if ( pMainCutoutKeyValues )
		{
			sDamageCutoutInfo newInfo;
			KeyValues *pKey;
			
			// modelname
			pKey = pMainCutoutKeyValues->FindKey( "Model", false );
			if ( !pKey ) continue;
			Q_snprintf( newInfo.m_pszModelname, 128, "models/infected/%s.mdl", pKey->GetString() );

			// hitboxes
			pKey = pMainCutoutKeyValues->FindKey( "HitBoxes", false );
			if ( !pKey  ) continue;
			newInfo.m_nHitBoxes = ParseStringToIntArray( pKey->GetString(), newInfo.m_HitBoxArray, MAX_DAMAGE_HITBOXES );

			// exlusion list
			pKey = pMainCutoutKeyValues->FindKey( "ExclusionList", false );
			if ( !pKey  ) continue;
			newInfo.m_nExclusions = ParseStringToExclusionArray( pKey->GetString(), newInfo.m_ExclusionListStrings, MAX_EXCLUDED_WOUNDS );

			// any custom death throes animations
			newInfo.m_DeathThroes[0] = 0;
			pKey = pMainCutoutKeyValues->FindKey( "DeathThroes", false );
			if ( pKey  )
			{
				Q_strncpy( newInfo.m_DeathThroes, pKey->GetString(), 128 );
			}

			// type of wound
			pKey = pMainCutoutKeyValues->FindKey( "Type", false );
			if ( !pKey ) continue;
			newInfo.m_Type = WOUND_INVALID;
			if ( Q_stristr( pKey->GetString(), "gunshot" ) != 0 )
				newInfo.m_Type |= WOUND_GUNSHOT;
			if ( Q_stristr( pKey->GetString(), "explosion") != 0 )
				newInfo.m_Type |= WOUND_EXPLOSION;
			if ( Q_stristr( pKey->GetString(), "dismember") != 0 )
				newInfo.m_Type |= WOUND_DISMEMBER;
			if ( Q_stristr( pKey->GetString(), "slash") != 0 )
				newInfo.m_Type |= WOUND_SLASH;
			if ( Q_stristr( pKey->GetString(), "blunt") != 0 )
				newInfo.m_Type |= WOUND_BLUNT;
			if ( Q_stristr( pKey->GetString(), "chainsaw") != 0 )
				newInfo.m_Type |= WOUND_CHAINSAW;
			if ( Q_stristr( pKey->GetString(), "decapitate") != 0 )
				newInfo.m_Type |= WOUND_DECAPITATE;
			if ( Q_stristr( pKey->GetString(), "headshot") != 0 )
				newInfo.m_Type |= WOUND_HEADSHOT;

			// whether the wound only happens on death or not
			pKey = pMainCutoutKeyValues->FindKey( "Fatal", false );
			if ( !pKey ) continue;
			newInfo.m_bFatal = pKey->GetBool();

			// what direction the swing starts/ends, only applicable to melee wounds
			newInfo.m_SwingStart = SWING_INVALID;
			newInfo.m_SwingEnd = SWING_INVALID;
 			pKey = pMainCutoutKeyValues->FindKey( "SwingStart", false );
			if ( pKey ) 
			{
				newInfo.m_SwingStart = ParseStringToSwingDirection( pKey->GetString() );
			}
			pKey = pMainCutoutKeyValues->FindKey( "SwingEnd", false );
			if ( pKey ) 
			{
				newInfo.m_SwingEnd = ParseStringToSwingDirection( pKey->GetString() );
			}

			// Whether this is a back wound or not
			pKey = pMainCutoutKeyValues->FindKey( "Back", false );
			newInfo.m_bBackWound = pKey ? pKey->GetBool() : false;

			// gibs this wound generates
			pKey = pMainCutoutKeyValues->FindKey( "Gibs", false );
			newInfo.m_nGibs = ParseStringToGibArray( pKey->GetString(), newInfo.m_GibModels, MAX_GIBS );

			// attachment point for the particle effect
			pKey = pMainCutoutKeyValues->FindKey( "ParticleAttach", false );
			newInfo.m_ParticleAttach[0] = 0;
			if ( pKey )  // ParticleAttach is optional
			{
				Q_strncpy( newInfo.m_ParticleAttach, pKey->GetString(), 128 );
			}

			// attachment hitbox for the particle effect
			pKey = pMainCutoutKeyValues->FindKey( "ParticleAttachHitbox", false );
			newInfo.m_ParticleAttachHitbox = -1;
			if ( pKey )  // ParticleAttach is optional
			{
				newInfo.m_ParticleAttachHitbox = pKey->GetInt();
			}

			// particle effect to use when wound appears
			pKey = pMainCutoutKeyValues->FindKey( "ParticleEffect", false );
			newInfo.m_nParticleEffects = ParseStringToEffectArray( pKey->GetString(), newInfo.m_ParticleEffect, newInfo.m_ParticleEffectChance, MAX_PARTICLE_EFFECTS );
			newInfo.m_ParticleEffectTotalChance = 0;
			for ( int i = 0; i < newInfo.m_nParticleEffects; i++ )
			{
				newInfo.m_ParticleEffectTotalChance += newInfo.m_ParticleEffectChance[ i ];
			}

			// main cutout data
			pKey = pMainCutoutKeyValues->FindKey( "Primary", false );
			if ( !pKey ) continue;
			ReadMaterialValues( pKey, 0, newInfo );

			// secondary cutout data
			pKey = pMainCutoutKeyValues->FindKey( "Secondary", false );
			if ( pKey )  // "Secondary" is optional
			{
				ReadMaterialValues( pKey, 1, newInfo );
				newInfo.m_nCutouts = 2;
			}
			else
			{
				newInfo.m_nCutouts = 1;
			}

			if ( newInfo.m_Type & WOUND_EXPLOSION )
			{
				halfBodyWoundList.AddToTail( damageCutoutInfoArray.Count() );
			}

			damageCutoutInfoArray.AddToTail( newInfo );
		}
	}

	// Convert exclusion lists to indices
	for ( int i = 0; i < damageCutoutInfoArray.Count(); i++ )
	{
		for ( int j = 0; j < damageCutoutInfoArray[i].m_nExclusions; j++ )
		{
			damageCutoutInfoArray[i].m_ExclusionList[j] = -1;

			for ( int k = 0; k < damageCutoutInfoArray.Count(); k++ )
			{
				char szExcludedModelName[128];
				Q_snprintf( szExcludedModelName, 128, "models/infected/%s.mdl", damageCutoutInfoArray[i].m_ExclusionListStrings[j] );

				if ( Q_stricmp(szExcludedModelName, damageCutoutInfoArray[k].m_pszModelname ) == 0 )
				{
					damageCutoutInfoArray[i].m_ExclusionList[j] = k;
					break;
				}
			}

			if ( damageCutoutInfoArray[i].m_ExclusionList[j] == -1 )
			{
				Warning( "Unable to find cutout model for '%s' on wound exclusion list!", damageCutoutInfoArray[i].m_ExclusionListStrings[j] );
			}
		}
	}

	pKV->deleteThis();
	return true;
}

class CDamageCutoutManager : public CAutoGameSystem
{
public:
	CDamageCutoutManager() : CAutoGameSystem( "DamageCutoutManager" )
	{
	}

	virtual void LevelInitPreEntity()
	{
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArray, gDamageCutoutHalfBodyWounds, filesystem, "scripts/damagecutout", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayFemale, gDamageCutoutHalfBodyWoundsFemale, filesystem, "scripts/damagecutout_female", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayCEDA, gDamageCutoutHalfBodyWoundsCEDA, filesystem, "scripts/damagecutout_ceda", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayRiot, gDamageCutoutHalfBodyWoundsRiot, filesystem, "scripts/damagecutout_laughriot", g_pGameRules->GetEncryptionKey() );

#ifdef GAME_DLL

		CBaseEntity::PrecacheModel( "models/infected/cim_faceplate.mdl" );
		CBaseEntity::PrecacheModel( "models/infected/cim_riot_faceplate.mdl" );

		for ( int i = 0; i < gDamageCutoutInfoArray.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArray[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArray[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArray[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayFemale.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayFemale[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayFemale[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayFemale[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayCEDA.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayCEDA[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayCEDA[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayCEDA[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayRiot.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayRiot[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayRiot[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayRiot[i].m_GibModels[j] );
			}
		}
#endif
	}
};

static CDamageCutoutManager s_DamageCutoutManager;

#ifdef GAME_DLL

extern ConVar DirectorNoBosses;
extern ConVar DirectorNoSpecials;
extern ConVar DirectorNoMobs;
extern ConVar DirectorReadyDuration;

extern ConVar DirectorPrivate_ZombieCommonLimit;
extern ConVar DirectorPrivate_ZombieMegaMobSize;


extern CBaseEntity *FindPickerEntity( CBasePlayer *pPlayer );

CON_COMMAND_F( z_play_activity, "Play a specific activity on the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	int nAct = pInfected->LookupActivity( args[1] );
	if ( nAct == -1 )
		return;

	int nSeq = pInfected->SelectWeightedSequence ( (Activity)nAct );
	if ( nSeq == -1 )
		return;

	pInfected->SetSequence( nSeq );
}

CON_COMMAND_F( z_kill, "Kill the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	float damage = pInfected->GetHealth() + 1.0f;
	CTakeDamageInfo info( pInfected, pInfected, damage, DMG_FULLGIB );
	pInfected->OnTakeDamage( info );
}

CON_COMMAND_F( z_wound, "Cause a specified wound on the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	int iWound = atoi(args[1]);
	if ( iWound >= -1)
	{
		pInfected->SetLimbForce( vec3_origin );
		pInfected->RequestWound( iWound );
	}
}

class NextBotWounder
{
public:
	NextBotWounder( ) {};
	bool operator() ( INextBot *bot  )
	{
		if ( bot->GetEntity()->MyInfectedPointer() != NULL )
		{
			CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( bot->GetEntity()->GetGender() );
			int nWound = RandomInt( 0, damageInfo.Count() - 1 );

			bot->GetEntity()->MyInfectedPointer()->RequestWound( nWound );
		}
		return true;
	}
};

class NextBotUnwounder
{
public:
	NextBotUnwounder( ) {};
	bool operator() ( INextBot *bot  )
	{
		if ( bot->GetEntity()->MyInfectedPointer() != NULL )
		{
			bot->GetEntity()->MyInfectedPointer()->RequestWound( -1 );
		}
		return true;
	}
};

CON_COMMAND_F( z_wound_all, "Cause a random wound on every common infected", FCVAR_CHEAT )
{
	NextBotWounder wounder;
	TheNextBots().ForEachBot( wounder );
}

CON_COMMAND_F( z_unwound_all, "Clears all wounds from all infected", FCVAR_CHEAT )
{
	NextBotUnwounder unwounder;
	TheNextBots().ForEachBot( unwounder );
}


#endif

//----------------------------------------------------------------------------------------------------
// Dynamic Surface Map
//----------------------------------------------------------------------------------------------------
namespace
{
	static const int MAX_DYNAMIC_SURFACE_PROFILES = 32;
	static const int MAX_DYNAMIC_SURFACE_ZONES = 64;

	struct DynamicSurfaceProfileInternal_t
	{
		char m_szName[64];
		DynamicSurfaceType_t m_nType;
		float m_flSurfaceDepth;
		float m_flSurfaceWetness;
		float m_flSurfaceCompaction;
		float m_flFootprintDepth, m_flFootprintLength, m_flFootprintWidth, m_flFootprintRim, m_flFootprintCompaction;
		float m_flImpactResistance, m_flImpactMaxDepth, m_flImpactRecovery, m_flImpactParticles;
		float m_flPlayerSink, m_flRagdollSink;
		float m_flImpactScale[DYNAMIC_TERRAIN_IMPACT_COUNT];
		float m_flFrictionScale;
		float m_flSpeedScale;
		float m_flJumpScale;
		float m_flRecoveryTime;
		float m_flFootstepVolumeScale;
		int m_nSoundSurfaceProps;
	};

	struct DynamicSurfaceZoneInternal_t
	{
		Vector m_vecMins;
		Vector m_vecMaxs;
		int m_nProfile;
		int m_nPriority;
	};

	static DynamicSurfaceProfileInternal_t s_DynamicSurfaceProfiles[MAX_DYNAMIC_SURFACE_PROFILES];
	static DynamicSurfaceZoneInternal_t s_DynamicSurfaceZones[MAX_DYNAMIC_SURFACE_ZONES];
	static int s_nDynamicSurfaceProfiles = 0;
	static int s_nDynamicSurfaceZones = 0;
	struct TerrainSurfaceBinding_t { char name[64]; int profile; };
	static TerrainSurfaceBinding_t s_TerrainBindings[128];
	static int s_nTerrainBindings = 0;

	static int DynamicSurface_FindProfile( const char *pszName )
	{
		if ( !pszName || !pszName[0] )
			return -1;

		for ( int i = 0; i < s_nDynamicSurfaceProfiles; ++i )
		{
			if ( !Q_stricmp( s_DynamicSurfaceProfiles[i].m_szName, pszName ) )
				return i;
		}

		return -1;
	}

	static DynamicSurfaceType_t DynamicSurface_ParseType( const char *pszType )
	{
		if ( pszType && !Q_stricmp( pszType, "snow" ) )
			return DYNAMIC_SURFACE_SNOW;
		if ( pszType && !Q_stricmp( pszType, "sand" ) )
			return DYNAMIC_SURFACE_SAND;
		if ( pszType && !Q_stricmp( pszType, "mud" ) )
			return DYNAMIC_SURFACE_MUD;
		if ( pszType && !Q_stricmp( pszType, "gravel" ) )
			return DYNAMIC_SURFACE_GRAVEL;
		return DYNAMIC_SURFACE_NORMAL;
	}

	static bool DynamicSurface_ParseVector( const char *pszValue, Vector &value )
	{
		if ( !pszValue || !pszValue[0] )
			return false;

		return sscanf( pszValue, "%f %f %f", &value.x, &value.y, &value.z ) == 3;
	}

	static const char *s_ImpactScaleKeys[DYNAMIC_TERRAIN_IMPACT_COUNT] =
	{
		"bullet_scale", "collision_scale", "scrape_scale", "pressure_scale", "damage_scale", "landing_scale", "movement_scale"
	};

	static void DynamicSurface_ParseProfile( KeyValues *pNode )
	{
		if ( !pNode || !pNode->GetName() || !pNode->GetName()[0] )
			return;
		if ( Q_strlen( pNode->GetName() ) >= sizeof( s_DynamicSurfaceProfiles[0].m_szName ) )
			return;

		int index = DynamicSurface_FindProfile( pNode->GetName() );
		if ( index < 0 )
		{
			if ( s_nDynamicSurfaceProfiles >= MAX_DYNAMIC_SURFACE_PROFILES )
				return;
			index = s_nDynamicSurfaceProfiles++;
		}

		DynamicSurfaceProfileInternal_t &profile = s_DynamicSurfaceProfiles[index];
		V_memset( &profile, 0, sizeof( profile ) );
		Q_strncpy( profile.m_szName, pNode->GetName(), sizeof( profile.m_szName ) );
		profile.m_nType = DynamicSurface_ParseType( pNode->GetString( "type", "normal" ) );
		profile.m_flSurfaceDepth = clamp( pNode->GetFloat( "depth", 0.0f ), 0.0f, 128.0f );
		profile.m_flSurfaceWetness = clamp( pNode->GetFloat( "wetness", 0.0f ), 0.0f, 1.0f );
		profile.m_flSurfaceCompaction = clamp( pNode->GetFloat( "compaction", 0.0f ), 0.0f, 1.0f );
		profile.m_flFootprintDepth = clamp( pNode->GetFloat( "footprint_depth", profile.m_flSurfaceDepth * 0.45f ), 0.0f, 12.0f );
		profile.m_flPlayerSink = clamp(pNode->GetFloat("player_sink_depth",profile.m_flFootprintDepth*.55f),0.0f,MIN(6.0f,profile.m_flSurfaceDepth));
		profile.m_flRagdollSink = clamp(pNode->GetFloat("ragdoll_sink_depth",profile.m_flFootprintDepth*.75f),0.0f,MIN(8.0f,profile.m_flSurfaceDepth));
		profile.m_flFootprintLength = clamp( pNode->GetFloat( "footprint_length", 15.0f ), 4.0f, 40.0f );
		profile.m_flFootprintWidth = clamp( pNode->GetFloat( "footprint_width", 7.0f ), 2.0f, 24.0f );
		profile.m_flFootprintRim = clamp( pNode->GetFloat( "footprint_rim", 0.25f ), 0.0f, 1.0f );
		profile.m_flFootprintCompaction = clamp( pNode->GetFloat( "footprint_compaction", 0.7f ), 0.0f, 1.0f );
		profile.m_flImpactResistance = clamp( pNode->GetFloat( "impact_resistance", 1.0f ), .05f, 20.0f );
		profile.m_flImpactMaxDepth = clamp( pNode->GetFloat( "impact_max_depth", 12.0f ), 0.0f, 12.0f );
		profile.m_flImpactRecovery = clamp( pNode->GetFloat( "impact_recovery_scale", 1.0f ), .05f, 10.0f );
		profile.m_flImpactParticles = clamp( pNode->GetFloat( "impact_particles", 1.0f ), 0.0f, 2.0f );
		for ( int i = 0; i < DYNAMIC_TERRAIN_IMPACT_COUNT; ++i )
			profile.m_flImpactScale[i] = clamp( pNode->GetFloat( s_ImpactScaleKeys[i], 1.0f ), 0.0f, 4.0f );
		profile.m_flFrictionScale = clamp( pNode->GetFloat( "friction_scale", 1.0f ), 0.1f, 2.0f );
		profile.m_flSpeedScale = clamp( pNode->GetFloat( "speed_scale", 1.0f ), 0.1f, 2.0f );
		profile.m_flJumpScale = clamp( pNode->GetFloat( "jump_scale", 1.0f ), 0.1f, 2.0f );
		profile.m_flRecoveryTime = clamp( pNode->GetFloat( "recovery_time", 0.0f ), 0.0f, 3600.0f );
		profile.m_flFootstepVolumeScale = clamp( pNode->GetFloat( "footstep_volume_scale", 1.0f ), 0.0f, 2.0f );
		profile.m_nSoundSurfaceProps = -1;

		const char *pszSoundSurface = pNode->GetString( "sound_surface", "" );
		if ( pszSoundSurface[0] && physprops )
		{
			const int soundSurface = physprops->GetSurfaceIndex( pszSoundSurface );
			const char *pszResolvedName = soundSurface >= 0 ? physprops->GetPropName( soundSurface ) : NULL;
			if ( pszResolvedName && !Q_stricmp( pszResolvedName, pszSoundSurface ) )
				profile.m_nSoundSurfaceProps = soundSurface;
		}
	}

	static void DynamicSurface_ParseZone( KeyValues *pNode )
	{
		if ( !pNode || s_nDynamicSurfaceZones >= MAX_DYNAMIC_SURFACE_ZONES )
			return;

		DynamicSurfaceZoneInternal_t zone;
		if ( !DynamicSurface_ParseVector( pNode->GetString( "mins", "" ), zone.m_vecMins ) ||
			 !DynamicSurface_ParseVector( pNode->GetString( "maxs", "" ), zone.m_vecMaxs ) )
		{
			return;
		}

		if ( zone.m_vecMins.x > zone.m_vecMaxs.x || zone.m_vecMins.y > zone.m_vecMaxs.y || zone.m_vecMins.z > zone.m_vecMaxs.z )
			return;

		zone.m_nProfile = DynamicSurface_FindProfile( pNode->GetString( "profile", "" ) );
		if ( zone.m_nProfile < 0 )
			return;

		zone.m_nPriority = pNode->GetInt( "priority", 0 );
		s_DynamicSurfaceZones[s_nDynamicSurfaceZones++] = zone;
	}

	static bool DynamicSurface_ParseConfigFile( const char *pszPath )
	{
		if ( !filesystem || !pszPath || !pszPath[0] )
			return false;

		KeyValues *pRoot = new KeyValues( "DynamicSurfaceMap" );
		if ( !pRoot->LoadFromFile( filesystem, pszPath, "GAME" ) )
		{
			pRoot->deleteThis();
			return false;
		}

		KeyValues *pProfiles = pRoot->FindKey( "profiles" );
		if ( pProfiles )
		{
			for ( KeyValues *pProfile = pProfiles->GetFirstSubKey(); pProfile; pProfile = pProfile->GetNextKey() )
				DynamicSurface_ParseProfile( pProfile );
		}

		// Optional per-map mappings preserve the retail surfaceprops/sound names.
		KeyValues *pBindings = pRoot->FindKey( "surfaceprops" );
		if ( pBindings )
		{
			for ( KeyValues *kv = pBindings->GetFirstSubKey(); kv; kv = kv->GetNextKey() )
			{
				const int profile = DynamicSurface_FindProfile( kv->GetString() );
				if ( profile < 0 || Q_strlen(kv->GetName()) >= sizeof(s_TerrainBindings[0].name) ) continue;
				int slot = 0;
				for ( ; slot < s_nTerrainBindings; ++slot )
					if ( !Q_stricmp( s_TerrainBindings[slot].name, kv->GetName() ) ) break;
				if ( slot >= ARRAYSIZE(s_TerrainBindings) ) continue;
				if ( slot == s_nTerrainBindings ) ++s_nTerrainBindings;
				Q_strncpy( s_TerrainBindings[slot].name, kv->GetName(), sizeof(s_TerrainBindings[slot].name) );
				s_TerrainBindings[slot].profile = profile;
			}
		}

		// Profiles are parsed before zones so each zone can resolve its profile name.
		KeyValues *pZones = pRoot->FindKey( "zones" );
		if ( pZones )
		{
			for ( KeyValues *pZone = pZones->GetFirstSubKey(); pZone; pZone = pZone->GetNextKey() )
				DynamicSurface_ParseZone( pZone );
		}

		pRoot->deleteThis();
		return true;
	}
}

static void DynamicSurface_ResetContacts();
void DynamicSurface_InitMapConfig()
{
	DynamicSurface_ResetContacts();
	s_nDynamicSurfaceProfiles = 0;
	s_nDynamicSurfaceZones = 0;
	s_nTerrainBindings = 0;

	DynamicSurface_ParseConfigFile( "scripts/dynamic_surfaces/default.txt" );

#ifdef CLIENT_DLL
	// CGlobalVarsBase has no mapname member on the client.  Match GetMissionName()
	// and extract the BSP basename from the engine's current level path.
	char mapName[MAX_MAP_NAME];
	const char *pszLevelName = engine ? engine->GetLevelName() : NULL;
	V_FileBase( pszLevelName ? pszLevelName : "", mapName, sizeof( mapName ) );
	const char *pszMapName = mapName;
#else
	const char *pszMapName = gpGlobals ? STRING( gpGlobals->mapname ) : "";
#endif
	if ( pszMapName && pszMapName[0] )
	{
		char mapConfig[256];
		Q_snprintf( mapConfig, sizeof( mapConfig ), "scripts/dynamic_surfaces/%s.txt", pszMapName );
		DynamicSurface_ParseConfigFile( mapConfig );
	}

	DevMsg( "DynamicSurfaceMap: %d profiles, %d zones loaded for %s\n",
		s_nDynamicSurfaceProfiles, s_nDynamicSurfaceZones, pszMapName && pszMapName[0] ? pszMapName : "unknown map" );
}

bool DynamicSurface_GetSample( int surfaceProps, const Vector &position, DynamicSurfaceSample_t &sample )
{
	sample.m_nType = DYNAMIC_SURFACE_NORMAL;
	sample.m_pszSurfaceName = NULL;
	sample.m_flSurfaceDepth = 0.0f;
	sample.m_flSurfaceWetness = 0.0f;
	sample.m_flSurfaceCompaction = 0.0f;
	sample.m_flFootprintDepth = 0.0f;
	sample.m_flFootprintLength = 15.0f;
	sample.m_flFootprintWidth = 7.0f;
	sample.m_flFootprintRim = 0.25f;
	sample.m_flFootprintCompaction = 0.7f;
	sample.m_flImpactResistance = 1.0f;
	sample.m_flImpactMaxDepth = 0.0f;
	sample.m_flImpactRecovery = 1.0f;
	sample.m_flImpactParticles = 0.0f;
	for ( int i = 0; i < DYNAMIC_TERRAIN_IMPACT_COUNT; ++i ) sample.m_flImpactScale[i] = 0;
	sample.m_flFrictionScale = 1.0f;
	sample.m_flSpeedScale = 1.0f;
	sample.m_flJumpScale = 1.0f;
	sample.m_flRecoveryTime = 0.0f;
	sample.m_flFootstepVolumeScale = 1.0f;
	sample.m_nSoundSurfaceProps = -1;

	if ( !physprops )
		return false;

	int profileIndex = -1;
	if ( surfaceProps >= 0 && surfaceProps < physprops->SurfacePropCount() )
	{
		const char *pszSurfaceName = physprops->GetPropName( surfaceProps );
		sample.m_pszSurfaceName = pszSurfaceName;
		profileIndex = DynamicSurface_FindProfile( pszSurfaceName );
		if ( pszSurfaceName )
			for ( int i = 0; i < s_nTerrainBindings; ++i )
				if ( !Q_stricmp( s_TerrainBindings[i].name, pszSurfaceName ) )
				{ profileIndex = s_TerrainBindings[i].profile; break; }
	}

	int zoneProfile = -1;
	int bestPriority = -2147483647;
	for ( int i = 0; i < s_nDynamicSurfaceZones; ++i )
	{
		const DynamicSurfaceZoneInternal_t &zone = s_DynamicSurfaceZones[i];
		if ( position.x < zone.m_vecMins.x || position.y < zone.m_vecMins.y || position.z < zone.m_vecMins.z ||
			 position.x > zone.m_vecMaxs.x || position.y > zone.m_vecMaxs.y || position.z > zone.m_vecMaxs.z )
		{
			continue;
		}

		if ( zone.m_nPriority >= bestPriority )
		{
			bestPriority = zone.m_nPriority;
			zoneProfile = zone.m_nProfile;
		}
	}

	if ( zoneProfile >= 0 )
		profileIndex = zoneProfile;

	if ( profileIndex < 0 || profileIndex >= s_nDynamicSurfaceProfiles )
		return false;

	const DynamicSurfaceProfileInternal_t &profile = s_DynamicSurfaceProfiles[profileIndex];
	sample.m_nType = profile.m_nType;
	sample.m_pszSurfaceName = profile.m_szName;
	sample.m_flSurfaceDepth = profile.m_flSurfaceDepth;
	sample.m_flSurfaceWetness = profile.m_flSurfaceWetness;
	sample.m_flSurfaceCompaction = profile.m_flSurfaceCompaction;
	sample.m_flFootprintDepth = profile.m_flFootprintDepth;
	sample.m_flFootprintLength = profile.m_flFootprintLength;
	sample.m_flFootprintWidth = profile.m_flFootprintWidth;
	sample.m_flFootprintRim = profile.m_flFootprintRim;
	sample.m_flFootprintCompaction = profile.m_flFootprintCompaction;
	sample.m_flImpactResistance = profile.m_flImpactResistance;
	sample.m_flImpactMaxDepth = profile.m_flImpactMaxDepth;
	sample.m_flImpactRecovery = profile.m_flImpactRecovery;
	sample.m_flImpactParticles = profile.m_flImpactParticles;
	for ( int i = 0; i < DYNAMIC_TERRAIN_IMPACT_COUNT; ++i ) sample.m_flImpactScale[i] = profile.m_flImpactScale[i];
	sample.m_flFrictionScale = profile.m_flFrictionScale;
	sample.m_flSpeedScale = profile.m_flSpeedScale;
	sample.m_flJumpScale = profile.m_flJumpScale;
	sample.m_flRecoveryTime = profile.m_flRecoveryTime;
	sample.m_flFootstepVolumeScale = profile.m_flFootstepVolumeScale;
	sample.m_nSoundSurfaceProps = profile.m_nSoundSurfaceProps;
	return true;
}


// Private profile fields; keep DynamicSurfaceSample_t ABI unchanged.
float DynamicSurface_GetVisualSink(const DynamicSurfaceSample_t &sample, bool ragdoll)
{
	if (!sample.m_pszSurfaceName || sample.m_nType == DYNAMIC_SURFACE_NORMAL) return 0;
	const int index=DynamicSurface_FindProfile(sample.m_pszSurfaceName);
	if(index<0) return 0;
	const DynamicSurfaceProfileInternal_t &p=s_DynamicSurfaceProfiles[index];
	return (ragdoll?p.m_flRagdollSink:p.m_flPlayerSink)*(1.0f-.75f*sample.m_flSurfaceCompaction);
}

namespace
{
	struct TerrainContact_t
	{
		Vector pos, dir;
		float impulse, radius, probe;
		DynamicTerrainImpact_t kind;
		bool blast;
	};
	static CUtlVector<TerrainContact_t> s_TerrainContacts;
	static ConVar terrain_contact_enabled( "sv_dynamic_terrain_contacts", "1", FCVAR_REPLICATED, "Enable force-driven dynamic terrain contacts." );
	static ConVar terrain_contact_budget( "sv_dynamic_terrain_contact_budget", "24", FCVAR_REPLICATED, "Maximum resolved terrain contacts per frame.", true, 1, true, 64 );
	static ConVar terrain_pressure_enabled( "sv_dynamic_terrain_pressure", "1", FCVAR_REPLICATED, "Sample normal loads from active VPhysics contacts." );
	static ConVar terrain_pressure_interval( "sv_dynamic_terrain_pressure_interval", "0.2", FCVAR_REPLICATED, "Seconds between normal force samples.", true, .1f, true, 2.0f );
	static ConVar terrain_contact_debug( "sv_dynamic_terrain_contact_debug", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Log resolved terrain impulses and stamp dimensions." );
	static float s_TerrainPressureTime = -1;
	static int s_TerrainPressureCursor = 0;
}

static void QueueTerrainContact( const Vector &pos, const Vector &direction, float impulse,
	float contactRadius, DynamicTerrainImpact_t kind, float probe, bool blast )
{
	if ( !terrain_contact_enabled.GetBool() || !gpGlobals || !pos.IsValid() || !direction.IsValid() ||
	     !IsFinite( impulse ) || !IsFinite( contactRadius ) || !IsFinite( probe ) || impulse <= 0 || kind < 0 || kind >= DYNAMIC_TERRAIN_IMPACT_COUNT )
		return;
	TerrainContact_t c;
	c.pos = pos; c.dir = direction;
	c.impulse = MIN( impulse, 1000000.0f );
	c.radius = clamp( contactRadius, 1.0f, 48.0f );
	c.probe = clamp( probe, 2.0f, 24.0f );
	c.kind = kind;
	c.blast = blast;
	// Coalesce contacts in the same simulation frame before any expensive traces.
	for ( int i = s_TerrainContacts.Count() - 1; i >= 0; --i )
	{
		TerrainContact_t &old = s_TerrainContacts[i];
		if ( old.kind == kind && old.blast == blast && old.pos.DistToSqr( pos ) < Square( kind == DYNAMIC_TERRAIN_BULLET ? 1.0f : 4.0f ) )
		{
			if ( c.impulse > old.impulse ) old = c;
			return;
		}
	}
	if ( s_TerrainContacts.Count() < 128 )
		s_TerrainContacts.AddToTail( c );
	else
	{
		int weakest = 0;
		for ( int i = 1; i < s_TerrainContacts.Count(); ++i )
			if ( s_TerrainContacts[i].impulse < s_TerrainContacts[weakest].impulse ) weakest = i;
		if ( c.impulse > s_TerrainContacts[weakest].impulse ) s_TerrainContacts[weakest] = c;
	}
}

void DynamicSurface_QueueImpact( const Vector &pos, const Vector &direction, float impulse,
	float contactRadius, DynamicTerrainImpact_t kind, float probe )
{
	QueueTerrainContact( pos, direction, impulse, contactRadius, kind, probe, false );
}

#ifdef GAME_DLL
extern ConVar phys_pushscale;

void DynamicSurface_QueueBlast( const CTakeDamageInfo &info, const Vector &origin, float radius )
{
	if ( !terrain_contact_enabled.GetBool() || !gpGlobals || !origin.IsValid() || !IsFinite( radius ) ||
	     radius <= 0 || !( info.GetDamageType() & DMG_BLAST ) ||
	     ( info.GetDamageType() & DMG_PREVENT_PHYSICS_FORCE ) )
		return;

	// Explicit peak force or the engine's deterministic base impulse.
	// Do not consume gameplay RNG merely to produce a terrain effect.
	if ( !info.GetDamageForce().IsValid() ) return;
	float impulse = info.GetDamageForce().Length();
	if ( !IsFinite( impulse ) ) return;
	if ( impulse <= 0 )
		impulse = clamp( info.GetBaseDamage() * 300.0f, 0.0f, 30000.0f ) * phys_pushscale.GetFloat();
	if ( impulse <= 0 || !IsFinite( impulse ) ) return;

	trace_t tr;
	const Vector start = origin + Vector( 0, 0, 1 );
	UTIL_TraceLine( start, start - Vector( 0, 0, radius + 1 ), MASK_SOLID_BRUSHONLY,
		info.GetInflictor(), COLLISION_GROUP_NONE, &tr );
	if ( !tr.DidHitWorld() || tr.startsolid || tr.plane.normal.z < .7f ) return;
	const float distance = origin.DistTo( tr.endpos );
	if ( distance >= radius ) return;
	const float falloff = 1.0f - distance / radius;
	impulse *= Square( falloff );
	const float contactRadius = clamp( sqrtf( impulse ) * .45f, 2.0f,
		MAX( 2.0f, MIN( 30.0f, radius * .25f ) ) );
	QueueTerrainContact( tr.endpos, Vector( 0, 0, -1 ), impulse, contactRadius,
		DYNAMIC_TERRAIN_DAMAGE, 8.0f, true );
}
#endif

static float TerrainBodyRadius( IPhysicsObject *obj )
{
	// Use collision shape rather than deriving area from mass: two props of
	// equal dimensions but different mass should not have equal pressure.
	if ( obj->GetSphereRadius() > 0 )
		return clamp( obj->GetSphereRadius() * .6f, 2.0f, 32.0f );
	if ( physcollision && obj->GetCollide() )
	{
		Vector mins,maxs; QAngle angles;
		obj->GetPosition( NULL, &angles );
		physcollision->CollideGetAABB( &mins, &maxs, obj->GetCollide(), vec3_origin, angles );
		const Vector size = maxs - mins;
		return clamp( sqrtf( MAX( size.x * size.y, 1.0f ) ) * .35f, 2.0f, 32.0f );
	}
	return 6.0f;
}

static bool TerrainIsDynamicBody( IPhysicsObject *obj )
{
	if ( !obj || !obj->IsMoveable() || obj->IsTrigger() || obj->GetShadowController() )
		return false;
#ifdef CLIENT_DLL
	// Server-owned props are replicated by the authoritative terrain effect.
	C_BaseEntity *ent = reinterpret_cast<C_BaseEntity *>( obj->GetGameData() );
	if ( !ent || ( !ent->IsClientCreated() && !ent->m_bClientSideRagdoll ) ) return false;
#endif
	return true;
}

void DynamicSurface_PhysicsCollision( vcollisionevent_t *event )
{
	if ( !terrain_contact_enabled.GetBool() || !event || !event->pInternalData || !event->isCollision ||
	     event->collisionSpeed < 25.0f || !event->pObjects[0] || !event->pObjects[1] )
		return;
	for ( int i = 0; i < 2; ++i )
	{
		IPhysicsObject *body = event->pObjects[i];
		IPhysicsObject *ground = event->pObjects[!i];
		if ( !TerrainIsDynamicBody( body ) || !ground->IsStatic() ) continue;
		Vector pos, normal, speed;
		event->pInternalData->GetContactPoint( pos );
		event->pInternalData->GetSurfaceNormal( normal );
		event->pInternalData->GetContactSpeed( speed );
		if ( fabsf( normal.z ) < .7f ) continue;
		// The callback reports relative contact velocity, not an impulse. Estimate
		// normal momentum from the moving body's mass and collision speed.
		const float mass = body->GetMass();
		const float normalSpeed = MAX( event->collisionSpeed * .25f, fabsf( DotProduct( speed, normal ) ) );
		if ( i == 0 ) speed *= -1.0f; // relative velocity of moving body
		speed.z = -normalSpeed;
		DynamicSurface_QueueImpact( pos, speed, mass * normalSpeed, TerrainBodyRadius( body ), DYNAMIC_TERRAIN_COLLISION );
	}
}

void DynamicSurface_PhysicsFriction( IPhysicsObject *object, float energy, int hitSurface, IPhysicsCollisionData *data )
{
	if ( !terrain_contact_enabled.GetBool() || !TerrainIsDynamicBody( object ) || !data || energy <= .05f ) return;
	Vector pos, velocity, normal;
	data->GetContactPoint( pos );
	data->GetSurfaceNormal( normal );
	if ( fabsf( normal.z ) < .7f ) return;
	object->GetVelocityAtPoint( pos, &velocity );
	if ( velocity.Length2D() < 12.0f ) return;
	DynamicSurfaceSample_t profile;
	if ( !DynamicSurface_GetSample( hitSurface, pos, profile ) || profile.m_flImpactScale[DYNAMIC_TERRAIN_SCRAPE] <= 0 ) return;
	const float mass = object->GetMass();
	DynamicSurface_QueueImpact( pos, velocity, sqrtf( MAX( 0.0f, 2.0f * mass * energy ) ),
		TerrainBodyRadius( object ) * .7f, DYNAMIC_TERRAIN_SCRAPE );
}

void DynamicSurface_PhysicsPressure( IPhysicsObject *object )
{
	if ( !TerrainIsDynamicBody( object ) ) return;
	IPhysicsFrictionSnapshot *snapshot = object->CreateFrictionSnapshot();
	if ( !snapshot ) return;
	int count = 0;
	for ( ; snapshot->IsValid() && count < 4; snapshot->NextFrictionData() )
	{
		IPhysicsObject *other = snapshot->GetObject( 1 );
		if ( !other || !other->IsStatic() ) continue;
		Vector pos, normal;
		snapshot->GetContactPoint( pos );
		snapshot->GetSurfaceNormal( normal );
		if ( fabsf( normal.z ) < .7f ) continue;
		DynamicSurfaceSample_t profile;
		if ( !DynamicSurface_GetSample( snapshot->GetMaterial( 1 ), pos, profile ) || profile.m_flImpactScale[DYNAMIC_TERRAIN_PRESSURE] <= 0 ) continue;
		const float load = snapshot->GetNormalForce();
		if ( load <= 0 ) continue;
		const float radius = TerrainBodyRadius( object );
		DynamicSurface_QueueImpact( pos, Vector( 0, 0, -1 ), load * terrain_pressure_interval.GetFloat(), radius, DYNAMIC_TERRAIN_PRESSURE );
		++count;
	}
	object->DestroyFrictionSnapshot( snapshot );
}

void DynamicSurface_SamplePressure( IPhysicsEnvironment *env )
{
	if ( !env || !terrain_contact_enabled.GetBool() || !terrain_pressure_enabled.GetBool() ||
	     gpGlobals->curtime < s_TerrainPressureTime ) return;
	s_TerrainPressureTime = gpGlobals->curtime + terrain_pressure_interval.GetFloat();
	int count = env->GetActiveObjectCount();
	if ( count <= 0 ) return;
	CUtlVector<IPhysicsObject *> active;
	active.SetCount( count );
	env->GetActiveObjects( active.Base() );
	const int budget = MIN( count, 24 );
	for ( int i = 0; i < budget; ++i )
		DynamicSurface_PhysicsPressure( active[(s_TerrainPressureCursor + i) % count] );
	s_TerrainPressureCursor = ( s_TerrainPressureCursor + budget ) % count;
}

#ifdef CLIENT_DLL
extern void DynamicSurface_AddResolvedContact( const Vector &pos, const Vector &direction,
	float depth, float length, float width, DynamicTerrainImpact_t kind );
#endif

static void DynamicSurface_ResetContacts()
{
	s_TerrainContacts.RemoveAll();
	s_TerrainPressureTime = -1;
	s_TerrainPressureCursor = 0;
}

void DynamicSurface_FlushImpacts()
{
	if ( !terrain_contact_enabled.GetBool() ) { s_TerrainContacts.RemoveAll(); return; }
	const int budget = terrain_contact_budget.GetInt();
	int emitted = 0;
	// Stronger contacts take precedence under a busy horde/physics pile.
	while ( s_TerrainContacts.Count() && emitted < budget )
	{
		int best = 0;
		for ( int i = 1; i < s_TerrainContacts.Count(); ++i )
			if ( s_TerrainContacts[i].impulse > s_TerrainContacts[best].impulse ) best = i;
		const TerrainContact_t c = s_TerrainContacts[best];
		s_TerrainContacts.FastRemove( best );
		trace_t tr;
		UTIL_TraceLine( c.pos + Vector( 0,0,4 ), c.pos - Vector( 0,0,c.probe ),
			MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr );
		if ( !tr.DidHitWorld() || tr.startsolid || tr.plane.normal.z < .7f ) continue;
		DynamicSurfaceSample_t p;
		if ( !DynamicSurface_GetSample( tr.surface.surfaceProps, tr.endpos, p ) ||
		     p.m_nType == DYNAMIC_SURFACE_NORMAL || p.m_flImpactScale[c.kind] <= 0 || p.m_flImpactMaxDepth <= 0 ) continue;
		Vector dir = c.dir;
		const float speed = VectorNormalize( dir );
		const float normalFraction = speed > .001f ? clamp( -DotProduct( dir, tr.plane.normal ), 0.0f, 1.0f ) : 1.0f;
		const bool scrape = c.kind == DYNAMIC_TERRAIN_SCRAPE || c.kind == DYNAMIC_TERRAIN_MOVEMENT;
		if ( c.kind == DYNAMIC_TERRAIN_BULLET && normalFraction < .05f ) continue;
		// Calibrated response, not a material stress solver. Impulse/area is a
		// pressure proxy; saturation limits extreme forces and tiny bullets.
		const bool bullet = c.kind == DYNAMIC_TERRAIN_BULLET;
		const bool pressure = c.kind == DYNAMIC_TERRAIN_PRESSURE;
		const bool landing = c.kind == DYNAMIC_TERRAIN_LANDING;
		const float reference = c.blast ? 3.0f : ( bullet ? 160.0f : ( pressure ? 55.0f : ( landing ? 70.0f : ( scrape ? 35.0f : 30.0f ) ) ) );
		const float effectiveImpulse = c.kind == DYNAMIC_TERRAIN_PRESSURE ? c.impulse / terrain_pressure_interval.GetFloat() * .2f : c.impulse;
		const float load = effectiveImpulse * ( scrape ? 1.0f : MAX( .12f, normalFraction ) ) /
			( Square( c.radius ) * reference * p.m_flImpactResistance );
		const float response = clamp( sqrtf( MAX( 0.0f, load ) ) * p.m_flImpactScale[c.kind], 0.0f, 2.0f );
		float depth = MIN( p.m_flImpactMaxDepth, p.m_flFootprintDepth * response );
		if (!c.blast && !bullet && !pressure) depth=MIN(depth,p.m_flFootprintDepth*(landing?1.1f:1.0f));
		if ( p.m_flSurfaceDepth > 0 ) depth = MIN( depth, p.m_flSurfaceDepth );
		if ( bullet )
			depth = MIN( depth * .23f, 1.25f );
		else if ( pressure )
			depth = MIN( depth * .5f, p.m_flSurfaceDepth * .35f );
		else if ( landing )
			depth = MIN( depth * .75f, p.m_flSurfaceDepth * .85f );
		if ( depth < .12f ) continue;
		float width = clamp( c.radius * 2 * ( .8f + response * .25f ), 2.0f, 64.0f );
		float length = clamp( width * ( scrape ? 2.3f : 1.0f + (1.0f-normalFraction)*.75f ), 2.0f, 96.0f );
		if ( bullet )
		{
			width = clamp( c.radius * ( .9f + response * .2f ), 2.0f, 3.0f );
			length = clamp( width * ( 1.0f + ( 1.0f - normalFraction ) * 1.5f ), 2.0f, 6.0f );
		}
		else if ( c.blast )
		{
			width = clamp( c.radius * 2.0f, 4.0f, 64.0f );
			length = width;
		}
		else if ( landing )
		{
			width = clamp( c.radius * 1.6f, 8.0f, 24.0f );
			length = clamp( width * ( 1.2f + ( 1.0f - normalFraction ) ), 10.0f, 40.0f );
		}
		if ( speed < .001f ) dir.Init( 0,0,-1 );
		if ( terrain_contact_debug.GetBool() ) DevMsg( "Terrain contact kind=%d impulse=%.1f radius=%.1f depth=%.2f length=%.1f width=%.1f profile=%s\n", c.kind, c.impulse, c.radius, depth, length, width, p.m_pszSurfaceName );
#ifdef GAME_DLL
		CEffectData effect;
		effect.m_vOrigin = tr.endpos;
		effect.m_vNormal = dir;
		effect.m_flScale = depth;
		effect.m_flRadius = width;
		effect.m_flMagnitude = length;
		effect.m_fFlags = c.kind;
		CPVSFilter filter( tr.endpos );
		filter.SetIgnorePredictionCull( true );
		DispatchEffect( filter, 0, "DynamicTerrainContact", effect );
#else
		DynamicSurface_AddResolvedContact( tr.endpos, dir, depth, length, width, c.kind );
#endif
		++emitted;
	}
	// No delayed stale contacts from a previous frame.
	s_TerrainContacts.RemoveAll();
}
