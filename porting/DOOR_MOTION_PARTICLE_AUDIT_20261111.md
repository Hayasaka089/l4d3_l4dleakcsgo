# Door shove motion and particle ownership — 2026-11-11

Source changes only. No compilation or game launch, as requested. Runtime confirmation remains required.

## Door blocked by a common

The previous door contact repair delivers OnShoved, but the shove adapter stopped locomotion and supplied a synthetic velocity. Ground locomotion clears that velocity when no movement is requested, leaving the common in the opening despite the visible reaction.

Retail server.so: InfectedShoved::OnStart is at ELF 0xa0bcf0 (Ghidra FUN_00a1bcf0; derived RTTI vtable 0xd12b48, slot 44). Instruction 0xa0c02d supplies activity flag 1: MOTION_CONTROLLED_XY. Original common animation models contain authored horizontal displacement in the shove sequences, including backward, forward and side reactions.

StartShoveActivity now enables that flag. InfectedShoved no longer applies its synthetic impulse/braking while animation controls XY. The existing ZombieBotBody::UpdateAnimationMotion samples GetIntervalMovement and applies it through collision-aware locomotion DriveTo. This repairs the displacement that allows a blocked door to resume; it does not force the door through geometry or introduce map-specific behavior.

Flag definition reference: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/server/NextBot/NextBotBodyInterface.h

## Particle restoration

Recovered the A–Z impact material table from retail client.so at ELF 0xbd8920 and checked all 26 entries. The 14 distinct nonempty particle names exist in mounted original PCFs. Material K is impact_mud, not inherited impact_snow. Extended material slots after puddle use the original concrete default rather than the inherited mud/sandbarrel entries.

Removed automatic Terror precaches belonging to unused CS:GO C4, decoy and sensor grenade features, plus obsolete snow/snow_outer and slime splash requests. Other game branches retain their previous code.

Terror dissolve uses the existing legacy renderer, rather than requesting a missing standalone dissolve PCF. Inferno no longer requests the absent extinguish_fire effect for an ignition that failed. Missing green blood PCFs use the existing colored blood sprite renderer. No unrelated stock particle names were assigned as substitutes.

Legacy renderer references:
- https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/client/c_entitydissolve.cpp
- https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/client/fx_blood.cpp

Together with the preceding EnvSpark/bloodspray repair, 17 distinct unknown particle names in the supplied full log have audited handling paths.

## Remaining custom asset

weapon_melee_blur_tennis_racquet is authored in game/left4dead3/models/weapons/melee/v_tennis_racquet.mdl. It is not a CS:GO request. No matching definition was found in loose project PCFs, original L4D2 VPK layers or directory trees of the 175 installed addon VPKs. The original model package's particle resource is still needed. The authored event was preserved; no arbitrary bat trail alias or suppression was added.

## Verification

- Native instruction and vtable assertions passed.
- Selected Terror/non-Terror branches have balanced braces in nine shared particle files; non-Terror code matches HEAD after removing comments/whitespace.
- All 26 impact entries matched the retail table; all 14 referenced systems were found in original mounted PCFs.
- Focused git diff --check passed.
- These checks do not establish compilation or runtime behavior. Verify opening a common-blocked door, normal closing/reopening, mud impacts and the affected map sparks in-game after building.
