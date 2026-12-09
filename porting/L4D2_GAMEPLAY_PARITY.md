# L4D2 gameplay parity: integration checkpoint

This is a checkpoint, not a declaration of complete retail parity. The local
L4D2 Linux client/server binaries and decompiled exports are the comparison
reference; the Windows x64 Terror target is the implementation under test.

## Restored routes

- Terror simulation uses the retail 30 Hz default without changing CS:GO.
- Current-command movement limits, jump hull/fatigue and velocity modifier
  prediction use shared client/server logic. Normal jumps and explicit special
  infected launches use the same jump routine.
- Hunter wall and ladder launch prediction shares the wall reflection function
  with the server (retail CLunge activation ELF 0x4ca8ef). Contact plane,
  wall window, hit/damage state and launch time are replicated/predicted.
- Jockey launch time and active leap state are predicted; capture resolution
  remains authoritative. Materialization suppresses held attack buttons until
  release on both sides.
- Smoker movement fatigue respects the ability's ownership through tongue
  retraction, rather than treating the hidden rope as the end of recovery.
- Gun deployment reconciles dual wield before selecting its animation, and
  does not artificially delay a legal shove with the primary-fire deploy lock.
- Survivor secondary slot is removed before the general death-drop route.
- Scavenge HUD prevents countdown/overtime from rearming on an outdated
  game-rules snapshot after round_end.
- The CS:GO competitive ConVar callback manager is excluded from Terror.
  A real startup stack trace showed recursive EnforceCompetitiveCVar calls at
  cs_gamerules.cpp:18336 through ConVar::InternalSetFloatValue. Terror's
  compatibility ConVar remains registered, with default zero and no callback.

## Verified integration

- Windows x64 Release client and server linked successfully with zero errors.
  Latest logs: l4d2_parity_wall_launch_client_final.log and
  l4d2_parity_wall_launch_server.log in porting/logs.
- Paired DLL deployment checked SHA-256 against both build outputs; previous
  deployed pair saved in porting/logs/parity_pair_backup_20261129_122122.
- All 58 existing source checks passed after reconciling stale assertions with
  current camera, bot path ownership, VScript destructor, timer rounding and
  the two intentionally preserved L4D3 lighting entities. The additional
  check_terror_startup_ability_round_source.py also passed.
- Real launcher: coop c1m1_hotel loaded Director/VScript, advertised four
  human slots and survived 50 seconds. Versus c1m1_hotel advertised eight
  slots and survived 45 seconds. Survival c1m4_atrium advertised four slots
  and survived 45 seconds. The harness deliberately terminated its own test
  processes after the observation window; no startup stack overflow recurred.
  Scavenge c1m4_atrium initialized the Director and LAN server, and survived
  45 seconds; client entry into a playable round was not established.

## Remaining validation

- Real multiplayer input/prediction reconciliation under latency, including
  Hunter wall chains, Jockey landing and ghost materialization, is unverified.
- Exercise all special infected attacks, cameras and animation transitions,
  map/round transitions, complete Survival and Scavenge rounds, and compare
  measured weapon timings, movement and AI against retail. A source check or
  map startup is not proof of these outcomes.
- Map resource warnings and a missing sv_spectatoridletime ConVar were seen;
  these are not declared fixed. Do not guess retail defaults or remove the
  port-specific lighting/Arcade features to satisfy a source assertion.
- The initial client build collided with another Visual Studio build; the
  isolated retry passed. Do not run two builds against the same intermediate
  output directory.

## Runtime checkpoint: mutations, hordes and finale

- The original loose script inventory contains 314 `.nuc` files. The mounted
  filesystem audit executed in the actual Squirrel VM and compiled 360 scripts
  without failure, both before and after the latest paired DLL deployment.
  Logs: `porting/logs/parity_vm_audit_fresh.log`,
  `porting/logs/parity_finale_runtime_coop.log`. Compilation does not establish
  successful execution of every map callback or dependency.
- Fresh startup queries established `SessionState.ModeName` for mutations 1, 2,
  7 and 19; base mode was coop for 1/2/7 and versus for 19. Mutation 12
  separately reached ScriptMode initialization and a live VM audit.
  Logs: `parity_mutation_matrix_summary.json` and `parity_vm_audit_fresh.log`.
- Explicit `ForcePanicEvent` input reached the real map `info_director`.
  On Atrium the 50-member queue fell to 36 while live commons held at 15.
  The shipped `c1m4_atrium.nuc` actually sets `CommonLimit = 15`; do not inflate
  it to hide a spawn placement problem. On Streets the queue fell to 29 and
  live commons reached 30; some placement retries remained.
  Logs: `parity_panic_input2_coop.json`, `parity_panic_streets_coop.json`.
- A forced real `trigger_finale` sequence on Atrium established damage before
  departure (100 -> 90 HP after 10 generic damage at vehicle readiness) and
  immunity after `FinaleEscapeForceSurvivorPositions` (100 -> 100 HP, not
  incapacitated). Log: `parity_finale_runtime_coop.json`. This is not a natural
  full-campaign completion or proof of all survivor/camera transitions.
- Both movement branches now zero infected velocity/input during committed
  escape; survivor incap/suicide and pending respiration reactions are guarded.
  The sound emitter rejects new gameplay sounds from infected sources during
  committed escape, before the engine plays them. The departure mixer preserves
  authored non-infected world cues; the victory path retains music/VOIP gates.
- `cm_InfiniteFuel` now controls replicated chainsaw consumption. `cm_HeadshotOnly`
  and InfectedFlags bit 0x800 are wired into ordinary common spawn/damage;
  survivor bot target selection prefers the head. These are source adaptations
  of the decompiled native queries and masks, not exhaustive native behavioral
  equivalence. Exceptional infected states need additional comparison.
- Release x64 server and client builds succeeded, zero errors. Both installed
  DLL hashes matched their build outputs. Prior pair backup:
  `porting/logs/parity_runtime_pair_backup_20261129_131732`.
  Build logs: `parity_runtime_server.log`, `parity_runtime_client.log`.
- All 60 `check*source.py` tests passed; zero failed. Source assertions are not runtime proofs.
- `probe_terror_gameplay.py` drives an owned local test process via authenticated
  netconsole, records fresh log slices, and asserts mode identity, panic queue
  consumption or ready/departure health contrast when requested. It never
  needs to attach to a user's existing game. Source contracts were extended in
  `check_mutation_finale_escape_source.py`.

Still open: untested mutation/gameplay callbacks and round shutdown, native
`cm_DominatorLimit`, `cm_AllowPillConversion`, `cm_AutoReviveFromSpecialIncap`,
`cm_AutoSpawnInfectedGhosts`; precise uncommon infected damage exceptions;
retail runtime population timing comparison; all Versus camera/HUD/team/score
transitions under real play; actual listening and visual tests of finale audio
and HUD. Streets also emitted a missing `C1M2_reserved_wanderers` script warning;
no loose file with that name was found. Do not assume a fabricated replacement
is retail content. `sv_spectatoridletime` remains a warning.

### Mutation startup matrix completed

All 19 shipped loose mutation scripts reached real server startup and returned
matching `Director.GetGameMode()` / `SessionState.ModeName` in the VM. The four
first probes used the preceding paired build; the other 15 used the latest pair.
- Coop: 1, 2, 3, 4, 5, 7, 8, 9, 10, 14, 16, 17, 20.
- Versus: 11, 12, 18, 19.
- Scavenge: 13; Survival: 15 (both tested on c1m4_atrium).
- Mutation 6 is absent from the 19 loose original mutation files.
Logs: `parity_mutation_matrix_summary.json`,
`parity_mutation_extended_summary.json`, `parity_mutation_atrium_summary.json`.
This is 19/19 startup coverage, not 19/19 completed matches or proof of every
mutation-specific rule. No test game is left running.

## Map I/O and rendering integration — 2026-11-29

Scope: a functional batch on the existing dirty tree, not a claim that all
795 native input records or all 62 maps have been restored. Earlier gameplay
changes remain in place. The updated extractor retains owner, field type,
address and handler evidence in `logs/l4d2_native_input_records.json`.

