"""Read-only CGameUI activation/deactivation output comparison."""
from pathlib import Path
import re
import struct

root = Path(__file__).resolve().parents[2]
src = (root / 'game/server/game_ui.cpp').read_text()
exports = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
def native(addr):
    start = exports.index('//===== FUN_' + addr + ' @')
    return exports[start:exports.index('//=====', start + 10)]
def ordered(s, parts):
    pos = 0
    for part in parts:
        pos = s.index(part, pos) + len(part)

a = native('006d2790')
d = native('006d2e80')
assert 'param_2[6] == 2' in a
assert 'param_2[2],param_1,*param_2,param_2[1],0' in a
assert 'FUN_0063df10(param_1 + 0x448,piVar7,param_1,0)' in a
activate = src.split('void CGameUI::InputActivate(',1)[1].split('void CGameUI::Think(',1)[0]
ordered(activate, ['inputdata.value.StringID() != NULL_STRING', 'inputdata.pActivator, inputdata.pCaller', 'm_player.Get() != NULL && pPlayer != m_player.Get()', 'm_player = pPlayer;', 'm_playerOn.FireOutput( pPlayer, this, 0 )'])
deactivate = src.split('void CGameUI::Deactivate(',1)[1].split('void CGameUI::InputActivate(',1)[0]
parts_native = ['FUN_0063df10(param_1 + 0x460,iVar1,param_1,0)']
parts_src = ['m_playerOff.FireOutput( pPlayer, this, 0 )']
for member, name, offset, local in [('m_xaxis','XAxis','598','40'),('m_yaxis','YAxis','5b0','3c'),('m_attackaxis','AttackAxis','5c8','38'),('m_attack2axis','Attack2Axis','5e0','34')]:
    assert re.search(r'COutputFloat\s+' + member + ';', src)
    assert f'DEFINE_OUTPUT( {member}, "{name}" )' in src
    parts_native += [f'local_{local} = 0;', f'FUN_0063de30(param_1 + 0x{offset},1,&local_{local})', f'FUN_0063c580(param_1 + 0x{offset},&local_30,iVar1,param_1,0)']
    parts_src += [f'{member}.Set( 0, pPlayer, this )']
ordered(d, parts_native + ['*(undefined4 *)(param_1 + 0x5fc) = 0;', '*(undefined4 *)(param_1 + 0x600) = 0xffffffff;'])
ordered(deactivate, parts_src + ['m_nLastButtonState = 0;', 'm_player = NULL;'])
# The complete native Think routine is recovered from ELF instructions rather
# than relying on the truncated decompiler export. Match each edge test and
# both corresponding output-member addresses.
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
think = src.split('void CGameUI::Think(',1)[1]
assert struct.unpack_from('<f',b,0xbebdfc)[0] == -1.0
assert struct.unpack_from('<f',b,0xbeb0ac)[0] == 1.0
assert b[0x6c32c7:0x6c32dc] == bytes.fromhex('80bff805000000740c8b83b01c00008987fc050000')
assert b[0x6c32e4:0x6c32eb] == bytes.fromhex('0f2f9740040000')
assert b[0x6c3390:0x6c3399] == bytes.fromhex('0f2f87400400007243')
ordered(think,['if (pPlayer == NULL)', 'SetNextThink( TICK_NEVER_THINK )', 'if ( m_bForceUpdate )', 'm_nLastButtonState = pPlayer->m_nButtons', 'if (m_flFieldOfView > -1)', 'if (flDotPr < m_flFieldOfView)', 'pPlayer->AddFlag( FL_ONTRAIN )', 'SetNextThink( gpGlobals->curtime )', 'pPlayer->m_afButtonPressed & IN_USE', 'pPlayer->m_afButtonPressed & IN_JUMP', 'pPlayer->m_nButtons ^ m_nLastButtonState'])
assert b[0x6c33cf:0x6c33db] == bytes.fromhex('a820741df687480100008074')
assert b[0x6c33f0:0x6c33fd] == bytes.fromhex('a8027409f687490100000175df')
edge_specs = [('MOVERIGHT','MoveRight',0x400,0x6c340b,0x6c342c,0x520,0x6c38a0,0x490),('MOVELEFT','MoveLeft',0x200,0x6c343a,0x6c345f,0x508,0x6c38b8,0x478),('FORWARD','Forward',8,0x6c346d,0x6c3492,0x538,0x6c38d0,0x4a8),('BACK','Back',16,0x6c34a0,0x6c34c5,0x550,0x6c3858,0x4c0),('ATTACK','Attack',1,0x6c34d3,0x6c34f8,0x568,0x6c3870,0x4d8),('ATTACK2','Attack2',0x800,0x6c3506,0x6c352b,0x580,0x6c3888,0x4f0)]
parts=[]
for button,name,mask,edge,up,up_off,down,down_off in edge_specs:
    assert b[edge+2:edge+6] == struct.pack('<I',mask)
    for addr,off in [(up,up_off),(down,down_off)]:
        assert b[addr:addr+6] == bytes.fromhex('8d87') + struct.pack('<I',off)
    parts += [f'if ( nButtonsChanged & IN_{button} )',f'if ( m_nLastButtonState & IN_{button} )',f'm_unpressed{name}.FireOutput( pPlayer, this, 0 )',f'm_pressed{name}.FireOutput( pPlayer, this, 0 )']
ordered(think,parts+['m_nLastButtonState = pPlayer->m_nButtons;', 'if ( pPlayer->m_nButtons & IN_MOVERIGHT )','else if ( pPlayer->m_nButtons & IN_MOVELEFT )','if ( pPlayer->m_nButtons & IN_FORWARD )','else if ( pPlayer->m_nButtons & IN_BACK )'])
assert b[0x6c3553:0x6c3568] == bytes.fromhex('f6c4047510f6c402f30f100dfcbdbe0075030f57c9')
assert b[0x6c3568:0x6c3583] == bytes.fromhex('a808f30f1005acb0be00750fa810f30f1005fcbdbe0075030f57c0')
for member,value,addr,off in [('m_xaxis','x',0x6c3770,0x598),('m_yaxis','y',0x6c35e0,0x5b0),('m_attackaxis','attack',0x6c366e,0x5c8),('m_attack2axis','attack2',0x6c36f1,0x5e0)]:
    assert b[addr:addr+6] == bytes.fromhex('8d87')+struct.pack('<I',off)
    ordered(think,[f'if ( m_bForceUpdate || ( {member}.Get() != {value} ) )',f'{member}.Set( {value}, pPlayer, this )'])
assert b[0x6c3757:0x6c375e] == bytes.fromhex('c687f805000000')
assert 'm_bForceUpdate = false;' in think
print('PASS: game_ui activation/deactivation, six button edges, native axis priority/force refresh and release; static evidence only.')
