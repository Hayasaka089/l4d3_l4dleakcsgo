# Integral mode parity evidence — 2026-11-30

This is a progress ledger, not a declaration of complete Steam L4D2 parity.
All paths below are relative to /l4d3-csgobranch unless otherwise stated.

## Verified implementation

- game/client/terror/hud/ScavengeTimerHud.cpp: client.so original
  FUN_008450c0 gets the survivor team's actual score (FUN_004f1880,
  team 2), then displays score + remaining cans (FUN_004f09e0).
  The port previously used goal - remaining and displayed a fixed goal.
  Corrected those values while retaining the official VGUI controls.
- game/client/terror/hud/ScavengeProgressHud.cpp: original client.so
  FUN_00844370 reads ItemsCollectedDigits from the survivor-side scored
  cans (FUN_004f1880) and ItemsGoalDigits from the separate authored goal
  (FUN_004f09f0). The port formerly displayed goal - remaining for
  collected; it now uses the replicated scored cans, including flipped
  teams, with unchanged retail progress drawing and .res.
- porting/tests/check_scavenge_progress_score_native.py: reads Steam
  HudScavengeProgress.res and native client.so, executes production score
  assignments under divergent score/remaining values and team changes:
  PASS. Selective Release x64 compilation: EXIT 0, compiler invoked,
  porting/logs/check_scavenge_progress_native_score_20261130_client_terror_hud_ScavengeProgressHud_cpp.log.
- porting/tests/check_scavenge_timer_score_native.py: original Steam
  HudScavengeTimer.res, client.so comparison and compiled production score
  block with changing goals, remaining cans and flipped teams: PASS.
- porting/tests/check_survival_round_lifecycle_executable.py: executed
  actual Survival setup/map panic, start event, end/records/end event,
  delayed results and restart methods under deterministic fake services:
  PASS. This is not a full running game.
- porting/tests/check_scavenge_score_transaction_executable.py: executed
  Director score transaction through inactive, first-half, second-half,
  new-round and scripted-mode states: PASS.
- porting/tests/check_scavenge_round_decision_executable.py: executed
  original port OnRoundEnd through halftime, second half, scored/no-can
  tiebreak, best-of-three match completion, freeze and idempotency: PASS.
- porting/tests/check_scavenge_pour_chain_executable.py: composes three
  actual production methods in one C++ transaction:
  CDirectorScavengeMode::OnGasCanInserted,
  CDirector::IncrementTeamScore and
  CDirectorScavengeMode::OnTeamScoreIncremented. Tests objective decrement,
  survivor-side score, team flip, score-tied event, bonus and expired-time
  recovery, rejected spectator/inactive attempts and scripted-mode callback:
  PASS. Engine services and player state were deterministic doubles; no
  physical gas can was interacted with in a game process.
- porting/tests/check_vote_round_restart_once.py: executable regression
  confirms one voted same-map restart and one voted changelevel: PASS.
  No source change was needed; a preliminary double-call suspicion was
  overlapping inspection output, not duplicated production instructions.
- porting/tests/check_versus_round_score_executable.py: compiles and
  executes real Versus Director OnRoundStart/OnRoundComplete methods for
  two halves, persistent score accumulation, HUD dismissal, tiebreak
  gating, idempotency and shorter finale result delay: PASS.
- porting/tests/check_mutation_convar_transition_executable.py: executes
  actual ChallengeMode mode convar apply/restore functions for inherited
  base and custom modes. Tests restore across mode switches, original
  baseline preservation, exclusion of mp_gamemode overrides, and health
  buffer reanchor under pain_pills_decay_rate changes: PASS.
- porting/tests/probe_terror_gameplay.py: added isolated-concurrency
  checks requiring a separate porting/ game root and write paths, and
  verifying ownership of every pre-existing process. Default behavior
  continues to refuse tests next to any running L4D3.
- porting/tools/stage_retail_hudlayout.py: found the exact original
  HudScriptedMode block in the mounted Steam L4D2 update
  scripts/HudLayout.res. The current L4D3 installed layout lacks that
  entry and logs that the HUD element has no layout resource. Staged
  only the native block in runtime/left4dead3/scripts/HudLayout.res,
  preserving all other bytes of the user's existing layout. The game
  installation was not modified while a foreign L4D3 session was live.
- porting/tests/check_retail_hudlayout_scripted_mode.py: verifies byte
  identity with the Steam update entry, precise preservation of the
  original L4D3 layout, original HudNumbers font, idempotent staging
  and continued presence of custom transition_stats: PASS.

## Builds and validation

- Full Release x64 client build/link: EXIT 0,
  porting/logs/integral_20261130_client_scavenge_score_x64.log.
- Full Release x64 server build/link: EXIT 0,
  porting/logs/integral_20261130_server_rounds_x64.log.
- Selective native ScavengeTimerHud.cpp Release x64 compilation: EXIT 0,
  porting/logs/check_scavenge_timer_native_score_20261130_client_terror_hud_ScavengeTimerHud_cpp.log.
