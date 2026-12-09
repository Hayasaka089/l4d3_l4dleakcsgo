"""Cross-check mapper keys, network schema and playable resource registration.

This is a source/resource contract test, not a game/render/audio runtime test.
"""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[2]
server = (root / 'game/server/movie_display.cpp').read_text(encoding='utf-8')
client = (root / 'game/client/c_movie_display.cpp').read_text(encoding='utf-8')
fgd = (root / 'game/shared/terror/movie_display.fgd').read_text()
sends = set(re.findall(r'SendProp\w+\(\s*SENDINFO\(\s*(\w+)', server))
receives = set(re.findall(r'RecvProp\w+\(\s*RECVINFO\(\s*(\w+)', client))
assert sends == receives, (sends - receives, receives - sends)
keys = dict((name, field) for field, name in re.findall(
    r'DEFINE_KEYFIELD\(\s*(\w+),\s*\w+,\s*"([^"]+)"', server))
for key in ('mute', 'volume', 'noscanline', 'custom_uv', 'u_min', 'u_max', 'v_min', 'v_max', 'forceprecache'):
    assert key in keys, key
    assert keys[key] in sends, key
    assert re.search(r'\b' + key + r'\(', fgd), key
assert '"movie_display_screen"' in (root / 'game/shared/terror/vgui_screens.txt').read_text()
for project, source in (('client', 'vgui_movie_display.cpp'), ('client', 'c_movie_display.cpp'), ('server', 'movie_display.cpp')):
    text = (root / f'game/{project}/{project}_terror.vcxproj').read_text(encoding='utf-8-sig')
    assert f'Include="{source}"' in text
ET.parse(root / 'Directory.Build.targets')
playlist = (root / 'engine/terror_media/startupvids.txt').read_text().split()
assert playlist == ['media/valve.bik', 'media/l4d2_intro.bik']
print(f'PASS: {len(sends)} matching network properties, mapper options, project sources, XML and movie resources. No game invoked.')
