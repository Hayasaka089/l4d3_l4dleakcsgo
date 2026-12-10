# L4D2 follow-up bugfix batch — 2026-12-09

## Implemented

### Community issue #551 — preserve survivor max health
- `game/server/terror/playerchangelevel.cpp`: save `maxHealth` for survivor PlayerSaveData and restore it after every transition respawn path, including the dead-survivor path. Missing key is ignored; scenario restarts intentionally do not save it so they retain the normal default.
- `game/server/terror/terrorplayer.cpp`: `SurvivorReplacement` now copies `GetMaxHealth()` and restores it after the replacement player joins/spawns, before restoring current health. This covers bot/player replacement (`IDLE` / `jointeam`) without altering zombie replacement data.
- Reference: https://github.com/Tsuey/L4D2-Community-Update/issues/551

### Community issue #544 — explosive stumble while Witch child action is active
- `game/server/terror/zombiebot/witch/behavior/witchburn.cpp` and `witchattack.cpp`: child actions previously consumed `OnInjured` and returned `TryToSustain`, preventing the parent WitchBehavior blast-stumble path from running. Both now apply the same `DMG_BLAST` + damage-ratio (>0.5) threshold, injured speed limit, head aim and `InfectedShoved` suspension as the parent behavior.
- Reference: https://github.com/Tsuey/L4D2-Community-Update/issues/544

### Community issue #554 — gascan spawner count
- `game/server/terror/itemweaponspawn.cpp`: `CWeaponSpawn::Spawn` now initializes `WEAPON_GASCAN` spawners to exactly one item. `SF_ITEM_PICKUP_INFINITE` still controls whether the pickup count decrements, so infinite spawners remain infinite while normal spawners dispense one can.
- Reference: https://github.com/Tsuey/L4D2-Community-Update/issues/554

### Valve issue #8260 — early map reload / queued material system
- `engine/gl_screen.cpp`: moved `Host_AllowQueuedMaterialSystem(false)` ahead of the `scr_drawloading` early-return guard in `SCR_BeginLoadingPlaque`. A second BeginLoading call while the previous plaque is still visible now still serializes QMS before the reload's map-geometry path. The existing loading-complete path re-enables QMS according to `mat_queue_mode`; no forced permanent single-thread mode was introduced.
- Reference: https://github.com/ValveSoftware/Source-1-Games/issues/8260
- Scope note: the report's tested retail client was 32-bit Windows; this project's matching engine path was patched and compiled for Release x64. No runtime reproduction has been run in this session.

## Triage — intentionally not changed
- Community issue #549 (random Uzi/silenced-SMG firing audio stutter) has no reproduction steps. Retail sound-script entries for `SMG.Fire` and `SMG_Silenced.Fire` exist and use `CHAN_WEAPON`; no defensible code-side cause was established, so no sound levels or cues were invented.
- Community issues #567 (hang after intro), #568 (VSync stutter), and #569 (Beat the Rush achievement) have insufficient reproduction detail for a safe code patch.
- Valve issue #8178 (incapacitated survivor body_yaw) already has a prior targeted pose-range implementation in `terrorplayeranimstate.cpp`; it was not duplicated or broadened without validating actual model pose ranges at runtime.

## Release x64 compile validation
All isolated translation-unit builds returned exit code 0:
- `game/server/terror/playerchangelevel.cpp`
- `game/server/terror/terrorplayer.cpp`
- `game/server/terror/zombiebot/witch/behavior/witchburn.cpp`
- `game/server/terror/zombiebot/witch/behavior/witchattack.cpp`
- `game/server/terror/itemweaponspawn.cpp`
- `engine/gl_screen.cpp`

`engine/gl_screen.cpp` emitted existing warnings C5205 (`ICvarIteratorInternal` non-virtual destructor) and C4456 (local `pRenderContext` shadowing); neither warning is caused by the loading-queue change. `git diff --check` passed on the six touched files. SHA-256 before/after values and compile logs/response files are retained in `porting/backups/l4d2_followup_maxhealth_witch_20261209/`.

## Deployment/runtime
- No full DLL link, deployment to `../game`, or runtime test was performed. Other MSBuild work was active in the workspace during the session; isolated object compilation was used to avoid touching the user's installed game or colliding with project outputs.
- No Steam retail installation, VPK, sound cue, particle asset, host/netchan subsystem, or networking protocol was modified.