- Fourteen preexisting/new regression checks: 14/14 EXIT 0;
  porting/logs/integral_rounds_*.py.log. git diff --check: EXIT 0.
- Final phase-2 regression rerun (including both new Scavenge HUD panels,
  combined pour chain, Versus halves, Survival lifecycle, mutation convars,
  retail HudLayout staging, videos/events and prior regressions):
  **22/22 EXIT 0**. Machine-readable results:
  porting/logs/integral_phase2_validation_20261130.json; individual logs
  porting/logs/integral_phase2_*.py.log. Python syntax EXIT 0 and whole
  working-tree git diff --check EXIT 0. This is not actual gameplay evidence.
- New independent dynamic Scavenge progress, Scavenge round decision,
  Director score transaction, Versus two-half completion, mutation
  convar lifecycle and voted restart fixtures also returned EXIT 0.
- Built client SHA256 7699F11BDB17B2692177ECF736C6677924E5BEA70B9D7835556002BF887ECC54.
  Built server SHA256 3725FBE154C65B9DED49D422155EC516380E28F908C9C546A9C7CF3AB8281EDB.

## Real-runtime limits and safety

- A preexisting user game PID 19204 ended without intervention. Later a
  new user session PID 47168 started in the primary game root. A guarded
  client deployment attempt refused before copying because that session
  was active. A subsequent check showed the installed client already
  matched the built client; the aborted attempt did not install it and
  no installation provenance was inferred.
- The later primary game session PID 47168 was still present at the last
  check. Retail HudLayout asset remains staged, not deployed. Its
  original installed SHA256 is aa96b34ab5ec0621cf5afbecd42408a0858016766cdf09d58b7fef8dbdefaa1e;
  staged SHA256 is 387d9d05de3d6e319e81d00f32757adc453afe340e318df1015b61ea7f816cc8.
- The most recent ScavengeProgressHud.cpp correction has a passing
  selective compiler check but was **not** included in the earlier full
  client link. Rebuild/link and deployment require a safe no-conflict
  window, and visual verification is still missing.
- Compiler/linker processes were absent at cleanup. Only two disposable
  check-specific client.pch intermediates (ScavengeTimer and
  ScavengeProgress; approximately 145 MB each) were removed. All test
  sources, fixtures, logs and production DLLs were preserved.
- A separate isolated runtime was backed up, staged with checked built
  client/server and 22 synchronized core DLLs. It crashed before map
  initialization with 0xC0000005: first engine.dll_unloaded, then tier0.dll
  after core DLL synchronization. This does not prove a Survival defect.
- Full real gameplay (Versus halves/handoff, Scavenge pouring/overtime,
  Survival wipe/records, Coop/Realism checkpoints/finales, mutation rule
  restoration), visual screenshot parity and audible synchronized
  MP4/BIK sound remain unverified.
- Previously observed real starts of five base modes, mutation1 and
  25 mutation/community transitions demonstrate only mode initialization.

## Experience corrections — 2026-11-30, subsequent phase

- Campaign defeat: Director now owns `mission_lost`, the restart request and
  one-shot latch for all detection routes. GameRules Think/PlayerKilled no
  longer duplicate side effects. Actual extracted methods, player_death/Think
  routes, delayed fade and existing defeat predicate passed executable fixtures;
  empty team, living incapacitated human rescue, all-bot policy and mode
  separation covered. Exact retail defeat timing and full rendered restart
  remain unverified.
- Character wetness: round_start invalidates the per-proxy moisture epoch and
  cached wetness/scorch state even when entity handles and global time persist.
  Actual extracted cache and sampling logic passed a two-material restart test;
  new rain/water exposure and user controls remain intact. No rendered shader
  comparison yet.
- Versus score categories: retail client.so FUN_0089a960 and CRC-checked
  Steam scoreboard resources establish hidden/disabled initial category controls.
  VersusHud.cpp now enables and reveals survival/defib breakdowns at their score
  animation stages, with native count x value format. Existing snapshot reset
  and manual progress drawing preserved. No screenshot parity claim.
- Infected spectator clock: FUN_0085a9f0, FUN_005d63b0 and FUN_00800b40 /
  FUN_0080b310 establish observer-state gating, absolute player-resource deadline
  and integer truncation. CTerrorSpectatorGUI consumes that deadline, while the
  teammate timer remains unchanged. Server reservation occurs on death, not
  after the camera; the actual reservation fixture confirms elapsed camera time
  cannot restart it. Death camera duration and spawn rules were not changed.
- Orator: sceneentity.cpp now notifies CFlexExpresser on scene completion, as
  already done for players/NPCs. This closes the missing postponed-followup
  callback. Actual extracted completion and dispatch paths passed, including
  no duplicate dispatch. Installed soldier1/soldier2 rules match Steam update;
  loose orator_blank.vcd matches Steam (SHA256 7ED864FBF7798DA5D61A7C19E86D657703A689F1A247A6E4D7DC97382FD1C9ED).
  The scene contains an inactive 0.1-second speech channel. Retail Plan B rules
  genuinely include both THEN ANY and THEN ALL branches; do not force ALL or
  replace customized survivor scripts. Actual bridge/radio playback and all
  dialogue branches remain unverified.
