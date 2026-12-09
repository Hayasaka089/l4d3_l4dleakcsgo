"""Compare native L4D2 death-state table and the TERROR implementation. Read-only."""
from pathlib import Path
import re
import struct
ROOT = Path(__file__).resolve().parents[2]
server = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
client = Path("C:/ReverseEngineering/L4D2/Client/Binary/client.so").read_bytes()
native = Path("C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp").read_text(encoding="utf-8")

def native_function(address):
    name = f"//===== FUN_{address:08x}"
    start = native.index(name)
    return native[start:native.find("//===== ", start + len(name))]

def source(name):
    return (ROOT / name).read_bytes().decode("latin1").replace("\r\n", "\n")

def branch(text, name):
    body = text.split(name + "\n{", 1)[1]
    return body.split("#ifdef TERROR", 1)[1].split("#endif", 1)[0]

# Original pointers are eight-word C++ member-function records, not guessed names.
for offset, state, enter, leave, think in [
    (0xf1d700, 4, 0x643790, 0x640ea0, 0x64a3b0),
    (0xf1d720, 5, 0x642790, 0x640ec0, 0x64a520),
    (0xf1d740, 6, 0x6412a0, 0, 0x640ee0),
]:
    row = struct.unpack_from("<8I", server, offset)
    assert row[0] == state and row[2] == enter and row[4] == leave and row[6] == think
assert struct.unpack_from("<f", server, 0xbfd950)[0] == 6.0
assert struct.unpack_from("<f", server, 0xbebe08)[0] == 20.0
anim_native = native_function(0x65a3b0)
assert "_DAT_00c0d950" in anim_native and "FUN_0065a070(param_1,5)" in anim_native
wait_native = native_function(0x65a520)
assert "0x41000000,0x41000000" in wait_native  # two 8.0 arguments
assert "FUN_0065a070(param_1,6)" in wait_native
assert "m_nButtons" not in wait_native
# StartReplayMode is this actual virtual call on the original Terror player.
assert struct.unpack_from("<I", server, 0xd0b6a8 + 0x684)[0] == 0x650c00
assert b"Kill Cam Replay\0" in server

cs = source("game/server/cstrike15/cs_player.cpp")
anim = branch(cs, "void CCSPlayer::State_PreThink_DEATH_ANIM()")
assert "gpGlobals->curtime >= m_flDeathTime + 6.0f" in anim
assert "State_Transition( STATE_DEATH_WAIT_FOR_KEY )" in anim
wait = branch(cs, "void CCSPlayer::State_PreThink_DEATH_WAIT_FOR_KEY()")
assert "StartReplayMode( 8.0f, 8.0f, target->entindex() )" in wait
assert "State_Transition( STATE_OBSERVER_MODE )" in wait
for body in [anim, wait]:
    assert "STATE_GUNGAME_RESPAWN" not in body
    assert "mp_use_respawn_waves" not in body
    assert "IsAbleToInstantRespawn" not in body
enter = branch(cs, "void CCSPlayer::State_Enter_DEATH_ANIM()")
assert "mp_forcecamera" not in enter and "m_bKilledByHeadshot" not in enter
observer = branch(cs, "void CCSPlayer::State_Enter_OBSERVER_MODE()")
assert '"cl_ideal_spec_mode"' in observer and '"cl_spec_mode"' not in observer
for elapsed in [0, 1, 5.999, 6, 6.001, 100]:
    # Native fVar1 < now || fVar1 == now and the production >= boundary agree.
    native_transition = 6 < elapsed or 6 == elapsed
    assert native_transition == (elapsed >= 6)
start_replay = branch(cs, "bool CCSPlayer::StartReplayMode( float fDelay, float fDuration, int iEntity )")
stop_replay = branch(cs, "void CCSPlayer::StopReplayMode()")
for body in [start_replay, stop_replay]:
    active = body.split("#else", 1)[0]
    assert active.count("WRITE_BYTE(") == 3 and '"KillCam"' in active
    assert "CS_UM_KillCam" not in active
mode = source("game/client/terror/TerrorClientMode.cpp")
assert 'replayCamera.Bind( "KillCam", UtlMakeDelegate( ReceiveTerrorKillCam ) )' in mode
assert mode.count("ResetTerrorReplayCamera();") == 3
assert "g_bForceCLPredictOff = true;" in mode and "g_bForceCLPredictOff = false;" in mode
assert 'cl_ideal_spec_mode( "cl_ideal_spec_mode", "5"' in mode
# Original client startup registers name/default/flags. Bit 28 is server execute.
assert struct.unpack_from("<I", client, 0x3b0fd9)[0] == 0x10000200
assert struct.unpack_from("<I", client, 0x3b0fe9)[0] == client.index(b"cl_ideal_spec_mode\0")
assert client[0xc56e17:0xc56e19] == b"5\0"
assert "FCVAR_USERINFO | FCVAR_SERVER_CAN_EXECUTE" in mode
print("PASS: original death/observer table, six-second boundary, automatic wait-state exit, replay arguments and three-byte protocol, client bind/reset and native observer preference. No compilation or runtime execution.")