### Implemented contracts

- `env_fog_controller`: `Set2DSkyboxFogFactor` and
  `Set2DSkyboxFogFactorLerpTo` are FLOAT inputs, backed by independent saved
  and replicated current/target fields. ELF handlers 0x697f00 and 0x697fd0
  write +0x470 and +0x474; pending flag 0x20 and completion at 0x6987f0.
  Transitions use the fog controller timing; other fog transitions retain the
  current sky factor. World density is independent. Client receive, player
  controller transitions and view render context carry the factor and color
  to the sky shaders. A clamp at the render boundary preserves the original
  raw setter semantics. Files: `game/server/fogcontroller.{h,cpp}`,
  `game/server/playerlocaldata.cpp`, `game/shared/playernet_vars.h`,
  `game/shared/baseplayer_shared.cpp`, `game/client/c_env_fog_controller.cpp`,
  `game/client/c_baseplayer.cpp`, `game/client/viewrender.cpp`, `public/renderparm.h`.
  Existing engine sky/material-context and ShaderAPI paths already carry the
  added render parameters; no direct engine DLL change was necessary.
  `TerrorSkyLDR.cpp`, `sky_hdr_dx9.cpp` and the three sky PS2x FXC files blend
  linear sky/fog RGB before final output, retaining alpha. This is a port
  adaptation rather than a byte-identical retail shader reconstruction.
- `func_movelinear`: FLOAT ResetPosition (ELF 0x6b0c20), STRING
  TeleportToTarget (0x6b13e0); actual endpoint/fraction updates, target lookup,
  origin move and reset. `func_rotating`: VOID SnapToStartPos (0x623a20),
  stop target speed, clear stop flag, set start angles. Files:
  `game/server/func_movelinear.{h,cpp}`, `game/server/bmodels.cpp`.
  No speculative Enable/Disable aliases on CRotButton.
- `env_tonemap_controller`: FLOAT SetTonemapScale and STRING BlendTonemapScale;
  native Win32 handlers 0x100c0fb0/0x100c1240/0x100c1030, ELF handlers
  0x686a40/0x686b50. Replicated `mat_hdr_tonemapscale`, saved start/target/time
  and periodic interpolation. Direct setter does not cancel active interpolation.
  Client applies map scale at the material render boundary, without modifying
  autoexposure history. Files: `game/server/env_tonemap_controller.cpp`,
  `game/client/viewpostprocess.cpp`. Render multiplier is an SDK adaptation.
- `trigger_finale`/`trigger_standoff`: native VOID FinaleWon/FinaleLost
  notification inputs, dispatch their corresponding outputs with self as
  activator/caller and zero delay, independent of escape commitment. ELF
  0x4da3b0/0x4da380 -> 0x62df10. `game/server/terror/Director/FinaleTrigger.{h,cpp}`.
- `postprocess_controller`: native grainstrength key and FLOAT SetGrainStrength
  (ELF 0x7d2610), using existing film grain network/render path.
  `game/server/postprocesscontroller.cpp`. Top vignette remains unresolved.
- Active Hammer FGD copies in `runtime/maptools/bin` and installed
  `../game/left4dead3/fgd` corrected surgically: SetTonemapScale FLOAT,
  BlockNav VOID, grain input and FinaleWon/FinaleLost notification inputs.
  These FGD copies are ignored by Git. Existing extensions and original fog
  contracts preserved. SetMass and SetBreakable/SetUnbreakable remain on their
  proven owners only. No invented func_buildable_button entity.

### Build, tests and deployment

- Release x64 server, client and stdshader_dx9 built with exit 0. Logs:
  `logs/map_io_release_server_final.log`, `logs/map_io_release_client.log`,
  `logs/map_io_release_stdshader.log`. Compiler warnings remain.
- `tools/build_sky_fog_vcs.py` compiled 9 permutations (HRESULT 0), packed and
  checked six VCS v6 files, including distinct ps20b depth permutations.
  Final assets and hash manifest: `shader_build/skybox_fog_20261129/final_pc`;
  `shader_build/skybox_fog_20261129/compile_final_pc.log`. Initial standalone
  compiler output outside final_pc was not deployed because of duplicate combos.
- All 63 `check*source.py` regressions passed. New checks cover native fog
  contracts, native brush inputs, and compiled fixtures for factor/density,
  transition, HDR and finale contracts. Updated stale music assertion for the
  existing mission-ended OR escape-committed gate; audio not listened to.
  `logs/map_io_source_regressions_final.json` records every exit result.
- Deployed compatible x64 server/client/shader DLLs, six VCS and three FXC
  sources to the installed and runtime mirrors, 24 copies verified by SHA-256.
  Backup and per-file manifest: `logs/map_io_pair_backup_20261129_141619`.
  Server: 19842b1f506d8e8efda7c5eeaf9810f706aa613e08145f03aa79cf1e59442781.
  Client: 352fe1648352fdeda4127291b85196b634a6904f62304eb157187a9cc153e5b9.
  Shader: 2e96ead4bbfd2da9f57e155c0b6c4166b67f9c417c47d2507000577d68788406.

### Live map I/O observations

- Re-ran the 62-VMF inventory after integration. The two sky factor inputs
  no longer appear as missing I/O candidates. Remaining candidates still
  require native-owner and compiled-BSP validation; raw counts are not bugs.
- `c4m5_milltown_escape`, coop, deployed x64 pair: startup and real VM query
  succeeded. Entity lookup returned fog_storm and tonemap_global. The first
  two probe attempts exposed harness issues (VM slot setup during startup and
  missing password arguments); both were fixed in the probe, not bypassed.
- Final run `parity_map_io_storm_final_coop.json` exit 0: sky factor current,
  target, world density respectively: initial (0,0,1); direct (0.25,0,1);
  pending (0.25,0.75,1); committed (0.75,0.75,1). Real authored
  relay_storm_blendin -> (1,1,1); relay_storm_blendout -> (0,0,1).
  Tonemap direct 0.5, blend midpoint 0.75, committed 1.0. All three runtime
  assertions passed. `logs/parity_map_io_storm_final_summary.json` and .log
  are the evidence. These samples are server/VM state, not visual proof.
- Remaining native I/O work includes RefreshInitialSpawnPositions,
  CheckpointDoorOpened/Closed, PlayerClose and top vignette. Moving brushes,
  film grain and finale notification inputs have build/source evidence but
  their actual map-dispatch effects have not yet been independently measured.
  Broader mutation, navigation, natural finales, Versus and audiovisual
  parity remain open; no claims of completion from inventory or startup.
- A visual probe captured three actual game frames (0/1/0 factor), listed in
  `logs/parity_map_io_visual_coop.json`. Inspection showed different camera
  positions (outdoors, foliage, interior), so the frames are not a valid
  controlled A/B comparison. No visual parity assertion follows from them.
- An additional Atrium finale probe reached startup but initially obtained an
  invalid player script handle (GetTeam/GetHealth/TakeDamage unavailable).
  Its negative result is in `logs/parity_map_io_finale_coop.json`; it is not
  evidence that protection failed, because no valid health samples were taken.
- The second Atrium run also exposed the early host-handle issue, despite
  compiling 360/360 scripts. The probe now explicitly waits until the
  listen-server survivor is available with team 2 before caching the handle.
  Final run `logs/parity_map_io_finale_hostready_coop.json` exited 0: real
  VM audit 360 compiled / 0 failed; ready stage health 100 -> 90; departure
  stage health 100 -> 100, not incapacitated in either sample. Forced finale
  I/O demonstrates the protection gate, not a complete natural campaign finale.
  The previous two failed probe records were retained for traceability.

## Campaign checkpoint and cooperative supply conversion — current integration

