"""Inspect native filter input context and pass/fail dispatch without compiling."""
from pathlib import Path
import json

root = Path(__file__).resolve().parents[2]
source = (root / 'game/server/filters.cpp').read_bytes().decode('latin1')
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
records = json.loads((root / 'porting/logs/l4d2_native_output_records.json').read_text())['outputs']
assert {r['name'] for r in records if r['datamap_owners']==['CBaseFilter']} == {'OnPass','OnFail'}
test = source.split('void CBaseFilter::InputTestActivator',1)[1].split('// ###################################################################',1)[0]
assert 'PassesFilter( inputdata.pCaller, inputdata.pActivator )' in test
for outcome in ('Pass','Fail'):
    assert f'm_On{outcome}.FireOutput( inputdata.pActivator, this )' in test
predicate = source.split('bool CBaseFilter::PassesFilter(',1)[1].split('bool CBaseFilter::PassesDamageFilter(',1)[0]
assert 'PassesFilterImpl( pCaller, pEntity )' in predicate
assert 'return (m_bNegated) ? !baseResult : baseResult;' in predicate
assert 'FireOutput' not in predicate
# Native TestActivator passes original caller/activator to virtual predicate.
assert b[0x68b67e:0x68b690] == bytes.fromhex('8b168b03895424088b5604891c2489542404')
assert b[0x68b690:0x68b696] == bytes.fromhex('ff9024030000')
# Negated XOR raw predicate, original activator and filter caller, delay zero.
assert b[0x68b69d:0x68b6a9] == bytes.fromhex('c744240c00000000895c2408')
assert b[0x68b6a9:0x68b6b4] == bytes.fromhex('0f95c238c28b0689442404')
assert b[0x68b6b6:0x68b6bc] == bytes.fromhex('81c35c040000')
assert b[0x68b6d0:0x68b6d6] == bytes.fromhex('81c344040000')
activate = source.split('void CFilterMultiple::Activate', 1)[1].split('bool CFilterMultiple::PassesFilterImpl', 1)[0]
assert activate.index('BaseClass::Activate();') < activate.index('i < MAX_FILTERS')
assert 'gEntList.FindEntityByName( NULL, m_iFilterName[i] )' in activate
assert 'dynamic_cast<CBaseFilter *>(pEntity)' in activate
assert activate.index('continue;') < activate.index('m_hFilter[nNextFilter] = pFilter;')
assert activate.index('m_hFilter[nNextFilter] = pFilter;') < activate.index('nNextFilter++;')
assert 'FireOutput' not in activate
# Native Activate resolves the first match by each nonempty name and compacts
# only successful casts into its handle array. TestActivator owns dispatch.
assert b[0x68b59b:0x68b59e] == bytes.fromhex('83c028')
assert b[0x68b5c8:0x68b5cc] == bytes.fromhex('85c0746b')
assert b[0x68b5d4:0x68b5de] == bytes.fromhex('8dbcb2a004000083c601')
assert b[0x68b5ed:0x68b5f7] == bytes.fromhex('8b837804000085c074ee')
assert b[0x68b61b:0x68b623] == bytes.fromhex('c744240400000000')
assert b[0x68b62a:0x68b62f] == bytes.fromhex('e85111feff')
multi = source.split('bool CFilterMultiple::PassesFilterImpl',1)[1].split('bool CFilterMultiple::PassesDamageFilterImpl',1)[0]
assert '#define MAX_FILTERS 10' in source
for i in range(1,11):
    assert f'"Filter{i:02d}"' in source
