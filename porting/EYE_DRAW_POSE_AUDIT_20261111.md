# Eye drawing audit — 2026-11-11

User report: split/distorted eyes on Nick's corpse, also reproducible on living
survivors. Compilation and game launch were not authorized for this pass.

## Evidence

- The deployed gambler eye VMTs, iris VTF and ambient-occlusion VTF match the
  installed L4D2 assets byte for byte. The model contains two valid eyeballs and
  eye meshes associated with those eyeballs. No material values were replaced.
- Local client decompilation `FUN_00616b10` in
  `C:/ReverseEngineering/L4D2/Client/Exports/client.so_ALL_decompiled.cpp`
  resolves the model's `eyes`, `eyes_updown`, `eyes_rightleft`, and `blink`.
  This supports using model data, rather than survivor or map names.
- Valve's published client code establishes the per-entity eye target and the
  ragdoll attachment-relative gaze:
  https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/c_baseflex.cpp
  https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/c_baseanimating.cpp
- The local renderer projects eyes using `m_pBoneToWorld[eyeball->bone]`, while
  the previous client eye-target calculation queried cached attachments.
  `SetupWeights` already receives the matrices used by the current draw.
- The community eye-shader analysis describes split eyes when the geometry and
  the shader's implied eye placement disagree. This is supporting context, not
  proof that every reported symptom has the same cause:
  https://benbickle.com/2014/02/20/source-eyes-taking-a-closer-look/

## Changes

- Terror's `C_BaseFlex` derives the eye attachment from the submitted bone
  matrices. Tools without draw matrices retain the attachment-query fallback.
- Frame-cached eye targets retain attachment-local coordinates and are
  transformed using the current draw's head pose. Flex and phoneme evaluation
  still run once through the existing cache.
- Model replacement invalidates both flex and eye caches.
- Models with eyes and no face controllers receive per-instance eye targets
  and avoid the batch path that cannot apply them.
- Generic client/server ragdolls use the submitted pose for their existing
  neutral eye direction. The previous C_CSRagdoll pose-based implementation is
  retained. `survivor_death_model` receives the shared C_BaseFlex correction.
- No shader constants, model-specific offsets, material values or map checks
  were introduced. Shared changes are guarded by TERROR.

## Validation and remaining limits

Static checks confirmed unchanged non-Terror source behavior, balanced selected
conditional branches, cache initialization/invalidation, and clean whitespace.
A numerical rotation/translation check reproduced the stale world-target
failure and verified pose-relative targets through head rotation and movement.
These checks do not exercise the compiled engine or prove screenshot parity.

Runtime follow-up: inspect both corpse modes, living survivors, pinned survivors,
defibrillator animations, model replacement and camera movement. If the defect
persists, inspect live EyeRefract origin/projection constants and shader binaries
before changing the original materials. No compilation or launch was performed.
