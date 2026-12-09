"""Native EntityOutputs bindings/read/removal contracts; source-only validation."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
s = (ROOT / 'game/server/vscript_server.cpp').read_bytes().decode('latin1')
cbase = (ROOT / 'game/server/cbase.cpp').read_bytes().decode('latin1')
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
descriptors = Path('C:/ReverseEngineering/L4D2/Server/Exports/decompiled/by_class/CScriptEntityOutputs.decompiled.cpp').read_text()
entity = s.split('class CTerrorScriptEntityOutputs', 1)[1].split('static CTerrorScriptEntityOutputs', 1)[0]
for name in ('GetNumElements', 'GetOutputTable', 'HasOutput', 'HasAction', 'AddOutput', 'RemoveOutput'):
    assert f'"{name}"' in descriptors
    assert f'DEFINE_SCRIPTFUNC( {name},' in entity
read = native.split('//===== FUN_00b5ad90 @', 1)[1].split('//=====', 1)[0]
for key, member in (('target', 'm_iTarget'), ('input', 'm_iTargetInput'),
                    ('parameter', 'm_iParameter'), ('delay', 'm_flDelay'),
                    ('times_to_fire', 'm_nTimesToFire')):
    assert f'"{key}"' in read
    assert f'"{key}"' in entity and f'action->{member}' in entity
assert 'return output ? output->NumberOfElements() : -1' in entity
assert 'output->AddEventAction( action )' in entity
assert 'action->m_nTimesToFire = count' in entity
assert 'action->m_flDelay = delay' in entity
assert 'output->DeleteAllElements()' in entity
assert '!input || !input[0]' in entity  # Native empty input matches target only.
assert entity.index('CEventAction *next = action->m_pNext') < entity.index('delete action')
assert 'output->RemoveEventAction( action )' in entity
assert 'RegisterInstance( &s_TerrorScriptEntityOutputs, "EntityOutputs" )' in s
unlink = cbase.split('void CBaseEntityOutput::RemoveEventAction(', 1)[1].split('// save data', 1)[0]
terror = unlink.split('#ifdef TERROR', 1)[1].split('#else', 1)[0]
assert '*link = pEventAction->m_pNext' in terror
assert 'link = &( *link )->m_pNext' in terror
assert 'delete' not in terror  # Existing callers own deletion after unlink.
criteria = s.split('class CTerrorScriptResponseCriteria', 1)[1].split('static CTerrorScriptResponseCriteria', 1)[0]
native_criteria = Path('C:/ReverseEngineering/L4D2/Server/Exports/decompiled/by_class/CScriptResponseCriteria.decompiled.cpp').read_text()
for name in ('GetValue', 'GetTable', 'HasCriterion'):
    assert f'"{name}"' in native_criteria
    assert f'DEFINE_SCRIPTFUNC( {name},' in criteria
assert criteria.count('entity->ModifyOrAppendCriteria( criteria )') == 3
assert 'char m_value[64]' in criteria
assert 'criteria.GetName( i ), criteria.GetValue( i )' in criteria
assert 'RegisterInstance( &s_TerrorScriptResponseCriteria, "ResponseCriteria" )' in s
print('PASS: native/source EntityOutputs and ResponseCriteria bindings, live list/criteria operations, table fields and guarded unlink ownership. No compilation or runtime assertion.')
