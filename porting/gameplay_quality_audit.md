# Gameplay quality audit — 2026-10-26

Active user objective: survivor cinematic light/flashlight, missing viewmodel arms,
Charger damage and animations, Hunter/Charger effects and sounds, Tank collision,
and doors damaged by firearms/claws and destroyed by a Tank melee hit.

## Changes awaiting build and runtime verification

- `ClientTerrorPlayer.cpp`: initialize projected light `m_FarZAtten` alongside
  `m_FarZ`, matching `flashlighteffect.cpp`. CSGO's `FlashlightState_t` constructor
  leaves both fields unset; the cinematic subclass previously set only one.
- `TerrorPlayer.cpp`: advance living player studio animation before the existing
  base PostThink event dispatch. CSGO base PostThink has StudioFrameAdvance
  commented out; Terror bypasses the CS player animstate and neither Terror nor
  the multiplayer animstate advances the root studio clock. No second dispatch
  was added. This restores the clock used by Charger hold/pound transitions and
  authored impact events; runtime timing still needs validation.
- `TerrorViewModel.cpp`: stop assigning survivor enum values to arbitrary model
  bodygroup indices every frame. Model QC owns those indices. Character arms
  continue to be selected through the existing separate addon model mechanism.
- `l4d_infected_claws.cpp`: Tank low attack respects world/prop obstruction
  before supplying an explicit victim. Models missing both hand attachment and
  hand bone use the existing claw hull sweep instead of dropping all contacts.
- `props.cpp`: under TERROR only, a positive Tank club hit raises damage to at
  least the remaining/max health of a door already marked breakable. Explicit
  unbreakable doors still reject damage. General door damage admission and
  compatibility with L4D2 map spawn flags still require review.

## Decompiled evidence inspected

`C:/ReverseEngineering/L4D2/Server/Exports/decompiled/by_class/CTerrorPlayer.decompiled.cpp`,
function `FUN_009dde30`, event 0x46: emits ChargerZombie.Pummel, constructs club
damage (0x80), damages the captured victim, invokes chargerpound speech while
alive and shakes the screen. Events 0x47 and 0x48 supply vocalization and sound.
Current CCharge::OnPoundImpact follows those operations; do not add periodic
damage on top of authored events without proving an event-path defect.

## Validation in progress

MSBuild Release/x64 started for server and client. Logs:
`porting/gameplay_quality_server_build.log` and
`porting/gameplay_quality_client_build.log`.
Tool sessions at handoff: server 48014, client 7643. Both still reported running
on the last poll. Re-poll these handles before considering another build.
The Tank/door edits were made after starting the server build; an incremental
server build is necessary after it finishes to cover all edits.

No gameplay verification claimed yet. Still required:
inspect addon lifetime/visibility after switching, domination and revival;
verify light rendering; verify Charger paired activity and event timing;
audit Hunter/Charger effects and precaches; test Tank contacts/doors; inspect
firearm and slash door damage and breakable spawn setup. Preserve full scope.

## Verified compilation and further door compatibility

- Both initial dependency builds were explicitly cancelled to avoid competing
  dependency builds. Direct target builds (BuildProjectReferences=false) then
  reached changed sources but failed with C1902 in the restricted environment.
- Repeating with system build access resolved C1902. This exposed two C2446
  errors in new door MAX calls (distinct CNetworkVar wrapper types); fixed with
  explicit int conversions and repeated compilation.
- FINAL: client and server Release/x64 both compiled AND linked, exit 0. Logs:
  `gameplay_quality_client_verified.log`, `gameplay_quality_server_verified.log`.
  No build sessions remain live. Dependencies were reused, not rebuilt; these
  results do not prove a clean full-engine build or gameplay correctness.
