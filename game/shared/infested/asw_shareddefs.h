#ifndef ASW_SHAREDDEFS_H
#define ASW_SHAREDDEFS_H
#ifdef _WIN32
#pragma once
#endif

#include "const.h"

#define ASW_MIN_TUMBLERS_FAST_HACK 5		// how many tumblers a computer hack must have to qualify for the fast medal and the tracking timer bar
#define ASW_MAX_ENTRIES_PER_TUMBLER 9
#define ASW_MIN_ENTRIES_PER_TUMBLER 5

#define ENGINEERING_AURA_RADIUS 500

#define ASW_MAX_PLAYERS 6			// currently limiting the game to 6 players, more than that feels chaotic

#define ASW_MAX_READY_PLAYERS 8		// max number of slots for ready players in the game resource

#define ASW_MAX_MARINE_RESOURCES 12
#define ASW_MAX_OBJECTIVES 25

#define ASW_PLAYER_VIEW_OFFSET	Vector( 0, 0, 53.5 )

#define PUSHAWAY_THINK_INTERVAL		(1.0f / 20.0f)

// Re-use the vehicle crosshair hidehud bit for our remote turrets
#define HIDEHUD_REMOTE_TURRET		( HIDEHUD_VEHICLE_CROSSHAIR )	// player is using a remote turret

// Re-use base damage bits
#define DMG_INFEST					(DMG_AIRBOAT)		// damage from parasite infestation
#define DMG_BLURPOISON				(DMG_POISON)		// damage from buzzers, blurs the player's view

#define DMG_GIB_CORPSE				( DMG_CRUSH | DMG_FALL | DMG_BLAST | DMG_SONIC | DMG_CLUB | DMG_INFEST )

// hack options
enum
{
	ASW_HACK_OPTION_ICON_0 = 0,
	ASW_HACK_OPTION_ICON_1,		// computers can display up to 6 customised icons
	ASW_HACK_OPTION_ICON_2,
	ASW_HACK_OPTION_ICON_3,
	ASW_HACK_OPTION_ICON_4,
	ASW_HACK_OPTION_ICON_5,
	ASW_HACK_OPTION_ICON_6,
	ASW_HACK_OPTION_OVERRIDE		// special option to launch the override hacking puzzle
};

// how many slots are in the ammo bag
#define ASW_AMMO_BAG_SLOTS 7

// use icon priorities
#define ASW_USE_PRIORITY_PICKUP 5
#define ASW_USE_PRIORITY_USE_AREA 4

#define ASW_MARINE_USE_RADIUS 100.0f

#define ASW_FLARE_AUTOAIM_DOT 0.4f

// movement uses this axis to decide where the marine should go from his forward/sidemove
#define ASW_MOVEMENT_AXIS QAngle(0,90,0)

#define ASW_SCANNER_MAX_BLIPS 32

// asw light indices
enum
{
	//LIGHT_INDEX_TE_DYNAMIC = 0x10000000,
	//LIGHT_INDEX_PLAYER_BRIGHT = 0x20000000,
	//LIGHT_INDEX_MUZZLEFLASH = 0x40000000,
	ASW_LIGHT_INDEX_FLASHLIGHT = 0x60000000,
	ASW_LIGHT_INDEX_FIRES = 0x64000000,
};

#define	SWARM_DRONE_MODEL	"models/swarm/drone/Drone.mdl"
#define	SWARM_HARVESTER_MODEL	"models/swarm/harvester/Harvester.mdl"
#define	SWARM_SHIELDBUG_MODEL	"models/swarm/Shieldbug/Shieldbug.mdl"
#define SWARM_MORTARBUG_MODEL	"models/swarm/mortarbug/mortarbug_model.mdl"

#define ASW_BLIP_SPEECH_INTERVAL 10.0f

// when time scale drops below this, the stim cam will appear
#define ASW_STIM_CAM_TIME 0.6f

// asw profiling
#define VPROF_BUDGETGROUP_ASW_CLIENT			_T("Swarm Client")

// how many marine profiles there are (used by the campaign save system)
#define ASW_NUM_MARINE_PROFILES 9

// !!NOTE!! - these numbers are hardcoded into engine's Host_cmd.cpp too :(
#define ASW_MAX_PLAYERS_PER_SAVE 10
#define ASW_MAX_MISSIONS_PER_CAMPAIGN 32
#define ASW_CURRENT_SAVE_VERSION 1

// must follow from last HUD_ entry in shareddefs.h
#define ASW_HUD_PRINTTALKANDCONSOLE 5

enum ASW_Orders
{
	ASW_ORDER_HOLD_POSITION,
	ASW_ORDER_FOLLOW,
	ASW_ORDER_MOVE_TO,
};

