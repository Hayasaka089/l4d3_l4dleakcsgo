"""Execute production class admission against native ELF reservation semantics.

Does not compile or launch the game. The fixture compiles only the actual
CTerrorPlayer::IsClassOverLimit method extracted from TerrorPlayer.cpp.
"""
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
PLAYER = (ROOT / "game/server/terror/TerrorPlayer.cpp").read_text(encoding="latin1")
MANAGER = (ROOT / "game/server/terror/ZombieManager.cpp").read_text(encoding="latin1")
ELF = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()


def method(text, signature):
    start = text.index(signature)
    begin = text.index("{", start)
    depth = 1
    end = begin + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


# Source mapping is Ghidra address - 0x10000; the raw ELF is loaded at 0.
# The native flag at ELF 0x9a2e53 is true for IsClassOverLimit;
# the Director callback at 0x87aa30 sets it to false at ELF 0x86aa71.
assert ELF[0x9a2e53:0x9a2e57] == bytes.fromhex("c645e401")
assert ELF[0x960c28:0x960c32] == bytes.fromhex("8b45088d349083460c01")
assert ELF[0x960c32:0x960c49].find(bytes.fromhex("83462401")) >= 0
assert ELF[0x9a2e89:0x9a2e8d] == bytes.fromhex("03548624")

# These are proven direct script-value reads still awaiting their native
# consumer reconstruction. Keep their addresses visible for the Director
# workstream; merely finding a script key does not establish its behavior.
for call, target, key in (
    (0x9b6bfb, 0x868c20, b"ZombieGhostDelayMin\0"),
    (0x9b6c23, 0x868c20, b"ZombieGhostDelayMax\0"),
    (0x9b6d0b, 0x868c20, b"TankRunSpawnDelay\0"),
    (0xa4e0c8, 0x868c20, b"SpawnBehindSurvivorsDistance\0"),
    (0xa4e109, 0x868c20, b"SpawnBehindSurvivorsDistance\0"),
):
    assert ELF[call] == 0xe8
    assert call + 5 + struct.unpack_from("<i", ELF, call + 1)[0] == target
    assert key in ELF

admission = method(MANAGER, "bool ZombieManager::CanSpawnSpecial(")
assert "!p->IsZombie() || !p->IsAlive()" in admission
assert "p == ignore" in admission
assert "++ofClass" in admission and "++total" in admission
assert "occupied &= occupied - 1" in admission
ghost = method(PLAYER, "bool CTerrorPlayer::BecomeGhost(")
assert ghost.count("!IsClassOverLimit(") == 2
assert "CanSpawnSpecial( candidate, this )" in ghost
assert 'AutoSpawnInfectedGhosts()' in method(PLAYER, "void CTerrorPlayer::OnPreThinkGhostState(")

native_method = method(PLAYER, "bool CTerrorPlayer::IsClassOverLimit(")
fixture = r'''
#include <cassert>
#include <cstring>
#include <initializer_list>
#define ZOMBIE_CLASS_SMOKER 1
#define ZOMBIE_CLASS_BOOMER 2
#define ZOMBIE_CLASS_HUNTER 3
#define ZOMBIE_CLASS_SPITTER 4
#define ZOMBIE_CLASS_JOCKEY 5
#define ZOMBIE_CLASS_CHARGER 6
struct Globals { int maxClients = 0; } globals, *gpGlobals = &globals;
struct CTerrorPlayer {
    bool zombie = true, alive = true;
    int cls = 1;
    bool IsZombie() const { return zombie; }
    bool IsAlive() const { return alive; }
    int GetZombieClass() const { return cls; }
    bool IsClassOverLimit(int);
};
CTerrorPlayer* roster[16] = {};
CTerrorPlayer* UTIL_PlayerByIndex(int i) { return roster[i-1]; }
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p) { return p; }
int classLimit[6] = { 1,1,1,1,1,1 };
struct ConVarRef {
    int idx;
    explicit ConVarRef(const char* name) {
        const char* names[6] = {"z_versus_smoker_limit", "z_versus_boomer_limit", "z_versus_hunter_limit", "z_versus_spitter_limit", "z_versus_jockey_limit", "z_versus_charger_limit"};
        idx = -1;
        for (int i=0; i<6; ++i) if (!std::strcmp(names[i],name)) idx = i;
    }
    bool IsValid() const { return idx >= 0; }
    int GetInt() const { return classLimit[idx]; }
};
'''+native_method+r'''
void set_roster(std::initializer_list<CTerrorPlayer*> players) {
    gpGlobals->maxClients = (int)players.size();
    int index = 0;
    for (auto *player : players) roster[index++] = player;
}
int main() {
    CTerrorPlayer current{true,false,2};
    CTerrorPlayer dead{true,false,1};
    CTerrorPlayer ghost{true,true,1};
    CTerrorPlayer outsider{false,true,1};
    set_roster({&dead, &outsider});
    assert(current.IsClassOverLimit(1));     // dead reserved class slot
    assert(!current.IsClassOverLimit(3));
    set_roster({&ghost});
    assert(current.IsClassOverLimit(1));     // living ghost reserves its class
    set_roster({&outsider});
    assert(!current.IsClassOverLimit(1));    // spectators do not reserve
    classLimit[0] = 2;
    set_roster({&dead});
    assert(!current.IsClassOverLimit(1));
    set_roster({&dead, &ghost});
    assert(current.IsClassOverLimit(1));
    classLimit[0] = 1;
    CTerrorPlayer h{true,true,3}, j{true,true,5}, c{true,true,6};
    set_roster({&h, &j, &c});
    assert(current.IsClassOverLimit(1));     // 3 live dominators
    dead.cls = 6;
    set_roster({&h, &j, &dead});
    assert(!current.IsClassOverLimit(1));    // dead dominator does not count
    set_roster({&h, &j, &c});
    assert(!current.IsClassOverLimit(2));    // Boomer not a dominator
    set_roster({&current});
    assert(current.IsClassOverLimit(2));     // native iterator includes self
    assert(!current.IsClassOverLimit(7));    // outside 1..6 bypasses limits
}
'''
with tempfile.TemporaryDirectory(prefix="ghost_class_reservation_") as td:
    source = Path(td) / "reservation.cpp"
    exe = Path(td) / "reservation.exe"
    source.write_text(fixture)
    compiler = "C:/Program Files/LLVM/bin/clang++.exe"
    subprocess.run([compiler, "-std=c++17", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    "-Wall", "-Wextra", "-Werror", str(source), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: native ELF reservation/live counters, production IsClassOverLimit executable fixture, ghost admissions, NPC live policy, auto ghost gate")
