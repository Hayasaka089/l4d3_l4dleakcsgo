"""Group unresolved FGD declarations without treating name matches as parity."""
from collections import Counter, defaultdict
import hashlib
import argparse
import json
from pathlib import Path
from struct import pack, unpack_from
from audit_l4d2_native_outputs import RETAIL, inventory as read_native_outputs

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--inventory-dir', type=Path, default=ROOT/'porting/logs')
parser.add_argument('--map-audit', type=Path, default=ROOT/'porting/logs/l4d2_all_maps_preservation.json')
args = parser.parse_args()
inventory_path = args.inventory_dir / 'l4d2_fgd_outputs.json'
candidates_path = args.inventory_dir / 'l4d2_fgd_output_entity_candidates.json'
inventory_bytes = inventory_path.read_bytes()
inventory = json.loads(inventory_bytes)
candidates = json.loads(candidates_path.read_text(encoding='utf-8'))
map_audit_path = args.map_audit
map_audit_bytes = map_audit_path.read_bytes()
map_audit = json.loads(map_audit_bytes)
map_output_uses = defaultdict(list)
all_map_output_uses = defaultdict(list)
for map_row in map_audit['maps']:
    for connection in map_row.get('output_uses', []):
        key = connection['entity'].lower(), connection['name'].lower()
        all_map_output_uses[key].append({'map': map_row['map'], **connection})
    for connection in map_row['candidates']:
        if connection['kind'] == 'output':
            map_output_uses[connection['entity'].lower(), connection['name'].lower()].append({
                'map': map_row['map'],
                'entity': connection['entity'],
                'connections': connection['uses'],
            })
native_bytes = RETAIL.read_bytes()
if hashlib.sha256(native_bytes).hexdigest() != inventory['native_binary_sha256']:
    raise ValueError('FGD inventory and retail server binary differ')


def has_native_literal(name):
    # ELF string pooling can share suffixes, so a leading NUL is not required.
    return name.encode('ascii') + b'\0' in native_bytes


def read_source(path):
    return (ROOT / path).read_bytes().decode('latin1')


base_entity_source = read_source('game/server/baseentity.cpp')
overlay_accessor_source = read_source('game/server/info_overlay_accessor.cpp')
overlay_compiler_source = read_source('utils/vbsp/map.cpp')
static_prop_source = read_source('utils/vbsp/staticprop.cpp')
brush_source = read_source('game/server/modelentities.h')
infected_clip_source = read_source('game/shared/terror/PlayerInfectedClip.h')
nav_region_source = read_source('game/server/terror/NavAttributeRegion.h')
wind_source = read_source('game/server/effects.cpp')

brush_datamap_matches = (
    native_bytes[0x6e5abf:0x6e5ac9] == bytes.fromhex('c705483ef300287bf100')
    and native_bytes[0x6e5ace:0x6e5ae2] == bytes.fromhex('c705403ef3000a000000c7053c3ef300a03bf300')
    and all(not unpack_from('<H', native_bytes, 0xf33ba0 + i * 64 + 14)[0] & 0x10
            for i in range(10))
    and 'class CFuncBrush : public CBaseEntity' in brush_source
)


groups = defaultdict(list)
for candidate in candidates:
    # VBSP rewrites or strips these entities before the server reads their I/O.
    compiled_entity = ''
    if candidate['name'] in {'OnUser1', 'OnUser2', 'OnUser3', 'OnUser4'}:
        if candidate['entity'] in {'info_overlay', 'info_lighting'}:
            compiled_entity = candidate['entity']
    groups[(candidate['declared_by'], candidate['name'], candidate['fgd_type'], compiled_entity)].append(candidate)

