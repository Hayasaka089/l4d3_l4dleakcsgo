# Forced survivor cast compatibility

When `survivor_set_override` is nonzero, playable survivors (team 2) can
fulfil map actor roles by slot:

| L4D2 | L4D1 |
| --- | --- |
| Gambler / Nick | NamVet / Bill |
| Producer / Rochelle | TeenGirl / Zoey |
| Coach | Biker / Francis |
| Mechanic / Ellis | Manager / Louis |

Integration points: exact entity-name fallback (map I/O and script name
lookups), choreography actor/target lookup, response followup targets,
activator name/model filters and info_survivor_position intro assignment.
No changes to raw character slots, survivor models, voice identities or
VScript GetSurvivorCharacter values. Existing slot-based scripts retain their
normal behavior.

Explicit named map entities win over aliases. Exact character identities
including support actors win over alternate-cast role lookup. Aliases do not
assign team-4 support actors to team-2 intro positions. Dead/missing characters
are not substituted by another living slot. Default cast selection does not
enable alternate-cast role matching.

This is not a blanket VScript rewrite: custom scripts comparing arbitrary
model strings, context criteria or voice names internally may need their own
adaptation. Authored VCD speech and unavailable animation sequences are not
silently replaced with fabricated recordings/animations. Animation availability
still uses the model's actual sequence lookup and existing warnings.

Source checks cover the role matrix and integration call sites. No compilation
or full campaign/intro playthrough has been performed.
