# Nearest-area blocker argument

Original server export FUN_0073d460 / ELF 0x72d460 is the vector overload of
CNavMesh::GetNearestNavArea. In the area scan it calls FUN_00702380 with area,
team -1 and its seventh native parameter (sixth argument after this). That is
the IsBlocked ignoreNavBlockers flag, not a requested team.

The Terror port previously put its team parameter in that position. Restored
the original boolean argument before the team extension, preserving defaults
false and TEAM_ANY. Original non-Terror declarations/definitions remain behind
their existing conditional boundary.

Audited GetNearestNavArea invocations in game .cpp/.h files with balanced
argument scanning. The five existing explicit-team invocations were migrated:
entity overload, player stuck recovery, common flee, shamble and wander. They
retain their team and normal blocker filtering. Shorter invocations keep their
previous defaults. No native API caller is forced to pass an engine-specific
team merely to ignore nav blockers.

The flag reaches IsBlocked in both the quick area lookup and full area scan.
This is not verification of the full nearest-area algorithm, blocker lifecycle,
mesh contents, entity output timing or runtime movement. No compilation/launch.

Follow-up: retained the old six-argument int-team overload as an out-of-line
forwarder to the boolean-plus-team implementation. This preserves the linker
symbol requested by existing incremental objects while still allowing the
native boolean sixth argument. The int overload has no defaults, so short
calls remain unambiguous. A legacy team call forwards ignoreNavBlockers false.
