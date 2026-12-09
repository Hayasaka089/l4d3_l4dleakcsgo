"""Build the six PC sky VCS files without publishing them. Windows only.

The bundled standalone ShaderCompile supports ps20b but not ps20 and
misparses the PC/console duplicate combo comments. Use D3DCompiler_47 as
in the existing HLSL tests and the engine's uncompressed VCS v6 layout.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'materialsystem/stdshaders'
NAMES = ('sky', 'sky_hdr_compressed', 'sky_hdr_compressed_rgbs')


class Macro(C.Structure):
    _fields_ = [('name', C.c_char_p), ('value', C.c_char_p)]


def blob(pointer):
    if not pointer:
        return b''
    vtable = C.cast(pointer, C.POINTER(C.POINTER(C.c_void_p))).contents
    data = C.WINFUNCTYPE(C.c_void_p, C.c_void_p)(vtable[3])(pointer)
    size = C.WINFUNCTYPE(C.c_size_t, C.c_void_p)(vtable[4])(pointer)
    result = C.string_at(data, size)
    C.WINFUNCTYPE(C.c_ulong, C.c_void_p)(vtable[2])(pointer)
    return result


def expanded(path):
    # Same recursive include expansion as devtools/bin/copyshaders.pl;
    # Windows text-mode reads normalize CRLF to LF.
    output = bytearray()
    for line in path.read_bytes().replace(b'\r\n', b'\n').splitlines(keepends=True):
        match = re.search(rb'#include\s+"(.*)"', line, re.I)
        output.extend(expanded(SOURCE / match[1].decode('ascii')) if match else line)
    return bytes(output)


def pack_vcs(codes, crc):
    # ShaderHeader_t, one static record, sentinel record, zero aliases,
    # uncompressed dynamic-combo block, end-of-block sentinel.
    data = b''.join(struct.pack('<II', i, len(code)) + code for i, code in enumerate(codes))
    assert len(data) < (1 << 17)
    block = struct.pack('<I', 0x80000000 | len(data)) + data + struct.pack('<I', 0xffffffff)
    header = struct.pack('<7I', 6, len(codes), len(codes), 0, 0, 2, crc)
    return header + struct.pack('<5I', 0, 48, 0xffffffff, 48 + len(block), 0) + block


def verify_vcs(data, codes, crc):
    assert struct.unpack_from('<7I', data) == (6, len(codes), len(codes), 0, 0, 2, crc)
    assert struct.unpack_from('<5I', data, 28) == (0, 48, 0xffffffff, len(data), 0)
    size, = struct.unpack_from('<I', data, 48)
    assert size >> 30 == 2 and (size & 0x3fffffff) == len(data) - 56
    offset = 52
    for index, code in enumerate(codes):
        assert struct.unpack_from('<II', data, offset) == (index, len(code))
        offset += 8
        assert data[offset:offset + len(code)] == code
        offset += len(code)
    assert data[offset:] == b'\xff' * 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    # Restrict output to the isolated staging area; never write to a game directory.
    output.relative_to((ROOT / 'porting/shader_build').resolve())
    target = output / 'shaders/fxc'
    target.mkdir(parents=True, exist_ok=False)
    compiler = C.WinDLL('d3dcompiler_47.dll')
    compile_file = compiler.D3DCompileFromFile
    compile_file.argtypes = [C.c_wchar_p, C.c_void_p, C.c_void_p, C.c_char_p, C.c_char_p, C.c_uint, C.c_uint, C.POINTER(C.c_void_p), C.POINTER(C.c_void_p)]
    compile_file.restype = C.c_long
    disassemble = compiler.D3DDisassemble
    disassemble.argtypes = [C.c_void_p, C.c_size_t, C.c_uint, C.c_char_p, C.POINTER(C.c_void_p)]
    disassemble.restype = C.c_long
    results = []
    for name in NAMES:
        source = SOURCE / (name + '_ps2x.fxc')
        crc = zlib.crc32(expanded(source))
        for suffix, profile, combos in [('20', 'ps_2_0', [0]), ('20b', 'ps_2_b', [0, 1])]:
            codes = []
            for depth in combos:
                defines = [('SHADER_MODEL_' + profile.upper(), '1'), ('_WIN32', '1'), ('CSTRIKE15', '1')]
                if suffix == '20b':
                    defines.append(('WRITE_DEPTH_TO_DESTALPHA', str(depth)))
                macros = (Macro * (len(defines) + 1))(*[Macro(k.encode(), v.encode()) for k, v in defines], Macro(None, None))
                code, errors = C.c_void_p(), C.c_void_p()
                hr = compile_file(str(source), macros, C.c_void_p(1), b'main', profile.encode(), 1 << 15, 0, C.byref(code), C.byref(errors))
                diagnostics = blob(errors).decode(errors='replace')
                binary = blob(code)
                label = f'{name}_ps{suffix} combo {depth}'
                print(label, f'HRESULT=0x{hr & 0xffffffff:08x}', f'bytes={len(binary)}', diagnostics, flush=True)
                if hr < 0 or not binary:
                    raise RuntimeError(label + ': ' + diagnostics)
                assembly = C.c_void_p()
                hr = disassemble(C.create_string_buffer(binary), len(binary), 0, None, C.byref(assembly))
                assert hr >= 0
                asm = blob(assembly).decode(errors='replace').rstrip('\x00')
                assert re.search(r'\bc3\b', asm), label + ': fog constant optimized out'
                (output / f'{name}_ps{suffix}_combo{depth}.asm').write_text(asm)
                codes.append(binary)
            if suffix == '20b':
                assert codes[0] != codes[1], name + ': depth combo bytecode identical'
            vcs = pack_vcs(codes, crc)
            verify_vcs(vcs, codes, crc)
            dest = target / f'{name}_ps{suffix}.vcs'
            dest.write_bytes(vcs)
            results.append({'path': str(dest.relative_to(ROOT)), 'bytes': len(vcs), 'sha256': hashlib.sha256(vcs).hexdigest(), 'crc32': f'{crc:08x}', 'combos': len(codes)})
            print(f'WROTE {dest} ({len(vcs)} bytes, {len(codes)} combos, CRC={crc:08x})', flush=True)
    (output / 'manifest.json').write_text(json.dumps(results, indent=2) + '\n')
    print('PASS: 9 compiled permutations; six VCS v6 files verified', flush=True)


if __name__ == '__main__':
    main()
