"""Stage PC Engine_Post VCS using the live C++ combo contracts.

The current C++ draw code always sets LINEAR_INPUT/OUTPUT to zero and
CONVERT_FROM/TO_LINEAR together. The tool-mode and depth permutations,
all gameplay effect combinations and both AA states on PS30 are retained.
No installed files are modified. Run on Windows.
"""
import argparse
import bz2
import ctypes as C
from concurrent.futures import ThreadPoolExecutor
import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import struct
import zlib

from build_sky_fog_vcs import ROOT, SOURCE, Macro, blob, expanded

SRC = SOURCE / 'Engine_Post_ps2x.fxc'
PROFILES = ('ps20', 'ps20b', 'ps30')


def combo_layout(profile):
    # Read exactly the same dimensions/order as the existing generated C++.
    content = (SOURCE / 'fxctmp9' / ('engine_post_' + profile + '.inc')).read_text()
    def dims(kind):
        m = re.search(r's_' + kind + r'ComboArray_engine_post_' + profile + r'\[\d+\]\s*=\s*\{(.*?)\};', content, re.S)
        return [(n, int(lo), int(hi)) for n, lo, hi in re.findall(r'\{\s*"(\w+)",\s*(\d+),\s*(\d+)\s*\}', m[1])]
    return dims('Static'), dims('Dynamic')


def combos(dimensions):
    for rev in itertools.product(*(range(lo, hi + 1) for _, lo, hi in reversed(dimensions))):
        values = dict(zip((name for name, _, _ in dimensions), reversed(rev)))
        yield values


def valid(static, dynamic):
    s, d = static, dynamic
    if s.get('LINEAR_INPUT', 0) or s.get('LINEAR_OUTPUT', 0):
        return False
    if d.get('CONVERT_FROM_LINEAR', 0) != d.get('CONVERT_TO_LINEAR', 0):
        return False
    if not s['TOOL_MODE'] and any(d.get(k, 0) for k in ('CONVERT_FROM_LINEAR', 'TV_GAMMA', 'DESATURATEENABLE')):
        return False
    if d.get('BLURRED_VIGNETTE_ENABLE', 0) and not d.get('LOCAL_CONTRAST_ENABLE', 0):
        return False
    return True


def normalized(static, dynamic):
    macros = dict(static, **dynamic)
    # TOOL_MODE is only in skip comments; it never enters the compiled shader.
    macros.pop('TOOL_MODE')
    # Desaturation replaces PerformColorCorrection, including all lookup code.
    if macros.get('DESATURATEENABLE'):
        macros['COL_CORRECT_NUM_LOOKUPS'] = 0
    return tuple(sorted(macros.items()))


