"""Gallery integration, scrolling and filter math specifications; no game build."""
from pathlib import Path
import math
import re
import xml.etree.ElementTree as ET
from source_text import SourceText

ROOT = Path(__file__).resolve().parents[2]

def parse_resource(text):
    tokens = [a if a else b for a, b in re.findall(r'"((?:[^"\\]|\\.)*)"|([{}])', re.sub(r'//[^\n]*', '', text))]
    index = 0
    def group(nested=False):
        nonlocal index
        result = []
        while index < len(tokens):
            key = tokens[index]; index += 1
            if key == '}':
                assert nested
                return result
            assert key != '{' and index < len(tokens)
            value = tokens[index]; index += 1
            if value == '{': value = group(True)
            else: assert value != '}'
            result.append((key, value))
        assert not nested
        return result
    return group()

def read(name):
    raw = (ROOT / name).read_bytes()
    try: return SourceText(raw.decode('utf-8'))
    except UnicodeDecodeError: return SourceText(raw.decode('cp1252'))

gallery = read('game/client/terror/gameui/mod/vfilters.cpp')
renderer = read('game/client/terror/TerrorVisualFilters.cpp')
assert 'DECLARE_BUILD_FACTORY( FilterCard )' in gallery
assert 'new FilterCard( this,' in gallery
assert 'TerrorVisualFilters::DrawPreview( m_Id,' in gallery
assert 'cl_visual_filter' in gallery and 'filter.SetValue( m_Slot, id )' in gallery
assert gallery.count('TerrorVisualFilters::ReleasePreview()') == 2
assert 'host_writeconfig' in gallery
assert 'ReadPixelsAndStretch(' not in gallery and 'ReadPixelsAndStretch(' not in renderer
assert renderer.index('CapturePreview( view )') < renderer.index('blend <= 0')
assert 'enginevgui->IsGameUIVisible() || engine->Con_IsVisible()' in renderer
assert 'CopyRenderTargetToTextureEx( texture, 0, &source, &capture.rect )' in renderer
assert 'capture.slot == s_CaptureSlot' in renderer
assert 'capture.level.String(), engine->GetLevelName()' in renderer
assert 'PreviewCapture s_PreviewCaptures[3]' in renderer
assert 'const int requestedLayer = PreviewLayerForFilter( id )' in renderer
assert 'IsCapturedPreviewCurrent( s_PreviewCaptures[requestedLayer] ) ? requestedLayer : 0' in renderer
assert 'DrawFilter( id, texture,' in renderer and 'DrawFilter( id, scene,' in renderer
targets = read('game/client/baseclientrendertargets.cpp')
assert '"_rt_TerrorFilterPreview",960,960' in targets
assert 'm_TerrorFilterPreview.Shutdown()' in targets
assert 'm_TerrorComicPreview.Shutdown()' in targets
assert 'm_TerrorTF2Preview.Shutdown()' in targets
assert 'vgui/maps/c2m4_concert' in renderer
assert 'x - vx' in renderer and 'y - vy' in renderer