- `info_director.cpp/.h`, `SurvivorCamera.cpp/.h`: VOID RefreshInitialSpawnPositions dispatches a real relocation pass. Generic survivor spawn selection, living connected survivors teleported, cached NAV area cleared, then infected ghosts re-placed through existing ghost placement. Native records 0xf4eb60 -> 0x874dc0, selector 0x8f1150 (sentinel 8), ghost placement 0x9b7570. Existing ghost sampling is a port adapter, not proven identical.
- `BasePropDoor.h`, `props.cpp`, `triggers.cpp`: directional PlayerClose respects master/ignore-use, lock and use-closes semantics, no open-door toggle on PlayerOpen; checkpoint door leaf completion calls nearest info_changelevel within 2000 units using retained activator and door caller. InfoChangelevel persists door latch, reevaluates closure, retains occupancy/valid-map/Versus safeguards, excludes ghosts. Native records 0xf4e400/0xf4e440 -> 0x854e70/0x8568b0, 0xf439e0 -> 0x7d3840; endpoint routines 0x7d5c40/0x7d6fd0, checker 0x856050. Existing 128-unit geometric association and poll remain SDK adaptations; NAV association/speech delay and linked-door propagation need more work.
- `DirectorItemManager.cpp/.h`, `l4d_weapon_spawn.cpp/.h`: cooperative 5-second conversion consumer now uses cm_AllowPillConversion and actual medical demand, NAV flow order, -500/+2000 window, visibility within 1000, existing medical supplies, third-strike and inventory. Eligible unowned/uncollected pill supplies are physically replaced with a kit or defib; successful creation precedes handle swap and old-item removal. Original spawner identity and output connections preserved; exclusion state saved. Native update 0x895890/0x895ab8, conversion 0x8951b0, demand 0x89a47a..0x89a525. Cvars native defaults 1, 50, 25 (0x3a9441/0x3a94c1/0x3a9481). Defib threshold is registered but its native consumer remains unproven; traced algorithm uses third strike. Separate VS fraction conversion 0x895bc0 remains unimplemented; do not claim competitive parity. Dynamic supply list and preserving the existing spawner rather than native replacement spawner are adaptations.
- `postprocess_shared.h`, `postprocesscontroller.cpp/.h`, `viewpostprocess.cpp`, `Engine_Post_dx9.cpp`, `Engine_Post_ps2x.fxc`: top vignette FLOAT input, key, replicated parameter, material proxy and shader blend. Native handler 0x7d2510, retail shader disassembly samples s7 at UV*0.96875+0.015625, saturates red*0.55+0.46 and applies 1+strength*(mask-1). Requires compatible new server/client and shader permutations.
- Added `check_native_campaign_nav_inputs_source.py`, `check_native_pill_conversion_source.py`, `check_native_top_vignette_source.py`. The conversion test executes extracted C++ demand/selection in a compiled fixture (not live game). All 66 check*source.py scripts passed: `logs/campaign_io_source_regressions.json` (before additional sky correction). Client Release x64 and initial stdshader C++ build exit 0; first server build failed with MSVC memory/PCH errors C1060/C1090/C3859/C1076, retry with reduced parallelism. No deployment at this point.
- `probe_terror_gameplay.py` now includes map brush and campaign I/O probes. First Fairgrounds run against prior deployed pair did not reach startup marker within 180 seconds while builds were running; no brush assertions executed. See `logs/parity_campaign_brush_previous_pair_coop.json` and `.log`. No runtime claim from this failed launch.

## Director script-value restoration (2026-11-29)

- Reproducible inventory: `tools/audit_native_director_script_values.py` and `logs/native_director_script_calls_final.json`. Native getter addresses (decompiler image base): int 0x0087a5c0, float 0x00878c20, string 0x0087d8a0, vector 0x0087d710. Found 137 direct textual call sites, 123 initially literal (102 distinct keys), four dynamic and ten with lost arguments. Recovered those ten from 0x008b8620, 0x00a5ab70 and 0x00a5eaf0, including stage key formatting and positional spawn options. Final inventory: 132 literal sites, 105 distinct literal keys, five dynamic sites, zero unresolved in this inventory and zero absent literal queries. The dynamic sites map to six class-limit keys, cumulative class quotas and custom-finale stage keys. This does not prove completeness of indirect calls or exact semantics of every retail function.
- `Director.cpp`: int/float/vector/string lookup and explicit null handling; layered script options preserved. Native integer strings use base-10 conversion, explicit null int/float/vector becomes zero. Restored NoMobSpawns, IntensityRelaxAllowWanderersThreshold, cm_WitchLimit, IgnoreNavThreatAreas consumers. `DirectorSurvivalMode.cpp`: float SurvivalSetupTime. `DirectorScriptedEventManager.cpp`: native-style PanicForever gauntlet fallback and scripted direction mask lifetime. `ZombieManager.cpp/.h`: actual admission of cumulative TotalSmokers/TotalBoomers/TotalHunters/TotalSpitters/TotalJockeys/TotalChargers quotas (native 0x0087aa30), direction count/mask selection without replacement and area filter (0x008b56f0, 0x00a5cee0). Unknown producer of retail transient NAV octants remains open; when a ported NAV has no nonzero tags, log and leave spawning unrestricted rather than deadlocking the event.
- `DirectorChallengeMode.cpp/.h`, `TerrorPlayer.cpp`, shared TerrorGameRules/SharedTerrorPlayer: reversible temporary-health decay-rate overrides, WaterSlowsMovement, voluntary team swap gate; preserve baseline convars and health-buffer anchoring. NAV and ZombieManager consumers for EnforceFinaleNavSpawnRules, ShouldIgnoreClearStateForSpawn, ZombieDontClear, NumReservedWanderers; full retail wanderer culling remains unproven. Survivor and infected bot consumers for cm_ShouldEscortHumanPlayers, cm_SpecialsRetreatToCover and SpecialInfectedAssault. The latter uses bounded approach then existing combat root, not a byte-exact reconstruction of native action classes.
- Parallel checkpoint work: NAV bounds association/door overlap, occupancy of living non-ghosts, all live doors closed, transition speech delay and gnome gate. Native Win32 references 0x1025a100, 0x1025a790, 0x102579f0, 0x10257630, 0x102555b0, 0x10255ef0, 0x10275d90. Geometric fallback remains when NAV missing. Natural transition still needs live validation.
- Verification: final 71/71 selected source and extracted-C++ regressions passed (`logs/director_script_restoration_regressions_final.json`), including production typed getter and mask/quota bodies in compiled fixtures. Release x64 server (final quota build), client and stdshader all exit 0 with TerrorNoDeploy=true; logs `director_restoration_server_quota.log`, `director_restoration_client.log`, `director_restoration_stdshader.log`.
- Shader package: top vignette PS20/20b/30 compiled 96/5760/11520 unique permutations, 192/10368/20736 reachable combinations validated, no warnings/errors; six sky VCS, nine permutations. Manifests in `shader_build/top_vignette_20261129` and `shader_build/skybox_fog_posttonemap_20261129`. Twelve files (three DLLs plus nine VCS) hash-verified and staged only in `runtime_campaign_probe_20261129`, manifest `director_package_manifest.json`. Game installation DLL hashes unchanged. No visual or audio equivalence claim.
- Isolated real game `c1m2_streets` startup and Director VM query succeeded. Audit compiled 359 scripts / 0 failures; target info_director resolved. WinError 10061 before ForcePanicEvent samples, as also seen with old DLLs. `logs/parity_director_script_restoration_runtime_coop.json` records incomplete test. No claim of actual panic behavior, script rule parity in live matches, or whole-Director parity. Versus supply conversion and other gameplay work from earlier sections remain open.

## Director functional integration follow-up (2026-11-29)

