"""Verify installed HUD style aliases, provenance and isolation (no game launch)."""
from hashlib import sha256
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game' / 'left4dead3'
STYLES = GAME / 'resource' / 'hudstyles'
MATERIALS = GAME / 'materials' / 'vgui' / 'hud'

def digest(path):
    return sha256(path.read_bytes()).hexdigest()

def check_vtf(path):
    data = path.read_bytes()
    assert len(data) >= 64 and data[:4] == b'VTF\0', path
    major, minor, header = struct.unpack_from('<III', data, 4)
    width, height = struct.unpack_from('<HH', data, 16)
    assert major == 7 and 0 <= minor <= 6 and 64 <= header < len(data), path
    assert width > 0 and height > 0, path
    return width, height

repairs = json.loads((ROOT / 'porting/hud_vtf_repairs.json').read_text())
for name, entry in repairs.items():
    path = MATERIALS / name
    check_vtf(path)
    assert digest(path) == entry['sha256'], path

additions = json.loads((ROOT / 'porting/hud_mode_additions.json').read_text())
for name, entry in additions.items():
    style, filename = name.split('/')
    path = STYLES / style / 'resource/ui' / filename
    reference = ROOT / 'porting/reference' / ('l4d1_steam' if style == 'l4d1' else 'l4d2_ui_steam') / entry['layer'] / entry['retail_path']
    assert digest(path) == entry['installed_sha256'], path
    assert digest(reference) == entry['retail_sha256'], reference

tip_manifest = ROOT / 'porting/hud_transition_tip_import.json'
if tip_manifest.exists():
    for style, entry in json.loads(tip_manifest.read_text()).items():
        path = STYLES / style / entry['retail_path']
        reference = ROOT / 'porting/reference' / ('l4d1_steam' if style == 'l4d1' else 'l4d2_ui_steam') / entry['layer'] / entry['retail_path']
        assert digest(path) == digest(reference) == entry['sha256'], path

holdout_manifest = ROOT / 'porting/hud_holdout_timer_import.json'
if holdout_manifest.exists():
    for name, expected in json.loads(holdout_manifest.read_text()).items():
        path = GAME / name
        staged = ROOT / 'porting/staged_l4d1_survival_timer' / name
        assert digest(path) == digest(staged) == expected, path
        if path.suffix.lower() == '.vtf':
            check_vtf(path)

classic_transition_manifest = ROOT / 'porting/hud_classic_transition_art.json'
if classic_transition_manifest.exists():
    for name, entry in json.loads(classic_transition_manifest.read_text())['files'].items():
        path = GAME / name
        assert digest(path) == entry['installed_sha256'], path
        if path.suffix.lower() == '.vtf':
            check_vtf(path)
            assert entry['retail_sha256'] == entry['installed_sha256'], path
        if path.name.startswith('transitiontips_'):
            raw = path.read_text(encoding='utf-16', errors='surrogatepass')
            assert 'L4D1_TransitionTip_' in raw and '"L4D_Tip_' not in raw, path

for style in ('l4d1', 'l4d2'):
    for path in (MATERIALS / style).rglob('*.vtf'):
        check_vtf(path)
    assert not list((STYLES / style).rglob('mainmenu.res')), style
    assert not (STYLES / style / 'resource2').exists(), style
assert not (GAME / 'resource2').exists()

sequel_transition_manifest = ROOT / 'porting/hud_l4d2_transition_art.json'
if sequel_transition_manifest.exists():
    for name, entry in json.loads(sequel_transition_manifest.read_text()).items():
        path = GAME / name
        staged = ROOT / 'porting/staged_l4d2_transition_art' / name
        assert digest(path) == digest(staged) == entry['installed_sha256'], path
        if path.suffix.lower() == '.vtf':
            assert check_vtf(path) == (1024, 1024), path
            assert entry['retail_sha256'] == entry['installed_sha256'], path

stage = ROOT / 'porting/resources/l4d1/materials/vgui/hud/l4d1'
portraits = json.loads((stage / 'crosscast_portraits.json').read_text())
for name, entry in portraits.items():
    path = MATERIALS / 'l4d1' / (name + '.vtf')
    assert check_vtf(path) == (256, 256), path
    assert digest(path) == entry['derived_sha256'], path
    assert (path.with_suffix('.vmt')).is_file(), path
print(f'PASS: {len(repairs)} repaired VTFs, {len(additions)} mode resources, {len(portraits)} derived portraits and all isolated VTF headers')
