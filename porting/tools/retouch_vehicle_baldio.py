"""Apply the vehicle_baldio_csm terrain and environment pass to its existing BSP."""

import argparse
from collections import defaultdict
from itertools import product
import math
from pathlib import Path
import random
import re
import struct
import sys

sys.dont_write_bytecode = True

from assign_l4d2_pbr import atomic_write
from modernize_valve_world_vmts import LAYERS, ROOT, VALVE, VPK
from pack_cubemaps import LUMP_HEADER, read_lump


MAP_NAME = 'vehicle_baldio_csm.bsp'
GAME_LUMP = struct.Struct('<4sHHii')
STATIC_PROP = b'prps'
PROP_SIZE = 76
DISP_SIZE = 176
BIN_SIZE = 256
ENVIRONMENT = ROOT / 'porting/examples/vehicle_baldio_csm_environment.ent'


def lump(bsp, index):
    offset, length = read_lump(bsp, index)
    return bsp[offset:offset + length]


def vec_sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def polygon(faces, vertices, edges, surfedges, face):
    _, _, _, first, count = struct.unpack_from('<HBBih', faces, face * 56)
    for index in surfedges[first:first + count]:
        yield vertices[edges[abs(index)][index < 0]]


class Terrain:
    def __init__(self, bsp):
        self.bins = defaultdict(list)
        faces = lump(bsp, 7)
        vertices = list(struct.iter_unpack('<3f', lump(bsp, 3)))
        edges = list(struct.iter_unpack('<2H', lump(bsp, 12)))
        surfedges = [item[0] for item in struct.iter_unpack('<i', lump(bsp, 13))]
        displacements = lump(bsp, 26)
        displaced = list(struct.iter_unpack('<5f', lump(bsp, 33)))
        if len(displacements) % DISP_SIZE:
            raise ValueError('Invalid displacement lump')

        for offset in range(0, len(displacements), DISP_SIZE):
            sx, sy, sz, first, _, power = struct.unpack_from('<3f3i', displacements, offset)
            face = struct.unpack_from('<H', displacements, offset + 36)[0]
            corners = list(polygon(faces, vertices, edges, surfedges, face))
            if len(corners) != 4 or power not in (2, 3, 4):
                raise ValueError('Invalid displacement face')
            start = min(range(4), key=lambda k: math.dist(corners[k], (sx, sy, sz)))
            if math.dist(corners[start], (sx, sy, sz)) > 1:
                raise ValueError('Displacement start does not match its face')
            a, b, c, d = corners[start:] + corners[:start]
            steps = 1 << power
            row = steps + 1
            points = []
            for i, j in product(range(row), repeat=2):
                x, y = i / steps, j / steps
                v = displaced[first + i * row + j]
                points.append(tuple((a[k] + (b[k] - a[k]) * x) * (1 - y) +
                                    (d[k] + (c[k] - d[k]) * x) * y + v[k] * v[3]
                                    for k in range(3)))

            # Match CCoreDispInfo's alternating diagonals in the collision mesh.
            for i, j in product(range(steps), repeat=2):
                index = i * row + j
                a, b, c, d = (points[k] for k in (index, index + row, index + row + 1, index + 1))
                triangles = ((a, b, d), (d, b, c)) if index % 2 else ((a, b, c), (a, c, d))
                for triangle in triangles:
                    self.add_triangle(*triangle)

    def add_triangle(self, a, b, c):
        normal = cross(vec_sub(b, a), vec_sub(c, a))
        if abs(normal[2]) < 1e-6:
            return
        normal = tuple(value * math.copysign(1, normal[2]) / math.hypot(*normal) for value in normal)
        xmin, xmax = sorted((min(a[0], b[0], c[0]), max(a[0], b[0], c[0])))
        ymin, ymax = sorted((min(a[1], b[1], c[1]), max(a[1], b[1], c[1])))
        for ix in range(math.floor(xmin / BIN_SIZE), math.floor(xmax / BIN_SIZE) + 1):
            for iy in range(math.floor(ymin / BIN_SIZE), math.floor(ymax / BIN_SIZE) + 1):
                self.bins[ix, iy].append((a, b, c, normal))

    def sample(self, x, y):
        hit = None
        for a, b, c, normal in self.bins.get((math.floor(x / BIN_SIZE), math.floor(y / BIN_SIZE)), ()):
            den = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            u = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / den
            v = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / den
            if u >= -1e-5 and v >= -1e-5 and u + v <= 1.00001:
                z = a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2])
                if hit is None or z > hit[0]:
                    hit = (z, normal)
        return hit


