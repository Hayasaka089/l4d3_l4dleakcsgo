# Dialogue library and calm animation transitions — 2026-11-11

Source/configuration changes only. No compilation, deployment or game launch. Full conversation playback and visual interpolation remain runtime-unverified.

## Repeated empty SplitContext warning

The source already guards null/empty/whitespace/comma-only contexts under TERROR in responserules/runtime/criteriaset.cpp. The new log nevertheless reports empty-context warnings. Project inspection found a concrete configuration discrepancy: server_terror.vcxproj's x64 Library item selected runtime/lib/x64/responserules_runtime.lib, while responserules_runtime_terror.vcxproj produces runtime/lib/$(Platform)/$(Configuration)/responserules_runtime.lib and defines TERROR in all four configurations. Its ProjectReference disables implicit library linking, so the explicit library item matters.

The x64 reference now selects the actual configuration output, matching Win32. A server_terror-only Directory.Build.targets override removes unconfigured response-library items and selects that same output after project generation. Original CS projects are unaffected. This ensures the next user build links the Terror parser with the empty-context guard and its other Terror-specific behavior. It does not prove which archive produced the user's currently running DLL.

Two additional definite initialization defects were fixed under TERROR: CriteriaSet's copy constructor now preserves m_bOverrideOnAppend, and the single-pair constructor initializes m_nNumPrefixedContexts before AppendCriteria can increment it. Deferred responses copy/merge criteria; reading an uninitialized overwrite policy could retain or replace actor/context criteria nondeterministically. Non-Terror constructor code remains unchanged.

The warning itself is not proof that every affected conversation fails. A blank optional context is a valid no-op; missing response selection, scenes or followups must be considered separately.

## Passing dialogue audit

Read the mounted original VPK layers and compared the local main talker resources. The active terror_player.txt, terror_player_dlc1.txt, biker.txt and requires_dlc1.txt match the original update layer. The root includes the DLC1 rules, conversation rules and all survivor files. The original update character files already incorporate campaign content; blindly appending older *_dlc1.txt files would not be a justified repair.

Inspected the existing CAI_ExpresserWithFollowup queue, character-name lookup, registration of team-4 support survivors, From/Subject voice identity and scripted SpeakResponseConcept route. No extra map-name condition, forced dialogue line or duplicated conversation script was introduced. The archive correction and deterministic criteria state are the changes for response execution in this revision; full scene-by-scene Passing coverage is not established.

Valve reference for criteria gathering/response dispatch: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/server/ai_speech.cpp.

## Abrupt alert/calm pose changes

C_CSPlayer's constructor disables m_bMaintainSequenceTransitions because its CS animstate supplies its own layer blending. Terror uses CMultiPlayerAnimState, and the earlier TERROR-specific C_BaseAnimating::MaintainSequenceTransitions path allows C_ClientTerrorPlayer, but its first guard still returned immediately because the inherited flag was false.

C_ClientTerrorPlayer now enables that existing transition path in its constructor. C_CSPlayer's default remains untouched. No arbitrary blend duration was added. Original MDL sequence descriptors were inspected in the seven banks used by the eight survivors: alert and calm pistol/rifle idle sequences have authored fade-in/out values, mostly 0.5 seconds and some 0.4-second variants. The sequences do not set STUDIO_SNAP. Louis inherits the biker bank.

Valve reference for sequence transitions: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/client/c_baseanimating.cpp. Multiplayer animstate reference: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/shared/Multiplayer/multiplayer_animstate.cpp.

## Verification

- XML parsed; both explicit server library items and all four static-library output configurations agree on the configuration directory. The generation override is XML-valid.
- Source checks confirm the Terror constructor enables transitions, original CS default remains disabled, and the existing body transition path accepts Terror players.
- Original calm/alert MDL activity descriptors and fade fields read successfully in all seven main animation banks.
- Non-Terror criteriaset code matches HEAD after selecting guards and ignoring comments/whitespace.
- Existing read-only shot/speech source check passed, including original c5m1 voice VDAT data. This is not a Passing conversation playback test.
- Focused git diff --check passed. User build and gameplay verification remain required.
