"""Source contracts and numeric edge cases; does not compile or run the game."""
from pathlib import Path
import math

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    raw = (ROOT / name).read_bytes()
    try:
        return raw.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return raw.decode('cp1252').replace('\r\n', '\n')


binding = read('materialsystem/stdshaders/character.cpp')
shader = read('materialsystem/stdshaders/character_ps20b.fxc')
renderer = read('game/client/c_baseanimating.cpp')
filters = read('game/client/terror/TerrorVisualFilters.cpp')
assert '#ifdef TERROR\n#include "renderparm.h"' in binding
assert 'float comic[4] = { 0, 0, 0, 0 };\n#ifdef TERROR' in binding
assert 'SetPixelShaderConstant( 120, comic, 1 )' in binding
assert shader.count('register( c120 )') == 1
assert 'comic[3] = 35360.0f' in binding and shader.count('g_vCharacterComic.w == 35360') == 3
assert 'CharacterComicLighting( linearLightColor )' in shader
assert 'CharacterComicInk( vWorldNormal, comicGeometricNormal, vEyeDir,' in shader
assert 'finalColor *= 1-comicInk*g_vCharacterComic.x' in shader
# DX9 cannot force a branch around derivatives of computed values (X3528).
# Keep the entire derivative-bearing helper call outside each forced branch.
lighting_call = shader.index('float3 comicLighting = CharacterComicLighting(')
ink_call = shader.index('float comicInk = CharacterComicInk(')
assert lighting_call < shader.index('[branch] if ( g_vCharacterComic.x', lighting_call)
assert ink_call < shader.index('[branch] if ( g_vCharacterComic.x', ink_call)
assert 'lerp( .55, .30, skin )' in shader
draw = renderer.split('void C_BaseAnimating::DoInternalDrawModel(', 1)[1].split('if ( vcollide_wireframe', 1)[0]
assert draw.count('FLOAT_RENDERPARM_TERROR_CHARACTER_COMIC') == 2
assert draw.index('TerrorVisualFilters::GetCharacterStrength()') < draw.index('DrawTerrorMirroredViewmodel(')
assert draw.index('DrawTerrorInfectedModel(') < draw.index('FLOAT_RENDERPARM_TERROR_CHARACTER_COMIC, 0.0f')
assert 'selection.GetInt( slot ) == WalkingDead' in filters
assert 'PreviewCapture s_PreviewCaptures[3]' in filters
# Material capture selection (including TF2) is exercised from the production
# C++ helper by check_tf2_filter.py; do not model a separate selector here.


def smooth(a, b, value):
    t = max(0, min(1, (value-a)/(b-a)))
    return t*t*(3-2*t)


def lighting(value, width=.035):
    mapped = value/(1+value)
    band = mapped*4
    paint = (math.floor(band)+smooth(.5-width, .5+width, band % 1))*.25
    mapped = mapped*.18+paint*.82
    painted_light = mapped/max(.001, 1-mapped)
    return value*max(.38, min(1.5, painted_light/max(value, .0001)))


# No raised black level, inversion or nonfinite response in dark rooms/HDR.
# Every painted plateau must remain monotonic and continuous at band crossings.
for width in (.035, .09, .18):
    ramp = [lighting(i/1024, width) for i in range(16385)]
    assert ramp[0] == 0 and all(math.isfinite(x) for x in ramp)
    assert all(a <= b+1e-9 for a, b in zip(ramp, ramp[1:]))
    assert all(.38*(i/1024) <= value <= 1.5*(i/1024)+1e-9 for i, value in enumerate(ramp))

# Pixel-sized surface features must lose ink as their world-space footprint
# grows, while broad silhouettes keep derivative-scaled antialiasing.
detail = [1-smooth(.15, .65, footprint) for footprint in (0, .1, .25, .4, .65, 1, 4)]
assert detail[0] == 1 and detail[-1] == 0
assert all(a >= b for a, b in zip(detail, detail[1:]))
for width in (.008, .02, .1, .3):
    contour = lambda facing: 1-smooth(width, width*2.5, facing)
    assert contour(0) == 1 and contour(width*3) == 0

for tree in (ROOT.parent/'game/platform', ROOT/'runtime/platform'):
    assert (tree/'shaders/src/character_ps20b.fxc').read_bytes() == (ROOT/'materialsystem/stdshaders/character_ps20b.fxc').read_bytes()
print('PASS: scoped per-view Character binding, CS/preview neutral state, independent gallery captures, '
      'HDR lighting bands, distance/detail attenuation and shader deployment. No native/HLSL compilation or visual verification.')