- Concurrent crawl change had client C3861 (server-only ToTerrorPlayer at
  gamemovement.cpp lines 2107 and 2253). Added CLIENT_DLL-specific cast matching
  existing shared movement convention; preserved the concurrent crawl math.
  This is a compile compatibility fix, not ghost movement parity.
- 18/18 executable/resource regressions EXIT 0, final manifest
  porting/logs/integral_experience_validation_20261130.json. The defeat predicate
  fixture initially extracted a client stub; corrected to select the actual
  server method and reran successfully. No source change to that predicate.
- Seven production translation units passed isolated MSVC Release x64 checks:
  Director, TerrorGameRules, entityoriginmaterialproxy, TerrorClientMode,
  VersusHud, TerrorSpectatorGUI and sceneentity. Full incremental client build
  initially failed on concurrent crawl casts; corrected and linked EXIT 0
  (integral_experience_client_retry_x64.log); full server build EXIT 0
  (integral_experience_server_x64.log). Built DLL SHA256 client
  1BF5CA5A17FFBF0929BBD79A35F8DD247978FB64DEB65EC15E0980AE787B82A0;
  server 247E120A3168B159DDB5EBD21EB88639DC7B6656134E570886A66F78E34EC6FD.
- User game PID 41404 and concurrent compiler processes were not interrupted.
  Disk reached 118 MB; removed only three completed check-specific PCH files.
  Once idle and with free space recovered, guarded deployment verified source
  and installed hashes, kept already-matching client, backed up and copied only
  server.dll and authored HudLayout.res. Backup:
  porting/deployment_backup/integral_experience_20261130-114150.
  Manifest: porting/logs/integral_experience_deployment_20261130.json.
- REAL runtime: primary game root, Survival c1m4_atrium, render/shader API
  enabled, persistent console; owned PID 43148; startup and VScript query true,
  survival_start command and survival_round_start event true, EXIT 0. Only own
  instance cleaned up. Log/result:
  porting/logs/parity_integral_experience_20261130_survival_survival.json and
  corresponding .log/.stdout.log. Installed module and HudLayout hashes verified
  again afterward. Full round completion, screenshots and audible A/V not tested.
- No proven new Boomer vomit collision or ghost movement behavior correction in
  this phase; remain open. Overall five-mode/mutation gameplay parity remains
  incomplete. Do not infer visual/audio parity from builds, fixture passes or
  the successful Survival start.

## Remaining-defect integration pass (2026-11-30)

- Preserved the previous experience-phase results as historical evidence, not current binary provenance. An external Visual Studio build changed both build/install hashes during this pass. No external process was stopped, no DLL or retail resource was copied, and no user setting was altered.
- Boomer: `Vomit.cpp` secondary FlyThink sweep now uses the original zero-extents ray contract in the local decompile export FUN_004e5b60; collision dispatch requires fraction < 1 and a non-null hit entity. The main movement physics box, owner/self filter, mask 0x02004003, OnCollide and valid solid/window/moveable/monster hits remain. No universal obstacle bypass and no boomer_vomit_hit event recreation. The export is reference evidence, not a fresh symbol match against the current Steam executable.
- Response queue: `ai_speechqueue.cpp` THEN ALL copies the concept and assigns the recipient speaker before criteria collection. After deferred criteria merge, derived criteria are recalculated as in THEN ANY, preventing stale inferred Subject distance and cross-recipient speaker mutation. Both retail C5M5 Plan B branches (THEN ANY and THEN ALL) are retained; no scripts/lines invented. Bridge scene playback and actual survivor speech remain unverified.
- `check_vomit_secondary_ray_executable.py` and `check_then_all_recipient_context_executable.py` compile extracted production code against deterministic fixtures and pass; the trace/expresser adapters are not gameplay. Existing `check_boomer_vomit_source.py` static replication/emitter/cleanup check also passes. Full `git diff --check` EXIT 0 (existing CRLF conversion warnings only). Exact exit codes/logs: `porting/logs/integral_remaining_validation_20261130.json`.
- Both changed production translation units compiled selectively in isolated MSVC Release x64, EXIT 0, compiler invoked. Logs: `porting/logs/check_integral_remaining_20261130_server_terror_Abilities_Boomer_Vomit_cpp.log` and `porting/logs/check_integral_remaining_20261130_server_ai_speechqueue_cpp.log`. This does not establish a new DLL link or deployment.
- Reviewed mounted Steam Versus resources using base -> DLC1 -> DLC2 -> DLC3 -> update replacement. The 600-unit centered container, 474x177 background, authored team panels and separate scalable image controls agree with the existing resource ownership. No new demonstrated geometry patch; screenshots remain required. Native ghost defaults z_ghost_speed=450 and z_ghost_friction=1.5 already match the local ELF registration strings; no approximate tuning or new movement parity claim.
- Environment: external compiler/linker workload reduced disk free space to about 203 MB and shell initialization failed with 0x800705AF (paging file too small). Disk subsequently recovered, permitting the two isolated compiles. A separately owned L4D3 session PID 45636 remained active. Final full DLL link/deploy and actual game tests deferred to protect that session and avoid further resource contention. Last observed matching built/installed SHA256 values (external output, not certified to include these patches): client E1D7929ED7F44D200C6457A0661727E83D05D68B62E2E6B5538EBE791C445021; server 810DEFC9C79A4F0A57F68C763CC8B0B69C39FFBA208C89BD971076A5B3112714.
- OPEN: runtime Boomer wall/clip/grate scenarios, ghost movement and deathcam timing, C5M5 radio/dialogue playback, defeat/restart and Character rain/water render, full five-mode/mutation cycles, comparative HUD screenshots and audible synchronized MP4/BIK output. No full parity declaration.

