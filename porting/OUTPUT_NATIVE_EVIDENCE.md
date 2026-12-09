# Output restoration evidence — 2026-10-30

Source-only revision. No compilation, deployment, or game launch.

## logic_auto.OnDemoMapSpawn

`Server/Exports/server.so_ALL_decompiled.cpp`, `FUN_006c7250`, reads
`CommandLine_Tier0()->FindParm("-pressdemo")` and sets `DAT_00fe4364`.
`FUN_006c9930` returns that flag. `FUN_006e6700` checks the global-state
condition, fires the load-type event, fires the output at offset `0x440`,
then conditionally fires `0x458` using that flag. Both calls pass null
activator, the logic_auto as caller, and zero delay.

Independent binary datadesc evidence: `OnMapSpawn` at member offset `0x440`,
`OnDemoMapSpawn` at `0x458`; the latter record is at `0xf2e320` and adjacent
datamap class is `CLogicAuto`. The source restores that order and predicate.

## weapon_gascan.OnKilled — correction of the provisional base output

The retail ELF contains one output descriptor named `OnKilled`, at
`0xf0e6e0`, member offset `0x1804`, adjacent datamap class `CGasCan`.
The declaration in FGD Targetname is not evidence of CBaseEntity dispatch.
Other occurrences of the string in NextBot action debugging are not map I/O.

Direct binary inspection with llvm-objdump: function beginning `0x528d50`
accepts the gascan and damage information. At `0x528fcc..0x528fe5` it calls
the output helper with `this + 0x1804`, activator `this`, caller `this`,
zero delay, before subsequent destruction handling. It ultimately calls
the base damage-death routine with the damage information at `0x5290b4`.

Removed the provisional CBaseEntity registration/removal dispatch. CGasCan
now owns and registers the output and fires it from Event_Killed. The
existing carryable lethal-damage path invokes Event_Killed after disabling
further damage, preserving the chain-explosion guard. Its existing fire/
explosion effects remain in the weapon destruction implementation. Ordinary
pickup, pouring/removal, map teardown and unrelated entity Kill inputs do
not pass through this event.

The binary and decompiler export addresses are different layouts; never
substitute a function address from one into the other. The binary SHA256 is
recorded by `tools/audit_l4d2_native_outputs.py` in the JSON evidence file.

## Inventory limits and remaining review

The FGD audit now expands template wrappers, typedef bases, macro bases,
array outputs, embedded output members, shared entity aliases and concrete
FGD inheritance. It records alternative source parents because the tree
contains other game/platform branches. It does not preprocess the build.

Retail datadesc extraction reads writable ELF segments without loading the
library. Ownership is now recovered from the original absolute writes that initialize
each datamap array/count/class triple (all334 output records resolve to one
owner in this ELF). Neighboring arrays can be contiguous; nearest class-name
matching was removed after it misattributed elevator-floor/message/director
outputs. FIELD_CUSTOM does not prove
the payload type: COutputEvent/COutputFloat/etc and actual dispatch still
need comparison. Global declaration coverage is not behavioral coverage.

OnNext and UseCancel are requested FGD compatibility additions, not proven
retail dispatch equivalence. Their prior source paths remain provisional.
The individual types/context/order, historical
FGD-only declarations, conditional entity inclusion, and complete mode
restoration remain pending. Do not mark the goal complete from these scans.


## info_zombie_spawn outputs and Witch startle — 2026-10-30 continuation

The native CInfoZombieSpawn datamap at0xf50420 has nine OnSpawn outputs,
OnSpawnNormal through OnSpawnTank, and no OnStartled. Neither the supplied
original FGD nor ELF contains an OnStartled declaration. Removed the prior
provisional output; do not invent natural-startle forwarding for it.

Native SpawnZombie handler0x8c4ba0 saves inputdata_t* at stack -348. At
0x8c4f58..0x8c4f7d it selects output0x44c + zombieClass*24, passes the input
activator (*inputdata_t) and spawner caller, with zero delay. It stores the
spawned handle afterward at0x8c4e7b..0x8c4e85. Source now uses inputData.pActivator
and preserves this order; the spawned zombie is not !activator.

StartleZombie is FIELD_STRING; descriptor0xf501a0 points to handler0x8c46d0.
This resolves the last spawned handle and dynamic_casts to Witch. An empty
or unmatched name retains inputdata.pActivator. FindEntityByName has no
context arguments; no nearest-survivor search or alive/team filter occurs.
It stores the pending entity handle atWitch+0x1dac and starts a rage ramp using
witch_rage_ramp_duration (default5.0, flags2). Source restores this flow.

Native ramp start0xa38760 writes current time at0x1da0 and duration at0x1da4.
Decompiler FUN_00a48f50 (different layout) advances only when start>0, computes
clamped elapsed/duration (including the zero-duration branch), takes max of
progress and current rage, assigns a valid pending harasser, and invokes the
NextBot event atvtable+0x84 before invalidating the ramp. This event is proven
OnCommandAttack by Witch's subobject vtable0xd18aa8 and the Action<Witch>
dispatcher0xa13ff0 (export FUN_00a23ff0 logs OnCommandAttack and calls action
vtable+0x138). Source restores that event rather than the custom startle string.

WitchBehavior root action's slot0x138 is the default continue handler. WitchIdle
vtable0xd17568 uses0xa2fe10; WitchWander vtable0xd17de8 uses0xa34290. Both accept
only rage>=1 and SuspendFor WitchAttack at RESULT_IMPORTANT, reason
I was commanded to attack. The constructor called by0xa2fe47 is0xa2cc20;
its vtable0xd16ae8 GetName resolves to WitchAttack. Corresponding source child
handlers now dispatch the existing attack action with the commanded target.

Inspected source/binary contracts, not gameplay validation. The existing
Witch ChangeRageLevel API still takes an absolute value whereas the native
function adds a delta; current callers use absolute values. Full Witch
behavior/attack/caller parity and all modes remain under restoration.


## scripted_item_drop: native class and required hooks recovered

Confirmed retail CScriptItem native primary vtable0xc85e48 vs CItem0xc85a48.
The one direct output descriptor0xf2d940 belongs to CScriptItem, OnPlayerPickup
atmember0x1448; native allocation size0x1464. This is not supplied by an output
with the same name on a weapon. The current source has no entity registration.

Native overrides: Spawn0x6d4470 precaches/sets its model before CItem::Spawn;
its final field at0x1460 is the requested MOVETYPE, not a collision group.
KeyValue0x6d45c0 recognizes activateWhenAtRest and movetype, performs its side
effects and delegates to the base key parser. Spawn leaves the normal base
movement for requested values5/6 (FLYGRAVITY/VPHYSICS); otherwise sets NONE
and then a nonzero requested movement. Do not reinterpret those integers as
COLLISION_GROUP_PLAYER/BREAKABLE_GLASS.

Native virtual slot0x3ac is MyTouch: CItem0x6d4dd0 returns false,
CScriptItem0x6d4de0 returns true. Slot0x3b0 changes CItem0x6d3430 (fires
OnPlayerTouch then clears touch/think and invokes the usual item/respawn
handling) to0x6d3540 (only fires OnPlayerTouch, same player activator/self
caller). Therefore this script item must not automatically consume itself
through the current non-overridable CItem successful-touch body.

Slot0x3b4 changes CItem0x6d37c0 (OnCacheInteraction plus physics pickup
handling) to CScriptItem0x6d3500 (OnPlayerPickup, player activator/self caller,
zero delay, no base dispatch). The secondary pickup-interface thunk at
0x6d3530 adjusts this by the CDefaultPlayerPickupVPhysics subobject offset
and jumps to0x6d3500. Keep this distinct from the MyTouch path.

A remaining prerequisite before restoring the class: slot0x3bc changes the
base CreateItemVPhysicsObject0x6d3190 into0x6d3320, which adds solid bit0x1000
before calling the base. The current CItem declares CreateItemVPhysicsObject
nonvirtual and the current const.h solid flags do not name this bit. Recover
its original trigger/physics meaning before claiming this entity faithful;
do not blindly copy an unsupported flag or replace it with a guessed flag.
No class implementation or compilation claimed for this evidence pass.


## Director output payload/context and Scavenge clock — continuation

Recovered CInfoDirector's actual handlers at ELF0x864f50..0x865154,
identified against its datamap at0xf4f1c4. The eight void notifications
(OnGameplayStart, OnPanicEventFinished, OnCustomPanicStageFinished,
OnTeamScored, OnScavengeRoundStart, OnScavengeOvertimeStart,
OnScavengeOvertimeCancel, OnScavengeTimerExpired) fire NULL activator,
Director caller and zero delay. Source now retains this context.

OnScavengeIntensityChanged is a real integer payload: handler0x8650d0
uses member0x500, calls variant Set with FIELD_INTEGER5 and the argument,
then value-aware FireOutput with NULL activator/self caller. Changed source
from COutputEvent (which discarded nIntensity) to COutputInt.Set. The nearby
0x8c52f0 function is InputFireScavengeMatchStart on info_gamemode, not this
notification: equal member offsets alone do not identify a class/method.

Native caller0x8a32bc belongs to the Scavenge clock updater0x8a31e0
(export FUN_008b31e0). Its fixed integer table at0xcd5b60 is
0,5,10,15,20,25,30,45,60,90,600. Remaining round time is rounded upward.
The state starts at0, lazily becomes11, and scans only lower levels.
It changes when threshold[level-1] < ceil(time) <= threshold[level].
No repeat within a band; scoring time bonuses never lower the urgency;
zero remaining time emits no new band. It notifies the first info_director
found, not a broadcast loop. Source now calls this path while the round
is active, before checking clock expiry, and resets the level per round.

The original Scavenge Update at0x8a3690 calls the clock updater at0x8a36bb
before its overtime/expiry checks. The original updater also calls
0x8a4bd0 before Hammer output. That helper visits connected players and
invokes Music::OnScavengeLevelChange at embedded Music vtable slot0x14c;
its raw player-state test atplayer[0x7db] !=2 still needs semantic recovery.
Music vtable0xceddc8 resolves that slot to0x8e4900 (export FUN_008f4900).
It gates the beat on music_dynamic_scavenge_beat, default1/flags0 from its
initializer0x3af38d, then plays Event.ScavengeLevel_01 through_10.
The native track table's index0 is not a valid ordinary level, so do not
invent a public zero/negative-level input while restoring the normal route.
This Music side effect is explicitly still pending; source does not pretend
an empty callback restores it. Full Scavenge/music parity remains unfinished.

Read-only validation: tests/check_retail_director_output_source.py checks
native context instructions, variant payload type, table bytes and the
source activation path. No native compilation or gameplay claim.

Additional solid-bit evidence for the pending script-item restoration:
export FUN_007ef450 is the original dynamic-prop bone-follower physics path;
its no-followers branch also sets solid bit0x1000 before static physics.
The flag's meaning must be recovered across physics/collision, not inferred
only from item pickup or guessed as a current const.h flag.


## point_script_template — 2026-10-31

Read native child records at ELF0xf41560, 18 x64 bytes: Template01..16 FIELD_STRING,
ForceSpawn FIELD_VOID ->ELF0x7d02c0/export007e02c0, OnEntitySpawned FIELD_CUSTOM.
Child field offset0x514 is its own COutputEvent, not the parent template output.
Native InputForceSpawn calls virtual slot0x324, then ScriptPostSpawn007dfc30 for
nonempty results, then output0063df10(this+0x514,this,this,0) only on success.
Native CPointScriptTemplate primary vtable0xcb1088 overrides CreateInstance at
slot0x324 with ELF0x7d09d0/export007e09d0. Current env_entity_maker uses a base
CPointTemplate pointer, requiring polymorphic creation in the TERROR build.

Native CreateInstance passes literal1 (MAP_SCRIPT) to DirectorGetScriptScope,
looks up InstanceTemplateSpawnTables, passes retained template/group tables and
AllowNameFixup, creates all entries via00b46d40, transforms through inverse of
template origin/angles and requested transform, then SpawnHierarchicalList.
It does not invoke Templates_StartUniqueInstance or ScriptPreInstanceSpawn.
This differs from the archived challenge-level lookup and is restored from native.

Parser00b46a70 dispatches vector3, float1, integer5, bool6, cstring0x1f and
nestedtable0x20; native integer/bool reach float KeyValue vtable0x88. Nested tables
represent repeated outer key connections (output arrays). Wrapper00b46d40 calls
ParseEntity00b46ce0 then ChallengeModeRecordScriptSpawnedEntity0089a9c0; it does
not DispatchSpawn before the template's hierarchical spawn.

Scope references adapt native ReferenceScope to existing branch
ReferenceTerrorScriptScope/ReleaseScript; no VM ABI extension. Classnames are
pooled so script argument storage is not borrowed after AddTemplate returns.
Replacing group tables releases prior adapter references; shutdown tolerates a
missing VM. These are branch lifetime adaptations, not proof of native save/restore
or script VM parity. Source/native contract test passes; no compilation or launch.


## Script-visible single/group entity creation — 2026-11-01

Native export00b46d80 (ELF0xb36d80) is the single table-spawn wrapper:
CreateEntityFromTable00b46d40 -> entity Precache(slot0x6c) -> DispatchSpawn
00b2de80(entity,1) -> Activate(slot0x94) -> GetScriptInstance0060e3d0.
Creation failure returns null. The original does not implement rollback after
DispatchSpawn; the port retains that order rather than adding an invented policy.

Group export00b47410 (ELF0xb37410) reads the first classname/spawn-table pair
from each outer element, creates unspawned entities, collects hierarchy entries,
and only then calls SpawnHierarchicalList006f0e70(...,true). Individual failures
print Failed to spawn group entity and do not reject already-created entries.
The function returns true after its hierarchy pass, including zero entities.
Both entry points are now registered by their original script-visible names,
SpawnEntityFromTable / SpawnEntityGroupFromTable, under TERROR. No additional
output is fired by these wrappers; entity-owned outputs retain their own logic.

Current Squirrel VM table iterator is verified at vsquirrel.cpp1334; both table
size and iteration reject arrays. Repeated output connections are represented
by nested indexed tables in the restored parser, not a claim that arbitrary
Squirrel arrays are accepted. This broader VM parity remains unverified.
Native/source test covers order and ownership; no compile or runtime claim.


## logic_auto multiplayer lifecycle: confirmed differences — 2026-11-01

Native006e6700 calls rules virtual88 (IsMultiplayer), then virtual90
(InRoundRestart); false ->output+4d0 OnMultiNewMap, true ->+4e8 OnMultiNewRound.
Both run inside the same global-state gate as load-specific outputs and
OnMapSpawn. Native006e66b0 Activate only calls base Activate and schedules Think;
it has no round_start listener. Current source's separate listener fires outside
that gate, while Think always chooses OnMultiNewMap. These are unresolved defects.

Actual rules RTTI16CTerrorGameRules0xc1ba16/typeinfo0xc1ba2c/vtable0xc1bfa8
slot90 ->ELF0x4f3cf0/export00503cf0. Its predicate is Director008727a0 OR
(Director00872780 AND curtime < rulesfield244 +1.0). 008727a0 tests pending
global0xffdb68 or Director+28c; 00872780 tests Director+28e or same global.
Global moves to+28e at native OnMapLoaded00873a00; transition restoration
00878370 clears+28c after player restoration. Do not substitute game mode,
map number, a safe-area flag, or scenarioEnding for these states.

Current rules inherit CGameRules::InRoundRestart=false through CMultiplayRules,
CTeamplayRules, CCSGameRules. The separate CTeamplayRoundBasedRules PREROUND
implementation is not their base. Routing through the current getter alone is
therefore insufficient and would suppress restart output. Native timestamp244
is compared/updated during RestartRound00505d80 before map cleanup and also
read by00503d50; exact timestamp/state ownership remains to restore.

Reproducible audit: tools/audit_logic_auto_dispatch.py writes
logs/logic_auto_dispatch_audit.json with confirmed mismatches and pending owner.
A successful audit run verifies evidence, not source parity; no runtime tested.


## logic_auto prerequisite: exact restart epoch — 2026-11-01

Resolved rules offset244 = m_fLevelStartTime. Original stringELF0xbfe624 is
referenced by two network-table initialization argument sequences at425329 and
4fad91; their immediately preceding offset argument is244. Adjacent network
m_flGameStartTime uses248, ruling out the gameplay clock alias. Native current
timestamp write is movss xmm0,0x244(edi) at4f6194, reached from RestartRound
4f5e73 when globals.curtime differs. Change notification at4f6185 precedes it;
control returns to4f5e80 before player resets, cleanup and map I/O. Source now
updates its existing replicated m_fLevelStartTime before CleanUpMap.

Director flag write evidence from actual instructions supplements truncated
Ghidra output: OnMapLoaded863b80 tests28e (or pending global via861a70), then
sets28c=true at863d28, false at863bab otherwise. Scenario restart8877c0 sets
pending global at877a46,28e at877a4d,28c at877a5b; after round-reset vtable40
it clears28c at877ae6 while retaining28e. Independent transition restoration
878370 clears28c only after its player-restoration condition. These states
remain to adapt faithfully; timestamp restoration alone does not fix output
selection. audit_logic_auto_dispatch.py verifies metadata/store and reports
remaining differences explicitly. No compiler/game invoked.


## Restored restart query and logic_auto dispatch — 2026-11-01

Source now represents pending global, current restoration28c and prior load28e
separately. Pending survives level shutdown, level init consumes it into current
and prior flags, ordinary Reset preserves both. Accepted round reset brackets
map cleanup/I/O with current=true, prior=true then current=false. Current clears
at saved-roster completion; prior remains for the strict one-second query window.
CTerrorGameRules now overrides InRoundRestart with native00503cf0's predicate,
and TERROR logic_auto chooses exactly one multiplayer output inside Think's
existing global-state gate. Extra round_start listener/inheritance is excluded
only from TERROR; original CSGO path remains in place.

Additional native controller fallback proof:00878300 counts team members and
subtracts callback00890ad0 for survivor bots without a valid human spectator.
Actual callback instructions ELF880b5f invokes IsBot, checks spectator user ID
atbot+4308, resolves it through UTIL_PlayerByUserID0xb1b160 and checks IsPlayer;
otherwise increments subtraction count. Source uses its existing spectator
EHANDLE equivalent. Native008f60d0 counts restoreState!=0 as restored, not pending.
Current snapshot owner implements these saved-record counts and terminal flag
clear but does not thereby restore native missing-roster recreation008f7d90 or
all infected snapshots; those remain required work.

Reproducible checks: tests/check_retail_transition_state_source.py and
 tools/audit_logic_auto_dispatch.py. They verify native flag writes, query,
source reset bracket and strict deadline, branch/event contexts and exclusion
of TERROR's synthetic listener. The audit's zero known dispatch differences
is deliberately separate from unestablished full transition/runtime parity.
No compilation or game launch; community map and chapter/retry behavior remains
unverified until actual runtime testing is authorized and performed.


## Mode HUD wiring and common attack reach — 2026-11-01

- Continued the user's expanded mode/HUD/common-infected request without building,
  launching or deploying. This is a verified source restoration step, not full
  mode parity or completion of the preservation goal.
- Original VPK fullscreen resources use class-name block keys and different
  fieldName values (CVersusModeScoreboard/VersusModeScoreboard, CVersusModeResults/
  VersusModeResults, CScavengeModeScoreboard/ScavengeModeScoreboard). SDK BuildGroup
  matches the block key, so existing programmatic children could be duplicated.
  Shared Terror resource loader now aliases a block only to an existing direct
  child with the authored fieldName, leaving factory-only controls unchanged.
  Survival uses this same loader instead of a separate one-screen workaround.
- Scavenge timer, map-driven pour progress and scripted mutation HUD now update
  through CHudElement::Think, reached by CHud::DoElementThink. Progress remains
  enabled by its replicated map entity in campaign as well as Scavenge.
- Added the missing fullscreen Scavenge result owner in existing compiled
  scoreboard files, registered in the shared viewport. Loads original resources,
  updates five round columns and match totals relative to the local team, leaves
  unplayed halves blank, formats original localized labels independently, and
  handles map-cleared/time-expired/wipe/round/match messages. Director shows it
  after completing the half, hides it before restart, and sends it to late
  joiners. Captures final time BEFORE invalidating the round timer; overtime
  ends with zero. No copied or fabricated .res artwork and no project additions.
- Common reach difference: native InfectedAttack::OnPunch export00a2dc00 reads
  z_attack_max_range parent at ELF01015cdc and calls secondary INextBot vslot114
  at ELFa1dd1a. Infected secondary vtable ELF00d1243c selects ELF00743c70, whose
  body computes nearest point on the bot hull then distance from the target hull
  and strictly compares computedRange<range. Source already has this query, but
  common attack selection/contact used center-to-target-hull instead. Restored
  GetRangeTo in selection and IsRangeLessThan in animation-event contact, retaining
  facing, obstacle traces, cooldown and damage logic. No enlarged hitboxes.
- Checked original ZombieBotLocomotion vtable ELF00d19a08: run slot79 reads
  cached membera8 (ELFa47290), walk slot80 ELF0052e440 reads75 at ELF00c09df8.
  Constructor ELFa42d04..a42d2e uses RandomFloat(0.9,1.1)*z_speed. Existing
  source values match; did not tune speed to disguise the reach error.
- Passed check_retail_mode_hud_source.py (includes original ELF contracts),
  check_survival_results_source.py, check_retail_gamemode_lifecycle_source.py,
  check_retail_output_source.py, check_retail_transition_state_source.py and
  check_carryable_destruction_source.py; changed-file whitespace check passed.
- Still pending: Scavenge original timed score-count/tiebreak animation and
  per-round winner highlights, original match state/tie/rotation verification,
  full Survival wave and Versus lifecycle parity, remaining map entities/I/O,
  further common behavior/animation/attack tracing, and all runtime validation.
  The new Scavenge result panel currently presents final scores directly; it
  does NOT reproduce the original timed result animation yet.


## Scavenge result sequence and tie rules restored — 2026-11-01

- Previous goal turn made source changes and recovered native contracts (progress).
  Revalidated current worktree and native code, then continued the actual full
  preservation goal; no narrowing of completion criteria or status change.
- Recovered original client score-step arrays ELF data (exact ranges:
  e48ac0, e48ae0, e48b20, e48b60, e48b80). Five distinct sequences: match,
  match with equal cans, round with equal cans, round, and first half.
  Compared complete action/delay pairs byte-for-byte with current C++ tables.
- Existing Scavenge score owner now advances counters on original VGUI ticks:
  250 ms ordinarily, 20 ms during time comparisons, back to250 at termination.
  Original score effect0.25, time effect delay0.05, duration3.0 and sound0.1
  ConVars with native names/flag2 (DEVELOPMENTONLY), verified at initializer
  ELF003c3864..003c3939. One score increment per eligible tick; original strict
  now>deadline comparison, phase hold after count, no fast-forward loop.
- Restored TieBreakerPanel with original scavengetiebreakerpanel.res, original
  timings/labels, zero/singular/plural descriptions, both time counters, winner
  colors and final reveal. Scoped parent label lookup to direct children to
  avoid changing the nested tie-panel title. Start_score_animation fires once
  per ended-half snapshot. Resource reload preserves the animation state.
  Original sounds: ZeroScore/RoundScoreIncrement, RoundTimeIncrement,
  OpenTiePanel, DisplayChange, MatchScoreIncrement, MatchScoreFinal.
- Native server008b3dd0 revealed earlier source logic was wrong: a true tied
  round awards BOTH match teams; it is not replayed. Equal nonzero can counts
  compare last-pour elapsed time (lower wins); zero cans compare survival
  duration (higher wins), defaulting ordinary no-can timeout to initial time.
  Restored these decisions, both point awards and consuming every played pair.
  Equal-cans halves retain tied restart delay even if time decides the winner.
- Native client004f0990/server005078d0 store/query a winner per round using
  persistent match-team numbers1/2 (zero tie), not physical survivor/infected
  team2/3. Kept existing five-element netprop; fixed both client/server queries,
  server write, per-round highlights and persistence across team flips. Explicit
  round query adapts the port's existing zero-based indices, -1 means current.
- Restored original match-termination predicate: early majority except an equal
  match score before the final allotted round; ties may finish the last round.
  scavenge_round_finished now also reports fully played tied rounds;
  scavenge_score_tied belongs to the pour which catches the opposing score.
  Match-finished event uses native forced creation and winners0/1/2 payload.
- Verification: new check_retail_scavenge_results_source.py compares all five
  binary tables, native ConVar defaults/flags and source decision expressions
  across seven scored/zero-can tie cases. Existing HUD, Survival results,
  Scavenge music, mode lifecycle and transition source checks all passed.
- Verification caveat: check_native_versus_progress.py was mistakenly invoked
  before inspecting its implementation; it compiled and ran an isolated test
  executable in a temporary directory. It did NOT build/deploy/launch the game.
  Acknowledged this to the user; all subsequent checks were read-only Python.
  Do not run this compiler-backed test under the user's no-compilation request.
- Still pending: full Scavenge match-end/session rotation and full native mode
  lifecycle comparison, complete Survival waves/Versus state parity, remaining
  entity/I/O restoration, common behavior, and runtime verification. Passing
  source checks or reproducing data tables does not prove full-game parity.


## Hard Rain arrival landmark and campaign preservation investigation — 2026-11-01

- User explicitly steered active goal to NAV attribute semantics, c4m1->c4m2
  arrival outside map, Hard Rain revisitable supplies and community campaign
  preservation. Read both supplied attachments as documentation/log evidence,
  NOT commands to execute (no script_execute, -dev or addon scripts executed).
- Mission attachment describes revisitable and revisit_source, exact transforms
  for supplies, templates for new return-map supplies, and Director journals.
  Console attachment is original Left4Dead2 build10097 on c4m2_sugarmill_a;
  it records checkpoint bounds,22 spawn snapshots and their recreated origins.
  These logs are reference evidence, not a runtime test of this port.
- Revalidated actual VMFs: c4m1 info_changelevel targets c4m2_sugarmill_a with
  landmark_c4m1 at4032,-1600,296.25; c4m2 contains the corresponding landmark
  at3776,-1728,296.5. It has no info_player_start/info_player_coop/survivor_spawn
  and no entrance changelevel pointing to itself. Outgoing trigger_changelevel
  uses a different landmark c4_truckstop for c4m3. Thus earlier NAV fallback
  that searched an entrance brush targeting the current map cannot recover
  this arrival anchor from c4m2. Original log x/y recreation delta=-256,-128
  independently agrees with these actual landmark coordinates.
- InfoChangelevel calls engine ChangeLevel(map,NULL), intentionally avoiding
  changelevel2/singleplayer save-restore. That loses the engine levelInfo
  landmark. Added SDK adapter TerrorSetTransitionLandmark in existing NAV owner:
  copy destination/name into process-lifetime char buffers before transition
  save callbacks and again at commit. A nextlevel override to another map
  explicitly clears the unrelated landmark. Common triggers include/calls
  remain within their existing TERROR guard; CSGO behavior unchanged.
- FindInitialCheckpointAnchor now checks this explicit arrival before inferred
  incoming brushes, after native engine save-data landmark. Requires both
  Director WasInTransition and exact current destination, and resolves only
  an info_landmark. Nav Reset/string-pool turnover cannot invalidate the copied
  strings; manual map loads cannot reuse the stale anchor. No map-name special
  case, no guessed coordinate or fallback teleport. Existing PLAYER_START vs
  CHECKPOINT policy is unchanged pending its complete native audit.
- Passed read-only check_campaign_entry_landmark_source.py against both actual
  VMFs plus source guards/delivery order. Also passed retail transition state,
  mode lifecycle and output source checks; changed-file whitespace clean.
  No compiler, generated executable, game launch or deployment this turn.
  Runtime placement is NOT verified, nor is this proof of all NAV semantics.
