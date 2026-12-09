"""Validate native campaign/nav input contracts and their port adapters."""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_native_outputs import RETAIL

binary = RETAIL.read_bytes()

def string(at):
    return binary[at:binary.index(b"\0", at)].decode("ascii")

def record(at, member, name, handler):
    typ, mem, offset, flags, ext, ops, fn = struct.unpack_from("<7I", binary, at)
    assert (typ, offset, flags, ops, fn) == (0, 0, 0x80001, 0, handler)
    assert string(mem) == member and string(ext) == name

def code(at, hex_bytes):
    expected = bytes.fromhex(hex_bytes)
    assert binary[at:at + len(expected)] == expected, hex(at)

def call(at, target):
    assert binary[at] == 0xe8
    assert at + 5 + struct.unpack_from("<i", binary, at + 1)[0] == target

def source(path):
    return (ROOT / path).read_bytes().decode("latin1").replace("\r", "")

record(0xf4eb60, "InputRefreshInitialSpawnPositions", "RefreshInitialSpawnPositions", 0x874dc0)
record(0xf4e400, "OnCheckpointDoorOpened", "CheckpointDoorOpened", 0x854e70)
record(0xf4e440, "OnCheckpointDoorClosed", "CheckpointDoorClosed", 0x8568b0)
record(0xf439e0, "InputPlayerClose", "PlayerClose", 0x7d3840)

# Generic survivor selection, teleport, nav invalidation, then ghost relocation.
call(0x874df2, 0x8828f0)
code(0x874e25, "c7042408000000")
call(0x874e2c, 0x8f1150)
code(0x874e49, "ff90dc010000")
code(0x874e54, "ff9034050000")
call(0x874ea4, 0x87c8b0)
code(0x874ec2, "c744240401000000")
call(0x874ecd, 0x9b7570)
code(0x9b7587, "ff9058050000")

# Checkpoint endpoint notification and occupant reevaluation.
code(0x854ea1, "c680aa05000001")
call(0x854edd, 0x859b00)
call(0x856b4b, 0x856050)
code(0x856a23, "ff9058050000")
for radius, lookup, notify in ((0x7d5c5f, 0x7d5c7a, 0x7d5cf7),
                               (0x7d6fef, 0x7d700a, 0x7d7087)):
    assert struct.pack("<f", 2000.0) in binary[radius:lookup]
    call(lookup, 0x66cf70)
    assert binary[notify:notify + 2] == bytes.fromhex("ffd0")

# PlayerClose follows master, honors ignore-use and dispatches direction 2.
code(0x7d3855, "f6814901000080")
code(0x7d3887, "c744240c02000000")
code(0x7d389f, "ff90c0040000")
call(0x7e5058, 0x7e4600)

director = source("game/server/terror/Director/info_director.cpp")
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "RefreshInitialSpawnPositions", InputRefreshInitialSpawnPositions )' in director
assert "RefreshInitialSurvivorSpawnPositions();" in director
camera = source("game/server/terror/SurvivorCamera.cpp")
refresh = camera.split("void RefreshInitialSurvivorSpawnPositions()", 1)[1].split("static const int SURVIVOR_POSITION_HIDEHUD", 1)[0]
assert "TEAM_SURVIVOR && player->IsAlive()" in refresh
assert refresh.index("SelectSurvivorSpawnPosition( player, false )") < refresh.index("player->Teleport( &origin, &angles, NULL )")
assert refresh.index("player->Teleport( &origin, &angles, NULL )") < refresh.index("player->ClearLastKnownArea()")
assert refresh.index("player->ClearLastKnownArea()") < refresh.index("player->WarpGhostToInitialPosition( false )")
assert "player->IsZombie() && player->IsGhost()" in refresh
assert "SetParent(" not in refresh and "FL_FROZEN" not in refresh

props = source("game/server/props.cpp")
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "PlayerClose", InputPlayerClose )' in props
close = props.split("void CBasePropDoor::InputPlayerClose(", 1)[1].split("#endif", 1)[0]
assert "door->GetMaster()" in close and "SF_DOOR_IGNORE_USE" in close
assert "door->m_bFirstBlocked && !door->IsDoorLocked()" in close
assert "door->IsDoorOpen() && door->HasSpawnFlags( SF_DOOR_USE_CLOSES )" in close
assert "door->OnUse( inputdata.pActivator, inputdata.pCaller, USE_SET, 0.0f )" in close
assert "InputClose(" not in close
for state in ("Opened", "Closed"):
    assert props.index("BaseClass::OnDoor" + state + "();", props.index("class CPropDoorRotatingCheckpoint")) < props.index('NotifyCheckpoint( "CheckpointDoor' + state + '" )')
assert '"info_changelevel", WorldSpaceCenter(), 2000.0f' in props
assert "checkpoint->AcceptInput( input, GetActivator(), this, value, 0 )" in props

trigger = source("game/server/triggers.cpp")
for state in ("Opened", "Closed"):
    assert 'DEFINE_INPUTFUNC( FIELD_VOID, "CheckpointDoor' + state + '", OnCheckpointDoor' + state + ' )' in trigger
opened = trigger.split("void InfoChangelevel::OnCheckpointDoorOpened", 1)[1].split("void InfoChangelevel::OnCheckpointDoorClosed", 1)[0]
closed = trigger.split("void InfoChangelevel::OnCheckpointDoorClosed", 1)[1].split("void InfoChangelevel::CheckpointThink", 1)[0]
assert "m_bCheckpointDoorOpen = true;" in opened
assert closed.index("m_bCheckpointDoorOpen = false;") < closed.index("CheckpointThink();")
assert "ChangeLevel(" not in closed and "ChangeLevel(" not in opened
think = trigger.split("void InfoChangelevel::CheckpointThink()", 1)[1].split("END_DATADESC()", 1)[0]
assert think.index("if ( !foundDoor || m_bCheckpointDoorOpen )") < think.index("m_bChanging = true;")
assert "player->IsGhost()" in think and "!player->IsAlive() || player->IsGhost()" in think
assert think.index("TerrorIsMapValid( STRING(m_map) )") < think.index("m_bChanging = true;")

fgd = source("runtime/maptools/bin/left4dead2.fgd")
for name in ("RefreshInitialSpawnPositions", "CheckpointDoorOpened", "CheckpointDoorClosed"):
    assert "input " + name + "(void)" in fgd
fgd = source("runtime/maptools/bin/base.fgd")
assert "input PlayerClose(void)" in fgd and "input PlayerOpen(void)" in fgd
print("PASS: native campaign/nav input records, call paths and source/FGD adapters.")
