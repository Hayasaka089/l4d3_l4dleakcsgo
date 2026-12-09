"""Assign PBR to compatible retail L4D2 brush materials in the mod only."""
from collections import Counter
from pathlib import Path
import argparse
import json
import os
import re
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
from modernize_valve_world_vmts import GAME, OUT, VPK, digest, installed, material, read, signature, tokens

REPORT = OUT / 'pbr_applied.json'
BACKUPS = OUT / 'pbr_previous_game'
SUPPORTED = {
    '$basetexture', '$bumpmap', '$surfaceprop', '$surfaceprop2', '$envmap',
    '$model', '$alphatest', '$alphatestreference', '%keywords', '%tooltexture',
}
EXCLUDED = ('materials/dev/', 'materials/tools/', 'materials/editor/',
            'materials/debug/', 'materials/maps/', 'materials/vgui/')


def asset_key(value, extension):
    name = re.sub(r'/+', '/', value.replace(chr(92), '/')).lower()
    if name.startswith('materials/'):
        name = name[len('materials/'):]
    if not name.endswith(extension):
        name += extension
    return 'materials/' + name


def includes(raw):
    ts = tokens(raw)
    return {asset_key(ts[i + 1][0], '.vmt') for i, (key, _, _) in enumerate(ts[:-1])
            if key.lower() in ('include', '#include', '#base') and ts[i + 1][0] not in ('{', '}')}


def regular_normal(raw):
    if len(raw) < 57 or raw[:4] != b'VTF\0':
        return False
    flags = struct.unpack_from('<I', raw, 20)[0]
    encoding = struct.unpack_from('<I', raw, 52)[0]
    return not flags & 0x08000000 and encoding in {0, 1, 2, 3, 11, 12, 13, 14, 15, 20}


def assign(source):
    text = source.decode('latin1')
    _, start, end = tokens(source)[0]
    name = '"PBR"' if text[start:end].startswith('"') else 'PBR'
    output = (text[:start] + name + text[end:]).encode('latin1')
    assert output[:start] + source[start:end] + output[start + len(name):] == source
    assert material(output)[1] == material(source)[1]
    return output


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.pbr-', suffix='.tmp', delete=False) as stream:
        staged = Path(stream.name)
    try:
        with staged.open('wb') as stream:
            stream.write(data)
        os.replace(staged, path)
    finally:
        staged.unlink(missing_ok=True)


def main(apply):
    retail = installed()
    own_path = GAME / 'pak01_dir.vpk'
    own = VPK(own_path) if own_path.is_file() else None
    references = set()
    originals = {}
    reasons = Counter()
    prior = json.loads(REPORT.read_text(encoding='utf-8')) if REPORT.is_file() else {}
    prior_entries = {row['path']: row for row in prior.get('entries', [])}
    for key, (package, _) in sorted(retail.items()):
        if key.startswith('materials/') and key.endswith('.vmt'):
            raw = read(retail, key)
            originals[key] = (package, raw)
            references.update(includes(raw))
    if own:
        for key in own.entries:
            if key.startswith('materials/') and key.endswith('.vmt'):
                references.update(includes(own.read(key)))
    for file in (GAME / 'materials').rglob('*.vmt'):
        references.update(includes(file.read_bytes()))

    entries, pending = [], []
    layers = Counter()
    for key, (package, raw) in originals.items():
        try:
            shader, values, complex_material, _ = material(raw)
        except ValueError:
            reasons['parse_error'] += 1
            continue
        if not package or shader != 'lightmappedgeneric' or key.startswith(EXCLUDED):
            reasons['other_shader_or_non_retail'] += 1
            continue
        if complex_material or set(values) - SUPPORTED or key in references:
            reasons['special_parameters_or_include_parent'] += 1
            continue
        if values.get('$model', '0') != '0' or not values.get('$basetexture'):
            reasons['unsupported_geometry'] += 1
            continue
        texture_keys = [asset_key(values[param], '.vtf') for param in ('$basetexture', '$bumpmap') if values.get(param)]
        if any(tex not in retail for tex in texture_keys):
            reasons['missing_retail_texture'] += 1
            continue
        if len(texture_keys) == 2 and not regular_normal(read(retail, texture_keys[1])):
            reasons['packed_normal_or_ssbump'] += 1
            continue
        if values.get('$envmap', 'env_cubemap').lower() != 'env_cubemap':
            reasons['custom_cubemap'] += 1
            continue

        dest = GAME / key
        if not dest.resolve().is_relative_to((GAME / 'materials').resolve()):
            raise ValueError(f'Unsafe destination: {dest}')
        local = dest.read_bytes() if dest.is_file() else None
        old = prior_entries.get(key)
        if local is not None and old and digest(local) == old['output_sha256']:
            if digest(raw) == old['source_sha256']:
                entries.append(old)
                layers[old['layer']] += 1
            else:
                reasons['retail_source_changed_since_assignment'] += 1
            continue
        if local is not None and signature(local) != signature(raw):
            reasons['local_override'] += 1
            continue
        if local is None and own and key in own.entries and signature(own.read(key)) != signature(raw):
            reasons['mod_vpk_override'] += 1
            continue
        source = raw if local is None else local
        output = assign(source)
        layer = package.path.parent.name
        layers[layer] += 1
        entries.append(dict(path=key, layer=layer, source_sha256=digest(raw),
                            output_sha256=digest(output), previous_sha256=digest(local) if local is not None else None))
        pending.append((dest, local, output))

    report = dict(audited=len(originals), assigned=len(entries), by_layer=dict(layers),
                  excluded=dict(reasons), entries=entries)
    if apply:
        for dest, previous, output in pending:
            if previous is None:
                if dest.exists():
                    raise ValueError(f'File appeared while auditing: {dest}')
            else:
                if dest.read_bytes() != previous:
                    raise ValueError(f'File changed while auditing: {dest}')
                backup = BACKUPS / dest.relative_to(GAME)
                if backup.exists():
                    if backup.read_bytes() != previous:
                        raise ValueError(f'Backup already contains a different version: {backup}')
                else:
                    atomic_write(backup, previous)
            atomic_write(dest, output)
        atomic_write(REPORT, (json.dumps(report, indent=2) + '\n').encode('utf-8'))
    print(json.dumps({**report, 'entries': None, 'new_overrides': len(pending)}, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--apply', action='store_true')
    main(parser.parse_args().apply)
