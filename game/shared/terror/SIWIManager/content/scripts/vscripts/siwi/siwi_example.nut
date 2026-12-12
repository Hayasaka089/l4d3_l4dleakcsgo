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