def static_props(bsp):
    directory = lump(bsp, 35)
    count = struct.unpack_from('<i', directory)[0]
    entries = []
    for index in range(count):
        name, flags, version, offset, size = GAME_LUMP.unpack_from(directory, 4 + index * GAME_LUMP.size)
        if flags or offset < 0 or offset + size > len(bsp):
            raise ValueError('Unexpected game lump layout')
        entries.append((name, flags, version, bytes(bsp[offset:offset + size])))
    index = next(i for i, entry in enumerate(entries) if entry[0] == STATIC_PROP)
    _, _, version, data = entries[index]
    if version != 10:
        raise ValueError('Expected v10 static props')
    model_count = struct.unpack_from('<i', data)[0]
    models = [data[4 + i * 128:132 + i * 128].split(b'\0')[0].decode() for i in range(model_count)]
    offset = 4 + model_count * 128
    dictionary = data[:offset]
    leaf_count = struct.unpack_from('<i', data, offset)[0]
    leaves = struct.unpack_from(f'<{leaf_count}H', data, offset + 4)
    offset += 4 + 2 * leaf_count
    prop_count = struct.unpack_from('<i', data, offset)[0]
    records = data[offset + 4:]
    if len(records) != prop_count * PROP_SIZE:
        raise ValueError('Unexpected static prop record size')
    return entries, index, dictionary, models, leaves, records


def model_support(models):
    packages = [VPK(VALVE / layer / 'pak01_dir.vpk') for layer in LAYERS]
    for name in models:
        package = next(p for p in packages if name in p.entries)
        mdl = package.read(name)
        vvd = package.read(name.removesuffix('.mdl') + '.vvd')
        if mdl[:4] != b'IDST' or vvd[:4] != b'IDSV' or mdl[8:12] != vvd[8:12]:
            raise ValueError(f'Model and vertices do not match: {name}')
        bounds = struct.unpack_from('<6f', mdl, 104)
        count = struct.unpack_from('<i', vvd, 16)[0]
        offset = struct.unpack_from('<i', vvd, 56)[0]
        supports = {}
        cell = 72 if 'fallentree' in name else 16 if 'rock' in name else 8
        for i in range(count):
            v = struct.unpack_from('<3f', vvd, offset + i * 48 + 16)
            if v[2] < bounds[2] + (bounds[5] - bounds[2]) * 0.23:
                key = (math.floor(v[0] / cell), math.floor(v[1] / cell))
                if key not in supports or v[2] < supports[key][2]:
                    supports[key] = v
        corners = list(product(*zip(bounds[:3], bounds[3:])))
        yield (corners, list(supports.values()))


def angle_matrix(pitch, yaw, roll):
    p, y, r = map(math.radians, (pitch, yaw, roll))
    sp, cp = math.sin(p), math.cos(p)
    sy, cy = math.sin(y), math.cos(y)
    sr, cr = math.sin(r), math.cos(r)
    return ((cp * cy, sr * sp * cy - cr * sy, cr * sp * cy + sr * sy),
            (cp * sy, sr * sp * sy + cr * cy, cr * sp * sy - sr * cy),
            (-sp, sr * cp, cr * cp))


def rotate(vector, matrix):
    return tuple(dot(row, vector) for row in matrix)


def slope_angles(normal, yaw, maximum):
    sine, cosine = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    nx, ny, nz = normal
    pitch = math.degrees(math.atan2(nx * cosine + ny * sine, nz))
    roll = math.degrees(math.asin(max(-1, min(1, nx * sine - ny * cosine))))
    length = math.hypot(pitch, roll)
    return (pitch, roll) if length <= maximum else (pitch * maximum / length, roll * maximum / length)


class PropLeaves:
    def __init__(self, bsp):
        self.planes = list(struct.iter_unpack('<4fi', lump(bsp, 1)))
        self.nodes = [node[:3] for node in struct.iter_unpack('<3i6h2Hh2x', lump(bsp, 5))]
        raw = lump(bsp, 10)
        if len(raw) % 32:
            raise ValueError('Unexpected BSP leaf format')
        self.contents = [struct.unpack_from('<i', raw, i)[0] for i in range(0, len(raw), 32)]

    def for_model(self, corners, matrix, origin):
        points = [rotate(corner, matrix) for corner in corners]
        bounds = [(min(axis), max(axis)) for axis in zip(*points)]
        center = tuple(x + (lo + hi) * 0.5 for x, (lo, hi) in zip(origin, bounds))
        half = tuple((hi - lo) * 0.5 + 1.0 for lo, hi in bounds)
        pending = [0]
        leaves = set()
        while pending:
            node = pending.pop()
            if node < 0:
                leaf = -node - 1
                if not self.contents[leaf] & 1:
                    leaves.add(leaf)
                continue
            plane, front, back = self.nodes[node]
            normal = self.planes[plane][:3]
            dist = dot(normal, center) - self.planes[plane][3]
            radius = dot(tuple(map(abs, normal)), half)
            if dist + radius >= 0:
                pending.append(front)
            if dist - radius < 0:
                pending.append(back)
        if not leaves or max(leaves) > 65535:
            raise ValueError(f'Prop has no valid open leaves at {origin}')
        return tuple(sorted(leaves))