- Concrete missing campaign systems: matchmaking already reads revisitable and
  revisit_source into mission metadata; DirectorItemManager OnBeginChangeLevel
  merely Reset()s, and no manager consumer uses these keys. Native008a6990 tests
  revisitable then calls008a64e0 to record a map snapshot;008a4ba0 looks up a map
  name in0x94-byte entries (128-byte name plus vector). Native008a6cc0 detects
  revisit_source (or same map in second versus half); a found snapshot suppresses
  newly authored weapon_spawn population, including an empty saved snapshot.
  Recover full snapshot gather/restore instead of implementing only pickup IDs
  or a random-density approximation. ELF008964e0..00896990 disassembly confirms
  gather helper00896200 for multiple native classname/type tables followed by
  append helper0089b4e0. Decompiler falsely marks string-copy as noreturn, hiding
  most of this body; assembly is required for faithful restoration.
- Original checkpoint inventory recreation is separate from revisit snapshot:
  native exported008640xx uses serialized classname/pos/angles/positionFixedUp
  and landmark fixup before entity recreation. Must preserve selected weapon,
  counts, loose weapons/props and rollback behavior, not just mark used origins.
- Journal functions were previously restored but CDirector::Reset currently
  clears the journal on every level and round. Still need native cross-level
  ownership and restart rollback before claiming campaign journal preservation.
- Next requirements retained: all NAV bit meanings and actual consumers, full
  revisit supplies/direct loading/round-retry behavior, complete checkpoint
  item/prop transition, journals and mods/community campaign I/O. Scavenge,
  Survival, Versus and full entity/output preservation goal remain active.


## Revisitable item snapshots connected — 2026-11-01

- Previous turn was progress: arrival-landmark adapter plus actual c4m1/c4m2
  VMF/log evidence. Revalidated current worktree, then restored campaign item
  state paths rather than adding only metadata names or a used-item blacklist.
- Assembly recovered beyond false Ghidra noreturn annotations:
  exported008a64e0/ELF008964e0 gathers17 fixed spawn classes from ELF00cd4c60
  through00cd54df, four prop models from00cd4a60..00cd4c5f, generic weapon_spawn
  and weapon_melee_spawn. Gather helper ELf00896200 classifies kind0=classname,
  kind1=prop model, kind2=configurable weapon, kind3=melee. Corrected record
  detail: entries are0x24 (36) bytes: six floats plus three scalar fields,
  NOT just a position or Hammer ID. Count comes from CWeaponSpawn+144c;
  configurable type uses virtual3cc, melee uses1468 plus entity spawnflags148.
  Map entry is128-byte name plus a vector (0x94 total); groups are0x1c bytes.
- Native008a74d0/ELF008974d0 looks up revisit_source, deletes original item
  population on a found snapshot, recreates the groups at saved transforms and
  returns before density placement. ELF00897df0 ORs spawnflags32768;00897e28
  restores count before Spawn, configurable selection at00897fc8, melee state
  and flags at00897f20. Native table list and bit instruction independently
  checked in new read-only source/binary test.
- Added map-keyed, owning KeyValues snapshots to existing DirectorItemManager.
  SaveRevisitItems reads the current mission's revisitable key and runs before
  OnBeginChangeLevel Reset. History is distinct from map entity handles and
  survives ordinary Director Reset and level string-pool turnover. It owns
  copied class/model/weapon/script names, transforms, remaining quantities and
  melee flags. Empty snapshots are valid, replaced by later captures of the
  same map, and retained after restoration for retries. Destructor and fresh
  nontransition scenario load release history. No Hard Rain/map-name special
  cases: community campaigns use their existing mission metadata.
- RestoreRevisitItems uses revisit_source after map entities exist, both at
  ServerActivate and round recreation. Missing history returns BEFORE removing
  anything, retaining ordinary placement for direct map loads. Found history
  removes native-table supplies, creates saved entries, installs transforms,
  model/selected weapon/count/melee state BEFORE DispatchSpawn, then rebuilds
  manager handles. Newly created template supplies later in the round remain
  with Hammer/VScript owners. No pointers/string_t from the old level retained.
- SDK adapters: CWeaponSpawn is a hidden dispenser with a separate visible gun;
  remaining quantity uses m_remaining, cached weapon ID uses its selected class
  string, melee subtype uses its script name rather than a level-local index.
  Its native restore flag32768 bypasses another density decision. Spawn removal
  already removes its unowned visible gun, so both halves of the SDK dispenser
  are cleaned together. Hidden portable-prop backings already carried through
  SDK carryable proxies are excluded from uncollected physical supplies to
  avoid duplicating carried inventory. Laser supply uses this port's upgrade
  entity owner; no new class stubs or project files were introduced.
- OnMapLoaded now excludes marked-for-deletion spawns when rebuilding registry.
  A developer log uses the native REVISIT source-found message, without hiding
  unrelated console diagnostics or invoking any attachment commands.
- Passed check_revisit_items_source.py: all19 native class names/four models,
  remaining counts/selection/transforms, empty captures, missing-source fallback,
  save-before-reset, replay-on-retry lifetime, pre-Spawn setup and original flag.
  Also passed read-only arrival-landmark, transition state, carryable destruction
  and mode lifecycle checks. Changed-file whitespace check passed. No compiler,
  generated executable, game launch or deployment in this continuation.
- Not yet full native campaign preservation: actual Hard Rain roundtrip/retry
  remains untested in game; checkpoint inventory/loose weapon/prop transfer and
  landmark-position fixup are separate missing systems. Versus's initial-layout
  snapshot timing is still unrecovered (must NOT snapshot depleted first-half
  end state), as are complete native session/campaign-reset ownership, journal
  rollback/cross-map persistence and every NAV attribute consumer. The existing
  game-mode/entity/output goal stays active; static checks do not prove parity.

### Journal evidence supplement (2026-11-01)

The decompiler's exported0087eb80 stops after Msg incorrectly. Full ELF86eb80
body proves synchronous name lookup/empty-input dispatch and consumption;
86ed20 proves CreateNewJournal category replacement before active-name copy.
Native task stride0x324 stores three inline strings, categories at+5, targets
at+0x111, input names at+0x21d. Journal vector embedded in Director+0x508,
active-name+0x521, initialized by global Director construction. Cross-map
records must not be cleared by the SDK's broad CDirector::Reset. Concrete
consumer: c4m1 BarricadedHouses Create/Write -> c4m4 Execute. New read-only
check_director_journal_source.py ties VMF usage and original binary to this
repair. No runtime claim; detach-before-dispatch remains a documented port
adaptation, and complete retry/recursive consumption parity is unverified.

### BATTLESTATION production bot consumer restored — 2026-11-01

- Previous goal turn made concrete journal source changes with binary/VMF
  evidence and passed read-only checks: progress. Continued goal remains active.
- Existing SurvivorLegsBattleStations was unreachable from either production
  legs policy and never read BATTLESTATION. It duplicated main-stack aiming/fire
  and retreated a fixed200 units instead of navigating to a marked station.
- Recovered native collector exported00953b90 / ELF00943b90: traverse connected
  unblocked TEAM_ANY floor/ladder areas only while spawn role has0x140
  (BATTLEFIELD|FINALE); collect0x20 BATTLESTATION areas. A bare station does not
  allow traversal across an unmarked corridor. Reused common surrounding-area
  search with identical default options in existing action owner, no new files
  or VPC registration. Actual candidate selection now reads these attributes.
- Native legs dispatcher ELF009505ce tests0x140;0095062c supplies500 radius;
  compares each station's flow at0095066a against bot flow00950685 before action
  creation00950698..00950760. Its scan timer usesRandomFloat(3,5) at00950513.
  Connected both existing StayClose and MoveOn callers, after their movement
  ownership and rescue-vehicle gates, with a dedicated scan timer each.
- Native selector ELF00942670 waitsRandomFloat(.5,2); no human chooses a random
  candidate. Human branch waits body stillness and sb_battlestation_human_hold_time,
  rejects unblocked/damaging/crowded candidates, uses human-area potential
  visibility and sb_max_battlestation_range_from_human, retaining an existing
  visible station with .5 squared-distance hysteresis (ELF00942c18).
  Existing shared CTerrorPlayer IsStill/GetStillTime supports native body-only
  query. Nearest living human is the SDK team-situation adapter.
- Native full-station helper009525f0 / ELF009425f0 uses integer capacity
  max(1,areaXY*0.00017777778) and excludes own area occupancy. Native float
  atELF00cfb8f4 is1/5625 (75x75); hysteresis float00bebe00 is.5. Existing registered
  convars maxrange750/giveuprange1500/holdtime4 verified from original constructor
  ELF003b36c9..003b3770 and original string data cfbcA4/cfbcCC/cfbd64. No duplicate
  convars added. station pointers are action-scoped, not across level loads.
- Replaced generic retreat/fire loop with real PathFollower/SurvivorBotPathCost
  navigation. Invalid/full/damaging/too-distant stations reselect; off-mesh,
  failed route, Tank arrival and completed defense yield to the parent policy.
  Scripted-event getter reproduces native no-finale suppressed&&!specialRespawn
  or active-finale stage6 predicate (ELF0095029c and00942cb0). Main owns combat;
  legs no longer releases its fire button. Existing player hurry command retains
  SDK priority and yields out of this action.
- Important limits: this is not full native SurvivorBot parity. PathFollower
  route goal currently uses the station center and a1s replan adapter; precise
  native intra-area positioning, pose/crouch/minigun reactions, pace selection,
  complete root priority order, native team-situation leader choice and all
  alternate L4D1 NPC legs policy still require comparison. No runtime proof.
- Passed new READ-ONLY check_battle_stations_source.py: independent native
  instruction constants, original convar strings, collector boundary, occupancy,
  both live callers, movement ownership and absence of legs fire ownership.
  No compiler, generated C++ execution, build, game launch or deployment.
  All other NAV attributes and broader entity/mode preservation remain active.


### 2026-11-01: c2m1 setup and Scavenge limits/reasons
- Installed c2m1_highway.bsp lump0 uses L4D2 version/offset/length ordering.
  Its gamemode_survival post-I/O output spawns ptemplate_survival through
  relay_setup_survival. Template01/02 are survival_props/survival_brush and
  include concrete barricade prop_dynamic models and solid func_brush volumes.
- Native embedded server bootstrap starts at ELF00f59b7b with
  function __CollectEventCallbacks. Imported through FireScriptEvent, excluding
  Debug watches; compare original bytes after trailing-space normalization.
  Scopes are weak references, duplicates are skipped and expired scopes removed
  during reverse dispatch. Engine already fires player_connect_full; no duplicate
  game DLL event was added.
- env_physics_blocker ShouldCollide ELF0067ba60: movement collision group8;
  role1 TEAM1, role2 bit31, role3 bit31|TEAM2, default all three. Enabled flag
  toggles solid state. Native angle/type4 physics construction still requires
  runtime comparison with this SDK's OBB/static-physics adapter.
- Client008450c0 toggles ScoreToBeatLabel/Digits on rules second-half flag.
  Client0084f3e0 chooses icon_team_record_small after medal targets; shipped mode
  resources use real Labels for digits. No reason to replace images/custom
  controls with generic Label fonts. Original VMTs remain unchanged.
- Original Director post-round jump table ELF00cd1d24 (decimal13442340):
  reason9/10 -> ELF00878260; reason12 -> ELF00878290. Match-finish callback
  Ghidra008b2f80 calls Director00876e50 which sends PZEndGame to env_outtro_stats
  (creates that entity if absent). This native post-match flow is still pending.
- Script descriptor C2912 cause: BEGIN_SCRIPTDESC_ROOT_NAMED expands explicit
  GetScriptDesc specializations (public/vscript/ivscript.h), which cannot live
  in the helpers' anonymous namespace. Descriptor/class are now global; the
  VM instance remains static. No compiler invoked to validate this repair.


### Scavenge post-match PZEndGame, original instructions and adapters
- Native datamap input pointer ELF00f21e98 =00677340 (Ghidra00687340).
  Server constructor ELF0038db0e flags0, default pointer0038db1a ->00d0663c
  string12; post-period default00c409f5 string5. Exact native convar names kept.
- Input00677340 resets 66 bytes of per-client team/vote cache and result0;
  sends PZEndGamePanelMsg byte1; arms think00677560 at now+1 and starts 12s timer.
  Payload00677150 is eight bytes in order potential/yes/no/finished for team0,
  then the same fields for team1. Vote acknowledgment is one byte (yes?1:0).
- Count00676d60: connected eligible humans in roles2/3; completed team is all
  ballots cast or elapsed timer. Before expiry, a finished team's no>=yes
  (compare00676faf, cmovge00676fb6) sets both finished. Final006776a8..0067776c
  fails iff a nonempty team has no>=yes. Not a majority pooled across teams.
- Resolved think00677560 waits post-period5; panel0 then result1 ->00874a60,
  result2 ->00876d80. Original competitive rematch00874b98..00874bec selects
  current map for Director008748e0; SDK reload directly uses engine ChangeLevel.
- Client original message registrations are 1/1/8. CPZEndGamePanel resource uses
  VoteActive/VoteWait/VotePassed/VoteFailed, mode images and two vote-box panels;
  default HudLayout centers the 354x200 panel at c-177,c10. Authored assets kept.
- Native Scavenge end helpers Ghidra008b50e0/008b51e0/008b52f0 add flags80004020,
  hide HUD149 and change presentation. Named SDK flags used for frozen/godmode/
  unblockable and weapon-selection/health/misc/crosshair, as player flags shifted
  in this branch. Exact third-person end cameras/ability cancellation pending.
- SDK-specific differences explicitly pending: EHANDLE identity versus native
  index cache; immutable resolved snapshot for late joins; each local viewport
  renders its own counts rather than original shared split-screen legends;
  existing DisconnectToLobby closes session rather than proving Steam lobby
  retention. Source checks prove wiring/decisions, not full native parity.

### Versus scenario-exit event payloads (reasons5/6)
- Native StartScenarioExit dispatch ELF00874350 initializes winner0 at00874377,
  message pointer00d44982 (empty string) at0087437e and time0 at00874385.
  After scenario preparation it emits all four fields winner/reason/message/time
  at008743bc..00874416. The event time is not the restart countdown duration.
- Reason5 timer setup returns through ELF00873840, assigning message
  #L4D_Scenario_Restart (ELF00ccd4be). This write was absent from the truncated
  decompilation because timer helpers were incorrectly marked noreturn.
- Reason6 prepares either the chapter handoff or PZEndGame, then returns to
  event delivery with winner0/message empty/time0. Restored that intermediate
  event after preparation on both routes, without re-committing scores.
- A named enum value6 and a local server helper in TerrorGameRules.cpp preserve
  these payloads; reason5 no longer publishes GetWinningTeamNumber or its
  10/15-second delay as the event winner/time. Other mode metadata remains a
  separate audit item, not implicitly covered by this Versus correction.
- Reason0 (first-half restart) uses one second (ELF00beb0ac; load0087398e),
  restart message and an early Director half-state toggle (00873a07), before
  returning to the event writer. Port now separates HALF/MAP restart phases:
  HALF marks secondhalf, emits reason0 and waits before cleanup/team swap;
  finishing HALF explicitly bypasses reason6. MAP retains four-second handoff.
- Native preparation008739e5 ->0087df70 iterates players and invokes009aa300
  ->008feb70. Actual008eeaa0 finds/unlinks a saved player record (008eeac7,
  008eeb07); this is not an instruction to remove the current inventory.
  Port removes only the matching survivor snapshot through the existing
  FindPlayerSaveData adapter, before changing half state. The adapter's identity
  and map filtering still require a broader original record-manager audit.

### point_prop_use_target output contexts
- Weapon and item OnCacheInteraction follow-up: the trace in the native
  touch eligibility helper (ELF 0x6d4670) passes collision group 8 and mask
  0x0200400b, matching COLLISION_GROUP_PLAYER_MOVEMENT and MASK_SOLID in
  item_world.cpp. The weapon touch path 0x3f4d80 dispatches its output
  at 0x3f4e19 after eligibility succeeds, then checks the no-pickup
  spawnflag. The item touch path 0x6d4b60 dispatches at 0x6d4be1 after
  the same eligibility check, before pickup permissions. Both pass the
  touching player and the source entity. This verifies those call sites
  and the shared trace parameters, pending runtime and forced-touch review.
  The vehicle early return at 0x6d46a1 preserves AL from the vehicle
  predicate and skips the xor at 0x6d4686. Restored the SDK true return
  for that branch, correcting the earlier interpretation of the jump.
  The ordinary item touch entry has no force argument and branches out
  on failed eligibility at 0x6d4bc6 before output dispatch. The SDK force
  wrapper is used by CCSPlayer::GiveNamedItem, so Terror now runs the
  same eligibility gate even if that inherited wrapper is reached.
  CTerrorPlayer's own named weapon grant equips directly. The native
  named-item grant lifecycle is a separate pending comparison.
- Base weapon-use follow-up: CBaseCombatWeapon output records 0xf054e0,
  0xf05520, 0xf05560, 0xf055a0 remain separately owned by that base.
  Native Use at ELF 0x5ef1d0 first emits OnPlayerUse with input activator
  and caller (0x5ef206/0x5ef20a), attempts player BumpWeapon at 0x5ef21c,
  then, on failure, invokes player physical pickup with limit=true through
  vslot +0x6ec. Port fallback was compiled only for PORTAL2. Restored it
  under a separate TERROR branch, retaining Portal behavior and all other
  branches. CTerrorWeapon::Use already delegates to this base entry.
  Native byte/source assertions PASS, including original contexts and
  branch sequence. Focused diff --check passed. Player physical-pickup
  admission, other weapon output dispatch and runtime parity remain pending;
  no compilation or resource edits.
- Held-can predicate follow-up: ELF 0x8a4eaa..0x8a4ef4 checks live survivor,
  obtains the active weapon via 0x4e27e0, calls its weapon-ID virtual at
  slot +0x638 and compares to 16. No incap/hanging/domination test appears
  in that predicate. HasCarriedCan now checks TERROR_WEAPON_GASCAN through
  the actual active weapon rather than classname and removes those extra
  status gates. Connected/alive/survivor admission remains. Original loop's
  additional client-state exclusion at player +0x1f6c is identified in the
  follow-up below; no full predicate/runtime parity claim. Node assertions
  checked the native virtual-call and compare bytes plus production source,
  PASS. Focused diff --check passed; no compilation or resource edits.

- Held-can connection field resolved: native leave helper FUN_0046e890
  emits game_playerleave and writes 2 to player +0x1f6c. This is the same
  field excluded by ELF 0x8a4d47. SDK PlayerConnectedState assigns 2 to
  PlayerDisconnected, and CBasePlayer::IsConnected returns state != that
  value (including disconnecting state 1), so the current connected check
  already maps this native exclusion. Expanded the existing Scavenge
  clock/music checkers with native deadline/weapon-ID bytes, production
  timer separation, actor filters, next-update cancellation and score
  intensity reset. Targeted Node native/source assertions PASS; the full
  Python suites were not run because no interpreter is installed. Static
  checker additions do not establish runtime behavior. No compilation.
- Overtime grace follow-up: complete ELF 0x8a3540..0x8a368b shows a
  separate deadline timer at mode +0x1c, invalidated while a can is held.
  Without a held can it starts at current time plus grace, then checks
  deadline equality/expiry before positive round-clock cancellation. The
  port now uses CountdownTimer instead of subtracting frametime from a
  float. Picking up a can invalidates that deadline; a later drop starts a
  fresh grace period. Round clock reporting now remains the accumulated
  round clock (native FUN_00507770 clamps it to zero), not grace seconds.
  Scoring no longer synchronously cancels overtime; Update observes the
  new clock. Timer expiry clears overtime before Hammer notification, as
  native FUN_008b3430 does. Static production assertions and native-order
  boundary scenarios passed, including pickup/reset, equality and expired
  grace taking precedence over a positive clock. This is not a game test;
  held-can eligibility, replication and full round flow remain unverified.
- Scavenge intensity after scoring: native FUN_008b2fa0 applies bonus time
  and writes zero to the mode cursor at +0x28. FUN_008b31e0 then reads
  FUN_00507770 (accumulated round time), rounds upward and selects from
  the native interval table. The port failed to reset its intensity cursor
  and read the overtime grace countdown instead. OnTeamScoreIncremented
  now resets m_nIntensityLevel after the bonus; UpdateIntensity reads the
  rules clock. Static assertions checked these production paths and the
  table's 4s -> 24s reset case. The small arithmetic check is not a runtime
  music test. Full overtime grace/cancellation timing remains pending.
  Focused diff --check passed; no compilation or original-resource edits.
- Scavenge overtime/timer output follow-up: native FUN_008b3430 clears
  overtime, optionally invokes player-music helper FUN_008b4fc0, then
  resolves the first info_director for the appropriate Hammer output.
  Timeout branch FUN_008b33a0 likewise resolves the director. Neither
  publishes a corresponding game event; both names
  scavenge_overtime_cancel/scavenge_timer_expired are absent as native
  NUL-terminated literals. The port's combined NotifyScavenge helper was
  additionally manufacturing those game events. These two routes now call
  NotifyScavengeDirector only, preserving existing Hammer outputs and
  cancellation music. Native overtime start still explicitly publishes
  begin_scavenge_overtime before music/I/O and is unchanged. No runtime
  claim; full overtime eligibility/termination remains under audit.
- IncrementTeamScore input audit: the native string at ELF 0xcce22c is
  referenced by input record 0xf4ec60, bound to ELF 0x8655d0 (export
  FUN_008755d0). It routes the integer input through the GLOBAL Director's
  FUN_00875540 with no player argument, rather than merely firing output
  on the receiving info_director. Native score helper 0x865540 updates
  rules first, dispatches the first director's OnTeamScored next, then
  performs mode-specific score processing. The current input implementation
  only calls NotifyTeamScored and is therefore NOT restored. Existing
  OnGasCanInserted requires a live player and cannot substitute for this
  input: native accepts an absent player and also has distinct team<=1
  behavior (rules increment skipped, output/mode callback still run).
  Required next change: centralize the score transaction in CDirector,
  separating raw rules increment, output and mode callbacks; route map input
  and gascan completion through it without counting the same can twice.
  Preserve campaign/custom-finale handling and snapshot score ownership.
  No source implementation or complete-input coverage claimed by this audit.

- Score-transaction implementation follow-up: CDirector::IncrementTeamScore
  now owns raw rules increment -> first info_director OnTeamScored -> mode
  callback. InputIncrementTeamScore routes its integer value to that global
  transaction without manufacturing a player. Successful gascan completion
  and the existing Scavenge player wrapper use the same entry. The Scavenge
  callback reads the resulting current-half score rather than incrementing
  it a second time, and accepts a null scoring player. Team<=1 skips the raw
  scoreboard increment but still dispatches output and mode processing;
  the Scavenge objective decrement remains independent, as native helper
  FUN_008b2fa0 shows. Campaign/custom finale adapter retains its existing
  progression but no longer independently broadcasts OnTeamScored.
  Node static assertions checked native input/completion bindings, source
  dispatch order, optional player and absence of duplicate raw increments,
  PASS. Updated the existing Python source checker for the centralized call;
  Python itself remains unavailable. Focused diff --check passed. Native
  last-scorer storage, full non-Scavenge eligibility, event payload/timing and
  runtime score/round/campaign fidelity still need verification.

- Score-side predicate follow-up: native FUN_00508460 calls FUN_00506790
  before mapping the active side; FUN_00506790 explicitly reads the mode's
  playercontrolledzombies metadata. Replaced the generic-cooperative test
  with HasPlayerControlledZombies so inherited mutations and non-player-PZ
  modes use the native distinction. The unused native last-scorer slot
  remains pending consumer/lifecycle identification; no synthetic accessor
  was added. Also repaired the existing timed-button source checker to
  follow IsUseComplete into its actual base-header implementation after the
  script-target override, retaining its original strict-after-deadline
  requirement instead of weakening it. Equivalent Node assertions checked
  the native JA bytes, production dispatch/order and score predicate, PASS.
  Python unavailable; no compilation or runtime validation.
- Director score-routing follow-up: native FUN_00875540 first updates the
  rules score, then calls FUN_008754d0, then the Scavenge mode helper
  FUN_008b2fa0. ELF 0x8654d0..0x86553c resolves info_director once with a
  null previous entity, and fires output member 0x488 with null activator
  and the found director as caller. Both gascan score adapters previously
  broadcast to every info_director. They now select only the first; the
  Scavenge adapter dispatches before bonus-time/overtime processing.
  Node assertions verified original lookup/context bytes and source
  routing/order, PASS; focused diff --check passed. Full mode event ordering
  and score lifecycle remain pending; no compilation or runtime claim.
- Geometry follow-up: the complete native connected-use validator at
  ELF 0x5148d0..0x5149a1 contains no distance calculation, position query
  or trace. Its non-player-target path tests the held-use mask and actor
  state. Wrapper 0x520820 dispatches cancellation when this validator
  fails. The port previously reused admission distance and visibility
  every think, causing moving nozzles/closing doors to interrupt an
  already connected action. CanUse(false) now returns after actor/item
  eligibility, before admission geometry. UseThink still checks the held
  input, original active item and action target. This does not establish
  full native eligibility or movement-lock parity. Focused diff --check
  passed; no compilation or runtime claim.
- Connected-use follow-up: ELF 0x5209e0 (export FUN_005309e0) checks
  active byte 0x44c plus the target's current-user handle for admission.
  Gascan admission FUN_00537fb0 calls this helper. In contrast, connected
  use ELF 0x520820 (FUN_00530820) calls 0x5148d0, the generic ongoing-use
  validity check, then dispatches cancellation only when it returns false.
  Inspection of the complete 0x5148d0..0x5149a1 body shows no access to
  the point-target active byte nor a call to IsAvailable. The port now
  checks m_enabled only for starting=true; deactivating a connected target
  no longer invents a next-tick cancellation. Other range/visibility,
  ownership and player-status conditions still require separate review.
  Focused diff --check passed; no build, launch or resource edits.
- Activation-input follow-up: datamap records ELF 0xf0e200 and 0xf0e240
  bind Activate/Deactivate to ELF 0x51f5d0/0x51f5e0. Each handler consists
  solely of writing byte 0x44c (one/zero) and returning. Removed the port's
  synchronous Cancel call from InputDeactivate, which had dispatched
  OnUseCancelled during the current map input chain. The ongoing-use
  validity/tick policy is still a separate outstanding behavior audit;
  this change establishes handler sequencing only. Focused diff --check
  passed; no compilation or runtime validation.
- Original CPointPropUseTarget datamap at ELF00f0e344, array00f0e1c0,
  six fields. Output records00f0e280/00f0e2c0/00f0e300 declare OnUseStarted,
  OnUseCancelled,OnUseFinished at member offsets450/468/480 (event fields).
  Port registration lives in CPropUseTarget, not a missing entity implementation.
- Actual start dispatch ELF00520929..00520946, cancel005207fa..00520817,
  finish005208ba..005208d7 all place the target register in both activator and
  caller stack arguments; then add the respective output displacement and call
  0062df10 with delay0. Port passed player/this and now passes this/this.
- Original start00520910 stores the user through00520670 before output;
  cancel005207e0 and finish005208a0 clear it before output. Port retains its
  existing action setup, resets handles before cancellation/completion dispatch,
  and dispatches completion after item consumption. Only output context
  parity is newly established; full action timing/eligibility and sequencing
  relative to every original game event remain pending.
- Actual shipped VMF consumers include c1m2_streets_d cola door animations and
  completion relays/WhoDidIt:!Activator, plus c14m2_lighthouse_d count_to_4.
  Kept native self/self contexts despite apparent intention inferred from a map
  parameter. Do not replace original behavior with a guessed player context.
- check_native_prop_use_outputs_source.py checks actual records/instructions,
  port declarations/contexts and concrete start/cancel/finish locations. No
  compilation or runtime claim. Other native-only output contracts stay open.

- Gascan completion-order follow-up: export FUN_00539430 calls
  FUN_005308e0 (target finish helper) before FUN_00875540 (Director score
  notification). Verified actual ELF direct calls 0x529471 -> 0x5208e0,
  then 0x52948a -> 0x865540. Moved m_finished dispatch before the Director
  notification in UseThink and corrected the prior source checker, which
  had incorrectly required score-before-output. Existing consumption and
  game-event ordering remains pending. The Python launcher has no installed
  interpreter; equivalent Node assertions checked these native call targets,
  all three output records/self-self instruction contexts and source order,
  PASS. Focused diff --check passed. No compilation or runtime validation.