- Native NAV direction producer recovered: `TerrorNavMesh::CollateSpawnDirectionTags()` and `ZombieManager::CollateNavAreas()`. Raw ELF 0xa4c320, Compass lookup 0xa4c396, sector calculation 0xa4c48c..0xa4c517, OR setter 0x965a09; origin/forward fallback world origin/+X; native atan2(x,y), pi/8, 2pi, 4/pi, integer modulo 8. Tags occupy bits 24..26, OR preserves previous and unrelated bits, serialization masks runtime flags. Removed fail-open for masks when no nonzero tag is present: sector zero is valid. Native reset/dirty collation timing and actual authored finale spawning remain to be compared in-game. Production C++ fixture `check_native_nav_direction_tags.py` passed.
- `ZombieManager.cpp`: distinct occupied dominator classes instead of individual bodies, native strict limit < existing count (FUN_0087aa30, class table raw 0xcd1e33); cumulative class quotas preserved. Versus baseline gate retained; separate player-controlled reservations/counting still need recovery. `Director.cpp/.h`, `ZombieManager.cpp/.h`, `Witch.cpp/.h`: WitchLimit default -1, nonnegative ordinary live count cap, bride rejects exactly zero (FUN_0087a800, FUN_00a58f70, FUN_00a590a0, FUN_00a48d90); bride model flag and actual spawn dispatch, guarded by mounted model availability. Production admission fixture passed; actual mounted bride assets/spawns not yet verified.
- `Director.cpp/.h`, `DirectorChallengeMode.h`: separate MobRechargeRate integration from NoMobSpawns admission, preserve conditional second MobMaxSize read (FUN_00888550), live Tank gate/bypass and reset expired timer even if Tank blocks horde (raw 0x86af50..0x86b068; ShouldAllowMobsWithTank call 0x86b059, MobSpawnSize call 0x86afed). These extra assembly sites were hidden by truncated decompilation and show why the prior 137 textual sites are not an exhaustive native call count. Challenge availability rather than active flag for proven base/max special, common/Witch limits and IgnoreNavThreatAreas consumers. Existing Escape/Survival ownership, Apocalypse pacing and event stage policy retained as port adaptations. Production extracted C++ `check_native_director_mob_recharge.py` passed (admission, recharge, Tank, bypass, reset and cap checks); native whole-frame ordering still differs in some paths.
- Six persistent special Assault roots, dedicated retreat action, nearest mobile-human escort/regroup. Native RTTI vtables 0xd1c9a8/0xd1fd48/0xd21f08/0xd24008/0xd25fa8/0xd28168; update addresses 0xa554f0/0xa6d000/0xa80b00/0xa947f0/0xaa93e0/0xabdf40; Boomer retreat 0xa64760, stay-close regroup 0x94d793. `check_native_mutation_bot_policy.py` passed binary/source and reference-transition checks, not an engine execution. Port combat predicates, cover/escape selection and regroup radii are adapters, not retail parity. `TerrorPlayer.cpp`: scripted auto-revive uses native 5s protection (Win32 0x1032f8a0, float 0x105d2e20), victim-side Hunter release clears captor damage timer; ordinary protection unchanged.
- Cooperative medical conversion corrected to create a fresh single-count spawner with spawnflag 32768, dispatch/activate/spawn replacement before removing the old, no inherited I/O; NAV origin, exclusive lower flow and persistent exclusion corrected (raw 0x89537f..0x8954b1, 0x895522..0x895650, 0x8950cf..0x895103, 0x895288). Supersedes prior identity-preserving spawner adaptation. `director_vs_convert_pills` registered default .5; sole identified native direct caller 0x897b8a requires no player-controlled zombies at 0x897b40/45 but policy 2 requires player-controlled zombies (0x865b00 -> 0x8b3750). Do not invent a competitive conversion call; the contradiction remains unresolved. `director_convert_pills_to_defib_health` registration present, no demonstrated consuming read in inspected binaries. Demand/replacement compiled fixtures pass; no physical game observation.
- Validation of this batch: 74/74 selected source/extracted-C++ regression scripts exit 0 (`logs/director_functional_pass_regressions.json`); git diff --check exit 0 (line-ending warnings). First server build failed with MSVC C1060 compiler heap exhaustion; retry serial /MP1, Release x64, TerrorNoDeploy=true, BuildProjectReferences=false, preferred x64 tool host: 36 warnings, 0 errors (`logs/director_functional_pass_server_retry.log`); client incremental build 0 warnings/errors (`logs/director_functional_pass_client.log`). No shader rebuild. Staged only isolated runtime: server SHA256 3fcf8856a3101a11b6a27226a7fbf7bfed2bc10adf1b63af370349a4c0acdc7e, client 5bc2fd171657bbaadc44c1f5143e47ccf0eb0ed53260730e5c7124485a391ac1, all other manifest assets verified unchanged, `runtime_campaign_probe_20261129/director_functional_pass_manifest.json`, prior package backed up in `backup_director_functional_pass_20261129_171139`. External Visual Studio builds/deployments observed during this work; installed server at last pre-probe snapshot 0e3666c64bdbef3d6fe83a1c119637bf1530eeb66fad059f6f8eeed4fa128e81 differs from our isolated build. No deployment by this integration pass.
- Real isolated persistent-console probe `logs/parity_director_functional_pass_persistent_coop.json`: startup true, mode VM query true, 359/359 scripts compiled, zero console peer failures. Checkpoint entities resolved, door samples all (0,false), PP values (1,1), displaced and refreshed positions both (2630.5,4962.5,448.031); none of the three I/O assertions passed. Panic pending count remained 0 with live common count 13,12,11,9,6. Combined probe had called director_stop before panic, confounding that result; harness now resumes director before combined panic and dumps event queue/report, not yet rerun. Do not claim input dispatch or panic parity. Separate direct input/queued dispatch diagnostics needed. An external installed-game process (PID 18544 at observation) started after owned probe completed; no interference/termination. Further runtime validation blocked while that session is active. No visual/audio parity claim or deployment authorization. All-Director functional restoration remains incomplete.
## Expanded direct getter consumers (2026-11-29, source integration)

- `tools/audit_native_director_getter_machine_calls.py` and `logs/native_director_getter_machine_calls.json` record 180 direct machine calls to the four getters versus 137 decompiler-visible sites. This is a direct-call inventory, not an exhaustive function or indirect-call equivalence result.
- `Director.cpp`: native tempo transition ordering (raw ELF 0x8697e0..0x869df0), valid lead-survivor flow snapshot with -9999 sentinel (0xc1c31c), Tank/intensity versus independent flow exit, conditional RELAX flow read, explicit max/min reads before RNG (0x869c96/0x869cbc). Existing Apocalypse extension retained; remaining native sustain-entry helper at 0x968350 and exact frame ordering are open.
- `DirectorScriptedEventManager.cpp`: gauntlet movement timer script fallback, independent horde/bonus timers preserved on movement reset, repeated bonus maximum read on cap (0x8a6659, 0x8a66d4, 0x8a6716, 0x8a6751, 0x8a6770, 0x8a67a9, 0x8a67e3). Custom stage retained-prefix check precedes challenge callback (0x8a8647..0x8a8665/0x8a89c0); stage numeric/string value resolved before setup (0x8a8941, 0x8a89a6, 0x8a8a56), existing local script start retained. Native format addresses 0xcd5f0a, 0xcd5f4a, 0xcd5f76, 0xcd5f5b, 0xcd6014; stage music call 0x8a94d1. `DirectorChallengeMode.cpp`: failed callback in unchanged active scope accepts IDLE stage 9 (0x8a8a10) rather than selecting map variant; retains scope invalidation guard. These custom-stage changes postdate the executed tempo fixture and have not been validated in the VM.
- `InfectedAlert.cpp/.h`, `InfectedWander.cpp`: actual acquisition delay timer and distance/time interpolation, six ordered reads at 0xa0a5df/0xa0a619/0xa0a644/0xa0a69a/0xa0a6c2/0xa0a6ed in native InfectedAlert::Update. Near/far script overrides, RNG variance sampled at acquisition, sight transitions through alert, loss invalidates timer. Equal-distance bounds guarded defensively. Existing vision cache, combat and fast-path routing remain port adaptations; full native action/animation/suspension behavior not demonstrated.
- `DirectorMusicBanks.cpp`, `Music.cpp`: scripted MusicDynamicMobSpawnSize fallback and global living INTENSE population strict start threshold (0x9f24ba); separate local/global stop thresholds with short-circuit (0x8e2c1f/0x8e2c4e). Existing Apocalypse cap and listener scan/proximity retained; exact listener scan and audible output not verified.
- Concurrent bot integration: persistent Assault roots terminate when proven abilities missing (0xa55626/0xa80c36/0xa95188/0xaa9506). Boomer persistent retreat path, path validity/stuck/cover order (0xa64760; Win32 0x104304d0), distinct hide action 4..6s once (0xa6445b), exposure/forced retreat policy (0x104301b0/0xa64350). Survivor regroup uses ChasePath, reachable-human fallback, grounded/no-traversal exit, speech; exact native retreat selection/exposure helper and class-specific target predicates remain open. Ghost reserved class histogram includes dead/self separately from live dominators (0x960b60/0x9a2df0), both BecomeGhost selection paths gate reservations.
- Diagnostic harness: `probe_terror_gameplay.py` uses absolute game directory, unique logs/three distinct port reservations, listener PID verification and isolated direct versus queued input probe. `logicentities.cpp` fixed-target diagnostic gated by command line -terror_io_probe, server admin, cheats and listen server; not an ordinary gameplay path. Offline harness tests reported 3 passed by worker; C++ build and actual dispatch pending.
- Executed this pass: `check_native_director_tempo_gauntlet_acquire.py` compiled/executed extracted production bodies PASS; `check_native_mutation_bot_policy.py` and `check_native_ghost_class_reservation.py` PASS; `git diff --check` exit 0 with existing CRLF warnings. These are fixtures/source checks, not game observation. Previous 74/74 and 359 VM audit refer to previous source/binary checkpoints.
- Native special scheduling still differs: 0x86d42a..0x86d58c reads initial min/max and samples per class, while port uses one m_SpecialSpawnTimer; alternate branch at 0x86d5e1 and full timer consumption need tracing. Full getter arguments, indirect calls, native function parity, capture cleanup, wanderer culling and runtime map I/O remain incomplete. Prior medical uncertainty unchanged; no invented Versus/defib consumer.
- Resource blocker: external installed left4dead3.exe PID 38752 observed, not touched; free virtual memory measured 137812 KB and subsequent CreateProcess failed (spawn UNKNOWN). Latest integrated Release x64 build, isolated staging and runtime validation cannot be certified in this state. No deployment, no new shader rebuild, no new VM/gameplay/visual/listening evidence. Installed hashes observed during this pass (not guaranteed to remain current under concurrent external builds): server ceb1383006ac92628744a2a26811f848ab84f562fd58e06f326a1528acac20a5; client 5bc2fd171657bbaadc44c1f5143e47ccf0eb0ed53260730e5c7124485a391ac1; stdshader 7e2cb529231fa4e98a51a2b6d4aae845388c4ac28519610173427def458e34eb. No all-Director parity declaration.

