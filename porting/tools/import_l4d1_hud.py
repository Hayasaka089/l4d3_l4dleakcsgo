"""Import local Steam L4D1 HUD resources, never overwrite shared L4D3 assets."""
from pathlib import Path
import argparse
import hashlib
import json
import re

from audit_l4d2_script_corpus import ROOT, read_pack


def wanted(path):
    return (path.startswith('resource/ui/hud/') and path.endswith('.res') or
            path in ('resource/clientscheme.res', 'scripts/hudlayout.res',
                     'scripts/hudanimations.txt', 'scripts/hud_textures.txt') or
            path.startswith('scripts/weapon_') and path.endswith('.txt'))


def decode_vfont(data):
    assert data.endswith(b'VFONT1')
    end = len(data) - 6 - data[-7]
    key = 167
    for v in data[end:-7]:
        key ^= (v + 167) & 255
    result = bytearray()
    for v in data[:end]:
        result.append(v ^ key)
        key = (v + 167) & 255
    return bytes(result)


SCHEME_TOKEN = re.compile(rb'//[^\r\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\[[^\]]*\]|[{}]|[^\s{}"\[]+', re.S)


def scheme_tokens(data):
    return [m for m in SCHEME_TOKEN.finditer(data) if not m.group().startswith((b'//', b'/*'))]


def matching_brace(tokens, start):
    depth = 0
    for i in range(start, len(tokens)):
        depth += (tokens[i].group() == b'{') - (tokens[i].group() == b'}')
        if not depth:
            return i
    raise ValueError('Unbalanced scheme block')


def section(data, name):
    tokens = scheme_tokens(data)
    for i in range(len(tokens) - 1):
        if tokens[i].group().strip(b'"').lower() == name and tokens[i + 1].group() == b'{':
            end = matching_brace(tokens, i + 1)
            return tokens[i].start(), tokens[i + 1].end(), tokens[end].start(), tokens[end].end()
    raise ValueError(f'Missing scheme section {name!r}')


def font_blocks(data):
    _, start, end, _ = section(data, b'fonts')
    tokens = scheme_tokens(data[start:end])
    result = []
    i = 0
    while i < len(tokens):
        name = tokens[i].group().strip(b'"').lower()
        j = i + 1
        while j < len(tokens) and tokens[j].group().startswith(b'['):
            j += 1
        if j >= len(tokens) or tokens[j].group() != b'{':
            raise ValueError(f'Invalid font alias {name!r}')
        stop = matching_brace(tokens, j)
        if stop + 1 < len(tokens) and tokens[stop + 1].group().startswith(b'['):
            stop += 1
        result.append((name, data[start + tokens[i].start():start + tokens[stop].end()]))
        i = stop + 1
    return result


