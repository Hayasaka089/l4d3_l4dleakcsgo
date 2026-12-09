"""Check native controller and retail postprocess mask against live source."""
from pathlib import Path
import bz2
import ctypes as C
import lzma
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from build_sky_fog_vcs import blob


def read(path):
    return (ROOT / path).read_text(encoding='latin1')


def read_combo(path, static_id, dynamic_id):
    data = path.read_bytes()
    version, _, _, _, _, count, _ = struct.unpack_from('<7I', data)
    assert version == 6
    for i in range(count - 1):
        sid, offset = struct.unpack_from('<II', data, 28 + 8 * i)
        if sid != static_id:
            continue
        while True:
            size, = struct.unpack_from('<I', data, offset)
            offset += 4
            if size == 0xffffffff:
                break
            kind = size >> 30
            size &= 0x3fffffff
            block = data[offset:offset + size]
            offset += size
            if kind == 0:
                block = bz2.decompress(block)
            elif kind == 1:
                assert block[:4] == b'LZMA'
                unpacked, packed = struct.unpack_from('<II', block, 4)
                prop = block[12]
                options = dict(id=lzma.FILTER_LZMA1, dict_size=int.from_bytes(block[13:17], 'little'),
                               lc=prop % 9, lp=(prop // 9) % 5, pb=prop // 45)
                block = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[options]).decompress(block[17:17 + packed], max_length=unpacked)
                assert len(block) == unpacked
            else:
                assert kind == 2
            pos = 0
            while pos < len(block):
                did, length = struct.unpack_from('<II', block, pos)
                pos += 8
                if did == dynamic_id:
                    return block[pos:pos + length]
                pos += length
    raise AssertionError((path, static_id, dynamic_id))


def disassemble(code):
    compiler = C.WinDLL('d3dcompiler_47.dll')
    fn = compiler.D3DDisassemble
    fn.argtypes = [C.c_void_p, C.c_size_t, C.c_uint, C.c_char_p, C.POINTER(C.c_void_p)]
    fn.restype = C.c_long
    output = C.c_void_p()
    assert fn(C.create_string_buffer(code), len(code), 0, None, C.byref(output)) >= 0
    return blob(output).decode(errors='replace')


native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')
if native.is_file():
    raw = native.read_bytes()
    assert raw[0x7d252b:0x7d2532] == bytes.fromhex('0f2f835c040000')
    assert raw[0x7d256b:0x7d2573] == bytes.fromhex('f30f11835c040000')

retail_vcs = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/hl2/shaders/fxc/engine_post_ps20b.vcs')
if retail_vcs.is_file():
    asm = disassemble(read_combo(retail_vcs, 0, 16))
    assert 'VignetteSampler    s7' in asm
    assert '0.96875, 0.015625, 0.550000012, 0.460000008' in asm
    assert 'mad_sat r0.w, r0.x, c0.z, c0.w' in asm
    assert 'add r0.w, r0.w, c1.x' in asm
    assert 'mad r0.w, c10.y, r0.w, r1.z' in asm
    assert 'mul r0.xyz, r0, r0.w' in asm

shared = read('game/shared/postprocess_shared.h')
server = read('game/server/postprocesscontroller.cpp')
header = read('game/server/postprocesscontroller.h')
recv = read('game/client/c_postprocesscontroller.cpp')
client = read('game/client/terror/TerrorClientMode.cpp')
proxy = read('game/client/viewpostprocess.cpp')
shader = read('materialsystem/stdshaders/Engine_Post_dx9.cpp')
hlsl = read('materialsystem/stdshaders/Engine_Post_ps2x.fxc')
fgd = read('runtime/maptools/bin/base.fgd')

# Append to the shared array without renumbering the existing L4D3 parameters.
assert shared.index('PPPN_FILM_GRAIN_STRENGTH,') < shared.index('PPPN_TOP_VIGNETTE_STRENGTH,') < shared.index('POST_PROCESS_PARAMETER_COUNT')
assert 'm_flParameters[ PPPN_TOP_VIGNETTE_STRENGTH ] = 1.0f;' in shared
assert 'DEFINE_KEYFIELD( m_flPostProcessParameters[ PPPN_TOP_VIGNETTE_STRENGTH ], FIELD_FLOAT, "topvignettestrength" )' in server
assert 'DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTopVignetteStrength", InputSetTopVignetteStrength )' in server
assert 'm_flPostProcessParameters.Set( PPPN_TOP_VIGNETTE_STRENGTH, inputdata.value.Float() );' in server
assert 'CNetworkArray( float, m_flPostProcessParameters, POST_PROCESS_PARAMETER_COUNT )' in header
assert 'SendPropArray3( SENDINFO_ARRAY3( m_flPostProcessParameters )' in server
assert 'POST_PROCESS_PARAMETER_COUNT, RecvPropFloat(' in recv
assert 'nParameter < POST_PROCESS_PARAMETER_COUNT' in client
assert 'memcmp( &target, &localView.m_LerpEndPostProcessParameters, sizeof( target ) )' in client
assert 'FindVar( "$topVignetteScale", &bFoundVar, false )' in proxy
assert 'm_pMaterialParam_TopVignetteStrength = NULL;' in proxy
assert 'm_pMaterialParam_TopVignetteStrength->SetFloatValue( s_LocalPostProcessParameters[ nSplitScreenSlot ].m_flParameters[ PPPN_TOP_VIGNETTE_STRENGTH ] )' in proxy
assert 'SHADER_PARAM( TOPVIGNETTESCALE, SHADER_PARAM_TYPE_FLOAT, "1"' in shader
assert 'vPsConst[1] = params[ TOPVIGNETTESCALE ]->GetFloatValue();' in shader
assert 'SetPixelShaderConstant( 10, vPsConst, 1 );' in shader
assert 'g_flTopVignetteStrength g_vScaleParams.y' in hlsl
assert 'tex2D( VignetteSampler, vUv * 0.96875f + 0.015625f ).r * 0.55f + 0.46f' in hlsl
assert 'outColor.rgb *= 1.0f + g_flTopVignetteStrength * ( flVignette - 1.0f );' in hlsl
assert 'input SetTopVignetteStrength(float)' in fgd
assert 'topvignettestrength(float)' in fgd

# Numeric contract: independent of the fade-to-black scalar, neutral at 0,
# retail mask at 1 and linear interpolation between those endpoints.
for sample in (0.0, 0.25, 0.5, 1.0):
    mask = min(1.0, max(0.0, sample * 0.55 + 0.46))
    multiplier = lambda strength: 1.0 + strength * (mask - 1.0)
    assert multiplier(0.0) == 1.0
    assert abs(multiplier(1.0) - mask) < 1e-6
    assert abs(multiplier(0.5) - (1.0 + mask) * 0.5) < 1e-6

print('PASS: retail top vignette input, replicated state, proxy and mask')
