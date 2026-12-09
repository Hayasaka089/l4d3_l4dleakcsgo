# Ammo pack restoration

Mapper-only backpack consumable: weapon_ammo_pack, and weapon_ammo_pack_spawn.
Add left4dead3/ammo_pack.fgd to Hammer alongside the normal game FGD.
Console: give ammo_pack (or give weapon_ammo_pack if the console wrapper requires the full classname).

Hold primary attack for three seconds. The pack fills the primary firearm's magazine and reserve to that weapon's configured maxima, then is consumed. It uses slot 3 (medkit/backpack). It does not heal, change health stats, or create an upgrade-ammo box. Release attack, switch weapons, leave the ground, become incapacitated/captured/staggered/stunned, or lose the eligible firearm to cancel without consumption. Full ammo or no primary firearm prevents starting. Firearms without a finite reserve are ineligible; melee/chainsaw/pistols do not consume the pack. Secondary attack shoves.

Duration: ammo_pack_use_duration (replicated, default 3). Existing explosive upgrade-pack world/view models and weapon sprites; icon_equip_ammopack_small for progress. Uses ACT_VM_HELPINGHAND_EXTEND/RETRACT and the survivor USE_UPGRADEPACK activity. Reuses Player.AmmoPackUse. English and Spanish/Latam weapon/progress text in staged and playable resources. Existing manifest and fixed spawn registration retained; no random loot pool changes and no new source files/VPC entries needed.

This implements the requested beta-inspired mechanic; it does not claim an exact recovered beta implementation. No compilation or in-game verification, per user instruction. Verify pickup/replacement, held use/cancel, primary ammo maxima, progress/model animation, consumption and map spawn count after compiling both client and server.

Console reference supplied by user: ammo_pack_use_duration = 3 (cheat, replicated); ammo_ammo_pack_max = 1 (replicated). The latter now controls a dedicated AMMO_TYPE_AMMO_PACK, appended after existing ammo types to preserve indices. Both staged/playable weapon scripts use it. Inventory remains one backpack item; this reserve cvar does not create extra inventory slots.

## Teammate use and camera (2026-11-01)

Primary attack refills self; held secondary attack refills the aimed teammate using the medkit target trace. Both refill the recipient primary weapon clip and reserve, consuming the owner pack only on completion. Range, visibility, survivor state and active weapon are checked; full ammunition does not consume the pack. The actor uses the medkit external camera and self/friend animation; the recipient keeps their own view. Added receiving/giving progress labels in English, Spanish and Latin American Spanish. Source review only; no compilation or gameplay validation requested.
