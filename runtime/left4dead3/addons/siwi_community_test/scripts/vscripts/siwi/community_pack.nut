// SIWI Community Test Pack
// Uses only the native SIWI classes and script APIs registered by the game DLL.

SIWI_CommunityTest <- {
    FlamePatchCooldown = {},

    FindSurvivor = function() {
        local player = null;
        while ((player = Entities.FindByClassname(player, "player")) != null) {
            if (player.IsPlayer() && player.IsSurvivor() && player.GetHealth() > 0)
                return player;
        }
        return null;
    },

    SpawnFirePatch = function(position, owner = null, size = 40, fuel = 2.0) {
        if (position == null)
            return null;

        // SF_FIRE_SMOKELESS | SF_FIRE_NO_GLOW | SF_FIRE_DIE_PERMANENT.
        local fire = SpawnEntityFromTable("env_fire", {
            origin = position,
            firesize = size,
            fireattack = 0.45,
            health = fuel,
            damagescale = 0.35,
            firetype = 0,
            spawnflags = 0xA2
        });

        if (fire != null && fire.IsValid())
            EntFireByHandle(fire, "StartFire", "", 0.0, owner, owner);

        return fire;
    },

    DamageSurvivorsInRadius = function(position, radius, damage, damageType, attacker = null) {
        local count = 0;
        local target = null;
        while ((target = Entities.FindInSphere(target, position, radius)) != null) {
            if (target.IsPlayer() && target.IsSurvivor() && target.GetHealth() > 0) {
                target.TakeDamage(damage, damageType, attacker);
                ++count;
            }
        }
        return count;
    },

    IsInfectedTarget = function(target) {
        if (target == null || !target.IsValid() || target.GetHealth() <= 0)
            return false;
        if (target.IsPlayer())
            return !target.IsSurvivor();
        local classname = target.GetClassname();
        return classname == "infected" || classname == "npc_siwi_sentinel";
    },

    DamageInfectedInRadius = function(position, radius, damage, damageType, attacker = null, excluded = null) {
        local count = 0;
        local target = null;
        while ((target = Entities.FindInSphere(target, position, radius)) != null) {
            if (target != excluded && SIWI_CommunityTest.IsInfectedTarget(target)) {
                target.TakeDamage(damage, damageType, attacker);
                ++count;
            }
        }
        return count;
    },

    GiveLoadout = function(weapon = "weapon_siwi_flamethrower") {
        local player = SIWI_CommunityTest.FindSurvivor();
        if (player == null)
            return false;

        if (!SIWI.IsRegistered(weapon)) return false;
        player.GiveItem(weapon);

        player.GiveItem("weapon_siwi_thermite");
        player.GiveItem("weapon_siwi_field_tonic");
        return true;
    },

    SpawnSentinel = function() {
        local player = SIWI_CommunityTest.FindSurvivor();
        if (player == null)
            return null;

        local position = player.GetOrigin() + player.GetForwardVector() * 180;
        return SIWI.Spawn("npc_siwi_sentinel", { origin = position });
    },

    SpawnInfectedBot = function(name, distance = 480) {
        local player = SIWI_CommunityTest.FindSurvivor();
        if (player == null)
            return null;

        local position = player.GetOrigin() + player.GetForwardVector() * distance;
        return SIWI.SpawnInfected(name, position);
    },

    SpawnMiasmaBot = function() { return SIWI_CommunityTest.SpawnInfectedBot("infected_siwi_miasma", 480); },
    SpawnBruteBot = function() {
        return SIWI_CommunityTest.SpawnInfectedBot("infected_siwi_brute", 560);
    },
    SpawnSnatcherBot = function() { return SIWI_CommunityTest.SpawnInfectedBot("infected_siwi_snatcher", 520); },
    SpawnLeechBot = function() { return SIWI_CommunityTest.SpawnInfectedBot("infected_siwi_leech", 460); },
    SpawnScreecherBot = function() { return SIWI_CommunityTest.SpawnInfectedBot("infected_siwi_screecher", 620); },

    // Explicit orders temporarily take control away from the autonomous profile.
    OrderInfectedBotToTarget = function(bot, target) {
        if (bot == null || !bot.IsValid() || target == null || !target.IsValid())
            return false;
        SIWI.SetAutoTarget(bot, false);
        return SIWI.SetTarget(bot, target);
    },
    OrderInfectedBotToMove = function(bot, position) {
        if (bot == null || !bot.IsValid() || position == null)
            return false;
        SIWI.SetAutoTarget(bot, false);
        return SIWI.MoveTo(bot, position);
    },
    ResumeInfectedBotAI = function(bot) {
        return bot != null && bot.IsValid() && SIWI.SetAutoTarget(bot, true);
    },
    StopInfectedBot = function(bot) {
        return bot != null && bot.IsValid() && SIWI.Stop(bot);
    },
    UseInfectedBotPower = function(bot, power, target = null) {
        return bot != null && bot.IsValid() && SIWI.UseAbility(bot, power, target);
    },

    SelectMiasma = function(player) {
        return SIWI.SelectInfected(player, "infected_siwi_miasma");
    },

    SelectBrute = function(player) {
        return SIWI.SelectInfected(player, "infected_siwi_brute");
    },

    Help = function() {
        printl("[SIWI Community Test] Console commands:");
        printl("  script SIWI_CommunityTest.GiveLoadout()");
        printl("  script SIWI_CommunityTest.SpawnSentinel()");
        printl("  script SIWI_CommunityTest.SpawnMiasmaBot()");
        printl("  script SIWI_CommunityTest.SpawnBruteBot()");
        printl("  script SIWI_CommunityTest.SpawnSnatcherBot()");
        printl("  script SIWI_CommunityTest.SpawnLeechBot()");
        printl("  script SIWI_CommunityTest.SpawnScreecherBot()");
        printl("  script SIWI_CommunityTest.OrderInfectedBotToTarget(bot, survivor)");
        printl("  script SIWI_CommunityTest.OrderInfectedBotToMove(bot, position)");
        printl("  script SIWI_CommunityTest.ResumeInfectedBotAI(bot)");
        printl("  script SIWI_CommunityTest.StopInfectedBot(bot)");
        printl("  script SIWI_CommunityTest.UseInfectedBotPower(bot, \"power_id\", survivor)");
        printl("  script SIWI_CommunityTest.SelectMiasma(GetListenServerHost())  // dead human infected in Versus");
        printl("  script SIWI_CommunityTest.SelectBrute(GetListenServerHost())   // dead human infected in Versus");
    }
};

