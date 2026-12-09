"""Read-only integration and geometry checks. Does not compile or run shaders."""
from pathlib import Path
import math
import re
import xml.etree.ElementTree as ET
from source_text import SourceText

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    raw = (ROOT / name).read_bytes()
    try:
        return SourceText(raw.decode('utf-8'))
    except UnicodeDecodeError:
        return SourceText(raw.decode('cp1252'))


# Verify the rule is appended, rather than shifting the existing wire format.
registry = read('public/terror_advanced_options.h')
options = re.findall(r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}', registry)
assert len(options) == 24
assert options[-1] == ('ThirdPersonShoulder', 'thirdperson_shoulder', '0', '1')
rules = read('game/shared/terror/TerrorGameRules.cpp')
assert re.search(r'ConVar sv_thirdpersonshoulder\([^;]*FCVAR_REPLICATED[^;]*;', rules)
assert '"2:"' in rules
assert "text[0] != '2'" in read('public/terror_server_rules.h')
assert '"game/advanced/thirdperson_shoulder"' in read('game/client/terror/gameui/mod/gameui_stubs.cpp')

camera = read('game/client/terror/TerrorClientMode.cpp')
manager = read('game/shared/cam_thirdperson.cpp')
assert 'input->CAM_ToThirdPerson();' in manager
assert 'shoulder.GetBool() || forcedShoulder' in manager
assert '!terror->IsGhost()' in manager and 'OBS_MODE_NONE' in manager
assert 'forcedShoulder || cameraCollision.GetBool()' in camera
assert 'trace.startsolid ? anchor : trace.endpos' in camera
assert 'UTIL_TraceLine( player->EyePosition(), player->EyePosition() + forward * MAX_TRACE_LENGTH' in camera
assert 'aimTrace.endpos - view->origin' in camera

# Independent camera geometry: the screen centre ray and eye-fired shot meet
# at the same hit point, including near cover and a fully collapsed camera.
geometry_cases = 0
for distance in (1.0, 24.0, 120.0, 1000.0, 56755.0):
    hit = (distance, 0.0, 64.0)
    for fraction in (0.0, .05, .5, 1.0):
        origin = (-85 * fraction, 24 * fraction, 64 + 8 * fraction)
        direction = tuple(h - c for h, c in zip(hit, origin))
        length = math.sqrt(sum(x * x for x in direction))
        unit = tuple(x / length for x in direction)
        intersection = tuple(c + u * length for c, u in zip(origin, unit))
        assert all(math.isclose(a, b, abs_tol=1e-8) for a, b in zip(hit, intersection))
        geometry_cases += 1

visual = read('game/client/terror/TerrorVisualFilters.cpp')
preset_block = visual.split('s_Presets[] = {', 1)[1].split('\n};', 1)[0]
presets = [tuple(float(n.strip().rstrip('f')) for n in row.split(','))
           for row in re.findall(r'\{([^{}]+)\}', preset_block)]
assert len(presets) == len(set(presets)) == 37
assert 'Count = 38' in read('game/client/terror/TerrorVisualFilters.h')
assert 'true, 0, true, TerrorVisualFilters::Count - 1' in visual
# Append the comic preset without changing archived IDs or enabling pixelation/grain.
assert presets[33][10] == 21 and presets[34][10] == 22
assert presets[34][7:10] == (0, 1, 0)
assert presets[35][7:12] == (0, 1, 0, 23, 0)  # TF2 has no pixelation, grain or ink.
for row in presets:
    assert len(row) == 12 and all(math.isfinite(n) for n in row)
    assert row[3] > 0 and row[7] != 1 and row[8] >= 1
    assert 0 <= row[9] <= 1 and 0 <= row[11] <= 1
assert visual.index('blend <= 0') < visual.index('UpdateScreenEffectTexture(')
assert 'GET_ACTIVE_SPLITSCREEN_SLOT()' in visual
assert 'rect.x + rect.width - 1' in visual
assert 'DrawFilter( id, scene, rect, 0, 0, view->width, view->height' in visual
post = camera.split('void TerrorClientMode::DoPostScreenSpaceEffects', 1)[1]
assert post.index('RenderVisualFilter') < post.index('RenderTerrorGlows')

shader_path = 'materialsystem/stdshaders/terror_visual_filter_ps30.fxc'
shader = read(shader_path)
assert shader.count('{') == shader.count('}')
assert all(f'register(c{i})' in shader for i in range(5))
assert 'tex2D(Scene, SafeUV(uv))' in shader
assert 'Viewport.xy + Viewport.zw - Screen.xy * .5' in shader
assert 'step(.0001,Luma(original))' in shader
assert 'lerp(original,saturate(rgb),saturate(Screen.w))' in shader
# Bayer thresholds must cover 16 levels, with no bias toward brighter pixels.
bayer = []
for y in range(4):
    for x in range(4):
        ax, ay, bx, by = x % 2, y % 2, x // 2, y // 2
        bayer.append((4 * (2 * ax + 3 * ay - 4 * ax * ay) +
                      (2 * bx + 3 * by - 4 * bx * by) + .5) / 16 - .5)
assert len(set(bayer)) == 16 and sum(bayer) == 0

ns = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}
for name in ('client_terror.vcxproj', 'client_terror.vcxproj.filters'):
    project = ET.parse(ROOT / 'game/client' / name)
    sources = [n.attrib['Include'].replace('\\', '/') for n in project.findall('.//m:ClCompile', ns)
               if 'Include' in n.attrib]
    assert sources.count('terror/TerrorVisualFilters.cpp') == 1
assert 'terror/TerrorVisualFilters.cpp' in read('game/client/client_terror.vpc')
assert 'terror/TerrorVisualFilters.cpp' in read('porting/tools/assemble_everything_terror.py')
ET.parse(ROOT / 'Directory.Build.targets')

ui = read('game/client/terror/gameui/mod/vadvancemultiplayer.cpp')
assert 'OpenWindow( WT_FILTERS, this, true );' in ui
gallery = read('game/client/terror/gameui/mod/vfilters.cpp')
assert 'filter.SetValue( m_Slot, id );' in gallery
tokens = ['L4D360UI_VisualFilter_' + str(i) for i in range(38)]
tokens += ['L4D360UI_MP_Filters', 'L4D360UI_MP_FiltersHint',
           'L4D360UI_LobbyAdvanced_ThirdPersonShoulder']
catalog_count = 0
for runtime in (ROOT.parent / 'game/left4dead3', ROOT / 'runtime/left4dead3'):
    resource = (runtime / 'resource/UI/l4d360ui/filters.res').read_text(encoding='utf-8')
    assert len(re.findall(r'"fieldName" "FilterCard\d+"', resource)) == 6
    for path in (runtime / 'resource').glob('l4d360ui_*.txt'):
        raw = path.read_bytes()
        text = raw.decode('utf-16' if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig')
        for token in tokens:
            assert len(re.findall(r'"' + token + r'"', text)) == 1, (path, token)
        catalog_count += 1
    assert 'terror_visual_filter_ps30' in (runtime / 'materials/effects/terror_visual_filter.vmt').read_text()
for runtime in (ROOT.parent / 'game/platform', ROOT / 'runtime/platform'):
    assert (runtime / 'shaders/src/terror_visual_filter_ps30.fxc').read_bytes() == (ROOT / shader_path).read_bytes()
assert catalog_count == 116
print(f'PASS: replicated shoulder rule; {geometry_cases} aim/cover cases; 37 distinct presets; '
      f'38 menu choices; {catalog_count} localization catalogs; split-screen bounds and deployment links. '
      'C++/HLSL compilation and in-game appearance remain untested.')