result = []
for (declared_by, name, field_type, compiled_entity), entries in sorted(groups.items()):
    records = {}
    for entry in entries:
        for record in entry['original_binary_records']:
            records[record['record_address']] = {
                'record_address': record['record_address'],
                'owners': record['datamap_owners'],
                'member_offset': record['member_offset'],
                'field_type': record['field_type'],
            }
    review_status = 'owner_inheritance_and_dispatch_unverified'
    review_evidence = None
    entities = sorted({entry['entity'] for entry in entries})
    absent_entities = [entity for entity in entities if not has_native_literal(entity)]
    output_literal_present = has_native_literal(name)
    # The retail datamap scan and the gas can destruction path were
    # checked by check_retail_output_source.py. Keep these FGD rows visible
    # as editor declarations without treating them as missing base outputs.
    if (declared_by == 'Targetname' and name == 'OnKilled'
            and [(record['record_address'], record['owners'])
                 for record in records.values()] == [('0xf0e6e0', ['CGasCan'])]):
        review_status = 'fgd_base_declaration_without_native_base_output'
        review_evidence = (
            'Retail CBaseEntity has no OnKilled datamap output. CGasCan owns '
            'the extracted record and emits it from its destruction path.'
        )
    # The installed retail build links these two datamaps at initialization.
    # Neither link goes through CBaseTrigger, which owns the touch outputs.
    if (all(entry['entity'] == 'trigger_wind' for entry in entries)
            and name in {'OnStartTouch', 'OnStartTouchAll', 'OnEndTouch', 'OnEndTouchAll'}
            and native_bytes[0xb0bf2d:0xb0bf37] == bytes.fromhex('c7054073f500e872f500')
            and native_bytes[0xb0c69f:0xb0c6a9] == bytes.fromhex('c705f472f500287bf100')):
        review_status = 'fgd_inheritance_differs_from_native_datamap'
        review_evidence = (
            'Retail CTriggerWind inherits CBaseVPhysicsTrigger (0xb0bf2d), '
            'which inherits CBaseEntity (0xb0c69f). CBaseTrigger touch '
            'outputs are not on this chain. The source uses the same bases.'
        )
    if (declared_by == 'Breakable'
            and {entry['entity'] for entry in entries}
                == {'func_breakable', 'func_breakable_surf', 'func_physbox'}
            and {owner for record in records.values() for owner in record['owners']}
                == {'CBreakableProp'}
            and native_bytes[0x6a2a4d:0x6a2a57] == bytes.fromhex('c70510aaf200287bf100')
            and native_bytes[0x6a72bd:0x6a72c7] == bytes.fromhex('c70530b1f20004aaf200')
            and native_bytes[0x78eaed:0x78eaf7] == bytes.fromhex('c70520bdf30004aaf200')):
        review_status = 'fgd_inheritance_differs_from_native_datamap'
        review_evidence = (
            'Retail CBreakable inherits CBaseEntity. CBreakableSurface and '
            'CPhysBox both inherit CBreakable. The matching output belongs '
            'to CBreakableProp, outside these three entity chains.'
        )
    if review_evidence is None and entities == absent_entities:
        review_status = 'native_classname_not_found'
        review_evidence = (
            'None of the affected classnames has a NUL-terminated literal '
            'in this retail binary. A shared output name does not identify '
            'an entity factory. Registration remains unproven.'
        )
    if (compiled_entity == 'info_lighting' and not has_native_literal('info_lighting')
            and 'entities[s_LightingInfo[i]].epairs = 0;' in static_prop_source):
        review_status = 'map_compiler_strips_entity'
        review_evidence = (
            'VBSP static-prop processing consumes the lighting marker and clears '
            'its entity keys. There is no info_lighting literal in the retail server.'
        )
    if compiled_entity == 'info_overlay':
        slot = int(name[-1]) - 1
        handler = 0x5f1330 + slot * 0x30
        input_record = 0xf17360 + slot * 0x40
        output_record = 0xf17520 + slot * 0x40
        if (native_bytes[0x6d2adf:0x6d2ae9] == bytes.fromhex('c705ecd8f200287bf100')
                and has_native_literal('info_overlay_accessor')
                and native_bytes[handler + 9:handler + 0x18]
                    == bytes.fromhex('c744240c000000008b550c89442408')
                and native_bytes[handler + 0x1d:handler + 0x26]
                    == bytes.fromhex('8b1289042489542404')
                and unpack_from('<I', native_bytes, input_record + 24)[0] == handler
                and [(r['record_address'], r['owners']) for r in records.values()]
                    == [(hex(output_record), ['CBaseEntity'])]
                and unpack_from('<I', native_bytes, handler + 0x19)[0]
                    == unpack_from('<I', native_bytes, output_record + 8)[0]
                and native_bytes[handler + 0x26] == 0xe8
                and handler + 0x2b + unpack_from('<i', native_bytes, handler + 0x27)[0] == 0x62df10
                and 'LINK_ENTITY_TO_CLASS( info_overlay_accessor, CInfoOverlayAccessor )' in overlay_accessor_source
                and 'class CInfoOverlayAccessor : public CPointEntity' in overlay_accessor_source
                and 'SetKeyValue( mapent, "classname", "info_overlay_accessor" );' in overlay_compiler_source
                and f'm_{name}.FireOutput( inputdata.pActivator, this );' in base_entity_source):
            review_status = 'inherited_on_compiled_accessor'
            review_evidence = (
                'VBSP emits named overlays as info_overlay_accessor and strips unnamed ones. '
                'The retail accessor inherits CBaseEntity and the matching FireUser handler '
                'dispatches this output. The port uses the same inherited handler.'
            )
    if (entities == ['info_node_hint']
            and name in {'OnNPCStartedUsing', 'OnNPCStoppedUsing'}
            and not records and not output_literal_present):
        review_status = 'native_output_name_not_found'
        review_evidence = (
            'The classname occurs in retail, but the FGD output has no '
            'NUL-terminated literal or extracted datamap record. The SDK '
            'CAI_Hint output is not evidence of retail support.'
        )
    result.append({
        'fgd_declared_by': declared_by,
        'name': name,
        'fgd_type': field_type,
        'entities': entities,
        'candidate_rows': len(entries),
        'source_index_statuses': dict(Counter(entry['status'] for entry in entries)),
        'same_name_native_records': list(records.values()),
        'native_output_literal_present': output_literal_present,
        'entities_without_native_classname_literal': absent_entities,
        'review_status': review_status,
        'review_evidence': review_evidence,
        'vmf_unresolved_output_connections': [
            usage for entity in entities
            for usage in map_output_uses[entity.lower(), name.lower()]
        ],
    })

