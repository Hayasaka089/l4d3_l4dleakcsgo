# Shoulder gameplay and local visual filters

Source and resource integration, 2026-10-28. No C++ or HLSL compilation and no
game launch were performed. Camera feel, visual appearance and GPU cost still
need in-game validation on both architectures.

## Host camera rule

Advanced match settings / Combat and equipment contains **Shoulder camera for
everyone**. It defaults to off. The host's `sv_thirdpersonshoulder` is replicated;
it applies to living survivors and living infected in every mode, including
Versus. Ghost spawning, spectators, authored view entities and existing action
cameras retain their native behavior. Local archived camera preferences are not
changed by the rule. The camera follows normal controls, sweeps a hull through
the full rear/lateral offset and aims at the eye-fired shot's traced endpoint.
It does not move server bullet origins to the camera.

Server tuning:

| ConVar | Default | Range |
| --- | --- | --- |
| `sv_thirdpersonshoulder` | 0 | 0..1 |
| `sv_thirdpersonshoulder_distance` | 85 | 24..120 |
| `sv_thirdpersonshoulder_offset` | 24 | -32..32 |
| `sv_thirdpersonshoulder_height` | 8 | 0..24 |

The registry appends this option at index 23. Public search filters, local
server launch, modified-lobby titles, reset-to-default and dedicated-server
compatibility all use the same registry. `sv_terror_rules` now uses version 2
with 24 digits after `2:`. Version 1 snapshots are rejected because they cannot
describe this rule. Deploy matching client, server and matchmaking builds.

## Local filters

Advanced multiplayer contains **Filters**, opening a separate scrolling card
gallery with six visible previews, native fonts and capitalization. Labels are
localized in all 29 language catalogs, including TU variants in both trees.
`cl_visual_filter` is archived per split-screen player: 0 disables the effect,
1..35 select the presets below. `cl_visual_filter_strength` ranges from 0 to 1,
default 1. Off or zero strength skips filter drawing. Clean preview capture is
independent of the selected effect.

| ID | Preset | ID | Preset |
| --- | --- | --- | --- |
| 1 | Black and white | 18 | Blorange |
| 2 | Dreampop | 19 | Sepia |
| 3 | Old West | 20 | Vintage |
| 4 | Graphic | 21 | Beasts |
| 5 | Headache | 22 | Terminated |
| 6 | Afterlife | 23 | Gridlocked |
| 7 | 8-bit | 24 | Blacklight |
| 8 | Watercolor | 25 | Desert fog |
| 9 | Dungeon | 26 | Blood |
| 10 | Void | 27 | Inferno |
| 11 | Pop poster | 28 | Fire |
| 12 | 1960 | 29 | Trinity |
| 13 | Dither punk | 30 | Pusher |
| 14 | Cool | 31 | Demons |
| 15 | Warm | 32 | Drugzone |
| 16 | Vibrant | 33 | Moonlight |
| 17 | Noir | 34 | Mike Klubnika inspired |
| | | 35 | The Walking Dead inspired |

The catalog comes from [the TLOU filter wiki](https://thelastofus.fandom.com/wiki/Filter).
These are original Source implementations inspired by the listed looks, not
the original games' shader implementations. The additional reference preset
uses a muted green/olive palette, pixel cells, reduced color levels, ordered
dithering, edge darkening and grain. It changes the rendered image, not models,
animations or texture geometry.

The Walking Dead preset adds painted luminance bands, warm highlights, cool
shadows, bilateral texture smoothing and black comic contours. Its original
Source implementation references the screenshots provided by the user. ID 35
is appended without changing any saved filter selection. See `FILTER_GALLERY.md`
for rendering details and limitations.

`TerrorVisualFilters.cpp` owns selection, presets and rendering. The shader is
`materialsystem/stdshaders/terror_visual_filter_ps30.fxc`; the material uses the
existing ScreenspaceGeneral shader, which exposes constants c0..c4. Rendering
runs before Terror's outlines, splatters and HUD; it clamps neighboring samples
to the active viewport. It samples only scene color and performs no entity or
depth visibility tests. Full-black source pixels remain black through fades.

The gallery and revised effects are described in `FILTER_GALLERY.md`.
The pixel stage is paired with `terror_visual_filter_vs30.fxc`.
The existing Terror shader API builds enable dynamic shader compilation and
load shader sources from `platform/shaders/src`. `DeployTerrorVisualFilterSource`
copies this source after client/shader builds to playable and staging trees.
Both copies and materials are already present. This does not create compiled
shader binaries; the shader is compiled by the existing engine path when used.

## Verification

`porting/tests/validate_shoulder_filters.py` checks registry/protocol links,
20 independent aiming/cover geometry cases, preset uniqueness and parameter
bounds, menu coverage, 116 localization catalogs, viewport clamping and matching
shader deployment. The existing advanced lobby, Steam server, capacity, voice,
campaign cast, ammo, injuries, microphone and video source validators also run.
These checks cannot verify C++ ABI, HLSL acceptance or on-screen appearance.

In-game checks after building: host/client rule replication in Campaign and
Versus; special-infected ghost transitions and attacks; close walls and nearby
targets; switching the rule off and restoring defaults; dedicated compatibility;
all five filter pages with mouse, keyboard and controller; chapter/death fades;
HUD/glows; split-screen viewports and per-player saved choices.

## Shoulder motion correction (2026-10-29)

The previous camera replaced its rotation immediately whenever the eye trace
switched between near cover and distant scenery. The resulting parallax jump
could oppose a mouse turn and feel like a lock. The camera now smooths only the
pitch/yaw correction (20/s exponential rate); commanded rotation remains
immediate. The steady aim still converges on the eye-fired shot endpoint.
During the short transition, the rendered centre converges rather than snapping.

The camera retracts immediately for collision and recovers outward at 12/s.
Both filters use frame time, shortest-angle differences and separate state per
local view. Repeated render passes cannot integrate the filter twice. Owner/map
resets and leaving shoulder mode reset the state. The unrelated action camera
no longer performs a redundant collision pass during shoulder gameplay.

`check_shoulder_camera_motion.py` compiles the production helper functions and
passes 30/60/144 FPS, wall retraction/recovery, near/far switching, +/-180 seam,
zero frame time and unchanged raw turn checks. Integration validation passes.
`TerrorClientMode.cpp` compiled natively to its x64 Release object, but the full
client build encountered C1083 while writing c_trigger_finale.obj, with concurrent
Visual Studio build activity. The existing linked DLL predates this camera edit;
no runtime camera-feel claim is made. Do not deploy partially rebuilt objects.
