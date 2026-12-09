# Terror code cleanup

Scope: all `.cpp` and `.h` files in client/server/shared Terror directories and
`matchmaking/terror`, plus `public/terror_advanced_options.h` and
`public/terror_server_rules.h`. Original CSGO implementation directories and
compiled binaries are outside the formatting scope.

Structural changes:

- Moved the full dedicated-server discovery/reservation implementation out of
  `terror_dedicated_search.h` into its own `.cpp`. The guarded header now has
  forward declarations and three lifecycle functions. Callback state is private
  to the implementation; engine access is an explicit startup parameter.
- Added the implementation to native VPC, Visual Studio, filters and the project
  generator. All client variants keep compiling the same owner.
- Extracted advanced settings reset into `RestoreDefaults`, separate from command
  dispatch, preserving its transactional capacity and host checks.
- Extracted local ConVar application into `ApplyTerrorLocalGameSettings`, keeping
  dedicated startup and map validation readable and retaining statement order.
- Removed unused duplicated category-label data from C++ (labels belong to the
  category resource).

The formatting report inventories every file and records lexical verification,
original snapshot hashes and any rejected/skipped write. Formatting expands
compressed branches and functions, aligns declarations/arguments and separates
adjacent method bodies. Comments, literals, network tables, save fields, ConVar
names/defaults, include order and gameplay expressions are retained.

See `game/shared/terror/CODE_GUIDE.md` for the code map, ownership rules and future
maintenance conventions. See `terror_style_validation.json` for the full file
inventory and `terror_refactor_tests.json` for source/specification test results.

No build, binary deployment or game launch is part of this cleanup. Large player,
director and animation modules still need subsystem design/runtime verification
before deeper decomposition; automated coverage is not a manual semantic audit
of every algorithm.