// Flamethrower: automatic SIWI gun + server-authoritative burn trace and short ground fires.
SIWI.LinkEntityToClass("weapon_siwi_flamethrower", "gun", {
    OnFire = function(e) {
        local owner = e.owner;
        if (owner == null || !owner.IsValid() || !owner.IsPlayer() || !owner.IsSurvivor())
            return;

        local start = owner.EyePosition();
        local forward = owner.EyeAngles().Forward();
        local trace = {
            start = start,
            end = start + forward * 420,
            ignore = owner
        };

        if (!TraceLine(trace))
            return;

        DispatchParticleEffect("weapon_molotov_thrown", start + forward * 28, forward);

        if (!trace.hit)
            return;

        DispatchParticleEffect("env_fire_small", trace.pos, Vector(0, 0, 1));

        local hit = trace.enthit;
        if (SIWI_CommunityTest.IsInfectedTarget(hit))
            hit.TakeDamage(3, 8, owner); // DMG_BURN

        local now = Time();
        local ownerIndex = owner.GetEntityIndex();
        if (!(ownerIndex in SIWI_CommunityTest.FlamePatchCooldown) ||
            now - SIWI_CommunityTest.FlamePatchCooldown[ownerIndex] > 0.8) {
            SIWI_CommunityTest.FlamePatchCooldown[ownerIndex] <- now;
            SIWI_CommunityTest.SpawnFirePatch(trace.pos, owner, 30, 1.35);
        }
    },
    OnReloadEnd = function(e) {
        printl("[SIWI] Flamethrower fuel magazine reloaded.");
    }
});

// Arc Carbine: hits the traced infected and chains a smaller shock to nearby infected actors.
SIWI.LinkEntityToClass("weapon_siwi_arc_carbine", "gun", {
    OnFire = function(e) {
        local owner = e.owner;
        if (owner == null || !owner.IsValid() || !owner.IsPlayer() || !owner.IsSurvivor())
            return;

        local start = owner.EyePosition();
        local forward = owner.EyeAngles().Forward();
        local trace = {
            start = start,
            end = start + forward * 1800,
            ignore = owner
        };

        if (!TraceLine(trace) || !trace.hit || trace.enthit == null)
            return;

        DispatchParticleEffect("impact_ricochet", trace.pos, forward);
        local target = trace.enthit;
        if (SIWI_CommunityTest.IsInfectedTarget(target)) {
            target.TakeDamage(9, 256, owner); // DMG_SHOCK
            SIWI_CommunityTest.DamageInfectedInRadius(trace.pos, 72, 3, 256, owner, target);
        }
    }
});

// Thermite canister: native SIWI grenade projectile, then a small cross-shaped area-denial burn.
SIWI.LinkEntityToClass("weapon_siwi_thermite", "throwable", {
    OnThrow = function(e) {
        printl("[SIWI] Thermite canister thrown.");
    },
    OnDetonate = function(e) {
        local center = e.position;
        SIWI_CommunityTest.SpawnFirePatch(center, e.owner, 52, 4.0);
        SIWI_CommunityTest.SpawnFirePatch(center + Vector(42, 0, 0), e.owner, 36, 3.0);
        SIWI_CommunityTest.SpawnFirePatch(center + Vector(-42, 0, 0), e.owner, 36, 3.0);
        SIWI_CommunityTest.SpawnFirePatch(center + Vector(0, 42, 0), e.owner, 36, 3.0);
        SIWI_CommunityTest.SpawnFirePatch(center + Vector(0, -42, 0), e.owner, 36, 3.0);
        DispatchParticleEffect("env_fire_small", center, Vector(0, 0, 1));
    }
});

