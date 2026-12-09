# Infected sound detail audit — 2026-11-01

Compared explicit Zombie.*, HunterZombie.*, SmokerZombie.*, HulkZombie.*, ChargerZombie.*, JockeyZombie.*, SpitterZombie.*, BoomerZombie.* and Blood.* literals from Server/Exports/server.so_ALL_decompiled.cpp against project server/shared/client Terror C++.

Concrete missing common sound names: Zombie.BecomeEnraged, Zombie.ClawScrape, Zombie.HeadlessCough. Zombie.AttackMiss existed for Witch but had no common strike emission.

References and restored behavior:
- FUN_00a15170: native common precache includes BecomeEnraged, AttackMiss, ClawScrape, HeadlessCough, BulletImpact, Blood.Spurt and the Melee.Hit* contacts. ZombieManager now precaches these (plus the already used Blood.Splat).
- FUN_00a29670 / InfectedAttack start: BecomeEnraged vocalization. ChaseVictim now uses the transition bark, leaving periodic RageAtVictim to the existing arousal vocalization update.
- FUN_00a2dc00 / InfectedAttack::OnPunch: AttackMiss fallback. Current animation-event damage handler emits it only when an actual authored strike makes no valid contact, with its ordinary attack interval preventing duplicate markers.
- FUN_00a32d90: native death selects HeadlessCough for head removal. Death checks installed head-sever wound profiles and selects that sound instead of Zombie.Die.
- FUN_00a498d0: ClawScrape is associated with obstacle interaction and excludes prop doors/rotating brush doors. Current obstacle hit emits it for non-character, non-door contacts; doors and survivors retain their existing contact sound.

The previous client wound sounds remain on committed new wounds, with per-body rate limits. Blood.Splat was already wired to the HUD splatter transition; it was not blindly added every particle update. Explicit special-infected names found in this dump already occur in project C++; that is not proof their timing/channel/attenuation/lifecycle are correct. Sound-script name coverage is a search aid, not full parity validation.

Validation: source/call-site review and git diff --check. No compilation, launch or audible comparison per user instruction. Further work requires comparing animation sound markers and each looping sound start/stop, rather than adding effects without a confirmed trigger.
