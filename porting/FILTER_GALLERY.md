# Filter gallery and rendering revision — 2026-10-28

Source/resource work only. No C++/HLSL compilation or game launch was performed.
The shaders' acceptance, final appearance and driver cost remain unverified.

Advanced multiplayer now opens `WT_FILTERS`, a separate BaseModUI window
with a 3-column, 2-row gallery, a vertical scrollbar, mouse-wheel scrolling,
arrow/D-pad/stick navigation and Page Up/Down. All 36 IDs include Off and the
appended Walking Dead preset; the previous 35 IDs remain stable.
Only six cards are drawn, and any incomplete row skips its empty cards.
The selected card has a persistent border/marker distinct from keyboard focus.
Back returns through the normal frame navigation and saves configuration.

The `.res` files own the window/card bounds and fonts. `vfilters.cpp` owns
navigation and selection. `TerrorVisualFilters.h` exposes the small preview API
shared by the dialog and the scene renderer. It does not define shader presets.
All new captions are present in the 29 base/TU languages in both runtime trees.
The old filter dropdown resource and its page-handling code were removed.
The strict parent-window check also found the existing caster-camera caption
missing outside English/Spanish; those translations have been filled in.

`RenderVisualFilter` keeps a GPU copy of the selected viewport's last clean
gameplay frame, before filter, outlines, splatters and HUD. Copies stop whenever
GameUI or the console is visible. Opening the gallery freezes that clean image;
there is no refresh button or CPU screenshot readback. The old queued-context
ReadPixels call could read the previous frame containing GameUI. A queued GPU
copy preserves ordering with the actual scene draw commands. The persistent
960x960 target is allocated/released with the other client render targets.
Outside a game, with a different map/slot, or without a clean frame, the bundled
concert-map image is used. There is no scene/demo caption. Aspect ratio is letterboxed.

Cards and gameplay both call `DrawFilter`, with the same preset table and pixel
shader; the cards show full strength for comparison. They use separate material
instances so preview parameters do not overwrite the gameplay pass. Selecting
a card changes only that split-screen player's archived `cl_visual_filter`.
A nonzero selection also restores strength to 1 if a previous console setting
had disabled the effect with zero strength. Otherwise custom strength is kept.

