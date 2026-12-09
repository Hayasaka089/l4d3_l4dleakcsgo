"""Update stale imported audio scripts from the installed L4D2 search paths.

Retail files are read-only. Custom definitions are preserved; every changed
local file is backed up. Run from the source root with L4D2 installed.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import time
import zlib

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'


class VPK:
    def __init__(self, path):
        self.path = path
        self.data = path.read_bytes()
        magic, version, tree = struct.unpack_from('<3I', self.data)
        assert magic == 0x55AA1234 and version in (1, 2), path
        self.offset = (28 if version == 2 else 12) + tree
        self.pos = 28 if version == 2 else 12
        self.entries = {}
        while (extension := self.string()):
            while (directory := self.string()):
                while (name := self.string()):
                    crc, preload, archive, offset, size, end = struct.unpack_from('<IHHIIH', self.data, self.pos)
                    self.pos += 18
                    assert end == 0xffff
                    prefix = self.data[self.pos:self.pos+preload]
                    self.pos += preload
                    key = (('' if directory == ' ' else directory+'/') + name + '.'+extension).lower()
                    self.entries[key] = (crc, archive, offset, size, prefix)

    def string(self):
        end = self.data.index(0, self.pos)
        result = self.data[self.pos:end].decode('latin1')
        self.pos = end+1
        return result

    def read(self, key):
        item = self.entries.get(key.lower())
        if item is None:
            return None
        crc, archive, offset, size, result = item
        if size:
            path = self.path if archive == 0x7fff else self.path.with_name(self.path.name.replace('_dir', f'_{archive:03}'))
            with path.open('rb') as stream:
                stream.seek(offset + (self.offset if archive == 0x7fff else 0))
                result += stream.read(size)
        assert zlib.crc32(result) == crc, key
        return result


def definitions(raw):
    """Return complete top-level sound blocks with their original bytes."""
    tokens = list(re.finditer(rb'//[^\r\n]*|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+', raw))
    depth, start, name = 0, None, None
    result = {}
    for token in tokens:
        value = token[0]
        if value.startswith(b'//'):
            continue
        if value == b'{':
            depth += 1
        elif value == b'}':
            depth -= 1
            assert depth >= 0
            if depth == 0 and start is not None:
                result[name] = raw[start:token.end()]
                start = None
        elif depth == 0:
            start, name = token.start(), value.strip(b'"').lower()
    assert depth == 0
    return result


def main():
    info = (GAME/'gameinfo.txt').read_text(encoding='utf-8-sig')
    paths = re.findall(r'^\s*game\s+"([^"\r\n]+_dir\.vpk)"', info, re.M | re.I)
    archives = [VPK(Path(p)) for p in paths if '|gameinfo_path|' not in p and Path(p).is_file()]
    assert archives, 'No installed L4D2 VPK search paths found'

    def versions(key):
        return [data for archive in archives if (data := archive.read(key)) is not None]

    manifests = {'scripts/game_sounds_manifest.txt': ('precache_file', 'preload_file', 'autocache_file'),
                 'scripts/soundscapes_manifest.txt': ('file',)}
    plan, origin = {}, {}
    # Current L4D2 already ships the v3 summary/bvcd4 layout used by this branch.
    # Replace an old imported image only when every previous scene is retained.
    def scene_index(data):
        magic, version, count, strings, offset = struct.unpack_from('<5I', data)
        assert magic == 0x46495356 and version == 3 and strings < 32768
        assert offset+count*16 <= len(data)
        ids = []
        for i in range(count):
            crc, payload, size, summary = struct.unpack_from('<4I', data, offset+i*16)
            duration, speech, sounds = struct.unpack_from('<3I', data, summary)
            assert payload+size <= len(data) and summary+12+sounds*4 <= len(data)
            assert sounds < 200
            assert all(x < strings for x in struct.unpack_from('<'+'I'*sounds, data, summary+12))
            ids.append(crc)
        assert ids == sorted(set(ids))
        return set(ids)

    for archive in archives:
        image = archive.path.parent/'scenes/scenes.image'
        if image.is_file():
            new = image.read_bytes()
            old = (GAME/'scenes/scenes.image').read_bytes()
            if scene_index(old) <= scene_index(new):
                plan['scenes/scenes.image'] = new
                origin['scenes/scenes.image'] = 'mounted v3 scene image; all previous scene CRCs retained'
            break
    for key, kinds in manifests.items():
        local = (GAME/key).read_bytes()
        mounted = versions(key)
        assert mounted, key
        entries = lambda data: re.findall(rb'"(' + b'|'.join(x.encode() for x in kinds) + rb')"\s*"([^"\r\n]+)"', data, re.I)
        combined = entries(mounted[0]) + entries(local)
        seen, unique = set(), []
        for kind, name in combined:
            name = name.replace(b'\\', b'/')
            if name.lower() not in seen:
                unique.append((kind, name)); seen.add(name.lower())
        plan[key] = b'// L4D2 mounted audio plus local campaign additions.\r\n'+key.rsplit('/', 1)[1].removesuffix('.txt').encode()+b'\r\n{\r\n'
        for kind, name in unique:
            plan[key] += b'\t"'+kind+b'" "'+name+b'"\r\n'
            bank = name.decode('ascii')
            candidates = versions(bank)
            if not candidates:
                continue  # Local custom campaign banks stay local.
            path = GAME/bank
            old = path.read_bytes() if path.is_file() else b''
            if not old or old in candidates:
                plan[bank] = candidates[0]
                origin[bank] = 'mounted retail (stale/missing local copy)'
            else:
                existing = definitions(old)
                missing = [block for token, block in definitions(candidates[0]).items() if token not in existing]
                if missing:
                    plan[bank] = old + b'\r\n// Missing definitions from installed L4D2.\r\n' + b'\r\n\r\n'.join(missing)+b'\r\n'
                    origin[bank] = f'{len(missing)} missing definitions; local overrides retained'
        plan[key] += b'}\r\n'

    backup = ROOT/'porting/deployment_backup'/time.strftime('audio-content-%Y%m%d-%H%M%S')
    changes = []
    for tree, label in ((GAME, 'game'), (ROOT/'runtime/left4dead3', 'runtime')):
        for key, new in plan.items():
            path = tree/key
            old = path.read_bytes() if path.is_file() else None
            if old == new:
                continue
            if old is not None:
                saved = backup/label/key
                saved.parent.mkdir(parents=True, exist_ok=True)
                saved.write_bytes(old)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(new)
            changes.append({'tree': label, 'file': key, 'reason': origin.get(key, 'manifest union'),
                            'sha256': hashlib.sha256(new).hexdigest()})
    report = {'archives': [str(a.path) for a in archives], 'backup': str(backup), 'changes': changes}
    (ROOT/'porting/audio_content_repair.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(f'Updated {len(changes)} audio script copies; retail VPK CRCs verified; custom definitions preserved.')


if __name__ == '__main__':
    main()
