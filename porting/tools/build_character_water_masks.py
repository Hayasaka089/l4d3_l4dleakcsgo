"""Build linear VTF data masks from the original survivor texture channels.

Original color/normal atlases remain unchanged. UV regions were checked against
the shipped four L4D2 body atlases; this is material classification, not relighting.
"""
from pathlib import Path
import io
import json
import re
import struct

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'
SIZE = 512


def read_vtf(path):
    data = path.read_bytes()
    major, minor, header_size = struct.unpack_from('<III', data, 4)
    width, height = struct.unpack_from('<HH', data, 16)
    frames = struct.unpack_from('<H', data, 24)[0]
    fmt = struct.unpack_from('<I', data, 52)[0]
    assert major == 7 and frames == 1 and fmt in (13, 15), (path, fmt, frames)
    offset = header_size
    if minor >= 3:
        for index in range(struct.unpack_from('<I', data, 68)[0]):
            if data[80 + index * 8:83 + index * 8] == b'\x30\0\0':
                offset = struct.unpack_from('<I', data, 84 + index * 8)[0]
                break
        else:
            raise ValueError(f'Missing high-resolution VTF resource: {path}')
    elif data[61] and data[62]:
        offset += max(1, (data[61] + 3) // 4) * max(1, (data[62] + 3) // 4) * 8
    def byte_count(w, h):
        return max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * (8 if fmt == 13 else 16)
    offset += sum(byte_count(max(1, width >> level), max(1, height >> level))
                  for level in range(data[56] - 1, 0, -1))
    pixels = data[offset:offset + byte_count(width, height)]
    header = struct.pack('<7I11I', 124, 0x81007, height, width, len(pixels), 0, 1, *([0] * 11))
    header += struct.pack('<II4s5I', 32, 4, b'DXT1' if fmt == 13 else b'DXT5', 0, 0, 0, 0, 0)
    header += struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    return Image.open(io.BytesIO(b'DDS ' + header + pixels)).convert('RGBA')


def write_vtf(path, channels):
    # RGBA8888, linear, complete mip chain; never apply an sRGB conversion to data.
    im = Image.fromarray(np.uint8(np.clip(channels, 0, 1) * 255))
    mips = [im]
    while mips[-1].width > 1:
        mips.append(mips[-1].resize((max(1, mips[-1].width // 2),) * 2, Image.Resampling.BOX))
    header = bytearray(80)
    header[:4] = b'VTF\0'
    struct.pack_into('<IIIHHIHH', header, 4, 7, 2, 80, SIZE, SIZE, 0, 1, 0)
    struct.pack_into('<fI', header, 48, 1.0, 0)
    header[56] = len(mips)
    struct.pack_into('<I', header, 57, 0xffffffff)
    struct.pack_into('<H', header, 63, 1)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + b''.join(mip.tobytes() for mip in reversed(mips)))


def classes_for(name, rgb, kind):
    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) / SIZE
    classes = np.zeros((SIZE, SIZE, 4), dtype=np.float32)
    classes[..., 0 if kind == 'skin' else 1] = 1
    # Warm skin pixels within inspected UV islands. Color alone would mistake
    # Ellis's yellow shirt for skin, so it is always constrained by UV regions.
    warm = (rgb[..., 0] - rgb[..., 1] > .025) & (rgb[..., 1] - rgb[..., 2] > .012)
    skin = np.zeros((SIZE, SIZE), dtype=bool)
    leather = np.zeros_like(skin)
    if name == 'gambler_body':
        skin = (x > .64) & (y > .50) & (y < .76) & warm
        leather = ((x > .29) & (x < .49) & (y > .15) & (y < .40)) | (y > .965)
    elif name == 'mechanic_body_color':
        skin = (x > .55) & (y > .46) & warm
        leather = (x > .76) & (y > .32) & (y < .47)
    elif name == 'coach_body_color':
        skin = (x > .655) & warm & ~((x > .925) & (y < .62))
        leather = (x > .43) & (x < .79) & (y > .63)
    elif name == 'producer_body_color':
        skin = ((y < .18) | ((x > .82) & (y < .965))) & warm
        leather = ((x > .58) & (x < .82) & (y > .55)) | (y > .965)
    classes[skin] = (1, 0, 0, 0)
    classes[leather & ~skin] = (0, 0, 1, 0)
    return classes


def build():
    manifest_path = ROOT / 'porting/logs/character_v3_materials.json'
    materials = json.loads(manifest_path.read_text())
    report = []
    for row in materials:
        material = ROOT.parent / row['file'].replace('\\', '/')
        if 'models/survivors/' not in material.as_posix():
            continue
        text = material.read_text()
        def param(name):
            match = re.search(r'"?\$' + name + r'"?\s*"([^"]+)"', text, re.I)
            return match.group(1).replace('\\', '/') if match else None
        base = param('basetexture')
        color = read_vtf(GAME / 'materials' / (base + '.vtf')).resize((SIZE, SIZE), Image.Resampling.BOX)
        rgb = np.asarray(color, dtype=np.float32)[..., :3] / 255
        classes = classes_for(Path(base).name, rgb, row['class'])
        lum = rgb @ np.array([.2126, .7152, .0722], dtype=np.float32)
        blurred = np.asarray(Image.fromarray(np.uint8(lum * 255)).filter(ImageFilter.GaussianBlur(5)), dtype=np.float32) / 255
        weave = np.clip((blurred - lum) * 2, -.2, .2)
        normal_name = param('bumpmap')
        relief = np.zeros((SIZE, SIZE), dtype=np.float32)
        if normal_name and (GAME / 'materials' / (normal_name + '.vtf')).exists():
            normal = read_vtf(GAME / 'materials' / (normal_name + '.vtf')).resize((SIZE, SIZE), Image.Resampling.BOX)
            relief = np.clip(np.linalg.norm(np.asarray(normal, dtype=np.float32)[..., :2] / 127.5 - 1, axis=2), 0, 1)
        mask = np.ones((SIZE, SIZE, 4), dtype=np.float32)
        # R: absorption stays strong on textile, weaker on accessories.
        mask[..., 0] = np.clip(.90 + weave + relief * .08, .70, 1)
        # G: break the film along original weave/pores, not a flat head-wide coat.
        mask[..., 1] = np.clip(.45 + relief * .4 + weave, .25, .90)
        mask[..., 2] = 0  # Preserve the original normal relief.
        folder = material.parent
        stem = material.stem
        response = folder / (stem + '_water_mask.vtf')
        write_vtf(response, mask)
        refs = {'wetmask': response.relative_to(GAME / 'materials').with_suffix('').as_posix()}
        mixed = Path(base).name in ('gambler_body', 'mechanic_body_color', 'coach_body_color', 'producer_body_color')
        if mixed:
            classification = folder / (stem + '_water_material_mask.vtf')
            write_vtf(classification, classes)
            refs['wetmaterialmask'] = classification.relative_to(GAME / 'materials').with_suffix('').as_posix()
            row['custom_rgba_mask'] = True
        for key, value in refs.items():
            text = re.sub(r'\s*"\$' + key + r'"\s*"[^"]*"', '', text, flags=re.I)
            pos = text.rfind('}')
            text = text[:pos] + f'    "${key}" "{value}"\n' + text[pos:]
        material.write_text(text, newline='\r\n')
        report.append({'material': str(material), 'response': str(response), 'class_mask': mixed,
                       'absorption_range': [float(mask[..., 0].min()), float(mask[..., 0].max())],
                       'film_range': [float(mask[..., 1].min()), float(mask[..., 1].max())]})
    manifest_path.write_text(json.dumps(materials, indent=2) + '\n')
    (ROOT / 'porting/logs/character_v4_water_masks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(f'Built {len(report)} response masks and four UV material-class masks.')


if __name__ == '__main__':
    build()