### Mounted weapon OnFireStart/OnFireStop
- Original minigun datamap00f0f000 records00f0ef80/00f0efc0; mounted gun
  datamap00f0f240 records00f0f1c0/00f0f200. Members1630/1648, event fields.
  SDK declares these on CBaseMountedWeapon, inherited by both concrete owners;
  exact-owner audit rows do not indicate absent registration.
- Native minigun helper0053b5a0/start and0053b5d0/stop call0062df10 with
  weapon/weapon, delay0. The actual callers are barrel update0053bea0:
  0053bfd0 starts on changed speed reaching its positive target;0053bfab stops
  when changed speed leaves full firing speed with target0. No event for a
  partially spun barrel returning to rest. Bullet FireThink's boolean is not
  the output trigger. Port now applies these predicates to its barrel update.
- CBaseMountedWeapon::SetFiring is virtual; the minigun override records bullet
  state without producing duplicate outputs from dismount/heat/FireThink.
  Barrel deceleration still runs without an operator in the existing think.
  Heat/spin integration cadence and complete native locomotion/mount lifecycle
  remain unverified; this is a trigger-policy correction, not full gun parity.
- .50cal native start0053ebe0 and stop0053ec80 also use self/self; FireThink
  calls start00540578 and invalid-operator stop005407d3. Existing port base
  edge-triggered outputs retained for CPropMountedGun; native stop also has
  player animation and other heat/reset branches requiring further comparison.
- Stock c8m5_rooftop_d uses both minigun outputs to toggle light_muzzleflash;
  c5m5_bridge_d uses mounted OnFireStart for relay_end_finale after2s.
  Added read-only native record/instruction and eight production-predicate
  cases in check_native_mounted_output_source.py. No compilation/runtime proof.

### Timed button completion/release outputs
- Native CButtonTimed datamap f1b004, field array f19ec0 count10. Output records
  f1a0c0 (OnUnpressed, member5a8) and f1a100 (OnTimeUp, member5c0).
  Vtable c583a8 slots330/334/338/33c resolve to native ELF6253e0/release,
  624e20/complete,624f50/enable,625110/disable respectively.
- UseThink624d00 compares curtime against start + integer use_time at624dd9;
  JA624ddc reaches completion624e03 only strictly after the deadline.
- Complete624e20 resolves the stored user to ECX (or zero);624e5a takes this+5c0,
  624e60 passes user,624e6f caller=this, delay0, call624e73 ->62df10.
  It invokes release via vtable330 at624e7d, then tests auto_disable at624e83,
  and invokes disable via33c at624e9d. Port now retains this output order.
- Release6253e0 checks in-use, stops the player's action in its valid-user
  continuation, clears in-use/start/user at62542c..62544a; event=this+5a8,
  activator=NULL at625456, caller=this at625452, delay0,625461 ->62df10.
  Port corrected null activator and external spelling OnUnpressed.
- Success uses qualified CFuncButtonTimed::Cancel to release without invoking
  CPointScriptUseTarget's OnUseCanceled/OnUseStop success-conflicting path.
  Existing OnUseFinished callback retained. That derived class, admission,
  native repeated-use refresh, and missing-user release require separate audit;
  no claim of complete timed-button preservation or runtime validation.
- Read-only check_native_timed_button_outputs_source.py verifies original
  records, vtable, actual instruction operands/calls and source dispatch sites.

