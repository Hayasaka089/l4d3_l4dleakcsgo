# SIWIManager — scripted item and weapon definitions

SIWI is a shared, data-driven extension. One native network class per category
owns simulation; each definition is identified by a script name, not a stock
weapon ID. No concrete native weapon is used as an alias or superclass.

## Files

- siwi_manager.cpp/.h: server factory registration and bounded deferred events.
- siwi_info.cpp/.h: shared parsing of optional SIWI settings.
- siwi_weapons.cpp/.h: generic firearm, native shooting and reload events.
- siwi_items.cpp/.h: generic healing/support consumable and action lifecycle.
- siwi_throwables.cpp/.h: generic throwable, physical projectile and fuse.
- siwi_npc.cpp/.h: NextBotCombatCharacter, body, vision, locomotion, intention, navigation and per-definition abilities.
- siwi_infected.cpp/.h: native player ability and BossZombiePlayerBot, replicated metadata and explicit spawn/selection API.
- siwi_claw.cpp/.h: native generic claw, M1 swing and M2 ability.

The three generic weapon network classes carry a script-name string. Server
factories are installed before map entities spawn and removed after entity
shutdown. All peers must use compatible client/server binaries and install
the same WeaponData and assets. The example content is also staged in
`content/scripts`; the runtime copies live in the game's `scripts` directory.

## Defining content

Create `scripts/weapon_my_mod.txt` with ordinary WeaponData: model paths,
sounds, TextureData, ammo, bucket, animation extension, damage and timing.
Register it during `scripts/vscripts/siwi_register.nut`, or ship a
`scripts/vscripts/siwi_register_addon.nut` with the addon.

```squirrel
SIWI.LinkEntityToClass("weapon_my_mod", "gun", {
    OnFire = function(event) {
        printl(event.classname);
    }
});
```

Categories: gun (bucket 0/1), throwable (bucket 2), item/healing/support
(bucket 3/4). A registration must have a unique lowercase weapon_ classname,
valid scripts and mounted view/world models. Maximum 128 definitions per map.
Registration is allowed only during the startup registration phase, not
mid-match. The runtime uses the engine's existing ammo categories.

Registered entities can be placed by classname, or created using
`SIWI.Spawn(classname, keyvalues)` / the normal entity creation API.
The example defines three optional entities. Uncomment the IncludeScript
line in siwi_register.nut before starting the map to enable them.

## Native events

All callbacks receive a single table:

| Key | Meaning |
|---|---|
| classname | Registered definition |
| event | Event name |
| weapon | Native weapon handle, or null |
| owner | Owner handle, or null |
| subject | Related entity, or null |
| position | Position captured when the event occurred |

All categories: OnSpawn, OnDeploy, OnHolster.
Gun: OnFire, OnReloadStart, OnReloadEnd, OnReloadAbort.
Item: OnUseStart, OnUse, OnUseCancel.
Throwable: OnThrow, OnDetonate.

Events are server-only, deferred until after entity simulation to avoid
prediction duplicates or reentrancy inside combat. They observe committed
actions, not cancellable pre-action hooks. Consumed weapons and expired
projectiles can already be null; use the captured classname and position.

## Optional SIWI block

```text
SIWI
{
    "UseDuration" "1.0"
    "HealAmount" "15"
    "Consume" "1"
    "HoldToUse" "0"
    "FuseTime" "3.0"
    "ProjectileModel" "models/my_mod/projectile.mdl"
}
```

Item fields control the timer, native self-heal and consumption. Support
effects can be implemented in OnUse; no native teammate-targeting or
defibrillation is provided by the generic item at this stage.
Throwable fields control fuse and optional projectile model. OnDetonate is
responsible for the scripted effect; no hard-coded explosion or damage.
Gun fields use existing WeaponData parsing (including Damage, Bullets,
FullAuto, clip size, CycleTime, and spread). Generic guns have magazine
reloads; specialized pump/burst/dual-wield mechanisms are not supplied by
SIWI v1.

## Compatibility and testing

New classnames use script identities instead of new retail numeric weapon
IDs. Inventory/body pose selection uses configured bucket and weapon type.
Existing numeric achievement/statistic tables, automatic Director weapon
spawning, specialized bot item decisions and checkpoint restoration need
live verification before claiming full parity. No special infected
implementation is included.

Do not deploy client/server independently: the shared weapon interface and
network tables changed. Run a complete matching client and server build and
test with installed addon content before multiplayer use.

### Weapon animation profiles (client and server)

SIWI uses the native Terror activity registry and viewmodel animation layers, not
a retail weapon ID. Set a profile in the WeaponData SIWI block: rifle, painpills,
pipebomb, molotov or generic. Choose the profile that matches the actual model.
The default is rifle for guns, painpills for healing items, pipebomb for
throwables and generic for claws.

Override activities by name, as in melee scripts:

    "SIWI"
    {
        "AnimationProfile" "rifle"
        "Animations"
        {
            "Viewmodel"
            {
                "ACT_VM_PRIMARYATTACK" "ACT_VM_PRIMARYATTACK_LAYER"
                "ACT_VM_RELOAD" "ACT_VM_RELOAD_LAYER"
            }
            "Player"
            {
                "ACT_IDLE" "ACT_IDLE_RIFLE"
                "ACT_RUN" "ACT_RUN_RIFLE"
            }
            "Gesture"
            {
                "Fire" "ACT_PRIMARYATTACK_RIFLE"
                "Reload" "ACT_RELOAD_M4"
                "Deploy" "ACT_DEPLOY_RIFLE"
            }
        }
    }

Gesture also accepts FireIdle, FireMoving, ShoveIdle and ShoveMoving.
Use actual activities present in the viewmodel/player model. A script cannot
create a missing skeletal animation. Both multiplayer peers need matching scripts.
No changes to HUD or retail weapon IDs.
