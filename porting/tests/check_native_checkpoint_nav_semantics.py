"""Check retail checkpoint NAV semantics, script consumers and policy fixtures.

This is a source/binary + reference-model regression, not an engine runtime test.
"""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
WIN = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127")
ELF = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
PE = (WIN / "input/server.dll").read_bytes()
export = (WIN / "export/server.dll.txt").read_text(errors="replace")


def native(name):
    a = export.index("----- FUN_" + name + " @")
    return export[a:export.index("----- ", a+6)]


def read_win(addr, size):
    pe = struct.unpack_from("<I", PE, 0x3c)[0]
    count = struct.unpack_from("<H", PE, pe+6)[0]
    sections = pe+24+struct.unpack_from("<H", PE, pe+20)[0]
    rva = addr-0x10000000
    for i in range(count):
        vs, va, sz, raw = struct.unpack_from("<IIII", PE, sections+i*40+8)
        if va <= rva and rva+size <= va+max(vs, sz):
            return PE[raw+rva-va:raw+rva-va+size]
    raise AssertionError(hex(addr))


def f32(addr):
    return struct.unpack("<f", read_win(addr, 4))[0]


def source(path):
    return (ROOT/path).read_bytes().decode("latin1").replace("\r", "")


# Retail query grows a cube around the info_changelevel center.
assert f32(0x105d357c) == 100 and f32(0x105d3c14) == 1000
assert struct.unpack_from("<f", ELF, 0xbebdf0)[0] == 100
assert ELF[0x85b065:0x85b06a] == bytes.fromhex("be0a000000")
assert "fVar4 = fVar4 + DAT_105d357c" in native("102579f0")
# Round-start checkpoint door collection uses asymmetric expanded NAV bounds.
assert f32(0x105d6268) == 50 and f32(0x106018dc) == 71
for fn in ("1025a100", "1025a790"):
    body = native(fn)
    assert "prop_door_rotating_checkpoint" in body
    assert "DAT_105d6268" in body and "DAT_106018dc" in body
    assert "FUN_1019e570(1)" in body
assert "if (iVar2 == 0)" in native("10257630")
# Invalid door handles are skipped, nonclosed extant doors are vetoes.
assert "0x15e8) != 0" in native("10257630")
assert "0x528" in native("102555b0") and ">> 0xb & 1" in native("102555b0")
assert "0x554" in native("10255ef0") and ">> 0xb & 1" in native("10255ef0")
assert f32(0x105d3508) == 10 and abs(f32(0x105d36a0)-.1) < 1e-6
assert f32(0x105d2db4) == 1 and f32(0x105d4b44) == .5
assert "PlayerOutsideCheckpoint" in native("10256930")
assert "PlayerGetInsideCheckPoint" in native("102566b0")
assert "PlayerLockTheDoorCheckPoint" in native("102566b0")
assert "RandomInt(5,8)" in native("102566b0")
assert "cm_VIPTarget" in native("10275d90") and "cm_HealingGnome" in native("10275d90")
assert "explain_need_gnome_to_continue" in native("10275d90")

# Verify source integration, not just named symbols.
area = source("game/server/terror/terror_nav_area.cpp")
mesh = source("game/server/terror/terror_nav_mesh.cpp")
trigger = source("game/server/triggers.cpp")
assert "bounds.lo -= Vector( 50.0f, 50.0f, 50.0f )" in area
assert "bounds.hi += Vector( 50.0f, 50.0f, 71.0f )" in area
assert "bounds.IsOverlapping( doorBounds )" in area
assert "m_doors.IsEmpty()" in area and "door && !door->IsDoorClosed()" in area
assert mesh.count("m_checkpoints[cp]->RefreshDoors();") == 2
assert "radius = 100.0f; radius <= 1000.0f; radius += 100.0f" in mesh
assert "query.IsOverlapping( bounds )" in mesh
occ = trigger.split("bool InfoChangelevel::IsCheckpointOccupant(",1)[1].split("bool InfoChangelevel::MutationAllowsChangelevel",1)[0]
assert occ.index("character->GetLastKnownArea()") < occ.index("HasSpawnAttributes( SPAWN_CHECKPOINT )") < occ.index("PointIsWithin(")
think = trigger.split("void InfoChangelevel::CheckpointThink()",1)[1].split("END_DATADESC()",1)[0]
assert "FindCheckpointForChangelevel( WorldSpaceCenter() )" in think
assert "checkpoint->AreDoorsClosed()" in think
assert "player->IsGhost()" in think and "MOVETYPE_NOCLIP" in think
assert "survivorAtDestination" in think
assert think.index("!eligibleSurvivorInside || !survivorAtDestination || !outside.IsEmpty() || infectedInside") < think.index("MutationAllowsChangelevel()") < think.index("m_bChanging = true;")
assert "0.5f + changelevel_pause_interval.GetFloat()" in think
assert "10.0f + ( entindex() % 10 ) * 0.1f" in trigger

