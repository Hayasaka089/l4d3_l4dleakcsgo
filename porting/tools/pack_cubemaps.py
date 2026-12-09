"""Embed cubemaps exported by buildcubemaps into a PC BSP."""

import argparse
from io import BytesIO
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile
from zipfile import BadZipFile, ZipFile


LUMP_HEADER = struct.Struct("<iiii")
CUBEMAP_SAMPLE = struct.Struct("<iiiB3x")
HEADER_SIZE = 8 + 64 * LUMP_HEADER.size + 4
PAKFILE = 40
CUBEMAPS = 42


def rewrite_pc_bsp(bsp, replacements, at_end=()):
    """Repack a PC BSP, fixing the absolute offsets in its game lump."""
    out = bytearray(bsp[:HEADER_SIZE])
    entries = [LUMP_HEADER.unpack_from(bsp, 8 + i * LUMP_HEADER.size) for i in range(64)]
    tail = {index: position for position, index in enumerate(at_end)}
    for i in sorted(range(64), key=lambda j: (j in tail, tail.get(j, entries[j][0]))):
        old_offset, length, version, fourcc = entries[i]
        entry = 8 + i * LUMP_HEADER.size
        if i in replacements:
            data, fourcc = replacements[i]
        elif not length:
            data = b""
        else:
            if old_offset < HEADER_SIZE or old_offset + length > len(bsp):
                raise ValueError(f"Invalid bounds for BSP lump {i}")
            data = bsp[old_offset:old_offset + length]
        if not data:
            # Empty lumps must not retain offsets from the larger source BSP.
            LUMP_HEADER.pack_into(out, entry, 0, 0, version, 0)
            continue
        out.extend(bytes(-len(out) % 4))
        new_offset = len(out)
        if i == 35:
            data = bytearray(data)
            count, = struct.unpack_from("<I", data)
            for index in range(count):
                at = 4 + index * 16 + 8
                child, child_len = struct.unpack_from("<II", data, at)
                if not old_offset <= child <= child + child_len <= old_offset + length:
                    raise ValueError("Game lump entry refers outside the original lump")
                struct.pack_into("<I", data, at, child + new_offset - old_offset)
        LUMP_HEADER.pack_into(out, entry, new_offset, len(data), version, fourcc)
        out.extend(data)
    return out


def read_lump(bsp, index):
    offset, length, _, uncompressed_size = LUMP_HEADER.unpack_from(bsp, 8 + index * LUMP_HEADER.size)
    if length == 0:
        return 0, 0
    if uncompressed_size or offset < HEADER_SIZE or length < 0 or offset + length > len(bsp):
        raise ValueError(f"Invalid or compressed BSP lump {index}")
    return offset, length


def read_probe(path):
    data = path.read_bytes()
    if len(data) < 64 or data[:4] != b"VTF\0":
        raise ValueError(f"Invalid VTF header in {path}")
    width, height, flags = struct.unpack_from("<HHI", data, 16)
    if not width or width != height or width & (width - 1) or not flags & 0x4000:
        raise ValueError(f"Expected a square cubemap in {path}")
    return data


def pack(source, exports, output, hdr, profiles=(), max_bytes=None):
    if source.name.lower() != output.name.lower():
        raise ValueError("The output BSP must keep the map's filename")
    bsp = bytearray(source.read_bytes())
    if len(bsp) < HEADER_SIZE or bsp[:4] != b"VBSP" or struct.unpack_from("<i", bsp, 4)[0] not in (19, 20, 21):
        raise ValueError("Expected a PC BSP version 19–21")

    offset, length = read_lump(bsp, CUBEMAPS)
    if not length or length % CUBEMAP_SAMPLE.size:
        raise ValueError("The map has no valid cubemap samples")
    use_suffix, pack_suffix = ("_hdr.vtf", ".hdr.vtf") if hdr else (".vtf", ".vtf")
    names = {
        f"c{x}_{y}_{z}"
        for x, y, z, _ in CUBEMAP_SAMPLE.iter_unpack(memoryview(bsp)[offset:offset + length])
    }
    prefix = f"materials/maps/{source.stem.lower()}/"
    if profiles:
        profiles = tuple(dict.fromkeys(profiles))
        if any(profile not in range(2, 10) for profile in profiles):
            raise ValueError("Environment profiles must be between 2 and 9")
        probes = {
            f"{prefix}cubemaps/{profile}/{name}{pack_suffix}":
                read_probe(exports / str(profile) / (name + use_suffix))
            for profile in profiles
            for name in sorted(names)
        }
    else:
        probes = {
            prefix + name + pack_suffix: read_probe(exports / (name + use_suffix))
            for name in sorted(names)
        }

    pak_offset, pak_length = read_lump(bsp, PAKFILE)
    packed = BytesIO()
    with ZipFile(packed, "w", allowZip64=False) as archive:
        if pak_length:
            with ZipFile(BytesIO(bsp[pak_offset:pak_offset + pak_length])) as old:
                archive.comment = old.comment
                for entry in old.infolist():
                    if entry.filename.replace("\\", "/").lower() not in probes:
                        archive.writestr(entry, old.read(entry))
        for name, data in probes.items():
            archive.writestr(name, data)

    if pak_length and pak_offset + pak_length == len(bsp):
        del bsp[pak_offset:]
    bsp.extend(bytes(-len(bsp) % 4))
    struct.pack_into("<ii", bsp, 8 + PAKFILE * LUMP_HEADER.size, len(bsp), packed.tell())

    size = len(bsp) + packed.tell()
    if max_bytes is not None and size > max_bytes:
        raise ValueError(f"Packed BSP requires {size:,} bytes, exceeding the limit of {max_bytes:,}")
    with ZipFile(packed) as archive:
        for name, data in probes.items():
            if archive.read(name) != data:
                raise ValueError(f"Verification failed for {name}")

    temporary = None
    try:
        with NamedTemporaryFile(dir=output.parent, suffix=".bsp.tmp", delete=False) as file:
            temporary = Path(file.name)
            file.write(bsp)
            file.write(packed.getbuffer())
        temporary.replace(output)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return len(probes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("exports", type=Path, help="Directory containing the exported VTFs")
    parser.add_argument("output", type=Path)
    parser.add_argument("--hdr", action="store_true", help="Use the _hdr.vtf exports")
    parser.add_argument("--profiles", type=int, nargs="+", choices=range(2, 10),
                        help="Pack per-preset exports from numbered folders without replacing the original set")
    parser.add_argument("--max-bytes", type=int, help="Reject a result above this byte limit")
    args = parser.parse_args()
    try:
        count = pack(args.source, args.exports, args.output, args.hdr, args.profiles, args.max_bytes)
    except (ValueError, OSError, BadZipFile) as exc:
        parser.exit(1, f"{exc}\n")
    print(f"Packed {count} cubemaps into {args.output}")


if __name__ == "__main__":
    main()
