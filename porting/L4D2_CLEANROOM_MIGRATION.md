# L4D2 compatibility migration for the CS:GO branch

## Objective

Build a stable Left 4 Dead 2 gameplay implementation on the existing CS:GO
Source branch. The runtime is split by ownership into `game/shared/l4d2`,
`game/server/l4d2`, and `game/client/l4d2`. Shared code owns contracts and
prediction; server code owns authoritative gameplay; client code owns
presentation and prediction consumers.

## Reference boundary

The public archive `https://github.com/3kh0/left-4-dead-2` was inspected at
commit `8def7b6f1a3c237c2d22f905ab73b24dc34b4b47`. Its README describes it as an
archive of leaked Valve/Turtle Rock source and assets, and no `LICENSE` file is
present. The archive's README says the original code and assets belong to
Valve, Turtle Rock Studios, and their respective authors. This migration uses
the archive only as a pointer to public architecture and behavioral topics;
source files, assets, and substantial code fragments are not copied into this
project or its Git remotes. Implementations added here must be independently
written against the CS:GO branch and behavior that can be validated from
legitimate retail installations, public SDK interfaces, and existing project
tests.

## Current checkout facts

- Checkout: `C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch`.
- Initial branch: `master`, commit `1daef71f`; the work branch is
  `l4d2-cleanroom-port` and `backup/terror-before-l4d2-cleanroom` preserves the
  initial local state.
- The `game/client`, `game/server`, and `game/shared` roots already exist.
- Existing Terror subtrees contain 469 client files, 425 server files, and 284
  shared files. They are wired into `client_terror.vpc` and
  `server_terror.vpc` and are the current implementation of the game.
- `game/shared/terror/CODE_GUIDE.md` documents the ownership boundary:
  server-authoritative gameplay, client presentation/prediction, and shared
  state/weapon/movement contracts.
- `game/client/client_terror.vpc` layers `TERROR`, `TERROR_DLL`, and `NEXT_BOT`
  over the CS:GO client project. `game/server/server_terror.vpc` includes the
  server native include list. The shared implementation is compiled into both
  DLLs through their project source lists.
- The current class bridge is explicitly CSGO-based: `CTerrorPlayer` derives
  from `CCSPlayer`, `C_ClientTerrorPlayer` from `C_CSPlayer`,
  `CTerrorGameRules` from `CCSGameRules`, and `CTerrorGameMovement` from
  `CCSGameMovement`. A future L4D2 layer must preserve or deliberately replace
  these base-class contracts, entity factories, and network ownership.
- `porting/import_manifest.json` records 1,295 staged files from the previous
  Source SDK tree, 98 referenced common conflicts, 204 guarded common conflicts,
  and zero unresolved literal references. Its own status is
  `source staging, not a completed or validated engine port`.
- `BuildTerror.bat` builds `everything-terror.sln`; it is the current build
  entry point. No build or launch is claimed by this initial scaffold.

## Verified project-wiring repair

`Director.h` includes `Director/DirectorEscapeMode.h` and `Director.cpp`
constructs and calls the escape-mode implementation. The generated
`server_terror.vcxproj` already compiled `DirectorEscapeMode.cpp` and listed its
header, but the active `server_terror_native_inc.vpc` omitted both entries.
Both files are now registered beside the other Director mode files. The
regression check is `porting/tests/check_server_director_escape_mode_vpc_registration.py`.

The separate `terror/terror_playermove.cpp` remains excluded: it duplicates
movement globals and `PlayerMove()` already owned by the active CSGO
`cstrike15/cs_playermove.cpp`. Adding it would create duplicate definitions.
The SendProp/RecvProp order difference for `DT_TerrorPlayer` was also checked;
the engine pairs fields by name and validates their types, so textual order
alone is not evidence of a network mismatch.

## Migration sequence

1. **Shared contracts:** define player/team identity, replicated state,
   prediction fields, activities, weapon IDs, movement contracts, and user
   messages. Each networked field must have matching send/receive and prediction
   behavior before server or client consumers are switched.
2. **Server gameplay:** implement player lifecycle, damage, inventory,
   incapacitation/revive, infected abilities, bots, Director, entities, modes,
   campaign transitions, and persistence. Keep authoritative mutation on the
   server and register every new translation unit in the generated project.
3. **Client behavior:** implement prediction consumers, animation/viewmodels,
   effects, HUD, audio presentation, spectator/death flows, and GameUI. Keep
   client-only presentation out of server state.
4. **Integration:** resolve CSGO ABI and ownership boundaries, entity factories,
   save/restore, datadesc, network tables, prediction, VPC generation, and
   Release x64 linking.
5. **Runtime validation:** run local listen-server and dedicated-server
   scenarios, join from a second client, exercise each game mode and survivor/
   infected lifecycle, and verify map transitions and persistence.

## Removal gate for the old Terror implementation

The existing `terror` trees must remain available while the new modules are
incomplete. Remove or rename a legacy unit only after its replacement is
registered, all callers and shared contracts are migrated, the relevant
client/server targets compile, and a runtime test covers its ownership and
network behavior. Removing the three current Terror trees now would remove the
only registered game implementation and break the existing VPC targets.

## Initial module ownership

- `game/shared/l4d2`: stable cross-DLL contracts, replicated state, prediction
  helpers, activity/weapon identifiers, and pure gameplay calculations.
- `game/server/l4d2`: authoritative players, AI, Director, entities, game rules,
  modes, damage, inventory, lifecycle, and persistence.
- `game/client/l4d2`: client player representation, prediction consumers,
  animations, effects, HUD, audio presentation, spectator flows, and GameUI.

New `.cpp` files must be registered in the corresponding VPC source lists and
generated Visual Studio project. Do not add a new umbrella header to bypass
class ownership or network contracts.

