"""Inspect restored L4D2 core API contracts without compiling/running scripts."""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
s = (ROOT / 'game/server/vscript_server.cpp').read_bytes().decode('latin1')
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()

def body(name):
    start = s.index(name + '(') if name + '(' in s else s.index(name + ' (')
    start = s.index('{', start)
    depth = 1
    end = start + 1
    while depth:
        if s[end] == '{': depth += 1
        if s[end] == '}': depth -= 1
        end += 1
    return s[start:end]

# Native Script_TraceLine b38620: default mask33579137, then actual table
# outputs at b3898d, b389fb, b38a5d, b38ab5, b38b87.
assert b[0xb3873e:0xb38743] == b'\xbb' + struct.pack('<I', 33579137)
for at, key in ((0xb3898d, 'fraction'), (0xb389fb, 'hit'),
                (0xb38a5d, 'enthit'), (0xb38ab5, 'startsolid'), (0xb38b87, 'pos')):
    assert b[at:at + 4] == bytes.fromhex('c7442408')
    address = struct.unpack_from('<I', b, at + 4)[0]
    assert b[address:b.index(b'\0', address)].decode() == key
trace = body('TerrorScriptTraceLine')
assert 'int mask = MASK_VISIBLE_AND_NPCS' in trace
assert 'UTIL_TraceLine( start, end, mask, ignore, COLLISION_GROUP_NONE, &trace )' in trace
assert 'trace.fraction < 1.0f || trace.startsolid' in trace
assert 'if ( trace.m_pEnt )' in trace and 'if ( trace.startsolid )' in trace
assert 'ClearValue' not in trace  # Original optional keys can remain stale.
assert 'start + ( end - start ) * trace.fraction' in trace
assert trace.index('!hasStart || !hasEnd') < trace.index('UTIL_TraceLine')
assert trace.count('ReleaseValue( value )') == 4
assert '#ifdef TERROR' in s[:s.index('static bool TerrorScriptTraceLine')]
assert re.search(r'#else\s+ScriptRegisterFunctionNamed\( g_pScriptVM, ScriptTraceLine, "TraceLine"', s)

for cpp, public in (
    ('TerrorScriptTraceLine', 'TraceLine'),
    ('TerrorGetInvTable', 'GetInvTable'), ('TerrorPickupObject', 'PickupObject'),
    ('TerrorFireGameEvent', 'FireGameEvent'), ('TerrorGetPhysVelocity', 'GetPhysVelocity'),
    ('TerrorGetPhysAngularVelocity', 'GetPhysAngularVelocity'),
    ('TerrorGetFriction', 'GetFriction'), ('TerrorGetFrameCount', 'GetFrameCount'),
    ('TerrorGetListenServerHost', 'GetListenServerHost'), ('TerrorClientPrint', 'ClientPrint'),
):
    assert f'ScriptRegisterFunctionNamed( g_pScriptVM, {cpp}, "{public}"' in s
assert 'ScriptRegisterFunctionNamed( g_pScriptVM, TerrorAddThinkToEnt, "__TerrorAddThinkToEntNamed"' in s
assert 'ScriptRegisterFunctionNamed( g_pScriptVM, TerrorStopThinkForEnt, "__TerrorStopThinkForEnt"' in s
assert ('function AddThinkToEnt(ent, name) { if (name == null) return '
        '__TerrorStopThinkForEnt(ent); return __TerrorAddThinkToEntNamed(ent, name); }') in s
think = body('TerrorAddThinkToEnt')
assert 'entity->m_iszScriptThinkFunction = AllocPooledString( function )' in think
stop_think = body('TerrorStopThinkForEnt')
assert 'entity->m_iszScriptThinkFunction = NULL_STRING' in stop_think
assert 'entity->SetContextThink( NULL, TICK_NEVER_THINK, "ScriptThink" )' in stop_think
inventory = body('TerrorGetInvTable')
assert 'id < TERROR_WEAPON_MAX' in inventory and 'player->GetWeapon( i )' in inventory
assert 'weapon->GetWeaponID() != id' in inventory and 'weapon->GetSlot()' in inventory
assert 'player->GetHeldEntity()' in inventory and '"Held"' in inventory
assert 'ClearValue' not in inventory
event = body('TerrorFireGameEvent')
assert '"__RunGameEventCallbacks"' in event
assert 'gameeventmanager' not in event  # This API is script-to-script only.
convars = s.split('class CTerrorScriptConvars', 1)[1].split('static CTerrorScriptConvars', 1)[0]
assert 'engine->GetClientConVarValue( index, name )' in convars
for typ, assignment in (
    ('BOOLEAN', 'variable.SetValue( value.m_bool ? 1 : 0 )'),
    ('INTEGER', 'variable.SetValue( value.m_int )'),
    ('FLOAT', 'variable.SetValue( value.m_float )'),
    ('CSTRING', 'variable.SetValue( value.m_pszString )'),
):
    assert f'case FIELD_{typ}:' in convars and assignment in convars
assert 'HSCRIPT argument' in convars and 'g_pScriptVM->CreateTable( table )' in convars
assert 'g_pScriptVM->SetValue( table.m_hScript, "value", ScriptVariant_t( argument ) )' in convars
assert 'g_pScriptVM->GetValue( table.m_hScript, "value", &value )' in convars
assert 'g_pScriptVM->ReleaseValue( value )' in convars
assert 'g_pScriptVM->ReleaseValue( table )' in convars
assert 'DEFINE_SCRIPTFUNC( SetValue,' in convars
assert 'DEFINE_SCRIPTFUNC( GetClientConvarValue,' in convars
print('PASS: native TraceLine mask/results and actual source bindings, think/inventory/event/Convars paths. No compilation, Squirrel execution or runtime/parity claim for the full document.')