## Spectator layout, revive impact and living-dialogue integration (2026-11-30)

- Reconciled previous integration: source workspace contained 375 dirty entries at start; retained all unrelated changes. Previous DLL hashes matched the external build reported in the remaining-defect pass. PID 45636 was still active initially; available virtual memory was about 600 MB. Did not interfere. After process disappeared and resources recovered, proceeded with serial builds.
- Spectator layout: Steam Win32 client reference FUN_102cc950 applies split-screen conditions and exclusive Scavenge timer/can overlap conditions and assigns the `SpectatorTarget` font after loading the resource. Port was enabling both overlap keys without split-screen selection or applying the original spectator font. Added `game/client/terror/hud/spectator_layout_conditions.h`, wired `TerrorSpectatorGUI.cpp/.h` to derive/invalidate layout from effective conditions and assign the original scheme font. Preserved original three `.res` files; verified Steam resource coordinates for infected status (14/78/93). Actual helper fixture executes 32 combinations; no screenshot parity claim. Mode/timer admission relies on existing HUD ShouldDraw adapters, not a verified complete retail split-screen pipeline.
- User additional priority: ground revive interruption must exempt only bot helpers, not bot recipients. Existing OnTakeDamage_Alive implementation contained an earlier explicit nonretail bot-recipient exemption. Removed that exemption in `game/server/terror/TerrorPlayer.cpp`; preserved native branch ELF9c7310..9c73e1, helper IsBot, damage masks, non-null attacker and survivor teams. Positive eligible impacts on the downed recipient interrupt human helpers even when recipient is a bot. Death, ledge, other invalid-state cancellation and ordinary damage handling unchanged. Standing helper damage routes and complete runtime behaviour are not newly certified.
- User additional priority: dead survivors answer Whitaker on c1m2. `game/server/ai_speechqueue.cpp` central followup admission now rejects dead Terror players; `game/server/ai_expresserfollowup.cpp` immediate specific comeback and final response dispatch also check actor lifetime. Final dispatch preserves legitimate `PlayerDeath`, scripted L4D1 survivor eligibility and non-player orators. Existing THEN ALL per-recipient correction preserved. No dialogue or concepts fabricated. The source-derived executable fixture covers living Coach, dead Nick/Ellis/Rochelle, queued and direct followups, actor dying after selection, non-player orator, mute/explicit scripted support and legitimate death line; exact C1M2 conversation playback remains unverified.
- Tests: `porting/tests/check_spectator_layout_conditions_executable.py`, updated `check_native_revive_damage_source.py` (native byte checks and revised user requirement), `check_revive_and_live_dialogue_executable.py` PASS; full git diff --check EXIT 0 (existing CRLF warnings). Manifest `porting/logs/integral_revive_validation_20261130.json`. First spectator fixture referenced neighboring export function and then encountered local Clang/MSVC STL version mismatch; corrected reference and used C headers, successful final test. Executable fixtures use extracted production fragments and deterministic adapters, not actual game.
- Isolated MSVC Release x64 selective compilation PASS for TerrorSpectatorGUI.cpp, TerrorPlayer.cpp, ai_speechqueue.cpp, ai_expresserfollowup.cpp. Full incremental server and client build/link EXIT 0 in `integral_spectator_server_x64.log` / `integral_spectator_client_x64.log`. This incorporates prior Boomer ray and THEN ALL patches (Vomit.obj newer than source, ai_speechqueue recompiled). Guarded pair installation with SHA256/PE x64 checks and backups in `porting/deployment_backup/integral_spectator_20261130-120736`, manifest `integral_spectator_deployment_20261130.json`. Following new user request, server full incremental link EXIT 0 again (`integral_revive_live_dialogue_server_x64.log`). Final read-back: both installed DLL hashes equal newly built outputs: client F7D9DE817D00B479A07AE1C70DA07C9E1AC9409BF1CA31420289D75624611EEC; server 026D8FF050F732109059375E9EA3DE0E46C51248DFAD7DE80CF52CE61489B12F. Last server installed hash already matched on inspection; no separate manual copy attributed to this last build. Earlier backup remains available.
- Worker-4 established exact Steam Win32 client hash and native progress bar base class (`vgui::EditablePanel` vs port `ProgressBar`), but no demonstrated paint consequence or patch. Worker-1 no new C5M5 patch. Do not treat either investigation as completed visual/dialogue parity.
- NEW user-owned L4D3 PID 46684 active after builds. No new owned game launch, gameplay event sequence, HUD screenshot or audible playback in this phase; no interference with user game. Revalidate C1M2 Whitaker dead actors and actual human/bot revive impact/cleanup first when safe, then C5M5, Versus HUD/ghost movement and other previously open mode/A/V requirements. Full restoration remains OPEN.

