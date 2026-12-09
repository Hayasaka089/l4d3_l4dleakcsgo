# Viewmodel handedness — 2026-10-29

`cl_righthand 0` selects a mirrored first-person weapon/arms pose on the left;
`cl_righthand 1` restores the authored right-handed pose. Advanced multiplayer
reads and writes the active split-screen player's preference.

The shared `C_BaseViewModel::ShouldFlipModel` now has a Terror-specific branch.
It ignores the CS weapon-script `m_bAllowFlipping` requirement, which retail L4D
scripts do not set. This covers base/predicted viewmodels as well as the Terror
subclass. `CTerrorViewModel` delegates to that decision instead of independently
reading the primary client's ConVar. Local owners resolve their own slot even
outside a viewport guard; ownerless arms inherit the weapon's mirror decision.
Remote observed models fall back to the viewing client's preference.

Changing the ConVar invalidates both viewmodel slots' bone caches, including an
in-eye observed player's viewmodels. Terror also detects a hand-state change
before its arms-addon early return in `CalcViewModelView`. This allows an
existing pose/attachment cache to update without re-equipping the weapon.

The camera-space reflection runs on a draw-local copy of the completed bone
palette. Animation, IK, jiggle and bonemerge caches remain in authored space.
The previous completed-pose pass still changed the persistent cache; follower
setup could then consume a negative-determinant parent or combine cached and
newly solved transforms. That path has been removed rather than adding another
exception for individual bones. Both gun and arms now submit R * B exactly once;
subsequent queries and draws still see the original B. Render-data allocation
keeps the temporary palette alive for queued material contexts.

The reflection includes lateral translation and orientation about the owner's
camera plane. Ownerless arms inherit their parent's transform; local owners use
their own viewport. Muzzle/shell attachment transforms receive the same reflection
before their normal viewmodel-FOV correction. The existing reversed triangle
winding remains active. No 180-degree rotation or bullet-origin change is used.
World models, HUD, model assets and animation sequences remain untouched. All
common-file changes are guarded by TERROR; CS retains its original script policy.

`tests/validate_viewmodel_handedness.py` checks hand ownership/arms consistency,
camera-space reflection math, cache invalidation, draw winding and UI command
routing. Compilation and an actual in-game visual test were not performed.
After building the client, verify single-player and split-screen hand changes,
weapon switching, reload/shove animations, L4D1 and L4D2 arm models, muzzle/shell
attachments and in-eye spectating.
