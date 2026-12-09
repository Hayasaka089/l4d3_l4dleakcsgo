"""Repair the specific legacy infected runtime material overrides, preserving backups.

Default is verification/dry run. --apply installs the narrow changes.
"""
import argparse
import hashlib
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game' / 'left4dead3'
MATERIALS = GAME / 'materials'
INFECTED = MATERIALS / 'models' / 'infected'
BACKUP = ROOT / 'porting' / 'material_backup' / 'legacy_infected_specular'

def change(data, key, old, new):
    pattern = rb'(?im)^(\s*"?\$' + key.encode() + rb'"?[ \t]+)("?)([^"\s]+)(\2)(?=[ \t\r\n]|$)'
    matches = list(re.finditer(pattern, data))
    assert len(matches) == 1, (key, len(matches))
    value = matches[0].group(3).decode()
    assert value in (old, new), (key, value, 'unexpected local edit')
    return re.sub(pattern, lambda m: m.group(1) + m.group(2) + new.encode() + m.group(4), data)

def texture(data):
    match = re.search(rb'(?im)^\s*"?\$basetexture"?\s+"([^"\r\n]+)"', data)
    assert match, 'missing base texture'
    return match.group(1).decode().replace('\\', '/').lower().removesuffix('.vtf') + '.vtf'

def mounted_vtf(name):
    # Local loose override or a mounted Valve directory VPK, respecting gameinfo.
    local = MATERIALS / name
    if local.is_file():
        assert local.read_bytes()[:4] == b'VTF\0', local
        return str(local)
    from struct import unpack_from
    gameinfo = (GAME / 'gameinfo.txt').read_text()
    wanted = 'materials/' + name.lower()
    for path in re.findall(r'(?im)^\s*game\s+"([^"\n]+)"', gameinfo):
        path = Path(path.replace('|gameinfo_path|', str(GAME) + '/'))
        if path.is_dir() and (path / wanted).is_file():
            assert (path / wanted).read_bytes()[:4] == b'VTF\0'
            return str(path / wanted)
        if not path.is_file() or path.suffix.lower() != '.vpk':
            continue
        with path.open('rb') as f:
            header = f.read(12)
            sig, version, length = unpack_from('<III', header)
            assert sig == 0x55aa1234 and version in (1, 2), path
            if version == 2:
                f.read(16)
            tree = f.read(length)
        pos = 0
        def cstring():
            nonlocal pos
            end = tree.index(0, pos)
            val = tree[pos:end].decode('utf-8', 'replace')
            pos = end + 1
            return val
        while (ext := cstring()):
            while (folder := cstring()):
                while (stem := cstring()):
                    _, preload, archive, offset, size, term = unpack_from('<IHHIIH', tree, pos)
                    pos += 18
                    assert term == 0xffff
                    prefix = tree[pos:pos+preload]
                    pos += preload
                    full = ((folder + '/') if folder != ' ' else '') + stem + '.' + ext
                    if full.lower() != wanted:
                        continue
                    if len(prefix) < 4:
                        payload = path if archive == 0x7fff else path.with_name(path.name.replace('_dir.vpk', f'_{archive:03d}.vpk'))
                        with payload.open('rb') as f:
                            f.seek(offset + (length + (28 if version == 2 else 12) if archive == 0x7fff else 0))
                            prefix += f.read(4 - len(prefix))
                    assert prefix[:4] == b'VTF\0', (path, name)
                    return str(path) + ':' + wanted
    raise AssertionError('unmounted VTF: ' + name)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    assert INFECTED.is_dir(), INFECTED
    hair = (INFECTED / 'smoker/boomer_hair.vmt').read_bytes()
    assert hair == (INFECTED / 'spitter/boomer_hair.vmt').read_bytes()
    assert hair.lstrip().lower().startswith(b'vertexlitgeneric')
    assert b'$alphatest 1' in hair.lower() and b'$nocull 1' in hair.lower()
    changes = {'boomer/boomer_hair.vmt': hair}
    old_hair = (INFECTED / 'boomer/boomer_hair.vmt').read_bytes()
    assert texture(old_hair) == texture(hair)
    assert old_hair == hair or (b'"Character"' in old_hair and b'$wetcoat' in old_hair)
    # Legacy common shared material only: retain tint, wound and blood masks.
    common = 'common/common_infected_shared.vmt'
    data = (INFECTED / common).read_bytes()
    assert re.search(rb'(?im)^\s*\$DISABLEVARIATION\s+1\b', data)
    changes[common] = change(change(data, 'phongboost', '0.8', '0.2'), 'bloodspecboost', '3', '1')
    # L4D1 Hunter uses the mounted retail VMTs; never recreate matte overrides.
    # Preserve water darkening, normal and burn effects; attenuate the extra
    # clearcoat only for body materials with explicitly authored local wetcoat.
    for rel, old in [('hunter/hunter_01.vmt', '0.75'), ('boomer/boomer.vmt', '0.9'), ('smoker/smoker.vmt', '0.9'), ('hulk/hulk_01.vmt', '0.9'), ('witch/witch.vmt', '0.9'), ('witch/witch_hair.vmt', '0.9')]:
        data = (INFECTED / rel).read_bytes()
        assert data.lstrip().startswith(b'"Character"')
        changes[rel] = change(data, 'wetcoatstrength', old, '0.2')
    # Keep the Witch's alpha-tested hair and luminance mask; attenuate its
    # broad flat-normal specular lobe without changing the body material.
    witch_hair = 'witch/witch_hair.vmt'
    data = changes[witch_hair]
    assert re.search(rb'(?im)^\s*\$basemapluminancephongmask\s+1\b', data)
    assert re.search(rb'(?im)^\s*\$alphatest\s+1\b', data)
    changes[witch_hair] = change(data, 'phongboost', '0.5', '0.12')
    # Validate every base texture before any write. The common shared template
    # has no base texture, so validate all local include consumers instead.
    for rel, data in changes.items():
        if rel != common:
            print(rel, 'base:', mounted_vtf(texture(data)))
    consumers = [p for p in (INFECTED / 'common').rglob('*.vmt') if b'common/common_infected_shared.vmt' in p.read_bytes().lower().replace(b'\\', b'/')]
    assert consumers, 'no legacy common include consumers'
    for p in consumers:
        mounted_vtf(texture(p.read_bytes()))
    print('validated legacy common consumers:', len(consumers))
    for rel, data in changes.items():
        dest = INFECTED / rel
        before = dest.read_bytes()
        if before != data and args.apply:
            backup = BACKUP / rel
            backup.parent.mkdir(parents=True, exist_ok=True)
            if not backup.exists():
                shutil.copy2(dest, backup)
            dest.write_bytes(data)
        if args.apply:
            assert dest.read_bytes() == data
        print('unchanged' if before == data else ('installed' if args.apply else 'planned'), rel, hashlib.sha256(data).hexdigest()[:16])
    print('PASS: scoped material paths, mounted base textures, backup and expected parameters' if args.apply else 'PASS: material plan')

if __name__ == '__main__':
    main()