## AFK admission (2026-11-30)
- Restored last-human guard from ELF 0x991f30 and current Steam Win32 0x102fbc00 in TerrorPlayer.cpp, with human team count and competitive-mode gate. Menu adaptation in vingamemainmenu.cpp reflects the gate through player resource and engine identity, without changing retail resources. Console/map/automatic idle share authoritative server gate.
- Source-derived executable `porting/tests/check_native_idle_admission_executable.py` PASS; MSVC Release x64 selective compile PASS for both translation units (`check_native_idle_admission_20261130_server_terror_TerrorPlayer_cpp.log`, `check_native_idle_admission_20261130_client_terror_gameui_mod_vingamemainmenu_cpp.log`). No gameplay confirmation. Concurrent external compiler detected, so no new full link or deployment attributed to this patch.

## Individual pause, AFK runtime and Versus Paint integration (2026-11-30)

- Preserved unrelated work (387 dirty entries at start; 392 before ledger update), no foreign process termination, no global sv_pausable change and no engine max-client reduction. Current Steam engine.dll SHA256 d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3: IsSinglePlayerGame at 0x10133c60 checks dedicated flag and match session System/network=offline; IsPausable calls it at 0x10122483. Retail update/pak01_dir.vpk scripts/gamemodes.txt establishes coop/realism maxplayers=4, versus=8, mutation1/mutation17=1. Steam server 0x102d9c59/0x102d9c64 checks the mode metadata maxplayers field against one.
- engine/baseserver.cpp restores native offline identification for TERROR only. engine/sv_main.cpp retains explicit/manual pause overrides and restricts its direct-console solo fallback to authored maxplayers=1 through bounded base-mode lookup and no explicit match session. This fallback is a port adaptation, not a claim of native console behavior. engine/vgui_baseui_interface.cpp excludes the CS:GO extra pause toggle when TERROR is defined, retaining original GameUI setpause/unpause. Non-TERROR paths retained. No slot reduction.
- check_native_solo_pause_executable.py reads CRC-checked retail definitions and native bytes and exercises extracted production policy, mode inheritance, offline/LAN/LIVE/dedicated, pause/unpause, loading/disconnect, explicit override and CS:GO toggle exclusion. Final EXIT 0; log check_native_solo_pause_executable_20261130.log. This is not runtime verification.
- VersusHud.cpp: exact Steam Win32 client SHA256 4D01ED9FB856D57CE549B8587C386F361083EE581B001295FAC0EFF4C835D52D, vtable 0x105e8b2c+0x1fc -> Paint 0x102ed790. Restore all background/fill lanes before skull pass and independent proportional height/gap scaling, preserving snapshot, scoring and original controls. New check_versus_native_paint_order.py executes production Paint against retail CRC-checked resource parameters, two-pass order, scaling and unplayed lanes. No screenshot parity claim.
- Full incremental Release x64 engine build/relink EXIT 0 (integral_solo_pause_engine_x64.log, integral_solo_pause_engine_toggle_x64.log); client build/relink EXIT 0 (integral_solo_pause_versus_client_x64.log, integral_solo_pause_client_probe_x64.log); server build EXIT 0 (integral_solo_pause_server_x64.log). External prior build had already compiled AFK server/client units; VersusHud.obj timestamp 12:38:11 after source 12:37:59 and before final client link 12:46:38. Full build warnings were not errors. Existing previous revival/dialogue/Boomer corrections retained. Guarded primary deployment with PE x64 and SHA256 verification, backups porting/deployment_backup/integral_pause_20261130-124832. Engine/client copied; already matching server retained. Manifest integral_pause_deployment_20261130.json, post-runtime readback integral_pause_readback_20261130.json: all hashes equal deployment. Engine b3ed03031ec5ba2e57f45cd6c964dfde40c9ba4566a1bd2c2cebfa83e11696a0; client 2eefc0dc185a4ae51c48337d86e202e7f97c766b058ef70e7162dd72408164f1; server a9579374eea19466863e860c05b6ad18073f345dd21126b0a2f2c0a3562eef0b.
- Actual render-enabled primary runtime c1m4_atrium, real private match sessions started via gated GameUI probe (-terror_pause_probe), protected owned netconsole. First offline run proved pause/resume and disabled/rejected idle menu, but exited 1 because inline Squirrel semicolons were interpreted as separate console commands. Also initially required a manually reissued session bootstrap after GameUI registered the command. Fixed harness to await actual GameUI readiness and sample occupied slots without inline semicolons. The previous c1m1_hotel AFK startup timeout is not solved; the final model-cache warning is a nonfatal allocation fallback also seen in successful atrium loads, not a demonstrated crash cause.
- Final actual runtime all EXIT 0: parity_integral_pause_afk_retry_20261130_coop.json (PID 15272; offline clock 11.1 -> 13.3667; open 13.6333 -> 13.6333; closed 15.9 -> 18.1667; idle menu disabled and direct menu action rejected; before/after client cmd and targeted map input host team2, health100, 1 human, 3 bots, not incapacitated); parity_integral_pause_lan_20261130_coop.json (PID 40872; LAN open unpaused 13.4667 -> 15.7333; closes unpaused); parity_integral_pause_modes_20261130_realism.json (PID 22264; offline open 11.1333 constant, resume 13.4 -> 15.6667); parity_integral_pause_modes_20261130_mutation1.json (PID 25204; actual mutation script initialized, offline open 13.2667 constant, resume 15.5333 -> 17.8). All retain 32 engine slots. Only owned instances stopped. Two real humans, dedicated runtime, other mutations and full rounds not yet verified.
- Integration regressions: check_native_idle_admission_executable.py, check_revive_and_live_dialogue_executable.py, check_versus_native_paint_order.py, check_native_versus_progress.py all EXIT 0; full git diff --check EXIT 0. Exact results integral_pause_regression_20261130.json. Python probe syntax checked. Further Scavenge round-index, HUD geometry, FFmpeg and bridge dialogue investigations did not establish new demonstrated defects; no speculative patch. Full campaign/mutation/Versus/Scavenge/Survival cycle, actual revive impacts, Whitaker/C5M5 conversation, ghost movement/deathcam, Boomer collisions, Character moisture rendering, screenshot and audible synchronized video parity remain OPEN.

