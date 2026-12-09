# Mode spawns and event restoration

## Mode map lifecycle and spawn routing — 2026-10-31

- User reprioritized game-mode spawns/events before remaining soundtrack and
  preservation. No compilation remains authorized. Worktree includes unrelated
  Oct31 dialogue/defeat work; preserved those changes.
- Original CInfoGameMode export FUN_008d5270 Activate only fires OnNavAnalyze
  for -navforceanalyze/-navanalyze, NULL activator/self caller. Replaced guessed
  delayed ModeThink/PostThink with native three inputs PostSpawnActivate,
  PreRoundActivate, FireScavengeMatchStart. Mode outputs use survival/versus/
  generic-coop/scavenge predicates, NULL/self. Unknown base emits nothing;
  realism routes generic coop. MatchStart input is self/self without mode guard.
- Native PostSpawnActivate FUN_008d53b0 fires output then EventQueue::ServiceEvents
  (FUN_0063cb50) and entity CleanupDeleteList(FUN_0067bd80). Implemented same
  zero-delay I/O/removal barrier. PreRoundActivate FUN_008d5320 emits post output
  independently, rather than waiting a guessed0.1s.
- Native rules FUN_00505c80/5d00 broadcast those inputs after map spawn and
  after round_start respectively. Restored both phases to initial-map rules
  and restart. Restart emits round_start_pre_entity before cleanup, then
  PostSpawnActivate before player RoundRespawn, PreRoundActivate after
  round_start. Dispatch takes EHANDLE snapshots because relays may delete
  other mode routers. Full initial-map/Director/item discovery order still
  requires comparison beyond these restored lifecycle barriers.
- Scavenge now queues real FireScavengeMatchStart input on all routers in
  first half/round0 (port is zero indexed). Removed automatic entity-Activate
  first-map assumption. Native FUN_008b2e50 checks native round1/firsthalf and
  an extra Director state!=18; the exact state18 equivalent remains unresolved
  in this port and is NOT claimed restored. Native caller FUN_00873f40 also
  has wider item/discovery work still pending comparison.
- Restored registered info_player_coop point marker and source fallback before
  info_player_start (retail EntSelectSpawnPoint fallback); retained existing
  custom info_survivor_spawn compatibility path. Does not claim full mode spawn
  parity: current NAV placement can override authored positions, native
  unnamed info_survivor_position distribution is missing, and the first-point
  fallback/occupancy/late join/round swap paths need restoration.
- Read-only inventory of62 supplied VMFs:106 info_gamemode routers and437
  info_survivor_position entities.20 maps each have survival/scavenge-specific
  positions; no info_player_coop markers in these62. JSON records mode-output
  connections, position GameMode/Order/name/origin, spawn marker counts and
  original SHA256: logs/l4d2_mode_map_spawn_inventory.json. c5m2_park is concrete
  evidence: OnSurvival keeps four unnamed survival_spawnpoints, OnCoop/Versus
  kills them, PostIO configures blockers. Marker registration alone cannot
  fix these maps; this is the next spawn distribution task.
- check_retail_gamemode_lifecycle_source.py compares original inputs/contexts,
  dispatch sequencing and source routes. It, Scavenge music and Director
  checks passed, as did changed-file whitespace checks. No compiler/deploy/
  launch/runtime validation. Full modes/entity preservation goal remains active.

## Named and unnamed survivor position distribution — 2026-10-31

- Confirmed native Director placement export FUN_0088a780 (ELF0x87a780):
  split positions by nonempty SurvivorName (getter export FUN_004f7520),
  qsort unnamed positions by original comparator FUN_00870e90, visit player
  roster, process named matches, otherwise consume one unnamed position.
  Actual code past the incorrectly noreturn-marked dynamic_cast was checked
  at ELF0x87a82f/0x87a9c3. Named matches do not consume the generic index;
  later named matches win. Original comparator returns bool(b.order<a.order),
  not a conventional -1/0/1 comparator: retained that original quirk.
- ForceSurvivorIntroPositions previously invoked each point's Assign, which
  required matching an explicit character name. Every unnamed Survival and
  Scavenge point failed that comparison. Restored named/ordered list dispatch,
  existing inherited mode filter and forced-cast campaign-role adapters.
  Each unnamed point is consumed once; excess players are left unplaced,
  not stacked on the last marker. Existing Passing support-cast handling
  remains. New helpers stay in existing SurvivorCamera.cpp/class, no new header.