- Door spawn now recognizes nonempty authored door_options damage stages as
  breakability metadata under TERROR. CSGO's generic chunk test can zero health
  before door-specific stages are loaded. Breakable doors restore damage
  admission and use 300 health only when no positive health survived base spawn;
  positive existing health is preserved. SetUnbreakable still disables damage.
  Checkpoint doors have a separate classname and are not changed by this branch.
- No blanket particle additions yet: client FireEvent delegates particle events
  to the base parser, and the models may already author these effects. Inspect
  actual model events/PCF mounting and runtime dispatch to avoid duplicate trails.

Next: inspect deployed content, effect events and addon visibility; launch/test
the compiled game before claiming runtime fixes. The overall goal remains active.

## Model event audit and launch probe

- Added read-only `tests/audit_special_model_events.py`, resolving installed
  mounted animation MDLs from loose files/VPKs. Ran successfully: 89 Hunter
  sequences, 49 Charger sequences. Full evidence: `logs/special_model_events.json`.
  Hunter launch sequences author leap dust at cycle zero; Charger charge authors
  motion blur at cycle zero. Pound sequences author impact at roughly .56-.60;
  PUMMEL only authors sound, confirming no damage should be attached to that hold.
- Found a separate registration defect in shared `animation.cpp`: new private
  events received an index but not EventList_GetEventType flags, unlike the
  already-registered branch. Installed model events store type 1024 alone.
  Server dispatch rejects events lacking AE_TYPE_SERVER. Added the missing flag
  in the new-private branch under TERROR, preserving original CSGO behavior.
- Recompiled and linked BOTH x64 targets successfully, exit 0. Logs:
  `gameplay_quality_client_events.log`, `gameplay_quality_server_events.log`.
- Copied those DLLs into `../game/left4dead3/bin/x64`. Prior playable DLLs saved
  in `porting/gameplay_quality_previous_dlls`. Build postevents also update runtime.
- Real launcher probe with `+map c1m1_hotel`, 45-second bounded timeout ran and
  remained alive until the probe explicitly stopped it. Report:
  `logs/launch_game_x64_report.json`. This is startup evidence, not proof that the
  map reached playable state or any attack/light/particle behaved correctly.
  Report still correctly says gameplay_verified=false. Missing sound-script and
  scene warnings remain for review. No live build or launch sessions remain.

## Extended launch and addon visibility

- Repeated real launcher probe for 120 seconds, latest report overwrites
  `logs/launch_game_x64_report.json`. Map processing advanced to VScript mapspawn
  and exposed `the index 'Director' does not exist`. Probe stopped its own
  process at timeout. This still does not establish a playable map.
- Added CDirector::RegisterScriptInstance and call before mapspawn under TERROR
  in vscript_server.cpp. BeginScript reuses the same registration. The prior
  code registered Director only from BeginScript, too late for mapspawn.
  Server build for this fix currently running: session 25472;
  log `gameplay_quality_server_director.log`. Re-poll before rebuilding.
- SetWeaponVisible now checks which weapon owns the weapon viewmodel before
  altering shared arms. Showing a weapon resolves its addon again on the server;
  weapons with integrated hands retain no addon. Client predicted visibility
  checks the same script/fallback eligibility instead of reviving stale arms.
  First server build exposed GetWeapon being client-only; corrected to shared
  GetOwningWeapon. Both final arms builds compiled and linked exit 0, logs
  `gameplay_quality_client_arms.log`, `gameplay_quality_server_arms.log`.
- Latest arms client/server binaries are built and copied to runtime by their
  postevents, but playable ../game still has the earlier event-fix DLLs. Deploy
  latest pair after the Director build succeeds; do not overwrite the earlier
  backup in gameplay_quality_previous_dlls. Repeat map probe to verify mapspawn
  registration and continue actual gameplay validation.

Follow-up: Director server build completed and linked successfully, exit 0.
Session 25472 is terminal. Latest arms client and Director server DLLs have now
been copied to playable ../game/left4dead3/bin/x64. No sessions remain live.
Next action is the mapspawn verification probe with these deployed binaries.
