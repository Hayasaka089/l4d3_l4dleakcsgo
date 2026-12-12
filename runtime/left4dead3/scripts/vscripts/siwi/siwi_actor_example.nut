// Opt-in example: include at registration time only.
// Stock Hunter assets are visual placeholders, not a Hunter class alias.
SIWI.RegisterNPC("npc_siwi_example", {
    OnSpawn = function(e) {
        if (e.actor != null && e.actor.IsValid())
            SIWI.SetAutoTarget(e.actor, true);
    },
    OnSight = function(e) {
        if (e.actor != null && e.actor.IsValid() && e.subject != null && e.subject.IsValid())
            SIWI.SetTarget(e.actor, e.subject);
    },
    OnAbility_pulse = function(e) {
        if (e.actor != null && e.actor.IsValid() && e.subject != null && e.subject.IsValid())
            e.subject.TakeDamage(10, 128, e.actor);
    }
});

SIWI.RegisterClaw("weapon_siwi_stalker_claw", {
    OnHit = function(e) {
        if (e.subject != null && e.subject.IsValid())
            printl("[SIWI] claw hit");
    }
});

SIWI.RegisterInfected("infected_siwi_example", {
    Claw = "weapon_siwi_stalker_claw"
}, {
    OnAbility = function(e) {
        if (e.ability == "pulse" && e.actor != null && e.actor.IsValid() && e.subject != null && e.subject.IsValid())
            e.subject.TakeDamage(15, 128, e.actor);
    },
    OnAbilityCancel = function(e) {
        printl("[SIWI] " + e.ability + " cancelled");
    }
});
