"""Bake static terrain and brush reflections into the PC vehicle_baldio_csm BSP."""

import argparse
from functools import lru_cache
from io import BytesIO
from itertools import product
from pathlib import Path
import re
import struct
import sys
from zipfile import ZIP_STORED, ZipFile

import numpy as np
from PIL import Image

from assign_l4d2_pbr import atomic_write
from modernize_valve_world_vmts import GAME, installed, material, read
from pack_cubemaps import CUBEMAP_SAMPLE, rewrite_pc_bsp
from preview_valve_world_vmts import decode
from retouch_vehicle_baldio import lump, polygon


PROBES = (
    (-2460, -2300, 140, 64),
    (-4500, -2200, 272, 32),
    (-1200, -4500, 296, 32),
    (-1500, -400, 253, 32),
    (2500, -1800, 202, 32),
    (100, 3900, 404, 32),
    (4500, 4500, 812, 32),
)
SKY_FACES = ("rt", "lf", "bk", "ft", "up", "dn")
GROUND_MATERIAL = "vehicle_baldio/dry_field"


def srgb_to_linear(color):
    return np.where(color <= 0.04045, color / 12.92, ((color + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(color):
    return np.where(color <= 0.0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - 0.055)


def directions(size):
    axis = np.linspace(-1, 1, size, dtype=np.float32) if size > 1 else np.zeros(1, np.float32)
    u, v = np.meshgrid(axis, axis)
    one = np.ones_like(u)
    return np.asarray(((one, -v, -u), (-one, -v, u), (u, one, v),
                       (u, -one, -v), (u, -v, one), (-u, -v, -one))).transpose(0, 2, 3, 1)


def fixed_sky(bsp, content, rays):
    sky = re.search(rb'"skyname"\s+"([^"]+)"', lump(bsp, 0))[1].decode()
    x, y, z = rays.transpose(3, 0, 1, 2)
    s = (-y[0], y[1], x[2], -x[3], -y[4], -y[5])
    t = (z[0], z[1], z[2], z[3], -x[4], x[5])
    result = np.empty_like(rays)
    for face, side in enumerate(SKY_FACES):
        name = f"materials/skybox/{sky}{side}.vtf"
        raw = read(content, name)
        w, h = struct.unpack_from("<HH", raw, 16)
        # These RGBS skies use BGRA8888 at the top mip in the final image resource.
        if struct.unpack_from("<I", raw, 52)[0] != 12:
            raise ValueError(f"Unsupported RGBS sky format in {name}")
        image = np.frombuffer(raw[-w * h * 4:], np.uint8).reshape(h, w, 4)
        pixels = image[np.clip(((1 - t[face]) * w / 2).astype(int), 0, h - 1),
                       np.clip(((1 + s[face]) * w / 2).astype(int), 0, w - 1)] / 255.0
        result[face] = pixels[..., 2::-1] * pixels[..., 3:] * 8.0
    return result


def world_mesh(bsp):
    faces = lump(bsp, 7)
    verts = tuple(struct.iter_unpack("<3f", lump(bsp, 3)))
    edges = tuple(struct.iter_unpack("<2H", lump(bsp, 12)))
    surfedges = tuple(value for value, in struct.iter_unpack("<i", lump(bsp, 13)))
    dispinfo = lump(bsp, 26)
    dispverts = np.frombuffer(lump(bsp, 33), "<f4").reshape(-1, 5)
    texinfo = tuple(struct.iter_unpack("<16fii", lump(bsp, 6)))
    first, count = struct.unpack_from("<2i", lump(bsp, 14), 40)
    triangles, face_ids = [], []
    for face in range(first, first + count):
        info, disp = struct.unpack_from("<2h", faces, face * 56 + 10)
        if info < 0 or texinfo[info][-2] & (0x2 | 0x4 | 0x8 | 0x10 | 0x80):
            continue
        corners = np.asarray(list(polygon(faces, verts, edges, surfedges, face)))
        if disp < 0:
            face_triangles = [(corners[0], corners[i], corners[i + 1]) for i in range(1, len(corners) - 1)]
        else:
            sx, sy, sz, start, _, power = struct.unpack_from("<3f3i", dispinfo, disp * 176)
            corner = np.argmin(np.linalg.norm(corners - (sx, sy, sz), axis=1))
            a, b, c, d = np.roll(corners, -corner, axis=0)
            steps = 1 << power
            row = steps + 1
            delta = dispverts[start:start + row * row]
            xy = np.linspace(0, 1, row)
            base = [(a + (b - a) * x) * (1 - y) + (d + (c - d) * x) * y
                    for x, y in product(xy, repeat=2)]
            points = base + delta[:, :3] * delta[:, 3:4]
            face_triangles = []
            for i, j in product(range(steps), repeat=2):
                k = i * row + j
                a, b, c, d = points[[k, k + row, k + row + 1, k + 1]]
                face_triangles += [(a, b, d), (d, b, c)] if k % 2 else [(a, b, c), (a, c, d)]
        triangles.extend(face_triangles)
        face_ids.extend([face] * len(face_triangles))
    return np.asarray(triangles, np.float32), np.asarray(face_ids), texinfo


class Mesh:
    def __init__(self, triangles):
        self.points = triangles[:, 0]
        self.ab = triangles[:, 1] - self.points
        self.ac = triangles[:, 2] - self.points
        lower, upper = triangles.min(axis=1), triangles.max(axis=1)
        center = (lower + upper) * 0.5

        def tree(ids):
            lo, hi = lower[ids].min(axis=0), upper[ids].max(axis=0)
            if len(ids) <= 12:
                return lo, hi, ids
            axis = np.argmax(np.ptp(center[ids], axis=0))
            order = ids[np.argsort(center[ids, axis], kind="stable")]
            halves = np.split(order, [len(order) // 2])
            return lo, hi, tuple(tree(half) for half in halves)

        self.tree = tree(np.arange(len(triangles)))

    def cast(self, origin, rays):
        rays = rays.reshape(-1, 3)
        inverse = 1 / np.where(rays == 0, 1e-20, rays)
        depth = np.full(len(rays), np.inf, np.float32)
        hit = np.full(len(rays), -1, int)

        def visit(node, ids):
            lo, hi, children = node
            start, end = (lo - origin) * inverse[ids], (hi - origin) * inverse[ids]
            first = np.maximum(0, np.minimum(start, end).max(axis=1))
            last = np.maximum(start, end).min(axis=1)
            ids = ids[(first <= last) & (first <= depth[ids])]
            if not len(ids):
                return
            if isinstance(children, tuple):
                near, far = sorted(children, key=lambda child: np.sum((np.clip(origin, *child[:2]) - origin) ** 2))
                visit(near, ids)
                visit(far, ids)
                return
            ab, ac = self.ab[children], self.ac[children]
            p = np.cross(rays[ids, None, :], ac)
            det = np.sum(ab * p, axis=-1)
            reciprocal = np.divide(1, det, out=np.zeros_like(det), where=abs(det) > 1e-7)
            delta = origin - self.points[children]
            u = np.sum(delta * p, axis=-1) * reciprocal
            q = np.cross(delta, ab)
            v = (rays[ids] @ q.T) * reciprocal
            t = np.sum(ac * q, axis=-1) * reciprocal
            valid = (u >= -1e-5) & (v >= -1e-5) & (u + v <= 1.00001) & (t > 0.1)
            t = np.where(valid, t, np.inf)
            which = t.argmin(axis=1)
            new = t[np.arange(len(ids)), which]
            update = new < depth[ids]
            hit[ids[update]] = children[which[update]]
            depth[ids[update]] = new[update]

        visit(self.tree, np.arange(len(rays)))
        return hit, depth


def color_sampler(bsp, texinfo, content):
    texdata = tuple(struct.iter_unpack("<3f5i", lump(bsp, 2)))
    table = lump(bsp, 43)
    names = [table[o:table.index(b"\0", o)].decode().lower()
             for o, in struct.iter_unpack("<I", lump(bsp, 44))]
    face_lumps = (lump(bsp, 7), lump(bsp, 58))
    light = (lump(bsp, 8), lump(bsp, 53))
    def asset(name):
        local = GAME / name
        return local.read_bytes() if local.is_file() else read(content, name)

    @lru_cache(maxsize=32)
    def texture(name):
        try:
            vmt = asset(f"materials/{name}.vmt")
            scale = 1.0
            if name == GROUND_MATERIAL:
                base = re.search(rb'"\$basetexture"\s+"([^"]+)"', vmt, re.I)[1].decode().lower()
                scale = float(re.search(rb'"\$basetexturetransform"[^\r\n]+\bscale\s+([\d.]+)', vmt, re.I)[1])
            else:
                _, values, _, _ = material(vmt)
                base = values["$basetexture"].lower()
            image, info = decode(asset(f"materials/{base}.vtf"), 128)
            return srgb_to_linear(np.asarray(image, np.float32) / 255), np.asarray((info["width"], info["height"])) / scale
        except (KeyError, ValueError, AssertionError, OSError):
            return None, None

    def apply(color, hits, points, hdr):
        faces = face_lumps[hdr]
        for face in np.unique(hits[hits >= 0]):
            use = hits == face
            pos = points[use]
            i = face * 56
            info, = struct.unpack_from("<h", faces, i + 10)
            offset, = struct.unpack_from("<i", faces, i + 20)
            s0, t0, w, h = struct.unpack_from("<4i", faces, i + 28)
            name = names[texdata[texinfo[info][-1]][3]]
            albedo, size = texture(name)
            mapping = np.asarray(texinfo[info][:16]).reshape(4, 4)
            coords = pos @ mapping[:, :3].T + mapping[:, 3]
            if albedo is None:
                rgb = np.clip(np.asarray(texdata[texinfo[info][-1]][:3]), 0.025, 1.0)
            else:
                u, v = (coords[:, :2] / size % 1.0).T
                rgb = albedo[(v * albedo.shape[0]).astype(int), (u * albedo.shape[1]).astype(int)]
            lighting = 0.45
            if offset >= 0 and w >= 0 and h >= 0 and offset + (w + 1) * (h + 1) * 4 <= len(light[hdr]):
                u, v = np.rint(coords[:, 2:] - (s0, t0)).astype(int).T
                address = offset + 4 * (np.clip(v, 0, h) * (w + 1) + np.clip(u, 0, w))
                samples = np.frombuffer(light[hdr], np.uint8)[address[:, None] + np.arange(4)]
                lighting = np.ldexp(samples[:, :3].astype(np.float32) / 255, samples[:, 3:].view(np.int8))
            color[use] = rgb * lighting

    return apply


@lru_cache(maxsize=7)
def shared_edges(size):
    rays = np.rint(directions(size) * (size - 1)).astype(int)
    edge = np.unique([0, size - 1])
    pixels = {(face, i, j) for face in range(6) for i in edge for j in range(size)}
    pixels.update((face, i, j) for face in range(6) for i in range(size) for j in edge)
    by_direction = {}
    for pixel in sorted(pixels):
        by_direction.setdefault(tuple(rays[pixel]), []).append(pixel)
    return [tuple(np.asarray(points).T) for points in by_direction.values() if len(points) > 1]


def cubemap_vtf(image, hdr):
    size = image.shape[1]
    mip_count = size.bit_length()
    encoded = []
    for mip in range(mip_count):
        width = size >> mip
        if mip:
            image = image.reshape(6, width, 2, width, 2, 3).mean(axis=(2, 4))
        for seam in shared_edges(width):
            image[seam] = image[seam].mean(axis=0)
        if hdr:
            rgba = np.ones((6, width, width, 4), "<f2")
            rgba[..., :3] = np.clip(image, 0, 32)
            encoded.append(rgba.tobytes())
        else:
            bgr = linear_to_srgb(np.clip(image[..., ::-1], 0, 1))
            encoded.append(np.rint(bgr * 255).astype(np.uint8).tobytes())
    header = bytearray(88)
    struct.pack_into("<4sIIIHHIHH", header, 0, b"VTF\0", 7, 5, 88, size, size, 0x4402, 1, 0)
    struct.pack_into("<3f", header, 32, 1, 1, 1)
    struct.pack_into("<fIBIBBH", header, 48, 1, 24 if hdr else 3, mip_count, 0xFFFFFFFF, 0, 0, 1)
    struct.pack_into("<I", header, 68, 1)
    struct.pack_into("<II", header, 80, 0x30, 88)
    return bytes(header) + b"".join(reversed(encoded))


def cubemaps(bsp):
    content = installed()
    triangles, face_ids, texinfo = world_mesh(bsp)
    mesh = Mesh(triangles)
    shade = color_sampler(bsp, texinfo, content)
    for x, y, z, size in PROBES:
        rays = directions(size)
        origin = np.asarray((x, y, z), np.float32)
        hit, depth = mesh.cast(origin, rays)
        points = origin + rays.reshape(-1, 3) * np.where(hit >= 0, depth, 0)[:, None]
        faces = np.where(hit >= 0, face_ids[hit], -1)
        ground = hit.reshape(6, size, size)[5]
        if not np.any(ground >= 0) or not np.any(hit < 0):
            raise ValueError(f"Probe {(x, y, z)} does not see both ground and sky")
        sky = fixed_sky(bsp, content, rays)
        for hdr in (False, True):
            image = sky.copy()
            shade(image.reshape(-1, 3), faces, points, hdr)
            name = f"materials/maps/vehicle_baldio_csm/c{x}_{y}_{z}{'.hdr' if hdr else ''}.vtf"
            yield name, cubemap_vtf(image, hdr)
        print(f"Probe {(x, y, z)} at {size} pixels", flush=True)


def compact_vhv(data):
    version, _, _, stride, vertices, count = struct.unpack_from("<6I", data)
    start = 40 + count * 28
    if version != 2 or stride not in (4, 12) or start > len(data):
        raise ValueError("Unexpected PC VHV header")
    out = bytearray(data[:start])
    end, vertex_count = start, 0
    for i in range(count):
        index = 40 + i * 28
        _, n, offset = struct.unpack_from("<3I", data, index)
        next_end = offset + n * stride
        if not end <= offset <= next_end <= len(data) or any(data[end:offset]):
            raise ValueError("VHV meshes overlap or have nonzero padding")
        struct.pack_into("<I", out, index + 8, len(out))
        out.extend(data[offset:next_end])
        end, vertex_count = next_end, vertex_count + n
    if vertex_count != vertices or any(data[end:]):
        raise ValueError("Unexpected VHV vertex count or trailing data")
    return out


def repack(bsp, probes):
    pak = BytesIO()
    savings = 0
    with ZipFile(BytesIO(lump(bsp, 40))) as source, ZipFile(pak, "w", ZIP_STORED, allowZip64=False) as dest:
        dest.comment = source.comment
        for item in source.infolist():
            if item.filename in probes:
                continue
            data = source.read(item)
            if re.fullmatch(r"sp_(?:hdr_)?\d+\.vhv", item.filename):
                original = len(data)
                data = compact_vhv(data)
                savings += original - len(data)
            dest.writestr(item, data)
        for name, vtf in probes.items():
            dest.writestr(name, vtf)

    samples = b"".join(CUBEMAP_SAMPLE.pack(x, y, z, size.bit_length()) for x, y, z, size in PROBES)
    print(f"Removed {savings:,} bytes of VHV padding", flush=True)
    return rewrite_pc_bsp(bsp, {42: (samples, 0), 40: (pak.getvalue(), 0)}, at_end=(42, 40))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    bsp = args.source.read_bytes()
    if bsp[:8] != b"VBSP\x15\0\0\0" or args.source.name.lower() != "vehicle_baldio_csm.bsp":
        parser.error("Expected the PC vehicle_baldio_csm BSP")
    if args.source.resolve() == args.output.resolve():
        parser.error("Use a separate output for verification before installing")
    reflection_textures = dict(cubemaps(bsp))
    result = repack(bsp, reflection_textures)
    atomic_write(args.output, result)
    print(f"{args.output}: {len(bsp):,} -> {len(result):,} bytes")


if __name__ == "__main__":
    main()