// Native belt item; heal amount and use duration come from WeaponData.
SIWI.LinkEntityToClass("weapon_siwi_field_tonic", "healing", {
    OnUse = function(e) {
        printl("[SIWI] Field tonic consumed.");
    }
});

// Register each claw before its infected definition. Each infected chooses its own claw here.
SIWI.RegisterClaw("weapon_siwi_miasma_claw", {
    OnHit = function(e) {
        printl("[SIWI] Miasma talons hit.");
    }
});

SIWI.RegisterClaw("weapon_siwi_brute_claw", {
    OnHit = function(e) {
        printl("[SIWI] Brute knuckles hit.");
    }
});
SIWI.RegisterClaw("weapon_siwi_snatcher_claw");
SIWI.RegisterClaw("weapon_siwi_leech_claw");
SIWI.RegisterClaw("weapon_siwi_screecher_claw");

// Miasma: area-control special; the cloud can be used by a human or the SIWI bot.
SIWI.RegisterInfected("infected_siwi_miasma", {
    Claw = "weapon_siwi_miasma_claw"
}, {
    OnAbility_spore_bind = function(e) {
        DispatchParticleEffect("boomer_vomit", e.position, Vector(0, 0, 1));
    },
    OnAbilityStart_spore_burst = function(e) {
        DispatchParticleEffect("boomer_vomit", e.position, Vector(0, 0, 1));
    },
    OnAbility_spore_burst = function(e) {
        SIWI_CommunityTest.DamageSurvivorsInRadius(e.position, 150, 7, 131072, e.actor); // DMG_POISON
        DispatchParticleEffect("boomer_vomit", e.position, Vector(0, 0, 1));
    },
    OnAbilityTick_spore_burst = function(e) {
        SIWI_CommunityTest.DamageSurvivorsInRadius(e.position, 150, 4, 131072, e.actor);
    },
    OnAbilityEnd_spore_burst = function(e) {
        printl("[SIWI] Miasma spore burst ended.");
    }
});

// Brute: high-health brawler with a movement burst and an independent ground slam.
SIWI.RegisterInfected("infected_siwi_brute", {
    Claw = "weapon_siwi_brute_claw"
}, {
    OnAbility_charge = function(e) {
        DispatchParticleEffect("impact_ricochet", e.position, Vector(0, 0, 1));
    },
    OnAbilityTouch_charge = function(e) {
        if (e.subject != null && e.subject.IsValid() && e.subject.IsPlayer() && e.subject.IsSurvivor())
            e.subject.TakeDamage(15, 128, e.actor); // DMG_CLUB
    },
    OnAbility_ground_slam = function(e) {
        SIWI_CommunityTest.DamageSurvivorsInRadius(e.position, 150, 26, 128, e.actor);
        DispatchParticleEffect("impact_ricochet", e.position, Vector(0, 0, 1));
    }
});

SIWI.RegisterInfected("infected_siwi_snatcher", {
    Claw = "weapon_siwi_snatcher_claw"
});
SIWI.RegisterInfected("infected_siwi_leech", {
    Claw = "weapon_siwi_leech_claw"
});
SIWI.RegisterInfected("infected_siwi_screecher", {
    Claw = "weapon_siwi_screecher_claw"
}, {
    OnAbility_alarm = function(e) {
        // Native director retains control over mob limits and timing.
        Director.PlayMegaMobWarningSounds();
        Director.ResetMobTimer();
    }
});

// Generic NextBotCombatCharacter: not a player special and not a retail-special subclass.
SIWI.RegisterNPC("npc_siwi_sentinel", {
    OnSpawn = function(e) {
        if (e.actor != null && e.actor.IsValid())
            SIWI.SetAutoTarget(e.actor, true);
    },
    OnSight = function(e) {
        if (e.actor != null && e.actor.IsValid() && e.subject != null && e.subject.IsValid())
            SIWI.SetTarget(e.actor, e.subject);
    },
    OnAbility_bash = function(e) {
        if (e.subject != null && e.subject.IsValid())
            e.subject.TakeDamage(12, 128, e.actor); // DMG_CLUB
    },
    OnDeath = function(e) {
        printl("[SIWI] Sentinel NextBot removed.");
    }
});

PrecacheParticleSystem("weapon_molotov_thrown");
PrecacheParticleSystem("env_fire_small");
PrecacheParticleSystem("impact_ricochet");
PrecacheParticleSystem("boomer_vomit");

local names = [
    "weapon_siwi_flamethrower", "weapon_siwi_arc_carbine",
    "weapon_siwi_thermite", "weapon_siwi_field_tonic",
    "weapon_siwi_miasma_claw", "weapon_siwi_brute_claw",
    "weapon_siwi_snatcher_claw", "weapon_siwi_leech_claw", "weapon_siwi_screecher_claw",
    "infected_siwi_miasma", "infected_siwi_brute", "infected_siwi_snatcher",
    "infected_siwi_leech", "infected_siwi_screecher", "npc_siwi_sentinel"
];
foreach (name in names)
    printl("[SIWI Community Test] " + (SIWI.IsRegistered(name) ? "OK " : "FAILED ") + name);