## Ghost/HUD integration, audiovisual output and real campaign/Survival cycles (2026-11-30)

- Reconciliation: 402 dirty entries at start, 407 before final ledger update; all unrelated changes retained. Previous ghost/HUD deployment is verified, not inferred from build success: `integral_ghost_versus_deployment_20261130.json`, backup `porting/deployment_backup/integral_ghost_versus_20261130-131815`, installed client 28ee788073da2f783f141eaa579784055f52980d9d2c21f71501213c3b8298f3, server 8cd0b6f2d3c6d8e82c7e0ae150a91e92a8fb1606e67ac2acb84b5cf28ca8f831, engine b3ed03031ec5ba2e57f45cd6c964dfde40c9ba4566a1bd2c2cebfa83e11696a0. Prior full client/server builds EXIT 0 (150/60 warnings), four extracted regressions and seven selective compiles PASS. Native ghost mask uses shared team/bot base plus ghost role 0x00400000 (Steam server 0x102d22c0); original speed 450 and friction 1.5 retained. Native client common frontier/paint/death getters and sentinel -1 fixes preserved. Earlier baseline `parity_ghost_experience_ready_20261130_versus.json` was OLD DLL; `parity_ghost_integrated_20261130_versus.json` is post-deployment: ghost entry16.2333, materialized21.2667, death22.0667, deadline26.3, new ghost26.3333. No top-speed inference from blocked movement. Previous real two-half diagnostic damage wipe `parity_integral_versus_halves_restart_20261130_versus.json` observes first half round_end reason5/0, Director reinit/team flip, second reason5; actual score screens captured (zero points), not a full naturally scored match or tiebreak. Steam ghost capture `parity_native_l4d2_ghost.json` reached ghost but spawn was ineligible at selected location; previous port/native captures differ class and spawn state. Geometry alone does not establish HUD parity.
- Actual audiovisual client menu playback: earlier first diagnostic query vgui_panel_active was unsupported; corrected probe uses real panel closure/exit command. `porting/logs/playvideo_517c53759fd0/result.json` EXIT 0, four cases: AAC mono MP4 12s EOF, stereo DCT BIK 17.516667s EOF, MP4 master zero EOF, interrupted BIK stopvideos. Six actual WASAPI endpoint PCM recordings (48kHz stereo 16-bit capture, native mix 32-bit), screenshots, logs, original master 0.968/menu music 1 restored. Effective menu channel duck is separate from archived ConVar: setting remains unchanged during playback. No global sound preference change. `check_playvideo_loopback_capture.py` newly compares decoded sources to real capture, no external Python dependencies; EXIT 0; `loopback_analysis.json` reports MP4 correlation 0.999811 (three windows, periodic tone limits absolute lag interpretation), BIK correlation 0.98114..0.99914 (five windows), BIK RMS gain 0.6483..0.6506 at master0.65, consistent capture-relative lag0.2015. MP4 2..10s RMS0.004042 at master0.65 versus zero at master0. Actual movie audio at endpoint proved, not physical speaker listening. MP4 test card visible; early BIK screenshot black during authored black intro (ffmpeg blackdetect 0..0.966667), no full visual/sync parity, in-map video or quad/5.1/fallback claim.
- New actual Coop/Realism offline diagnostic wipe with real TakeDamage to four survivors: both EXIT 0, exactly one mission_lost, round_end reason0, Director reinitialization and four 100HP survivors after restart. Coop end11.3 restart19.3333; Realism end11.4333 restart19.4. Logs `parity_integral_campaign_loss_20261130_{coop,realism}.json` and summary. Viewed Coop ended/fade/restart and Realism fade screenshots: `parity_round_coop_ended0_b6230a0d.jpg`, `parity_round_coop_afterfade0_ec2468c0.jpg`, `parity_round_coop_restarted0_7b28c640.jpg`, `parity_round_realism_afterfade0_72a91e4b.jpg`. Actual black world with HUD and restored health. Does not prove checkpoint/finale campaign completion; old callback round_start does not survive Director VM reset, no claim of callback observed.
- Survival first real diagnostic cycle `parity_integral_survival_cycle_20261130_survival.json` EXIT 1: unknown survival_round_end registration and diagnostic console buffer overflow. Effective native CRC-checked base/update event resources and current Steam Win32 server+ELF string catalogs contain survival_round_start but no survival_round_end. Win32 start file offset6706668, ELF12676083. Removed fabricated FireSurvivalGameEvent("survival_round_end") from DirectorSurvivalMode.cpp, retained results/InitiateEndScenario/restart. Updated executable lifecycle fixture to reject nonnative names and verify retail catalogs; PASS. Probe registers valid start only and checks actual end/record, batched damage to avoid command overflow. Selective server MSVC PASS and full server link EXIT 0, 20 warnings/0 errors 11.27s (`integral_survival_native_event_server_x64.log`). Guarded backup `integral_survival_native_event_20261130-135610`, verified manifest `integral_survival_native_event_deployment_20261130.json`. Initial atomic rename WinError5 left original untouched; no processes held server.dll; exclusive FileShare.None handle, verified backup, flush/readback and rollback protection succeeded. Server installed b554ebadaea2b4110f9b737e206169a5e6c880f0b638c996ec5273896b2fbbe3. Client and engine unchanged. No event/resource invented.
- Post-deployment `parity_integral_survival_cycle_fixed_20261130_survival.json` EXIT 0: actual preparation, start event, active clock, diagnostic defeat, results and restart; exposed second defect. Start10.4, end20.8333, correct personal/team record10.4333, but restarted team best25.4667 (results interval added). Native ELF end gate0x8afe48, calls SetRoundEndTime at0x8afe74 ->0x4f7570, reads duration at0x8afe9c ->0x4f74f0; setter max at0x4f760b. Port TerminateRound(0, reason14/16) overwrote already frozen end during deferred Survival restart. TerrorGameRules.cpp now skips second SetRoundEndTime only for already-ended Survival result restart with those reasons. Ordinary active rounds, other modes and event/restart ownership retained. Port scheduling adaptation, not a claim of identical native scheduler. New `check_survival_record_restart_executable.py` extracts real setter/duration/termination methods, validates native bytes, reason14/16, flipped team, previous best, active termination, other modes and duplicate-delay gate. Initial harness Clang/MSVC STL mismatch fixed using C arrays; final PASS; related native Scavenge clock check PASS; selective MSVC server PASS. Full server link EXIT 0 (21 warnings/0 errors,20.62s), `integral_survival_record_restart_server_x64.log`. Verified exclusive deployment manifest `integral_survival_record_restart_deployment_20261130.json`, backup `porting/deployment_backup/integral_survival_record_restart_20261130-140534/server.dll`, server installed 4bb404e5792c80be6aefb7411ac414703b3fab96ce73a65ebadeb69f807c67c4; client/engine unchanged. Post-deploy actual game EXIT 0 (`parity_integral_survival_record_restart_20261130_survival.json`): start10.1 end19.5333, ended records9.43333/9.43333, restart36.9 start/end0 and both records9.43333 unchanged. Viewed results `parity_survival_results_70045ec4.jpg` (00:09.43 final/best) and restart `parity_survival_restarted_6bd96904.jpg` (00:00.00 / 00:09.43 team best), green health. Visible death overlay overlaps timer during results, no native matching capture yet. Residual console warnings missing map templates, Music.StopAllExceptMusic, physics position not established as new regressions. Shortened diagnostic match, not a natural medal-length run.
- New `probe_ghost_motion_pair.py` runs owned Steam and port serially, same BSP authored position/yaw0, 800x600, actual +forward/+speed/+duck/+jump, authoritative velocity/origin/hull/spawn state; no movement ConVar or eligibility writes. Eleven actual traces match on 550-unit lane (-4608,-3768) with floor0.03125, no obstruction at center or +/-16 and heights20/60. Steam first attempt reached ghost but lacked GetBoundingMins VScript API; use replicated m_Collision.m_vecMins/Maxs in retry. Port first run `integral_ghost_motion_20261130_port/result.json` completed with current server hash4bb404..., walk/sprint/duck all reach450, stand hull71, duck55, release samples450->288->184.32->117.965->75.4974, jump vertical apex~56.97 and horizontal30 in that jump trial; actual inputs and rendered entry/lane/scores saved. Client getpos_exact readback not simultaneous per-command prediction evidence. Paired motion retry results recorded separately below. No changes to speed or friction.
- Agents: Scavenge real probe and native ghost HUD worker investigations returned no usable new patch or actual runtime; remain open. No foreign processes terminated. Previously verified pause and lone-human AFK preserved without needless repeat. Remaining priorities: matched ghost eligibility/materialization/deathcam, prediction/obstacle tests and visual HUD comparison, actual Scavenge can pours/overtime/winner, two-human AFK/takeover, real common/special revive impacts and helper route, Whitaker living replies/C5M5 dialogues, Boomer collision, Character moisture render, campaign checkpoints/finales and official mutations, full A/V sync and output hardware cases. Full integral parity remains OPEN.

