"""Native 2D sky fog I/O and server-to-shader wiring regression (source only)."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / name).read_text(encoding='latin1')


def body(source, name, next_name):
    return source.split(name, 1)[1].split(next_name, 1)[0]


native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')
if native.exists():
    binary = native.read_bytes()
    # Direct setter writes float at +0x470. Lerp setter sets bit 0x20 and
    # writes float at +0x474. Completion checks that same bit and both fields.
    assert binary[0x697f4a:0x697f52] == bytes.fromhex('f30f118370040000')
    assert binary[0x697fdd:0x697fe4] == bytes.fromhex('838b9804000020')
    assert binary[0x698021:0x698029] == bytes.fromhex('f30f118374040000')
    assert binary[0x69885b:0x69886e] == bytes.fromhex('a8207415f30f1083740400000f2f8370040000')

server = read('game/server/fogcontroller.cpp')
shared = read('game/shared/playernet_vars.h')
compare = read('game/shared/baseplayer_shared.cpp')
save = read('game/server/playerlocaldata.cpp')
recv = read('game/client/c_env_fog_controller.cpp')
player = read('game/client/c_baseplayer.cpp')
view = read('game/client/viewrender.cpp')
fgd = read('runtime/maptools/bin/base.fgd')

for field in ('skyboxFogFactor', 'skyboxFogFactorLerpTo'):
    assert f'CNetworkVar( float, {field} );' in shared
    assert f'DEFINE_FIELD( m_fog.{field}, FIELD_FLOAT )' in server
    assert f'DEFINE_FIELD( {field}, FIELD_FLOAT )' in save
    assert f'SENDINFO_STRUCTELEM( fogparams_t, m_fog, {field} )' in server
    assert f'RECVINFO( m_fog.{field} )' in recv
    assert f'this->{field} != other.{field}' in compare

for input_name in ('Set2DSkyboxFogFactor', 'Set2DSkyboxFogFactorLerpTo'):
    assert f'input {input_name}(float)' in fgd
    assert f'DEFINE_INPUTFUNC( FIELD_FLOAT, "{input_name}", Input{input_name} )' in server

direct = body(server, 'void CFogController::InputSet2DSkyboxFogFactor(', 'void CFogController::InputSet2DSkyboxFogFactorLerpTo(')
assert 'm_fog.skyboxFogFactor = data.value.Float();' in direct
assert 'maxdensity' not in direct
target = body(server, 'void CFogController::InputSet2DSkyboxFogFactorLerpTo(', 'void CFogController::InputSetColorLerpTo(')
assert 'm_iChangedVariables |= FOG_CONTROLLER_SKYBOXFOGFACTOR_LERP;' in target
assert 'm_fog.skyboxFogFactorLerpTo = data.value.Float();' in target
assert '#define FOG_CONTROLLER_SKYBOXFOGFACTOR_LERP (1 << 5)' in server
start = body(server, 'void CFogController::InputStartFogTransition(', 'void CFogController::SetLerpValues(')
assert 'm_fog.skyboxFogFactorLerpTo = m_fog.skyboxFogFactor;' in start
finish = body(server, 'void CFogController::SetLerpValues(', 'void CFogSystem::LevelInitPreEntity(')
assert finish.index('m_fog.skyboxFogFactor = m_fog.skyboxFogFactorLerpTo;') < finish.index('m_iChangedVariables = 0;')
assert 'lerptime > curtime && duration > 0.0f' in shared
assert 'm_CurrentFog.GetSkyboxFogFactor( gpGlobals->curtime )' in player
assert 'm_CurrentFog.skyboxFogFactor = skyboxFactor;' in player
assert 'm_CurrentFog.skyboxFogFactorLerpTo = m_PlayerFog.m_hCtrl->m_fog.skyboxFogFactorLerpTo;' in player

assert 'GetFogEnable( pFogParams ) ? clamp( pFogParams->GetSkyboxFogFactor' in view
assert 'Set2DSkyboxFogRenderingParameters( pRenderContext, pFogParams );' in view
assert 'Set2DSkyboxFogRenderingParameters( skyFogContext, pbp ? pbp->GetFogParams() : NULL );' in view
assert 'SetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR, 0.0f )' in view
for shader in ('TerrorSkyLDR.cpp', 'sky_hdr_dx9.cpp'):
    s = read('materialsystem/stdshaders/' + shader)
    assert 'GetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_SKYBOX_FOG_FACTOR )' in s
    assert 'GetVectorRenderingParameter( VECTOR_RENDERPARM_TERROR_SKYBOX_FOG_COLOR )' in s
    assert 'SrgbGammaToLinear( (1.0f / 255.0f) * clamp( (int)( color[i] * 255.0f ), 0, 255 ) )' in s
    assert 'GetHDRType() == HDR_TYPE_INTEGER ? pShaderAPI->GetToneMappingScaleLinear().x : 1.0f' in s
    assert 'pShaderAPI->SetPixelShaderConstant( 3, skyFog, 1 );' in s
for shader in ('sky_ps2x.fxc', 'sky_hdr_compressed_rgbs_ps2x.fxc', 'sky_hdr_compressed_ps2x.fxc'):
    s = read('materialsystem/stdshaders/' + shader)
    assert 'SkyFogColorFactor : register( c3 )' in s
    assert 'SkyFogColorFactor.rgb, saturate( SkyFogColorFactor.a )' in s
    assert s.index('output = FinalOutput(') < s.index('saturate( SkyFogColorFactor.a )') < s.index('return output;')

# Retail sky bytecode uses the tone-mapped texture, then mixes c29 by c3.x.
# Reuse the read-only retail VCS decoder from the vignette contract.
from check_native_top_vignette_source import read_combo, disassemble
retail = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/hl2/shaders/fxc')
for name in ('sky_ps20b.vcs', 'sky_hdr_compressed_rgbs_ps20b.vcs'):
    path = retail / name
    if path.is_file():
        asm = disassemble(read_combo(path, 0, 0))
        assert 'g_LinearFogColor   c29' in asm and 'g_flFogFactor      c3' in asm
        assert 'mad r1.xyz, r0, -r' in asm
        assert 'mul r1.xyz, r1, c3.x' in asm
        assert 'mad r0.xyz, r0, c30.x, r1' in asm

# GammaToLinear incorrectly returns 1 above .95; scene fog instead quantizes
# and uses the hardware sRGB transfer curve. Full fog must equal scene fog.
def scene_linear(gamma):
    q = min(255, max(0, int(gamma * 255))) / 255.0
    return q / 12.92 if q <= 0.04045 else ((q + 0.055) / 1.055) ** 2.4

assert 0.88 < scene_linear(0.95) < 0.90
assert scene_linear(2.0) == 1.0
assert scene_linear(-1.0) == 0.0
for scale in (0.5, 1.0, 2.0):
    color = scene_linear(0.95) * scale
    sky = 0.3 * scale
    for factor in (0, 0.5, 1):
        result = sky * (1 - factor) + color * factor
        assert min(sky, color) <= result <= max(sky, color)
    assert result == color

print('PASS: native 2D skybox fog fields, transition, networking, and post-tonemap sRGB shader transfer')