## Special scheduler, panic and NAV integration (2026-11-29)

- The previous single-clock limitation above is superseded by production code in Director.cpp/.h: six independent class timers, dynamic slot timers and explicit EHANDLE reservations, independent shared ghost timer. Native raw ELF 0x86cb80..0x86d700, initial maximum/minimum reads at 0x86d4c2/0x86d4f2, airport offices exception 0x86d5e1, slot resize 0x87d1f0, 20-second ineligible/5-second failed-placement delays and 999-second reservation. Death release 0x871438..0x87149f calls GetSpecialSlotCountdownTime; player native index +0x3ffc (Win32 +0x4010, 0x102709dd..0x10270a0f). Port associates EHANDLE and clears reservations on death/disconnect and invalid owners. DelayNextGhostWave uses shortest slot (ELF 0x862ad0/Win32 0x10260a00), independent from shared ghost clock, called from TerrorPlayer. AddToSpawnTimer operates on slot clocks (0x869430). Apocalypse acceleration and distinct Screamer support clock retained as intentional extensions. Exact frame ordering, reservation ownership transfer/reentrancy and all mode gates are not yet proven equivalent.
- Ghost timing, reserved-class histogram and behind-spawn consumers: production TerrorPlayer.cpp and ZombieManager.cpp; ZombieGhostDelayMin/Max, TankRunSpawnDelay and SpawnBehindSurvivorsDistance connected to real paths. Ghost group versus slot defer and scrimmage sphere lifetime tested in check_native_ghost_clock_spawn_behind.py; class reservations tested separately. Complete materialization and cancellation in live Versus remain open.
- Panic scheduler raw 0x8ac060..0x8ac620: when pending commons exist, restart ten-second combat timer and drain pending if common limit nonpositive; cumulative class and aggregate quotas, PanicSpecialsOnly and PanicForever remain consumers; pause reads max then min once (0x8ac227/0x8ac241), no invented clamp or duplicate getter. Equality at countdown deadline accepted in combat-wait stage.
- NAV threat distribution (worker-3, frozen): FUN_00a62230/raw 0xa52230..0xa52a30, caller 0x97492c, ZombieSpawnRange at 0xa5237c; native first-offset formula, Versus first/next map distances, seven native ConVars, mean separation/count cap and RNG jitter, surrounding search radius 240, NOTHREAT and size >=24, OR THREAT at 0xa527e5. Port snapshots GetNextEscapeStep instead of native parent chain and preserves authored THREAT bits instead of clearing them; once-per-mesh guard prevents repeated accumulation. Multi-start choice and surrounding traversal remain SDK adapters. Native later wanderer assignment branch 0xa52872 remains open.
- Sustain-entry helper recovered: 0x869d35 -> 0x968350 -> 0x978960 (ForEachSurvivor, native string 0xc12be8). At 0x978bd0..0x978bec the living survivor's active-set vector (+0x30e8) is traversed and latent NAV population (+0x128) zeroed. OnPeakStarted invokes corrected TerrorNavMesh::RemoveWanderersInActiveAreaSet after starting the peak deadline; port uses per-player m_activeSet, preserves live entities, density and the active-set vectors. Actual engine active-set membership remains an SDK adaptation.
- Getter site ledger: tools/reconcile_native_director_getters.py verifies all 180 ELF rel32 call targets and resolves 11 previously dynamic/missing immediate arguments by six-class tables and finale format buffers. logs/native_director_getter_reconciliation.json has 135 single candidate matches, 6 ambiguous matches and 39 without exact textual match; one textual row (82, cm_VIPTarget under 0x89a650) has no same-owner machine candidate. All machine keys have source string references, not proof of consumer correctness. No assertion that the difference is 43 unique keys or that the inventory includes indirect calls.
- Executed 13/13 selected regression scripts, each exit 0 (logs/director_scheduler_integrated_regressions.json), including actual special/panic scheduler, ghost clocks, NAV direction and threat placement, player VScript API, custom finale, tempo/gauntlet/acquisition, bot policies, medical replacement, checkpoints and mob recharge. After the sustain helper edit, check_native_peak_active_population.py and updated check_native_director_tempo_gauntlet_acquire.py both compiled/executed exit 0; git diff --check exit 0 (existing line-ending warnings). These are source/extracted production C++ checks, not engine gameplay.
- Release x64 server build with TerrorNoDeploy=true, serial /MP1, /m:1, no postbuild and BuildProjectReferences=false: exit 0 (467 warnings, logs/director_scheduler_server.log); final incremental server rebuild including sustain helper exit 0 (43 warnings, logs/director_scheduler_peak_server.log). Client Release x64 exit 0, zero warnings/errors (logs/director_scheduler_client.log). The new diagnostic command terror_probe_direct_input and -terror_io_probe strings are in linked server.dll. PE imports inspected with llvm-objdump -p; both DLLs coff-x86-64, direct non-system dependencies present in isolated bin paths. No shader rebuild. Runtime network table CRC/connection and full dependency loading must still be verified in engine.
- Isolated package only: runtime_campaign_probe_20261129/director_scheduler_manifest.json, prior 12 assets verified, pair staged with File.Replace and backup backup_director_scheduler_20261129_182704. Final server SHA256 50df9e52ddc64ebc652b8e06c058ce8c63ea1e2fa106da6f39481e17876c40e4; client b107048776f4c010fedc5233dd221faf044c45d8de7dc83c6541fca6173209a2. Installed pair before/after identical (server 1f9abd62e4a0ae4c09c844fc88ad36cfee3b016ca3ac45a0b325191438d3de19; client b107048776f4c010fedc5233dd221faf044c45d8de7dc83c6541fca6173209a2). No deployment to installed game.
- Real owned listen-server tests on c1m2_streets: parity_director_scheduler_input_coop.json and log, PID 41056, ports 51758/51759/51760, VM audit 359 compiled/0 failed. The raw console contained initial false, direct accepted 1, direct true, queued false. The initial classifier rejected CRLF lines, a harness defect; corrected classify_input_io and added CRLF regression (3 offline tests passed). Reclassification of the same raw log in parity_director_scheduler_input_reclassified.json verifies both direct and queued input. Original failed report preserved.
- Second owned run parity_director_scheduler_campaign_coop.json/log, PID 24744, ports 54747/54748/54749: startup/VM/direct/queued input passed, no console peer failure. Postprocess NetProps .375/.625 and refresh displacement 2618,5150,448.031 -> 2597.5,5132.5,448.031 passed. Door states 0/0/2/0 but latch false throughout, so checkpoint association/notification remains unresolved (verify that named checkpoint_exit belongs to the target changelevel before treating this as a production defect). With director_start before panic, SpawnMob(50) was observed; pending count decreased 50->48->43->38->32 in retry logs while live commons increased 12->30. Sampled pending counts 0/32/32/32/32, live 12/30/30/30/30. Admission and partial materialization proven; at cap, remaining queue did not drain within observation, so panic completion/whole probe failed. No assertion of special scheduler gameplay, natural transition, network table CRC parity, controlled visual or audio parity. No deployment because validation remains incomplete.
- Final hash recheck after the owned probes detected an unrequested installed server.dll change to 50df9e52ddc64ebc652b8e06c058ce8c63ea1e2fa106da6f39481e17876c40e4, matching the isolated/build image; installed client unchanged. Isolated and installed server files are not hardlinks; our build logs contain no deployment/postbuild copy and the staging check had verified the prior installed hash. Cause not established; concurrent external tooling exists. Do not infer that installation is untouched at the final observation, or overwrite the installed file to undo an unattributed change. Both owned game processes cleaned up; no external process terminated.

