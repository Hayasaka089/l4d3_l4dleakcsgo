# Survivor body-region damage

Advanced lobby: Survivors use Hitbody (survivor_hitgroups).
Server ConVar: survivor_hitgroup_damage, replicated, default 0, bounded 0..1.

The active CSS bridge already traces model hitboxes and records hit group, hitbox,
physics bone and bone-local impact. Those are retained in both modes. Only the
survivor damage/reaction switch is gated. With the option enabled, bullet hits
use the existing Counter-Strike multipliers, also present in cstrike15/cs_player.cpp:
head 4, stomach 1.25, legs 0.75, chest/arms 1. Other traced damage to survivors
uses the generic branch. Infected and the original CSGO build remain unchanged.
Friendly fire permission/scaling still runs through the existing damage rules.
This does not add armor, helmets or CSGO weapon-specific headshot coefficients.

Decompilation reviewed: Server/Exports/server.so_ALL_decompiled.cpp,
server.so_index.txt, functions.csv and TerrorPlayer/CTerrorPlayer_methods.txt.
These exports did not resolve a named CTerrorPlayer::TraceAttack body. Therefore
uniform survivor damage here is a requested policy, not a verified reconstruction
of L4D2's exact implementation. Hitbox geometry comes from the survivor models;
disabling region scaling does not remove collision geometry.

Launch persistence: removed forced -windowed -w 1280 -h 720 from the Terror
Visual Studio launch profiles and their generator. Explicit user launch overrides
still take precedence over saved video settings. Standalone restart persistence
has not been tested; investigate further if it also occurs without those flags.

Validation: advanced-lobby resource/localization validation, 18 options, 3 pages.
No compilation or in-game testing performed, as requested.
