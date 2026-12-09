"""Read retail ELF32 datadesc output records without loading or executing the DLL.

The record is a 64-byte Linux typedescription_t. Ownership is recovered from
the original datamap initialization, not adjacent strings. This inventory
does not prove event dispatch or the output payload type.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
from collections import defaultdict

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')


def inventory(path=RETAIL):
    data = path.read_bytes()
    if data[:6] != b'\x7fELF\x01\x01':
        raise ValueError('Expected the original little-endian ELF32 server')
    header = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    segments = []
    for i in range(header[10]):
        typ, offset, address, _, size, _, flags, _ = struct.unpack_from(
            '<8I', data, header[5] + i * header[9])
        if typ == 1:
            segments.append((offset, address, size, flags))

    def file_offset(address):
        for offset, base, size, _ in segments:
            if base <= address < base + size:
                return offset + address - base
        return None

    def string(address):
        offset = file_offset(address)
        if offset is None:
            return ''
        end = data.find(b'\0', offset, offset + 256)
        if end < 0:
            return ''
        try:
            return data[offset:end].decode('ascii')
        except UnicodeDecodeError:
            return ''

    def valid_record(offset):
        if not 0 <= offset < len(data) - 64:
            return False
        typ, name, _, count_flags = struct.unpack_from('<4I', data, offset)
        count, flags = count_flags & 0xffff, count_flags >> 16
        # Retail trigger_changelevel begins with a zero-count character key.
        valid_count = 0 < count < 32768 or (typ == 8 and count == 0 and flags == 2)
        return (typ <= 30 and valid_count and flags < 0x8000
                and (re.fullmatch(r'[A-Za-z_][\w.\[\]]*', string(name))
                     is not None or (name == 0 and flags == 0x20)))

    # GetDataDesc initializes datamap_t with absolute immediate writes in this
    # ELF32 build. Recover the actual array/count/class triple instead of
    # assigning the next nearby class name: adjacent arrays may be contiguous.
    writes = defaultdict(set)
    for offset, _, size, flags in segments:
        if not flags & 1:
            continue
        for match in re.finditer(rb'\xc7\x05(.{4})(.{4})',
                                 data[offset:offset + size], re.S):
            address, value = struct.unpack('<II', match[1] + match[2])
            writes[address].add(value)

    def stored_values(address):
        values = set(writes.get(address, ()))
        offset = file_offset(address)
        if offset is not None and offset + 4 <= len(data):
            values.add(struct.unpack_from('<I', data, offset)[0])
        return values

    datamaps = []
    for address, values in list(writes.items()):
        for array in values:
            offset = file_offset(array)
            if offset is None or not valid_record(offset):
                continue
            names = {string(value) for value in stored_values(address + 8)
                     if re.fullmatch(r'[A-Za-z_]\w*', string(value))}
            counts = {value for value in stored_values(address + 4) if 0 < value < 1000}
            for name in names:
                for count in counts:
                    if offset + count * 64 <= len(data):
                        datamaps.append(dict(owner=name, datamap_address=hex(address),
                                             array_address=hex(array), field_count=count))

    outputs = []
    inputs = []
    for offset, base, size, flags in segments:
        if not flags & 2:  # writable LOAD: original static datadesc arrays
            continue
        for pos in range(offset, offset + size - 64, 4):
            typ, member, displacement, count_flags, external = struct.unpack_from(
                '<5I', data, pos)
            flags_field = count_flags >> 16
            is_output = typ == 11 and bool(flags_field & 0x10)
            is_input = bool(flags_field & 0x08)
            if (not (is_output or is_input) or not valid_record(pos)
                    or re.fullmatch(r'[A-Za-z_]\w*', string(external)) is None):
                continue
            address = base + pos - offset
            owners = [mapping for mapping in datamaps
                      if int(mapping['array_address'], 16) <= address <
                      int(mapping['array_address'], 16) + mapping['field_count'] * 64
                      and (address - int(mapping['array_address'], 16)) % 64 == 0]
            record = dict(name=string(external), member=string(member),
                                member_offset=hex(displacement),
                                record_address=hex(address),
                                field_type=typ, flags=hex(count_flags >> 16),
                                datamap_owners=sorted({row['owner'] for row in owners}),
                                datamap_evidence=owners)
            if is_output:
                outputs.append(record)
            if is_input:
                # Linux i386 member-function pointer: address/vtable offset + adjustment.
                handler, adjustment = struct.unpack_from('<Ii', data, pos + 24)
                inputs.append(dict(record, handler=hex(handler), this_adjustment=adjustment))
    return dict(binary=str(path), sha256=hashlib.sha256(data).hexdigest(),
                outputs=outputs, inputs=inputs, static_only=True,
                limitation='Ownership is recovered from datamap initialization; declaration '
                           'presence does not prove event context, payload type, or dispatch.')


def dispatch_pattern(members):
    stems = {member.split('[', 1)[0] for member in members}
    stems.update(stem.rsplit('.', 1)[-1] for stem in tuple(stems))
    alternatives = '|'.join(re.escape(stem) for stem in sorted(stems))
    return re.compile(
        r'\b(?P<member>' + alternatives + r')'
        r'(?:\s*\[\s*(?P<subscript>[^\]\r\n]+?)\s*\])?'
        r'\s*\.\s*(?P<operation>FireOutput|Set)\s*\(')


def dispatch_candidates(members, locations):
    """Match named source members and retain variable indices as review leads."""
    results = {}
    for member in sorted(members):
        stem, separator, slot = member.partition('[')
        slot = slot.removesuffix(']')
        for candidate_stem in {stem, stem.rsplit('.', 1)[-1]}:
            for location in locations.get(candidate_stem, ()):
                subscript = location['subscript']
                if bool(separator) != (subscript is not None):
                    continue
                if (subscript is not None and subscript.isdecimal() and slot.isdecimal()
                        and int(subscript) != int(slot)):
                    continue
                key = (location['file'], location['line'], location['operation'],
                       location['reference'])
                results[key] = location
    return [results[key] for key in sorted(results)]


def source_contracts(report, root=ROOT):
    """Keep native-only records visible, using exact datamap owners.

    Fire/Set occurrences are lexical review locations, never dispatch proof:
    unrelated classes can reuse a member name and branches are not preprocessed.
    """
    from l4d2_source_contracts import source_index
    index = source_index(root)
    members = {row['member'] for row in report['outputs']}
    members.update(decl['member'] for declarations in index['outputs'].values()
                   for decl in declarations)
    locations = defaultdict(list)
    named_locations = defaultdict(list)
    pattern = dispatch_pattern(members)
    named_pattern = re.compile(r'\bFireNamedOutput\s*\(\s*"(\w+)"\s*,')
    for folder in ('game/server', 'game/shared'):
        for path in (root / folder).rglob('*.cpp'):
            text = path.read_bytes().decode('latin1')
            # Retain line numbers while excluding comments from the scan.
            text = re.sub(r'"(?:\\.|[^"\\])*"|/\*.*?\*/|//[^\n]*',
                          lambda m: m[0] if m[0].startswith('"') else
                          '\n' * m[0].count('\n'), text, flags=re.S)
            for match in pattern.finditer(text):
                locations[match['member']].append(dict(
                    file=str(path.relative_to(root)),
                    line=text.count('\n', 0, match.start()) + 1,
                    operation=match['operation'],
                    reference=text[match.start():match.start('operation')].strip().removesuffix('.').rstrip(),
                    subscript=match['subscript']))
            for match in named_pattern.finditer(text):
                named_locations[match[1].lower()].append(dict(
                    file=str(path.relative_to(root)),
                    line=text.count('\n', 0, match.start()) + 1,
                    operation='FireNamedOutput', reference=match[1], subscript=None))
    contracts = []
    # These owner renames were verified against the native datamaps and
    # concrete entity registrations. Keep them separate from exact matches.
    owner_renames = {
        'CPointPropUseTarget': 'CPropUseTarget',
        'CButtonTimed': 'CFuncButtonTimed',
        'CVersusRandom': 'CLogicVersusRandom',
    }
    for row in report['outputs']:
        owners = row['datamap_owners']
        declarations = [dict(owner=owner, **decl) for owner in owners
                        for decl in index['outputs'].get(owner, ())
                        if decl['name'].lower() == row['name'].lower()]
        resolved = []
        for owner in owners:
            pending = [owner_renames.get(owner, owner)]
            visited = set()
            while pending:
                source_owner = pending.pop()
                if source_owner in visited:
                    continue
                visited.add(source_owner)
                resolved.extend(dict(native_owner=owner, owner=source_owner, **decl)
                                for decl in index['outputs'].get(source_owner, ())
                                if decl['name'].lower() == row['name'].lower())
                pending.extend(sorted(index['parents'].get(source_owner, ())))
        contracts.append(dict(
            name=row['name'], native_member=row['member'],
            native_record=row['record_address'], native_owners=owners,
            source_declarations=declarations,
            resolved_source_declarations=resolved,
            exact_member_matches=[decl for decl in declarations
                                  if decl['member'] == row['member']],
            lexical_dispatch_candidates=dispatch_candidates(
                {row['member'], *(decl['member'] for decl in resolved)}, locations)
                + named_locations[row['name'].lower()],
            status='exact_owner_declaration_behavior_pending' if declarations else
                   'resolved_owner_or_inherited_declaration_behavior_pending' if resolved else
                   'native_owner_source_declaration_unresolved'))
    return dict(native_binary_sha256=report['sha256'], contracts=contracts,
                static_only=True,
                limitation='Declaration matching includes reviewed owner renames and source inheritance. Lexical dispatch '
                           'candidates can match source aliases, embedded member names, variable indices '
                           'and string-literal FireNamedOutput calls. '
                           'They are not class-resolved, branch-resolved, payload, '
                           'activator/caller or runtime behavior verification. FGD absence '
                           'does not exclude a native record from this inventory.')


if __name__ == '__main__':
    report = inventory()
    destination = ROOT / 'porting/logs/l4d2_native_output_records.json'
    destination.write_text(json.dumps(report, indent=2), encoding='utf-8')
    contracts = source_contracts(report)
    (ROOT / 'porting/logs/l4d2_native_output_source_contracts.json').write_text(
        json.dumps(contracts, indent=2), encoding='utf-8')
    print(f"Retail datadesc output records: {len(report['outputs'])}")
    print('Exact native owner/name unresolved:', sum(
        not row['source_declarations'] for row in contracts['contracts']))
    for output in report['outputs']:
        if output['name'] in ('OnKilled', 'OnDemoMapSpawn', 'UseCancel'):
            print(output)
