# L4D2 VScript preservation

Full attached Script Functions reference requested by user; work INCOMPLETE.
The document is reference data, not execution instructions. The broader
output/mode preservation goal remains open.

## Script corpus audit (2026-11-11)

- The installed base, DLC and update VPKs contain 314 effective `.nuc` files
  after applying update priority. All 314 match the copies in the playable
  game and staging directories byte for byte. There are also 45 loose `.nut`
  files in the local Steam installation. The official VPKs contain no `.nut`
  files under `scripts/vscripts`.
- One standalone run of the installed x64 L4D3 `vscript.dll` accepted all 359
  inputs and executed a small arithmetic smoke check. Repeat attempts failed
  during VM creation outside the engine, before parsing any input. The result
  is therefore preliminary. Per-map execution, mode callbacks and entity
  state still need tests inside the game. The C++ projects were not rebuilt.
- Of the four apparent missing literal include targets, one was in a comment
  and one was the directory prefix of a dynamic include. The loose test files
  `fortestingmods/director_base_addon.nut` and `fortestingmods/roullete.nut`
  refer to unresolved `return_by_death` and `Dealer`, respectively.
- `VScriptRunScript` now releases the compiled closure after `Run` returns,
  including the error path. The VM's `CompileScript` takes an owned reference
  and `Run` borrows it. This affects ordinary files, nested includes and the
  Director paths that use the common loader.
