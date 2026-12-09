# Inferno: remove CS:GO-only event emissions

The latest campaign log reports an unregistered `inferno_expire` event.
The Terror-owned `game/server/terror/Effects/inferno.cpp` inherited both
`inferno_startburn` and `inferno_expire` publication from CS:GO.

Neither event name occurs in the original local L4D2 `server.so` binary or
the original-format `resource/l4d2_modevents.res`. Native start routine
`FUN_008c8f80` in the local server decompilation starts the acid/fireworks/fire
sound appropriate to the inferno type, updates its origin and starts its
timer; it does not publish the CS:GO start event. The native sound cleanup is
visible in `FUN_008c7c30`. These routines are supporting evidence for retaining
the existing sound lifecycle, not a full equivalence audit of fire simulation.

Removed the two CS:GO event blocks from the Terror-owned implementation.
No synthetic event definitions or aliases were added. CS:GO's own source is
unchanged. The active timer, flame state, networked fire arrays, damage,
expiry/removal and sound cleanup remain on their existing paths. The event
listener method remains: receiving round events is separate from publishing
these two absent events.

Read-only source checks confirmed absence of both emissions, their absence
from the retail binary/schema, retention in CS:GO's own implementation,
and retention of the start timer, expiry/removal and native sound names.
No build or game execution. This fixes invalid event publication, not a proven
cause of the finale FPS drops.

Separately inspected the `Bone access not allowed` warning. The shared
`C_BaseAnimating::SetupBones` warning is already throttled to once per second.
The log alone does not identify which caller caused it; no blanket bone-access
override, warning suppression or gore/shadow rewrite was applied.