assert multi.count('pFilter->PassesFilter( pCaller, pEntity )') == 2
assert 'FireOutput' not in multi
and_path, or_path = multi.split('else  // m_nFilterType == FILTER_OR',1)
assert 'if (!pFilter->PassesFilter' in and_path
assert and_path.index('return false;') < and_path.index('return true;')
assert 'if (pFilter->PassesFilter' in or_path
assert or_path.index('return true;') < or_path.index('return false;')
# Retail multi evaluates ten handles, applies each child's own negation and
# forwards original caller/entity; empty AND is true and empty OR is false.
assert b[0x68b2e3:0x68b2e6] == bytes.fromhex('83fb0a')
assert b[0x68b38b:0x68b38e] == bytes.fromhex('83fb0a')
assert b[0x68b334:0x68b346] == bytes.fromhex('ff902403000080bf40040000000f95c238c2')
assert b[0x68b374:0x68b386] == bytes.fromhex('ff902403000080bf40040000000f95c238c2')
assert b[0x68b353:0x68b355] == bytes.fromhex('31c0')
assert b[0x68b3c3:0x68b3c8] == bytes.fromhex('b801000000')
assert all([]) is True and any([]) is False
model = source.split('class CFilterModel :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_activator_model',1)[0]
assert 'return FStrEq( STRING( m_iFilterModel ), STRING( pEntity->GetModelName() ) );' in model
assert 'TerrorMatchesCampaignRole' not in model
# Native model predicate compares model-name strings, with no character-role
# fallback on mismatch. Its final comparison result is returned directly.
assert b[0x68ca08:0x68ca14] == bytes.fromhex('e873e34d0085c00f94c0c9c3')
name = source.split('class CFilterName :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_activator_name',1)[0]
assert 'FStrEq(STRING(m_iFilterName), "!player")' in name
assert 'return pEntity->IsPlayer();' in name
assert 'return pEntity->NameMatches( STRING( m_iFilterName ) );' in name
assert 'TerrorMatchesCampaignRole' not in name
assert b[0xc4d2ea:b.index(b'\0',0xc4d2ea)] == b'!player'
assert b[0x68cc37:0x68cc3c] == bytes.fromhex('e934a3f6ff')
assert b[0x68cc45:0x68cc4b] == bytes.fromhex('8b806c010000')
class_filter = source.split('class CFilterClass :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_activator_class',1)[0]
assert 'return pEntity->ClassMatches( STRING(m_iFilterClass) );' in class_filter
assert b[0x68c8f5:0x68c8fa] == bytes.fromhex('e986a7f6ff')
damage = source.split('class FilterDamageType :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_damage_type',1)[0]
assert 'if ( m_iDamageType == DMG_BULLET )' in damage
assert 'return ( info.GetDamageType() & DMG_BULLET ) != 0;' in damage
assert 'return info.GetDamageType() == m_iDamageType;' in damage
assert b[0x68c5fc:0x68c601] == bytes.fromhex('83f802740f')
assert b[0x68c605:0x68c60c] == bytes.fromhex('3b42480f94c0c3')
assert b[0x68c617:0x68c61d] == bytes.fromhex('d1e883e001c3')
for configured, incoming, expected in ((2,2,True),(2,2|64,True),(2,2|(1<<28),True),
                                       (2,64,False),(64,64,True),(64,64|(1<<28),False),
                                       (0,0,True),(0,1<<28,False)):
    result = bool(incoming & 2) if configured == 2 else incoming == configured
    assert result == expected
mass = source.split('class CFilterMassGreater :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_activator_mass_greater',1)[0]
assert 'pEntity->VPhysicsGetObject() == NULL' in mass
assert 'GetMass() > m_fFilterMass' in mass
assert b[0x68c5cf:0x68c5d2] == bytes.fromhex('0f97c0')
damage_multi = source.split('bool CFilterMultiple::PassesDamageFilterImpl',1)[1].split('class CFilterName',1)[0]
assert damage_multi.count('pFilter->PassesDamageFilter(info)') == 2
assert b[0x68b442:0x68b448] == bytes.fromhex('ff9218010000')
assert b[0x68b46a:0x68b470] == bytes.fromhex('ff9218010000')
infected = (root / 'game/server/terror/FilterInfectedClass.cpp').read_text()
assert 'ToTerrorPlayer( entity )' in infected
assert 'infected->IsAlive() && infected->GetTeamNumber() == TEAM_ZOMBIE' in infected
assert '!infected->IsGhost() && infected->GetZombieClass() == m_iFilterInfectedClass' in infected
assert 'FireOutput' not in infected
assert b[0x68c954:0x68c95e] == bytes.fromhex('ff906c01000084c07512')
assert b[0x68c975:0x68c98e] == bytes.fromhex('ff902c01000084c074df8b03891c24ff905805000084c075d0')
assert b[0x68c99f:0x68c9b4] == bytes.fromhex('83f80375ba8b03891c24ff904405000039c60f94c0')
health = (root / 'game/server/terror/FilterHealth.cpp').read_text()
assert 'ToTerrorPlayer( entity )' in health
assert 'IsAdrenalineActive() == m_bAdrenalinePresence' in health
assert 'GetHealth() >= m_iHealthMin && player->GetHealth() <= m_iHealthMax' in health
assert 'FireOutput' not in health
assert b[0x68caa5:0x68cab1] == bytes.fromhex('ff906c01000084c089c3750f')
assert b[0x68cacd:0x68cad8] == bytes.fromhex('e8ee9ce5ff89fa38c275d9')
assert b[0x68cae1:0x68caf1] == bytes.fromhex('3981780400007fc839817c0400007dc2')
print('PASS: filter output/context, aggregation, name/model/class, mass, damage-type, health and infected-class contracts. No build or runtime validation.')
