// Run from the repository root with the bundled standalone Squirrel VM.
// Native bindings are mocked; this validates the Squirrel API, not gameplay.
function printl(s) { print(s + "\n"); }
nativeCalls <- 0;
function __SIWI_RegisterEntity(name, category)
{
    ::nativeCalls++;
    return name != "weapon_rejected";
}
function SpawnEntityFromTable(name, kv)
{
    return { classname = name, keyvalues = kv };
}

dofile("game/shared/terror/SIWIManager/content/scripts/vscripts/siwi/siwi_manager.nut");
dofile("game/shared/terror/SIWIManager/content/scripts/vscripts/siwi/siwi_example.nut");

assert(SIWI.IsRegistered("weapon_siwi_pulse"));
assert(SIWI.IsRegistered("weapon_siwi_tonic"));
assert(SIWI.IsRegistered("weapon_siwi_signal"));
assert(nativeCalls == 3);
assert(!SIWI.LinkEntityToClass("weapon_siwi_pulse", "gun"));
assert(nativeCalls == 3);
assert(!SIWI.LinkEntityToClass("weapon_rejected", "gun"));
assert(!SIWI.IsRegistered("weapon_rejected"));
assert(SIWI.Spawn("weapon_missing", {}) == null);
assert(SIWI.Spawn("weapon_siwi_pulse", {}).classname == "weapon_siwi_pulse");

fired <- 0;
assert(SIWI.LinkEntityToClass("weapon_test", "gun", {
    OnFire = function(e)
    {
        assert(e.classname == "weapon_test");
        assert(e.event == "OnFire");
        if (e.owner != "owner") throw "wrong owner";
        if (e.position != "position") throw "wrong position";
        ::fired++;
    }
}));
__SIWI_Dispatch("weapon_test", "OnFire", null, "owner", null, "position");
__SIWI_Dispatch("weapon_test", "Unknown", null, null, null, null);
__SIWI_Dispatch("weapon_missing", "OnFire", null, null, null, null);
assert(fired == 1);
__SIWI_Dispatch("weapon_siwi_pulse", "OnFire", null, null, null, null);
print("SIWI_SCRIPT_TEST_OK\n");