## Paired ghost posture measurement and native restoration (2026-11-30)

- Native retry `integral_ghost_motion_retry_20261130_steam/result.json` EXIT 0, hashes client 4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d / server 6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950. Exact authored atrium lane previously traced in port: 550 units, yaw0, 11 matching center/edge/floor traces. Retail observed normal forward peak387.231 (cap450, not full top-speed proof), +speed peak85.0049/cap85, duck peak75/cap75. Prior port forward/+speed/duck all peak and cap450. Both standing hull71, crouch55; release samples native387.231->247.822->158.599->101.514, port450->288->184.32->117.965; ratio approximately .64 over sampled two ticks. Comparable early jump horizontal30 and apex near57; not complete airborne parity. Input timing, acceleration ramp, player class, spawn eligibility and client prediction not fully matched.
- Inspected actual rendered `lane.jpg` and `scores.jpg` in both paired runs. Shared panel footprint broadly agrees; native Spanish/Jockey/safe-area-waiting versus port English/Smoker/ready. Native ghost panel disappears with scores shown, port visible behind scores; native empty survivor roster versus port four living bots and different skulls; blue tint/hands/captions differ. Record these as outstanding visual differences, not yet causally isolated or fixed; no identical-state visual parity claim.
- Actual current Steam Win32 server movement calls at0x102d53b8 (e8c34affff ->0x102c9e80 walk), 0x102d5404 (e8674bffff ->0x102c9f70 crouch) populate move speed; walk native 0x102c9f12 reads class ConVar, Hunter constant85; crouch0x102c9f8c uses class ConVar. Port incorrectly bypassed posture in GetWalkTopSpeed, GetPlayerMaxSpeed and ApplyPostureSpeed for ghosts. SharedTerrorPlayer.cpp removes walk bypass and restores ghost current-command crouch/duck transition precedence then walk button cap, otherwise run. terrorgamemovement.cpp applies posture to ghosts, still excludes ghost from materialized stamina cap. No change to z_ghost_speed450 or z_ghost_friction1.5. `check_native_ghost_posture_executable.py` verifies native bytes and executes extracted production APIs for both server/client, PASS. Four isolated Release x64 compiles PASS, `checks_integral_ghost_posture_20261130_{server,client}.json`. Both full builds EXIT0: server38 warnings/0 errors 14.54s; client134 warnings/0 errors15.79s. Logs `integral_ghost_posture_{server,client}_x64.log`. Reclaimed only two own disposable selective-compilation PCHs (~269MB); no foreign process, source, PDB or backup deleted.
- Deployment guard refused own copy because Visual Studio solution had active reusable MSBuild nodes. Subsequent hash verification showed installed and build outputs already identical: client99c10c3c03afcc396d20d3cf6fe7378b58e95dad0fa7173dacf5fd74583fc076, serverb57cc907907c3c700280da8ed888f5708150d4f8b7e2b384af9a07f349482440; engine unchanged b3ed03031ec5ba2e57f45cd6c964dfde40c9ba4566a1bd2c2cebfa83e11696a0. No new manual deployment or immediate pre-copy backup claimed for these already-present DLLs; earlier verified deployment backups preserved. Probe guard now admits only idle reusable MSBuild nodes (no children, unchanged CPU over two samples, no compiler/linker/game); no termination of IDE or nodes, no binary writes by probe.
- First post-posture attempt `integral_ghost_posture_fixed_20261130_port` EXIT1: netconsole reset WinError10054 during map load; process exited0 before cleanup, no ghost samples. Second `integral_ghost_posture_retry_20261130_port` EXIT1: actual ghost entry, all 11 matching lane traces, standing cap450/hull71/ready flag0, but diagnostic origin deviated13.3 units and rejected strict12-unit tolerance before posture trials. It shut down normally under owned-probe cleanup. Added up to three diagnostic resets to original coordinates (unchanged tolerance, no gameplay physics or ConVar change). Third attempt recorded separately below. Dirty count410 before this entry; unrelated edits retained. Full integral parity remains OPEN.
- Third post-posture attempt `integral_ghost_posture_reposition_20261130_port/result.json` EXIT1: ghost entry and identical 11 lane traces, but by first diagnostic reset the player was no longer a ghost (cap250, moving). All three resets rejected; no fabricated posture samples or forced ghost state. Cause of materialization not isolated. Thus final patch is native-derived, built and present in installation, with partial post-build ghost runtime evidence only; actual 85/75 posture verification and prediction remain OPEN. All owned probe processes exited. No further launch in this pass.
