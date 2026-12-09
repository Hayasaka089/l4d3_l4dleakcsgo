# Five requested animation/synchronization fixes
2026-12-08 - TERROR Release x64.
 
## Reload (#5160)
CTerrorGun::SendWeaponAnim now handles ACT_VM_RELOAD_EMPTY in addition to ACT_VM_RELOAD. CPistol and CMagnumPistol use that activity when empty. The old switch omitted world gesture and sound dispatch; inherited SendReloadEvents returns early in TERROR. Preserve translated empty viewmodel sequence, use existing reload gesture/activity; no invented MDL activity. Verify single/dual/Magnum loaded and empty, reload cancellation, first and third person.
 
## Viewmodel stutter (#8259)
CTerrorViewModel: one pose/fidget update per render frame; use actual viewmodel owner's predicted local or estimated remote velocity. Continuous move_x interpolation at stand/walk threshold, reflect backward pose about stand midpoint, guard ranges/speed/divisions and clamp. Horizontal yaw interpolation fixed: original MAX/MIN forced immediate target and angular seam issues. Use shortest angular difference and frame-rate-independent decay equivalent to intended 0.15/frame at 60 fps. Facing drift initialized, only advance render integrator once per frame, prediction saves/restores facing, repeated render calculations reuse offset. Reset caches on model/dormancy. These fix concrete viewmodel defects; specific issue video and gameplay not reproduced.
 
## Frozen models (#3485)
On PVS re-entry, reset animation clock and invalidate bones, restore network gestures when model is ready. Base animation clears obsolete transition queue and restores client animation list membership if appropriate. FrameAdvance handles a backwards/invalid delta without waiting for an old future clock. Does not claim all causes of invisible, cloned or frozen models are fixed; no reproduction.
 
## Hitboxes (#5318)
Server uses discrete stance master sequence; client previously blended previous standing/crouching bones exclusively in rendering. Skip only client-only crossfade between idle/walk/run and crouch idle/run, retaining unrelated sequence transitions and camera interpolation. This improves consistency with server pose at expense of a potentially more abrupt third-person stance change; full server-side transition blending/history not implemented. Lag records store actual historical layer count, reject blending across different parent/hitbox set, disable absent historical layers, bound restore and interpolation by layer count, invalidate bones on rewind. No enlarged hitboxes or disabled lag compensation. Need test remote/listen/dedicated and 0/50/100ms crouch/stand.
 
## Smoker
Ground choke can begin while blocked, even if ReachedTongueOwner false. Select original ground choke activity from actual choke state when grounded. Clear stale AIR_CHOKE on geometry early exit, preserve independent ground choke bit. Require reciprocal valid tongue owner to start choke. Existing damage, timeouts, speeds, tongue release unchanged. Does not yet change progress measurement around bends, camera collision or tongue cutting mechanics. Test obstacle, air/ground transitions, release, incap and regrab.
 
## Verification
10/10 + 3/3 isolated compilation operations, no errors; all nine final source/header hashes checked against latest backup manifest. No runtime test, no full link or deployment. Header changes require coherent rebuild of dependent translation units.
 
## Backups/logs
- porting/backups/valve_anim_sync5_hayasaka890_20261208_185327 and porting/logs/valve_anim_sync5_hayasaka890_20261208_185327
- porting/backups/valve_anim_sync5_refine_hayasaka890_20261208_185551 and porting/logs/valve_anim_sync5_refine_hayasaka890_20261208_185551
Final source hashes: 9; mismatches: []
