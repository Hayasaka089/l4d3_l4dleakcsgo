from pathlib import Path
import re, sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack

steam = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
if len(sys.argv) > 1:
    steam = Path(sys.argv[1])
resources = {'resource/ui/hud/abilitytimerhud.res', 'resource/ui/hudghostpanel.res'}
assets = {}
for layer in ('left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2', 'left4dead2_dlc3', 'update'):
    assets.update(read_pack(steam / layer / 'pak01_dir.vpk', lambda k: k in resources or (k.startswith('materials/vgui/hud/') and k.endswith('.vmt'))))
assert resources <= assets.keys(), 'Missing retail HUD resources'
hud = ROOT / 'game/client/terror/hud'
for source, resource, controls in (
    ('abilitytimerhud.cpp', 'resource/ui/hud/abilitytimerhud.res', {'BackgroundImage': 'ImagePanel', 'AbilityImage': 'ImagePanel', 'Progress': 'CircularProgressBar'}),
    ('ghostpanel.cpp', 'resource/ui/hudghostpanel.res', {'ClassName': 'Label', 'ClassImage': 'CIconPanel', 'Ready': 'Label', 'Info': 'Label', 'SelectSpawn': 'Label', 'SpawnLabel': 'Label', 'SpawnBind': 'CBindPanel'}),
):
    code = (hud / source).read_text()
    layout = assets[resource].decode('latin1')
    assert resource in code.lower()
    assert 'SetPaintBackgroundEnabled( false )' in code
    assert 'DrawFilledRect' not in code
    for name, kind in controls.items():
        assert re.search(r'"' + name + r'"\s*\{\s*"ControlName"\s*"' + kind + '"', layout, re.I), (resource, name, kind)
        assert f'FindChildByName( "{name}" )' in code
    print('PASS:', source, 'retail resource and', len(controls), 'control types')
ability = (hud / 'abilitytimerhud.cpp').read_text()
for image in set(re.findall(r'"(HUD/PZ_charge_[^"]+)"', ability)) | {'HUD/PZ_charge_meter'}:
    assert 'materials/vgui/' + image.lower() + '.vmt' in assets, image
assert 'GetInfectedAbilityFraction' in ability
assert 'TerrorAbilityStatus.res' not in ability
assert 'TerrorSpawnStatus.res' not in (hud / 'ghostpanel.cpp').read_text()
print('PASS: all ability materials verified in original Steam VPKs')