# Every target must be visible and focusable, including the appended comic preset.
count = int(re.search(r'Count\s*=\s*(\d+)', read('game/client/terror/TerrorVisualFilters.h'))[1])
last_row = max(0, (count + 2) // 3 - 2)
covered = set()
for first_row in range(last_row + 1):
    visible = [i for i in range(first_row * 3, first_row * 3 + 6) if i < count]
    assert len(visible) <= 6
    covered.update(visible)
    for target in range(count):
        row = first_row
        if target // 3 < row: row = target // 3
        if target // 3 >= row + 2: row = target // 3 - 1
        row = max(0, min(last_row, row))
        assert 0 <= target - row * 3 < 6
assert covered == set(range(count))
assert count == 38 and visible[-1] == 37

# Pixel blocks follow the viewport height rather than physical resolution.
for height in (720, 1080, 1440, 2160):
    cell = max(1, math.floor(2 * height / 540 + .5))
    assert cell >= 3 and 240 <= height / cell <= 300
# Mike's previous 7-level RGB palette crushed shadows; 24 levels preserve
# darker material variation while the separate industrial palette retains color.
quantized = {math.floor((i / 255) * 23 + .5) / 23 for i in range(256)}
assert len(quantized) == 24 and min(quantized) == 0 and max(quantized) == 1
shader = read('materialsystem/stdshaders/terror_visual_filter_ps30.fxc')
assert 'float3(7,7,3)' in shader
assert 'effect > 20.5 && effect < 21.5' in shader
assert 'bool comic = effect > 21.5 && effect < 22.5' in shader
assert 'if (comic) rgb = ComicPalette(rgb)' in shader
assert 'smoothstep(.30,.72,coherence)' in shader
assert 'edge = max(outline,' not in shader  # Former crease term inked every distant texture speckle.
assert 'lerp(light,paint,.24)' in shader and 'lerp(.90,1,' in shader
assert 'length(x-left)+length(y-top)' in shader
assert 'float3(.42,.015,.025)' in shader  # Headache red/ivory, not chromatic separation.
assert 'rgb=lerp(rgb,industrial,.28)' in shader
assert 'floor(pixel/cell)' in shader

ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
for name in ('client_terror.vcxproj', 'client_terror.vcxproj.filters'):
    project = ET.parse(ROOT / 'game/client' / name)
    sources = [e.get('Include', '').replace('\\', '/') for e in project.findall('.//m:ClCompile', ns)]
    assert sources.count('terror/gameui/mod/vfilters.cpp') == 1
    assert not project.findall('.//m:ProjectReference/m:Project/*', ns)
    if not name.endswith('.filters'):
        assert project.findall('./m:ItemGroup/m:ClCompile[@Include="terror/gameui/mod/vfilters.cpp"]', ns)
assert 'new Filters( this, "Filters" )' in read('game/client/terror/gameui/mod/basemodpanel.cpp')
assert 'WT_FILTERS' in read('game/client/terror/gameui/mod/basemodpanel.h')

catalogs = 0
for runtime in (ROOT.parent / 'game/left4dead3', ROOT / 'runtime/left4dead3'):
    ui = runtime / 'resource/UI/l4d360ui'
    frame = (ui / 'filters.res').read_text(encoding='utf-8')
    refs = set(re.findall(r'#(L4D360UI_\w+)', frame))
    refs.update('L4D360UI_Filters_' + key for key in ('Description', 'CurrentScene', 'DemoScene'))
    assert len(re.findall(r'"ControlName" "FilterCard"', frame)) == 6
    assert '"ScrollFilters"' in frame
    assert 'BtnRefresh' not in frame and 'RefreshPreview' not in gallery
    advanced = (ui / 'advancemultiplayer.res').read_text(encoding='utf-8')
    assert '"command" "OpenFilters"' in advanced
    assert 'FlmVisualFilter' not in advanced
    refs.update(re.findall(r'#(L4D360UI_\w+)', advanced))
    for layout in (frame, advanced, (ui / 'filtercard.res').read_text(encoding='utf-8')):
        ast = parse_resource(layout)
        names = [key for key, value in ast[0][1]]
        assert len(names) == len(set(names)), names
    controls = [key for key, value in parse_resource(advanced)[0][1]]
    for name in ('AutoRecord', 'FirstPersonLegs', 'CasterCamera', 'StreamerMode', 'WeaponHand', 'ViewmodelSway'):
        assert 'Drp' + name in controls and 'Flm' + name in controls
    for path in (runtime / 'resource').glob('l4d360ui_*.txt'):
        raw = path.read_bytes()
        text = raw.decode('utf-16' if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig')
        combined = text
        if path.stem.startswith('l4d360ui_tu_'):
            base = path.with_name(path.name.replace('l4d360ui_tu_', 'l4d360ui_', 1)).read_bytes()
            combined += base.decode('utf-16' if base.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig')
        for token in refs:
            if token.startswith('L4D360UI_Filters_'):
                assert len(re.findall('"' + token + '"', text)) == 1, (path, token)
            else:
                assert '"' + token + '"' in combined, (path, token)
        catalogs += 1
    for material in ('terror_visual_filter.vmt', 'terror_visual_filter_preview.vmt'):
        text = (runtime / 'materials/effects' / material).read_text()
        assert '"$vertexshader" "terror_visual_filter_vs30"' in text
        assert '"$pixshader" "terror_visual_filter_ps30"' in text
for platform in (ROOT.parent / 'game/platform', ROOT / 'runtime/platform'):
    for shader in ('terror_visual_filter_vs30.fxc', 'terror_visual_filter_ps30.fxc'):
        assert (platform / 'shaders/src' / shader).read_bytes() == (ROOT / 'materialsystem/stdshaders' / shader).read_bytes()
assert catalogs == 116
print('PASS: 37 reachable filters, six visible cards, scroll/focus boundaries, shared scene/preview shader, '
      'UI-free queued GPU capture, no refresh button, paired SM3 stages, project structure, 116 catalogs. '
      'Compilation and actual in-game rendering remain untested.')
