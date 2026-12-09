# Ladder restoration and weapon admission

User priority: restore L4D2 ladder movement, retire invented movement behavior,
and make survivor weapon use an opt-in server setting. Source-only changes;
no compilation, deployment or game launch.

## Native evidence and changes

- LadderMask at ELF 0x4e8140 returns exactly 0x0200420b. Removed the added
  CONTENTS_LADDER bit from that accessor. The edge-catch trace separately uses
  (PlayerSolidMask & ~CONTENTS_PLAYERCLIP) | CONTENTS_LADDER, matching the
  native masking instructions at 0x4201cd and 0x4201dd.
- OnLadder at 0x4e8d60 bypasses the view-facing test when already on a ladder
  or when there is no ground entity (0x4e8ee4–0x4e8efb). The port previously
  required facing the ladder even for airborne catches. Restored the ground
  predicate, full view forward vector and planar normalization. The native
  survivor material tests name TOOLS/CLIMB_VERSUS and noclimb; removed the
  broader substring test for any material containing infected.
- LadderMove at 0x4e94d9 calls 0x422510. That is the CS wrapper, whose export
  FUN_00432510 calls the generic move and then records ladder suppression.
  Restored CCSGameMovement::LadderMove instead of bypassing that wrapper.
- Removed TryStepOffLadder, which raised the player one step and moved them
  across the ladder top. It was a port helper, not an identified L4D2 path.
- Restored CTerrorGameMovement::CheckForLadders(bool) and its WalkMove/AirMove
  call sites. The native wrapper (ELF 0x4eaae0) gates survivors/Boomers, ghost,
  incap, hanging and capture states. The CS edge-catch implementation is
  identifiable at ELF 0x41fe40 / export FUN_0042fe40 and is also present in
  the legacy CS source. It tracks the last standing position, rejects upward
  movement and searches at most 64 horizontal units, with a five-unit margin.
  CanGrabLadder retains the existing suppression policy. Actual placement
  traces use the full player collision mask.
- Disabled CSGO's velocity-based cliff catch for TERROR now that the separate
  standing-position edge catch runs. Otherwise two attachment strategies could
  select different positions in one movement command. Other game branches
  retain their previous code.

The placement guard additionally rejects startsolid/allsolid clearance rather
than moving the player into an invalid hull. This is an explicit safety check;
do not count it as proof of exact native behavior for corrupt geometry.

## Optional ladder weapon use

survivor_can_use_weapons_in_ladder defaults to 0 with replicated, notify and
release flags. It is an intentional L4D3 option, not claimed as a retail ConVar.
CanAttack checks it on both prediction and server sides. Generic weapon frame
processing also stops ladder input, covering reload paths. Grenades have their
own frame/primary handlers and therefore receive explicit admission checks.
Backpack actions cannot start while attack admission is blocked, and a running
action is interrupted when ladder use is forbidden. Infected weapon admission
is unchanged by this survivor-specific setting.

## Verification and remaining work

Checked all declarations/references after removing TryStepOffLadder; no remaining
game references. Conditional preprocessor stacks and scoped git diff --check
passed for all edited files. This does not verify C++ compilation or movement
in a running game.

The supplied 55-function list spans different binary addresses from this installed
ELF. Addresses above were matched by code/exports rather than assumed identical.
Full CGameMovement ladder math, ladder_autocenter, console/horizon controls,
collision-filter integration, mount/dismount animation and runtime transitions
still require comparison. This is not a claim that the entire movement class
or every ladder/campaign has reached L4D2 parity. SDK-required overrides are not
deleted merely because their adapter signatures differ from retail symbols.