### Retail ConVar integration and additional native consumers (2026-11-29)

- Reference: user-supplied retail console list (5,316 lines) cross-checked against native ELF constructors and actual consumers; list presence alone does not prove functionality. Movement: `director_survivor_movement_window=10.0` CHEAT, constructor 0x3a7459..0x3a7478, parent 0xfefc1c. Director now uses two ten-entry flow rings and a persistent countdown rather than instantaneous velocity; native reset 0x86a08f..0x86a0e9, bounds 0x87dbe0/0x87de51..98 (zero sentinel), interval 0x8794ef/0x879d2c, sample/mean span/lead movement range divided by window 0x879e33..0x879f1c. Exact zero-window division retained; engine timing not verified.
- Clear-and-wait: `director_clear_count=2.0` CHEAT, constructor 0x3aa028, direct integer read 0x8a9763; immediate common threshold inclusive with zero specials, boss gates, exact deadline at 0x8a979e and relaxed caps commons<=10/specials<=1. Removed unsupported port-only `DirectorFinaleClearCount` getter. `director_clear_timeout=10.0` CHEAT registered (0x3a9fe8); no direct parent/object consumer found in scanned executable; not counted as functional. Native entity population enumeration and current SDK tactical cache still differ.
- Music (worker-5, frozen): 25/8/3 `director_music_dynamic_mob_size`/`director_music_dynamic_mobstop_size`/`director_music_dynamic_scanmobstop_size` constructors 0x3a7f11/59/a1; registered `music_dynamic_attack_CI_distmax=2400` CHEAT (0x3ae815). Actual CBaseMusic consumer: global strict > start 0x9f24ba, nonneutral/visible/directional local scan 0x9f2675/0x9f28e9/0x9f2967, range 0x9f29bd, local >= z_mob_music_size (2), and ordered stop tests 0x8e2c1f/0x8e2c4e with script fallback. Removed synthetic pending flags/15/20/30-second timers; callback signatures remain no-op adapters. Directional virtual identity, local stop count producer and audible behavior unverified. Apocalypse preserved.
- Ghost cooldown refinement from preceding pass: 0x862ba9..bdf always selects shortest slot including zero defer, personal schedule excludes fake clients (0x867f20->0x41dd80), uses GetMaxSpecials virtual +0x30 (0x9b6c79), population ratio 0x9b6c9c..b6, TankRun getter 0x9b6d0b. Re-evaluation strict >3 seconds 0x9b6d13..42, shorten 0x9b6f83..91; first reservation/defer 0x9b6fa0..fcb; no repeated event. Independent clock preserved. Session/lobby counts, full native pause lifecycle and non-Tank takeover not complete. Runner modifier investigation: constructors 0x3b738d/0x3b73cd (3000/0.5, flags 0x4002), actual parent reads 0x9b732e/0x9b6cbc/0x9b736c. Needs exact lead/dominance/eligibility predicates; not wired speculatively. Scrimmage safety 10 constructor 0x3b776c and read 0x9a319e, native search/flow reference not yet recovered. Ingress/checkpoint interval constructors identified but no direct reads found; no invented use. THREAT radius/debug constructor and consumer investigation incomplete (worker-4 made no changes).
- PreferredSpecialDirection native wrapper 0xa49370..94 (getter 0xa4938e) and inlined selection 0xa4eb79 with -1 sentinel. Production automatic special spawn now uses initial direction policy, Charger 1..100 RNG, override, empty/late ANYWHERE fallback, gauntlet Tank extra five attempts, bit29-gated +18 retry, five attempts and random yaw on successful automatic placement; explicit placement and Screamer extension retained. Corrected initial direction gate to scripted manager special-respawn byte +0x111 rather than panic active. Directional candidate selection still adapts common source vectors, finalemode filtering and NAV predicates; full native source-set switch and postcreation validation remain open. Positional sets no longer cleared on ordinary CollateNavAreas refresh. Extracted fixture tests real initial policy/getter/selector and direction matching with stub collection, not actual NAV geometry.
- NAV population (worker-3, frozen): raw 0xa528a3 density, 0xa528ad..c2 route-length truncation and nearest integer, global NAV random 0xa528d0..f4, candidate predicate 0x962910, 0xa5290c latent increment, 1000 consecutive rejects with reset on accept. Generated THREAT lifecycle preserves authored/script bits, uses SDK route adapter, retains safety cap; native global clearing differs. Compass producer integrated through CollateNavAreas. This supersedes previous open wanderer assignment note.
- Checkpoint corrected probe target: mounted real c1m2_streets BSP SHA256 a1dab50408c8411b8be3656f43b17e8937a434307e34465c334b6224b013a480; destination checkpoint_entrance vs starting checkpoint_exit. Native door notification 0x7d5c40/0x7d6fd0 -> 0x66cf70 radius 2000 and direct caller/activator AcceptInput. Worker-4 fixture proves dispatch and association against BSP and production methods; no game source patch justified by old wrong-door result. Panic probe diagnostic terror_probe_panic_state is gated for owned non-dedicated cheat/admin test, checks actual stage, waves, pending/live and limit; corrected harness allows controlled intervention without changing limit. Actual destination latch and completed panic stage not verified in engine.
- Fresh integrated validation: 16/16 scripts exit 0, logs/director_convar_integrated_regressions.json. New compiled extraction fixtures: check_native_survivor_movement_window.py, check_native_finale_clear_convars.py, check_native_dynamic_mob_music.py, check_native_special_spawn_selection.py, check_checkpoint_door_dispatch.py. Special selection fixture initially hit installed clang/MSVC STL tuple compatibility; replaced fixture vector stand-in with bounded list and reran successfully, no production workaround. Historical worker tests not confused with this rerun. Subjective Director estimate 76%/24% outstanding, not measured all-site coverage or entire port. Full runtime equivalence remains unproven.
- Release x64 server build in this pass: exit 0, 884 warnings, 0 errors, 00:02:29.27; serial /MP1, /m:1, TerrorNoDeploy=true, PostBuildEventUseInBuild=false, BuildProjectReferences=false. Log director_convar_server.log. PE coff-x86-64 verified, all seven movement/clear/music ConVar names and terror_probe_panic_state string present. Built SHA256 5d4b7e8145bd34d31ea669a76b769976c635445e1ec5b3c3efa657e380c788a0. Installed server SHA256 before/after identical fac06504364c0b5ba60f7329aa36aba6a02dfbce00d249e8d6bb7610f287f974 (different from earlier recorded snapshot, cause not established; no overwrite). No package staging, deployment, client/shader rebuild or gameplay launch in this pass. Network compatibility, full dependencies and runtime behavior still unverified.
- Further read-only THREAT trace during build: actual constructors director_threat_radius=1000 (0x3bf578, object 0x1018740), director_debug_threat_placement=0 (0x3bf5b8, object 0x10186e0), director_threat_clear_radius=500 (0x3a74c0, object 0xfefba0), flags 0x4000. Radius has no direct read found in scanned executable range; debug parent 0x10186fc at 0x861981/0xa527eb/0xa52873/0xa52938; clear parent 0xfefbbc at 0x87b1ba/0x8b52ae/0x8b5500. These are newly verified static references, not yet production consumers.
### Native THREAT, ghost runner, scrimmage and music follow-up (2026-11-29)

