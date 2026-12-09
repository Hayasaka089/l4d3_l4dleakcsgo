"""Read-only original incap look drift and roll contracts; never builds/launches."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Client/Binary/client.so').read_bytes()


def read(name):
    return (ROOT / name).read_bytes().decode('latin1').replace('\r\n', '\n')


def string(at):
    return b[at:b.index(0, at)].decode()


# Original ClientMode OverrideMouseInput: live incapacitated local player,
# persistent X/Y offsets, new independent pair only on countdown expiry.
assert b[0x52b707:0x52b70e] == bytes.fromhex('80b83701000000')
assert b[0x52b710:0x52b717] == bytes.fromhex('80b88d1e000000')
assert b[0x52b72f:0x52b738] == bytes.fromhex('0f2f83b00c00007330')  # >=, not >
assert b[0x52b73f:0x52b747] == bytes.fromhex('f30f5883b40c0000')
assert b[0x52b752:0x52b75a] == bytes.fromhex('f30f5883b80c0000')
assert b[0x52b804:0x52b80c] == bytes.fromhex('f30f118bb40c0000')
assert b[0x52b82c:0x52b834] == bytes.fromhex('f30f1183b80c0000')
for operand, name, default_operand, default in (
    (0x3984c9, 'survivor_incapacitated_dizzy_timer', 0x3984c1, '2.5'),
    (0x398511, 'survivor_incapacitated_dizzy_severity', 0x398509, '2.0'),
):
    assert string(struct.unpack_from('<I', b, operand)[0]) == name
    assert string(struct.unpack_from('<I', b, default_operand)[0]) == default

mode = read('game/client/terror/TerrorClientMode.cpp')
header = read('game/client/terror/TerrorClientMode.h')
mouse = mode.split('void TerrorClientMode::OverrideMouseInput(', 1)[1].split('int TerrorClientMode::KeyInput', 1)[0]
assert mouse.index('IsRadialMenuOpen') < mouse.index('state.m_flIncapDizzyX')
assert '!player || !player->IsAlive() || !player->IsIncapacitated()' in mouse
assert 'LocalViewState &state = GetLocalViewState()' in mouse
assert 'state.m_IncapDizzyTimer.GetRemainingTime() <= 0.0f' in mouse
assert 'state.m_IncapDizzyTimer.Start( survivor_incapacitated_dizzy_timer.GetFloat() )' in mouse
assert mouse.count('RandomFloat( -severity, severity )') == 2
assert '*x += state.m_flIncapDizzyX' in mouse and '*y += state.m_flIncapDizzyY' in mouse
assert 'CountdownTimer m_IncapDizzyTimer' in header
assert 'm_IncapDizzyTimer.Invalidate()' in mode
assert 'm_flIncapDizzyX = m_flIncapDizzyY = 0.0f' in mode
shared = read('game/shared/terror/SharedTerrorPlayer.cpp')
server = read('game/server/terror/TerrorPlayer.cpp')
for name, default in (('severity', '2.0'), ('timer', '2.5')):
    assert f'"survivor_incapacitated_dizzy_{name}", "{default}"' in shared
    assert f'static ConVar survivor_incapacitated_dizzy_{name}' not in server
    block = shared.split('ConVar survivor_incapacitated_dizzy_' + name, 1)[1].split(';', 1)[0]
    assert 'FCVAR_REPLICATED | FCVAR_CHEAT' in block

# Keep the actual movement-owned roll supplied to the existing base camera;
# remove the synthetic5-degree clamp and early revival roll subtraction.
player = read('game/client/terror/ClientTerrorPlayer.cpp')
assert 'TerrorIncapacitatedCameraRoll' not in player
assert 'clamp( punchRoll, -5.0f, 5.0f )' not in player
view = player.split('void C_ClientTerrorPlayer::CalcView(', 1)[1].split('bool C_ClientTerrorPlayer::IsSpecialInfectedExternalViewActive', 1)[0]
assert 'BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov )' in view
assert 'eyeAngles[ROLL] +=' not in view
movement = read('game/shared/terror/terrorgamemovement.cpp')
assert 'roll = survivor_incapacitated_roll.GetFloat()' in movement
assert '"survivor_incapacitated_roll", "20"' in shared
print('PASS: native incap drift offsets/timer defaults and expiry boundary, per-local-player production mouse path and restored movement-owned roll. No compiler, game or visual validation.')
