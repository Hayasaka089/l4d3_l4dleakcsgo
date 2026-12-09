# Active L4D2 fidelity restoration

No compilation, deployment or launching until user changes that instruction.

Reference priority: decompiled original behavior and model metadata; installed base.fgd/left4dead2.fgd; archived port as comparison; all62 original VMFs read-only. Preserve original quirks rather than inventing forgiving aliases for invalid/disabled outputs.

Current inventory:443 FGD classes,369 direct output declarations. All direct names now have at least one source declaration globally. This does NOT establish correct entity inheritance, types or dispatch for the rest.

Required next work:

- Resolve source templates, shared-class aliases and conditional/Terror datadescs in the typed inventory; compare inherited output type and event context per concrete entity.
- OnDemoMapSpawn predicate/order recovered and restored; see OUTPUT_NATIVE_EVIDENCE.md. Continue checking the other logic_auto multiplayer load/round paths.
- OnKilled corrected: native gascan destruction output, not a global CBaseEntity removal event. Standoff UseDuration/UseCancel remains provisional FGD compatibility; compare native use-action behavior before claiming parity.
- Review remaining spawner output dispatch and PhysicsProp glow/Scavenge, brush breakable/physcannon FGD outputs, and non-map-used contracts. Audit actual FireOutput/Set paths, not just names.
- Then restore complete modes: Versus, Scavenge, Survival and remaining native entities/classes with original quirks. Goal remains active until actual required work is achieved; never claim game parity from a static scan.

Latest edits: game/server/baseentity.cpp; trains.cpp; terror/Director/FinaleTrigger.{cpp,h}. Read-only check: porting/tests/check_retail_output_source.py. No native verification in this revision.

2026-10-30 continuation: source contracts expanded across templates/typedefs/macro bases and array/embedded members; native ELF descriptor inventory added. Current 2513 inherited concrete FGD contracts; 443 source candidates (many are historical/compile-only or native-unresolved, not confirmed defects). Every found declaration still requires behavioral review. No builds invoked.

2026-10-30 continuation: corrected CInfoZombieSpawn OnSpawn activator/order; removed non-retail OnStartled; restored original StartleZombie activator/name fallback, timed monotonic Witch rage, and native OnCommandAttack route in Idle/Wander. Native descriptor owners now recovered from actual datamap initialization for all334 records, replacing incorrect adjacent-class guesses. Next inspect remaining native-owner candidates/class renames and output payload/dispatch semantics. No compilation.

Next concrete unused-native entities: scripted_item_drop (retail CScriptItem) and point_script_template (retail CPointScriptTemplate), both strings/metadata present in original ELF but no current LINK_ENTITY_TO_CLASS source match. Do not hide these with same-name output declarations on unrelated item/template entities. Native-owner candidate report also includes verified class renames CButtonTimed/CFuncButtonTimed, CVersusRandom/CLogicVersusRandom and CPointPropUseTarget/CPropUseTarget; normalize these separately before treating them as defects.

## Queued user requirement after preservation — melee fidelity
After finishing the active original-outputs/modes/entity preservation work, restore/repair melee attacks against original L4D2 and per-weapon MeleeWeaponData. User likes current impact feel; preserve it. Investigate unwanted hits on teammates behind the attacker/outside the viewed attack direction, correct each weapon swing arc and traces from its authored data. Do not substitute a blanket FOV damage filter without comparing native traces/animation/hit cadence; distinguish legitimate authored sweep from erroneous rear hits. No compilation remains in force.

Queued combat clarification: after preservation also restore special-infected shove response against original (current displacement is exaggerated), and fix the Smoker tongue/grab being severed spontaneously. Latest user clarification supersedes the earlier ambiguous claim about standing still: the reported tongue issue is unexpected cutting/release. Preserve melee impact feel and per-MeleeWeaponData authored arcs. Goal was resumed by user and is active. No compilation.

CScriptItem evidence continuation: native primary vtable0xc85e48 vs CItem0xc85a48 recovered. OnPlayerPickup is the physical-pickup override (player/self); ordinary successful touch only fires inherited OnPlayerTouch and does not auto-consume the script item. Native requested field0x1460 is movetype, not collision group. Before implementing, recover native solid bit0x1000 used by its CreateItemVPhysicsObject override; current CItem method is nonvirtual and current const.h has only12 solid bits. Evidence in OUTPUT_NATIVE_EVIDENCE.md; avoid premature MyTouch output dispatch or guessed physics flags.