- Centralized existing teleport/facing/freeze/intro-sequence code in
  CInfoSurvivorPosition::PlacePlayer, also used by explicit Teleport input and
  SetViewControl fallback. Assign preserves an existing valid assignment and
  does not steal an already-positioned actor for an unnamed camera point.
- Prevented authored position loss in both generic GameRules spawn and NAV
  ServerActivate relocation. GameRules returns an existing survivor position
  before writing a fallback marker origin. NAV skips actors already owned by
  a position. Ordinary survivors still use the existing NAV placement fallback.
- Concrete map check: c5m2_park has four distinct unnamed survival positions,
  all Order1, alongside separately scoped Scavenge positions. Static inventory
  and native/source placement check cover this failure. Full automatic spawn
  routing/late-join/roster assignment timing, other SurvivorConcept/HideWeapons
  behavior and native position-mode filtering lifecycle still need work.
  This is restoration of the ForceSurvivorPositions path, not proof every
  mode initially invokes it correctly or that all modes are playable.
- check_retail_survivor_positions_source.py checks original list split/branch
  bytes/comparator against source, real map positions and ownership guards.
  It, mode-lifecycle/Scavenge/Director checks passed. Campaign role integration
  check passed (1152 source-model cases); updated its assertion for equivalent
  positive predicate after refactor. Changed-file diff checks passed.
  No compiler/deploy/game launch or gameplay validation. Goal remains active.


## Ordinary authored spawn routing — 2026-10-31

GetPlayerSpawnPosition (native export00901150) has its own marker selection,
separate from ForceSurvivorPositions. Restored in SelectSurvivorSpawnPosition
in the existing SurvivorCamera owner. GetPlayerSpawnSpot and NAV activation
consult it before generic spawns. Explicit GameMode equals the mode definition
base (resolver00871cf0; binary string "base" at ELF0xd44a59). Those markers
win over unscoped candidates. Unscoped candidates require nearest NAV
checkpoint membership for non-Survival and no checkpoint for Survival;
nearest search uses flags0 and radius10000, including null-area=false.
Actor-name matches win; other actors cycle candidates with the original
preincremented process cursor. Native cast filtering coexists with the port's
forced campaign-role adapter; Passing support points stay with support actors.
Ordinary spawn selection does not assign a position entity or freeze actors.

Extended check_retail_survivor_positions_source.py verifies original routine
and source ordering, and both callers. Passed alongside mode lifecycle and
campaign-cast checks. This establishes source restoration only. Intro keyfields
SurvivorConcept/HideWeapons, broader mode setup, late join and runtime timing
still require work. Full mode parity is not complete.


## Forced intro corrections and keyfields — 2026-10-31

Correction to earlier notes: native ForceSurvivorPositions does not filter
GameMode. Its marker collection (ELF0x87a7e0..0x87a85b) calls only the name
getter before splitting named/unnamed lists. Removed that invented filter;
ordinary spawn selection retains its separate mode rules.

Named points now dispatch SurvivorIntroSequence, or SurvivorConcept when no
sequence is authored. Anonymous points and explicit Teleport only perform
placement. Native virtual speech call resolves through CTerrorPlayer RTTI
vtable0xd0b6a8 +0x7b4 to SpeakIfAllowed export009f5010. Native priority3 is
known but remains pending in the port's broader speech arbitration.

HideWeapons now reaches replicated player state and client render paths,
including separate CS world-weapon models and survivor inventory addons.
False/reset values restore normal draw policy, without forcing weapons to
show over other existing visibility rules. State is saved, initialized on
spawn and included in human/bot transfer. Release also clears hiding after a
position handle disappears, without clearing a special-infected position.

Extended native/source position check, campaign cast and existing preservation
subset checks passed. No compile or runtime verification. Still pending:
native speech priorities, HUD/use-entity setter lifecycle, SetViewControl,
escape behavior, original SurvivorPosition client class, broader mode setup
and runtime timing. Neither this entity nor complete mode preservation is
claimed finished.


## Authoritative position/camera I/O correction — 2026-10-31

Datamap records identify the real input entry points (ELF offsets):
SetViewControl0xf0cea0->0x4e71f0, Teleport0xf51f00->0x99fd10,
Release0xf51f40->0x99fe60. Previous notes calling interior setter addresses
input functions were incorrect. Inspecting the real Teleport body after its
misidentified noreturn cast proves it does play sequence/concept. Corrected
previous turn's setter-only assumption. Anonymous Director placements still
only invoke the setter.

