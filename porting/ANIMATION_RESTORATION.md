# Animation restoration: current evidence and remaining work

User priority: crouching appears too fast; restore missing animation parameters
and all original survivor/special animation behavior. No compilation/game run.

## Current change

IsCrouchingForAnimation previously selected the destination activity immediately
from IN_DUCK while the movement transition was still running. It now follows
committed FL_DUCKING on client and server. Releasing crouch under a blocked
ceiling retains the crouched activity. This removes premature key-edge posture
switching; it does not prove native sequence blending or movement-clock parity.

## Mounted original model evidence

survivor_animation_pose_inventory.json records local pose descriptors from all
eight original survivor animation MDLs, including ranges and mounted source.
Seven declare dismount, tongue_angle, jockey_x and jockey_y without explicit
lookups in this Terror animstate. anim_manager has no corresponding local
entries; include-model composition must be inspected before inferring absence.
This audit is local-class lookup coverage, not proof that the whole engine
ignores a pose or that existing formulas are correct.

Original server ELF45c627..45c6c4 caches dismount at animstate+50,
tongue_angle+54, jockey_x+60 and jockey_y+64. Native lookup names and mounted
pose descriptors agree. Actual update formulas, ownership and reset paths still
need instruction-level recovery before these poses can be restored correctly.

## Outstanding requirements

- Native crouch activity transition timing and blending, crouch locomotion
  stride clock and directional sampling; distinguish visual speed from movement.
- Native tongue/jockey/dismount pose update formulas and release/reset lifecycle.
- Survivor pitch/yaw/head and velocity parameter parity across original models.
- Special infected ability/landing/stagger sequences, gestures and interruption.
- Model changes, network prediction and runtime testing across all states.

The change and inventory are partial progress, not completion or runtime parity.


## Charger victim synchronization correction

Source inspection found pound-entry notification was sent only once, allowing
victim/attacker loops to drift, and switching to the incapacitated variant
restarted the victim halfway through the attack. Server now re-notifies each
pound boundary and resets that attack loop once. A continuing victim switches
to its incap variant with its existing normalized phase rather than zero.
Both sides apply phase preservation; direction changes and fresh captures still
start normally. Damage remains exclusively on Charger authored impact events.
This is an SDK synchronization correction, not proof of full native animation
parity. Latency, repeated pounds, incap at impact and rescue need game testing.

Tongue victim pose is also now cached/reset with model changes and updated on
client/server from GetTongueDestination(false) minus origin, plus half standing
view height in Z, normalized Z into tongue_angle. Recovered from original
ELF5073f0..50752f, half constant.5. Actual mounted/native and source inspection
performed, no compile/runtime validation yet.


## Survivor sequence transitions between network and render (2026-11-14)

Retail client Ghidra FUN_005f6f90 uses the model-authored transition queue
FUN_004a1e10 followed by current-pose update FUN_004a1f60. The transition
uses the smaller of the outgoing fade-out and incoming fade-in. STUDIO_SNAP
and EF_NOINTERP preserve immediate changes. The SDK 2013 render path uses
the same CheckForSequenceChange/UpdateCurrent pairing.

The installed retail VPK action descriptors for seven main survivor banks
contain 112 calm idle sequences. All 112 loop, have no STUDIO_SNAP bit, and
specify fades of 0.4 or 0.5 seconds. Louis uses the Biker include bank.
The default calm pose in these resources already has a transition.

This branch can send both network and local animation notifications before a
single survivor pose draw. CheckForSequenceChange clears the current sample
as a prelude to UpdateCurrent. Calling it from the intermediate notification
can therefore lose the outgoing sample if the sequence has not changed yet,
or leave queued entries for an intermediate sequence. Terror player
notifications now update animation-list flags and retain the outgoing pose.
MaintainSequenceTransitions still processes the final sequence and updates the
queue when computing bones. Explicit EF_NOINTERP and model changes clear
history. This is a port-side sequencing correction for its dual update paths.

Source inspection and a transition-state model covered duplicate notifications,
multiple writes before render and explicit snaps. Actual calm blends, model
changes and animation resets still require testing in a rendered game.
