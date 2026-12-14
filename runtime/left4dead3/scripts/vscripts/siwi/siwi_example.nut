SIWI.LinkEntityToClass("weapon_siwi_pulse", "gun", {
    OnFire = function(event) {
        printl("[SIWI] pulse fired: " + event.classname);
    },
    OnReloadEnd = function(event) {
        printl("[SIWI] pulse reload completed");
    }
});

SIWI.LinkEntityToClass("weapon_siwi_tonic", "healing", {
    OnUse = function(event) {
        if (event.owner != null && event.owner.IsValid())
            printl("[SIWI] tonic used");
    }
});

SIWI.LinkEntityToClass("weapon_siwi_signal", "throwable", {
    OnThrow = function(event) {
        printl("[SIWI] signal thrown");
    },
    OnDetonate = function(event) {
        printl("[SIWI] signal expired at " + event.position);
    }
});

SIWI.RegisterClaw("weapon_siwi_stalker_claw");
SIWI.RegisterInfected("infected_siwi_example", { Claw = "weapon_siwi_stalker_claw" }, {
    OnCaptureStart_pin = function(event) {
        if (event.subject != null && event.subject.IsValid())
            EmitSoundOn("SIWI.Menu.Select", event.subject);
    }
});