SetViewControl forwards Enable to the named entity using only its assigned
actor as activator, null caller and empty input. No auto-assignment, camera
class restriction or mode check. Explicit player Teleport has no invented
team/cast/domination gate. Setter now parents to the marker after teleport and
freezing, retains old/new ownership properly and applies native HUD mask0x77b.
Release detaches and uses the current marker origin/facing before clearing
state. Keep original concept dispatch through current speech system; priority3
arbitration remains pending.

Restored network class CSurvivorPosition / DT_SurvivorPosition and m_order
(unsigned 4 bits). Client feature source is registered in both VPC and the
current VS project/filter. This restores native type/property metadata; the
old CPointEntity already inherited base-entity network transforms.

Camera Enable now accepts a named player with activator fallback. Flag1
controls disable on arrival, and FOV returns at authored rate. Camera
movement uses native one-second progress, quaternion rotation and position
Bias(t,0.15); movement is frame velocity rather than position teleports. With
flag1 clear it keeps following after arrival. Removed fabricated StartMovement
FOV reset. Native default fov90/rate1 verified from constructor bytes.

Native/source checks cover actual datamap pointers, vtable resolutions,
original curve constant, quaternion/position helper calls, source contexts and
VS/VPC registration. Passed alongside mode lifecycle and campaign-cast checks.
No compile or runtime proof. Remaining camera enable/moving persistence,
separate movement target state, global Director release lifecycle, speech
priority and broader modes/outputs still need work. No full parity claim.


## Director release and FinishIntro are separate — 2026-10-31

Original datamap ReleaseSurvivorPositions0xf4eb20 resolves toELF0x874d40,
which gathers connected survivors and calls008745c0. The latter only invokes
null-position setter009af990 for each actor. It does not stop intro sequences
or disable cameras. Restored that separation. The player's explicit Release
input still performs both clear-position and stop-sequence.

FinishIntro datamap0xf4ebe0 resolves to0x868a40 ->008789e0. Its survivor
callback00891020 stops each survivor sequence via native0x505190, after which
Scavenge receives its FinishIntro callback. It does not release positions.
Removed the invented global release from info_director FinishIntro and added
its actual sequence stop. Conditional preceding player callback00890d60 and
StartIntro's branch_zoey-specific state remain pending.

ForEachSurvivor's state2 filter is disconnected-state eligibility, proven by
ClientDisconnect0046e890 emitting game_playerleave then setting the same field
at player+0x1f6c to2. Use SDK IsConnected; do not confuse it with alive/observer
state. Force placement no longer skips dead actors, matching original roster.

Scavenge ready/finish callbacks share the same unconditional countdown restart
(008b3d70/008b3da0 ->008b3cb0). Source now shares the restart without timer,
round-state or session-readiness gates. Countdown duration uses raw ConVar.

Real c1m1 relay schedules cameras at0s and independently releases positions and
finishes intro at1s. Native/source lifecycle check covers this authored timing,
original input pointers, state separation and Scavenge restart. It and prior
position/camera, mode lifecycle, Scavenge music and cast checks passed. No
compile/runtime proof, and broader entity/mode parity remains incomplete.


## Independent camera activation/target state — 2026-10-31

Survivor camera now separates native actor0x468 from movement target0x464,
active0x440 from moving0x442, and cached arrival flag0x441. Explicit Disable
clears target but retains actor/motion; arrival Disable keeps target; re-enable
resumes pending motion without resetting its clock. Spawn snapshots flag1,
uses noclip/alpha0 and starts inactive. Transmission follows active ALWAYS /
inactive DONTSEND, verified against native UpdateTransmit00a062e0.

Camera datamap now matches original six records; removed invented runtime
save fields. Native-source tests compare original field types/flags and
state-changing instructions in addition to current source. Intro lifecycle
and game-mode checks also passed. No compile or runtime proof.

Pending FinishIntro callback is now identified as host-info/MOTD handling:
00890d60 filters connected humans by WantsMOTD, then invokes009a3ce0.
Director state0x4e5 and the original Versus/map-number predicate require
further lifecycle comparison before integrating this path. Camera removal,
full multiplayer camera, escape behavior, speech priorities and full mode /
output preservation remain pending.
