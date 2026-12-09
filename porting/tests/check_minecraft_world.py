from pathlib import Path
import math
ROOT=Path(__file__).resolve().parents[2]
scene=(ROOT/'game/client/terror/TerrorVisualFilters.cpp').read_text(encoding='utf-8')
assert '{ 1.08f, 1, 1.03f, 1, 1, 1, 1, 0, 1, 0, 24, 0 }' in scene
world=(ROOT/'materialsystem/stdshaders/lightmappedgeneric_ps2_3_x.h').read_text()
assert 'floor(coords.xy*64)' in world
assert 'floor(coords2.xy*64)' in world
for uv in [-3.2,-.01,0,.02,.125,1,12.5]:
 q=(math.floor(uv*64)+.5)/64
 assert abs(q-uv)<=.5/64+.000001
view=(ROOT/'game/client/viewrender.cpp').read_text(encoding='utf-8')
a=view.index('pixelFilter.GetInt(');b=view.index('DrawWorldAndEntities( drawSkybox',a);c=view.index('FLOAT_RENDERPARM_TERROR_WORLD_PIXEL, 0.0f',b)
assert a<b<c
for root in [ROOT/'runtime',ROOT.parent/'game']:
 assert (root/'platform/shaders/src/lightmappedgeneric_ps2_3_x.h').read_bytes()==(ROOT/'materialsystem/stdshaders/lightmappedgeneric_ps2_3_x.h').read_bytes()
print('PASS: full-resolution scene, material UV cell bounds, scoped per-view enabling, deployed HLSL copies')