The pixel and vertex stages are now both SM3. Previously the custom ps_3_0
filter depended on ScreenspaceGeneral's default vs_2_0 stage. The matching
passthrough `terror_visual_filter_vs30.fxc` is deployed with the pixel shader
to both platform shader-source trees. They use the existing dynamic compilation
path; no shader binaries were generated during this work.
[Microsoft's SM3 documentation](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/shader-model-3)
describes the stage pairing requirements.

The Mike-inspired preset now uses a dedicated industrial palette family, 24
quantization levels, ordered dithering, limited edge ink and grain anchored to
pixel cells. The old 7-level treatment lost too much shadow detail. Pixel size
scales with viewport height using a 540-line reference, rather than becoming
almost invisible at higher resolutions. Skin highlights and red/green material
variation remain more readable than with the previous mostly gray palette.

Other changes include red/ivory Headache, a dark illustrated Afterlife instead
of a negative image, pale silhouettes for Void, symmetric outline gradients,
edge-aware Watercolor smoothing, a 3:3:2 RGB palette for 8-bit, and separate
Graphic, Pop poster and 1960 treatments. Shader samples clamp to the viewport.

## The Walking Dead comic preset — 2026-10-29

ID 35 (`cl_visual_filter 35`) references the user's six Telltale screenshots:
muted olive, slate blue and skin colors, cream highlights and dark ink seams.
It has a dedicated effect family (22), separate from Graphic and Mike Klubnika.
The source-color 3x3 Sobel kernel detects color boundaries as well as silhouettes.
Directional gradient coherence rejects alternating fine detail in gravel and
foliage; it does not use depth or claim to know object distance. The Laplacian
crease term was removed because isolated texture pixels accumulated black ink.
Bilateral interior smoothing is gentle enough to keep facial shading and folds.
Ink width uses symmetric integer samples at a 720-line reference, reduced from
540. All samples use the existing split-screen viewport clamp.

Eight softly stepped luminance bands use 24% paint shaping, reduced from six
bands at 55%. Muted warm highlights and cool shadows keep the illustrated color,
with a 0.90 shadow multiplier floor rather than 0.65. Ink strength is 0.55 rather
than 0.90. Together these changes address the harsh faces and noisy landscape
visible in the user's first in-game screenshot. This preset has no pixel blocks,
ordered dithering or animated grain. The same shader and parameters draw its
gallery card and gameplay. Its title exists in all 116 language catalogs.

This is scene-color stylization, not a replacement for hand-painted textures,
mesh contours or the original Telltale lighting. It cannot draw a feature whose
colors are indistinguishable in the source image. No build, game launch or
visual verification of this revised shader has been performed. The supplied
first-version screenshot is the basis for the correction.

## Character material layer — 2026-10-29

The user's second comparison shows that reducing screen-edge strength also
removes definition from faces and clothing. ID 35 now activates a separate
Character material treatment during the original model draw. The local viewing
slot's filter/strength is recorded with the material context and reset after
submission, including mirrored arms and the local legs path. No extra model
passes, global material edits or entity visibility/depth overrides are used.

Illumination is compressed into four antialiased painted bands before multiplying
by the original albedo. Hue, complexion, shirt graphics and authored surface
contamination are retained. Dry Phong and additive rims are reduced for a matte
illustration. Geometry-facing contours provide derivative-sized thin strokes;
normal-map creases provide limited interior ink. The existing material skin
weight softens facial detail compared to cloth. World-position derivatives fade
unresolved pores/folds as their projected footprint grows. Fog still runs after
ink, and zero illumination remains zero. Water-film lighting remains available.

The PS3.0/non-composite-preview path uses c120, with an explicit default-zero
binding for original CS and non-Terror draws. The enabling assignment is guarded
by TERROR in C++; a source/library binding tag prevents accidental activation
with an older shader library. No combo indices or shader permutations changed.
Client and `stdshader_dx9_terror` must both be rebuilt; the two deployed Character
HLSL source copies are synchronized. No compilation or visual verification was
performed for this change.

Gallery captures now retain neutral and comic material frames separately, each
with its own map/slot/rectangle validity. Other filter cards never inherit comic
characters. Until a neutral frame exists on the current map, other cards use the
bundled scene. The Walking Dead card uses its most recent comic capture when
available; before playing with that preset it falls back to the neutral color
preview. Captures remain frozen images rather than a live 3D character preview.
Actual mesh features, eyes and painted texture marks still come from the L4D
assets; this does not substitute Telltale models or hand-painted artwork.

## References and fidelity

- [Naughty Dog's Grounded update announcement](https://www.naughtydog.com/blog/the_last_of_us_part_ii_grounded_update)
  describes cel shading, 8-bit, noir and sepia and captions examples of Dungeon,
  Inferno and Blorange. These are visual references, not supplied shader code.
- [The filter catalog](https://thelastofus.fandom.com/wiki/Filter) supplies the
  union of the three original and 30 Part I/II names.
- [The render-mode image index](https://thelastofus.fandom.com/wiki/Category:Render_mode_images)
  identifies individual reference images. Direct image retrieval was unavailable
  here; not every mode could be visually compared against its reference.
- [Mike Klubnika's own developer notes](https://mikeklubnika.com/logs/log_4)
  describe the industrial/nightclub art direction. The user's supplied screenshot
  provides the specific muted, coarse pixel reference used for this preset.

These remain original Source color/edge/pixel adaptations. They do not reproduce
Naughty Dog's proprietary per-object masks, lighting, geometry or shaders.
The Mike preset does not replace the game's models or texture assets.

## Checks

`tests/validate_filter_gallery.py` checks all 36 focus targets across scrolling
boundaries, the last row, the shared rendering path, explicit capture
ownership, project-root source registration, material/stage pairing, deployment
copies, numerical pixel-grid scaling and all 116 localization catalogs.
`tests/validate_shoulder_filters.py` retains preset/camera/protocol checks.

After building, verify all presets in a bright outdoor scene, a dark interior,
rain, fire, death/chapter fades, 4:3 and widescreen resolutions, and split screen.
Verify the snapshot is free of UI/filter stacking, that scrolling and Back work
with mouse and controller, and that selecting Mike is visibly distinct in game.
