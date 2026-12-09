"""Pack Terror PC BSP lighting losslessly. Requires the compact-lighting engine."""

import argparse
from io import BytesIO
import lzma
from pathlib import Path
import re
import struct
from zipfile import ZIP_STORED, ZipFile

from assign_l4d2_pbr import atomic_write
from pack_cubemaps import LUMP_HEADER, PAKFILE, read_lump, rewrite_pc_bsp


LIGHTING = (8, 53)
VHV_HEADER_SIZE = 40
LZMA_HEADER = struct.Struct("<4sIIBI")
VHV_NAME = re.compile(r"sp_(?:hdr_)?\d+\.vhv", re.IGNORECASE)


def pack_lzma(data, dict_size):
    filters = [{"id": lzma.FILTER_LZMA1, "preset": 4, "dict_size": dict_size, "lc": 3, "lp": 0, "pb": 2}]
    payload = lzma.compress(data, format=lzma.FORMAT_RAW, filters=filters)
    if len(payload) + LZMA_HEADER.size >= len(data):
        return data
    if lzma.decompress(payload, format=lzma.FORMAT_RAW, filters=filters) != data:
        raise ValueError("LZMA round trip changed the lighting")
    # Source uses a 5-byte LZMA properties field after the two lengths.
    properties = (2 * 5 + 0) * 9 + 3
    return LZMA_HEADER.pack(b"LZMA", len(data), len(payload), properties, dict_size) + payload


def pack_vhv(data):
    if len(data) < VHV_HEADER_SIZE or struct.unpack_from("<I", data)[0] != 2:
        raise ValueError("Expected a version 2 PC VHV")
    if data[VHV_HEADER_SIZE:VHV_HEADER_SIZE + 4] == b"LZMA":
        raise ValueError("Input already contains compressed VHV data")
    return data[:VHV_HEADER_SIZE] + pack_lzma(data[VHV_HEADER_SIZE:], 1 << 15)


def compact(bsp):
    if bsp[:4] != b"VBSP" or struct.unpack_from("<i", bsp, 4)[0] not in (19, 20, 21):
        raise ValueError("Expected a PC BSP version 19–21")

    replacements = {}
    for i in LIGHTING:
        offset, size = read_lump(bsp, i)
        if size:
            raw = bsp[offset:offset + size]
            packed = pack_lzma(raw, 1 << 22)
            if packed is not raw:
                replacements[i] = packed, size
                print(f"Lightmaps {i}: {size:,} -> {len(packed):,} bytes", flush=True)

    offset, size = read_lump(bsp, PAKFILE)
    if size:
        output = BytesIO()
        saved = 0
        with ZipFile(BytesIO(bsp[offset:offset + size])) as source, ZipFile(output, "w", ZIP_STORED, allowZip64=False) as dest:
            dest.comment = source.comment
            for entry in source.infolist():
                data = source.read(entry)
                if VHV_NAME.fullmatch(entry.filename):
                    packed = pack_vhv(data)
                    saved += len(data) - len(packed)
                    data = packed
                dest.writestr(entry, data, compress_type=ZIP_STORED)
        replacements[PAKFILE] = output.getvalue(), 0
        print(f"Saved {saved:,} bytes of packed static-prop lighting", flush=True)

    return rewrite_pc_bsp(bsp, replacements, at_end=(PAKFILE,))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--max-bytes", type=int, help="Fail without writing if the BSP exceeds this size")
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve() or args.source.name.lower() != args.output.name.lower():
        parser.error("Use a separate output path with the original BSP filename")
    bsp = args.source.read_bytes()
    new = compact(bsp)
    if args.max_bytes is not None and len(new) > args.max_bytes:
        parser.error(f"The compact BSP is {len(new):,} bytes, above the {args.max_bytes:,}-byte limit")
    atomic_write(args.output, new)
    print(f"{args.output}: {len(bsp):,} -> {len(new):,} bytes")


if __name__ == "__main__":
    main()