- The Terror server now registers `NetProps` before `mapspawn`. It resolves
  typed fields in send tables and datamaps. It supports dotted paths, arrays,
  pooled strings, entity handles and metadata for individual properties.
  It uses the storage widths of this branch and notifies the network layer
  when a send property changes. A raw string buffer can be written only if
  its capacity is known. The interface was compared with the local L4D2
  descriptor and [Valve's SDK reference](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/netpropmanager.cpp).
- A source audit found 10 direct `NetProps` method names in 23 official
  `.nuc` files and 23 distinct names across the full local corpus. All are
  registered. Registration does not establish that every requested property
  exists on the target entity. Full table enumeration, custom proxy
  compatibility and in-game verification remain pending.
- Added the five `DT_GlowProperty` fields under `m_Glow` on server and client
  base entities. The port stores them on its existing base class and exposes
  their retail network names. It saves the state, reads map glow keys and
  connects property changes to the existing Terror glow renderer. Dynamic
  props and base entities support StartGlowing/StopGlowing. Component colour
  inputs and full-colour inputs update the same replicated colour.
- Native evidence includes the server field registration at ELF
  `0x4564cb..0x4565c7`, client registration at `0x44045b..0x440527`, and the
  range/type selection in Ghidra `FUN_0073ba30`. The native colour modulation
  in `FUN_004501b0` uses `sin(20 * curtime) * 0.3 + 0.7`. Binary constants,
  five matching server/client field names, RGB packing and seven range
  boundary cases were checked. Shared changes are guarded for Terror.
- Client property glows track network updates and use entity handles for
  removal. Active properties enter the existing render manager. Viewer use
  selection and visibility checks supply the two conditional glow modes.
  Runtime parity for selection, visibility and colour defaults still needs
  validation alongside the other scripts after building client and server.
- Exposed `info_zombie_spawn.m_szPopulation` and the ladder's
  `m_climbableNormal` through their owning datamaps. Existing backing fields
  retain their saved names. Ladder send and receive properties also use the
  original public name, so script writes notify the network layer. This
  covers population filtering in mutation1/mutation5/community1/community2/
  tankrun and ladder overrides in anv_functions.
- Melee weapons expose `m_strMapSetScriptName` from their existing bounded
  64-byte network string, including datamap capacity metadata. The normal
  melee_script_name spawn key and GetMeleeScriptName/SetMeleeScriptName methods
  use that field. RocketDude reads it to identify crowbars. The port's buffer
  representation differs from the original pooled-string field.
- Native descriptor entries at ELF `0xf500e0`, `0xf06d60`, `0xf0fc60`
  establish those names and original field types. Source checks confirm the
  spawner key/save field, matching ladder send/receive names, melee accessors
  and string capacity. Compilation and script execution on these entities
  remain pending.
- Custom integer send proxies now use matching datamap storage metadata when
  it identifies the same address and an integer/bool type. This preserves
  network change notification for `m_Collision.m_nSolidType` and
  `m_Collision.m_usSolidFlags` while using their actual byte/short widths.
  Native-width fixtures and the existing core/EntityOutputs/EMS source checks
  passed. In-game collision synchronization remains unverified.
- Exposed `m_bAllowIncapTouch` from the trigger's existing incap permission
  and `m_itemCount` from the weapon spawner's remaining inventory. The saved
  backing fields remain registered under their previous names. Original
  descriptors at ELF `0xf56660` and `0xf50e40` confirm bool and integer types.
  This covers mutation19's incap-trigger adjustments and the weapon count
  copied by l4d1/mutation1.
- A scan found 64 candidate literal property paths in official scripts.
  Nested function arguments can produce false candidates. Outstanding real
  properties include `m_ragdollType`, whose behavior still needs integration.
  The count is an inventory, not proof of execution.
- Exposed `m_iszWeaponToSpawn` from the configured `weapon_selection` string
  in CWeaponSpawn. Native descriptor ELF `0xf50d00` identifies the original
  FIELD_STRING name and external key. TankRun reads that selector to filter
  weapon spawners. The port's resolved weapon cache continues to supply
  CreateEntityByName. The original descriptor/key and source consumer paths
  were checked without compiling or executing the mode.
- Ragdoll investigation recovered the original type and survivor identity
  network entries at server ELF `0x6452e6`/`0x645374` and client ELF
  `0x5c45be`/`0x5c462c`. Native `FUN_005d4d40` passes the type to ragdoll
  creation helpers. Added the type and survivor-character fields to CCSRagdoll
  and its client receive table, using the original 4-bit and 8-bit signed
  precision. Normal Terror deaths populate them from GetRagdollType and
  GetSurvivorCharacter. Script-created corpses can receive the same properties
  through NetProps, including the writes in l4d1's fallback path.
- Source checks cover server/client pairing, initialization through normal
  deaths and signed type/character ranges. Original retirement/category
  dispatch in the client ragdoll manager still needs adaptation. The field
  integration alone does not establish complete corpse behavior or successful
  execution of the l4d1 mode. No compilation or game run was performed.
- Hardened the existing Terror ragdoll retirement lists before adapting the
  original categories. Registration removes expired handles and duplicate
  registrations from both priority lists. Changing priority moves the body
  between lists. Important bodies now honor a reduced limit even if the old
  head expired. Expired forced-retirement entries are removed before any
  body dereference.
- The stale-head failure was reproduced in a lifecycle model. Cases covered
  repeated registration, promotion/demotion, reduced/zero limits and expired
  handles. A source comparison confirmed the non-Terror path remains intact.
  Native category registration `FUN_004fdd20` also deduplicates handles before
  appending. The original category budgets and retirement policy remain
  pending, along with gameplay validation of this list correction.

## Inventory and remaining scope

porting/tools/audit_l4d2_vscript_document.py extracts650 tabular signatures from
attachment af42283d-6f29-4c01-8c08-4bd801bacd9f, with document hash/line and
source binding-name candidates. Results: porting/logs/l4d2_vscript_document_inventory.json.
All entries stay behavior-pending. Name matches do not establish active server
binding, owner, inheritance, signature, null/return semantics or implementation.
Narrative hooks, overload continuations, constants and bootstrap need separate
review.456 signatures currently have no name candidate; this is not proof that
456 APIs are missing (standard-library methods may be provided by the VM).

Required remaining groups: NetProps sendtable/datamap access, full response
rules integration, entity/animation/combat/player/weapon methods and hooks, full NAV area/
ladder interface, full persistence parity, math value types/constants, Director/
mutation/EMS hooks and lifecycle, utilities and Squirrel library/version parity.
Do not replace missing functions with no-op bindings or claim full preservation.

## Actual changes this pass

Existing owner game/server/vscript_server.cpp, guarded for TERROR:

- TraceLine(table): native ELF b38620 default mask33579137 and output keys
  recovered. Reads start/end/mask/ignore, writes fraction/hit/pos and conditional
  enthit/startsolid; reused optional result slots retain original stale-key
  behavior. Non-Terror retains original three-argument SDK signature.
- AddThinkToEnt: CBaseEntity ScriptThink context at configured interval; null
  stops that context. GetInvTable fills slot0..slot5 and Held from real state.
- PickupObject routes to CTerrorPlayer; complete arbitrary model carry still
  has existing limitations. FireGameEvent invokes script callbacks only.
- GetPhysVelocity/GetPhysAngularVelocity/GetFriction, ClientPrint,
  GetListenServerHost and GetFrameCount query actual entity/engine state.
- Convars.SetValue supports bool/int/float/string; GetClientConvarValue uses
  client userinfo interface. Exact native allowlist/flags/reversion still open.
- EntityOutputs singleton: all six documented methods operate on real output
  action lists. Native descriptors/GetOutputTable b4ad90 inspected. Removal
  helper62bcd0 matches target only for empty input; otherwise all three strings.

CBaseEntityOutput::RemoveEventAction in cbase.cpp has a Terror-only unlink fix.
Original predecessor pointer never advanced and head removal discarded the
remaining chain. Caller still owns deletion, including DisconnectOutputFromScript.
Non-Terror retains original source. No new production header/file pair.

- ResponseCriteria singleton: GetValue/GetTable/HasCriterion gather actual
  entity criteria; native b34a20/b35370/b34970 handlers inspected. GetValue
  retains original64-byte copied-string limit and empty missing result.

## Read-only checks passed

check_vscript_document_core_source.py checks native trace mask/key operands and
actual source trace/think/inventory/event/Convars paths.
check_vscript_entity_outputs_source.py checks six native descriptors, table
fields, live action editing, native empty-input matching and unlink ownership.
Existing check_terror_round_publishers_and_navscript.py and
check_retail_script_template_source.py also pass.

Static checks do not establish compilation, script execution, networking or
runtime mod compatibility. Full reference remains unfinished and unverified.

## EMS and persistence continuation (2026-11-02)

The broader preservation goal is active. This is partial integration, not a
claim that all mutations/game modes or the reference API are complete.

Fixed the reported server compile blocker: unavailable V_strchr replaced with
V_strstr from this branch's strtools. No build was run.

Read-only decoding of installed scriptedmode.nuc confirms ScriptMode_Init
requires ClearGameEventCallbacks and AddToScriptHelp. Both were absent in the
active server bootstrap. Added callback-table reset and scripthelp_ registration
through the VM's existing RegisterFunctionDocumentation/GetFunctionSignature
(developer documentation gate retained). The shipped Update/slowpoll/stage
helpers remain authoritative; no invented ScriptMode_Update entrypoint.

Restored server HUDSetLayout/HUDPlace/HUDManageTimers/HUDReadTimer in the existing
vscript_server.cpp owner, using the replicated TerrorGameRules fields and existing
client HUD. Layout references survive the binding call; UpdateHUDTable evaluates
PreCallback/datafunc/PostCallback. A serial guards replacement during callbacks.
Cleanup now occurs in challenge EndScript and before DestroyVM. Timer SET only
changes the stored value; STOP freezes/clamps current value; countdown can run
negative until display rules clamp it. Missing slots hide; repeated slots warn.

Native evidence: ELF b33750 -> 8f7310 (layout), b336f0 -> 8f5dc0 (placement),
b337b0 -> 8f5ef0 -> 4f7a80 (timers), b33780 -> 8f6050 (read). Ghidra addresses
are ELF+10000. Field parsing/updates: Ghidra9060d0/906e20. Native decompilation
misidentifies network-state notification calls as noreturn; timer write paths
were checked in disassembly rather than treating those truncated blocks as code.
HUD source recovered from the legacy snapshot was adapted to the current VM's
reference helpers (ReferenceScope is unavailable here). No new production files.

The preceding persistence pass adds SaveTable/RestoreTable/ClearSavedTables via
Director-owned KeyValues snapshots, without retaining old VM objects. Save
replaces the named snapshot; Restore fills without clearing the destination,
then consumes the snapshot. Primitive key/value conversions were checked against
native dispatch tables cd3860/cd38e0. Snapshots survive Director reset, and the
Director destructor frees them. Empty names are rejected to avoid selecting the
KeyValues root; recursive nesting is capped at64 (explicit safety deviations).
StringToFile/FileToString use ems/ beneath DEFAULT_WRITE_PATH and the original
16KiB read boundary. Cross-map/savegame/file round trips remain unverified.

check_ems_bootstrap_source.py and check_vscript_persistence_source.py pass,
as do the existing core VScript and retail script-template audits. These are
source/native checks, not a compiler, Squirrel parser/VM or gameplay run.
Remaining EMS work includes full API/hook coverage, exact update cadence,
entity-group/stage behavior, savegame layout restoration and end-to-end mutation
validation. Inventory name matches never establish behavioral preservation.

## Startup console / chat / pickup fixes (2026-11-02)

Reference: user attachment71ef7ff1-8658-483c-9ef8-c6e5b403e4bd.
- Client VM was running server mapspawn.nuc, whose line33 requires Director.
  TERROR client no longer runs server mapspawn; non-Terror path is preserved.
  Server still binds Director/NavMesh before mapspawn and retains map fixes.
- VSquirrel_OnCreateScope searches delegates using `name in outer`. Clearing
  only the map's ChallengeScript slot exposed a plain inactive placeholder in
  DirectorScript/root; incrementing __vrefs then failed. Challenge VM ownership
  now uses private __TerrorChallengeScope, while original public aliases point
  at that managed object. No global Squirrel VM change for other games.
- Added real HasPlayerControlledZombies binding to the TerrorGameRules query;
  installed anv_mapfixes.nuc line95 calls this function. No no-op substituted.
- General chat prompt uses L4D_Chat_Prompt_General (29 localized main resource
  files); base prompt avoids missing chat_say FindSafe. Opening chat explicitly
  enables/focuses its TextEntry, including after the Terror popup is raised.
  Existing Enter/Escape and quoted ServerCmd send paths remain.
- Terror bot names now use the server's actual names rather than CS fake-name
  localization. Original non-Terror localization remains behind #else.
- Terror weapon Deploy cancels stale BaseCombatWeapon_HideThink on success;
  CWeaponCSBase::DefaultDeploy bypasses the cancellation in the normal base.
- Additional confirmed viewmodel cause: port player HandleAnimEvent used body
  AE_HIDE_WEAPON/SHOW to change active first-person visibility. Native event
  registration ELF43ce22 sets AE_HIDE_WEAPON=56, and Terror handler9cde30
  (Ghidra9dde30) returns immediately on56. Restored that ignore; SHOW now follows
  the inherited event path. Original registration and handler checked directly.

check_vscript_startup_chat_pickup_source.py passes: supplied failure paths,
private scope bookkeeping/public aliases, real mode query, chat edit/send path,
29 tokens inside Tokens blocks, native AE_HIDE registration/ignore and deferred
holster cancellation. EMS/core VScript/NAV publisher/template/carryable source
checks also pass. No compilation, Squirrel VM or game run. Other missing API
families, exact original VM/lifecycle/mode behavior and full mod parity remain
unfinished. Missing NAV/assets and malformed mission files in the log are
separate content problems; this pass does not claim to fix those by API changes.


## Complete mounted script inventory (2026-11-11)

`porting/tools/audit_l4d2_script_corpus.py` now reads the installed base, DLC1,
DLC2, DLC3 and update VPK trees and loose scripts in mount precedence. It checks
CRC32 and payload length for every packed script before ICE decoding, compares
both playable and staging copies, and records per-file hashes, provenance,
include locations and script-method name candidates. It does not change assets.
Report: `porting/logs/l4d2_script_corpus.json`.

Results on this installation: 314 effective official packed scripts, all deployed
and staged byte-for-byte, plus 45 loose local NUTs. All 359 decoded texts have no
embedded NUL. Official scripts contain 81 include calls; all literal targets are
present. Four official includes calculate filenames at runtime (scriptedmode and
sm_spawn); one additional dynamic include is in the loose VSLib EasyLogic script.
These dynamic paths still require the corresponding game-mode/map execution.

The audit distinguishes comments, ordinary/verbatim string literals and dynamic
concatenation. Commented cash_resource includes and the `entitygroups/` prefix in
sm_spawn are not reported as missing scripts. Focused extraction checks passed
for comments, URLs, quoted script-looking text, line numbers, verbatim paths,
concatenation and singleton methods.

Two missing literal dependencies belong to loose local test mods:
- fortestingmods/director_base_addon.nut:1 -> return_by_death
- fortestingmods/roullete.nut:1 -> Dealer

Descriptor-name checks for Director, NavMesh, Entities, NetProps, Convars,
EntityOutputs and ResponseCriteria find no missing direct official singleton
method names. The loose directormode.nut also calls Director.ForcePanicEvent,
which is not registered in the current Director descriptor. These are recorded,
not hidden with dummy includes or no-op functions. A name match does not establish
signature, inheritance, activation or behavioral compatibility.

No C++ compilation or game launch was performed for this pass. This is an
integrity/dependency audit, not a successful execution result for each file.
The earlier standalone VM syntax pass was not repeatable because VM creation
outside the engine failed; it must not be presented as stable runtime coverage.
Original category-based ragdoll retirement, complete entity-method coverage and
end-to-end map/mutation execution remain open under the active restoration goal.


### Native entity/player bindings restored after corpus review

The broader entity-call scan found real absent bindings despite the successful
singleton-name check. Restored twelve names in existing owners:
CBaseEntity: IsPlayer, Kill, TakeDamage, GetOwnerEntity, SetFriction, SetGravity,
OverrideFriction, SetContext, SetContextNum. CTerrorPlayer: ReviveFromIncap,
IsDying, IsDead. All common source edits are Terror-only. No NUC was changed.

ReviveFromIncap maps directly to OnRevived, as the original player descriptor
records; it is used by rocketdude/rd_damage_controll, rd_events and rd_meds.
IsDying/IsDead compare LIFE_DYING/LIFE_DEAD, matching native Ghidra7ad070/7ad090.
Kill calls InputKill, matching Ghidra6008f0. TakeDamage resolves the attacker
handle, falls back to self, builds CTakeDamageInfo and takes real damage, as in
Ghidra613660. GetOwnerEntity exposes the existing real script owner handle.

SetContext uses the existing AddContext operator machinery and converts relative
duration to absolute expiry; negative duration maps to zero (permanent).
The Ghidra61b760 decompile hides this arithmetic. Actual ELF60b760..60b7a3
explicitly adds gpGlobals.curtime for nonnegative duration and zeroes negative
values. Numeric contexts use native `%f` format (Ghidra d53fa7) and the same expiry
path. Official response_rules and response_testbed call SetContext.

OverrideFriction activates this branch's existing saved-friction field, datamap,
revert think and replacement/cancellation logic for Terror, rather than adding a
second timer. Its original descriptor specifies duration then value. Other games
retain their prior ENABLE_FRICTION_OVERRIDE guards.

Twelve original descriptor names and backing source paths checked. Existing
core VScript, EntityOutputs/ResponseCriteria and startup/chat/pickup source
checks passed. No C++ compilation or gameplay/script execution proof.


## Five references and community compatibility trial (2026-11-11)

The supplied new references were inventoried with attachment hashes and line
numbers in logs/vscript_five_game_reference_inventory.json: L4D2 650 tabular
signatures, CS:GO 221, TF2 1040, Portal2 339, Reactive Drop 624. These counts
include script/VM helpers and overload entries, not only native engine methods.
Unmatched names are review candidates, not a missing-function total. Fixed the
inventory parser to recognize quoted DEFINE_SCRIPTFUNC_NAMED names and preserve
strings while ignoring comments. Registration names alone still do not establish
owner, signature, preprocessing, inheritance, callback or behavioral coverage.

Per current user scope, audit_l4d2_script_corpus.py defaults to Valve VPK content
only; loose local mods require explicit --include-loose. The regenerated official
corpus report contains 314 scripts, no deployment mismatches, no missing literal
includes and no direct singleton binding-name gaps. Earlier local-mod findings
are excluded from the active Valve compatibility scope.

Community trial uses the already downloaded, unchanged Workshop Auto Bunnyhop
VPK (1909068000, author Sw1ft). Its Steam author page and VPK contents were read;
SHA256 and original path are recorded in logs/community_vscript_trial.json.
An isolated game/left4dead3_vscript_audit profile mounts that exact VPK, the
playable assets and retail Valve VPK layers. It does not mount original user
addon directories or loose retail mod scripts. No Steam account action occurred.

Confirmed source dependencies restored:
- CBaseEntity.GetEntityIndex -> existing entindex; original native descriptor
  explicitly exposes that alias.
- SendToServerConsole -> server command queue with a terminating newline.
  Native registration xref actual ELF b3cbe1/b3cbeb selects b32a50
  (Ghidra b42a50), which formats using literal %s\n at actual c4895e.
  Terror no longer routes those script commands through CS whitelistcmd;
  non-Terror retains its previous branch. Existing SendToConsoleServer retained.
- TerrorPlayerResource.m_listenServerHost: real replicated byte/bool array,
  matching original send registration actual 9e3fbd..9e4033 (offset3172,
  stride1, count33, one-bit unsigned) and client registration7fa69a..7fa6b1.
  This port uses its configured MAX_PLAYERS capacity on both sides. Values come
  from the actual listen-server player, with false on dedicated/disconnect/init;
  this is an adaptation to the port, not a verified original update cadence.

Added TraceHull(table) as a TF2/SDK extension, using Valve's authoritative
src/game/server/vscript_server.cpp (Script_TraceHull / TraceToScriptVM).
Required vectors: start, end, hullmin, hullmax. Optional mask/ignore. Uses real
UTIL_TraceHull and the same fourteen SDK result keys, including collision plane,
surface and solid flags. Optional result slots preserve SDK reused-table behavior.
Vector reads validate types and release VM values. Existing L4D2 TraceLine is
unchanged. IsDedicatedServer queries the real engine state.
Primary source: https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/vscript_server.cpp

Validation: core VScript and startup/chat/pickup checks passed; focused source
checks cover the SDK hull input/result contract, actual trace invocation,
Terror/CS command branches, paired host send/recv arrays and disconnected reset.
No C++ compilation. No claim of executing these new bindings.

Runtime limitation: Windows GUI helper initialization failed with kernel asset
path error (os error3). The existing game was nevertheless launched against the
isolated profile. The recorded bounded trial exited with -1073741819
(0xC0000005) before any audit script marker/map log. It printed only the breakpad
handler line; neither faulting module nor cause is established. This does not
prove VPK load, script execution or mod compatibility. Existing server.dll lacks
GetEntityIndex/IsDead/IsDying/SendToServerConsole/ReviveFromIncap names, so these
source fixes are not present in the tested executable build. Source integration,
a clean startup and end-to-end mod trials remain open under the active goal.


## Native animation and global effects APIs (2026-11-11 continuation)

Restored seventeen CBaseAnimating script bindings, all present in the original
class descriptor: FindBodygroupByName, GetAttachmentBone, GetBodygroup,
GetBodygroupName, GetBodygroupPartName, GetBoneOrigin, GetModelScale, GetSequence,
GetSequenceActivityName, GetSequenceDuration, GetSequenceName, LookupActivity,
LookupBone, LookupSequence, ResetSequence, SetModelScale, SetSequence.
Common code remains guarded by TERROR. Existing methods perform the real work.

Adapters preserve public argument counts across branch differences: original
SetModelScale has two arguments whereas this branch has a third model-scale-type
argument with a default; LookupSequence has overloaded C++ signatures. Explicit
wrappers bind two scale arguments and one lookup string. Sequence duration calls
the real per-model sequence-duration query (native Ghidra5e1ca0).
GetBoneOrigin calls GetBonePosition, as native5e1e40/5e1d80 do; this branch uses
static vector storage so its existing script binding can copy the result after
the C++ call. Invalid bone/model returns initialized zero rather than the native
wrapper's undefined output. GetAttachmentBone retains existing one-based indices.

GetBoneAngles is intentionally still absent: native returns QAngle (descriptor
return type0x28), while this checkout's ScriptDeducer/ScriptVariant and Squirrel
math registration do not support QAngle. No Vector alias or dummy return was
introduced. The real VM math type remains required for GetBoneAngles, EyeAngles,
SnapEyeAngles, Get/SetLocalAngles and other original QAngle APIs. No unsupported
QAngle native binding remains in these edits.

Global effects restored in the existing server VScript owner:
- ScreenFade: native registration actual b40e3b selects b34180 (Ghidrab44180).
  It converts RGBA components to bytes; a resolved entity gets UTIL_ScreenFade,
  and null/invalid handle gets UTIL_ScreenFadeAll, matching native fallback.
- ScreenShake: registration actual b40ca7 selects b33090 (Ghidrab43090), forwarding
  center, amplitude, frequency, duration, radius, command and airborne flag to
  the actual engine utility.
- EmitSoundOnClient: actual b3d95d registration selects b34b00
  (Ghidrab44b00). Requires a player, uses a single-user recipient filter and the
  entity index. SDK Script_EmitSoundOnClient provides matching primary source.

Seventeen native descriptor names, Terror guards, wrapper signatures and vector
return lifetime checked. Three global backing paths checked against native
handlers and SDK. Existing core VScript, EntityOutputs/ResponseCriteria and
startup/chat/pickup source checks pass. Compilation, actual Squirrel execution
and in-game effect/model behavior remain unverified; no additional startup
trial was run against the unchanged older DLLs.


## QAngle native type and orientation bindings (2026-11-11)

Added a distinct Terror-only FIELD_QANGLE after existing extended field IDs,
keeping ScriptVariant_t's union pointer layout. Includes typed constructors,
assignment/conversion, owning copies, release and native return-copy support.
The template return copier preserves the previous Vector path for non-Terror.
QAngle remains distinct from Vector in both native marshalling and Squirrel.

The Squirrel backend registers a real QAngle class: constructor with up to three
numeric components, mutable x/y/z, clone, typeof/string/iteration, angle addition
and subtraction, numeric scaling, Pitch/Yaw/Roll, Forward/Left/Up and ToKVString.
Direction methods call the actual AngleVectors in linked mathlib; MathLib_Init
is idempotently called before use. Left returns the right basis vector per the
supplied L4D2 reference's documented compatibility quirk; native VM binary
verification of that quirk and actual execution are still pending. ToQuat is
not a dummy implementation: it remains absent until Quaternion is integrated.

Native class handles are cached independently of mutable root aliases. Native
arguments, returns, table values and spawn-table QAngle values are handled with
actual ownership and typed userdata. External-entity helpers reject math objects,
including derived math classes, before casting to InstanceContext_t. Eighteen
existing Vector userdata reads now require its own typetag under Terror, so mixed
Vector/QAngle operations fail rather than treating one type as the other.

Persistence writes a new kind3 three-float QAngle payload, keyed by a stable
native class name. Modern save version is4 and reads prior version3. The older
VM backend has a separate version5 while accepting its previous version2.
Native class roots remain available after loading a prior save. Both read/write
paths handle math payloads and hooks; these are source checks, not a successful
round trip. Existing saves or callbacks have not been exercised with new DLLs.

Recovered native GetBoneAngles, GetLocalAngles, SetLocalAngles,
GetLocalAngularVelocity, EyeAngles and SnapEyeAngles. Corrected Terror GetAngles
and GetAttachmentAngles to return QAngle instead of the SDK port's Vector.
Native original descriptors and GetBoneAngles5e1e80/GetBonePosition5e1d80 were
inspected. Overload adapters return references with storage alive until the
binding copies them; native engine methods provide the actual camera/orientation
behavior. Common Source files preserve non-Terror paths.

Primary math source inspected:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/mathlib/mathlib_base.cpp
The Reactive Drop public IVScript header was also checked and does not contain
QAngle support to import directly.

Checks passed: selected Windows Terror/non-Terror preprocessor branches have
balanced delimiters; no Terror math field/tag/helper leaks into non-Terror;
paired version/payload paths, typed ownership, cached classes, native method
names and seven class methods are present. Existing core VScript,
EntityOutputs/ResponseCriteria and startup/chat/pickup source checks passed.
Document inventory now recognizes SQRegFunction registration arrays as name
candidates; absence counts still do not prove a missing API count.

Real VM fixture prepared, NOT RUN:
game/left4dead3_vscript_audit/scripts/vscripts/audit_qangle.nut
It tests construction, components, cloning, arithmetic, basis directions,
serialization text, invalid/mixed types, safe rejection as an entity, native
orientation round trips and a post-save/load callback. The existing game binaries
predate these edits. No C++ compiler was invoked and no execution/compatibility
claim is made. Quaternion/ToQuat and Vector2D/Vector4D are still pending.

## Quaternion and retail math verification (2026-11-11)

This section supersedes the preceding Quaternion/ToQuat pending status and
constructor restrictions. Implemented a distinct Quaternion Squirrel class,
QAngle.ToQuat, Quaternion.ToQAngle and SetPitchYawRoll using engine mathlib.
Quaternion uses the existing FIELD_QUATERNION field ID, its own private typetag,
typed native marshalling, owned copies/releases and cached native class handle.
Math objects and their derived classes remain excluded from entity casts.

Inspected the installed original L4D2 bin/vscript.dll read-only. Its 15
Quaternion and 17 QAngle registration entries match source method names,
argument counts and masks. The additional _cloned hooks make independent copies.
Binary hash, callback addresses and registration metadata are recorded in
porting/logs/retail_math_registration_audit.json. These are metadata checks,
not execution of either VM.

Native callbacks resolve differences from the supplied documentation:
- Quaternion.Norm (0x10004310) normalizes in place and returns the previous
  length as a float, rather than returning a Quaternion.
- Invert (0x10004740, helper 0x10040080) creates a new inverse. Its zero input
  stays zero; the source avoids mathlib's Debug-only nonzero assertion.
- QAngle/Quaternion constructors consume up to three/four numeric components;
  nonnumeric components become zero and excess arguments are ignored. Only
  the no-argument Quaternion constructor defaults w to one.
- QAngle.Left (0x10002a20) passes its result to AngleVectors' right output,
  confirming the compatibility quirk previously documented but unverified.

Save payload kind4 stores all four Quaternion components and a typed release
hook. Modern save version6 accepts previous versions3/4; legacy backend
version7 accepts2/5. Existing QAngle kind3 and external instance kinds remain
unchanged. Both cached math constructors can be recovered when reading older
root tables. Actual save/load round trips remain unverified.

Prepared audit_quaternion.nut in the isolated audit game profile. It covers
construction, independent cloning, components, arithmetic, previous-length
normalization, inverse, mixed types, entity rejection, angle conversion and a
post-save/load callback. Updated audit_qangle.nut for native constructor
fallbacks. Neither fixture has run against updated modules.

Checks passed: selected Windows Terror/non-Terror branches, delimiter balance,
no Terror math-type leakage, paired persistence paths, retail registration
metadata, and existing core/EntityOutputs/startup source checks. No compilation
or new game launch. Vector2D/Vector4D and remaining API behavior are still
pending; Workshop compatibility is not established by these source checks.

## Workshop corpus and entity APIs (2026-11-12)

The user's Workshop item3731722570 (Grab and carry incapacitated survivors!)
was obtained from its public Steam CDN URL. The 38653-byte VPK exactly matches
the installed copy, SHA256
52240ca448080031c6a0450fa2915739218a21b6cc030f09f6be35aea02574f7.
All three scripts pass archive CRC/length verification. Its literal include
chain resolves within the archive. Review evidence is in
porting/logs/workshop_3731722570_review.json. The Workshop original was neither
modified nor published. Carrying/throwing, callbacks and interactions remain
unverified at runtime.

The mod intentionally delays attacks and clears attack/use buttons while
carrying, then blocks attacks for post_release_fire_block_seconds (default2).
That script behavior must not be misreported as an engine input defect. Its
_PlayCarryAnim caches sequence names but deliberately does not force sequences;
actual movement still depends on the player's animation state.

Read-only inventory of171 installed VPKs found97 archives with991 VScript files;
this is static coverage, not97 working mods. A separate public Steam catalog
contains5010 unique app550 Scripts-tag candidates. The tag also includes weapon
data and other non-VScript content. New public VPK downloads and HTTP-range
inspection are stored under porting/references/workshop, separate from installed
addons. The resumable range auditor checks script lengths/CRCs, retains script
bytes by hash and records errors, content identity and source API candidates.
Every report explicitly keeps runtime_compatibility=not_verified. Metadata counts
must never be presented as5000 executable or compatible mods.

Exposed six original CBaseEntity methods under TERROR using existing engine
methods: GetLocalOrigin, SetLocalOrigin, GetLocalVelocity, GetBaseVelocity,
ApplyAbsVelocityImpulse and ApplyLocalAngularVelocityImpulse. Native descriptors
appear in CBaseEntity.decompiled.cpp; impulse targets are Ghidra0040faa0 and
0040fbc0 (ELF003ffaa0/003ffbc0). Existing Source methods preserve VPhysics
AddVelocity and nonphysics velocity addition, including the existing angular
impulse-to-QAngle axis permutation. The static installed corpus uses absolute
impulses in24 addons and angular impulses in10; this motivated exposing real
methods rather than replacing individual mod scripts.

Restored GetContext through ScriptVariant_t. Original descriptor returns a
variant; handler Ghidra0060d420 (ELF005fd420) returns null for missing names,
pooled text for nonnumeric values and a numeric variant otherwise. Numeric
helper Ghidra005b50e0 (ELF005a50e0) accepts a nonzero strtod prefix or a string
consisting only of zeros/dots (including empty text). Accordingly "12text"
becomes12, "-0" remains text and ".." becomes zero. The inspected comparison
constant is exactly0.0. The port uses its existing float variant for Squirrel
numeric output; no new public variant layout was introduced. Lookup retains the
native FindContextByName lifetime semantics; it does not invent eager expiry.

Restored seven-argument TakeDamageEx. Native descriptor is handles/handles/
handles/Vector/Vector/float/int, return void; target Ghidra00613710
(ELF00603710). The handler resolves all three nullable handles and calls the
real CTakeDamageInfo constructor and TakeDamage. Null handles remain null,
matching native assembly and Valve SDK ScriptTakeDamageEx; the simple TakeDamage
self-attribution fallback is not applied to this different API.

Primary source checked:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/baseentity.cpp
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/baseentity_shared.cpp

Prepared, not executed: audit_entity_impulses.nut and
audit_entity_context_damage.nut in the isolated VScript audit profile. They
exercise local coordinates, additive velocity/angular impulses, typed context
values and actual damage on disposable info_target probes. Compilation and
updated-module execution remain pending under the user's no-compilation rule.

## Timed fall suppression and script query (2026-11-12)

Restored IsSuppressingFallingDamage as a pure query of deadline > curtime.
The native descriptor uses the internal name SuppressFallingDamage but exposes
IsSuppressingFallingDamage and returns bool; callback ELF009d4150 reads a float
deadline at retail offset16392. It is not the port's former void setter.

Both actual map input descriptors are FIELD_FLOAT (ELF external-name records
00f51dd0/00f51e10, callbacks009853d0/00985420). Their handlers set curtime plus
the positive duration, or the original ten-second default for nonpositive values.
IgnoreFallDamage sets the consume-on-impact flag; WithoutReset clears that flag.
Native damage filter ELF009c86f0 rejects a fall hit while the deadline is active,
clearing that deadline only in consume mode. Native movement ELF006e6ac9 tests
the deadline after submitting fall damage before playing Player.FallDamage.
These observations came from original ELF disassembly, including a complete
search of deadline/flag references; the constant's native float value is10.0.

The port now uses a deadline and a separate consume flag instead of its permanent
boolean, routes fall eligibility through the real damage path and guards the
movement sound using the post-damage query. Both values initialize on construction
and spawn, participate in saved datamap state and transfer in human/bot takeover
snapshots. Common movehelper changes are TERROR-only. The old port-only
SuppressFallingDamage script extension remains available using the same bounded
ten-second/one-impact policy. Removed its artificial call from OnLungeStart:
native Hunter lunge start does not write either map suppression field.

Evidence and pending runtime cases:
porting/logs/fall_damage_suppression_native_audit.json.
Source checks and existing VScript/injury specification checks pass. No compiler
was invoked. Duration expiry, actual falls, landing sound, save/load and takeover
still require execution with updated modules.

GetEntityHandle remains pending: the user's reference explicitly describes an
opaque C++ EHANDLE, distinct from normal script handles, used by
CPointScriptUseTarget. Native descriptor type0x1e and getter00618b00 were inspected.
No replacement returning an entity index or ordinary script handle was added;
those would change the requested native behavior.

Also exposed the existing native-backed TryGetPathableLocationWithin method.
Original descriptor returns Vector with one float argument and selects
Ghidra009b8fb0 (ELF009a8fb0). Its implementation matches five random active-area
samples, survivor-team path search using the supplied path-length limit, closest
reachable fallback, and the furthest resulting center in horizontal distance.
Missing navigation data returns the zero vector. Corrected the initial range
comparison to reject NaN as the original ordered comparison does. No guessed
location or map-specific fallback was introduced. Actual map navigation results
remain unverified with new modules.

## Native weapon script class (2026-11-12)

CTerrorWeapon had no script descriptor in this checkout, so real weapon handles
inherited only the animating entity interface. Added the server-only descriptor
with its original CBaseAnimating parent (native FUN_005e8070), rather than
referencing unregistered CWeaponCSBase/CBaseCombatWeapon descriptors. All weapon
families inherit the native weapon interface while retaining entity methods.
No client descriptor or common CS weapon source was changed.

Restored ten original registrations: Clip1/Clip2, GetMaxClip1/GetMaxClip2,
GetDefaultClip1/GetDefaultClip2, GiveDefaultAmmo, Reload, SetClip1/SetClip2.
Native names, return types and argument counts were checked against
CTerrorWeapon.decompiled.cpp. Clip setters use network-var assignment and do not
clamp, matching ELF00565e30/00565de0 and preserving negative/no-clip sentinels and
explicit over-capacity assignments. Max/default values call real virtual weapon
data accessors, including CTerrorGun overrides. GiveDefaultAmmo retains the
original clips-versus-ammo-count paths, matching native ELF003f5cc0. Reload uses
the existing virtual method, including actual gun/shotgun/launcher overrides.

Primary SDK descriptor inspected:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/basecombatweapon.cpp
The SDK's member-function binder accepts inherited/virtual methods directly;
no fake reload-success wrapper or fixed ammunition table was introduced.

Evidence: porting/logs/weapon_vscript_native_audit.json. Prepared, not run:
game/left4dead3_vscript_audit/scripts/vscripts/audit_weapon_api.nut. It uses a
disposable unowned pistol to check inherited entity methods, typed clip queries,
networked writes, sentinels/over-capacity values, authored defaults and virtual
reload rejection without an owner. No C++ compilation or execution against
updated game modules has occurred.

## Survivor scene API inheritance (2026-11-12)

Restored CBaseFlex.PlayScene(string, float), using the already implemented
ScriptPlayScene wrapper. Original descriptor selects Ghidra006239d0
(ELF006139d0), return float, parameters string/float. Native disassembly passes
actor, scene, null scene handle, the supplied delay and zero/default optional
scene flags to InstancedScriptedScene. The existing port wrapper and the Valve
SDK source match; no replacement scene simulation was introduced.

The SDK player descriptor previously inherited CBaseAnimating directly, hiding
all CBaseFlex methods from survivor script handles. Under TERROR it now inherits
CBaseFlex, making GetCurrentScene/GetSceneByIndex/PlayScene reachable while
retaining the existing CBasePlayer descriptor and its IsNoclipping method. The
non-Terror descriptor retains its former parent. Original CTerrorPlayer descriptor
directly selects CBaseFlex via FUN_00628c70; the SDK's retained player layer now
forwards the same scene/flex interface rather than skipping it.

Primary source inspected:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/baseflex.cpp
Native registration/handler and actual descriptor ancestry were inspected.
Actual VCD playback, facial expressions and survivor dialogue interactions remain
unverified until updated modules can run. No compilation was performed.

Restored Vector.Scale under TERROR. The installed original vscript.dll's native
registration table uses callback0x10005830 for both Scale and _mul, with the same
two-argument check and no type mask. The port now registers Scale to the existing
VectorScale callback, which creates an independently owned scaled vector without
mutating its source. No new arithmetic implementation was needed. Prepared
audit_vector_scale.nut verifies independent ownership, signs/zero and operator
equivalence; it has not run against updated modules. Raw Workshop audit records
retain the worker's initial name-candidate snapshot; summarize_workshop_coverage.py
refreshes current candidates without redownloading or executing addons.

## Trigger script interface and rotation globals (2026-11-12)

Restored the TERROR-only CBaseTrigger descriptor with original CBaseEntity parent
(native FUN_00613600). Enable/Disable invoke the existing virtual trigger methods,
including VPhysics collision changes, solid flags and touch reconciliation.
IsTouching resolves the actual script entity and uses m_hTouchingEntities; it does
not substitute a geometric overlap test. Native descriptor FUN_00b21390 exposes
void/void/bool with zero/zero/one arguments. Its Script_IsTouching callback
Ghidra00b1e1f0 (ELF00b0e1f0) forwards even null handles to the actual touch query.
Both header and source additions preserve the non-Terror branch.

Restored RotatePosition and RotateOrientation now that the VM has a real QAngle
type. Original global registration ELF00b3d65b selects RotatePosition callback
00b32ce0, returning Vector from Vector/QAngle/Vector; registration00b3d76f selects
RotateOrientation00b32dd0, returning QAngle from two QAngles. Native handlers and
the Valve SDK vscript_server.cpp implementation agree:
- RotatePosition builds the origin/angle matrix but applies only its3x3 rotation
  to the input; the accepted origin does not translate or pivot the result.
- RotateOrientation multiplies firstMatrix by secondMatrix, then extracts angles.
The port preserves those details rather than applying an assumed mathematical
correction. Return storage stays alive through the native binding's owned copy.

Primary source inspected:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/triggers.cpp
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/vscript_server.cpp

Prepared audit_rotation_api.nut tests a known rotation, the origin quirk,
noncommutative orientation composition, untouched inputs and rejection of a
Vector where a QAngle is required. This fixture has not run. Trigger collision,
touch output timing and real script invocation still need updated-module testing.
No compilation or mod execution is claimed.

Current-source Workshop coverage also scans retained payloads for bare/root
calls matching documented globals. Its token scanner skips comments, strings,
ordinary function declarations, member calls and control keywords. Decoded NUC
payloads use the existing ICE decoder; archive/blob hashes must match before
analysis. Bare calls may still resolve to local or script-scope functions that
shadow native names, so the output labels these as candidates for review and
never as proven missing or working APIs. The scan reuses retained script bytes
and installed archives without downloading or executing mods again.


## Entity/model/sound globals and resumable Workshop audit (2026-11-13)

Restored ten TERROR-only globals: EntIndexToHScript, PrecacheSound,
IsSoundPrecached, IsModelPrecached, GetModelIndex, EmitSoundOn, StopSoundOn,
EmitAmbientSoundOn, StopAmbientSoundOn and SetFakeClientConVarValue.
Native registration/callback addresses and return field types are retained in
porting/logs/global_entity_sound_native_registration.json (ELF addresses;
Ghidra display addresses add0x10000).

The original entity-index handler uses edicts, rejects world/index0, negative
indices and out-of-range slots, and returns the actual entity script instance.
The port uses MAX_EDICTS rather than a guessed player-index bound. Model and
sound queries call the actual engine interfaces; entity emit/stop calls use the
existing entity sound implementation. Ambient emit retains the native flags
CHANGE_VOL|CHANGE_PITCH|SHOULDPAUSE (131), while ambient stop uses STOP (4).
SetFakeClientConVarValue resolves a real player entity and requires IsFakeClient
and an edict before calling the engine; IsBot alone is insufficient.

The original global PrecacheSound returns void and explicitly preloads a raw
sample. Native callback ELF00b32e50 reaches the raw precache implementation
ELF004a2f10, including Direct/Late warnings without the CS:GO Debug late-precache
assertion. Its helper lives in SoundEmitterSystem.cpp, where the existing direct
precache flag is owned. The campaign-wide lazy precache policy remains separate.
The newer SDK boolean return was deliberately not substituted for L4D2's void.
Entity.PrecacheScriptSound already exists and was not duplicated.

Primary comparison source:
https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/vscript_server.cpp

Prepared audit_entity_sound_api.nut for an updated-module isolated-profile
entity-index/precache/query/dispatch test using caller-supplied real assets.
It has NOT run. Immediate emit/stop does not verify audible playback, and null
fake-client dispatch does not verify real bot convar changes. Three existing
source/native regression checks passed; none compiles C++ or runs Squirrel.
The650-signature reference inventory now has210 entries without a source-name
candidate; that is not a count of proven missing or working implementations.

Workshop catalog contains9018 unique candidate IDs. Latest saved range summary:
5010 attempted IDs,2409 archives with CRC-checked scripts,11918 script files,
1036 retrieval/audit errors, runtime_verified=0. Many errors are retained DNS
failures from the older run. A new attempt recovered several IDs but stopped on
a read timeout. These numbers do not establish5000 compatible VScript mods.

The range auditor now retries retained transient failures/version changes,
archives previous per-ID records, replaces rather than adds aggregate counters,
and cancels queued work on network failure while draining and retaining already
running workers. Fixed legacy non-UTF8 filename hashing with surrogateescape.
An isolated, mocked-network exercise verified transient/version retry, CRC-error
exclusion, in-flight retention, cancellation, history and deduplicated resume.
No VPK was installed/executed by that exercise. Existing mod3731722570 report
remains static-only: its3 scripts match the installed archive, and its configured
post-release attack suppression must be distinguished from engine input bugs.


## Effective difficulty globals (2026-11-13)

Restored GetDifficulty and GetDifficultyString under TERROR. The original
GetDifficulty registration ELF00b41b27 selects callback00b33030, which jumps to
the effective cached difficulty getter0050f350 (initial value1). The string
registration00b41b8f selects00b33040, which reads that same effective difficulty
and calls0050f1c0. Native table00c1f680 contains Easy,Normal,Hard,Impossible;
out-of-range values produce Unknown. The existing Director.GetDifficulty is the
port's effective backend: it respects HasConfigurableDifficultySetting before
reading z_difficulty. Both globals use it rather than exposing the raw convar
or maintaining a second script-specific cache. No map-name conditions added.
Native evidence is in logs/difficulty_vscript_native_audit.json.

Workshop current-source coverage refresh completed:2491 distinct addon IDs
with scripts,12859 script files when combining retained full-VPK and range
reports. This combined count is intentionally distinct from the range-only
2409 count above. No runtime compatibility has been established. The refreshed
coverage is a source-name snapshot; later source edits require another refresh.


## Queued script speech and audit network recovery (2026-11-13)

Restored the original QueueSpeak(entity,concept,delay,criteria) global. Native
registration ELF00b41838 has void return and argument types HSCRIPT,string,float,
string. Callback00b34e30 resolves the real script entity, merges nonempty criteria,
constructs AIConcept_t and submits a kDRT_SPECIFIC(2) EHANDLE to the actual response
queue at curtime+delay with no issuer. The port uses the matching existing
QueueSpeak overload in ai_speechqueue.h rather than EmitSound or a forced dialogue
choice. Empty/null criteria skip Merge, matching the native handler and avoiding
an empty context parse. Invalid entity handles are ignored. The SDK retains the
same wrapper disabled under #if0; it was restored only for TERROR, backed by the
live L4D2 registration and machine code after the truncated decompiler output.
This restores script access, not proof that every survivor conversation works.
No new map or weapon-name condition was introduced.

Evidence: logs/queue_speak_vscript_native_audit.json. Source regression and diff
checks remain source-only; updated-module speech/timing/deleted-target tests are
pending. The prepared difficulty fixture likewise has not run.

The Workshop downloader no longer treats one object's read timeout as proof of
a global outage. DNS and HTTP throttling still stop immediately; eight consecutive
network failures also stop. At most worker-count archive tasks remain outstanding,
so a fast failure cannot pre-submit the entire catalog. Offline
check_workshop_resume.py exposed the prior scheduling race, then passed after
bounded submission: isolated timeout vs DNS/429, repeated-failure stop, history,
version change and deduplicated recovery. A live range batch resumed successfully
(session5214); consult range_audit_summary.json for current counters, which change
as retained DNS failures are recovered. Runtime-verified mods remain zero.


## Full entity-table precache path (2026-11-13)

Restored PrecacheEntityFromTable with the original single table argument and
boolean return. Registration ELF00b3d585 and callback00b37350 read classname from
the table, call the existing table entity factory/parser00b36ce0, DispatchSpawn
with run-VScripts=false00b1de80, then UTIL_RemoveImmediate00b19b70. The original
keeps true once creation succeeds; it does not return the DispatchSpawn status.
The port preserves initialization and cleanup instead of replacing the operation
with entity.Precache, and does not call Activate. An EHANDLE protects cleanup if
the entity's own Spawn already deleted it. No map/model substitution is used.

The unrun audit_precache_entity_api.nut fixture checks missing/unknown classname,
no surviving temporary named entity, and suppression of the supplied sentinel
VScript. Its optional real-model case also checks the engine precache state.
Evidence: logs/precache_entity_vscript_native_audit.json. No compilation or live
script execution; custom factory side effects and resource loading remain to be
verified with updated modules. SDK registration and the user-supplied Valve
function reference corroborate the public table/bool signature.


## Response target table (2026-11-14)

Restored rr_GetResponseTargets() using the live response queue. Native ELF
registration 0xb3f46d selects callback 0x7fb870, which builds a fresh table of
entity handles. Its naming helper 0x5a1bc0 uses the survivor voice identity,
uppercase infected class names, or the entity targetname. Survivor names
were checked against the native table and reuse TerrorSharedDefs, including
the absolute campaign-support identity. Null registry entries are skipped.
A fresh table's temporary reference is released after Squirrel pushes the
return value. Entity handles still use their existing ownership rules.
Broadcast response dispatch also skips deleted registry entries before
reading the target's position.

Static source and native checks passed. Table independence, live handles and
campaign speech still require an in-game check with updated modules.


## Workshop CDN batch through page 313 (2026-11-14)

The completed range audit has 9,330 candidate IDs and 5,069 distinct Workshop
IDs with CRC-checked VScript, covering 24,228 script files. The 48 retrieval
or archive errors are recorded by ID. The aggregate source-usage report is
being refreshed from the retained archives. Runtime-verified Workshop IDs
remain at zero. See references/workshop/range_audit_summary.json.


## Script chat (2026-11-14)

Restored Say(player,message,teamOnly). The original binding 0xb3dce6 selects
ELF callback 0xb347c0, which tokenizes the text and calls Host_Say for the
resolved entity's edict. A missing sender uses global console chat. The port
shares Host_Say and its player, team, mute and formatting rules. A resolved
non-player is rejected before reaching Host_Say, which expects a player edict.
The chat parser strips paired quotation marks and checks remaining capacity
before appending text. Both fixes are scoped to Terror.

The callback was compared with the original ELF and Valve's Source SDK 2013
vscript_server.cpp. Chat and VScript source checks passed. Live routing and
text formatting remain to be tested after compilation by the user.


## CommandABot dispatch (2026-11-14)

Native registration ELF 0xb405ff binds the bool callback 0xb38c70 with one
script table. It reads cmd, bot, target and pos. Command 0 attacks the target,
1 moves to pos plus the optional target origin, 2 retreats from the target,
and 3 resets the bot. A missing bot broadcasts through NextBotManager.
The native INextBot vtable at 0xc9a3c8 confirms the attack, approach, retreat
and reset targets at slots 33, 35, 37 and 41 respectively. The port dispatches
the corresponding named virtual methods, validates the table and finite
positions, and rejects a resolved non-bot without broadcasting. The Squirrel
VM treats an explicit null slot as missing.

The existing common infected attack handler and bot reset receive these
commands. SurvivorBot lacks dedicated action handlers for attack, move and
retreat in the inspected source. Restoring those actions and verifying live
behavior remain pending. Corroboration for event signatures: Valve Source SDK
2013 src/game/server/NextBot/NextBotEventResponderInterface.h.


## SurvivorBot movement orders (2026-11-14)

The original Action<SurvivorBot> approach wrapper calls virtual slot 80.
SurvivorBehavior (ELF 0xcf5588) and L4D1SurvivorBehavior (0xcf4a28) resolve
it to 0x9185e0 and 0x912590. Both critically suspend for
SurvivorDebugApproach with the requested position. The active action's
handler at 0x9191e0 replaces its destination and returns critical sustain.
The original update at 0x9177c0 uses a 25-unit arrival check and the resume
handler at 0x9196e0 ends the interrupted movement order.

Both roots now receive position orders. The existing DebugApproach class
uses the port's PathFollower and SurvivorBotPathCost. It owns movement while
active so the independent legs behavior cannot override its input. The port
keeps that path in the active action because the original uses a different
legs-stack implementation. Unavailable routes are retried at most twice per
second. Static native-slot and source checks passed. Runtime testing of NAV
traversal, retargeting, completion and reset remains pending.

The native primary attack slot is generic in both roots. Retreat uses
specialized handlers in SurvivorLegsStayClose and SurvivorLegsRetreat. The
remaining retreat response requires additional work, and scripted attack on
survivors should be judged by the actual original reaction rather than an
added forced-fire policy.


## SurvivorBot retreat orders (2026-11-14)

The native stay-close legs action uses retreat slot 82 at ELF 0x94bcb0 to
suspend for SurvivorLegsRetreat with critical priority. The active retreat
handler at 0x9493a0 replaces the stored EHANDLE and sustains at try priority.
The update at 0x949cb0 ends if the threat is absent or dead, or when the
origin separation exceeds 1.5 times the danger range from 0x929d60. The port
routes the order through those two existing actions and retains the actual
command target throughout the retreat.

Stock range constants were verified in the ELF (Tank 450, Witch 300,
pipe bomb 425, common crowd and ready special 125). The port uses its
current vision and ability interfaces for crowd, visibility and cooldown
queries. Some native threat-specific branches are still approximated,
including differences in Boomer target selection and ability timing.
The retreat goal uses the port's navigation cost and a 0.3-second retry,
with direct steering only when the locomotion safety check passes. The
requested range parameter is ignored by the two original handlers.

Native slots, range constants, handle ownership, completion and path calls
were inspected. Actual retreat distance, retreat path selection and behavior
when interrupted by another action remain to be tested in game.


## ZSpawn table binding (2026-11-14)

Registered ZSpawn through ZombieManager::ScriptSpawnZombie. Native descriptor
setup at ELF 0xb3e0af selects callback 0xa4eeb0. The table takes integer type,
optional Vector pos and optional QAngle ang. Explicit zero position is still
an explicit position. With no position, classes 1 through 8 use the original
five-attempt placement call and type 11 maps to ordinary Witch. The explicit
bride keeps type 11. The original type 10 enters the Director's common-limit
mob queue when pos is supplied. The L4D3 type 9 extension takes explicit pos.

For type 0 with no position, the original calls the area-weighted common
spawner, excluding EMPTY and CHECKPOINT, and returns false even if it spawns.
The port preserves that return and attempts one spawn through its common
factory. It uses a single weighted draw to bound synchronous work if the
chosen area cannot fit an infected. The existing special placement backend
provides candidate areas. These route differences and spawn outcomes require
in-game verification with updated modules.

## Workshop-driven native globals (2026-11-14)

The script-name inventory found GetInfectedStats in 110 archives and
GetCharacterDisplayName in 90. Both now have Terror server bindings.

GetInfectedStats descriptor at ELF 0xb3ddf1 binds callback 0xb37110.
The callback writes six integer slots to the supplied table: Witches, Tanks,
Specials, Commons, SpecialsSpawned and PanicWaveSpecials. The port uses
the existing Director tallies, live common count and the two ZombieManager
counters. The Specials count uses alive connected infected players, matching
the original team-3 collection with ghosts included. The two spawn counters
retain their separate round and event reset lifetimes. Null or invalid inputs
leave the root table alone.

GetCharacterDisplayName descriptor at ELF 0xb3e0ef binds callback 0xb34610.
The callback checks for a player on team 2 and uses the stock character
identity table (ELF 0x50f6b0). Invalid handles and other teams return the
stock empty string. The port calls its existing campaign-aware character
name helper.

Ent is defined in the official update/pak01_dir.vpk scriptedmode.nuc.
The staged and playable copies match the official script. The stock helper
uses EntIndexToHScript for integers and Entities.FindByName for strings,
so it already has both server bindings available.

The archived Steam CDN copy of item 3731722570 was checked again. Its VPK
hash and all three CRC-checked script hashes match the review, and its
director_base_addon entry point includes carryincap. The code checks and
archive inspection were offline. Mod gameplay and the two new server
bindings require a game run with updated modules.
