# ProgressBar and continued native bug audit, 2026-12-08

## HUD
The actual retail progressbar resource declares Bar as ImagePanel with image vgui/hud/progressbar_fill. NormalizeTerrorControlImages removes the prefix for scheme()->GetImage, but ProgressBarPanel::ApplySettings binds a material directly through DrawSetTextureFile and TextureDictionary::FindMaterial. That loader does not prepend vgui/. Result: incorrect material name hud/progressbar_fill after normalization. The original BackgroundImage uses normal ImagePanel and is correctly resolved by the scheme manager. Keep its authored 80 76 82 255 tint.
Both runtime and source staging copies of the four VPK assets exactly match Steam retail:
- progressbar_fill.vtf b48f8bf194f8bac207e19fff1f9b4a4b5c9a4f1e5b2fab4a3396578630c9c148
- progressbar_bg.vtf f3b4f0e5334a0c8059413f0212b7fc136690b1fc0ef6db4fa8729e87139b5bda
- progressbar_fill.vmt d35e956d10deb18fda8bdb94b1a3815141d112936b8f69b739c07bbeff127288
- progressbar_bg.vmt 950dd615004cfeb170b1172908076f324af84e91faf5c95553c127aa47fa23bf

Patch: restore canonical vgui/ prefix (also normalize slash and ../vgui spelling); retain authored images, full-width UV crop, finite progress and pixel bounds; release owned texture ID; skip missing/error materials; reset stale progress. Both consumers of ProgressBarPanel fixed: healingprogressbar and buildablecostpanel. HealthPanel uses explicit full material keys; CircularProgressBar uses its own vgui-prefix path and inspected active resources specify relative fg_image/bg_image. No global shader or VGUI modification. The L4D1 classic Bar is an authored Panel with no image, so it remains a separate non-textured implementation question; no new drawing fallback. No MDL/VMT/VTF/res changes. Visual test at multiple resolutions and styles still required.

## Deathfall camera
Public references:
- https://forums.alliedmods.net/archive/index.php/t-335581.html
- https://github.com/SirPlease/L4D2-Competitive-Rework/blob/master/addons/sourcemod/scripting/l4d_fix_deathfall_cam.sp
Native camera previously disabled controls, hid HUD/viewmodel and set FOV, but had no Disable input. Ground, observer and death-wait exit paths cleared only view reference/FOV. Added per-viewer snapshots and Disable/Transfer, restore camera-owned state during landing, spectator exit, camera removal and takeover. Spectator follows deathfall camera only when tracking via chase/in-eye, not roaming; unrelated scripted view is not overwritten in observer update. Snapshots are runtime-only, save/restore while camera is active needs separate verification. Not a general point_viewcontrol repair.

## Spitter
CInsectSwarm::GetDamagePerSecond uses a 0..7 curve and unconditionally reads seconds+1; after 7 seconds this is out of bounds. Delayed thinks and spread lifetimes can expose it. Clamp duration to valid interval and interpolate final sample using segment 6..7; reject non-finite duration. Original curve, difficulty formula and timings unchanged. Sound ownership issue remains separate.

## Validation
Five passing isolated Release x64 units: client_healingprogressbar, client_buildablecostpanel, server_deathfallcamera, server_terrorplayer, server_inferno. No link, deployment, gameplay or visual confirmation. Backups and compiler logs:
- porting/backups/progressbar_vgui_hayasaka890_20261208_174350/manifest.json; porting/logs/progressbar_vgui_hayasaka890_20261208_174350
- porting/backups/deathfall_camera_hayasaka890_20261208_174605/manifest.json; porting/logs/deathfall_camera_hayasaka890_20261208_174605
- porting/backups/spitter_curve_hayasaka890_20261208_174704/manifest.json; porting/logs/spitter_curve_hayasaka890_20261208_174704

No runtime-validated bug-count increment.