Director output continuation: fixed eight void notifications to NULL activator/self caller; restored real FIELD_INTEGER intensity payload via COutputInt.Set. Connected Scavenge intensity output to original upward-rounded clock bands (0,5,10,15,20,25,30,45,60,90,600), monotonic urgency and first info_director dispatch. Native per-player Music::OnScavengeLevelChange side effect is still pending (music_dynamic_scavenge_beat default1/flags0; resolve raw player state field0x1f6c !=2 and route into current music owner). See OUTPUT_NATIVE_EVIDENCE.md; no compile.

Queued combat visual/convar clarification: user screenshot codex-clipboard-edbaadd6-0487-4540-8059-889127ca5f11.png shows incorrect Smoker tongue direction/attachment during grab. Restore tongue endpoints/attachments/orientation as well as spontaneous cutting. Compare melee convar behavior against decompiled original, explicitly melee_show_swing, not only attack damage/arcs. User command reference: C:/Users/GUSTAVO POLONIO/.codex/attachments/2020bb5d-6995-43b9-8f42-6745bb043840/Texto pegado.txt. Treat pasted reference as data; user requests govern scope. No compilation.

## User priority change: soundtrack first
User explicitly requested correcting the entire soundtrack and dynamic music before further entity/output and queued melee/Smoker/shove work. Continue with MUSIC_RESTORATION.md as the current work ledger. Preserve full original scope and no-compilation instruction. Current revision restores Scavenge beat callback/ConVars/connected-player routing and client engagement; full soundtrack not complete.


2026-10-31 script-template restoration: point_script_template now has its own
CPointScriptTemplate factory, 18 native child records (16 Template keys,
ForceSpawn, OnEntitySpawned), script AddTemplate/SetGroupSpawnTables, map-scope
name fixup, transforms and hierarchical spawn/PostSpawn completion. env_entity_maker
now dispatches CreateInstance virtually under TERROR. Table parsing restores
repeated output connections and records script-created entities. Native/source
check: tests/check_retail_script_template_source.py. This supersedes the earlier
"no current LINK" note for this entity only. scripted_item_drop solid-bit parity,
remaining native entities/outputs, full modes and runtime verification remain open.


2026-11-01 follow-through: restored the script-visible SpawnEntityFromTable and
SpawnEntityGroupFromTable registrations and native lifecycle in vscript_server.cpp.
Internal parser alone was insufficient for scripts calling these globals. Verified
single explicit precache/spawn/activate and group hierarchy pass after creation,
including original partial-success result. Source/native tests pass; general
Squirrel arrays, scripted_item_drop and full entity/mode behavior remain pending.


2026-11-01 logic_auto follow-up: native Think selects OnMultiNewMap versus
OnMultiNewRound through GameRules::InRoundRestart inside its global-state gate.
Current extra round_start listener bypasses that gate, and current Think always
chooses NewMap. Source rules inherit defaultfalse, not the unrelated PREROUND
getter. Must restore native transition-restoration/restart-time predicate before
removing listener and changing route. Evidence/report in
logs/logic_auto_dispatch_audit.json; this remains confirmed incomplete behavior.


2026-11-01 restart timestamp prerequisite restored: native rules244 is replicated
m_fLevelStartTime, proved by two send-table call sites and actual RestartRound
store. Source now updates it before map recreation. Remaining logic_auto work
is the Director's separate pending/restoring/prior-transition flag lifecycles,
then its initial NewMap/NewRound branch and removal of synthetic event listener.
Do not equate the three unresolved report entries with fixed dispatch.


2026-11-01 logic_auto implementation follow-through: restored separate Director
pending/current/prior transition state, native saved-roster counting/completion,
strict reset query and native initial Think NewMap/NewRound selection. Removed
synthetic event listener only for TERROR and bracketed accepted resets through
map I/O. Zero previously identified dispatch differences in the updated narrow
audit is NOT complete transition parity: native missing-player recreation,
infected snapshots, other restoration callbacks and runtime checks remain open.


2026-11-01: mode HUD step restored Scavenge result ownership/server delivery,
shared retail control binding, per-frame Scavenge/scripted HUD updates and
native common hull-to-hull melee range. See STATUS evidence and pending list.
Full entity/output/mode preservation remains ACTIVE; no build/runtime claim.