rows_by_review_status = Counter()
for group in result:
    rows_by_review_status[group['review_status']] += group['candidate_rows']

# The maps may refer to outputs that never appear in either FGD.
native_output_owners = defaultdict(set)
for record in read_native_outputs()['outputs']:
    native_output_owners[record['name'].lower()].update(record['datamap_owners'])
native_bytes_lower = native_bytes.lower()
fgd_keys = {(row['entity'].lower(), row['name'].lower()) for row in inventory['entity_contracts']}
if 'all_output_uses' in map_audit:
    assert sum(row['uses'] for row in map_audit['all_output_uses']) == sum(row['connections'] for row in map_audit['maps'])
    # Track every authored output, even when the server-side classname is
    # absent from the lexical index. Keep these distinct from confirmed defects.
    for key, uses in all_map_output_uses.items():
        if key not in map_output_uses and any(row['status'] != 'declaration_found' for row in uses):
            map_output_uses[key] = [dict(map=row['map'], entity=row['entity'], connections=row['uses']) for row in uses]
map_only_candidates = [
    {
        'entity': entity,
        'output': name,
        'connections': connections,
        'same_name_native_owners': sorted(native_output_owners[name]),
    }
    for (entity, name), connections in sorted(map_output_uses.items())
    if (entity, name) not in fgd_keys
]
for candidate in map_only_candidates:
    entity = candidate['entity']
    output_name = candidate['output']
    owners = candidate['same_name_native_owners']
    if not owners and output_name.encode('ascii') + b'\0' not in native_bytes_lower:
        candidate['review_status'] = 'native_output_name_not_found'
        candidate['review_evidence'] = (
            'No matching datamap output or case-insensitive NUL-terminated literal in '
            'the audited retail server. This does not establish an alias or dispatch path.'
        )
    if (entity == 'logic_relay' and output_name == '_ontrigger' and not owners
            and native_bytes_lower.count(b'_ontrigger\0') == 1
            and native_bytes[0xc88060:0xc8806c] == b'm_OnTrigger\0'
            and pack('<I', 0xc88061) not in native_bytes):
        candidate['review_status'] = 'native_member_suffix_without_output_record'
        candidate['review_evidence'] = (
            'The only literal hit is inside m_OnTrigger. No stored pointer targets '
            'the underscore and no output descriptor registers the alias.'
        )
    if (entity == 'env_wind' and output_name == 'ontrigger'
            and owners == ['CLogicRelay', 'CMultiSource', 'CTriggerMultiple']
            and native_bytes[0x6622ed:0x6622f7] == bytes.fromhex('c705300af200287bf100')
            and 'class CEnvWind : public CBaseEntity' in wind_source):
        candidate['review_status'] = 'output_outside_native_inheritance'
        candidate['review_evidence'] = (
            'Retail and port CEnvWind inherit CBaseEntity. The named output belongs to '
            'logic and trigger entities outside this chain.'
        )
    if (entity == 'func_nav_attribute_region' and output_name == 'onentireteamstarttouch'
            and owners == ['CTriggerMultiple']
            and native_bytes[0x96756f:0x967579] == bytes.fromhex('c705441cf500287bf100')
            and native_bytes[0x96757e:0x967592] == bytes.fromhex('c7053c1cf50007000000c705381cf500601af500')
            and all(not unpack_from('<H', native_bytes, 0xf51a60 + i * 64 + 14)[0] & 0x10
                    for i in range(7))
            and 'class CNavAttributeRegion : public CBaseEntity' in nav_region_source):
        candidate['review_status'] = 'output_outside_native_inheritance'
        candidate['review_evidence'] = (
            'Retail CFuncNavAttributeRegion inherits CBaseEntity and registers no local outputs. '
            'The same-name trigger output is outside this chain.'
        )
    if not brush_datamap_matches or not owners:
        continue
    if entity == 'func_brush' and output_name == 'onpressed' and 'CBaseEntity' not in owners:
        candidate['review_status'] = 'output_outside_native_inheritance'
        candidate['review_evidence'] = 'Retail CFuncBrush has no local outputs and inherits CBaseEntity, which has no OnPressed.'
    if (entity == 'func_playerinfected_clip' and output_name == 'onfullyopen'
            and not {'CBaseEntity', 'CFuncPlayerInfectedClip'}.intersection(owners)
            and native_bytes[0xb0d24f:0xb0d259] == bytes.fromhex('c7059472f5003c3ef300')
            and '#define InfectedClipBase CFuncBrush' in infected_clip_source):
        candidate['review_status'] = 'output_outside_native_inheritance'
        candidate['review_evidence'] = 'Retail CFuncPlayerInfectedClip inherits CFuncBrush and has no OnFullyOpen on its datamap chain.'