def merge_classic_fonts(original, modern):
    # Preserve complete retail definitions, including conditional variants.
    # Only aliases for features added in later games inherit modern metrics.
    native = font_blocks(original)
    native_names = {name for name, _ in native}
    additions = [(name, re.sub(rb'(?i)"Stubble bold"', b'"Trade Gothic Bold"', block))
                 for name, block in font_blocks(modern) if name not in native_names]
    _, start, end, _ = section(modern, b'fonts')
    body = b'\r\n\t\t' + b'\r\n\r\n\t\t'.join(block for _, block in native + additions) + b'\r\n\t'
    return modern[:start] + body + modern[end:], len(native_names), len(additions)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--steam-root', type=Path, default=Path(
        r'C:\Program Files (x86)\Steam\steamapps\common\left 4 dead'))
    args = parser.parse_args()
    dest = ROOT.parent / 'game/left4dead3/resource/hudstyles/l4d1'
    reference = ROOT / 'porting/reference/l4d1_steam'
    files, provenance = {}, {}
    for layer in ('left4dead', 'left4dead_dlc3'):
        source = args.steam_root / layer
        pack = source / 'pak01_dir.vpk'
        if not pack.is_file():
            raise SystemExit(f'Missing installed VPK: {pack}')
        entries = read_pack(pack, wanted)
        for folder in ('resource', 'scripts'):
            for f in (source / folder).rglob('*'):
                if f.is_file():
                    rel = f.relative_to(source).as_posix().lower()
                    if wanted(rel):
                        entries[rel] = f.read_bytes()
        for rel, data in entries.items():
            output = reference / layer / rel
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_bytes(data)
            files[rel] = data
            provenance[rel] = {'layer': layer, 'sha256': hashlib.sha256(data).hexdigest()}
    required = ('scripts/hudlayout.res', 'resource/clientscheme.res',
                'resource/ui/hud/localplayerpanel.res', 'resource/ui/hud/teammatepanel.res')
    if any(p not in files for p in required):
        raise SystemExit('Incomplete original HUD corpus')
    for rel, data in files.items():
        if rel == 'resource/clientscheme.res':
            continue  # Generate the compatible nested scheme below.
        if rel.startswith('scripts/weapon_'):
            continue  # HUD-only glyph definitions below, never replace gameplay scripts.
        output = dest / rel
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(data)
    # The original scheme takes precedence; newer aliases remain available.
    scheme = files['resource/clientscheme.res']
    fonts = {}
    for name in ('futurot', 'toolbox', 'tg', 'tgb', 'halflife2'):
        original = args.steam_root / 'left4dead/resource' / (name + '.vfont')
        decoded = decode_vfont(original.read_bytes())
        installed = dest.parents[1] / (name + '.ttf')
        if not installed.exists() or installed.read_bytes() != decoded:
            raise SystemExit(f'Existing font differs from retail: {installed}')
        scheme = re.sub(rb'(?i)resource/' + name.encode() + rb'\.vfont',
                        ('resource/' + name + '.ttf').encode(), scheme)
        fonts[name] = hashlib.sha256(decoded).hexdigest()
    modern = (dest.parents[1] / 'ClientScheme.res').read_bytes()
    merged, native_count, extension_count = merge_classic_fonts(scheme, modern)
    # Retain the original HUD colors, borders and custom font registration;
    # graft only the complete, merged font section into the retail scheme.
    _, a, b, _ = section(scheme, b'fonts')
    _, c, d, _ = section(merged, b'fonts')
    _, start, end, _ = section(modern, b'fonts')
    fallback = modern[:start] + modern[end:]
    (dest / 'resource/ClientSchemeExtensions.res').write_bytes(fallback)
    (dest / 'resource/clientscheme.res').write_bytes(b'#base "ClientSchemeExtensions.res"\r\n' + scheme[:a] + merged[c:d] + scheme[b:])
    # GameUI retains the L4D3 controls and layout but uses original L4D1
    # font definitions when the user selects the classic style.
    retail_ui_path = args.steam_root / 'left4dead/resource/l4d360uischeme.res'
    retail_ui = retail_ui_path.read_bytes()
    ref_ui = reference / 'left4dead/resource/l4d360uischeme.res'
    ref_ui.write_bytes(retail_ui)
    modern_ui = (dest.parents[1] / 'l4d360uischeme.res').read_bytes()
    classic_ui, menu_native_count, menu_extension_count = merge_classic_fonts(retail_ui, modern_ui)
    # The later carousel uses 20-unit buttons rather than retail's 15-unit
    # rows. Keep retail aliases intact for native panels and provide explicit
    # compatibility aliases for the retained L4D3 main menu.
    modern_main = dict(font_blocks(modern_ui))
    carousel_fonts = []
    for source, target in ((b'mainbold', b'TerrorClassicMainBold'),
                           (b'mainboldblur', b'TerrorClassicMainBoldBlur'),
                           (b'defaultbold', b'TerrorClassicMainSmall'),
                           (b'defaultboldblur', b'TerrorClassicMainSmallBlur')):
        block = re.sub(rb'^"[^\"]+"', b'"' + target + b'"', modern_main[source], count=1)
        carousel_fonts.append(re.sub(rb'(?i)"Stubble bold"', b'"Trade Gothic Bold"', block))
    _, _, end, _ = section(classic_ui, b'fonts')
    classic_ui = classic_ui[:end] + b'\r\n\t\t' + b'\r\n\t\t'.join(carousel_fonts) + b'\r\n\t' + classic_ui[end:]
    _, a, b, _ = section(classic_ui, b'customfontfiles')
    original_font_files = b'\r\n' + b''.join(f'\t\t"{i+1}" "resource/{name}.ttf"\r\n'.encode() for i, name in enumerate(fonts))
    classic_ui = classic_ui[:a] + original_font_files + classic_ui[b:]
    (dest / 'resource/l4d360uischeme.res').write_bytes(classic_ui)
    print(f'Classic HUD fonts: {native_count} native + {extension_count} extension aliases; menu fonts: {menu_native_count} native + {menu_extension_count} extension aliases')
    # Isolate exact original VTFs and redirect their VMT base textures only
    # when using an explicit style alias. No shared L4D2 materials replaced.
    material_root = ROOT.parent / 'game/left4dead3/materials'
    assets = read_pack(args.steam_root / 'left4dead/pak01_dir.vpk', lambda path:
                       path.startswith('materials/vgui/') and path.endswith(('.vtf', '.vmt')) and
                       any(s in path for s in ('healthbar', 's_panel_', 's_equip_bg',
                                                'detail_scratches', 'player_ammo_panel', 'crouch_survivor',
                                                'scalablepanel_bgmidgrey_glow', 'select_survivors', 'select_pz',
                                                's_group_outlines', 'pz_group_outlines', 'background_survivor',
                                                'holdout_medal_', 'scalablepanel_bgblack_outlinegrey')))
    for rel, data in assets.items():
        if rel.endswith(".vtf"):
            assert data[:4] == b"VTF\x00" and len(data) >= 80, rel
        original = material_root / 'vgui/hud/l4d1_source' / rel
        original.parent.mkdir(parents=True, exist_ok=True)
        original.write_bytes(data)
        alias = material_root / 'vgui/hud/l4d1' / Path(rel).name
        if alias.suffix == '.vmt':
            data = re.sub(rb'(?i)(\$basetexture\s+")[^"\r\n]+"',
                          lambda m: m.group(1) + ('vgui/hud/l4d1/' + alias.stem).encode() + b'"', data)
        alias.parent.mkdir(parents=True, exist_ok=True)
        alias.write_bytes(data)
    print(f'Imported {len(assets)} original classic HUD material files')
    # Original weapon scripts define font-backed icons, including dual pistols.
    entries = []
    for path, data in sorted(files.items()):
        if not path.startswith('scripts/weapon_'):
            continue
        for name, font, char in re.findall(
                r'"?(weapon(?:_dual)?(?:_s)?)"?\s*\{\s*"font"\s*"([^"\r\n]+)"\s*"character"\s*"([^"\r\n])"',
                data.decode('latin1')):
            if font not in ('L4D_Weapons', 'L4D_WeaponsSmall'):
                continue
            entries.append(f'\t\t"retail1_{Path(path).stem}_{name}" {{ "font" "{font}" "character" "{char}" }}')
    if len(entries) < 22:
        raise SystemExit('Original weapon glyph inventory incomplete')
    (dest / 'weapon_glyphs.txt').write_text('"L4D1WeaponGlyphs"\n{\n\t"TextureData"\n\t{\n' +
                                           '\n'.join(entries) + '\n\t}\n}\n', encoding='ascii')
    (ROOT / 'porting/l4d1_hud_import.json').write_text(json.dumps({
        'source': str(args.steam_root), 'resources': provenance,
        'weapon_glyph_count': len(entries), 'font_sha256': fonts,
        'font_alias_counts': {'hud_native': native_count, 'hud_extensions': extension_count,
                              'menu_native': menu_native_count, 'menu_extensions': menu_extension_count},
        'materials': {p: hashlib.sha256(v).hexdigest() for p, v in assets.items()}}, indent=2), encoding='utf-8')
    print(f'Imported {len(files)} verified source files and {len(entries)} native weapon glyphs')


if __name__ == '__main__':
    main()