// impulse commands used to send hack tumbler commands
#define ASW_IMPULSE_REVERSE_TUMBLER_1 150
#define ASW_IMPULSE_REVERSE_TUMBLER_2 151
#define ASW_IMPULSE_REVERSE_TUMBLER_3 152
#define ASW_IMPULSE_REVERSE_TUMBLER_4 153
#define ASW_IMPULSE_REVERSE_TUMBLER_5 154
#define ASW_IMPULSE_REVERSE_TUMBLER_6 155
#define ASW_IMPULSE_REVERSE_TUMBLER_7 156
#define ASW_IMPULSE_REVERSE_TUMBLER_8 157

// max number of tumblers in the computer hack
#define ASW_HACK_COMPUTER_MAX_TUMBLERS 8

// egg gib flags
#define EGG_FLAG_TOP			0x0001
#define EGG_FLAG_MIDDLE			0x0002
#define EGG_FLAG_BOTTOM			0x0004

// door healths and break fractions
#define ASW_DOOR_REINFORCED_HEALTH 2400
#define ASW_DOOR_NORMAL_HEALTH 1800
#define ASW_DOOR_PARTIAL_DENT_HEALTH 0.66f
#define ASW_DOOR_COMPLETE_DENT_HEALTH 0.33f

enum {
	ASW_VOTE_NONE = 0,
	ASW_VOTE_CAMPAIGN,
	ASW_VOTE_SAVED_CAMPAIGN,
	ASW_VOTE_SINGLE_MISSION,
};

#define ASW_GIBFLAG_ON_FIRE 0x001

#define ASW_NUM_FIRE_EMITTERS 4

enum
{
	HL2COLLISION_GROUP_HOUNDEYE = LAST_SHARED_COLLISION_GROUP,
	HL2COLLISION_GROUP_HEADCRAB,
	HL2COLLISION_GROUP_ANTLION,

	// HOUNDEYE = grubs
	ASW_COLLISION_GROUP_MARINE_POSITION_PREDICTION,		// asw
	ASW_COLLISION_GROUP_SHOTGUN_PELLET,		// asw	
	ASW_COLLISION_GROUP_EGG,		// asw (alien eggs)	
	ASW_COLLISION_GROUP_BLOCK_DRONES,		// asw
	ASW_COLLISION_GROUP_BIG_ALIEN,			// asw (shieldbug, queen)
	ASW_COLLISION_GROUP_BUZZER,
	ASW_COLLISION_GROUP_IGNORE_NPCS,		// asw (fire walls spreading, collides with everything but aliens, marines) NOTE: Has to be after any NPC collision groups
	ASW_COLLISION_GROUP_PASSABLE,		// asw (stuff you can walk through) NOTE: Has to be LAST!

	HL2COLLISION_GROUP_COMBINE_BALL_NPC,
};


#define	ASW_MOVEMENT_WALK_SPEED 150
#define	ASW_MOVEMENT_NORM_SPEED 190

#define HL2COLLISION_GROUP_FIRST_NPC HL2COLLISION_GROUP_HOUNDEYE
#define HL2COLLISION_GROUP_LAST_NPC HL2COLLISION_GROUP_ANTLION


#define IN_ASW_STOP		(1 << 26)	// asw: this button will stop the marine's x/y motion immediately (used to hold him still while he plays stationary animations, also may be need for clientside avoidance)

//ASWTODO: generalive persistent_item_system so it works with more games than TF
// TODO: remove all unique calls to TF game, make generic
// Everything below this line
// ITEMTODO: generalize
#define TF_CLASS_UNDEFINED		0
#define TF_CLASS_COUNT			4
#define TF_FIRST_NORMAL_CLASS	1

//-----------------------------------------------------------------------------
//PREITEMHACK
//-----------------------------------------------------------------------------
// Until we have the steam backend, we just store the player's ability 
// to use the unlockable weapons based on the achievements.
enum unlockablewpns_t
{
	UNLOCKWPN_DUMMY,
	NUM_UNLOCKABLE_WEAPONS,
};

extern const char *g_pszAchievementsForUnlockables[NUM_UNLOCKABLE_WEAPONS];
extern const char *g_pszUnlockableWeaponItemNames[NUM_UNLOCKABLE_WEAPONS];

extern bool ClassHasUnlockableWeapons( int iClass );

//-----------------------------------------------------------------------------
// Weapon Types
//-----------------------------------------------------------------------------
enum
{
	ASW_WPN_TYPE_PRIMARY = 0,
	ASW_WPN_TYPE_EXTRA,

	ASW_WPN_TYPE_COUNT,
};

extern const char *g_szLoadoutStrings[LOADOUT_POSITION_COUNT];
extern const char *g_szWeaponTypeSubstrings[ASW_WPN_TYPE_COUNT];

#endif // ASW_SHAREDDEFS_H