### logic_versus_random: all16 OnRandom outputs
- Preserved-instance verification follow-up: compared every classname in
  native preservation table ELF 0xf0d0a0..0xf0d134, followed by its empty
  sentinel at 0xf0d138, with the TERROR s_PreserveEnts branch. All 38 names
  match in order. Both CleanUpMap deletion and map-recreation filters consult
  that list, including logic_versus_random and weapon_scavenge_item_spawn.
  Replaced the earlier weak checker (merely seeing an earlier #ifdef) with
  exact native-table comparison plus both source filter checks. Directed
  Node assertions also validated all 16 native output records, PASS.
  Full Python suite not executed (interpreter unavailable), and no actual
  two-half restart/save-load parity is established by this static check.
- Native CVersusRandom datamap f31fc0, array f2e540 count17: PickRandom and16
  void event records f2e580 + i*40hex. Member offsets440 + i*18hex. Names are
  OnRandom01..OnRandom16. Existing source CLogicVersusRandom registers these;
  native exact-owner audit rows are aliases requiring behavior review.
- Native Spawn6d8390 (Ghidra6e8390), vtable c8cb68 slot64, captures indices
  of output objects with nonzero NumberOfElements (native62c1b0), scanning
  all16 once. It resets history count610 and replay cursor618. Source now
  does this at Spawn and retains choices on the preserved entity.
- PickRandom6dc110 reads gamerules byte491 at6dc122; no IsVersusMode or
  round-number test. First-half6dc13a ->6dbfa0(record=true); second-half tail
  6dc149 ->6dc050. Removed the port's mode gate and synthetic round resets.
- New-choice6dbfa0 selects RandomInt(0,count600-1), indexes cached5c0 array
  at6dbff6, event=this+440+choice*18. At6dc005 caller=this,6dc009 reads input
  activator, delay0;6dc01f ->62df10. Conditional record append6dc041 ->437210
  happens after output dispatch. Source records in the same order.
- Replay6dc050 reads history604/count610, increments cursor618 at6dc0dc,
  then6dc101 ->62df10 with input activator/this, delay0. Zero history and
  exhausted history warn separately; both6dc097 ->6dbfa0 with record=false.
  Source implements both branches without growing replay history.
- Native save datamap has only input +16 outputs, not history/candidate fields.
  Removed synthetic saved call/half/round counters. Full save/load engine
  lifecycle and preserved-instance reset behavior still require wider audit.
  No runtime parity claim; changes are backed by these original instructions.
- check_native_versus_random_source.py checks16 records, actual calls/operands,
  production source cache/record/replay paths and existing cleanup preservation.

### CPhysicsProp OnHitByTank
- Native record f44820/member1628 in CPhysicsProp datamap f460f0, arrayf440a0
  count36. Event is declared on CPhysicsProp, not CBreakableProp. Port previously
  exposed it to dynamic props/breakables too; moved to its actual class owner.
- Native helper7e0df0 (Ghidra7f0df0) at7e0e01/05 passes this/this, adds1628
  at7e0e09; zero delay at7e0df9;7e0e11 ->62df10. Port helper matches contexts.
- Only direct relative call found in original code is55201a in CTankClaw hit
  551a10 (Ghidra561a10). Damage dispatch551fbe ->3fefb0, ApplyMultiDamage551fc3
  ->4b8250 precede classifier flag551fc8 and CPhysicsProp dynamic_cast552002;
  failed cast55200f skips event. Call55201a precedes later prop material/game
  policy handling. Removed generic CBreakableProp OnTakeDamage event dispatch.
- Classifier54eaa0 (Ghidra55eaa0) accepts prop_physics* or prop_car_alarm,
  independently of actual VPhysics pointer/movability. Tank hit branch starts
  at damage>=1; zero damage already exits. Port event uses this classification,
  successful CPhysicsProp cast and damage>=1 after ApplyMultiDamage. Existing
  launch impulse/damage scaling remain reconstructed and need separate audit.
- check_native_tank_prop_output_source.py verifies original record/operands,
  caller/classifier evidence and source class ownership/dispatch. No compile
  or runtime claim. Exact-owner inventory now resolves this declaration.

### CScriptItem OnPlayerPickup
- Native recordf2d940/member1448, datamapf2dc80 count1; RTTIc85618 derives
  from CItemc855a0. Original string neighborhoodc854b2 includes CScriptItem
  and scripted_item_drop. Added existing-owner class in item_world.cpp.
- Main vtablec85e48 slot3b4 ->6d3500. Secondary physics pickup interface
  addresspointc86210 slot2 ->6d3530 adjusts this -13f4 then jumps6d3500.
  Helper passes player argument as activator, this caller, delay0, adds1448,
  calls62df10 at6d3524. No base callback; not the ItemTouch success output.
- CItem main vtablec85a48 slot3ac ->6d4dd0 returns0; CScriptItem same slot
  ->6d4de0 returns1 (MyTouch). Source matches; inherited touch output retained.
- Native Script Spawn6d4470 precaches/sets model then calls CItem6d4310.
  The post-spawn branches at 0x6d44d4..0x6d451f leave base movement for
  requested values 5 and 6, otherwise set NONE then the nonzero requested
  movement. The constructor defaults the field to 6. Source implements
  these branches and handles activateWhenAtRest through the existing
  item think. Out-of-range movement values are rejected before conversion.
  The 0x1000 solid flag and arbitrary-model carrying remain open.
- Corrected source CTerrorPlayer::PickupObject to match CBasePlayer's actual
  two-argument virtual, enabling inherited CItem::Use call. Successful current
  known-model carry invokes Pickup_OnPhysGunPickup for nonphysical-prop items;
  physical props retain existing direct output. Arbitrary model carry pending.
- check_native_script_item_output_source.py checks record, main/secondary
  vtable, thunk bytes, output operands and real source virtual/callback route.
  No compilation/runtime claim. Native output inventory refreshed.

### Zombie spawner spawn/death routes
- CInfoZombieSpawn datamapf50420,arrayf500e0 count13; nine OnSpawn records
  f501e0+i*40hex, member44c+i*18hex, fieldtype11 event. Native input8c4ba0
  selects population, spawns and obtains actual combat class at8c4e58..75;
  valid classes<=8 reach8c4f58. It passes input activator and this caller,
  delay0, event indexed by class;8c4f7d ->62df10. Then8c4e85 stores last
  spawn handle448. Source contexts/order match; classification/failure/population
  parity remains pending (native actual spawn failure clears last handle).
- CCommentaryZombieSpawner recordf04780/member440, datamapf047c0 count2.
  Main vtablebebac8 slot104 ->3d1da0: victim flags byte14c bit1 suppresses
  dispatch (EFL_KILLME). Otherwise3d1dbb passes victim,3d1dc9 this caller,
  delay0, event=this+440;3d1dd5 ->62df10. Restored DeathNotice override and
  exact guard/contexts instead of global entity_killed/index tracking.
- Successful commentary input3d1880 names a spawned entity then at3d19cd..d6
  calls spawned vtable50 with spawner argument. Native Infected main table
  d11e68 slot50 ->5f2720 (Ghidra602720), storing owner EHANDLE220. Port now
  zombie->SetOwnerEntity(this). Source NextBot::Event_Killed already sends
  owner->DeathNotice(this); Infected::Event_Killed calls that base. No new
  generic death event publisher or class pair introduced.
- Source CBaseEntity Kill/KillHierarchy and CBaseCombatCharacter removal also
  notify owners; native DeathNotice's EFL_KILLME guard retained, without
  adding synthetic deduplication. Special-player notification timing still
  requires native/source review; no runtime or whole-class parity claim.
- check_native_zombie_spawner_outputs_source.py checks actual ten records,
  dynamic spawn output call contexts, commentary vtable/helper bytes and
  successful ownership + existing NextBot source death route. Witch-startle
  regression source audit also passes; no compiler or game/script VM invoked.

### weapon_scavenge_item_spawn explicit input; pickup output still unverified
- Datamapf50f88,arrayf50b00 count5. SpawnItem inputf50b40 handler8c7300;
  TurnGlowsOn/Off inputsf50b80/bc0 ->8c8e40/50. Outputf50c00 event1470 is
  OnItemPickedUp. Declaration alone does not prove existing port polling route.
- Actual handler8c7300 obtains weapon class through virtual3cc at8c7311,
  class validation8c731c ->42fb00, only invalid-class branch8c7323 exits.
  It resolves classname8c732c ->42fa80 then creates8c7346 ->6e00c0 without
  reading/rejecting prior item146c. Successful creation writes handle146c
  (Ghidra param_1[51b]), leaving any previous item alive. Removed source's
  prior-item early return; automatic ItemThink remains missing-handle gated.
- Native routine later attaches the item to its spawn owner via virtual728
  and performs placement/glow/skin corrections. Source ConfigureWeapon /
  ApplySpawnSettings do not yet establish parity for all these steps.
- Direct FireOutput62df10 scans over native spawner code8c6000..8ce500 found
  no call; direct1470 field-access searches recovered destructors and unrelated
  same-offset classes, not a proven fire site. Indirect/inherited callbacks
  remain possible. This is an open investigation, NOT proof the output never
  fires and NOT permission to treat the source owner-polling event as original.
- check_native_scavenge_spawn_input_source.py checks actual input/record bytes,
  creation admission and source automatic/explicit separation. Its PASS is
  limited to that contract; OnItemPickedUp firing, respawn and runtime unproven.

### Scavenge pickup output follow-up: native indirect fire site recovered
- Gascan main vtablec29f28 slot3b0 ->528910 (Equip), slot728 ->528a90
  stores spawn-owner EHANDLE17f8; slot72c ->5211f0 resolves that handle.
- Equip528924 calls getter72c, then528974 ->5f52c0 FireNamedOutput on
  spawner with name cdefe9 OnItemPickedUp, void variant, null activator,
  null caller, zero delay.528a74 calls base Equip5215e0 afterwards.
  This indirect route explains the previous lack of direct FireOutput calls.
- Current source now stores per-item spawn ownership in existing carryable
  owner header/cpp and dispatches from CGasCan::Equip. Removed spawner polling
  and first-pickup deduplication. A previously spawned gascan retains its
  spawner when explicit SpawnItem replaces the generator's tracked item.
- RTTI: gas/cola derive from CCarriedPropWeapon. Cola's Equip slot is5215e0,
  not gascan528910, so the gascan output override is NOT put on that base.
  Propane/oxygen/fireworks/gnome remain under their existing source base.
- Native-input audit extended with actual vtable/handle/output-call operands
  and source pickup virtual route; passes. Carryable destruction and mode
  interaction source audits pass. No compilation or runtime parity claim.
  Respawn, cluster bonuses and full carried-prop behavior remain unfinished.

### Gascan OnKilled -> original delayed SpawnItem route (2026-11-02)
- Actual gascan death instructions528fcc..528fe5 fire this+1804 with this/this
  and zero delay.528fef calls spawn-owner getter virtual72c; null branch528ff7
  skips the respawn.528ff9 reads ConVar parent pointer fe57bc, value+2c.
-52900c/10 put this in caller/activator arguments,52901e passes c29d26
  "SpawnItem",529026 uses resolved spawner target.52904f ->62c9b0 is the
  entity CEventQueue AddEvent overload with void variant and default outputID.
  Base Event_Killed call5290b4 ->5f02d0 follows this queue operation.
- Original variable registration3ad67b/83/8b: namecdef18, defaultd058f3 "20",
  flags4000. Source variable moved from spawner polling to gascan destruction.
- Restored that queue immediately after source OnKilled, using the destroyed
  gascan's persistent generator link. No HasSpawnFlags(8) gate: native queue
  does not depend on that flag. Output actions retain original ordering before
  the respawn is queued. A later SpawnItem on the same generator cannot steal
  the old gascan's owner link or cancel its destruction-driven input.
- Removed reconstructed recurring missing-item respawn and consume-time
  replenishment. Pouring/removal does not call Event_Killed and now cannot
  accidentally replace the can via the generic timer. Explicit SpawnItem
  still creates a new item even when the previous one is alive.
- Initial population remains a documented provisional one-shot in ItemThink,
  pending full Director cluster initialization. Native direct spawn callers
  found863f31 (Director init863e70) and8a441b (cluster selection8a42d0).
  Cluster progression, original first-half replay and pickup bonus path are
  not restored merely by fixing death respawn. No whole-class parity claim.
- Extended check_native_scavenge_spawn_input_source.py validates actual native
  output/getter/queue/base call targets, contexts, variable name/default and
  production order. It passes, as do carryable destruction, mode interaction
  and startup/chat/pickup source checks. No compiler/game/script VM execution.

### Single Scavenge cluster initialization/progression (2026-11-02)
- Native gate889a550 (Ghidra89a550) requires available mutation script and
  cm_SingleScavengeCluster integer !=0. Initialization8a46b0 (Ghidra8b46b0)
  additionally requires base Scavenge mode. First point_prop_use_target origin
  is the distance reference. Comparator8a27b0 converts squared distances to
  integers before subtraction. Spawners are sorted, then assigned to the
  nearest existing cluster's first spawner under a strict squared threshold.
  No matching head creates another cluster; this is not transitive clustering.
- Actual registration3a9c09/11: scavenge_cluster_range_squared default100000.
 3a9b7b/83: scavenge_cluster_bonus_time default15. Native game-DLL/cheat flags.
- Native selector8a42d0 removes the current group, chooses RandomInt(0,(n-1)/2),
  records shrinking-list indices in first half; second half reads that history
  when available (still consumes the random draw before overriding it).
  It calls actual SpawnItem for each selected generator. Last collected group
  returns false, so there is no last-group spawn bonus.
- Collector8a4480 removes first matching generator handle from any group.
  Empty current group advances, then announces and adds script option
  ScavengeClusterBonusTime (fallback15) to the original clock field.
- Important default: scavenge_cluster_remove_on_pour=1 (registration37b620,
  stringc29e70/defaultcaf295). Gascan Equip528910 calls collection only for0;
  pour callback529430 calls it for !=0, before base pour5208e0. OnItemPickedUp
  itself is still fired on Equip regardless of that option.
- Existing DirectorScavengeMode owner now implements gate, sorting, strict
  nearest-head grouping, index history, spawning and collector paths. Reset
  frees groups while first-half history survives half transition; new map or
  first half clears history. Explicit out-of-range replay guard is a safety
  deviation for changed entities, not native bug-for-bug parity.
- Scavenge generators no longer eagerly spawn via their own initial think.
  CDirector::OnRoundStart invokes InitializeItems after mutation script init;
  without clustered mode it spawns all generators and publishes actual total
  (including0), replacing the guessed16 fallback. Campaign one-shot initial
  path remains provisional. Native Director virtual tablecd20c8 slot2c points
  to863f40, which calls init863e70; exact original lifecycle caller still open.
- CGasCan Equip/pour routes now honor original remove-on-pour variable.
  Current point_prop_use_target successful completion calls OnPoured before
  proxy consumption/removal. Collector runs before existing score handling.
- Remaining: original Scavenge.ClusterSpawned announcement recipient semantics,
  bonus before the port round timer starts, exact Director virtual callback
  timing and save/load of groups/history need further restoration. This pass
  does not assert complete original mode/clock behavior from these algorithms.
- check_native_scavenge_clusters_source.py checks native gate/default strings,
  original helper algorithm/call order, actual source lifecycle and gate paths.
  It and five relevant existing source/native regressions pass. No compilation,
  game or Squirrel VM execution. Full output/game-mode objective remains active.

### Scavenge shared accumulated clock / delayed announcement (2026-11-02)
- Server native Ghidra5074a0 / ELF4f74a0 computes max0(end-start), replacing
  end0 with curtime only when start!=0. Ghidra507770 / ELF4f7770 returns
  max0(field44c - that duration).44c is m_flAccumulatedTime (sendprop4fb5e0).
  Clear5077b0 clears only that budget, add5077f0 accepts signed deltas.
- Actual original client HUD Ghidra8450c0 calls4f07d0; that helper subtracts
  calculated duration4f06e0 from replicated field118, clamps0. The source HUD
  now reads shared GetRemainingAccumulatedTime instead of the polled mirror.
- Source CalculateRoundDuration and GetRemainingAccumulatedTime restored on
  BOTH client/server. ClearAccumulatedTime no longer changes unrelated mirror.
  Duplicate Director CountdownTimer removed; start/end replicated timestamps
  freeze and run the one clock. Other mode timing still needs separate audit.
- Original reset8b2b10 clears budget then adds ScavengeRoundInitialTime.
  Score8b2fa0 gets ScavengeScoreBonusTime. On expired budget it clears, obtains
  GetRoundDuration(team2)5074f0, adds duration+bonus; the active survivor-team
  branch of5074f0 delegates to CalculateRoundDuration5074a0. Source active-score
  path uses this equivalent duration. Initial/score values now honor scripts.
- Announcement8b5400 tests player validity/IsPlayer and field7db!=2. Disconnect
  helper46e890 fires game_playerleave then stores2 in that field; it is NOT
  team2. Source IsConnected matches PlayerDisconnected2. Sound helper4b4890
  uses curtime + float bfb0ac (ELFbeb0ac=1.0), null duration. Announce all
  connected players before adding cluster bonus, including preparation phase.
- Source OnGameplayStart now preserves initial/cluster accumulated budget.
  Overtime pour restores full bonus even after elapsed time exceeds old budget.
  OnRoundEnd captures final time before TerminateRound freezes shared clock.
  Native sets end earlier; this port common TerminateRound already rejects
  ended rounds, so setting it earlier would skip round_end/restart scheduling.
  No frame elapses between source snapshot and common freeze; scoreboard after.
- Existing mode-HUD regression updated to verify actual common closing route,
  absence of early end setter and reliable scoreboard ordering. New
  check_native_scavenge_clock_source.py verifies original server/client helpers,
  delayed sound/connection state, active-team duration, script options, shared
  network fields, pre-start bonus preservation and source restart call order.
  It plus cluster, spawn-input, mode-HUD, Scavenge-result and round-limit audits
  pass. These are source/native inspections, not executed C++/Squirrel/game.
- Remaining: full native SetRoundEndTime side effects (record/max durations),
  exact Director virtual init lifecycle, groups/history save-load and campaign
  initialization. HUD late-join overtime/state and complete round transitions
  remain runtime-unverified. Earlier pending announcement/pre-start-budget notes
  are superseded by this entry; full output/mode/EMS objective remains active.

### Round-duration end setter and persistent team ownership (2026-11-02)
- Actual native SetRoundEndTime Ghidra507570 / ELF4f7570 does more than assign
  end timestamp.4f75a7 subtracts start444 from end448,4f75e2 stores raw result
  in470[index]. Index is0 for no player-controlled zombies, otherwise logical
  survivor team minus1. GetVersusTeamFor already implements this source mapping.
- Native HasPlayerControlledZombies506790 reads playercontrolledzombies; logical
  mapping5039d0 returns survivor1/2 and infected2/1 based on Director teams-flipped
  query871c80. First/second-half index alone is insufficient across chapters.
- Getter5074f0(team2) returns CalculateRoundDuration only when start!=0/end==0;
  other queries read recorded470[index]. Override507670(team,time) writes mapped
  slot. Clear5076d0 clears both slots only. Existing source no-arg getter retained
  through default survivor argument; explicit team override now matches native.
-4f75f6 calls team2 getter;4f760b maxes with46c;4f7623 writes46c. Native SendProp
  registration4fb729 pointsc1ab74 m_flTeamBestRoundTime, not a new invented field.
  Source existing replicated best field now receives original max update.
- Removed source Think polling which previously overwrote recorded array by
  half index each frame. Server SetRoundEndTime now performs native write/max
  order, including raw negative duration when clearing end0 after a start.
  Shared client/server getter provides live duration without polling. Existing
  clear resets only array and does not reset best, matching native.
- Common TerminateRound invokes SetRoundEndTime before round_end scheduling;
  Scavenge must continue avoiding an earlier end setter because this port's
  already-ended guard would prevent scheduling. Overtime score now invokes
  GetRoundDuration(TEAM_SURVIVOR) directly rather than equivalent active formula.
- Native client IsCurrentRoundActive4f05d0 tests start!=0, end==0; source both
  sides corrected from start>0. Native/source clock audit checks actual write
  bytes, property name and source writer/getter routes. Clock, mode HUD, retail
  Scavenge results and round-limit inspections pass after final edits.
- Supersedes previous pending SetRoundEndTime record/max note. Director init
  lifecycle, groups save/load, complete team-flip lifecycle and game/network
  validation remain unresolved. No compilation, game or Squirrel execution.

### Zombie generator failure, class gate and percentages (2026-11-02)
- Actual InputSpawnZombie ELF8c4e50 tests spawned pointer,8c4e52 branches on
  NULL to8c4d8b storing invalid handle at448. Invalid population/data and
  incomplete weighted selection return from earlier diagnostic branches instead;
  they do not reach that clear. Source manager now reports whether a selection
  actually proceeded to creation, allowing this distinction at the entity owner.
- Successful spawn8c4e5d queries MyCombatCharacter; absent combat character skips
  output.8c4e6c queries actual class, unsigned <=8 gate8c4e72/75 selects output
 8c4f58. Classes outside0..8 keep last handle without OnSpawnNormal fallback.
  Source distinguishes actual Infected(common), Witch, TerrorPlayer; output
  pointer remainsNULL for unknown/extension classes. Successful output still
  precedes last-handle store, with input activator/this caller/zero delay.
- Native Ghidra8d4ba0 selects RandomInt(1,100), walks weighted values, adds to
  cumulative integer and selects first cumulative>=roll. Tables totaling<100
  can produce no selection; >100 later weights may be unreachable. Existing
  SelectPopulationModel normalized to total, eliminating original failures.
  SpawnPopulationZombie now uses original percentage rule. Ambient selection
  helper remains reconstructed and is not covered by this map-generator fix.
- Population loader no longer clamps authored integers or zeroes unavailable
  body weights. Availability still controls precache and warnings, but cannot
  silently change probabilities. Exact native population bootstrap and model
  subtype/classifier behavior remain to audit; no whole-ZombieManager claim.
- Source bool out parameter records a creation attempt, not successful creation;
  no-selection keeps last success for StartleZombie, while actual creationNULL
  clears it. Nine output declarations unchanged; behavior restored at real input.
- check_native_zombie_spawner_outputs_source extended with actual conditional
  branch destinations/clear bytes, unsigned class gate, original cumulative
  algorithm and production loader/handle/output paths. Passes alongside map
  source preservation, Survival setup and EMS bootstrap inspections.
- Survival setup check previously compared whole expanded bootstrap against
  native suffix beginning __CollectEventCallbacks, failing because restored EMS
  reset/help functions precede it. It now compares identical section boundaries;
  separate EMS audit retains coverage of the prefix. No C++/Squirrel execution.
- Still open: offer_tank currently replaces a bot via a random candidate, while
  native8c5065..8c508a calls Director862cd0(tank,true) then keeps original spawned
  pointer for output/last handle. Must restore the actual offer lifecycle rather
  than claiming this step fixes it. Full outputs/modes objective remains active.

### Native Tank offer prerequisites and remaining source contradictions
- Input8c5083 passes original TankEBX,8c508a calls Director862cd0 with true;
 8c508f jumps back8c4e50 without assigning EBX. Thus output/last handle refer
  to original entity while transfer is deferred. Source immediate ReplaceTank
  and spawned=candidate cannot establish native output/owner fidelity.
- Offer862cd0 rejects null and Director270>0; stage/finale gate also present.
  It counts valid team3 humans (player IsBot virtual778 false), stages handle
  via8629f0, starts entry178 with configured time for>1 humans or forceoffer,
 0.01 for1, clears offer if0 and notforced. Exact stage gate names still pending.
- Staging8629f0 first clears old offer862960; true argument dynamic_cast Tank
  RTTId2918c (name4Tank) thenad00f0: takedamage0 and virtual9c(true).
  Clear862960 resolves handle190 and callsad0140: takedamage2, dormant query
  virtuala0 then virtual9c(false), then invalidates handle190.
- Actual Tank tabled29248 virtual9c ->5f7c90, a0 ->3cfff0 reads dormant byte8.
 5f7c90 calls5f7190 to translate datamap FIELD_TIME/FIELD_TICK values relative
  to current time, then5f7760 suspension /5f7b70 wake and updates byte8.
  Suspension saves move type, disables think scheduling, adds not-solid and
  MOVETYPE_NONE; wake restores move type/solid/scheduling. Current source
  MakeDormant clears its think callback and has no inverse; cannot substitute
  it for that reversible native lifecycle or simply hide/freeze the entity.
- Actual registrations:3a7005 name director_tank_lottery_entry_time default
  c13958 "0.1";3a704d name director_tank_lottery_selection_time defaultc13434
  "4";3a6ce5 offer_debug/default0;3a6fbd force_offer/default0. Flags4000.
  Native single-human override at862ed3 writes float0.01.
- Update Ghidra87f050 /ELF86f050 is much larger than its pseudocode: entry
  expiry86f0d3 enters second selection timer184; per-player ticket allocation,
  weighted random selection and acceptance continue through86f7c0+. Ghidra
  falsely marks common helpers noreturn, hiding those branches. Do not replace
  that lottery with uniform random choice or claim full offer from registration.
- tools/audit_native_tank_offer.py validates real calls, original pointer route,
  Tank RTTI/vtable targets, registration strings/defaults and0.01 bytes. Generated
  logs/native_tank_offer_audit.json tracks3 unresolved source contracts: deferred
  identity, reversible dormancy, entry/selection/tickets. All remain incomplete.
- This turn is native evidence/inventory progress, not a gameplay repair claim.
  Next prerequisite is reversible dormancy/time handling and native selection
  continuation before wiring map input. No compile, launch or Squirrel execution.

### Reversible dormancy prerequisite (2026-11-02)
- Native5f7caa ->5f7190 rebases contexts via3fe4d0 and inherited datamap scalar
  FIELD_TIME16/FIELD_TICK17 before state change; wake5f7cb8 ->5f7b70;
  enter5f7cd0 ->5f7760, then byte8 assigned. No embedded/array recursion.
- Existing source RebaseThinkTicks already matches context helper: only contexts
  with nexttick>0 translate next/last ticks. New SetDormant reuses it and keeps
  original scalar guards: positive time only entering, all times waking; ticks
  except-1 entering, all ticks waking. No extra idempotence gate around rebasing.
  Caller must follow original stage/clear lifecycle; repeated calls retain native
  behavior. Absolute times are translated relative to current time on each call.
- Actual5f7787 ORs400000 into entity flags: source named EFL_NO_THINK_FUNCTION.
  It is NOT EFL_DORMANT; no native EF_NODRAW addition.5f7791 saves move type,
 5f779f ->3fe5c0 updates scheduling without deleting think callback. Enter adds
  not-solid and MOVETYPE_NONE if edict; wake restores think scheduling based on
  GetNextThink!=-1, clears not-solid and restores saved move type.
- Added TERROR-only method/fields to existing CBaseEntity owner. SDK MakeDormant
  is kept for existing callers, Terror IsDormant recognizes either existing
  teardown flag or new reversible state. This legacy compatibility OR is an SDK
  adapter; native own getter reads its internal byte. Fields default false/none;
  no invented network/datamap properties added. Native name scans found no
  m_bDormant/m_iPreDormantMoveType datamap strings; save behavior still unverified.
- check_native_reversible_dormancy_source.py validates real calls/store/flag,
  native type/sentinel rules and actual production inherited/time/move/solid
  paths. It passes. Audit report now marks primitive restored, integration=false.
- Pending Tank allocation/clear still must call this method through original
  Tank-specific suppression/restoration; current map input random transfer has
  not yet been replaced. No whole Tank offer or runtime claim. Need restore
  entry/selection lottery and ticket/acceptance lifecycle, then map input route.
  No compilation, game launch or Squirrel execution; full goal remains active.

### Tank ticket damage counter and resource publication (2026-11-03)
- Native AddSurvivorDamage ELF99a670 caps per-hit damage, updates3080 and3084,
  then99a7b0 loads3088 and99a7e8 stores counter+same damage. Native weighted
  offer loop86f5b6 reads player3088 as ticket weight. Native saved table key
  d0c511 is m_tankTickets (KeyValues key operand8ebf35 pointsd0c513, sans m_).
- Existing source third accumulator m_survivorDamage had correct add/reset but
  wrong identity and no resource consumer. Renamed m_tankTickets, exposed getter;
  no second counter or synthetic probability introduced. Full reset-on-spawn,
  save/restore and transfer rules still require original caller lifecycle audit.
- Actual native resource SendProp name operand7c6ea1 pointscadbc8 m_iTankTickets,
  inner bits16 at7c6e85, flags0 at7c6e7d. Publisher9e233c copies player3088 for
  infected humans; bots path9e29d8 sets-1. Source server/client property restored
  signed16, real getter wired; existing extended MAX_PLAYERS capacity retained.
  Other roles are not republished, matching native infected gate. Source slot
  disconnect cleanup resets0 as existing SDK adapter; full native init pending.
- check_native_tank_tickets_source.py validates add/read/save-key/SendProp and
  bot bytes plus real capped-damage/reset/player-resource/client paths. It and
  reversible dormancy/Scavenge result inspections pass. Lottery still pending.

### Revive interruption user-priority repair (2026-11-03)
- Original OnTakeDamage_Alive Ghidra9d6750 / ELF9c6750 has a real branch hidden
  after falsely noreturn decompiler helpers.9c7310 checks victim survivor team,
 9c7328 resolves reviveOwner2e24;9c736c rejects ledge byte39f1;9c737e invokes
  owner's IsBot virtual778 and rejects bots.9c738f rejects radiation40000,
 9c739a rejects exactly poison20000,9c73a5 rejects burn/drown4008.9c73b6 rejects
  null attacker,9c73c9 ->50f180 tests attacker's team2 OR4, skips survivor hits.
  Remaining branch9c73e1 ->998670 StopBeingRevived(true). It does NOT indiscriminately
  invoke StopRevivingSomeone for every positive-damage participant.
- Removed synthetic broad interruption (previously excluded only world poison).
  Scoped actual branch to downed-pool damage after SetHealth; excludes ledges,
  native masks/teams/null attacker, nonpositive adjusted damage and bot helper.
  Requested deviation from retail: bot recipient also exempt. Reviver/victim
  damage still applies; ordinary death and invalid rescue state cleanup remain.
- Native pure-poison equality retained (poison+bullet may interrupt); burn or
  radiation combined with impact remain excluded by bitmask. Friendly survivor
  hits include L4D1 survivor team4. No delay, artificial damage threshold, new
  convar or special timer added. Existing reaction/event handlers untouched.
- check_native_revive_damage_source.py checks actual native branch/mask/call
  bytes and evaluates extracted production condition (Python operator translation,
  not executed C++) across both bot roles, ledge, zero/negative damage, missing
  participants, both survivor teams, hostile/world impact and combined masks.
- It plus ticket, reversible dormancy and existing mode-interaction inspections
  pass. No compilation, game launch or Squirrel execution. Broader cancellation
  event/animation fidelity and whole gameplay preservation remain unverified.

### Original incapacitated input drift and roll restored (2026-11-03)
- Native ClientMode Ghidra53b6f0 /ELF52b6f0 is mostly hidden by false noreturn
  timer decompilation.52b707 tests lifeState137==0,52b710 incap1e8d!=0.
 52b72f compares current time with timer+cb0, jae52b736 renews;52b73f/52b752
  add retained cb4/cb8 X/Y offsets to supplied mouse values. Otherwise these
  offsets remain unchanged, so input drifts even when physical mouse is still.
- Renew reads timer variable parent ea5bfc, uses original countdown deadline;
 52b7ca/52b7f3 read severity ea5b9c, construct -severity/+severity arguments for
  two independent RandomFloat calls, storing X at52b804 and Y at52b82c.
  Actual registrations3984c9 timer defaultb4b71f2.5 and398511 severity default
  b47b222.0, flags6000 (replicated/cheat). Source same names previously existed
  server-only notify/cheat and were never consumed, so clients could not apply it.
- Moved those two ConVars into existing SharedTerrorPlayer owner; added actual
  TerrorClientMode OverrideMouseInput path after UI input interception/base path.
  LocalViewState owns timer/X/Y for split screen, initialization/owner reset clears
  them. Source CountdownTimer IsElapsed uses strict>, so this path explicitly
  uses GetRemainingTime<=0 to retain original >= deadline behavior.
- Source camera previously replaced movement's punch roll with clamp[-5,+5]
  and faded it over revival progress. Original movement/observer paths retain
  survivor_incapacitated_roll20. Removed rendered override/helper; existing base
  CalcView now keeps movement-provided roll. No engine command angles are set
  artificially from render; existing ground/revive height and shoulder adapter
  remain unchanged and still need full original camera comparison.
- check_native_incap_camera_source.py checks actual original live/incap guards,
  deadline/add/store bytes, real ConVar registration/defaults, per-local-state
  reset and production input path, and absence of5-degree render correction.
  It and revive-damage audit pass. Existing shoulder C++ compiling fixture no
  longer extracts/tests deleted artificial helper; not run due no-build rule.
- No compiler/game/Squirrel execution or visual validation. This restores known
  missing effects, not a claim of complete camera/view/input parity.

2026-11-03 - Common wander gait and interpolation adapter (not native parity).
Native reference: server.so ELF52e440, locomotor vtable d19a08+80*4,
float c09df8 verifies walk75. Existing native reach/run contracts retained.
SDK-specific defects: PathFollower::AdjustSpeed replaced ambient Walk with run
speed on straight paths; MOVETYPE_CUSTOM sets SimulatedEveryTick=true whereas
NextBotManager schedules components via nb_update_frequency(default0.1) and
nb_update_maxslide(default2). One-tick local interpolation therefore exhausted
its history between bot samples. Repaired with explicit ambient path caps,
TERROR steering acceleration/braking, scheduled simulation flags, and per-Infected
networked interpolation horizon. Required gap/air run speed remains before the
path cap. No claim that these adapter fields exist in the original binary.
check_infected_gait_interpolation_source.py checks native walk constant, wiring,
uncapped chase/gap policy, gait acceleration/deceleration, and uniform render
steps for 30/60/64-tick sampling with allowed two-tick scheduling slides.
This numerical model is not a game/network test; overload exceeding the scheduler
budget, animations on actual assets and live multiplayer still need validation.
No binaries built, deployed or launched for this request.

2026-11-03 - Native spectator admission/defaults and SDK state repair.
ELF addresses (Ghidra addresses add10000):
- 9a7550 WantsRoamingObserverMode reads spec_allowroaming through engine
  GetClientConVarValue; zero denies it. Team1 checks the reserved-bot collector
  9d9730 (SurvivorBot field4308 and BossZombiePlayerBot field4304 user IDs).
- 9a7620 IsValidObserverTarget checks self, EF_NODRAW, respawnable, dead/dying
  target STATE_DEATH_ANIM, mp_forcecamera, team4 exclusion, then zombie target
  exceptions9a77dc/9a7804, PassesObserverFilter and reserved-body lock.
- 9a7a00 PassesObserverFilter reads three server filter ConVars. Human/bot
  preferences compare selected/total living population; team preferences cease
  restricting when the chosen living population is empty. Ghost targets reject.
- 9b44c0 CollectValidObserverTargets scans connected/non-HLTV players and invokes
  IsValidObserverTarget, then adds native transitioning-player entity owners.
  9ba460 cycles the collected list, with first entry when current is absent.
- 989b80 SetObserverTarget accepts NULL, resets FOV and places roaming camera
  behind a target when spec_cinematic is off. SDK CBasePlayer owns this existing
  collision trace; Terror now uses it directly after its native target policy.
- Init3b95b5/3b9605/3b9655 defaults any/any/survivor; init36bd81 mp_forcecamera0.
  Client init3b0f6d registers spec_allowroaming0 with flags280(USERINFO|ARCHIVE).
The SDK adapter fixes explicit team transitions, no-target fallback/recovery,
intro FIXED mode and shared movement, without routing through CS taunt/hostage
policies. Empty-server marker placement and preservation of requested mode are
explicit adapter behavior; not claimed as exact recovered native instructions.
Remaining native coverage: CTransitioningPlayer entity targets and reserved
BossZombiePlayerBot spectator ownership are not implemented in the current SDK
owners. Do not mark all spectator or whole-mode preservation complete.
check_native_spectator_source.py verifies binary registrations/branches, source
ownership and special-target admission combinations. No compile or runtime test.

### Hunter/Smoker priority repair and inspection (2026-11-03)
Original model data was read through the existing read-only VPK loader from
left4dead2/pak01_dir.vpk, rather than trusting the older loose-file path in
special_model_events.json. Hunter Pounce_01(index62), Lunge_nav_01(52),
Lunge_While_Running_01(53) are non-looping; lunge_nav_idle_01(57) and
Melee_Pounce(36) loop. Smoker tongue_attack_grab_survivor(25) is non-looping;
sending idle(26) is also non-looping and needs explicit body ownership.
Source selection had also discarded matching custom ability ownership each
ComputeSequences call and unconditionally restarted it for generic JUMP.
The repair carries Hunter flight sequence explicitly on both DLLs and protects
matching ability bodies/overlays. This field is an SDK adapter, not a claim
of a recovered retail SendProp.
CTongue now separates flight/capture and shares its eye-height target between
launch selection and update. Existing native eye-position convention is
retained. The geometry filter unification and degenerate-bend handling are
explicit source repairs, not independently proven retail algorithm parity.
check_hunter_smoker_capture_source.py checks source ownership/order and scalar
step bounds. It does not execute the engine, a script VM or game traces.
Native attached-state choke/damage/pull parity and live network animation still
need verification. No full ability, entity/output or mode completion is claimed.

### Hunter flight / Smoker extension follow-up (2026-11-04)
Addresses below are ELF server.so virtual/file offsets; add 0x10000 for Ghidra.
Original source: C:/ReverseEngineering/L4D2/Server/Binary/server.so, with the
matching Server/Exports/server.so_ALL_decompiled.cpp. Decompiled noreturn
annotations truncate important tails; actual instructions were inspected.

- Smoker Activate 0x837040 calls EyePosition, stores the launch and replaces its
  X/Y with the player's absolute origin. The animated smoker_mouth remains the
  visual attachment; it is not the physical extending ray's source.
- OnUpdateExtending 0x835ad0 uses LOS mask0x42006081 with NoGhosts or
  NoInfectedOrGhosts, ignoring the owner and accepting a hit on the target.
  The SDK composition is MASK_VISIBLE_AND_NPCS | CONTENTS_HITBOX. Flight uses
  the separate 0x02006003 geometry ray. At 0x836232 it compares blocked duration
  with tongue_los_forgiveness_time; jbe at0x836236 returns to normal extension
  at0x835dd6, not to the function exit. Capture requires recovered LOS.
  The previous adapter's early return during grace was incorrect.
- CLunge OnTouch 0x4c97a0 has no active-lunge check: an airborne world contact
  with no earlier player contact arms the0.5s window. Actual activation at
  0x4ca490 accepts that window OR normal readiness; ground crouch timing must
  not suppress it. Impact/capture callbacks still need an active lunge.
- OnLungeStart 0x995290 sets m_isAttemptingToPounce for playercontrolledzombies
  modes. Otherwise it checks ducked state, held duck and the stagger timer.
  The port's earlier FL_DUCKING-only selection misclassified unducked wall kicks.
  The native boolean is distinct from the port-specific flight sequence ID.
- Anim Update 0x507228..0x50735c reads velocity and computes:
    speed = clamp(horizontal length,10,600)
    verticalLimit = 750 + (speed -10)*(-400/590)
    vert_vel = 1 -(velocity.z + verticalLimit)/(2*verticalLimit)
    horiz_vel = speed*0.002
  Actual float data: bf9520=10, bfb20c=600, bfb204=750, bfc7e8=-10,
  c1e21c=-0.6779661178588867, c1e220=0.0020000000949949026.
  Retail applies these in POUNCE/POUNCE_IDLE and Charger fall. This repair is
  scoped to Hunter flight, also supplying his running-lunge model blends.
- Read-only mounted pak01 VPK inspection: anim_hunter pose5=vert_vel,
  pose6=horiz_vel; sequences52/53 use horiz_vel directly. Pounce_01(62) layers
  Pounce_01_blendlayer(61), itself driven by horiz_vel. pounce_idle_01(65) uses
  high/low layers63/64 driven by pose6, with ranges[-1,0,.1,.9] / [.1,.9,1,2].
  Leaving horiz_vel at its initial zero selects the wrong body blend.

All checks above inspect original data/source only. The existing source audit
was updated for the canonical point helper and passes; its scalar step model
is not a gameplay/collision test. No build or game execution was performed.
This does not establish complete retail Hunter/Smoker or broader mode parity.

### Physics prop use outputs

- Retail ELF records f44760/f447a0 identify CPhysicsProp OnPlayerUse and
  OnPlayerPickup at offsets 15e0/15f8. Both dispatch void events.
- ELF 7d4051 rejects ladder players. Spawn flag 256 gates both output
  calls (7d40a9 and 7d40c7). The first uses prop/prop and the second uses
  player/prop. Both precede the virtual PickupObject attempt at 7d407e.
  Source matches this order even if the pickup attempt fails.
- The Tank offer audit report predates the current source. Map SpawnZombie
  already preserves the original entity and defers the handoff. Retail
  selection expiry has a distinct original-donor path at 86f844..86f8c5
  and fallback at 86f464..86f560. Recipient preparation and donor predicates
  still need comparison before claiming full transfer parity.

### Physics prop awake and out-of-world outputs

- CPhysicsProp records f445e0 and f447e0 identify the void OnAwakened and
  OnOutOfWorld outputs. Native VPhysicsUpdate (Ghidra 007f1720 region)
  passes self as activator and caller for both. It clears start-asleep
  after OnAwakened. OnOutOfWorld is checked on every physics update and
  can fire repeatedly while the world test fails.
- Native IsInWorld (ELF 5fb340) accepts entities without an edict and rejects
  any position component reaching +/-16384 or velocity reaching +/-2000.
  Source worldsize.h and CBaseEntity::IsInWorld use the same bounds and
  inclusivity. The two current CPhysicsProp dispatch paths match.
  Static inspection only. The native NavContext callback is a separate
  follow-up and was not covered by this comparison.

### Physics prop motion-enabled dispatch

- Ghidra 007f9990 (ELF 7e9990) resolves the physics object, optionally
  restores its saved transform, enables motion, wakes it, and dispatches
  member 1550 with self activator/self caller and delay zero. Dispatch
  requires a physics object. Source CPhysicsProp::EnableMotion matches.
- Ghidra 007ef8f0 also references offset1550 but belongs to CDynamicProp
  sequence handling. Its null activator does not define the CPhysicsProp
  contract. Member offsets alone are insufficient to infer ownership.

### Dynamic prop sequence-start output

- Native CDynamicProp records assign OnAnimationBegun to1550 and
  OnAnimationDone to1568. These offsets overlap other class layouts.
- PropSetAnim Ghidra007ef8f0 ignores null names, resolves the sequence,
  and on success calls PropSetSequence before OnAnimationBegun with
  null activator/self caller. Failure warns and calls SetSequence without
  firing the begun output. SetSequence helper confirmed at005de9c0.
- Current source preserves the valid/same-sequence restart path and the
  failed-lookup output exclusion. Completion dispatch was subsequently
  checked against the original instructions as detailed below.


### Dynamic prop completion clock and output

- ELF 7dfd4f selects the endpoint from transition direction. Zero takes the
  unfinished path, positive requires cycle >= .999, negative cycle <= 0.
  Looped sequences take the unfinished path (7dfe60), scheduled at now+.1.
- A finished transition whose sequence differs from the goal calls
  PropSetSequence and advances the frame without OnAnimationDone.
- At the goal endpoint, 7dff2b..7dff48 dispatches member1568 with null
  activator/self caller/delay0. There is no one-shot boolean guard.
- Random completion schedules now + nextRandAnim + .1 (7dff75..7dffae).
  Non-random completion tests only the default-animation string at7dff56;
  a configured default calls PropSetAnim. No HoldAnimation override exists.
- All paths reach StudioFrameAdvance, animation event dispatch and bone
  followers at7dfd99. No AnimateEveryFrame override or finished-frame early
  return occurs. Terror now excludes those branch-specific SDK overrides.
  Direction zero is also accepted by the local debug assertion.
- Verified both preprocessor branches by source inspection: original CSGO
  hold/every-frame/one-shot paths remain; Terror excludes them. Scoped diff
  check passed. This proves source/control-flow correspondence only, not
  runtime animation/output timing or complete prop_dynamic preservation.


### Car alarm output I/O contexts

- CCarProp native records f42b20/f42b60/f42ba0/f42be0 identify four void
  outputs at1694/16ac/16c4/16dc. Original start dispatches at ELF7ef3a7,
  7efde9 and7f0b59 pass self/self/delay0. Chirp-start at7ee916 likewise
  passes self/self, not the triggering player. End dispatches7ee605 and
  7ee565 also pass self/self/delay0.
- Corrected the two source start outputs, which previously passed the
  survivor as activator. Existing end contexts already match. Triggering
  player is still used for eligibility and panic-event ownership; those
  broader car policies have not been established as native parity.
- check_native_car_output_contexts.py checks four actual typed records,
  six original call sites and operand bytes plus source declarations and
  contexts. Passed without compilation/game execution. Timer duration,
  proximity/impact policy, save/restore and full alarm lifecycle remain
  pending requirements, not proved by this narrow context check.


### Car alarm clock convars

- Original constructor calls39f5e0/39f660/39f6a0 establish flags0 and
  car_alarm_duration=15, car_alarm_chirp_interval=3,
  car_alarm_chirp_duration=1. Source previously hard-coded alarm10 and
  shared chirp-end/repeat deadline .5. Restored these three convars.
- Native7ee891 reads chirp interval for the repeat countdown;7ee91b reads
  chirp duration for the callback deadline. Native7ef40e reads alarm duration
  and schedules the alarm-end callback at now+duration. Source now uses
  distinct repeat and callback clocks with those original names/defaults.
- Extended read-only check verifies original constructor argument bytes,
  name/default string pointers and flags as well as source clock consumers.
  Passed. Full callback cancellation/retrigger/save lifecycle and eligibility
  remain pending; original timer values alone do not establish car parity.


### Car alarm disable, trigger latch and interrupted chirp

- Native InputDisable datamapf42aa0 points to ELF7ed890. Its entire body
  writes disabled byte1711 and clears the touch callback (d8/dc); it does
  not call AlarmEnd or clear the named think context. Source Disable no
  longer emits a synthetic OnCarAlarmEnd or cancels pending alarm completion.
- Native damage trigger7f0b00 sets byte16f5 (triggered) and calls7ee510
  at7f0b29 when a chirp timer is outstanding. Only afterwards does it fire
  OnCarAlarmStart at7f0b59. End helper7ee5b0..7ee661 invalidates the chirp
  countdown and clears touch, without resetting the alarm-triggered byte.
- Source preserves its existing m_alarmActive member as that latched state:
  ending the alarm no longer rearms the car. Added saved m_chirpActive for
  the SDK's separate context callbacks; starting the alarm explicitly ends
  and cancels the outstanding chirp before firing alarm-start. Disable leaves
  those callbacks pending, matching the native input's lack of cancellation.
- Expanded original-byte/source check passes: complete Disable body,
  interrupted-chirp call before alarm output and trigger store are inspected.
  Full alarm eligibility, context restoration, transitions and runtime remain
  unverified. This is not a complete CCarProp parity claim.


### Car alarm survivor damage exclusions and radius

- Native OnTakeDamage survivor branch at7f09d0 compares damage info+4c
  with -1, then tests bit8 at+48. Actual damage datamapf0b960 names+4c
  m_iDamageCustom, andf0b920 names+48 m_bitsDamageType; AmmoType is+54.
  Source now excludes custom -1 and DMG_BURN before survivor activation.
- Constructor39f57c..39f5a0 establishes car_alarm_distance=750/flags0.
  Native7f0a3a reads its value and7f0a78..7f0ab7 compares squared full-3D
  absolute-origin distance with squared radius. InputStandingOnCar reads
  the same convar at7ef1ff. Source common survivor activation applies it.
- Extended native/source check passes. Tank destruction/disarm, Director
  permission gating, ghost checks and all other entry-point policy are
  pending. Radius/default and damage predicate checks do not imply complete
  alarm eligibility parity. No compilation or runtime execution.


### Car alarm Tank damage branch

- Original damage handler7f08e8..7f0917 requires team3, player identity and
  zombie class8 (Tank). At7f0919 it checks only alarm-triggered byte16f5;
  it does not check disabled1711 or broken1710 before this branch.
- At7f0925 it sets broken1710, cancels the common named think at7f0953,
  dispatches OnCarAlarmEnd self/self/delay0 at7f0974, invalidates chirp
  countdown and clears touch. It does not emit OnCarAlarmChirpEnd.
- Source adds a distinct saved broken latch, prevents later survivor/chirp
  activation and preserves repeated Tank end dispatch while untriggered.
  The SDK has separate contexts, so both pending alarm/chirp callbacks are
  canceled before dispatch. Existing triggered latch is not changed.
- Native/source check now also verifies Tank-class test, triggered/broken
  byte operations and exact seventh output call operands. Passed without
  build/game. Director permissions, ghost/proximity callbacks, physics and
  full save/restore/runtime remain pending; no complete car parity claim.


### Car weapon-fire chirp entry

- Native registration7f03e7 references stringc0059e=weapon_fire. No
  bullet_impact registration exists in this car constructor. Event handler
  7edeb0 checks broken/disabled/triggered/pending flags and timer readiness,
  resolves userid, and compares shooter absolute origin with car origin.
- Constructor39f601 establishes car_alarm_chirp_distance350/flags0.
  Handler7edf81 loads this value;7edfee/7edff1 rejects distance >= radius
  (strictly inside required). There is no bullet-ray/car intersection and
  no survivor-team predicate between player lookup and distance scheduling.
- Handler7ee013 schedules callback7ee850 at now+.1;7ee03d sets pending.
  Callback clears pending at7ee896 and does not recheck Disable. Source now
  listens to weapon_fire at spawn/restore, uses the strict shooter radius,
  saves pending state and schedules an equivalent separate SDK context.
  Alarm start/Tank break cancel that pending context; Disable retains it.
- Expanded original/source checks pass. Broader Director eligibility, touch
  semantics, contextual save restoration and runtime alarm behavior remain
  unverified; no compilation, launch or map edits performed.


### Car activation virtual predicate identity

- Original CTerrorPlayer tabled0b6a8 slot778 points to796ca0, which reads
  entity flags+150, shifts8 and masks1: IsBot. Car damage7f0d4e and touch
  7ef766 reject true before requesting Director authorization. Source common
  survivor activation now rejects bots; weapon-fire chirp remains unfiltered.
- Slot16c/364 instead points to61d1c0, a constant-true player override.
  It identifies player entities; it is not an alive-state predicate. Removed
  the extra IsAlive restriction introduced in the Tank branch. ToTerrorPlayer
  already supplies the required player identity before team/class checks.
- Director request8652d0 delegates to Survival8afd90 first (tri-state;
  result2 falls through), then scripted events8ab2e0. This is an executing
  permission request, not a simple CanStart query. Source still bypasses this
  route for cars. Need preserve reason1 semantics and cooldown/side effects
  before replacing the current StartPanicEvent call. Explicit pending work.
- Native/source predicate checks pass. No build/runtime parity claim.


### Director map-panic request consumed by car activation

- Native car damage7f0aee calls Director8652d0 with reason1 and rejects
  false before storing triggered7f0b00. Director calls Survival8afd90;
  result2 delegates via8ab2e0, otherwise result1 is acceptance. Source now
  exposes/consumes a bool Director request before the car latch/output.
- Original Survival8afd90 handles Survival by invoking8afd20(1,1), then
  returning1. Source dispatch uses its existing StartSurvivalPanicEvent
  owner, never the campaign scripted-manager horde for this route. Internal
  native forced-start/clock flags in8afd20 still need full owner comparison.
- Original scripted request8ab2e0 bypasses cooldown rejection for reasons1/2,
  otherwise rejects an active Director+428 countdown. Accepted ordinary
  requests start90seconds (floatbfc770=90) before StartPanicEvent. Reason3
  retains its separate custom-finale path. Source adds distinct map-request
  timer, invalidates it with Director reset, and returns request acceptance.
  StartPanicEvent's existing3second timer remains separate at+434.
- Static native/source check passes for dispatch call/jump targets, actual90
  constant, source reason bypass and alarm ordering. No build/runtime test.
  Survival internals, complete reset semantics, car notification callbacks,
  non-player activators and complete native Director/mode parity remain open.


### Survival repeated map-panic requests

- Original Survival map-request wrapper8afd90 invokes8afd20(1,1) and
  reports accepted. In8afd20, after first-trigger clock handling, active
  byte0 is tested at8afd3a/8afd72; active gameplay returns without calling
  the start body8af8c0. There is no extra SpawnMob on repeated map requests.
- Removed reconstructed additional-mega-mob branch from Survival's legacy
  OnMapInvokedPanicEventNonVirtual. All its current callers now reach the
  same guarded StartSurvivalPanicEvent used by Director map dispatch. First
  request still starts the round; subsequent requests do not add a horde.
- Native branch/tail-call operands and source absence of synthetic mob calls
  checked read-only; passed. Full first-trigger clock flags, round-state
  lifecycle and other Survival stages remain outside this check.


### Car glass damage activation exclusion

- Native CCarGlassProp damage7efb00 resolves attacker, checks survivor-family
  team helper50f180 (team2 or4), then excludes custom -1 at7efb6b and burn
  bit8 at7efb71 before resolving/casting the parent car. All exits still
  delegate to base dynamic-prop damage7d8ff0 at7efb40.
- Source glass now applies both exclusions before parent StartAlarm, which
  supplies shared survivor-family/bot/radius/Director/state checks. Base
  OnTakeDamage remains after activation. Previously glass bypassed the
  car-body damage exclusions and could produce unsupported alarm outputs.
- Native/source check passes for both exact damage comparisons and source
  parent/base ordering. Complete glass spawn/physics/lifecycle remains
  unverified; no compilation/game/map changes performed.


### Car alarm touch activation

- Native touch callback7ef620 requires team2, mode predicate4f6790 and
  dominated predicate4e6550 before normal car-state/radius/bot/Director gates.
  Mode function reads playercontrolledzombies (stringc1aa33); exported
  IsDominatedBySpecialInfected is Ghidra004f6550/ELF004e6550.
- Removed unconditional alarm activation from VPhysicsCollision. Source
  installs a saved AlarmTouch callback and uses the native mode/dominated
  eligibility. Ordinary physics collisions retain CPhysicsProp behavior.
- Native InputEnable7ed860 installs touch; Disable7ed890 clears it. Source
  now matches callback arming/disarming and clears touch on Tank break and
  alarm completion. StandingThink remains an SDK reconstruction and still
  requires native player/ground-owner comparison before parity is claimed.
- Extended native/source touch check passes. No compilation/game. Complete
  touch/physics/save/runtime behavior remains unverified.


### Survivor ground-transition car input

- Original player OnGroundChanged ELF99c400 receives old/new ground.
  At99c4b0 survivor-family check precedes new-ground prop_car_alarm class
  check. At99c510/99c514 the player is both caller and activator;99c527
  references SurvivorStandingOnCar and99c52f invokes AcceptInput.
- Source had OnGroundChanged but its shared SetGroundEntity never called
  it; the car instead polled living players every .1seconds. Connected
  committed ground changes to the existing virtual callback under server
  TERROR guard; player callback now delivers the original car input.
  Removed car StandingThink/CarStanding context and datamap entry.
- This changes an actual production event path, not just output names.
  Existing player landing/ledge callback code now also receives real ground
  transitions, requiring broader runtime verification. No game/build run.
- Native string/context operands and source ownership/guard/no-poll check
  pass. Exact native full ground-change handler, contact reentry and save/
  restore behavior remain pending; full preservation goal stays active.


### Car activation gameplay event and pending registry

- Native activation7ef504..7ef575 creates triggered_car_alarm (stringcb1cfb)
  and sets userid (d21ca8) from the responsible player; absent player yields0.
  It follows OnCarAlarmStart and AlarmEnd callback setup. Source now emits
  this event in the same relative order for its supported player route.
  Existing game/left4dead3/resource/modevents.res declares the event.
- Native/source check verifies original event/key operand pointers and source
  responsible userid/order; passed. Runtime listeners/response criteria and
  non-player/null-responsible activation remain unverified.
- Director86ee30 is not an event publisher: it finds and FastRemoves the car
  EHANDLE from vector+474. Registration8722e0 adds uniquely; native constructor
  invokes it at7f0405. Source has no equivalent registry/consumers yet.
  Do not mislabel this omission as a restored notification merely because
  triggered_car_alarm now exists. Full registry lifecycle remains pending.


### Car registry identity: shared forbidden targets

- Further consumer inspection corrects the earlier inferred car-only registry:
  Director vector+474 is the forbidden-target collection. Native debug loop
  86c037 iterates it, highlights entities and labels FORBIDDEN TARGET
  (stringccccee). Register8722e0 adds a unique EHANDLE; unregister86ee30
  FastRemoves it. Script wrappers delegate to these same original helpers.
- Source already had m_forbiddenTargets and two bot consumers, but car entry/
  exit was missing. Extracted typed RegisterForbiddenTarget/UnregisterForbiddenTarget
  owners from existing script wrappers; both VScript wrappers still use them.
  Car Spawn registers itself; successful activation unregisters before chirp
  cleanup/output as native7f0b0e. No duplicate parallel car list introduced.
- Native registers in construction7f0405. Source registration is at Spawn
  after BaseClass spawn (SDK lifecycle adapter). Constructor timing, save/load,
  Director resets/preserved entities and full native bot consumer fidelity
  remain pending. No claim that every registry lifecycle is complete.
- Actual call targets/shared vector offsets/source collection ownership checks
  pass, as does scoped diff check. No compile/game/deployment/map execution.

## trigger_escape

- Retail datamap 0xf57220 registers the think function and the two void outputs
  at offsets 0x570 and 0x588. In the think function at 0xb0ea10, the calls at
  0xb0eacb and 0xb0eb0d use a null activator, the trigger as caller and zero
  delay. The transition state is written after the call.
- The first check uses 10 seconds plus an entity-index stagger on spawn and
  enable (0xb0f606 and 0xb0534e). Enabled checks recur every second. The port
  now dispatches only from this polling path, with the native output context.
- c7m3_port wires OnEscapeImpossible to SacrificeEscapeFailed on the finale
  generator. The census at 0xb13bc0 skips disconnected, dead and non-survivor
  players. 0xb0e1b0 checks the trigger's touching handles. Vtable slots 0x778
  and 0x7e8 distinguish bots and incapacitation for the separate human count.
  The branches at 0xb0ea93 and 0xb0eb20 require at least one survivor touching
  and at least one non-incapacitated human on either side. The source implements
  that predicate. Binary inspection and a static truth-table check passed.
- The Director gate at 0x860e60 checks finale type, escape state 1, and a
  nonpositive timer field at +0x270. The native round-end path at 0x874350
  runs the scenario restart policy at 0x8736e0, which writes that timer.
  The port reads the GameRules restart deadline used by TerminateRound and
  CheckRestartRound. It keeps polling when the gate is closed and preserves
  the last reported state. The full native scenario restart policy and
  runtime timing across modes remain outside this verified mapping.

## trigger_active_weapon_detect

- The retail datamap at 0xf57250 inherits CBaseTrigger and registers
  weaponclassname, the callback at 0xb04bc0, and the void output at member
  offset 0x56c. The factory at 0xb16e50 assigns no diesel-can default.
- Vtable slot 0x1b0 calls base StartTouch before scheduling ActiveWeaponContext
  when the touching vector is nonempty. The callback resolves touching
  handles, reads each player's active weapon, compares class names using
  strcmp (ELF relocation at 0xb6ad35), and fires at 0xb04ca8 with the player
  as activator, the trigger as caller, and zero delay. It reschedules at
  curtime until an empty scan. The port restores this flow, including repeat
  firing while the matching weapon stays equipped.
- c1m2_streets uses weapon_cola_bottles and connects the output to
  cola_refill_template.ForceSpawn and cola_weaponstrip.StripWeaponByClassname.
  Static inspection matched both connections and the dispatch path.

## VMF connections outside the FGD declarations

- Compared all 12 entity/output pairs flagged by the 62-map inventory with
  the retail ELF datamaps. They account for 180 authored connection rows.
- Four names have records under other classes. env_wind.OnTrigger (20)
  belongs to the relay, multisource and trigger-multiple datamaps.
  func_brush.OnPressed (132) belongs to base and weight buttons.
  func_nav_attribute_region.OnEntireTeamStartTouch (1) belongs to
  CTriggerMultiple. func_playerinfected_clip.OnFullyOpen (1) belongs to door,
  move-linear and momentary-button datamaps. The corresponding port classes
  do not inherit those datamaps. Revisit if native factory or dispatch
  evidence establishes a route.
- Confirmed the retail brush chain at `0x6e5abf`: `CFuncBrush`
  (`0xf33e3c`) inherits `CBaseEntity` and has no output-flagged field
  in its ten local descriptors. The infected clip initializer at
  `0xb0d24f` links `CFuncPlayerInfectedClip` (`0xf57288`) to that brush
  datamap. Neither chain contains the registered owners of the respective
  VMF output. The port follows the same inheritance. This accounts for
  132 `OnPressed` connections and one `OnFullyOpen` connection without
  adding door or button dispatch to brush entities.
- In `c4m5_milltown_escape`, the single `OnEntireTeamStartTouch`
  connection on `func_nav_attribute_region` has no retail dispatch.
  The factory registration at `0x3b58db` installs the class whose datamap
  initializer at `0x96756f` links `CFuncNavAttributeRegion` directly
  to `CBaseEntity`. Its seven local descriptors consist of the
  `ApplyNavAttributes` input and six boolean keys, with no output flag
  set. The only matching output record is owned by `CTriggerMultiple`.
- No matching output record was found for info_zombie_spawn.OnStartled (2),
  prop_physics.OnScavengeSpawn (6), or the decorated aliases
  OnDemoMapSpawn_Disabled, _OnTrigger, OnTrigger_, OnTimer_, FinalePause_ and
  UseStart_ (18 total). The six OnScavengeSpawn connections target Break in
  c7m1_docks and c9m2_lots. Leave those map connections intact.
- The case-insensitive string scan found a single `_OnTrigger` suffix,
  inside the member name `m_OnTrigger` at `0xc88060`. The ELF contains
  pointers to the member name and to the external name `OnTrigger`,
  with no pointer to the intervening underscore at `0xc88061`. The
  nine VMF connections using the underscored spelling have no matching
  output record. The other seven unmatched pairs account for 17 connections
  with neither a matching literal nor a descriptor.
- ELF SHA-256 0e086593d3357cc68f28e3f8e2de34bc0ecf6436a3922605201b3608541e899d.
  These findings cover the flagged VMF-only connections for this binary.
  The FGD inheritance and native dispatch audit is still open.

## Outro viewer census and exit polling

- COuttroStats owns OnOuttroStatsDone at retail ELF datamap record 0xf21f80,
  field offset 0x440. Its FGD describes a void output on normal or skipped
  completion. The 62 source VMFs contain no connection for this name.
- The census at 0x676ff0 counts connected eligible players in roles 1, 2 or 3
  and counts their skip flags separately. The stats polling function at
  0x6770d0 compares skipped with total. It reschedules only when skipped is
  less than total, using the 1.0 float at 0xbeb0ac, and otherwise calls the
  Director exit scheduler at 0x864010. The skip-state notification at
  0x677220 separately checks total > 1 before emitting the tally.
- The port now keeps tally emission in the skip-state notification and checks
  exit eligibility from StatsThink, including an empty census. The existing
  self/self completion output remains available to FGD-authored content.
  The inspected native poll reaches the Director without firing that output.
  Its original fire site and operands remain unverified. The port also keeps
  the Director's existing all-bot exit policy.

### Outro inputs in Versus

- The datamap binds RollStatsCrawl to ELF 0x676950, RollCredits to 0x6768a0,
  and SkipStateChanged to 0x677220. The first two check the same Versus
  predicate as info_gamemode (ELF 0x4f6480, Ghidra FUN_00506480).
  In Versus they return before building or sending either crawl message.
  Restored the guard in both port inputs.
- RollStatsCrawl registers the 0x6770d0 polling callback and sets its first
  deadline to curtime plus one second at 0x6769c4–0x676a09. The inspected
  RollCredits handler returns after sending its message. The port retains
  its existing standalone-credits completion polling as an adaptation.
- These input bodies and the stats polling function do not establish a
  fire site for the output field at +0x440. Keep the original fire-site
  question open.

### Outro skip-state input dispatch

- The original handler at ELF 0x677220 calls 0x4f6790 before choosing
  a message route. Ghidra FUN_00506790 reads the active mode's
  playercontrolledzombies setting. The true branch at 0x6772f0 calls
  the team vote census at 0x676d60 and publishes it via 0x677150.
- SkipStateChanged now uses HasPlayerControlledZombies in the port, the
  same mode predicate as PZEndGame. The old active-panel test selected
  the wrong route before opening or after dismissing the competitive
  panel. The SDK's existing m_active guard still scopes the crawl tally.
  No change to ballot registration or the unverified output fire site.

### Outro tally without an active crawl

- The noncompetitive branch of SkipStateChanged reaches the census directly
  from ELF 0x677232 through 0x677257. Its broadcast gate at 0x677276 is
  total > 1. It sends the skipped and total byte values in that order at
  0x6772bb and 0x6772c6. There is no active-crawl test or late-join message
  in that input body.
- Removed the port's active-crawl guard for this input. Late-join delivery
  remains on the active stats polling path, so explicit map I/O only sends
  the tally. OnOuttroStatsDone still needs independent fire-site evidence.

## env_wind gust outputs

- The retail descriptors at `0xf1f9c0` and `0xf1fa00` register
  `OnGustStart` and `OnGustEnd`. The server think wrapper at `0x65c750`
  passes its shared wind state to `0x43bd60`.
- At `0x6622ed` the initializer links `CEnvWind` (`0xf20a24`)
  directly to `CBaseEntity`. The complete 14-field local table contains
  only the two gust outputs. `OnTrigger` is owned by relay, multisource and
  trigger-multiple datamaps, which excludes the twenty VMF connections
  authored on `env_wind`. The port follows the same inheritance.
- The end dispatch at `0x43be93` follows the update of the next switch time.
  The start dispatch at `0x43bfe7` precedes the addition of the gust duration
  at `0x43bff9`. Both dispatches pass null activator and caller with zero delay.
- `game/shared/env_wind_shared.cpp` already follows that dispatch order and
  passes the same context. No runtime change is needed for these two outputs.

## trigger_wind inherited FGD outputs

- base.fgd declares trigger_wind with Trigger inheritance. The four resulting
  touch-output candidates have no connections in the 62 audited VMFs.
- The retail datamap initializer at 0xb0bf2d links CTriggerWind (0xf57334)
  to CBaseVPhysicsTrigger (0xf572e8). The corresponding descriptor arrays
  are 0xf54c60 (15 fields) and 0xf548a0 (six fields). Checked all 21
  descriptor flags. Neither array registers an output.
- The port already follows that hierarchy, with CBaseVPhysicsTrigger
  inheriting CBaseEntity. The four FGD touch outputs are excluded from
  restoration on this entity based on its native inheritance and descriptors.
  No map edits or compilation.

## info_node_hint use outputs

- The retail ELF contains the `info_node_hint` classname. A case-insensitive
  scan found neither `OnNPCStartedUsing` nor `OnNPCStoppedUsing` as a
  NUL-terminated name, and neither occurs in the extracted datamaps.
- The port creates a `CAI_Hint` from the authored node's map data. That class
  exposed both SDK outputs as entity handles, despite the FGD's string
  declarations. Terror now omits both descriptors and their dispatches.

## FGD-only classnames and compiled map entities

- The retail ELF has no NUL-terminated classname literal for `npc_puppet`,
  `func_buildable_button`, `move_track` or `env_rotorwash_emitter`.
  Same-name button and NPC outputs elsewhere in the ELF do not establish
  ownership for these FGD classes.
- `info_lighting` and `info_overlay` also lack those literals, but the port's
  VBSP distinguishes their paths. Static-prop processing strips lighting
  markers. Overlay processing strips unnamed overlays and rewrites overlays
  with an accessor ID to `info_overlay_accessor`, retaining the entity keys.
  The port's accessor inherits the four `OnUser` outputs from `CBaseEntity`.
- The retail factory registers `info_overlay_accessor` at `0x393bed`.
  Its datamap initializer at `0x6d2adf` links `CInfoOverlayAccessor`
  (`0xf2d8e0`) directly to `CBaseEntity` (`0xf17b28`). The single
  local descriptor is the integer `OverlayID` key, so the runtime
  accessor inherits `OnUser1` through `OnUser4`.
- Retail `FireUser1` through `FireUser4` resolve to `0x5f1330`,
  `0x5f1360`, `0x5f1390` and `0x5f13c0`. They dispatch the matching
  outputs at offsets `0x304`, `0x31c`, `0x334` and `0x34c` via
  `0x62df10`, passing the input activator, the entity itself as caller
  and zero delay. The port uses that same dispatch through
  `CBaseEntity::InputFireUser1` through `InputFireUser4`. These four
  FGD contracts are satisfied for overlays emitted as accessors.

## Breakable brush versus prop outputs

- The Breakable FGD base contributes six candidates to each of
  func_breakable, func_breakable_surf and func_physbox, for 18 inherited
  entries. None of those entries has a connection in the audited VMFs.
  All six retail records (0xf45be0 through 0xf45d20, stride 0x40) belong
  to CBreakableProp. The brush classes in the port use CBreakable, which
  has separate OnBreak and OnHealthChanged records in the original.
- Retail prop OnTakeDamage lives at member offset 0x142c. At 0x7d9880
  through 0x7d9899, the dispatch uses the resolved damage handle as
  activator, the damaged prop as caller and zero delay. It follows the
  health output at 0x7d984e. The current port dispatches
  info.GetAttacker() and this in that same order relative to the health
  output. c1m3_mall uses this activator for the ShotMannequin response.
- This confirms ownership and the inspected dispatch operands. The damage
  acceptance and physcannon dispatch checks are documented below. No brush
  outputs were added.

### Breakable brush health and surface break dispatch

- The original CBreakable datamap has OnBreak at 0xf2a5c0 and
  OnHealthChanged at 0xf2a600. Its SetHealth, AddHealth and RemoveHealth
  inputs call the same health helper at ELF 0x6a3520. Identical health
  skips the output; a zero max health is replaced with one. The helper
  sends a float ratio clamped to [0,1], with the supplied activator and
  the brush as caller, before the break path. CBreakable::UpdateHealth in
  the port has this same order and payload.
- The original surface break path dispatches inherited OnBreak at
  0x6a7873 with the breaker as activator when present. The absent-breaker
  branch at 0x6a817c uses the surface itself. Both use the surface as
  caller with zero delay. CBreakableSurface::Die has both branches.
  The direct damage, touch and trace paths below reuse those contexts.
- Native OnTakeDamage (0x6a83c0) checks exact DMG_CRUSH on intact
  surfaces, then checks glass for DMG_BLAST or DMG_SLASH. Its death
  calls use the attacker. The blast path uses a normalized direction
  from the surface center toward the inflictor. There is no DMG_CLUB
  branch in this direct-damage handler. The port retains these checks
  for TERROR.
- The physical touch path uses the touching entity as breaker, scales
  its velocity by five and enters surface Die only while intact
  (0x6a95a0–0x6a95e4). The trace path instead sends raw remaining
  health as a float, with attacker/self context, before triggering
  the first break (0x6a97be–0x6a98e1). Unlike the base health input,
  this trace output is not a clamped ratio. The port preserves both
  dispatch sequences and the trace's bullet-or-club pane gate
  (0x6a98ec). Tile touch accepts speed at or above 500
  (0x6a931f, 0x6a974e–0x6a9767); glass skips this speed gate.
- The primary vtables at 0xc7b788 and 0xc7cc28 share the physics
  collision implementation. TERROR now delegates the surface collision
  directly to CBreakable. The separate 10-damage/crack-decal path
  remains available to other targets. This checks the delegation and
  output admission, with full pane simulation and live physics open.
- Secondary pane failure uses a two-pass support calculation in the
  native think at 0x6a9100. The second pass compares normalized support
  against fragility times 0.002, using the original reciprocal of 6.75
  for normalization (constants at 0xc7d0e0). Only support strictly below
  the threshold reaches the random drop/shatter decision. Both paths
  schedule another think at the current simulation time. The port's
  BreakThink has the same passes, threshold and scheduling. The
  secondary failure paths do not dispatch an additional OnBreak.
- The Shatter input record at 0xf2b020 points to ELF 0x6aa540.
  The call at 0x6aa593 initializes an intact surface with a null breaker,
  so its first OnBreak uses self/self. Subsequent Shatter inputs skip
  initialization and only select panes. The native circular pane test
  deliberately uses panel width for both pane-center coordinates at
  0x6aa72f–0x6aa744, but scales the target center by width and height
  separately at 0x6aa6aa–0x6aa6b9. The port preserves both calculations,
  including their asymmetry for non-square panes.
- The inherited Break input record (0xf2a400) points to 0x6a3500.
  It forwards the activator to 0x6a34a0, which skips unbreakable glass,
  stores the breaker handle, and calls virtual slot 0x324. The primary
  CBreakable and CBreakableSurface vtables (0xc7b788 and 0xc7cc28)
  both point to 0x6a4910 in that slot. Thus direct Break on a surface
  runs the base break path, unlike Shatter. At 0x6a4de1 the base path
  sends OnBreak with the resolved breaker (null for an invalid handle),
  this as caller, and zero delay. The port's base InputBreak and Die
  follow this route, and CBreakableSurface does not override the
  zero-argument Die virtual.

### func_physbox output contexts

- CPhysBox inherits CBreakable, including OnBreak and OnHealthChanged.
  Its own eight output records run from 0xf3b700 to 0xf3b8c0.
  OnDamaged (Ghidra 0x79ee20) fires after base damage when the inflictor
  handle resolves. The attacker, which can be null, is the activator.
  Lethal damage can still dispatch OnDamaged before returning.
- OnAwakened (ELF 0x78dfa5) sends self/self before toggling the legacy
  target and clearing the asleep flag. OnMotionEnabled (0x78edfa) and
  the flag-gated OnPlayerUse (0x78c307) also send self/self.
- OnPhysGunPickup, OnPhysGunPunt and OnPhysGunOnlyPickup dispatch at
  0x78f0a9, 0x78f109 and 0x78f131 with the physgun user as activator.
  OnPhysGunDrop (0x78c654) clears the carrier first and uses the dropping
  player as activator. The box is caller and delay is zero at these sites.
  The port already matches these dispatch contexts and the inspected
  OnDamaged, OnAwakened and drop ordering. Full physics parity is open.

### Breakable prop physcannon dispatch

- The original registers five void outputs on CBreakableProp. Seven calls
  to the output dispatcher at ELF 0x62df10 were confirmed. Each passes a
  null activator, the prop as caller and delay zero.
- Detach (+0x14b0) fires at 0x7d88d0 when detaching completes. PreStarted
  (+0x14c8) fires at 0x7d8a15 after scheduling the pre-animation. PullStarted
  (+0x14e0) fires at 0x7d87bc after pre-animation, or at 0x7d8c49 when
  there is no pre-animation. PostStarted (+0x14f8) fires at 0x7d8b4c after
  setting up the post-animation. PullAnimFinished (+0x1510) fires at
  0x7d871e after post-animation, or at 0x7d8902 when there is no post-animation.
- The port has matching call counts, transition branches and operands in
  OnAttemptPhysGunPickup and AnimateThink. This does not establish whether
  every native caller can reach those transitions in the current port.
  Original brush classes do not acquire these outputs from the FGD base.

### Physcannon reachability in the port

- Spawn selects the initial CBreakableProp state from the model's
  ACT_PHYSCANNON_ANIMATE or ACT_PHYSCANNON_DETACH activity. Starting either
  transition requires OnAttemptPhysGunPickup. The SDK pickup wrappers expose
  this method, but the current source tree has no gameplay call into those
  wrappers. AnimateThink is scheduled from the attempt branch.
- Terror's survivor carry path uses a separate PICKED_UP_BY_PLAYER callback
  after attaching the object. It does not enter the attempt state machine.
  The 62 audited VMFs contain no weapon_physcannon entity or physcannon
  output connection. The retail binary does contain weapon_physcannon
  references, including in a legacy weapon grant list. This does not prove
  that a working factory or normal gameplay path exists in retail.
- Preserve the verified outputs and their transitions. Native reachability
  remains unproven, so there is no evidence for rerouting ordinary survivor
  use through these callbacks.

### Breakable prop damage gates before OnTakeDamage

- In retail CBreakableProp::OnTakeDamage (ELF 0x7d8ff0), the minimum-damage
  field is compared before filter dispatch (0x7d9118, 0x7d94ad), then again
  after the damage scaling call at 0x7d923d (comparison at 0x7d9258). Failed
  filters return 1 without firing the output (0x7d9144–0x7d914b).
- The creation-tick comparison at 0x7d926e branches away from the output
  tail. When already burning, a burn hit without the direct flag exits
  at 0x7d928f. The corresponding source paths also return before either
  health or damage output. Checked source and retail instructions without
  compiling.
- Retail also has a conditional block before the first minimum-damage
  comparison and a Director-dependent branch after the burn gate at
  0x7d9298. Their later identification and restoration are recorded below;
  the checks above establish only the shared gates.

### Further identification of the prop damage gate — 2026-11-14

- The call at ELF 0x7d92a0 targets 0x860dc0. Its corresponding export,
  FUN_00870dc0, is explicitly registered as Director.IsFinale in the script
  binding table. The branch at 0x7d92a7 skips this additional rejection path
  when the finale has started; it is not a generic multiplayer-mode test.
- The following path tests team 3, requires a player and excludes bots
  (vtable slot 0x778, independently mapped earlier). For a team-3 player,
  slot 0x544 is compared with class 8 at 0x7d9c12: the Tank bypasses the
  additional rejection. The path then queries a nearby navigation area and
  tests a bit at its +0x12c field before a final global predicate.
- The final global is now identified independently by its static constructor:
  ELF 0x390dfc loads the name at 0xc7ae70, z_debug_breakables; 0x390e04
  supplies object 0xfd14e0, default string 0 at 0xbfa5c4 and flags 0x4000.
  The reads through 0xfd14fc use that ConVar's parent pointer. They are not
  sv_turbophysics or a game-mode state. Restored the cheat ConVar and its
  bullet-damage multiplier bypass in GetBreakableDamage (0x7d8e26–0x7d8e35),
  guarded with TERROR. Blast, club and other damage modifiers still apply.
- Follow-up: the script binding table maps GetSpawnAttributes to
  FUN_00986580. Independent ELF instructions at 0x976587 load +0x12c;
  the mask 0x40 is SPAWN_FINALE, not CHECKPOINT. Restored the narrow veto
  after the burning-prop gate and before deadly-damage/interaction handling.
  The attacker (damage-info +0x34) must be a human-controlled team-3 player
  other than the Tank, the Director must not be in finale, and the nearest
  area to the prop origin must carry SPAWN_FINALE. Bots, debug mode, missing
  area and an active finale bypass this veto. A rejected hit returns 0 before
  either OnHealthChanged or OnTakeDamage; those outputs are not fired as a
  substitute for rejected damage.
- The original nearest-area call uses anyZ false, range 10000, LOS false,
  ground true and ignoreNavBlockers false. Its extra parameter is not a team:
  FUN_0073d460 passes team -1 and that parameter to IsBlocked. Restored the
  sixth argument as ignoreNavBlockers, keeping the port's team extension as
  the seventh argument. Audited the game source call sites: the entity
  overload, player stuck recovery and common flee/shamble/wander supplied
  explicit teams; each now passes false before that team. All shorter calls
  preserve default blocker filtering. Both the quick lookup and area scan
  pass the restored flag into IsBlocked. The non-TERROR signature is unchanged.
  Source inspection and scoped diff checks only; no claim about runtime
  prop/nav placement or complete damage/navigation parity.

### Multiplayer-physics damage prefilter — 2026-11-14

- Restored the first native branch before minimum damage and damage filters.
  ELF 0x7d905d reads the mode at +0x1530; mode zero skips this block. The
  field is also written by 0x4d9e20/read by 0x4d9e50, initialized to zero at
  0x7dc69f and switched over modes 1/2/3 in physics setup at 0x7dcd94.
  It is not the physics-damage table: that saved field's descriptor at
  0xf455a0 explicitly names m_iszPhysicsDamageTableName at +0x147c.
- For nonzero physics modes, a player bot attacker zeroes the copied damage
  at 0x7d94f1. This is not an immediate return: a zero minimum can still let
  the damage filter/base path and corresponding outputs run. Restored that
  distinction instead of suppressing all outputs on bot hits.
- The same block calls vtable slot 0x2c4 with 1.0 seconds at 0x7d90e3.
  The constructor at 0x7dc523 installs vtable 0xcb42c8; its slot points to
  0x7d3520, whose body checks the physics-influence timestamp +0x14a8 and
  resolves the saved player handle +0x14a4. This maps HasPhysicsAttacker.
  When it succeeds and a physics object exists, the native call to its
  slot 0x0c tests IsAsleep (the Linux interface has two destructor slots).
  A still-awake object returns 0 before outputs; an asleep/missing object
  or absent recent physics attacker proceeds to the existing damage gates.
- Restored within TERROR in CBreakableProp::OnTakeDamage. No additional output
  declarations or map/script changes. Scoped diff checks passed; no build,
  physics runtime or complete damage/output parity claim.

### Break output order cross-check

- ELF Break at 0x7dca40 / export FUN_007eca40 emits break_prop before map I/O.
  At 0x7dcc13–0x7dcc32, OnBreak (+0x13fc) receives the supplied breaker as
  activator, the prop as caller and zero delay. It precedes root-physics
  retrieval/collision changes and break fragments. The current source has
  the same event/output order and context for the ordinary break path.
- The port's earlier carryable-explosive recursion guard precedes this block.
  This check does not prove that guard's native parity or every break input,
  explosion callback, debris policy, health input or caller path.

## Button damage output: preserve the previous activator

- CBaseButton owns OnDamaged, record 0xf1aec0 at member +0x508. The damage
  path at ELF 0x62a742–0x62a75b fires it using the currently saved activator
  handle +0x494, this as caller and delay zero. Only after that output does
  it check DAMAGE_ACTIVATES/health, evaluate ButtonResponseToTouch, assign
  the incoming damage attacker and check the lock.
- The current buttons.cpp follows that ordering. Do not replace the initial
  output activator with info.GetAttacker or move it behind the lock/activation
  checks: those changes would alter scripts attached to a previously used or
  locked damageable button. OnDamaged is not proof that OnPressed will follow.
- This independent branch/context check covers the damage entry only. Native
  OnPressed touch/use variants and the complete endpoint/reset state machine
  remain separate contracts; no runtime or full button parity claim.

### Button press and endpoint callbacks

- CBaseButton datamap entries at ELF 0xf1ae00–0xf1ae80 bind Press, PressIn
  and PressOut to 0x62a340, 0x62a370 and 0x62a3a0. Their shared handler
  at 0x62a040 accepts PressIn during TS_GOING_DOWN and PressOut during
  TS_GOING_UP. It fires OnPressed with the input activator and button
  caller before changing direction. The endpoint callbacks still resolve
  the saved activator. The source already used these two activator paths
  but asserted against both reversals. TERROR now permits them in the
  assertions as well.
- Native ButtonUse (0x629d40) and ButtonTouch (0x62a3d0) set the saved
  activator and pass it to OnPressed. Direct locked use (0x6276a0) fires
  OnUseLocked with the incoming user, retaining the strict time comparison
  and 0.5-second cooldown. Locked touch only plays the locked sound.
- Native TriggerAndWait (0x6251e0) clears touch on the timed return branch
  before OnIn. This matters if the button reached the endpoint via Use or
  damage with touch still installed. Restored the clear under TERROR.
  ButtonBackHome (0x624fb0) sets the bottom state and fires OnOut before
  restoring touch. Both endpoints use the saved activator and button caller.
- Inspected source and binary without a build.

### Momentary rotary button output contexts

- The Lock/Unlock inputs dispatch through vtable offsets 0x328 and 0x32c.
  CBaseButton and CRotButton point to 0x624470/0x624480 and only set the
  lock flag. CMomentaryRotButton points to 0x624ba0/0x624c30, which stop its
  angular motion and callbacks on lock and schedule return after 0.1 on
  unlock. Both paths agree with the source. Moving the cancellation into
  the base class would change ordinary button endpoint output behavior.
- Datamap records 0xf1a600–0xf1a700 own Position (float) and the four
  event outputs OnUnpressed, OnFullyClosed, OnFullyOpen and
  OnReachedPosition. OnPressed is inherited. Unlocked use emits
  OnPressed on the first use in a held sequence (0x629782–0x6297de).
  UseMoveDone updates Position with the wheel as activator, then fires
  OnUnpressed with the saved activator before clearing the use latch
  (0x6286b0–0x628744). The wheel is caller in both.
- During automatic return the think callback and completed return send
  Position with a null activator (0x6289a7, 0x6289f1). The snap to zero
  clears both callbacks and does not send OnFullyOpen. Position only
  fires after a changed float value and while target updates are enabled.
- Reaching a SetPosition goal updates Position with the wheel as
  activator, then emits the matching endpoint event for exactly 0 or 1,
  followed by OnReachedPosition for every goal (0x628c6f, 0x628d20,
  0x628a20). Both event arguments are the wheel. Equal-position requests
  stop angular velocity and return before scheduling the callback.
  SetPositionImmediately only sets position and angles (0x624c60).
  The inspected source matches these branches and contexts.

### Script use target callback admission and output ordering

- CPointScriptUseTarget owns three native void outputs at records
  0xf51220/0xf51260/0xf512a0, named OnUseStarted, OnUseFinished and
  OnUseCanceled. Their member offsets are 0x47c/0x494/0x4ac.
  The port retains those spellings and event types.
- Export FUN_00902ca0 sets PlayerUsingMe before calling OnUseStart.
  Its returned boolean can reject admission before OnUseStarted. Restored
  this gate in the port before either inherited start output. Recursive
  use during the callback is rejected. StopUse during admission marks
  that pending attempt canceled.
- FUN_00902600 invokes OnUseStop with elapsed use time while the actor
  still owns the action, then stops the action and clears PlayerUsingMe.
  FUN_00903050 calls that release helper before
  OnUseFinished or OnUseCanceled. Its completion path then invokes the
  separate script function OnUseFinished. The port now retains that
  callback/output sequence and protects recursive stop callbacks.
- The binding table maps ScriptSetPreviousProgress to FUN_00901ca0.
  It writes elapsed seconds at 0x454 and, for positive duration at 0x450,
  updates the displayed fraction at 0x448. An earlier identification with
  FUN_00901b70 was incorrect. That neighboring helper writes the duration
  field. The port updates its replicated previous-progress fraction;
  it must not rewrite the active player's progress-bar start time.
- Native CPointScriptUseTarget has its own use state machine. The port
  currently derives it from CFuncButtonTimed and therefore still inherits
  extra button outputs and validation. These edits do not prove parity
  for that inheritance, haste timing, save/restore, missing-user cleanup
  or all script value conversions. No compilation or runtime validation.

- Follow-up inspection of FUN_00902600 and FUN_00903050 shows no reset of
  previous progress at 0x454 on release or completion. Removed the port's
  unconditional zero after OnUseStop. This preserves progress explicitly
  stored by that callback for a later interaction.
- The complete script binding table maps SetProgressBarFinishTime to
  FUN_00901b70 and SetProgressBarCurrentProgress to FUN_00901ca0.
  Duration is at 0x450, stored progress at 0x454 and active deadline duration
  at 0x458. ELF 0x8f2e24 copies duration into the active field after
  OnUseStarted; 0x8f2f30 halves active duration/progress for adrenaline.
  The port keeps a separate saved active duration. Haste expiration
  refreshes it from configured duration as shown in FUN_009023b0.

- Follow-up of the script binding for StopUse (FUN_00902600) confirms that
  the helper itself does not fire OnUseCanceled. That output is dispatched
  by the interrupted branch of FUN_00903050, after the helper returns.
  Script StopUse now releases the action and invokes OnUseStop without
  reporting an interruption output. Completion still dispatches
  OnUseFinished after release, followed by the guarded script callback.
- Removed ModifyUseActionProgress from SetProgressBarCurrentProgress:
  FUN_00901ca0 writes only 0x454 and the replicated fraction at 0x448.
  It does not change the actor's current action clock. The two newly
  replicated point-target fields are m_flPreviousProgressPercent and
  m_bCanShowBuildPanel, matching the native property names. Inherited
  button properties and the missing client build-panel consumer remain
  outstanding; this is not a claim of native wire-layout or HUD parity.
  Validation: focused git diff --check passed; no compilation or launch.

- Admission-order follow-up: FUN_00902ca0 stores the user handle at 0x478
  and exports PlayerUsingMe before calling OnUseStart. Its OnUseStarted
  output precedes initialization of the actor's scripted-use action
  (ELF 0x8f2def through 0x8f2ee0). The generic timed-button Use entry had
  started that action before consulting the script, exposing action 11
  too early and animating even rejected uses. CPointScriptUseTarget now
  overrides Use: reserve user, consult admission callback, dispatch start
  output, capture duration/progress/haste, then start the player action.
  The brush button's entry remains unchanged. Recursive admission is
  blocked by the reserved handle and callback flag. Static inspection and
  focused diff --check only; remaining validation/inheritance, callback
  cancellation edge cases and runtime parity are not proven.

- Haste follow-up: FUN_009023b0 writes the doubled elapsed action time to
  previous-progress field 0x454 when adrenaline expires, in addition to
  replacing active duration 0x458. The port now preserves that value for a
  later interaction instead of updating only transient timing fields.
  FUN_00902600 doubles its elapsed argument if adrenaline is active at
  STOP time, rather than consulting the initial haste flag. The stop and
  cancellation paths now share that calculation, including adrenaline
  acquired during an initially normal use. The port still models the
  action clock locally; exact simulation-clock timing remains unverified.
  Focused diff --check passed. No compilation, scripts or res edits.
- Missing-user follow-up (2026-11-14): retail FUN_00903050 returns before
  stop/output dispatch when handle 0x478 is invalid, its serial mismatches,
  or its entity pointer is null. The inherited brush-button think instead
  called Cancel, publishing OnUseCanceled with a null activator. Added a
  separate registered ScriptUseThink entry which returns in that case;
  valid-user interruption still follows the existing cancellation path.
  check_script_use_missing_user.py checks the retail decompilation branch,
  preserved valid-user output and separate source/think registration.
  It and check_native_timed_button_outputs_source.py pass. No compilation
  or runtime validation; existing saves with the old inherited think,
  general inheritance/validation and client build-panel parity remain open.
- Release-order follow-up (2026-11-14): FUN_00902600 invokes the script
  stop callback before FUN_009a81c0 releases the actor action, then clears
  PlayerUsingMe. The port previously cleared the script variable inside
  FinishScriptUse, before actor release. Moved that clear into a separate
  OnUseReleased hook after StopUseActions. Completion, script StopUse and
  interrupted use share this order; the brush hook defaults to no action.
  Script StopUse with no valid user now returns without changing state,
  matching the native early exit. Extended check_script_use_missing_user.py
  compares the native sequence and both source dispatch paths. It and the
  timed-button instruction check pass; focused diff check clean. No build
  or game launch. Full class inheritance, validation, action timing and
  original-save compatibility remain unproven.
- Use-model lifecycle follow-up (2026-11-14): FUN_00902bc0 stores the model
  name at 0x45c and invokes FUN_00902940; it does not stop the user or fire
  an output. Removed immediate Cancel from InputSetUseModel. The resolver
  finds/exports the model and assigns its owner; removed the port's extra
  parenting, local-origin/angle resets and bounds copying. The native
  rebind does not first detach the old model owner, so that extra mutation
  was removed too. FUN_00902870 clears model ownership before calling the
  stop helper and base removal, with no cancellation output. The derived
  remove now follows that sequence and bypasses the brush remove method,
  including when an expired user handle leaves m_inUse set. Narrow native
  decompilation/source checks: check_script_use_model_lifecycle.py,
  check_script_use_missing_user.py and timed-button output check PASS;
  diff whitespace check clean. No compilation or launch. Self-model edge
  handling, complete class/input inheritance, model use spatial queries
  and original-save compatibility remain outstanding.
- Script timing setters / inventory refresh (2026-11-14): FUN_00901b70
  writes the incoming duration directly to 0x450 with no clamp. Removed
  the port's nonnegative/finite filters in SetProgressBarFinishTime and
  finite rejection in SetProgressBarCurrentProgress, retaining the native
  positive-duration gate for the displayed fraction. Negative script
  deadlines are no longer silently rewritten to zero. The focused source
  check, script-model lifecycle check and timed-button check pass.
  Re-ran audit_l4d2_fgd_outputs.py and summarize_fgd_output_candidates.py:
  443 classes, 369 direct declarations, 2513 concrete inherited contracts,
  73 source declaration candidates plus 357 editor/native OnKilled owner
  differences. There are still 42 grouped owner-review tasks; no global
  missing-name result proves class dispatch. Refreshed reports retain
  complete=false and behavior_verified_by_this_report=false. Full native
  output dispatch, mode parity and runtime verification remain incomplete.
  No compilation, game launch, original script or resource edits.
- Director query arithmetic (2026-11-14): followed native datamap input
  record 0xf4e860 to implementation 0x861ff0. Its noise branch multiplies
  by float32 1/99, clamps, then multiplies by 50 before integer truncation;
  the port's collapsed 50/99 expression returned 49 for roll100 instead of
  native50. Restored separate operations. Native remap converts endpoints
  to float before subtracting, then multiplies by 1/49 and anger-1. The old
  divide-first expression also differed: min=-20,max=1,anger=29 truncated
  to -7 instead of native -8. Restored that order and health multiplier.
  check_native_director_query_arithmetic.py verifies original input pointer,
  constants/instructions, integer payload/activator/caller, all100 noise
  rolls and the negative-remap boundary. PASS; focused diff check clean.
  Native mob warning thresholds20/60 and self/self contexts inspected at
  0x861530, but not a complete query/Director audit. Player-state filtering,
  timer ownership and compiler float-mode/runtime parity remain unverified.
  No compilation, original script or resource edits.
- Director warning follow-up (2026-11-14): native QueryThink 0x861530
  sends On20SecondsToMob at remaining<=20, stores its latch, then sends
  On60SecondsToMob at remaining<=60 and stores that latch. Both use self
  activator/self caller with zero delay. The port stored both latches only
  after both outputs. Moved the 20-second store between the two outputs to
  preserve the native ordering when both thresholds are crossed together.
  Native invalid-timer and above-threshold paths re-arm without outputs;
  source comparisons preserve this. check_native_director_mob_warnings.py
  verifies records, constants, equality jumps, dispatch contexts and latch
  instruction/source order. It and the query arithmetic check PASS; diff
  whitespace check clean. No build/game launch. Full Director mob timer
  lifecycle and live map callback behavior remain unverified.

## Smoker particle dispatch and saliva signal

- Retail client 0x7e650d registers m_salivaStart at offset 0x27e4.
  The update at 0x7e8620 consumes the pending value, dispatches
  smoker_screen_effect at 0x7e86a6 and clears the value at 0x7e86ab.
  The port now transmits and consumes that signal, with initial/reset zeroes.
  Exact server timestamp production and screen-particle rendering remain
  to be compared fully.
- Retail Smoker death dispatches smoker_smokecloud at 0x9d2503 and
  smoker_smokecloud_camera at 0x9d25c3. The second control point is
  origin plus 24 on Z, using the constant at 0xc04d3c.
- The port dispatches both as unowned particles. StartParticleEffect in
  game/client/c_particle_system.cpp copies the network origin/start into
  control points 0/1 and creates the effect without an entity owner.
  Consequently removing the dead bot does not terminate this particle owner.
  smoker_fx.pcf is present in the particle manifest and all three names
  are precached by CTerrorPlayer.
- Code/resource inspection only. No build, live timing, coughing or
  visibility-volume parity has been demonstrated.

## Smoker coughing volume prerequisite

- The retail server separately instantiates CSmokeCloudSystem, named by the
  initializer at 0x3b04fa. Screen and world particles alone do not implement
  the coughing volume.
- Initializers at 0x3b03c1, 0x3b0482 and 0x3b04c6 register
  z_cough_cloud_radius (175), z_cough_cloud_initial_cough_delay (0) and
  z_cough_cloud_expire (14), respectively. Flags are 0x4000.
- The port already has survivor-only CTerrorPlayer::Cough, including its
  1.1-second exposure extension and delayed SurvivorCoughing response.
  The restored cloud registry now calls that reaction through its periodic
  exposure checks and retains a nullable source-player handle.

### Smoke cloud registry and update recovered

- The system vtable at 0xcf09c8 points to the update at 0x8f9130.
  It iterates 20-byte records containing world origin (0..8), creation
  time (12) and an EHANDLE for the source player (16).
- At 0x8f9258 the record timestamp plus z_cough_cloud_expire is compared
  against curtime. Equality retains the cloud; expired records are removed
  with ordered compaction before continuing backwards through the registry.
  An expired source handle becomes null without discarding the cloud.
- Each retained record calls the exposure consumer at 0x8f8bc0.
  The radius comparison at 0x8f8e7d..0x8f8eb1 sums all three squared
  coordinate differences and requires distance squared strictly less than
  radius squared. A further trace follows before the cough call.
- The trace at 0x8f8fe4 uses mask 0x0200400b (MASK_SOLID) from the
  player's view position towards the cloud. The result gates at 0x8f9044,
  0x8f904e and 0x8f9058 reject obstructed, all-solid and start-solid traces.
  The filter vtable at 0xc45518 calls 0x570030, which first invokes the
  simple filter then rejects character/player categories. The port currently
  uses CTraceFilterNoNPCsOrPlayer. Its SDK CLASS_PLAYER_ALLY exclusion and
  the exact retail character virtual slots still need mapping.
- CSmokeCloudSystem in TerrorPlayer.cpp now listens for player_death,
  initializes and advances the one-second update clock, expires records
  using the native strict comparison, performs the radius/visibility checks
  and calls Cough. Registered original convars retain their retail defaults.
  Full save/restore and runtime behavior remain unverified.

### Saliva attack producer confirmed

- Retail tongue capture plays SmokerZombie.TongueHit at 0x83580b and
  dispatches the survivor capture response before comparing curtime to
  m_salivaStart at 0x8358ab. The changed timestamp is stored at 0x8359cf.
  The port publishes m_salivaStart from OnGrabbedByTongue.
- The saliva client command writes the same timestamp at 0x9cb358 after
  the alive, survivor-team and cheats gates. The port now handles this
  through CTerrorPlayer::ClientCommand and no longer declares a separate
  local saliva console command.
- Retail spawn/reset clears the field at 0x9c1391. The client consumes
  the timestamp and dispatches one particle burst. The port now lets that
  burst finish naturally, with explicit cleanup for death/map/HUD reset.

## logic_timer dispatch order

- Retail CTimerEntity descriptors at 0xf31540 register the three timer
  outputs. InputFireTimer (0x6d8940) and the periodic Think (0x6d8920)
  reject disabled timers before entering the shared dispatch at 0x6d8890.
- Up/down mode chooses low when its state is false and high when true,
  then toggles the state after dispatch. Normal mode dispatches OnTimer.
  All three calls pass the timer as activator and caller, with zero delay.
- At 0x6d88d0 the disabled flag is read again after firing. Reset is skipped
  if an output callback has disabled the timer. The port's FireTimer and
  disabled guard in ResetTimer preserve that order and cancellation.
- The existing general source/output inspection passed after the Smoker HUD
  changes. This timer finding is instruction/source evidence only.

## logic_relay output and cancellation

- Retail Trigger at 0x6de340 rejects disabled/refire-blocked input, saves
  the input caller at 0x470 and fires OnTrigger at 0x6de397 with input
  activator, the relay as caller and zero delay.
- Removal-on-fire is checked after dispatch. Otherwise, without fast
  retrigger, the relay sets its refire latch and queues EnableRefire
  after the maximum output delay plus 0.001 (constant 0xbf8cf0).
- CancelPending at 0x6de310 cancels queued events before clearing the
  latch at 0x6de32a. OnSpawn at 0x6de2e3 uses the relay as both activator
  and caller. Port source matches these ordering/context decisions.
- check_retail_output_source.py now checks the production dispatch order,
  cancellation order, native argument stores and refire delay constant.
  PASS without compiler/game invocation.

## math_counter native output set

- The retail CMathCounter table at 0xf30580 contains 20 descriptors and
  four outputs: OutValue, OnHitMin, OnHitMax and OnGetValue.
  No OnChangedFromMin/OnChangedFromMax output descriptor or literal was
  found. The port inherited both extra outputs from the SDK.
- Terror now excludes those two descriptors and their exit-limit dispatches.
  Other game targets retain the SDK path.
- Native UpdateOutValue at 0x6da4f0 clears the maximum latch when the
  incoming value falls below max and then evaluates minimum. Source guards
  preserve that latch update while removing the unsupported output callbacks.
- GetValue at 0x6d91e0 preserves input activator AND input caller, unlike
  ordinary counter updates whose caller is the counter. The port's
  m_OnGetValue.Set uses those same input contexts.

### Counter input surface and regression check

- The complete retail 20-field table exposes eleven inputs. It omits
  the SDK SetMinValueNoFire and SetMaxValueNoFire names. Terror now
  excludes those two input registrations as well as the two unsupported
  exit-limit outputs. Other targets keep their registrations.
- The existing source/native check now compares the exact four native
  counter outputs, checks the guarded Terror descriptor set and validates
  the distinctive input caller forwarding in GetValue. PASS.
- Native limit-hit dispatch occurs before the OutValue assignment, with
  the corresponding latch set before callback. The port preserves that
  order, including callbacks that inspect the previous counter value.

## logic_case input dispatch

- Retail CLogicCase datamap 0xf32080, array 0xf2fb80, contains 39 fields,
  including OnCase01..OnCase16 and variant OnDefault.
- InValue at 0x6d8aa0 converts the input variant to a string, compares
  configured cases without case sensitivity and returns after the first
  match. The matched output uses the input activator and this entity as
  caller at 0x6d8b15.
- If no case matches, 0x6d8b28..0x6d8baf preserves the complete input
  variant, with the input activator and this entity as caller. The source
  uses m_OnDefault.Set(inputdata.value, inputdata.pActivator, this).
- The general output check now covers the exact 17-output set, first-match
  return, variant fallback and native matched-case argument stores. PASS.
  Random and shuffle selection are still separate behavior review tasks.

### logic_case random shuffle boundary

- PickRandom at 0x6dab30 builds the connected-output map, then chooses
  a uniform index over its full length. An empty map emits a developer
  message without firing OnDefault. Source matches.
- Retail shuffle at 0x6dac00 refills only when the remaining count is zero.
  If the preceding case is found, 0x6dad04..0x6dad18 swaps it to the last
  slot. The branch at 0x6dad1f returns to 0x6dac22 with the SAME count in
  EAX; the one subtraction at 0x6dac28 produces the normal inclusive
  RandomInt upper bound.
- The SDK source additionally decremented nCaseCount after the swap.
  Terror now omits that decrement to retain the retail boundary behavior,
  including the possibility of consecutive repeats across batches.
  Within a batch, selection is removed after output dispatch, then the
  remaining count and last-case value are updated.
- The general inspection test checks the native branch/range instruction
  and source state update order. No compilation or live random-sequence
  comparison performed.

## logic_compare result outputs

- CLogicCompare has four native float outputs. Compare at 0x6db0a0
  forwards the input activator and stored input float into 0x6dae70.
- Equality dispatches OnEqualTo alone. Otherwise 0x6daf03 first dispatches
  OnNotEqualTo, then 0x6daf0d rereads the compare value before deciding
  OnGreaterThan versus OnLessThan. The source preserves this order, so
  callbacks that change the compare value can influence the second output.
- Each output carries the original input float, with the supplied activator,
  this entity as caller and zero delay. The static source/native check
  covers the exact output set and post-callback reread. PASS.

## Saliva screen signal: fresh capture effect

- Rechecked client.so 0x7e8620: dispatch at 0x7e86a6 names
  smoker_screen_effect (string 0xbf8edd), followed by clearing the pending
  timestamp at 0x7e86ab. The port now discards the previous collection and
  creates a fresh effect on a new signal instead of restarting old particles.
- check_smoker_screen_signal.py verifies the native string/reset bytes,
  server capture and cheat-command producers, send/receive connection,
  single-consumption signal and HUD rendering entry point. PASS.
- check_hunter_smoker_capture_source.py also passes. No build, launch or
  visual verification was performed. This does not prove complete HUD parity.

## logic_branch / logic_branch_listener dispatch contracts

- Native CLogicBranch datamap 0xf32050, nine descriptors at 0xf2f640,
  exports OnTrue and OnFalse. UpdateValue 0x6db220 writes changed state,
  then queues _OnLogicBranchChanged with the resolved listener as target
  (0x6db2c5), branch as activator/caller, zero delay. Notification occurs
  even for SetValue/Toggle without their explicit branch outputs.
- Test/SetValueTest/ToggleTest pass fire mode zero; SetValue/Toggle pass one.
  Selected OnTrue/OnFalse uses input activator, branch caller, zero delay.
- UpdateOnRemove 0x6d81c0 checks each listener but queues removal to the
  branch itself (0x6d8245), not the listener. Current source has this same
  retail quirk. It was deliberately retained, not corrected speculatively.
- CLogicBranchList datamap 0xf31ff0 has three outputs: OnAllTrue,
  OnAllFalse, OnMixed. DoTest 0x6dba40 treats absent handles as false;
  an empty list selects Mixed. An unchanged aggregate emits nothing.
  Explicit Test 0x6dbbf0 first resets the cached aggregate to zero.
- Outputs use the passed activator, listener caller and zero delay. Cache
  writes follow dispatch at 0x6dbb0f, 0x6dbb64, 0x6dbbb2. Source agrees;
  check_retail_output_source.py now checks these contracts and passes.
  No build or runtime/reentrant event-queue equivalence claimed.

## math_remap / math_colorblend arithmetic and payloads

- CMathRemap datamap 0xf320f8 exports only OutValue, input InValue at
  0x6d9280. Flag 1 suppresses out-of-range inputs; otherwise the original
  input (not its clamped copy) is remapped. Flag 2 clamps the result to
  out1/out2. Enabled check 0x6d930d precedes float output storage/dispatch.
  Source agrees: activator comes from input, caller is remapper, delay zero.
- CMathColorBlend datamap 0xf320e0 exports only OutColor. InValue 0x6d78d0
  clamps input, optionally suppresses out-of-range values via flag 1,
  interpolates all RGBA channels and emits color32 with input activator,
  entity caller and zero delay (0x6d7a38..0x6d7a55).
- Native computes reciprocal range at 0x6d7958, multiplies channel delta
  by that reciprocal at 0x6d7969, then by input delta at 0x6d796d, and
  truncates at 0x6d7979. The SDK reordered multiply/divide. Under TERROR,
  source now preserves native arithmetic order for all four channels.
- Concrete float32 boundary: in=10, range=0..100, color channel=0..10.
  SDK produces 1.0 (byte 1), native 0.9999999403953552 (byte 0).
  Static checks validate native operations, source expressions and this
  boundary example. PASS; actual compiler floating-point transformations
  and runtime equivalence remain unverified. No compilation performed.

## env_global Counter output

- Native datamap 0xf320c8 contains twelve descriptors at 0xf30c80,
  with one output, Counter, at offset 0x440. GetCounter handler 0x6d7d10
  checks the global-state table, inserts an absent entry in GLOBAL_ON
  before reading its counter, stores FIELD_INTEGER (5) at 0x6d7d9d,
  then dispatches with original input activator, env_global caller and
  zero delay (0x6d7dd4..0x6d7df1).
- Current source already agrees. Added source/native checks for creation
  order, integer type, activator/caller and delay; PASS. Extended math_remap
  checks for original input arithmetic, flag gates and enabled output gate.
- logic_lineto declarations and fallback source were inspected, but its
  complete native Think contract remains pending. No runtime parity claim,
  no compilation, and no change to original map/resource content.

## logic_lineto Think completed source/native inspection

- Native CLogicLineToEntity datamap 0xf32110 has four descriptors at
  0xf31400 and one output, Line. Getter 0x6d6e00 identifies its vtable;
  Think slot 0xc89d2c points to 0x6d8f90, Spawn to 0x6d71a0, Activate
  to 0x6d9470. No reliance on shifted pseudo-decompilation addresses.
- Think resolves end into ESI and start into EDI. Either invalid handle,
  missing entity or absent edict takes the fallback path, emits a vector
  using the zero-origin global and schedules the next Think after 10s
  (constant 0xbf9520). Valid entities produce end.origin-start.origin,
  without normalization, and schedule after .01s (constant 0xbfb980).
- Both dispatch sites 0x6d907f and 0x6d919c use FIELD_VECTOR (3), self as
  activator and caller, zero delay. Current source agrees; no production
  edit required. Added checks for virtual-slot identity, vector type,
  subtraction direction, self/self and both intervals. PASS.
- This closes the previously pending native Think inspection, not runtime
  timing, save/restore or full entity-preservation validation. No build.

## trigger_multiple filter ordering: first correction

- Retail MultiTouch 0xb0e250 calls the trigger filter at 0xb0e267 and
  exits on rejection at 0xb0e26f. Entire-team processing is downstream,
  with OnEntireTeamStartTouch dispatch at 0xb0e3f3.
- Port MultiTouch previously called CheckEntireTeamTouch before the filter.
  Moved that call inside the accepted-contact branch under TERROR.
- Full parity is NOT established: retail team enumeration, Director gate
  at 0xb0e3cd, first-output latch timing, and StartTouch/EndTouch routes
  still require restoration. Source currently has additional routes.
  No compile or runtime claim; this is one proven ordering correction.

## trigger_multiple cached-state ordering and periodic path

- Native contact start dispatch 0xb0e3f3 is followed by true latch write
  0xb0e3f8. Periodic team check 0xb0e410 schedules one second ahead,
  emits start with NULL activator at 0xb0e4e5 before setting true at
  0xb0e4ea, or end with NULL activator at 0xb0e523 before clearing at
  0xb0e528. These differ from the port's player-only contact callbacks.
- Port CheckEntireTeamTouch now updates its cached latch AFTER output
  for start/end, preserving the retail callback ordering. Added
  check_trigger_team_native.py for native filter gate and three latch
  writes plus source ordering. PASS. No build.
- Still pending: one-second periodic path, NULL activator on that path,
  native team-enumeration eligibility and Director gate. Native gate
  0x88a820 refers to a mode component stored at Director+0x648; its
  decompilation alone is insufficient to safely infer the policy.

## trigger_multiple periodic scheduling restored

- Spawn installs the native team callback at 0xb0ef2c when entireteam is
  nonzero. Initial schedule 0xb0ef89..0xb0efae is curtime+10 seconds plus
  (entity index modulo 10)*.1 seconds; it is not an immediate start event.
- Added TeamTouchThink to the owning CTriggerMultiple class and datamap,
  using its ordinary think slot, matching retail. It schedules curtime+1
  and calls the team-state evaluation with NULL activator. Both periodic
  outputs in retail explicitly use NULL, at 0xb0e4da and 0xb0e518.
- Uses the ordinary slot deliberately: OnTrigger's cooldown can replace
  that think, as retail ActivateMultiTrigger 0xb07df0 does. No independent
  context loop was added that would silently change that interaction.
- check_trigger_team_native.py passes with spawn/scheduling/source and
  native callback/NULL-activator checks. No build. Director policy and
  exact enumeration/contact-route parity remain pending.

## trigger_multiple empty-team latch preservation

- Native periodic state begins all=true at 0xb0e452 and count=0 at
  0xb0e45d. Enumeration only clears all when an eligible player is not
  touching, at 0xb13893; absence of eligible players leaves all=true.
- If already latched, branch 0xb0e500..0xb0e504 exits when all=true,
  without checking positive count. Positive count at 0xb0e4a6 is required
  only to start an unlatched event. Thus an empty eligible team neither
  starts nor ends a team output and preserves the existing latch.
- Port used to emit OnEntireTeamEndTouch and clear its latch on total==0.
  Corrected to return unchanged. check_trigger_team_native.py validates
  native initialization/branch bytes and source's no-output/no-write empty
  path; PASS. Eligibility and Director gate remain incompletely restored.

## trigger_multiple contact identity / challenge gate identified

- Native MultiTouch skips team-start work while already latched
  (0xb0e27b), requires a player (0xb0e335), and compares that player's
  team to entireteam at 0xb0e34b. Port MultiTouch now applies these gates
  before its team check. A prop or another team's contact cannot start
  the team output through this path. Static test PASS; no build.
- Director gate 0x88a820 returns true for any trigger other than the
  mode's handle at +0x13c. It only restricts that registered trigger while
  the mode-active byte at +1 and cm_VIPTarget or cm_HealingGnome apply.
  Native getters 0x889100/0x889130 reference these option names at
  0xcd2840/0xcd284d. Restriction scans touching player active weapons.
- This identifies the gate as challenge-mode behavior, not a general
  finale restriction. Restoration still needs native registration/lifecycle
  of that trigger and weapon-ID mapping; no speculative gate was added.
  Additional port StartTouch/EndTouch routes remain under review.

## trigger_multiple StartTouch / EndTouch transition restoration

- Identified native multiple vtable root 0xd32e68 from its datamap getter
  slot 0xd32e98 -> 0xb031d0. Slots +0x1b0 and +0x1b8 point to
  0xb104a0 / 0xb0fb90. Base-trigger vtable 0xd31cc8 uses 0xb103c0 /
  0xb0fa20 instead. Thus retail does override both contact handlers.
- Both overrides only perform team work for a contact whose team matches
  entireteam. They enumerate before base contact processing, invoke base,
  then enumerate again. Start fires only false->true; end only true->false.
  Neither transition is gated by the cached periodic latch. Output uses
  the contacting entity as activator, this as caller, zero delay; latch
  update follows dispatch (0xb105e1 and 0xb0fcb2).
- Replaced the port's unconditional post-base CheckEntireTeamTouch calls
  with before/after snapshots and direction-specific outputs. Team-mismatched
  contacts retain only base behavior. Static check validates both native
  enumerate/base/enumerate call sequences and source transition structure.
  PASS, no build. Director gate and precise eligible-player selection
  remain pending; snapshot enumeration currently uses the port helpers.

## trigger_multiple disconnected-player eligibility

- Retail enumeration 0xb136db checks edict presence, and 0xb1368f rejects
  the player's connection-state field at +0x1f6c when equal to 2. Native
  disconnect code writes 2 after game_playerleave. Current player.h maps
  this enum to PlayerDisconnected; IsConnected excludes exactly that state
  (it does not reject PlayerDisconnecting).
- Updated IsPlayerQualifyingForTeam to reject missing edicts/disconnected
  players before the existing alive/team/incap/ghost tests. This applies
  equally to total-team and touching-team counts. It does not replace
  IsConnected with a stricter fully-connected or spectator assumption.
- Static check compares retail state-test/branch bytes with the source
  enum and predicate. PASS; no build or live-disconnect validation.

## trigger_multiple ordinary contacts: incap/ghost touch removal

- MultiTouch 0xb0e250 has an ordinary-contact branch when entireteam is
  zero. With allowincap false it tests the player's incapacitated state
  and calls virtual EndTouch at 0xb0e2d4. With allowghost false it tests
  ghost state and calls virtual EndTouch at 0xb0e320. Both branches still
  reach normal ActivateMultiTrigger at 0xb0e28f; this is not a rejection
  of the OnTrigger output itself.
- Port now performs these virtual EndTouch calls inside the accepted-filter,
  non-entireteam path, before normal activation, preserving base touch-list
  removal and its EndTouch output behavior. No arbitrary early return or
  new per-player activation prohibition added. Source/native check PASS.
- Trigger registration for challenge gate remains pending. Native lookup
  at 0x889240 uses the NAV mesh's exit-area data and authored trigger bounds;
  not a generic first-trigger search. No inferred substitute implemented.

## trigger_multiple registered-team membership gate

- Refined the earlier empty-eligible-team result: native GetGlobalTeam
  0x829db0 is called before enumeration. If a team exists and its virtual
  +0x354 returns zero, allTouching is seeded false (0xb0e538). Identified
  CTeam RTTI name 0xcc652d, typeinfo 0xcc6534 and vtable 0xcc6588; +0x354
  resolves to 0x829290, which returns player-vector count at +0x460.
- Added AreAllTeamPlayersTouching: zero registered members means false;
  otherwise empty eligible enumeration remains true as previously found.
  Both contact snapshots and the periodic path use this shared policy.
  Unlatched periodic start still requires a positive eligible count.
- Removed the port's extra disabled-state gate from this calculation;
  retail derives contact state from the list, with no direct disabled test.
  Base trigger disable behavior still owns draining/removing contacts.
- Static tests updated to distinguish the two empty cases and validate
  native team lookup/count getter and false-state branch. PASS; no build.
  Challenge policy and further enumeration fidelity remain pending.

## trigger_multiple per-player membership instead of count equality

- Native membership helper 0xb0e1b0 converts the player to an EHANDLE and
  searches the touching vector; result != -1 means touching. Enumerator
  0xb135b0 visits client slots in ascending order, applies eligibility,
  and stops at the first non-touching player, clearing all at 0xb13893.
- AreAllTeamPlayersTouching now follows that membership test per eligible
  player instead of comparing touching and total counts. Removed the
  unused CountQualifyingTeamTouching helper. This preserves early exit
  and avoids treating duplicate touch-list entries as other team members.
- Static test covers native membership result/early-failure bytes and
  source slot order plus per-player lookup. PASS, no build. Native rescue
  trigger lookup uses a NAV area center, not the port's Checkpoint object;
  identifying that exact stored goal area remains necessary for challenge
  gate integration. No approximate lookup was substituted.

## Native rescue NAV area / authored rescue trigger lookup

- Identified NAV+0x604 as the selected RESCUE_VEHICLE CNavArea, independently
  from survivor rescue behavior's original "No RESCUE_VEHICLE area!"
  diagnostic and comparisons against that same pointer. It is not a
  Checkpoint structure and not NAV+0x608 (escape-route other endpoint).
- Selector at 0x974636 starts a traversal-score maximum at -1, clears
  NAV+0x604, calls 0x97c310 for each candidate, and replaces the selected
  pointer only for a strictly greater score at 0x974693..0x9746aa.
  Score ties retain the first candidate; the traversal policy and full
  candidate construction still need source reconstruction.
- Challenge lookup 0x889240 reads that area's center, visits authored
  trigger_multiple entities, tests center X/Y inclusively against world
  bounds and trigger origin Z <= center Z, then stores the first match
  as mode EHANDLE+0x13c. Lookup is not generic point containment in Z.
- check_native_rescue_trigger_lookup.py verifies raw selector, first-match,
  bound-branch and option-string evidence. PASS. No production substitute
  added; native traversal/candidate reconstruction and lifecycle integration
  remain pending. No compilation or runtime equivalence claimed.

## Surrounding NAV search: missing elevator traversal

- Recovered selector traversal 0x97c310 (export FUN_0098c310) is a
  surrounding search. Outside RESCUE_VEHICLE it records maximum parent
  depth capped at 16, instead of exploring farther. Inside it traverses
  outgoing/incoming links, ladders and elevator links. Selector passes
  options=3 (include incoming and blocked), range=-1 and team=-1.
- The shared template in nav_pathfind.h already handles incoming/blocked
  flags and ladders, but ended before elevator traversal. Added the native
  elevator stage under TERROR after down-ladders, gated by !EXCLUDE_ELEVATORS
  and NAV_MESH_HAS_ELEVATOR. Reuses AddAreaToOpenList with original parent,
  origin and range; no new traversal data structure or special path cost.
- Native source selects area+0x88 elevator connections when its attribute
  flag is present, otherwise an empty vector. All connected areas are
  passed through the same search-marker/range handling as other links.
- Static source check passes. No build or live elevator-route validation.
  Rescue candidate selection/owner integration still pending.

## Rescue NAV selection connected to flow computation

- Full native ComputeFlowDistances export FUN_00983d80 collects all areas
  with spawn bit 0x8000 in TheNavAreas order, independent of current flow
  value. After its two flow passes, it chooses maximum exit-depth score.
  Traversal 0x97c310 explores only RESCUE_VEHICLE areas; on reaching an
  outside area it counts parent edges, capped at 16, and updates maximum.
- Added computed m_rescueVehicleArea/GetRescueVehicleArea and selector
  to TerrorNavMesh. ComputeFlowDistances invokes it after directed flow;
  uses existing surrounding search with incoming+blocked areas, unlimited
  range and TEAM_ANY. Strict score comparison preserves first candidate
  on ties. It does not choose nearest area or highest flow as a substitute.
- Constructor/reset/flow reinitialization clear the reference; RemoveNavArea
  clears a selected area before removal. No saved pointer or changed NAV
  file layout. Candidate/getter integration for challenge trigger remains
  pending; current broader flow pass itself has other unverified differences.
- Static source/native checks and parent-depth boundary checks PASS.
  No compilation, live map test or complete NAV parity claimed.

## Native gnome weapon identity restored

- Challenge rescue gate 0x88a96f checks active weapon ID 27. Independently
  located native CGnome RTTI name 0xc2a6d4 and vtable 0xc2a768; virtual
  +0x638 points to 0x52a060, whose getter returns literal 27.
- Added TERROR_WEAPON_GNOME=27 in the reserved retail range and CGnome's
  GetWeaponID override, shared by server/client. Existing CCarriedProp
  inheritance remains. It no longer relies on an absent/implicit gnome
  mapping for this native virtual contract.
- Source/native ID check PASS with rescue evidence checks. No build.
  Challenge gate connection and trigger-registration lifecycle still pending.

## Rescue trigger / mutation output gate connected

- Added CDirectorChallengeMode::FindRescueTrigger with native lookup bounds:
  uses computed RESCUE_VEHICLE center, authored trigger_multiple order,
  inclusive X/Y world AABB and trigger origin Z <= center Z. First match
  is cached in an EHANDLE. Failure does not invent a substitute trigger.
- UpdateChallengeMode refreshes the lookup for available modes with
  cm_VIPTarget or cm_HealingGnome; EndScript clears the handle. Native
  update 0x8912c0 calls lookup at 0x8912fb during the option-driven mode
  update. Exact native mode-byte/lifecycle mapping remains unverified.
- ShouldAllowEntireTeamTouch returns true for unrelated triggers/inactive
  options; for the registered trigger it scans touching players' active
  weapons and requires native gnome ID 27. Does not add a team/alive filter
  to this scan; native gate scans touching player weapons directly.
- Contact-start and periodic/contact-poll start paths now consult the gate.
  End outputs remain ungated; activator/caller and post-output latch timing
  are retained. Current nav flow's broader parity and native optional
  output-rebinding helper at 0x889360 remain pending.
- Rescue and team-trigger source/native checks PASS, focused diff check
  PASS. No compilation, game execution or full mutation parity claimed.

## cm_FirstManOut output-action transfer connected

- Native update 0x891300 checks cm_FirstManOut (literal 0xcd2878);
  nonzero invokes 0x889360, which looks up rescue trigger and calls
  0xb07ce0 with source OnEntireTeamStartTouch and destination OnStartTouch.
- Helper resolves both output fields through datamaps, then repeatedly
  removes the source's first CEventAction (0xb07dc7) and prepends that same
  node to the destination (0xb07dd3). It does not serialize/reparse/copy
  target, parameter, delay, remaining fire count or action stamp. Repeated
  calls with an empty source leave the destination unchanged.
- Added owning CTriggerMultiple transfer method using existing action-list
  APIs and connected it to available mutation's cm_FirstManOut update.
  This option works independently of VIPTarget/HealingGnome. All existing
  destination actions remain; transferred action order matches native
  repeated remove-head/prepend behavior. No map/content modifications.
- Rescue/team static checks PASS and focused diff check PASS. No build.
  Mode lifecycle and full runtime output behavior remain unverified.

## Rescue mutation gate: legacy script lifecycle correction

- Production review found that legacy BeginScript sets m_bScriptActive but
  never m_bScriptModeAvailable; the latter belongs to successful EMS init.
  The newly added rescue update/gate wrongly used only the EMS flag.
- Added HasChallengeScript requiring a valid scope plus either loaded EMS
  availability or an active legacy script. Rescue lookup/FirstManOut and
  the gnome gate now use that shared predicate. No scripted-mode callbacks
  or EMS activation rules were widened by this correction.
- Scope teardown still clears the rescue EHANDLE. Static tests cover the
  actual BeginScript assignments and relevant predicate states, including
  stale true flags without a scope. Rescue/team checks PASS; no build.
  Full native mode-state transitions remain unverified.

## Global VScript FindRescueAreaTrigger restored

- Retail global binding descriptor initialization at 0xb41abf names
  FindRescueAreaTrigger (literal 0xd3d9a1), not a Director singleton method.
  Bound wrapper 0xb32f00 obtains Director's mode component, calls native
  rescue lookup 0x889240 at 0xb32f14, and converts a found entity to its
  script instance at 0xb32f20; missing trigger returns null.
- Registered the exact global name under TERROR in vscript_server.cpp.
  Wrapper uses the restored owning challenge-mode search and ToHScript,
  preserving its cached-handle side effect and no-trigger null result.
  It is available even outside a running mutation, as native global is.
- Static check covers retail registration/function pointer/name, native
  wrapper calls and production script binding. PASS; focused diff clean.
  No build or execution of a community script claimed.

## filter_damage_type native bullet exception restored

- Native FilterDamageType datamap 0xf26fa8, getter 0x68b530 and damage
  predicate 0x68c5f0: configured value 2 branches at 0x68c5fc to a bullet
  bit test (shift/right and mask at 0x68c617). All other configured types
  compare exactly to incoming damage bits at 0x68c605. Native does not
  strip DMG_DIRECT globally.
- Under TERROR, restored bullet bit test and otherwise exact comparison.
  SDK/CSGO behavior remains under #else. Mixed bullet+blast now passes a
  bullet filter; blast+DIRECT no longer passes a plain blast filter.
- CFilterMassGreater predicate 0x68c5a0 rejects absent physics and uses
  strictly greater mass (0x68c5cf); source agrees. Multi damage predicate
  0x68b3d0 forwards the original damage-info object to child damage-filter
  wrapper virtual +0x118 in both AND/OR branches; source agrees.
- Extended static/native checks and eight boundary masks PASS. No build,
  live damage-output or physics behavior equivalence claimed.

## filter_activator_name / class matching fidelity

- CFilterName datamap 0xf27050, getter 0x68b4c0, predicate 0x68cbe0:
  configured !player compares against literal 0xc4d2ea and invokes IsPlayer
  at 0x68cc45. Otherwise it uses pointer-name equality then NameMatches
  complex tail call 0x68cc37 -> 0x5f6f70. No campaign-role fallback exists.
- Removed the port's explicit TerrorMatchesCampaignRole fallback after
  failed NameMatches. That could incorrectly make a named filter pass an
  unrelated survivor in forced-cast mode. Entity-name search/scene/camera
  role handling is separate and was not changed.
- CFilterClass datamap 0xf27008 uses predicate 0x68c8d0: classname pointer
  equality or complex ClassMatches at 0x68c8f5 -> 0x5f7080. Existing source
  delegates to ClassMatches and agrees; no production edit needed there.
- Extended native/source filter checks PASS. Campaign-role static checks
  (1152 states) PASS; no compilation or gameplay validation.

## env_entity_maker success/failure output contracts

- Datamap 0xf23cc0 has thirteen descriptors at 0xf23980. Exactly two
  outputs: OnEntitySpawned offset 0x488, OnEntityFailedSpawn offset 0x4a0.
  ForceSpawn handler 0x681930 validates template before flag-8 room and
  flag-16 player-looking checks; rejection at either gate emits failure
  with maker activator/caller, zero delay (0x6819ac..0x6819c5).
- Missing template, failed CreateInstance or empty returned entity list
  silently returns without either output. SpawnEntity 0x680cb0 requires
  successful nonempty creation; records instance/blocker and bounds before
  OnEntitySpawned 0x680eab, then applies autoscheduling and postspawn motion
  before template CreationComplete. Current source agrees on these paths.
- Added check_entity_maker_outputs.py for native output set, context,
  source failure gates/silence and success sequence; PASS. No production
  edit required. Trace geometry, player visibility and complete template
  callback equivalence remain unverified; no build or runtime claim.

## filter_base inherited OnPass / OnFail input contract

- Native datamap 0xf27080 has four descriptors at 0xf26e60: Negated,
  TestActivator (FIELD_INPUT), OnPass at +0x444 and OnFail at +0x45c.
  Handler 0x68b670 passes input caller and activator to virtual predicate
  +0x324, then reads Negated and chooses the appropriate output.
- Both outputs use original input activator, filter as caller and zero
  delay (0x68b69d..0x68b6b0). Filter evaluation alone does not emit these
  events; explicit TestActivator owns dispatch. Source preserves that
  separation, including applying negation once after the implementation.
- Added check_filter_output_contract.py against exact native output set,
  handler argument/negation/context bytes and production dispatch source.
  PASS; no production edit required. Full behavior of each derived filter,
  filter_multi aggregation and inheritance still require their own checks.
  No compilation or runtime equivalence claimed.

## filter_activator_model strict model comparison restored

- CFilterModel native datamap 0xf27038 and getter 0x68b4d0 identify
  predicate 0x68c9c0. It obtains the entity's virtual model name and compares
  it to the configured model, with pointer-equality fast path and string
  comparison at 0x68ca08. Mismatch returns false directly at 0x68ca0f.
  There is no survivor-character or campaign-role fallback in this predicate.
- Removed the port's extra model-to-campaign-role equivalence. It could
  make a filter configured for Nick's model pass Bill's model under forced
  cast mode. Predicate now performs the native model-name comparison.
  Other entity/scene/camera character-resolution routes remain independent.
- Updated the campaign-cast static check that previously demanded this
  incompatible filter fallback. Filter/native check and 1152-case campaign
  role inspection PASS; focused diff clean. No build or live campaign test.

## filter_multi aggregation / inherited outputs

- Native CFilterMultiple datamap 0xf27068 and getter 0x68b2b0 identify
  vtable 0xc743e8. Predicate +0x324 is 0x68b2c0, damage predicate +0x328
  is 0x68b3d0. Both pass/fail outputs remain inherited from CBaseFilter.
- Entity predicate uses ten child handles (+0x4a0), retaining original
  caller/entity for each child's virtual implementation and applying that
  child's Negated bit. AND exits on first false and returns true after
  ten absent/passing handles. Nonzero FilterType uses OR, exits on first
  true, and otherwise returns false. Invalid/removed handles are skipped.
- Current source agrees on ten keys, handle checks, short circuit and
  no implicit child output dispatch. Extended filter static check covers
  native loop bounds, per-child negation and return values plus source
  caller/entity forwarding and dispatch silence. PASS; no production edit.
- Complete activation name resolution, damage predicate and each derived
  filter's own policy remain separate unfinished audits. No build/game.


## trigger_proximity distance output

- Retail CTriggerProximity registers NearestEntityDistance at datamap
  record 0xf55260, member offset 0x57c. MeasureThink is 0xb05bc0.
- The native think stops when the measurement target has no usable edict.
  It filters contacts, selects the strictly closest one, and emits the
  normalized float only inside or at the radius and when the value
  differs from the previous value (0xb05dbb..0xb05dd1).
- Dispatch passes the nearest toucher as activator and the trigger as
  caller (0xb05e74..0xb05e8c). The current source matches those checks
  and preserves the last emitted value when all contacts are outside.
  Native bytes and source inspected without compilation or runtime.
- Spawn at 0xb0f400 replaces a zero radius with 32 before trigger
  initialization. Activate at 0xb06440 delegates to the base, then stores
  the first entity with the measurement target name and warns if its
  handle or edict is unavailable. The port matches these conditions.
- StartTouch (0xb10790) and EndTouch (0xb0fd50) invoke the base callback
  before testing the filter again. Each accepted start increments the
  counter and schedules MeasureThink at curtime. Each accepted end
  decrements the counter and cancels the think precisely at zero. Source
  matches, including the ordering relative to inherited contact outputs.


## trigger_impact vector output

- Native CTriggerImpact declares ImpactForce at 0xf54ba0, offset 0x5cc.
  The Impact input at 0xb04640 builds a vector from local angles and
  magnitude, then dispatches with the input activator and input caller
  at 0xb04680..0xb046f4, delay zero. Both contexts may be null.
- Retail enables the trigger after dispatch and schedules disable at
  curtime + 0.1. The source matches. The stored vector, dispatch contexts
  and enable ordering were checked without compilation or runtime.


## trigger_hurt player and nonplayer outputs

- Native CTriggerHurt owns OnHurt and OnHurtPlayer (0xf56ce0 and
  0xf56d20). Its common hurt path at 0xb10a30 rejects non-damageable
  entities and failed filters. After the accepted damage or healing
  branch, the player predicate selects exactly one output.
- Dispatch uses the affected entity as activator, the trigger as caller
  and zero delay (0xb10d14..0xb10d3b and 0xb10e10..0xb10e19), before
  adding the affected entity to the hurt list. The C++ dispatch matches.
  This checks output routing, with no build or runtime test.


### trigger_hurt contact lifetime

- Retail HurtThink 0xb112f0 calls HurtAllTouchers 0xb11090 with a
  half-second damage interval. HurtAllTouchers clears the per-pass
  hurt list and dispatches through HurtEntity for eligible contacts.
  The double-damage path caps the damage and defers reset for three
  seconds after the last successful pass.
- Retail EndTouch 0xb11000 checks the trigger filter and the hurt list.
  An eligible entity absent from the list receives half-second damage
  through HurtEntity before base EndTouch, even if it leaves before a
  periodic pass. Source and binary checks pass without compilation.

### trigger_hurt_ghost damage route

- The retail factory registers `trigger_hurt_ghost` at 0x3c9539. The
  CTriggerHurtGhost primary vtable at 0xd31944 shares every entity method
  after its two destructor entries with CTriggerHurt at 0xd32764. This
  includes Spawn and the touch callbacks. The port now inherits them and
  uses the same contact list, damage cadence and outputs as CTriggerHurt.
- Both classname checks resolve the same damage-info handle at offset
  0x34 (loads at 0x9cfcee and 0x9d0927). The first compares `trigger_hurt`
  at 0x9d08fb and the second compares `trigger_hurt_ghost` at 0x9d094f.
  A successful match converges at 0x9d097a. This route is gated by the
  `playercontrolledzombies` mode setting, resolved from the literal used
  by predicate 0x4f6790. The player vtable identifies the containing
  function 0x9cfc50 as Event_Killed. These checks are downstream of damage
  admission.
- The live-carry branch reads `m_carryAttacker` at 0x2a4c (send-property
  registration 0x9be546) and creates `charger_carry_kill` at 0x9d178f.
  It sets `userid` to the carry attacker's user ID at 0x9d1810 and `victim`
  to the dying player's user ID at 0x9d1846. Terror now preserves that
  event payload before carry cleanup. The preceding native call at
  0x9d1768 awards 300 through the existing AddSurvivorDamage path, with
  incapacitated false and the victim's character. The recipient-side
  cap, class statistic and checkpoint/mission accounting live in that
  helper (0x99a670). The live carry branch now calls it before event
  allocation. The second event-producing branch reads `m_carryVictim`
  at 0x2a48 (send-property registration 0x9be57d), awards the dying
  Charger credit at 0x9d0a1b using the carried survivor's character, and
  emits the same event with the dying Charger as `userid`. The port now
  covers that branch too. The intervening 0x9d2220 path awards damage
  without emitting this event. Player offset 0x2910 is the animation state
  allocated through 0x501050. Its predicate at 0x503ec0 reads byte 0x158,
  corresponding to the Charger hit reaction. Terror uses its active
  `KNOCKDOWN_CHARGER` state for that test and routes the award through
  the existing movement attribution helper (native 0x99b090). The port
  does not currently drive the legacy animation-state byte itself.
- The player damage entry is at 0x9c8440. Its virtual ghost check at
  0x9c8725 resolves to 0x4e3900, which reads the same ghost byte as
  the send property. A ghost accepts an inflictor dynamically castable to
  CTriggerHurtGhost at 0x9c8a6c, regardless of the authored damage type.
  Another branch accepts the special custom damage value 2 at 0x9c8840.
  Both bypass the ordinary ghost rejection through 0x9c884a and invoke
  the base player damage entry at 0x64f420. The equality test for ordinary
  DMG_FALL at 0x9c8743 does not itself admit damage to a ghost.
- The subtype constructor at 0xb17320 installs its own vtable after
  constructing CTriggerHurt. Authored data contains 44 fall-damage and
  one crush-damage instance. The port now admits the subtype and custom
  damage value 2 through the base player damage entry instead of bypassing
  it with an independent hull scan.
- Retail's send-property registration at 0x9beb0e identifies `m_isGhost`
  at player offset 0x2ca5. The transition that sets it at 0x9b8387 first
  clears solid flag 0x4 through the collision property at 0x9b8327.
  In this branch `PhysicsTouchTriggers` requires a solid mover to call
  `SolidMoved`. `BecomeGhost` now clears the flag and enables damage
  reception so the native subtype check can decide what is accepted.
- Port contact trace: `PhysicsTouchTriggers` calls `SolidMoved` for a
  solid mover, and `SV_SolidMoved` enumerates `PARTITION_ENGINE_TRIGGER_EDICTS`
  with either the current surrounding bounds or a swept ray. This reaches
  inherited Touch/EndTouch rather than just the periodic damage path.
  The custom movement trace filter delegates to `CTerrorPlayer::ShouldCollide`.
  The ghost rejection for player collision groups now runs independently
  of `z_avoidteammates` to preserve movement exclusion with the solid flag
  cleared. Exact native filtering of other trace groups and death aftermath
  remain to be audited. No compilation or runtime validation.
- Found authored instances in 18 original map sources. This discrepancy
  affects original content and remains open. No gameplay code changed.


## CBaseTrigger TouchTest, inherited by trigger_push and trigger_teleport

- Retail TouchTest virtual slot 0x33c leads to 0xb06e40. Disabled triggers
  return immediately. Otherwise a nonempty touch list selects OnTouching
  (+0x524); an empty list selects OnNotTouching (+0x53c). Both use the
  trigger as activator and caller with zero delay. The source matches.
- The native trigger_teleport and trigger_push datamaps both inherit
  CBaseTrigger and contain no local outputs. The c1m1_hotel VMF uses
  OnNotTouching to block fire14_navblock. Source/native verification passed
  without a build.
- Retail trigger_teleport locally registers the string key `landmark`
  (0xf55e60, member 0x56c). Spawn at 0xb0f310 delegates to InitTrigger.
  The retail binary has no `SetRemoteDestination`, `UseLandmarkAngles`
  or `CheckDestIfClearForPlayer` registration. The Terror datamap now
  exposes only the original local key. The audited campaign VMFs have no
  connections to the removed input. Other targets retain their existing
  registrations and destination-selection behavior.
- The retail Touch slot points to 0xb04250. It checks filters, resolves
  the first destination and optional landmark with the toucher in both
  name-lookup contexts, and computes a landmark offset when present.
  It clears the ground entity at 0xb0436d before reading the destination
  origin and applying the unlandmarked player hull correction at 0xb044b8.
  Terror now follows that ordering. The landmark and spawnflag 32 paths
  preserve angles, and the teleport call supplies no velocity override.
- `trigger_push` SetPushSpeed (input record 0xf56060, handler 0xb03250)
  writes the effective push speed at offset 0x580 directly. Alternate-tick
  scaling applies when Activate derives that speed from the authored base
  speed (0xb063c0). The Terror input now updates only the effective speed.
- `trigger_push` StartTouch (0xb106b0) runs inherited contact outputs before
  checking push eligibility and `triggeronstarttouch`. It applies an impulse
  and clears grounding for upward direction with no push-once flag test or
  removal. The Terror path now follows this behavior. The ordinary Touch
  path still handles push-once removal.
- The continuous physics path at 0xb09938 uses a scalar `(frametime *
  effectiveSpeed) * 100` before scaling the direction. The mass flag 0x1000
  enumerates the entity's physics objects and multiplies each force by its
  mass times the native float 0.01 (0xb09ae4). Terror now uses this arithmetic
  in both branches. The other movement path accumulates base velocity and
  raises an upward-pushed grounded entity by one unit before marking the
  base velocity active, matching the source.
- The retail push datamap has five records (count at 0xb09480, table
  0xf55f60): pushdir, alternateticksfix, triggeronstarttouch, SetPushDirection
  and SetPushSpeed. The effective speed cache has no separate save field.
  Terror now uses the same set. SetPushDirection at 0xb04170 reads the
  variant's vector, interprets it as angles and inverse-rotates the
  resulting direction into entity space. The existing handler agrees.


## CBaseTrigger first and last contact dispatch

- Native StartTouch 0xb103c0 filters the toucher, inserts the handle if
  absent, and emits OnStartTouch even for a duplicate accepted callback.
  OnStartTouchAll is emitted only after the newly recorded contact makes
  the list count one. Native and port use the toucher and trigger as
  activator and caller, respectively.
- Native EndTouch 0xb0fa20 requires an existing contact and removes it
  before OnEndTouch. It prunes invalid handles and emits OnEndTouchAll
  only when no valid contacts remain. Both outputs use the departing
  entity and trigger as activator/caller. This path can dispatch when a
  trigger is disabled. Source/native checks pass without a build.


### CBaseTrigger manual contact inputs

- Retail StartTouch and EndTouch input handlers at 0xb03160 and
  0xb03180 forward inputdata +4 (the caller) to the entity's virtual
  touch methods, so derived overrides receive it. The source agrees.
- Toggle at 0xb037c0 flips the trigger solid flag and refreshes physics
  touches without writing the disabled field. Source matches. This keeps
  Toggle distinct from Enable and Disable when TouchTest is queried.
  Native instructions and source checked without compilation.


### trigger_multiple normal activation and cooldown

- Retail 0xb07df0 rejects activation while next think exceeds curtime.
  Otherwise it stores the activator handle and emits OnTrigger with
  the resolved activator, the trigger as caller, and delay zero.
- Positive wait installs MultiWaitOver (0xb03e90), which clears the
  think callback. Nonpositive wait clears touch and schedules removal
  at curtime + 0.1 seconds. Source matches those conditions and ordering.
  Native and source verification ran without compilation.


## trigger_changelevel output and activation gap

- CChangeLevel owns OnChangeLevel (record 0xf561a0, offset 0x5ac).
  Retail dispatch at 0xb12361..0xb1237d uses the request activator
  and trigger caller with zero delay, after storing the activator.
  It notifies entities out of transition before Director handoff.
  Source agrees on output context and notification ordering.
- The retail saved touch callback 0xb03220 is empty, as is the Terror
  callback. The periodic readiness callback controls automatic eligibility.
  The port still exposes a manual ChangeLevel input absent from the retail
  local datamap.

### trigger_changelevel readiness poll

- Spawn returns on No Touch at 0xb0f0ec. Otherwise it sets the client and
  allow-all flags at 0xb0f10a and 0xb0f140 before scheduling the poll.
  The port sets both flags too so inherited StartTouch registers doors as
  well as players. Retail's player contact helper (0xb0e1b0) and door
  scan use the same handle vector at offset 0x554.
- Retail schedules 0xb12480 from the trigger's initialization and
  repeats the check every second. Its player visitor has separate
  contact tests for teams 2 and 3. The door pass checks touching
  func_door* entities cast to CBaseDoor and rejects any with toggle
  state other than TS_AT_BOTTOM (0xb12532..0xb1257c).
- When accepted the poll calls the transition helper with a null
  activator (0xb12588..0xb12593), which the dispatch explicitly handles.
  The port implements the periodic poll, the contact conditions and door check.
- The retail transition helper (0xb122c0) latches once, resolves the landmark,
  fires the output, notifies transition entities and dispatches through the
  Director (0x8640d0). The Terror path now follows that ordering and omits the
  inherited player PVS and transition-volume gates. Manual input remains
  available for maps authored for this branch. No build or launch.
- Retail activation at 0xb08cb0 checks new-game load and chapter flag 4.
  Its early branch makes the entrance solid and clears the touch callback
  (0xb08d88..0xb08dc7), retaining the scheduled think. The Terror path
  retains it as well. The normal branch checks landmark diagnostics and
  clears the transition latch.
- Retail notification at 0xb11e60 gates on the notify capability, then
  calls the membership check at 0xb11d40 for entities capable of moving
  across a transition. The volume helper at 0xb11c20 returns 2 for forced
  transition or an intersection, 1 for no matching volume and 0 for a
  matching volume that screens out the entity. Both 1 and 2 proceed to
  the landmark and PVS check using the entity's surrounding bounds.
  InsideTransition and OutsideTransition use the trigger as activator
  and caller, a void value and output ID zero. The source agrees.
  The transition source/native check now covers those paths.

- The retail Director entry at 0x8640d0 takes both the map and landmark.
  It calls challenge shutdown with reason 3 and the map at 0x8640f6,
  then forwards both arguments through IVEngineServer slot zero at
  0x864113. CChangeLevel now calls the corresponding Director entry,
  which runs the existing transition preparation and forwards the pair.
  The source/native check asserts the argument forwarding and ordering.
  The map-only virtual call at 0xb123a8 dispatches rules slot 0x9c,
  CTerrorGameRules vtable 0xc1bfa8 -> 0x8e6640. The routine references
  "Preparing player entities for changelevel" and forwards the destination
  through survivor visitor 0x8ead60 to player virtual 0x8c4 (0x8e63d0).
  CChangeLevel now invokes the rules hook after output/notification and
  before the Director. The hook uses the existing campaign snapshot and
  survivor save path. Other callbacks in the original rules routine
  still need parity review. No compilation or runtime test.

### Player visibility during trigger_changelevel handoff

- The visitor at `0x8ead60` rejects missing player/edict entries and
  connection state 2 at `player + 0x1f6c` before calling player virtual
  `0x8c4`. It has no team or alive check.
- The player callback (`0x8e63d0`) returns if the mode predicate at
  `0x4f6480` resolves to `versus`. The other paths converge at
  `0x8e652b`, which passes `0x20` to the entity effects setter at
  `0x3fcc60` after the save branch. The decompiler export calls the
  corresponding setter `FUN_0040cc60`; it ORs the mask into the
  entity's effects and updates the networked field.
- The port excludes disconnected players from the handoff. Outside Versus,
  each connected player is hidden after their own preparation, including
  players who have no survivor save slot. Its existing spawn code removes
  the effect on the new chapter. Verified statically.

### Port correction for the visible chapter transition

- The above visibility behavior describes the retail callback and an older
  port revision. The port's `info_changelevel` called that callback when
  starting the visible delay and again when committing the change. The
  visible delay now freezes the players and updates the stats panel.
  The final handoff alone resolves equipment actions and saves campaign
  state. The save callback no longer hides actors in the current scene.
- The safe-room cue plays once per music controller. During the transition
  the server skips opening music and the client restores the death mix on
  mission end. A rejected sample must not claim the last sound's GUID.
  Static checks cover the handoff and these source guards. No game run.

### trigger_remove contact output

- `base.fgd` lists `OnRemove(void)`. The retail server datamap at
  `0xf574fc` owns the record at `0xf56da0` and member offset `0x56c`.
- Slot `0x1b4` of the CTriggerRemove primary vtable at `0xd32048`
  points to the contact handler at `0xb03e50`. It checks the other entity
  through the inherited filter at slot `0x34c`. Rejected contact returns.
  Accepted contact tail-calls the removal routine at `0xb19b70` with
  the other entity as its sole argument. The handler does not read the
  output member or dispatch an event.
- The port also registers the member and only filters and removes on
  contact. This verifies the contact path. It does not establish that
  no other native code ever references the registered output.

### Active backpack actions before the chapter snapshot

- The retail transition callback resolves the active weapon with
  `0x3ee530`, casts it to `CBaseBackpackItem`, and checks its performing
  flag at `+0x17dc`. It calls `0x515540` before saving stats. If the flag
  remains set, `0x8e65e4` calls `Weapon_Drop` and `0x8e65f0` schedules
  removal. The weapon-drop slot resolves to `0x9c6620`, which fires
  `weapon_drop` with `userid`, `item`, and `propid`.
- The completion helper requires an owner and a target. Non-player
  targets go straight to the effect path. Player targets must be alive,
  pass the incapacitation predicate, and belong to team 2 or 4. The
  final virtual takes both owner and target explicitly after removal.
- Final campaign capture resolves active backpack use before saving each
  survivor. The defibrillator supplies its corpse for transition eligibility
  and the saved player for revival. The transition now clears progress,
  drops through `Weapon_Drop`, queues removal, and invokes the item effect
  with the saved owner and action target. The successful retail branch
  performs those last three operations at `0x5155db`, `0x5155e4`, and
  `0x5155f6`. Normal timed use still consumes the item only on success.
  Failed eligibility stops the action before the fallback drop and removal.
  The port still applies its item-specific checks for healing, reviving,
  deployment, and refilling. Those checks were preserved from the existing
  handlers and have not been exhaustively compared with the retail effects.
  Verified the call ordering and guards statically, without compilation or
  gameplay verification.
- The retail player callback checks virtual slot `0x778` before resolving
  any backpack action. For the CTerrorPlayer table this resolves to
  `0x796ca0`, which tests bit 8 of the effects field at player offset
  `0x150`. The visibility setter at `0x3fcc60` reads and updates that same
  field. A true result sends the player directly to the visibility change
  at `0x8e652b`. The port checks the matching bit, `EF_ITEM_BLINK`, before
  backpack completion and stat preparation.
- The original processes the backpack before calling the mission-stat
  update at `0x8e6443` and then serializes the player. The port uses this
  order per connected player and removes its cooperative/solo restriction
  from preparation. The state serializer still uses the port's survivor
  slots, and its separate Versus tally still runs. The original callback's
  conditional secondary stats submission at `0x8e654b` remains unaudited.

### Campaign outro completion output

- The terminal path of retail polling (ELF 0x6770d0, Ghidra
  0x6870d0) calls the Director exit scheduler without dispatching
  the output member. Campaign stats in the port now follow that route.
  The registered output and standalone credits behavior remain available.
  The native standalone credits fire site is still unverified.

### SkipOuttro command and solo credits

- ELF 0x9ccd2f through 0x9ccd3c checks and sets the player skip flag.
  The command looks up the first env_outtro_stats at 0x9ccd5a and
  invokes SkipStateChanged at 0x9ccdbf with both entity arguments zero.
  The port now records the vote on the first controller and gives its
  tally handler an empty input context.
- The RollCredits body at ELF 0x6768a0 sends creditsMsg and returns.
  The command path and the inspected credits VMF supply no evidence of
  a native dispatch of OnOuttroStatsDone. Standalone exit polling and
  its completion output remain port behavior.

### Base weapon use output

- Native CBaseCombatWeapon owns the void OnPlayerUse output at offset
  0x1490. ELF 0x5ef1d9 loads the incoming activator and caller separately.
  After the player check, 0x5ef1f5 through 0x5ef20e dispatch that member
  with the original activator, original caller and zero delay.
- The dispatch precedes BumpWeapon at 0x5ef21c. Its failure tail calls
  the player's physical pickup virtual with the weapon and true. Its
  success tail calls the weapon's pickup callback with the player.
  CTerrorWeapon::Use delegates to CBaseCombatWeapon::Use, which matches
  the inspected output and both branches. The existing survival map
  setup check now asserts these instruction and source contracts.

### Base weapon pickup outputs

- The CBaseCombatWeapon datamap owns OnPlayerPickup and OnNPCPickup as
  void outputs at offsets 0x14a8 and 0x14c0. The retail pickup callback
  selects the branch through the owner's IsPlayer virtual. ELF 0x3fb7f7
  through 0x3fb81b and 0x3fb920 through 0x3fb929 pass the new owner as
  activator, the weapon as caller and zero delay.
- On the player path, the output precedes the spectator sound and the
  name reset. Both branches clear m_bRemoveable afterward. The port
  matches this sequence for Terror weapons through the explicit
  CWeaponCSBase delegation. The survival map setup check covers the
  inspected instructions and the source callback.

### Weapon spawn versus weapon pickup outputs

- Native CWeaponSpawnConfigurable installs the three-field table at
  0xf50d00 and inherits CWeaponSpawn. CWeaponSpawn installs the
  four-field table at 0xf50e00 and inherits CItem (0xf2dc98).
  None of these tables declares OnPlayerPickup. The FGD likewise
  declares it on Weapon, outside the WeaponSpawnSingle hierarchy.
- The five authored OnPlayerPickup connections in the 62 VMFs belong
  to prop_physics. Removed the extra port-only output from CWeaponSpawn.
  The actual weapon callback still owns OnPlayerPickup. The spawner
  still updates remaining stock and respawn timing.

### Weapon spawner inherited item outputs

- Native CWeaponSpawnConfigurable inherits CItem through CWeaponSpawn.
  CItem owns the void OnPlayerTouch and OnCacheInteraction records.
  The configurable spawner overrides MyTouch with a false return at
  0x8cb2a0, excluding the ordinary successful-item-touch route.
  Its physics-pickup slot selects CItem at 0x6d37c0. That handler
  fires OnCacheInteraction with the supplied player as activator,
  the spawner as caller and zero delay, before checking pickup reason.
- L4D3 uses an invisible CBaseAnimating spawner and a separate weapon
  entity. Restoring the inherited declarations alone would not
  reproduce the native touch eligibility and physics-pickup routing.
  Neither inherited output has authored connections in the 62 VMFs.
  Runtime-equivalent restoration remains open.
- OnItemSpawn is a distinct case. Seven authored connections in
  c9m1/c9m2 use it on molotov, pipe bomb or pain-pill spawners to
  break doors. The retail server ELF has no matching NUL-terminated
  string. The current map compatibility implementation is retained
  pending verification against an additional retail build or path.

### Weapon spawner use notification

- The retail CBaseCombatWeapon and CWeaponSpawnConfigurable primary
  vtables share Use at slot 0x1ac. The configured spawner routes it to
  ELF 0x8c68a0 (Ghidra 0x8d68a0). Its item-grant path publishes
  spawner_give_item with userid, item classname and spawner index.
  The direct ammo-only shortcut returns before that path.
- Added that event to CWeaponSpawn::OnWeaponPickedUp. The port commits
  the stock and clears its child handle before notifying scripts so
  synchronous listeners cannot count the same pickup twice. Retail
  publishes before its later reserve-ammo and stock updates. The
  remaining native ordering and weapon-spawn architecture differ.
  This event is separate from the inherited physical-pickup output.

### Weapon spawner physical-pickup routing

- Registered the native OnCacheInteraction name and reconnected it
  to the physical pickup callback. The port resolves a current
  dispenser child or its carried prop back to the owning spawner.
  For physical props the survivor callback forwards only the
  spawner notification, preserving the prop's own output dispatch.
- Output operands remain player/spawner with zero delay. Inventory
  dispense does not call this output, matching the inspected native
  Use route. This adapter preserves the existing split between the
  dispenser and the physical entity in the port. Inherited
  OnPlayerTouch and complete item lifecycle parity remain open.

### Weapon spawner touch and Scavenge child tracking

- The weapon spawn base, configurable, pistol, molotov, health kit,
  gas can, melee, ammo and Scavenge primary vtables use the same
  false-returning MyTouch slot. The port now exposes the inherited
  OnPlayerTouch name without adding a firing path to successful
  inventory dispense or physics pickup.
- The physical-pickup notifier now resolves Scavenge's current item
  through its separately tracked handle. A replaced Scavenge item
  remains in the world but no longer belongs to that logical spawn
  for this callback. Native lifetime parity for replaced items
  remains to be verified in the full Scavenge audit.

### Ammo pile denial and successful pickup notification

- Native CWeaponAmmoSpawn::Use checks the primary slot at ELF
  0x8cd0e3 and returns for a null result. The two checks at
  0x8cd0ff and 0x8cd113 compare the grenade launcher and M60 IDs
  before producing ammo_pile_weapon_cant_use_ammo. The port now
  applies those two IDs. A chainsaw remains ineligible for a refill
  and does not produce that event.
- On success the native helper at 0x990c60 speaks PlayerPickup,
  plays the pickup sound and publishes ammo_pickup with userid,
  matching the existing player helper. This path does not reuse
  the weapon dispenser's spawner_give_item route.
- Native refill arithmetic considers the clip as well as reserves.
  The port's reserve-only limit and finite ammo-pile extension
  remain separate from the verified notification behavior.

### Ammo pile full-load allowance

- ELF 0x55d39c binds weapon offset 0x1790 to
  m_nUpgradedPrimaryAmmoLoaded. The ammo pile at 0x8cd17e reads
  Clip1 and subtracts those upgraded rounds. It compares reserve
  plus regular loaded rounds against max reserve plus max clip.
- The successful branch subtracts regular loaded rounds from the
  total allowance and passes the result to SetAmmoCount at
  0x8cd238. The port now uses this direct reserve target. A partial
  clip therefore permits extra reserve, and upgraded rounds do
  not spend the normal-ammo allowance. The magazine-system toggle
  and finite-pile extension remain port-specific.

### Ammo pack completion notification

- Retail CItemAmmoPack completion (ELF 0x530310) emits ammo_pack_used
  with the giver as userid and the recipient as subject, fills the
  clip and reserve, and selects GivenAmmo on the recipient at
  0x530445. A follow-up criteria path uses the donor as Subject.
- The port now sends the ammo pack event and recipient concept
  instead of using the pile's ammo_pickup helper. The port
  publishes the event after refilling, whereas retail publishes
  before changing ammo. The additional native follow-up speech
  queue and the three failure events remain separate audit items.

### Ammo pack callback order and denied attempts

- The three ammo_pack_used_fail names are present in the retail
  event schema and absent from the inspected Linux server binary.
  The native eligibility callback (Ghidra 0x540240) returns zero
  for denied attempts without creating any of those events.
- On success Ghidra 0x540310 publishes ammo_pack_used before
  resolving the recipient's primary slot. The port now emits the
  event before the mutation and resolves the survivors and weapon
  after event listeners return. Handles guard the port against
  script-driven removal during the event. The donor-specific
  native follow-up speech queue remains open.

### Ammo pack delayed recipient response

- The retail ammo-pack completion selects GivenAmmo on the recipient
  without donor context. If the giver and recipient differ, ELF
  0x530447 through 0x5304e2 queues GivenAmmoDelayed one second later
  (float at 0xbeb0ac). The target specification is type 2 with the
  recipient handle. The giver is the issuer and supplies Subject.
- The port now dispatches both stages through the existing response
  system and limits the delayed response to a different recipient.
  A matching rule in the loaded response system still determines
  whether the delayed concept yields audio.

### Crash Course compiled OnItemSpawn connections

- The installed Steam DLC3 BSPs retain all seven VMF connections.
  c9m1 has hammer ID 595563 targeting door_model01, although that
  target name is not declared in its compiled entity lump. c9m2
  retains the six connections targeting door_breakable01 and
  door_breakable05, both present in its lump.
- Neither the examined Linux server nor the installed Steam Windows
  server contains an OnItemSpawn literal, even case-insensitively.
  The static test now checks the shipped BSP records and the
  existing port adapter. This proves authored coverage, while
  the original dispatch path and operands remain unproven.

### Cluster announcement recipients

- ELF 0x8a5400 iterates player slots, requires a nonzero edict
  index and IsPlayer, and skips the disconnected state (value 2).
  The port now explicitly checks the edict and entity index before
  emitting Scavenge.ClusterSpawned at curtime + 1 second. No team,
  bot or alive filter applies. The cue precedes the time bonus.
- The round-start path adds its initial allocation to the current
  accumulated time, so a pre-start cluster bonus is not cleared by
  that path. Complete Overtime and native restart timing remain
  separate.

### Revalidación del inventario de salidas (2026-12-02)

- `trigger_multiple`: el pendiente antiguo sobre el sondeo periódico con
  activador nulo ya está implementado en `TeamTouchThink`. La prueba
  `check_trigger_team_native.py` confirma el intervalo de un segundo,
  la ruta con activador nulo y el orden salida/latch. Falta verificar
  la enumeración completa y las transiciones en partida.
- Pasaron las pruebas estáticas de `trigger_changelevel`, botones
  temporizados, Director y generadores de infectados. Se usó
  `C:/ReverseEngineering/L4D2/Server/Binary/server.so` en la prueba de
  cambio de mapa. Estas comprobaciones no cubren todas las entidades.
- Las sondas de Scavenge se detuvieron en la consulta inicial de procesos
  de Windows mediante `tasklist`. No se obtuvo evidencia de ejecución
  del motor ni de una ronda completa en esta revisión.


### Competitive mode and game_ui follow-up (2026-12-04)

- Scavenge ELF 0x8a372f..0x8a37b0 / export FUN_008b3690: exhausted
  objective ends only with at least one nonzero score (or existing other
  termination predicates). Second-half tie at nonzero score latches and
  dispatches 0x8a4b40, Music vtable +0x64 -> 0x8e45a0 / FUN_008f45a0.
  Native event Event.ApproachingScavengeRoundWin follows one-second all-music
  stop. Port resets latch on unequal/zero score and mode Reset; recipient
  checks include valid edict, nonzero index, connected player.
- Survival FUN_008bf0c0: playercontrolledzombies and current survivor
  duration strictly below rules best -> reason 16, else 14. FUN_00507570
  owns best update; FUN_00507960 reads it, FUN_008c0da0 uses recorded duration.
  Port mirrors rules values rather than independently overwriting record.
- Versus FUN_008c4bd0 dispatches scoreboard dismissal before results
  dismissal across recipients via FUN_0088cdf0, which excludes disconnected
  slots. Port now uses panel-major passes; retains existing fake-client
  exclusion because branch fake clients have no viewport transport.
- CGameUI FUN_006d2790 uses input string or activator, rejects another owner,
  fires PlayerOn with player/self. FUN_006d2e80 dispatches PlayerOff then
  offsets 0x598, 0x5b0, 0x5c8, 0x5e0 with FIELD_FLOAT (1), zero value,
  player activator, self caller and zero delay, then clears owner/buttons.
  Source matches these paths; FGD string declarations do not warrant
  changing actual COutputFloat. Think and button edge order still pending.
- check_competitive_mode_native_followup.py checks 464 extracted source
  predicate cases and native byte/decomp evidence; game_ui static test checks
  activation/deactivation output order and contexts. These are not C++
  executable or in-game tests. No compiler/game/deployment invoked.

### Elevator inputs and game_ui Think follow-up (2026-12-04)
- ELF 0x6ac650 checks the same movement flag +0x4fc that MoveTo sets at
  0x6ae230. SetMaxSpeed accepts a float only when idle. Replaced the port
  direct datamap field write with a gated input handler. Disable's original
  datamap field is FIELD_STRING, not FIELD_VOID (0xf2b8e0).
- MoveDone vtable 0xc7e868+0xe0 -> 0x6af3a0 confirms top >= then bottom <=
  then named floor, with elevator as activator and caller in all three
  output dispatches; 0.1-second sound stop. Existing source matches.
- CGameUI Think 0x6c3260..0x6c38ef confirms force update, FOV threshold -1,
  use/jump exit, right/left/forward/back/attack/attack2 edge ordering,
  right/forward precedence and four float axis dispatches. Source matches;
  extended static test, no production edit to this entity.
- Five source/native checks pass, including 50 elevator speed cases and
  previous 464 competitive-mode predicate cases. Native elevator physics
  simulation/acceleration and live map traversal remain unverified; the
  branch still uses LinearMove. No compiler, engine or deployment.
