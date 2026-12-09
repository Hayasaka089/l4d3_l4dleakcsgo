# Terror animation lock audit - 2026-12-08

Status: source changes applied; final 5 isolated Release x64 translation units compiled to objects.
No full link, deployment or runtime test. The other build agents were not interrupted.
The active target uses game/shared/multiplayer_animstate.cpp, not the other multiplayer subdirectory.

## Confirmed source defects addressed

- Carry flag was omitted from ClearAnimationState.
- Client Charger CalcMainActivity return bypassed paired animation cycle/timing logic; sequence selection belongs to server.
- Scripted survivor positions now keep derived activity and recover phase without locally restarting the sequence. Explicit map-driven positions outside the intro are covered; input stays locked.
- Hunter pounce, Jockey ride and victim poses, and Smoker victim pose recover animation flags from authoritative relations. Existing release transitions remain.
- Jockey victim model/animstate/pose indices and paired Charger/Jockey animstate are checked.
- Tank terminal death activities excluded from client restart; inverted rage predicate corrected (primarily debug state).
- Chainsaw-specific startup/idle/hit overlays stop when weapon changes; cast and overlay checked.
- Slot initialization completes even if an overlay is absent; queries and reset validate the slot/layer.
- Valid sequence zero accepted, invalid sequence rejected, unsuccessful StartGesture is not advertised to clients.
- Missing requested gesture no longer mutates prior valid gesture.
- Explicit ladder gesture loop no longer autokills, server loops only on explicit request. Network stop clears looping gesture.
- Server reset clears active/kill flags and activity, not just visible weight; restart clears residual kill/dying flags.
- Server overlay event cursor was overwritten with curtime (seconds) although DispatchAnimEvents expects normalized cycle.
- Client invalid overlays and model changes do not replay events from an invalid/previous model. Autokill completion no longer invokes the same event-completion function twice.
- Fade-out returns immediately after reset, weights clamped.
- Replicated gestures use sequence + activity + start time, including sequence-only changes. They resume current phase on arrival and skip historical events; expired non-loop gestures are discarded. Resync is deferred after model replacement.
- Main sequence validates model/indices, tries original activity if translated sequence is missing, avoids arbitrary sequence-zero fallback when valid current sequence exists, validates idle reset and drops previous-model specific sequence.
- Pummel start clears stale visual phase flags and missing attacker is guarded. No gameplay damage callbacks added.
- Custom sequence restore guards nonfinite cycle and rate. Client frame advancement validates sequence against current model.

## Reference evidence
Retail 2026-11-27 client export (C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/client.dll.txt, 481818-481838) confirms m_NetGestureSequence, m_NetGestureActivity, m_NetGestureStartTime and m_fServerAnimStartTime.
Retail registry includes ACT_TERROR_CHARGER_POUND_DOWN_COACH and PRODUCER (20514-20524); both already within correct local enum range. No fabricated Jockey pounce activity: ACT_JOCKEY_POUNCE not found in inspected retail export or active registry. Full model/sequence verification still needed.
No NetProps or protocol fields added. The signed 12-bit gesture sequence field still warrants separate review against the 4096-sequence limit and client/server compatibility.

## Validation
1. porting/logs/animation_audit_hayasaka890_20261208_171019: 4/4 PASS.
2. porting/logs/animation_net_hayasaka890_20261208_171337: 5/5 PASS.
3. porting/logs/animation_followup_hayasaka890_20261208_171559: 5/5 PASS (latest source).
Actual MSVC Release x64 definitions; isolated .obj paths, no shared build intermediates.
Final objects: server_terroranim, server_multianim, client_terroranim, client_multianim, client_terrorplayer.

## Backups
- porting/backups/animation_state_hayasaka890_20261208_170857/manifest.json
- porting/backups/animation_gesture_hayasaka890_20261208_171019/manifest.json
- porting/backups/animation_net_hayasaka890_20261208_171337/manifest.json
- porting/backups/animation_followup_hayasaka890_20261208_171559/manifest.json
All original backup and final source hashes verified against manifests.

## Remaining verification and limits
- Full coherent link and test intro/takeover/late join, dialogues, ladder, reload, shove, weapon changes, custom scenes, death, pounce/ride/tongue/pummel.
- Validate network phase in prediction, lag and model replacement, and visual hide/show weapon behavior; no claim of exact retail implementation.
- Review the rest of Smoker attack phases, Charger pummel transfer, incap backward aiming, Jockey leap model activity, remaining deliberate FL_FROZEN cases (end transitions/statues) without globally removing freeze.
- Verify fallback state/sequence agreement on custom models with missing activities; server retains requested activity to avoid altering gameplay state.
- No update to the 90-post-TLS runtime-validated count. These are port defects or user reports until proven to overlap a verified post-TLS bug.