- Reconciled dirty tree and previous artifacts before changes: 189 status entries, prior 16/16 fixture record, server Release x64 884 warnings/0 errors and SHA256 5d4b7e8145bd34d31ea669a76b769976c635445e1ec5b3c3efa657e380c788a0. Installed server initially fac06504364c0b5ba60f7329aa36aba6a02dfbce00d249e8d6bb7610f287f974. Prior isolated scheduler manifest verified all 12 entries. Existing modifications/backups and unrelated resources retained.
- Director.cpp: director_threat_clear_radius=500 CHEAT now consumed by ClearThreatPopulation after successful boss placement at its recorded NAV anchor. Raw ELF 0x8831f0, call sites 0x87b1ed/0x8b52db/0x8b5530: clear latent population only; nonseed strict path cost <1.5*radius, flags 0/team -1. SDK surrounding-area traversal is an adapter; no live infected deletion or authored flag clearing. Other native encounter call paths still need recovery. check_native_threat_clear_radius.py exercises actual production helpers and constructor/call/write evidence.
- TerrorPlayer.cpp: z_ghost_runner_spawn_multiplier_dist=3000 and z_ghost_runner_spawn_multiplier=.5 CHEAT|DEVELOPMENTONLY (raw 0x4002, constructors 0x3b73ac/0x3b73ec), actual NativeGhostRunnerDelay consumer after population scaling and before TankRun override. Native 0x9b6cbb..0x9b6cd9,0x9b71bd..0x9b739a,0x4db480/0x4db6ba..700,0x4e6550,0x8b1a90->0x880690. Eligible connected living survivors, domination/incapacitation/hanging exclusion, healthy other >5, flow difference >=3000 and squared world distance >=1440000; no runner modifier with bosses/finale/special-respawn or zero multiplier. Active time floor, independent defer. SDK client scan and position/flow adapters remain. Expanded check_native_ghost_clock_spawn_behind.py passed.
- TerrorPlayer.cpp: z_ghost_line_of_scrimmage_safety=10, raw 0x3b776c flags 0, SDK RELEASE compatibility for public visibility. Native automatic-flow clamp min(requested,maxFlowOutsideCheckpoint-safety) 0x9a319e, front/rear directional rejection with equality accepted, explicit positive flow bypass, finale/exit/team gates, 25-unit FINALE backoff, lead pointer comparison 0x9a30ad and rear selection 0x8b1ad0->0x4ff2a0. Failed front/rear searches clear stale network state (0x9a3be1..0x9a3c87,0x9a42bd,0x9a3db8). FindScrimmageFlowArea still uses SDK nearest-flow/adjacent tangent adapter instead of native route sampler 0x8be9c0/0x98fe90. Sphere path retained. Full materialization/pause lifecycle open. check_native_scrimmage_safety.py compiled actual helpers/search and passed.
- terror_nav_mesh.cpp and Director.cpp: director_debug_threat_placement=0 CHEAT actually drives route anchor debug arrows (native 0xa527ea..0xa52861, 1000 vertical offset, green, duration 9999.9), route length and target wanderer count messages (0xa52872..9b/0xa52937..56), and shuffled threat cards (0x861980). Existing deck/route adapters retained. director_threat_radius=1000 CHEAT constructor 0x3bf578 registered but no consuming read proven; not counted as functional and not substituted for native 240-unit search. Expanded check_native_nav_threat_placement.py passes debug on/off, geometry/RNG/population/lifecycle reference checks.
- Music.cpp/.h and DirectorMusicBanks.cpp/.h: recovered mob scan cadence (.1 inactive/1 active, 0x9f23b8/0x9f2472), active local callback 0x9f1f9c/0x9f23d7/0x8d8e6d, separate global INTENSE and targeted stop populations (0x8de9eb/0x8deb49..5e), pressure gate/reset 0x8e23a0/0x8e23ce, sight decay 8, slow gunfire decay 3/increment .3. Shared terror_weapon_parse.cpp/.h parses actual MusicDynamicSpeed default 0; TerrorPlayer::OnWeaponFired dispatches CBaseMusic latch (0x9c96a9; consumer 0x8e218a). Native directional virtual maps to IsLookingTowards with native relative-position quirk. Cached vision target still approximated by primary recognized threat; scan timer owner differs, second shot producer 0x9b16c8 not wired; no audible equivalence claim. Apocalypse retained. Both music and combined tempo fixtures passed.
- Fresh selected regressions 23/23 exit 0: logs/director_native_followup_regressions.json. This includes scheduler, NAV, bots, medical, clear, movement, ghost, THREAT, music, special spawn, script API, checkpoint and offline harness checks. git diff --check exit 0 (existing line-ending warnings). Not proof of all native behavior, full getter inventory, network table compatibility, or live gameplay. Subjective Director estimate remains 76%/24%; no measured percentage for entire L4D3 port.
- Own serial Release x64 builds completed successfully: server 981 warnings, 0 errors, exit 0, 00:05:27.33 (`logs/director_native_followup_server.log`), client 238 warnings, 0 errors, exit 0, 00:00:37.05 (`logs/director_native_followup_client.log`). Both used /MP1, /m:1, TerrorNoDeploy=true, BuildProjectReferences=false and PostBuildEventUseInBuild=false; no shader rebuild. Built SHA256 server 89c814b6b4e9d07dc8db9edba695b14fea9ffe12f84debfc3e405400fdf118d3, client b06941f524296701e4c502d442ebaca1e0ab35f8774023ff0cdd7c42902d5519. Both PE coff-x86-64, direct imports resolved to isolated runtime or Windows System32. Server contains the new six ConVar names, MusicDynamicSpeed, terror_probe_panic_state and terror_probe_direct_input. This verifies linkage/registration strings, not live functionality.
- Isolated package staging intentionally blocked by preflight exit 2: external MSBuild worker processes (11 instances, parent PID 42412), free physical memory 3481260 KB. Prior isolated manifest all 12 assets verified, DLLs single hardlinks, no new manifest and no replacement performed. The installed pair was unchanged immediately before/after each own build (server fac06504364c0b5ba60f7329aa36aba6a02dfbce00d249e8d6bb7610f287f974, client b107048776f4c010fedc5233dd221faf044c45d8de7dc83c6541fca6173209a2); at blocked staging preflight it had changed to 89c814b6b4e9d07dc8db9edba695b14fea9ffe12f84debfc3e405400fdf118d3 / b06941f524296701e4c502d442ebaca1e0ab35f8774023ff0cdd7c42902d5519. Cause not established; no deployment from this pass and no attempted rollback or interference with external processes. No new game launched, no runtime parity claim; corrected destination checkpoint and full assisted panic test remain pending.
- Additional read-only indirect-call triage: scanning file-backed ELF PT_LOAD segments found zero raw little-endian absolute words equal to the four getter entry addresses, and no E9 rel32 candidates targeting those entry addresses in executable segment. This does not exclude GOT/relative pointer resolution, virtual dispatch, aliases, wrappers or inlined paths. The previous 180 direct-site ledger remains a lower-bound inventory, not full coverage.

