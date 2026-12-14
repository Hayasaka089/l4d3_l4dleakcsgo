SIWI COMMUNITY TEST PACK
========================

Target:
  game/left4dead3/addons/siwi_community_test/

This is a loose Source addon. It registers at map startup through:
  scripts/vscripts/siwi_register_addon.nut

No files outside this addon are required to be edited. Do not copy the scripts
into the base scripts folder. The SIWI-capable client and server DLLs must
already be installed, and all multiplayer peers must have matching content.

COMMUNITY DESIGN REFERENCES
---------------------------
- Rectus' Custom Scripted Weapons guide and Makeshift Flamethrower demonstrate
  the community pattern of adding weapon behavior through scripts.
- Community weapon packs explore deployable/area-denial and custom firearm ideas.
- Mutated Common Infected demonstrates death/area hazards as a way to make
  infected variants distinct.
This pack reimplements those broad ideas using this branch's native SIWI API;
it does not include third-party models, sounds or code.

CONTENTS
--------
Weapons:
  weapon_siwi_flamethrower  Automatic flame stream, burn trace and short env_fire patches.
  weapon_siwi_arc_carbine   Hitscan shock weapon with a small chain-damage radius.
  weapon_siwi_thermite      SIWI grenade projectile that creates a five-point fire patch.
  weapon_siwi_field_tonic   Native belt consumable with a 25 HP heal.

Custom player-controlled infected:
  infected_siwi_miasma      Common-infected model, 260 HP, independent Miasma claw,
                            Spore Burst area ability and Spore Bind short pin (support).
  infected_siwi_brute       CEDA common-infected model, 560 HP, independent Brute claw,
                            Charge, Ground Slam and Seize moving capture (boss).
  infected_siwi_snatcher    Pulls a survivor towards itself (assassin).
  infected_siwi_leech       Captures and moves a survivor away (passive assassin).
  infected_siwi_screecher   Alarm requests a mob through the director (support).

Generic NextBot:
  npc_siwi_sentinel         NextBotCombatCharacter using native body, vision,
                            ground locomotion, intention and path following.

TEST COMMANDS
-------------
Open a map after enabling the addon, then use the developer console:

  sv_cheats 1
  give weapon_siwi_flamethrower
  give weapon_siwi_arc_carbine
  give weapon_siwi_thermite
  give weapon_siwi_field_tonic
  z_spawn infected_siwi_miasma
  z_spawn infected_siwi_brute
  z_spawn infected_siwi_snatcher
  z_spawn infected_siwi_leech
  z_spawn infected_siwi_screecher

In Versus a player on the infected team in ghost mode can use z_spawn with
the registered name to become that infected. Otherwise a bot is spawned.
Select a power using the client console (while controlling that infected):
  siwi_ability spore_bind
  siwi_ability spore_burst
  siwi_ability seize
  siwi_ability ground_slam
  siwi_ability charge
Then aim at a survivor and use M2. Some powers do not require a target.

The direct z_spawn commands require the updated server DLL with SIWI spawn
and completion support. The following script helpers are also available:

  script SIWI_CommunityTest.Help()
  script SIWI_CommunityTest.GiveLoadout()
  script SIWI_CommunityTest.SpawnSentinel()
  script SIWI_CommunityTest.SpawnMiasmaBot()
  script SIWI_CommunityTest.SpawnBruteBot()

The infected bot helpers require a valid navmesh and a legal infected spawn point.
To select a custom infected for a human player, the player must be dead, already
on the infected team, and in a mode with player-controlled zombies (normally
Versus). Then run:

  script SIWI_CommunityTest.SelectMiasma(GetListenServerHost())
  script SIWI_CommunityTest.SelectBrute(GetListenServerHost())

The two Select commands are alternatives; they set the class for the next normal
infected spawn. They do not force an immediate respawn.

IMPLEMENTATION NOTES
--------------------
- Registration runs only at map startup. Restart/changelevel after installing
  or changing this addon.
- The flamethrower uses the existing assault-rifle reserve ammo as fuel. The
  SIWI weapon base does not define a new ammo type.
- The flamethrower and arc carbine currently use the stock rifle view/world
  model and rifle HUD icon as a gameplay prototype; no custom 3D model or HUD
  artwork is included.
- The custom claws use the stock non-special knife view/world model. Their
  damage and identity are separate per registered claw.
