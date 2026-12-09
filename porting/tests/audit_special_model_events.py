"""Read mounted L4D2 animation events, without extracting or modifying content."""
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'
L4D2 = Path(sys.argv[1])
mounts = [GAME] + [L4D2 / part for part in
    ('update', 'left4dead2_dlc3', 'left4dead2_dlc2', 'left4dead2_dlc1', 'left4dead2')]


def cstring(data, offset):
    return data[offset:data.index(b'\0', offset)].decode('ascii', errors='replace')


def read_vpk(directory, wanted):
    if not directory.is_file():
        return None
    data = directory.read_bytes()
    magic, version, tree_size = struct.unpack_from('<III', data)
    if magic != 0x55AA1234 or version not in (1, 2):
        raise ValueError(f'Unsupported VPK: {directory}')
    start = 12 if version == 1 else 28
    pos = start

    def token():
        nonlocal pos
        value = cstring(data, pos)
        pos = data.index(b'\0', pos) + 1
        return value

    while ext := token():
        while folder := token():
            while name := token():
                _, preload, archive, offset, length, terminator = struct.unpack_from('<IHHIIH', data, pos)
                pos += 18
                if terminator != 0xFFFF:
                    raise ValueError('Invalid VPK directory entry')
                prefix = data[pos:pos + preload]
                pos += preload
                path = ('' if folder == ' ' else folder + '/') + name + '.' + ext
                if path.lower() != wanted.lower():
                    continue
                if archive == 0x7FFF:
                    body = data[start + tree_size + offset:start + tree_size + offset + length]
                else:
                    source = directory.with_name(directory.name.replace('_dir.vpk', f'_{archive:03d}.vpk'))
                    with source.open('rb') as stream:
                        stream.seek(offset)
                        body = stream.read(length)
                if len(body) != length:
                    raise ValueError('Truncated VPK payload')
                return prefix + body
    return None


def load(path):
    for mount in mounts:
        loose = mount / path
        if loose.is_file():
            return loose.read_bytes(), str(loose)
        data = read_vpk(mount / 'pak01_dir.vpk', path)
        if data is not None:
            return data, str(mount / 'pak01_dir.vpk')
    raise FileNotFoundError(path)


report = []
for name in ('hunter', 'charger'):
    path = f'models/infected/anim_{name}.mdl'
    data, source = load(path)
    integer = lambda offset: struct.unpack_from('<i', data, offset)[0]
    if data[:4] != b'IDST' or integer(4) != 49:
        raise ValueError(f'Expected version 49 MDL: {path}')
    count, table = integer(188), integer(192)
    sequences = []
    for index in range(count):
        base = table + index * 212
        label = cstring(data, base + integer(base + 4))
        activity = cstring(data, base + integer(base + 8))
        events = []
        for event_index in range(integer(base + 24)):
            event = base + integer(base + 28) + event_index * 80
            event_name = integer(event + 76)
            events.append(dict(cycle=struct.unpack_from('<f', data, event)[0],
                type=integer(event + 8),
                name=cstring(data, event + event_name) if event_name else str(integer(event + 4)),
                options=cstring(data, event + 12)))
        sequences.append(dict(index=index, label=label, activity=activity, events=events))
    report.append(dict(model=path, source=source, sequences=sequences))
output = ROOT / 'porting/logs/special_model_events.json'
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(report, indent=2), encoding='utf-8')
for model in report:
    print(model['model'], 'sequences:', len(model['sequences']))
    for sequence in model['sequences']:
        if any(word in (sequence['label'] + sequence['activity']).lower()
               for word in ('pounce', 'lunge', 'charge', 'pound', 'pummel')):
            print(sequence)