# Reference-model fixtures for the recovered geometry/door/occupancy predicates.
def overlap(a,b):
    return all(a[0][i] <= b[1][i] and a[1][i] >= b[0][i] for i in range(3))


def checkpoint_for(center, bounds):
    for r in range(100,1001,100):
        query = tuple(tuple(c + sign*r for c in center) for sign in (-1,1))
        for i, box in enumerate(bounds):
            if overlap(query,box):
                return i
    return None


def door_set(bounds, boxes):
    lo, hi = bounds
    expanded = (tuple(v-50 for v in lo), tuple(v+d for v,d in zip(hi,(50,50,71))))
    return [i for i, box in enumerate(boxes) if overlap(expanded,box)]


def closed(states):
    return bool(states) and all(s is None or s == "closed" for s in states)


rooms = [((0,0,0),(128,128,8)), ((2000,0,0),(2200,220,16))]
assert checkpoint_for((2100,100,100), rooms) == 1
assert checkpoint_for((5000,0,0), rooms) is None
assert door_set(rooms[1], [((2140,220,16),(2170,270,87)), ((2000,0,88),(2020,10,90)), rooms[0]]) == [0]
assert not closed([]) and closed([None,"closed"]) and not closed(["opening"])
assert not closed(["closing","closed"]) and not closed(["ajar"])


def can_transition(doors, survivors, infected, human_required=True, gnome=True):
    # Port compatibility: at least one survivor must occupy the associated
    # destination component rather than merely the entrance CHECKPOINT.
    alive = [p for p in survivors if p[0] and not p[1]]
    inside = [p for p in alive if p[2] and not p[3]]
    return (closed(doors) and bool(inside) and len(inside)==len(alive)
            and any(p[4] for p in inside) and (not human_required or any(not p[5] for p in inside))
            and not any(live and not ghost and checkpoint for live,ghost,checkpoint in infected) and gnome)

# survivor tuple: alive, ghost, checkpoint, noclip, destination, bot.
human_exit = (True,False,True,False,True,False)
bot_exit = (True,False,True,False,True,True)
human_entry = (True,False,True,False,False,False)
human_out = (True,False,False,False,False,False)
assert can_transition(["closed"],[human_exit,bot_exit],[(True,True,True)])
assert not can_transition(["open"],[human_exit],[])
assert not can_transition(["closed"],[human_entry],[])
assert not can_transition(["closed"],[human_exit,human_out],[])
assert not can_transition(["closed"],[human_exit],[(True,False,True)])
assert not can_transition(["closed"],[bot_exit],[])
assert can_transition(["closed"],[bot_exit],[],human_required=False)
assert not can_transition(["closed"],[human_exit],[],gnome=False)

# Script consumer evidence and live source branches.
assert '"ZombieDontClear"' in native("102edfd0")
assert '"EnforceFinaleNavSpawnRules",1' in native("10275a30")
assert '"ShouldIgnoreClearStateForSpawn",0' in native("1035cd40")
assert '"NumReservedWanderers"' in native("10265730")
assert read_win(0x10359a42, 9) == bytes.fromhex("3bf87f096a01e8c345")
assert ELF[0xbfa5c4:0xbfa5c6] == b"0\x00"
mark = area.split("void TerrorNavArea::MarkAreaCleared(",1)[1].split("void TerrorNavArea::MarkAreaNotCleared",1)[0]
assert mark.index('GetScriptValue( "ZombieDontClear",') < mark.index("m_clearedTimestamp")
zombies = source("game/server/terror/ZombieManager.cpp")
assert 'GetScriptValue( "NumReservedWanderers", director_num_reserved_wanderers.GetInt() )' in zombies
assert "pInfected->SetReservedWandererStatus( reserved <= limit ? 1 : 0 )" in zombies
assert 'GetScriptValue( "EnforceFinaleNavSpawnRules", 1 )' in zombies
assert "enforceFinaleNav && hasFinaleAreas" in zombies
assert 'GetScriptValue( "ShouldIgnoreClearStateForSpawn", 0 )' in zombies
assert "!ignoreClear && area->IsCleared( NULL )" in zombies
print("PASS: retail checkpoint NAV/door geometry, occupancy, speech, gnome gate and script consumers; reference-model fixtures passed.")
