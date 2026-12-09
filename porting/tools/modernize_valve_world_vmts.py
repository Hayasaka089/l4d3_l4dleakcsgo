"""Audit installed Valve VPK materials and apply an explicit, reviewable VMT plan.

Reads texture data only; never extracts/copies/modifies VTF files.
"""
from pathlib import Path
import argparse
import collections
import hashlib
import json
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'
VALVE = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
OUT = ROOT / 'porting/material_audit'
LAYERS = ['update', 'left4dead2_dlc3', 'left4dead2_dlc2', 'left4dead2_dlc1', 'left4dead2']
TOKEN = re.compile(r'//[^\r\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+', re.S)


class VPK:
    def __init__(self, path):
        self.path = path
        self.data = path.read_bytes()
        signature, version, tree_size = struct.unpack_from('<III', self.data)
        assert signature == 0x55AA1234 and version in (1, 2), path
        self.header = 12 if version == 1 else 28
        self.tree_end = self.header + tree_size
        self.entries = {}
        pos = self.header

        def string():
            nonlocal pos
            end = self.data.index(0, pos, self.tree_end)
            value = self.data[pos:end].decode('latin1')
            pos = end + 1
            return value

        while True:
            extension = string()
            if not extension:
                break
            while True:
                folder = string()
                if not folder:
                    break
                while True:
                    name = string()
                    if not name:
                        break
                    crc, preload, archive, offset, size, terminator = struct.unpack_from('<IHHIIH', self.data, pos)
                    assert terminator == 0xFFFF
                    pos += 18
                    prefix = self.data[pos:pos + preload]
                    pos += preload
                    key = ((folder + '/') if folder != ' ' else '') + name + '.' + extension
                    self.entries[key.lower()] = (crc, archive, offset, size, prefix)

    def read(self, key):
        crc, archive, offset, size, prefix = self.entries[key]
        if archive == 0x7FFF:
            payload = self.data[self.tree_end + offset:self.tree_end + offset + size]
        elif size:
            source = self.path.with_name(self.path.name.replace('_dir.vpk', f'_{archive:03}.vpk'))
            with source.open('rb') as stream:
                stream.seek(offset)
                payload = stream.read(size)
        else:
            payload = b''
        data = prefix + payload
        assert len(payload) == size and zlib.crc32(data) == crc, key
        return data


def installed():
    result = {}
    for layer in LAYERS:
        package = VPK(VALVE / layer / 'pak01_dir.vpk')
        # Same precedence as the game's current SearchPaths (VPK before loose).
        for key in package.entries:
            result.setdefault(key, (package, key))
        for extension in ('*.vmt', '*.vtf'):
            for loose in (VALVE / layer / 'materials').rglob(extension):
                result.setdefault(loose.relative_to(VALVE / layer).as_posix().lower(), (None, loose))
    return result


def read(index, key):
    package, source = index[key.lower()]
    return package.read(source) if package else source.read_bytes()


def tokens(raw):
    text = raw.decode('latin1')
    return [(m.group()[1:-1] if m.group().startswith('"') else m.group(), m.start(), m.end())
            for m in TOKEN.finditer(text) if not m.group().startswith(('//', '/*'))]


def material(raw):
    ts = tokens(raw)
    if len(ts) < 4 or ts[1][0] != '{':
        raise ValueError('Not a material block')
    depth, values, nested, close = 1, {}, False, None
    i = 2
    while i < len(ts):
        word = ts[i][0]
        if word == '}':
            depth -= 1
            if depth == 0:
                close = ts[i][1]
                break
            i += 1
        elif word == '{':
            nested = True
            depth += 1
            i += 1
        elif depth == 1 and i + 1 < len(ts) and ts[i + 1][0] not in '{}':
            key = word.lower()
            if key in values:
                nested = True  # Duplicate/conditional keys require manual review.
            values[key] = ts[i + 1][0]
            i += 2
        else:
            i += 1
    if close is None:
        raise ValueError('Unclosed material block')
    return ts[0][0].lower(), values, nested, close


