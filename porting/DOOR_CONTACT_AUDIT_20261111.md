# Rotating-door contact audit — 2026-11-11

Report: doors choose an inconvenient side or refuse to close, and opening a
door against a common pounding it does not push the common away.

## Original references

Local `Server/Exports/server.so_ALL_decompiled.cpp`, under
`C:/ReverseEngineering/L4D2`, contains:

- `FUN_007fe0a0`: door clearance filter. Its combat-character query at vtable
  offset 0x144 rejects the character. Verified against the local binary at
  0x7ee189 and the Infected vtable: MyNPCPointer returns null, the following
  slot returns the combat-character object, and MyNextBotPointer follows it.
- `FUN_007fbe10`: rotating-door opening. The existing port already contains
  the direction comparison, forced opendir handling and obstruction fallback.
  Character clearance therefore matters to which opening side is selected.
- `FUN_007f5390`: blocked-door handling. The original calls the blocking
  entity's MyNextBotPointer and forwards the door to its event responder
  before continuing blocked handling (local binary 0x7e53b8 onward).
- `FUN_00a2a450`: common chase contact. The original accepts a collision trace
  and recognizes prop_door* / func_door* contacts.

The Ghidra labels above are 0x10000 higher than the matching functions in the
local original ELF. This was checked using RTTI/vtables and disassembly.

Public Source reference for door direction, clearance and contact interface:

- https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/props.cpp
- https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/NextBot/NextBotBehavior.h
- https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/NextBot/NextBotEventResponderInterface.h

## Port changes

- Exclude combat characters from rotating-door swept-volume clearance, matching
  the original filter. Physical collision remains active. Solid props and
  the existing light-debris rule retain their behavior.
- Restore the blocking bot's shove event and request its update, so its shove
  reaction cancels the pending melee strike and makes room for the door.
- Let the active common shove consume repeated contact events. The root
  behavior yields while that reaction is active instead of stacking shoves.
- Correct five common contact handlers to override the actual three-argument
  NextBot interface; their old two-argument overloads were not dispatched.
- Shared props.cpp changes are guarded by TERROR. No map/model names, door
  angles, distances or force constants were introduced.

## Validation

Static checks passed for the five handler declarations/definitions, the shove
dispatch and recovery guard, and actor/solid-prop/light-debris/mixed clearance
cases. The non-Terror props.cpp source remains unchanged after selecting its
conditional branches. Whitespace validation passed.

No compilation or game launch was performed. Runtime checks remain: opening
from both sides, closing after crossing, interrupting a partially moving door,
double doors, forced-direction doors, and a common pounding the opposite side.
These changes address identified differences; full retail door timing and
runtime parity have not been established.
