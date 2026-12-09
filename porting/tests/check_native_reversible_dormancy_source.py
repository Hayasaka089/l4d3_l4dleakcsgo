"""Read-only native/source dormancy contracts; no compiler, game or VM."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path('C:/ReverseEngineering/L4D2/Server')
b = (NATIVE / 'Binary/server.so').read_bytes()
n = (NATIVE / 'Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')


def native(name):
    start = n.index('//===== FUN_' + name + ' @')
    return n[start:n.index('//=====', start + 10)]


def source(path):
    return (ROOT / path).read_bytes().decode('latin1').replace('\r\n', '\n')


def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target


# Actual setter adjusts times BEFORE entering/waking, then stores dormant byte.
call(0x5f7caa, 0x5f7190)
call(0x5f7cb8, 0x5f7b70)
call(0x5f7cd0, 0x5f7760)
assert b[0x5f7cd7:0x5f7cda] == bytes.fromhex('884308')
adjust = native('00607190')
assert 'FUN_0040e4d0(param_1,param_2)' in adjust
assert '*piVar7 != 0x10' in adjust and '*piVar7 == 0x11' in adjust
assert "if ((iVar2 != -1) || (param_2 == '\\0'))" in adjust
assert 'piVar5 = (int *)piVar5[3]' in adjust  # inherited maps, not embedded recursion
contexts = native('0040e4d0')
assert 'if (0 < iVar2)' in contexts
assert 'iVar2 - iVar6' in contexts and 'iVar2 + iVar6' in contexts
# 0x400000 is NO_THINK_FUNCTION, NOT a network-dormant/no-draw flag.
assert b[0x5f7787:0x5f7791] == bytes.fromhex('818b4c01000000004000')
assert b[0x5f7791:0x5f7794] == bytes.fromhex('894304')  # saved move type
call(0x5f779f, 0x3fe5c0)
wake = native('00607b70')
assert '& 0xfffb' in wake and 'param_1 + 4' in wake

s = source('game/server/baseentity.cpp')
h = source('game/server/baseentity.h')
shared = source('game/shared/baseentity_shared.cpp')
body = s.split('void CBaseEntity::SetDormant( bool dormant )', 1)[1].split('\n#endif', 1)[0]
assert body.index('RebaseThinkTicks( dormant )') < body.index('GetDataDescMap()') < body.index('AddEFlags( EFL_NO_THINK_FUNCTION )')
assert 'map = map->baseMap' in body and 'field.fieldType == FIELD_TIME' in body
assert 'if ( time > 0.0f || !dormant )' in body
assert 'if ( tick != TICK_NEVER_THINK || !dormant )' in body
assert 'm_PreDormantMoveType = GetMoveType()' in body
assert 'SetMoveType( m_PreDormantMoveType )' in body
assert 'AddSolidFlags( FSOLID_NOT_SOLID )' in body
assert 'RemoveSolidFlags( FSOLID_NOT_SOLID )' in body
assert 'CheckHasThinkFunction( GetNextThink() != TICK_NEVER_THINK )' in body
assert 'SetThink(' not in body and 'SetNextThink(' not in body
assert 'EF_NODRAW' not in body and 'AddEFlags( EFL_DORMANT )' not in body
assert body.rindex('m_bTerrorDormant = dormant') > body.index('SetMoveType( m_PreDormantMoveType )')
assert '#ifdef TERROR\nvoid CBaseEntity::SetDormant' in s
assert 'void SetDormant( bool dormant );' in h
assert 'm_bTerrorDormant = false;' in s and 'm_PreDormantMoveType = MOVETYPE_NONE;' in s
assert 'return m_bTerrorDormant || IsEFlagSet( EFL_DORMANT );' in s
rebase = shared.split('void CBaseEntity::RebaseThinkTicks(', 1)[1].split('\n#endif', 1)[0]
assert 'm_aThinkFunctions[i].m_nNextThinkTick > 0' in rebase
assert 'm_nNextThinkTick - nCurTick' in rebase and 'm_nNextThinkTick + nCurTick' in rebase
print('PASS: native reversible dormancy call order, inherited time/tick translation, context rebasing, preserved callbacks and move/solid restoration. Tank integration, compilation and runtime remain unverified.')