### Native special scheduler, directional collections, ghost cancellation and cached vision (2026-11-29)

- Reconciled 196 dirty status entries; preserved unrelated changes. Earlier pending ghost-clock, special-selection and music fixtures recovered successfully, then rerun in fresh suite below. Previous isolated manifest verified 12/12 size/hash entries. Initial installed and built server SHA256 F1E9148E7CEF1013CFC8EEFD1598C3F980A4796BC7AE4906E74426FCE6682BC7, client B06941F524296701E4C502D442EBACA1E0AB35F8774023FF0CDD7C42902D5519. Origin of server change since previous snapshot unestablished; no overwrite or rollback of primary installation.
- Director.cpp/.h: independent persistent scheduler counts, refreshed on UpdateSpecialSpawns; connected team-3 players, exclude dead fake clients and Tank/Witch from special count, human count independent including bosses. Native ELF 0x878f29/0x878ff6/0x879010/0x879bd0/0x879c28 and 0x86d2f7. Win32 FUN_102742e0, reset +0x1c8/+0x1cc at 0x102744d2/d8, eligibility 0x10274503..72, class 8/7 exclusions 0x1027458a/0x102745ef, increments 0x102745f4/0x1027460a; scheduler FUN_1026fa50 increments +0x1c8 on successful creation and reevaluates virtual +0x30 cap, subtracts +0x1cc for human slots. SDK IsConnected and refresh ordering remain adapters, not identical native roster machinery. Fixture check_native_director_special_scheduler.py compiles actual methods and tests dead humans/bots, ghosts, disconnected clients, bosses and limits.
- ZombieManager.cpp/.h: eleven direction-indexed cached special collections, independent two-second deadlines (ELF 0xa4dcb9..dd, 0xa4de05..35, constant 0xbfe26c); expiry equality accepted, empty sets cached, class not a cache key. Invalidate on map/round/NAV/position/mask changes; SDK extra invalidations protect pointers. Native source vectors finale +0x23c, battlefield +0x250, positional +0x264, living survivor active set +0x30e8 (0xa4db20). Dedicated sources, large-volume fallback, special-respawn battlefield and script rules implemented via existing AccumulateSpawnAreaCollection. SDK active approach union, debug/survival adapters, exact native source flags and fallback geometry not fully verified. Reference/filter jump tables 0xd1b6cc/0xd1b6a0. IT victim reference longest remaining bile timer, later wins ties (0xa52ef5..0xa52f9f), direction 2 range ref-1000..ref+2000 (0xa4d991..b1); existing sector-zero and behind-distance reads retained. GetRandomPZSpawnPosition writes candidate before validation (0xa4ec4b..5e), +18 retry preserved. New compiled check_native_special_spawn_collections.py covers cache, direction tables, source selections and IT boundary behavior, not engine geometry.
- TerrorPlayer.cpp and terrorplayerthinks.cpp: CanBecomeGhost cancels deadline on noninfected/bot/materialized eligibility loss (ELF 0x9b697c..96/0x9b69e5..fc); noninfected/materialized clear state, bot deadline only. ScheduleGhostRespawn cancels invalid reservations; PreThink requires nonnegative deadline and strict now>deadline. Expanded actual-method fixture check_native_ghost_clock_spawn_behind.py passed. Existing ghost/mode adapters retained; full native pause/resumption not restored. Further read-only trace: director_no_specials constructor 0x3a6b39..60 flags 0x4000 default 0, parent 0xff08dc consumer 0x9b6a14..1e sets pause 1 at 0x9b6a52 and cancels deadline; port CanBecomeGhost lacks that full pause/resume. z_ghost_cooldown native ctor 0x3b730d..2c default 0 flags 0, parent 0x100b51c read 0x9b3570..7b, OR mask 32 at 0x9b3589 on tempo 2/3; port consumer exists but DEVELOPMENTONLY registration differs. Do not claim complete ConVar or pause parity.
- Worker-5 cached EHANDLE target producer in shared ZombieBotVision.cpp/.h and actual DirectorMusicBanks consumer, independent scan timer, strict nearest selection, sense bit 1 inhibition, NAV fallback squared distance <40000, FOV and reset/invalidation. TerrorPlayer::OnMeleeAttack now dispatches second latch at native 0x9b16c8; fixture checks ordering after melee timestamp before weapon lookup. Native callbacks 0xa47fe1/0xa48002/0xa4801c not mapped; SDK callbacks retained. Music fixture passed; no audible equivalence claim. director_threat_radius and director_clear_timeout remain authentic registrations with no demonstrated native consuming read, not counted as functional.
- Fresh integrated 25 scripts: 24 exit 0, one extraction-fixture compile failure because new cache invalidation method absent from test stand-in. Corrected fixture and asserted invalidation count; retry exit 0. Logs director_spawn_ghost_integrated_regressions.json and director_spawn_ghost_spawn_options_retry.json preserve both outcomes. 25/25 passed including retry. Includes custom finale, script API, offline probe classifiers. No engine-equivalence claim. Subjective Director estimate remains 76% implementation/24% outstanding, not measured all-site coverage or whole-port completion.
- Read-only non-Tank takeover trace (worker-5): ELF wrapper 0x9ba710, capture 0x9df770, apply 0x9d5ea0; Win32 0x1032b500/0x10325880/0x1031aa80. Capture class, gender, health/buffer, transform, weapon/ammo, actual ability, reciprocal victims and spectators before source team change. Apply class/gender overrides during Spawn, remove newly created ability, transfer original via OnOwnerChanged (0x4c2280), restore pounce/tongue/jockey/pummel/carry links in order, fire/duck state and spectator targets, emit bot_player_replace. Generic selection 0x9d9730 uses assigned human userid in BossZombiePlayerBot+0x4304, not nearest arbitrary bot. Reverse transfer ELF 0x9bb220/Win32 0x1032b6f0. Port non-Tank TakeOverZombieBot remains teleport stub with no located callsite; ordinary Spawn/OnTeamChanged/CleanupPlayerState would consume ghost reservations and destroy active captures. No speculative implementation; need reservation producer, exact transfer transaction, secondary pummel +0x3e4c and pounce scalar +0x3e7c identities, manager +0x118/+0x398 mapping and callback ordering. Getter reconciliation 180 direct machine sites versus 137 text sites remains incomplete, especially wrappers/dynamic and indirect calls.
- Win32 assertions added to check_native_director_special_scheduler.py after the integrated run: PE section address mapping, counter resets/increments, success increment and cap virtual reread at 0x10270001/0x1027000f..1c; rerun exit 0. Own Release x64 server exit 0, 1312 warnings/0 errors, 00:07:18.16 (logs/director_spawn_ghost_server.log), client exit 0, 167 warnings/0 errors, 00:00:30.76 (logs/director_spawn_ghost_client.log); serial /MP1 /m:1, TerrorNoDeploy=true, BuildProjectReferences=false, PostBuildEventUseInBuild=false, no shader rebuild. Built SHA256 server 220d94068bfa6301cf54599fdd9f8d7a2754752621f4940b22edf59b01ff4111; client 7f556b8ab15d7d3eac182badcf1c593a5b042f5bca7a942c7026bf05999cc723. Both PE coff-x86-64, direct DLL imports found in isolated root/bin/x64/game bin or System32; server diagnostic strings and ConVar/weapon parse strings checked. Installed before/after both builds and staging unchanged (director_spawn_ghost_installed_before/after_server/after_client.json). No network class table compatibility claim yet.
- Isolated staging completed with no external game/build processes at preflight, memory above threshold. Verified old manifest 12/12 and single hardlinks, copied both original DLLs to backup_director_spawn_ghost_20261129_203327, replaced only isolated pair with verified hashes using os.replace and rollback on exception, generated director_spawn_ghost_manifest.json (12/12); original manifest and shader/VCS assets preserved. No primary installation deployment.