def build_profile(profile, target, threads):
    stat_dims, dyn_dims = combo_layout(profile)
    stat_count = len(list(combos(stat_dims)))
    dyn_count = len(list(combos(dyn_dims)))
    requests = {}
    for si, s in enumerate(combos(stat_dims)):
        for di, d in enumerate(combos(dyn_dims)):
            if valid(s, d):
                requests.setdefault(normalized(s, d), []).append((si, di))
    print(profile, 'static count', stat_count, 'dynamic count', dyn_count,
          'reachable', sum(map(len, requests.values())), 'unique compile requests', len(requests), flush=True)
    # Match the dynamic compiler: legacy ps20 paths are actually compiled as
    # ps_2_b, with SHADER_MODEL_PS_2_0 to retain their reduced features.
    macro_profile = {'ps20': 'PS_2_0', 'ps20b': 'PS_2_B', 'ps30': 'PS_3_0'}[profile]
    shader_profile = 'ps_3_0' if profile == 'ps30' else 'ps_2_b'
    d = C.WinDLL('d3dcompiler_47.dll')
    compile_file = d.D3DCompileFromFile
    compile_file.argtypes = [C.c_wchar_p, C.c_void_p, C.c_void_p, C.c_char_p, C.c_char_p, C.c_uint, C.c_uint, C.POINTER(C.c_void_p), C.POINTER(C.c_void_p)]
    compile_file.restype = C.c_long

    def compile_one(key):
        defines = [(k, str(v)) for k, v in key] + [('SHADER_MODEL_' + macro_profile, '1')]
        arr = (Macro * (len(defines) + 1))(*[Macro(k.encode(), v.encode()) for k, v in defines], Macro(None, None))
        code, err = C.c_void_p(), C.c_void_p()
        hr = compile_file(str(SRC), arr, C.c_void_p(1), b'main', shader_profile.encode(), 1 << 15, 0, C.byref(code), C.byref(err))
        diagnostics = blob(err).decode(errors='replace')
        binary = blob(code)
        return key, hr, binary, diagnostics

    by_static = {}
    failures = []
    warnings = set()
    with ThreadPoolExecutor(max_workers=threads) as pool:
        for i, (key, hr, binary, diagnostics) in enumerate(pool.map(compile_one, requests), 1):
            if hr < 0 or not binary:
                failures.append({'defines': dict(key), 'hr': f'{hr & 0xffffffff:08x}', 'diagnostics': diagnostics})
                if len(failures) <= 5:
                    print('FAIL', profile, failures[-1], flush=True)
            else:
                if diagnostics:
                    warnings.add(diagnostics)
                for si, di in requests[key]:
                    by_static.setdefault(si, {})[di] = binary
            if i % 250 == 0 or i == len(requests):
                print(profile, i, '/', len(requests), 'failed', len(failures), flush=True)
    if failures:
        (target.parent / (profile + '_failures.json')).write_text(json.dumps(failures, indent=2))
        raise RuntimeError(f'{profile}: {len(failures)} failed permutations; no partial VCS written')

    crc = zlib.crc32(expanded(SRC))
    def block_pack(raw):
        assert len(raw) <= (1 << 17)
        zipped = bz2.compress(raw, compresslevel=9)
        if len(zipped) < len(raw):
            return struct.pack('<I', len(zipped)) + zipped
        return struct.pack('<I', 0x80000000 | len(raw)) + raw

    # Write separate dynamic blocks <= engine MAX_SHADER_UNPACKED_BLOCK_SIZE.
    blocks = {}
    for si, members in sorted(by_static.items()):
        out, pending = bytearray(), bytearray()
        for di, binary in sorted(members.items()):
            record = struct.pack('<II', di, len(binary)) + binary
            if pending and len(pending) + len(record) > (1 << 17):
                out.extend(block_pack(bytes(pending)))
                pending.clear()
            pending.extend(record)
        if pending:
            out.extend(block_pack(bytes(pending)))
        out.extend(struct.pack('<I', 0xffffffff))
        blocks[si] = bytes(out)
    offset = 28 + 8 * (len(blocks) + 1) + 4
    dictionary, body = bytearray(), bytearray()
    for si, block in blocks.items():
        dictionary.extend(struct.pack('<II', si, offset + len(body)))
        body.extend(block)
    dictionary.extend(struct.pack('<II', 0xffffffff, offset + len(body)))
    header = struct.pack('<7I', 6, stat_count * dyn_count, dyn_count, 0, 0, len(blocks) + 1, crc)
    data = header + dictionary + struct.pack('<I', 0) + body
    # Independently decode all emitted blocks and check exact IDs/payloads.
    for i, (si, expected) in enumerate(sorted(by_static.items())):
        rec, pos = struct.unpack_from('<II', data, 28 + 8 * i)
        assert rec == si
        actual = {}
        while True:
            size, = struct.unpack_from('<I', data, pos)
            pos += 4
            if size == 0xffffffff:
                break
            kind = size >> 30
            size &= 0x3fffffff
            raw = data[pos:pos + size]
            pos += size
            raw = bz2.decompress(raw) if kind == 0 else raw
            assert len(raw) <= (1 << 17)
            j = 0
            while j < len(raw):
                di, n = struct.unpack_from('<II', raw, j)
                j += 8
                actual[di] = raw[j:j + n]
                j += n
            assert j == len(raw)
        assert actual == expected
    path = target / ('engine_post_' + profile + '.vcs')
    path.write_bytes(data)
    result = {'path': str(path), 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest(),
              'crc32': f'{crc:08x}', 'static_ids': sorted(by_static), 'dynamic_count': dyn_count,
              'compiled_unique': len(requests), 'verified_combos': sum(map(len, by_static.values())),
              'warning_types': len(warnings), 'warnings': sorted(warnings)}
    print('PASS', profile, json.dumps({k: v for k, v in result.items() if k != 'warnings'}), flush=True)
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--threads', type=int, default=4)
    p.add_argument('--profiles', nargs='+', choices=PROFILES, default=PROFILES)
    args = p.parse_args()
    output = args.output.resolve()
    output.relative_to((ROOT / 'porting/shader_build').resolve())
    output.mkdir(parents=True, exist_ok=True)
    target = output / 'shaders/fxc'
    target.mkdir(parents=True, exist_ok=True)
    results = []
    for profile in args.profiles:
        if (target / ('engine_post_' + profile + '.vcs')).exists():
            raise RuntimeError('Refusing to overwrite staged VCS; select a new output folder')
        results.append(build_profile(profile, target, args.threads))
        (output / 'manifest.json').write_text(json.dumps(results, indent=2) + '\n')


if __name__ == '__main__':
    main()