def signature(raw):
    # Compare token content without changing values, comments or formatting.
    return [x[0].lower().replace(chr(92), '/') for x in tokens(raw)]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inventory(index):
    records, shaders, errors = [], collections.Counter(), []
    for key, (package, source) in sorted(index.items()):
        if not key.startswith('materials/') or not key.endswith('.vmt'):
            continue
        try:
            raw = read(index, key)
            shader, values, nested, _ = material(raw)
            shaders[shader] += 1
            if shader != 'lightmappedgeneric':
                continue
            dest = GAME / key
            records.append(dict(path=key, source=str(package.path if package else source),
                                sha256=digest(raw), values=values, complex=nested,
                                local='absent' if not dest.exists() else
                                'valve_equivalent' if signature(raw) == signature(dest.read_bytes()) else 'modified'))
        except (ValueError, AssertionError) as error:
            errors.append(dict(path=key, error=str(error)))
    return dict(shaders=dict(shaders), lightmapped=records, errors=errors)


def apply(index, plan):
    applied = []
    prior_path = OUT / 'applied.json'
    prior = {x['path']: x for x in json.loads(prior_path.read_text())} if prior_path.exists() else {}
    allowed = {'$normalstrength', '$normalblendrnm', '$detailcontrast', '$detailfadestart',
               '$detailfadeend', '$envmaproughness', '$envmapf0'}
    for entry in plan:
        key, additions = entry['path'], entry['additions']
        assert key.startswith('materials/') and key.endswith('.vmt') and '..' not in Path(key).parts
        assert additions and set(additions) <= allowed
        raw = read(index, key)
        shader, values, complex_material, close = material(raw)
        assert shader == 'lightmappedgeneric' and not complex_material, key
        assert not (set(values) & set(additions)), key
        assert digest(raw) == entry['source_sha256'], key
        text = raw.decode('latin1')
        nl = '\r\n' if '\r\n' in text else '\n'
        block = nl + '\t// L4D3: conservative surface controls; Valve parameters retained.' + nl
        block += ''.join(f'\t"{k}" "{v}"{nl}' for k, v in additions.items())
        output = (text[:close] + block + text[close:]).encode('latin1')
        # Removing the one insertion must restore Valve's exact bytes.
        assert output[:close] + output[close + len(block):] == raw
        _, final_values, _, _ = material(output)
        assert all(final_values[k] == v for k, v in values.items())
        dest = GAME / key
        assert dest.resolve().is_relative_to((GAME / 'materials').resolve())
        if dest.exists() and dest.read_bytes() == output:
            # Re-running a plan must not erase the original provenance manifest.
            assert key in prior and prior[key]['output_sha256'] == digest(output), key
            applied.append(prior[key])
            continue
        previous = dest.read_bytes() if dest.exists() else None
        assert previous is None or signature(previous) == signature(raw), f'Local edit: {key}'
        backup = OUT / 'originals' / key
        backup.parent.mkdir(parents=True, exist_ok=True)
        if backup.exists():
            assert backup.read_bytes() == raw
        else:
            backup.write_bytes(raw)
        if previous is not None:
            old = OUT / 'previous_game' / key
            old.parent.mkdir(parents=True, exist_ok=True)
            if not old.exists():
                old.write_bytes(previous)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(output)
        applied.append(dict(**entry, output_sha256=digest(output), previous_sha256=digest(previous) if previous else None,
                            source=str(index[key][0].path if index[key][0] else index[key][1])))
    return applied


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--apply', type=Path)
    args = parser.parse_args()
    OUT.mkdir(exist_ok=True)
    index = installed()
    if args.apply:
        result = apply(index, json.loads(args.apply.read_text()))
        (OUT / 'applied.json').write_text(json.dumps(result, indent=2))
        print('Applied VMT-only overrides:', len(result))
    else:
        result = inventory(index)
        (OUT / 'inventory.json').write_text(json.dumps(result, indent=2))
        print(json.dumps(dict(shaders=result['shaders'], lightmapped=len(result['lightmapped']),
                              local=dict(collections.Counter(x['local'] for x in result['lightmapped'])),
                              errors=len(result['errors'])), indent=2))