map_only_connections_by_status = Counter()
for candidate in map_only_candidates:
    status = candidate.get('review_status', 'unreviewed')
    map_only_connections_by_status[status] += sum(row['connections'] for row in candidate['connections'])

report = {
    'input_inventory_sha256': hashlib.sha256(inventory_bytes).hexdigest(),
    'input_map_audit_sha256': hashlib.sha256(map_audit_bytes).hexdigest(),
    'audited_maps': len(map_audit['maps']),
    'native_binary_sha256': inventory['native_binary_sha256'],
    'concrete_inherited_contracts': len(inventory['entity_contracts']),
    'all_authored_outputs_indexed': 'all_output_uses' in map_audit,
    'fgd_contracts_used_in_vmf': sum((row['entity'].lower(), row['name'].lower()) in all_map_output_uses for row in inventory['entity_contracts']) if 'all_output_uses' in map_audit else None,
    'fgd_contracts_not_used_in_vmf': [dict(entity=row['entity'], name=row['name'], fgd_type=row['fgd_type'], declared_by=row['declared_by'], status=row['status'], source_payload_status=row['source_payload_status']) for row in inventory['entity_contracts'] if (row['entity'].lower(), row['name'].lower()) not in all_map_output_uses] if 'all_output_uses' in map_audit else None,
    'source_declaration_candidates': len(candidates),
    'rows_by_review_status': dict(rows_by_review_status),
    'candidate_groups': result,
    'vmf_candidates_outside_fgd': map_only_candidates,
    'vmf_connections_outside_fgd_by_review_status': dict(map_only_connections_by_status),
    'behavior_verified_by_this_report': False,
    'complete': False,
    'limitation': (
        'Source indexing does not preprocess game branches. An FGD base name '
        'is not a C++ owner. A same-name native record on another class proves '
        'neither inheritance nor dispatch for a candidate entity. Literal absence '
        'is negative evidence for this binary, not proof against generated names '
        'or another build. Do not add '
        'generic output firing to resolve these counts. VMF connections show '
        'authored usage, even when the retail entity never fires the output. '
        'The map audit only lists unresolved outputs on known source classes. Inspect each real '
        'owner and native call site. Present declarations also require behavior review.'
    ),
}
output = args.inventory_dir / 'l4d2_fgd_candidate_groups.json'
output.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(f'{len(candidates)} source candidates grouped into {len(result)} owner-review tasks.')
for group in result:
    owners = sorted({owner for record in group['same_name_native_records'] for owner in record['owners']})
    print(f"{group['fgd_declared_by']}.{group['name']}: {len(group['entities'])} entities; same-name native owners={owners}")