def grounded_props(bsp):
    entries, entry_index, dictionary, models, old_leaves, old_records = static_props(bsp)
    model_data = list(model_support(models))
    terrain = Terrain(bsp)
    view = PropLeaves(bsp)
    rng = random.Random(11807)
    records = bytearray(old_records)
    leaves, shared = [], {}
    changes = defaultdict(list)

    for i, offset in enumerate(range(0, len(records), PROP_SIZE)):
        x, y, z, pitch, yaw, roll, model, first, count = struct.unpack_from('<6f3H', records, offset)
        name = Path(models[model]).stem
        corners, supports = model_data[model]
        position = (x, y, z)
        touched = old_leaves[first:first + count]
        contact = terrain.sample(x, y)
        if not contact:
            raise ValueError(f'Prop {i} lies outside the sampled terrain')

        # Break the repeated rows on the grass-covered slope. Keep the vehicle
        # route and the positions of the trees, rocks and hay bales clear.
        if i < 69 and name == 'urban_grass_bush01':
            nx, ny = x + rng.uniform(-78, 78), y + rng.uniform(-105, 105)
            candidate = terrain.sample(nx, ny)
            if candidate and candidate[1][2] > 0.80 and abs(candidate[0] - contact[0]) < 42:
                x, y, contact = nx, ny, candidate
                yaw = (yaw + rng.uniform(-38, 38)) % 360

        if 'urban_tree' in name:
            bury, lean, limit = 3.5, 5.5, 18
        elif 'rock' in name:
            bury, lean, limit = 17, 18, 44
        elif 'fallentree' in name:
            bury, lean, limit = 4, 19, 70
        elif 'haybails' in name:
            bury, lean, limit = 2.5, 10, 20
        else:
            bury, lean, limit = 2.5, 17, 82

        normal = contact[1]
        if 'fallentree' in name:
            # Fit the log to the slope across its length, not the triangle at
            # its origin. Local Y is the long axis of this model.
            sine, cosine = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
            start = terrain.sample(x - 48 * sine, y + 48 * cosine)
            end = terrain.sample(x - 448 * sine, y + 448 * cosine)
            if start and end:
                slope = (end[0] - start[0]) / 400
                normal = (slope * sine, -slope * cosine, 1)
                normal = tuple(component / math.hypot(*normal) for component in normal)

        pitch, roll = slope_angles(normal, yaw, lean)
        matrix = angle_matrix(pitch, yaw, roll)
        heights = []
        for support in supports:
            ox, oy, oz = rotate(support, matrix)
            height = terrain.sample(x + ox, y + oy)
            if height:
                heights.append(height[0] - oz)
        if not heights:
            raise ValueError(f'No footing samples for {name} at {x}, {y}')

        # The low side of the contact patch seats the model into the slope.
        # Cap corrections so distant props keep their authored silhouettes.
        heights.sort()
        base = heights[len(heights) // 4] - bury
        new_z = min(max(base, z - limit), z + limit)
        new_origin = (x, y, new_z)
        if math.dist(position, new_origin) > 0.1 or math.hypot(pitch, roll) > 0.1:
            touched = view.for_model(corners, matrix, new_origin)
            struct.pack_into('<6f', records, offset, *new_origin, pitch, yaw, roll)
            changes[name].append((math.dist(position, new_origin), new_z - contact[0]))

        if touched not in shared:
            shared[touched] = len(leaves)
            leaves.extend(touched)
        if len(leaves) > 65535:
            raise ValueError('Static prop leaf table exceeds v10 limits')
        struct.pack_into('<2H', records, offset + 26, shared[touched], len(touched))

    data = (dictionary + struct.pack(f'<i{len(leaves)}H', len(leaves), *leaves) +
            struct.pack('<i', len(records) // PROP_SIZE) + records)
    entries[entry_index] = entries[entry_index][:3] + (data,)
    for name, corrections in changes.items():
        print(f'{name}: {len(corrections)} adjusted, max movement {max(row[0] for row in corrections):.2f}')
    print(f'{sum(map(len, changes.values()))} placed props, {len(leaves)} BSP leaf references')
    return entries


def named_entities(source):
    for match in re.finditer(rb'(?ms)^\{[ \t]*\r?\n.*?^\}', source):
        fields = dict(re.findall(rb'"([^"\r\n]+)"\s+"([^"\r\n]*)"', match[0]))
        yield match, fields


def replace_environment(bsp):
    profile = ENVIRONMENT.read_bytes().replace(b'\r\n', b'\n')
    replacements = {(fields[b'classname'], fields[b'targetname'])
                    for _, fields in named_entities(profile)}
    existing = lump(bsp, 0)
    chunks = []
    offset = 0
    for match, fields in named_entities(existing):
        if (fields.get(b'classname'), fields.get(b'targetname')) in replacements:
            chunks.append(existing[offset:match.start()])
            offset = match.end()
    chunks.append(existing[offset:].rstrip(b'\0\r\n'))
    return b''.join(chunks) + b'\n' + profile.rstrip() + b'\n\0'


def normalize_deck_faces(bsp):
    vehicle = next(fields for _, fields in named_entities(lump(bsp, 0))
                   if fields.get(b'classname') == b'func_vehicle' and fields.get(b'targetname') == b'baldio_vehicle')
    model = int(vehicle[b'model'][1:])
    first, count = struct.unpack_from('<2i', lump(bsp, 14), model * 48 + 40)
    planes = lump(bsp, 1)
    texinfo, texdata = lump(bsp, 6), lump(bsp, 2)
    strings, indices = lump(bsp, 43), lump(bsp, 44)

    for index in (7, 58):
        start, length = read_lump(bsp, index)
        if not length:
            continue
        fixed = 0
        for face in range(first, first + count):
            offset = start + face * 56
            plane, side, _, _, _, texture = struct.unpack_from('<HBBihh', bsp, offset)
            nx, ny, nz, distance, _ = struct.unpack_from('<4fi', planes, plane * 20)
            if (nx, ny, nz, distance, side) != (0, 0, -1, 28, 1):
                continue
            tex = struct.unpack_from('<i', texinfo, texture * 72 + 68)[0]
            slot = struct.unpack_from('<i', texdata, tex * 32 + 12)[0]
            name = struct.unpack_from('<i', indices, slot * 4)[0]
            if strings[name:strings.index(0, name)].lower() != b'metal/ironmetal01':
                continue
            opposite = plane ^ 1
            if struct.unpack_from('<4f', planes, opposite * 20) != (0, 0, 1, -28):
                raise ValueError('Deck does not have an equivalent front-facing plane')
            # Equivalent polygon representation for installed engines that still
            # ignore the plane side. The brush collision planes are untouched.
            struct.pack_into('<HB', bsp, offset, opposite, 0)
            fixed += 1
        print(f'{fixed} deck faces normalized in lump {index}')


def append_lump(bsp, index, data):
    bsp.extend(b'\0' * (-len(bsp) % 4))
    header = 8 + LUMP_HEADER.size * index
    _, _, version, _ = LUMP_HEADER.unpack_from(bsp, header)
    LUMP_HEADER.pack_into(bsp, header, len(bsp), len(data), version, 0)
    bsp.extend(data)


def append_game_lump(bsp, entries):
    directory_size = 4 + GAME_LUMP.size * len(entries)
    origin = (len(bsp) + 3) & ~3
    data = bytearray(directory_size)
    struct.pack_into('<i', data, 0, len(entries))
    for i, (name, flags, version, payload) in enumerate(entries):
        data.extend(b'\0' * (-len(data) % 4))
        GAME_LUMP.pack_into(data, 4 + i * GAME_LUMP.size, name, flags, version,
                            origin + len(data), len(payload))
        data.extend(payload)
    append_lump(bsp, 35, data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.input.name.lower() != MAP_NAME or args.output.name.lower() != MAP_NAME:
        parser.error(f'Expected {MAP_NAME}')
    if args.input.resolve() == args.output.resolve() or args.output.exists():
        parser.error('Choose a new output path')
    bsp = bytearray(args.input.read_bytes())
    if bsp[:8] != b'VBSP\x15\0\0\0':
        raise ValueError('Expected Source BSP version 21')
    entries = grounded_props(bsp)
    entities = replace_environment(bsp)
    normalize_deck_faces(bsp)
    append_game_lump(bsp, entries)
    append_lump(bsp, 0, entities)
    atomic_write(args.output, bsp)


if __name__ == '__main__':
    main()