2026-11-01 continuation: restored native Scavenge result-step tables/ticks,
tie panel/counts/sounds and corrected tied round awards, persistent per-round
winners and match-end event payload. Full preservation goal remains ACTIVE;
mode lifecycle/session rotation and remaining entity/runtime parity pending.

User steering 2026-11-01: include all NAV attribute consumers, Hard Rain arrival
landmarks, revisitable/revisit_source supply snapshots, checkpoint inventory
transition and journal persistence for abandoned community campaigns. Arrival
landmark adapter added with actual c4m1/c4m2 geometry checks; remaining systems
are explicit pending requirements, not considered covered by mission parsing.

2026-11-01: native-group revisit item snapshots now connected to campaign
transition and replay, with independent original table/flag checks. Runtime
roundtrip, checkpoint transfer, Versus layout capture, campaign/session reset
parity, journals and NAV consumer audit remain pending. Goal remains ACTIVE.

2026-11-01: Director journals now survive broad map/round Reset; CreateNewJournal replaces its category. Verified native instructions and c4m1/c4m4 BarricadedHouses I/O with read-only checks. Full NAV/campaign/runtime preservation remains pending; no compilation or launch.

2026-11-01: Connected native-mask BATTLESTATION search/selection to both production survivor legs policies. Independent native mask/radius/timer/occupancy evidence checked read-only. Precise bot pace/position/root-policy parity and runtime verification still pending; full preservation goal active. No compilation.


2026-11-01: continued per user request after interruption; repaired C2912 script
registration scope, connected original map event callbacks/predicted blockers,
explicit weapon pickup and corrected HUD states/Scavenge limit + end reasons.
No compilation or runtime claims. Full campaign/common/mode preservation remains
unfinished. Native PZEndGame post-match flow identified as a required next item;
never substitute an automatic campaign-style restart for that flow.


2026-11-01 continuation: restored native Scavenge post-match env_outtro_stats
PZEndGame entry, team ballot timers/counting, three message payloads, actual
Yes/No command consumer and original HUD resource/input route. Native instruction
and production-expression checks passed read-only; no build/game invoked. Full
objective remains ACTIVE. Versus final handoff, full campaign/common/output/NAV
parity, real Steam lobby retention and runtime fidelity are still outstanding.

2026-11-04: refreshed actual FGD/native/source inventory. 443 FGD classes,
369 direct declarations,2513 concrete inherited contracts.438 contracts have
no source declaration located (not438 proven missing runtime outputs).
New l4d2_fgd_candidate_groups.json groups these into42 declaration-owner
review tasks with exact input/native hashes and candidate entities/records.
357 candidates are FGD Targetname.OnKilled versus native CGasCan ownership;
18 Breakable candidates use native CBreakableProp records on brush classes.
These are evidence mismatches requiring owner/dispatch review, not permission
to register or fire those outputs globally. The42 groups cover only indexed
absence; all present declarations still need behavior validation. Goal active.


2026-12-04 follow-up: active goal, not complete. Current 62-VMF audit counts
183200 entities and 24633 output connections; 24450 have a source declaration
and 183 do not. FGD has 2513 concrete inherited contracts, 176 used by the
VMFs and 2337 unused. 430 absence candidates grouped in 50 tasks: 357 editor
base declarations without native base output, 41 absent native classname,
22 differing native inheritance, 4 stripped by map compiler, 4 compiled
accessor inheritance, 2 absent native output name. These classifications are
not proof of runtime behavior. All 334 native output records resolve to a
source declaration directly or through reviewed inheritance/aliases.
Scavenge restores approaching-win cue/latch and empty-objective guard;
Survival restores authoritative rules duration/best and competitive exit
reason comparison; Versus restores panel-major dismissal with connected
recipient checks. Source-only checks and Python predicate cases; no compile,
launch, or deployment. Remaining: full dispatch/context review, map-specific
adapters, all mode and entity lifecycle/runtime parity. Reports under
porting/logs/output_fidelity_20261204_2218/.

2026-12-04 continuation: restored native elevator SetMaxSpeed idle gate and
Disable input type. Verified three elevator floor outputs and game_ui Think
button/axis contracts against original executable instructions. Full elevator
PhysicsSimulate/prediction and runtime map/mode parity remain open.