- The infected use existing game models as placeholders; no new model assets
  or paired animation clips are provided. Their native SIWI ability and capture
  logic is independent of the stock special classes. Model activity overrides
  fall back when an activity is unavailable.
- HUD files are not modified. Optional infected portrait metadata is omitted;
  the stock retail widgets are not expected to invent custom portrait entries.
- No custom particles or sound assets are added. Effects reuse particle and
  sound names already referenced by this branch.
- The fire patches are server-created env_fire entities; tune their size,
  damage scale and fuel in community_pack.nut after playtesting.
- This is a gameplay test pack, not a balance pass. Multiplayer requires the
  matching SIWI client/server binaries and the same addon mounted on every peer.

If a definition fails to register, check the server console for the SIWI warning.

AUTHORING SPECIAL INFECTED
-------------------------
In scripts/siwi/infected_siwi_brute.txt (or a new infected_<name>.txt):
  Role: support, assassin, boss, passive_assassin. Descriptive tactical role;
    does not make the actor a stock Boomer, Hunter, Tank or Jockey.
  Shoveable: 0 or 1; a successful shove cancels a shoveable SIWI capture.
  Animations: Idle, Walk, Run, Capture (model activity names).
  Abilities: each power has WindupActivity, ActiveActivity, VictimActivity.
    Use activities available on the corresponding model (infected or survivor).
    Capture: none, pin (contact), pull (toward captor), drag (pull then move pair).
  CaptureCamera: 0 or 1; enables the external grab camera for both captor and
    victim. Defaults to 1 for capture powers.
  CaptureDamage, CaptureInterval, CaptureSpeed, CaptureBreakDamage control
    capture damage per tick, seconds between hits, units/sec, and cumulative
    damage to the captor that frees the victim (0 disables this threshold).
    Duration and Cooldown are in seconds. CancelOnRelease optionally frees the
    target when M2 is released. Captures require ground and clear line of sight.
    Drag moves away in the opposite direction to the captor's current view;
    both hulls are checked against the world before moving.
  BotBehavior: basename of a file in scripts/siwi/behaviors/ (no extension).

In scripts/siwi/behaviors/infected_siwi_brute.txt:
  Mode: aggressive, support, ambush, guard, coward or passive.
    Aggressive closes distance; support prioritizes revivers and holds range;
    ambush requires sight and drops lost targets; guard protects its spawn area;
    coward retreats below its health threshold; passive waits for script orders.
  Targeting: TargetMode (closest, weakest, isolated, reviver, it,
    incapacitated, random), AcquireRange, LoseRange, MemoryTime,
    RetargetInterval, SwitchThreshold, RequireLineOfSight, ChaseLostTarget,
    AvoidCaptured, IgnoreIncapacitated, PreferIncapacitated, PreferRevivers,
    PreferIT.
  Combat: UseAbilities, UseMelee, MeleeRange, KeepDistance, AttackCooldown,
    AttackIncapacitated, RetreatHealthFraction (0..0.95), RetreatDistance,
    RetreatCooldown and UseAbilitiesWhileRetreating.
  Movement: RepathInterval, IdleMode (stay, wander, script), WanderRadius,
    WanderInterval, GoalTolerance and GuardRadius.
  ThinkInterval controls script/AI think callbacks. PowerPriority: numbered
    entries whose values are ability IDs; listed powers are evaluated first
    when their cooldown, range, target and AutoUse conditions allow.
  Existing flat keys remain accepted for compatibility. Nested Targeting,
    Combat and Movement sections are easier to read and override the presets.
  The AI uses IN_ATTACK for the special ability via CBaseAbility::GetButton;
    IN_ATTACK2 is reserved for the infected claw/melee attack.
  VScript registration in scripts/vscripts/siwi/community_pack.nut contains
    the per-power callbacks. A mod can also provide OnThink, OnSight, OnStuck,
    OnTargetAcquired, OnTargetLost, OnMelee, OnRetreatStart/End/Failed,
    OnWander, OnIdle and movement/target callbacks for further control through
    the SIWI API.

Captures have their own networked attacker/victim links, separate from pounce,
tongue, ride and carry. Test both players and bots, rescuing with shove or
damage, death/disconnect/team change, expiry, wall/ledge collision and weapons
after release. This pack needs matching rebuilt client and server DLLs.
