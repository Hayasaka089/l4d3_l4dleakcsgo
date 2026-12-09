GFSMission authoring
===================

DATA OWNERSHIP
scripts/greenflucharacters.txt defines the character catalogue: SurvivorID, localized
name token, model, health/scoreboard portraits, dialogue policy and four loadouts.

missions/GFS/*.txt uses the GFSMission root. Each file contains native mission
metadata and all mission-specific rules. No separate story configuration is needed.
Native mission loading still validates Name, Version, mode lists and chapter maps.
The mission manager recognizes GFSMission and preserves its custom GFS blocks.

CHOOSE THE MAP
Set modes/coop/1/Map to an installed BSP name, without maps/ or .bsp.
Keep Name unique and alphanumeric; Version must contain digits only. The native list is permanently coop, avoiding automatic copies such as realism. Chapter numbers must be consecutive, starting at 1. Every chapter in that
list needs its own GFS block and a globally unique GFS/Id.

CHAPTER RULES (inside modes/coop/<chapter>/GFS)
Id                 Stable scenario identifier used by the Director.
Survivor           ONE fixed numeric SurvivorID from the character script.
Location           Localized token describing this story's specific setting.
TimeLimit          Escape countdown in seconds; starts when the announcement ends.
BriefingTimeout    Maximum announcement duration in seconds (default 30).
DepartureTimeout   Vehicle-departure watchdog in seconds.
BombardmentTimeout Camera/bombardment watchdog in seconds.
TankCount          Maximum native route Tank encounters (0..32).
Supplies           Optional spawn retention chances per native difficulty.
                   RouteSpawnGroup/Encounters are legacy fields, unused by GFS.

FIXED PROTAGONIST
    "Survivor" "0"
    "Location" "#L4D360UI_GFS_Mission_MyStory_Location"

Every story belongs to one original character, location and personal situation.
There is no character selection pool. The old Survivors block is rejected, rather
than silently allowing another character to play this person's story. Reuse a
character in another story only when that story intentionally continues their life.
The server checks the authored protagonist as well as the scenario and current BSP;
changing game/gfs/survivor cannot replace the protagonist. Difficulty changes that
character's authored loadout; it does not change who they are.

DIRECTOR POLICIES
The mode continues to respect the existing Director, its pacing, boss permissions
and common-infected limits. GFS does not run its own recurring mob scheduler.
GFSMission defines content settings; it does not replace those engine policies.

LOCALIZATION AND CONTENT
DisplayTitle, Description and DisplayName use localization tokens from
resource/l4d360ui_<language>.txt. No visible character names belong in C++.
The supplied gfs_* BSPs and custom models are placeholders. Compatible map content
and the Escape adapter are still needed for inventory, spawn groups, rescue and
cinematics. Choosing an existing BSP does not create those entities automatically.
The coop metadata list does not activate Escape gameplay by itself.

RELOAD AND DEPLOY
Rebuild the modified matchmaking module and server. mission_reload refreshes native
metadata; reload/change the map afterwards to rebuild the Director's owned snapshots
and character catalogue after resetting the active attempt. No mid-run hot reload.

Persistent source copies live in game/server/terror/missions/GFS. Resource deployment
copies them to runtime/left4dead3/missions/GFS and the playable game's missions/GFS.
Keep permanent edits in source copies, since builds overwrite output copies.

FIXED MODE AND LORE
Evacuation always uses campaign/coop as its underlying rules, but is exclusively
single-player: one human-controlled original GFS survivor, no survivor teammates
or bots. GFSMode cannot change this to Versus, Survival or Scavenge. Native coop
mission metadata alone does not enforce the session rules or install the protagonist.
The module now checks a solo session before starting; the unfinished map/session
adapter must prevent extra joins and bot population and apply the custom model.

These are other victims of the Green Flu. They were abandoned, separated from their
groups, or left alone for another story-specific reason. A CEDA broadcast announces
that their zone will be bombarded and gives a final evacuation opportunity. The goal
is to traverse the infected area and board the CEDA rescue vehicle before the deadline.
After securing extraction, the camera shows the zone being bombarded, followed by
campaign statistics. The stranded starting room is optional story content.

The protagonists do not belong to the L4D1, L4D2 or future L4D3 campaign casts.
Survivor IDs and models come only from greenflucharacters.txt; the native mission
manager's legacy survivor-set default is not a GFS character choice. The adapter
must replace that initial campaign identity before releasing player control.

CUSTOM CHARACTERS AND MELEE
Character IDs 3..255 are available to add-on authors without recompiling C++.
Keep IDs unique across the catalogue. Add a new profile under survivors in
scripts/greenflucharacters.txt, supply its four loadouts and reference that ID
in a mission's singular GFS/Survivor field. Built-in SURVIVOR_* values remain stable.
The character-script parser is Valve KeyValues, so #base can merge a base
catalogue into a replacement addon script. Avoid distributing a replacement
catalogue that removes other installed characters.

Melee weapons use the existing gameplay ID 19 (TERROR_WEAPON_MELEE):
    "secondary"
    {
        "id" "19"
        "melee_script" "fireaxe"
        "clip" "0"
        "reserve" "0"
    }
melee_script is the script basename from scripts/melee/<name>.txt. Custom melee
content must also be installed and permitted by the mission's existing meleeweapons
list. This is metadata for the map inventory adapter; do not rename the weapon
entity or invent a new C++ subclass for each melee weapon.

MENU
Campaign -> Green Flu Stories (immediately below Solo) opens a CBaseModFrame selector. Stories are
loaded from the mission registry; titles, descriptions and thumbnails use native
mission fields. New GFSMission files are listed without hardcoded menu entries.
The selector shows the fixed protagonist, portrait, location and synopsis alongside
the story artwork. Only story and difficulty can be selected. Start creates an
offline campaign request with the scenario and its fixed character under game/gfs.
Missing BSP/model content is reported before starting. The map-specific Escape
adapter is still required to turn that request into the playable rescue scenario.


SURVIVOR PORTRAITS (not the health-bar texture)
Define VGUI image names under a character profile:
    "portraits"
    {
        "health" "gfs/my_character"
        "incap" "gfs/my_character_incap"
        "scoreboard" "gfs/my_character_scoreboard"
    }
These resolve to materials/vgui/<image>.vmt with the corresponding VTF/texture.
The normal health portrait is the survivor's face beside the health bar; bar color,
fill and geometry continue to use the existing HUD controls. The incap layout also
uses the authored incap portrait. Scoreboard and story details use scoreboard.
Omitted incap/scoreboard fields inherit health. The supplied maps/unknown values
are existing placeholder art, not a borrowed campaign character portrait. Install
original portrait art and replace these paths. Paths omit materials/vgui/ and .vmt.

DIALOGUE
    "voice"
    {
        "mute" "0"
        "response_rules" "scripts/talker/my_character.txt"
        "who" "GFSMyCharacter"
    }
Missing voice settings default to mute=1. Muting blocks survivor concept dialogue
and the player's PlayScene/Vocalize entry points; weapon/world sounds are unaffected.
A non-muted profile requires its own installed Response Rules file and unique who.
It uses the game's native concepts, expresser, criteria, followups and VCD playback.
No campaign talker is used as a fallback. The separate response-system cache does
not replace the native campaign cache. Both who and character criteria receive
the authored value. Runtime profile strings belong to the Director's snapshot.

Minimal native Response Rules example (create your own VCD/audio first):
    criterion "IsMyCharacter" "who" "GFSMyCharacter" required
    criterion "MyReload" "concept" "PlayerReloading" required
    response MyReloadResponse
    {
        scene "scenes/gfs/my_character/reload_01.vcd"
    }
    rule MyReloadRule
    {
        criteria IsMyCharacter MyReload
        response MyReloadResponse
    }
Use existing gameplay concepts for automatic lines. For a story-specific line,
create a rule for your concept and invoke the existing survivor SpeakResponseConcept
entity input with that concept (and optional contextual criteria). Soundscripts,
VCDs and localized captions are normal Source assets and must be supplied by the
story author. Merely naming a file does not generate audio, lipsync or captions.
Reload the map after script changes; do not change a voice mid-attempt.

DYNAMIC ESCAPE PACING
GFS now delegates common hordes/population and travel tempo to the native Director.
Do not use Encounters/Commons or fixed recurring spawn groups for GFS missions.
TankCount (0..32) is the maximum number of route Tank encounters. The native boss
scheduler randomly samples authored NAV THREAT regions without replacement, then
uses existing active-area, flow, spawn-safety and cooldown checks. Fewer Tanks may
appear when there are too few eligible regions, the player passes them, or extraction
happens first. Tank kills are never an escape requirement. Author enough separate
THREAT regions along the route; do not force bosses with map spawn commands.
Supplies { Easy 1.0 Normal 0.75 Hard 0.45 Impossible 0.25 } gives optional native
spawn entities a per-attempt survival chance, layered over existing density rules.
Use weapon_spawn, weapon_pumpshotgun_spawn, weapon_melee_spawn (melee_script=fireaxe),
and weapon_ammo_spawn in the map. Place several optional candidates along the route,
with count=1 where finite supplies are intended. Existing Must Exist spawns bypass
scarcity; reserve that flag for supplies required to complete the map. No spawner
is moved into the player's path and no supplies are generated each tick. NAV and
map entities must be authored; this text file does not create a playable route.
