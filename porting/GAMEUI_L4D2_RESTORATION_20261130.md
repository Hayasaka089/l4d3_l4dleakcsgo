# L4D2 GameUI restoration — implementation and evidence, 2026-11-30

This phase continues the existing Terror/CS:GO-branch implementation and
preserves L4D3 extensions. The primary reconstruction sources are the installed
Steam Left 4 Dead 2 resources and
`C:\ReverseEngineering\L4D2\Gameui\Exports\decompiled\by_source`.

## Implemented

- `game/client/terror/gameui/mod/vmainmenu.cpp`: the Steam main-menu resource
  does not define L4D3's additional `FlmQuickMatchFlyout`. An unavailable
  flyout now dispatches the existing Quick Match route instead of silently
  swallowing the command. Custom L4D3 resources retain the chooser.
- `game/client/terror/gameui/mod/vgamesettings.cpp`: difficulty choices and
  commands use Terror's effective mode metadata, including mutations.
- `game/client/terror/gameui/mod/CTerrorMissionChooser.cpp`: addon-only
  selection excludes stock flat chapters as well as stock campaigns.
- `game/client/terror/gameui/vgui/nb_select_campaign_entry.cpp` and
  `nb_select_mission_entry.cpp`: invalid selections clear their cached names.
- `game/client/terror/gameui/mod/vgamelobby.cpp`: layout/navigation preserve
  the infected avatar selector as its own row in Versus.
- `game/client/terror/gameui/mod/vgenericwaitscreen.cpp/.h`: Unicode messages
  own their queued and current text so callers may safely pass local buffers;
  reset/reload also retains the correct character width.
- `game/client/terror/gameui/mod/vgenericconfirmation.cpp`: reusing a
  confirmation removes the prior checkbox binding and uses the native
  `DefaultLarge` resource font for its message.

## Compilation and deployment

- Isolated/selective actual MSVC Release x64 compilation was run for all
  modified GameUI translation units (individual worker evidence in
  `porting/checks_gameui_lobby_selectors_20261130_client.json` and the
  command outputs of this phase).
- Full `client_terror.vcxproj` Build, Release x64, `TerrorNoDeploy=true`:
  **exit 0**, 0 errors, 3,870 warnings in
  `porting/logs/gameui_restore_client_final_20261130.log`.
- Linked `game/client/build_terror/x64/Release/client.dll` installed to
  `../game/left4dead3/bin/x64/client.dll` only after verifying the game had
  stopped. Installed SHA-256:
  `5A64D122790CB55327A83F8E4DB496E73A3B6A108A8BF89EDA1BA7F6E15B98A8`.
- The previous runtime DLL was backed up at
  `porting/logs/gameui_before_restoration_client_20261130.dll`, SHA-256
  `73B4741E28604F497B6FCC99EBF1D3AE3BCB1627B431375F3F1899DB87DA0770`.
- Two earlier full-build attempts were interrupted by disk exhaustion and a
  concurrent MSBuild `.tlog` lock; the final full compilation completed.

## Steam resource comparison

Extracted native files reside under
`porting/logs/l4d2_gameui_native_res/resource/ui/l4d360ui/`.
`genericconfirmation.res`, `genericwaitscreen.res`, `loadingprogress.res`,
`foundgamelistitem.res`, `foundgamelistitempublic.res` and `foundgames.res`
are byte-for-byte identical to the port's installed resources. Native
`mainmenu.res` (13,446 bytes) differs from the L4D3-extended resource
(19,190 bytes); native `gamelobby.res` (25,662 bytes) differs from the
L4D3-extended resource (28,972 bytes). Neither was replaced wholesale.

## Actual game tests

`porting/tests/probe_l4d2_gameui_runtime.py` drives an **owned** L4D3 process
via its authenticated local netconsole and records screenshots and state.

- Frontend initialized; `gameui_print_state` reported `basepanel=ready` and
  visible main menu. Native render screenshots confirmed visible menu controls.
- `showGameSettings` opened the campaign/difficulty layout; screenshot saved.
- A real offline coop session on `c1m1_hotel` was created through the
  matchmaking UI path. Director script and a local survivor (team 2) were
  observed before the pause test.
- `gameui_activate` then produced `PARITY_PAUSE_MENU network=offline visible=1
  paused=1 idle=0 slots=32`; hiding the UI and disconnecting returned to the
  frontend with `connected=0 inLevel=0`.
- Successful test report: `porting/logs/l4d2_gameui_70874de2b6/report.json`.
  Additional screenshots and UI reload tests:
  `porting/logs/l4d2_gameui_8c097c5c6f/`.

## Known limitations and observations

- Engine-generated screenshots of the paused local listen server contain a
  black frame and console text despite the actual menu object being visible;
  they do not establish visual parity of the pause panel. Desktop captures
  also include overlapping desktop windows and cannot certify that panel.
- An explicit developer `ui_reloadscheme` after `showGameSettings` caused
  frontend controls to disappear while the menu carousel/background remained
  rendered. A/B checking *without* the reload was blocked when a separate
  L4D3 process started. Until the normal navigation path is checked, this
  observation is specific to the explicit debug reload.
- Real Steam invitations, remote matchmaking/join, every `nb_*` panel,
  multiplayer lobby administration, split-screen navigation and full visual
  parity against a separately captured Steam native session remain unproven.
- The test owns and terminates only its own process. It refuses to launch
  when another user's or another agent's L4D3 process is active.
