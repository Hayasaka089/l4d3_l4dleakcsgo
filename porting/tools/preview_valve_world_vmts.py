"""Read-only VTF decoding for material inspection; output PNGs stay in porting."""
import io
import struct
from PIL import Image, ImageDraw
from modernize_valve_world_vmts import installed, read, OUT


def decode(raw, limit=256):
    assert raw[:4] == b'VTF\0'
    major, minor, header = struct.unpack_from('<III', raw, 4)
    w, h, flags, frames = struct.unpack_from('<HHIH', raw, 16)
    fmt = struct.unpack_from('<I', raw, 52)[0]
    mips, lowfmt, loww, lowh = struct.unpack_from('<BIBB', raw, 56)
    depth = struct.unpack_from('<H', raw, 63)[0] if minor >= 2 else 1
    assert depth == 1 and frames == 1 and not (flags & 0x4000), (depth, frames, flags)

    def size(width, height, image_format):
        if image_format in (13, 20):
            return max(1, (width + 3) // 4) * max(1, (height + 3) // 4) * 8
        if image_format in (14, 15):
            return max(1, (width + 3) // 4) * max(1, (height + 3) // 4) * 16
        return width * height * {0: 4, 1: 4, 2: 3, 3: 3, 12: 4}[image_format]

    start = header + (size(loww, lowh, lowfmt) if loww and lowh else 0)
    if minor >= 3:
        count = struct.unpack_from('<I', raw, 68)[0]
        for i in range(count):
            pos = 80 + i * 8
            if raw[pos:pos + 3] == bytes([0x30, 0, 0]):
                start = struct.unpack_from('<I', raw, pos + 4)[0]
                break
    target = 0
    while max(w >> target, h >> target) > limit and target < mips - 1:
        target += 1
    for mip in reversed(range(mips)):
        mw, mh = max(1, w >> mip), max(1, h >> mip)
        count = size(mw, mh, fmt)
        if mip == target:
            pixels = raw[start:start + count]
            if fmt in (13, 14, 15, 20):
                fourcc = {13: b'DXT1', 20: b'DXT1', 14: b'DXT3', 15: b'DXT5'}[fmt]
                dds = b'DDS ' + struct.pack('<7I', 124, 0x81007, mh, mw, count, 0, 0)
                dds += bytes(44) + struct.pack('<II4s5I', 32, 4, fourcc, 0, 0, 0, 0, 0)
                dds += struct.pack('<5I', 0x1000, 0, 0, 0, 0)
                image = Image.open(io.BytesIO(dds + pixels)).convert('RGB')
            else:
                mode = {0: 'RGBA', 1: 'ABGR', 2: 'RGB', 3: 'BGR', 12: 'BGRA'}[fmt]
                image = Image.frombytes('RGBA' if len(mode) == 4 else 'RGB', (mw, mh), pixels, 'raw', mode).convert('RGB')
            return image, dict(width=w, height=h, format=fmt, flags=flags, mip=target)
        start += count
    raise ValueError('No image')


if __name__ == '__main__':
    index = installed()
    names = ['detail/noise_detail_01', 'detail/dt_brick', 'detail/dt_conc', 'detail/dt_wood1',
             'detail/plaster_detail_01', 'detail/metal_detail_01', 'detail/dt_metal2', 'detail/dt_metalgalv',
             'brick/brickwall031a', 'concrete/concretewall004a', 'wood/plywood01', 'metal/metal_corrugated01b',
             'concrete/concrete_crack_01a_normal', 'concrete/concretewall004a_normal',
             'stone/sewerwall01_normal', 'wood/woodfloor001a_normal']
    canvas = Image.new('RGB', (1040, 1200), '#222222')
    draw = ImageDraw.Draw(canvas)
    for i, name in enumerate(names):
        try:
            image, info = decode(read(index, 'materials/' + name + '.vtf'))
            image.thumbnail((250, 250))
            x, y = (i % 4) * 260, (i // 4) * 300
            canvas.paste(image, (x, y))
            draw.text((x + 3, y + 253), name[:39], fill='white')
            draw.text((x + 3, y + 270), f"{info['width']}x{info['height']} fmt {info['format']}", fill='#aaaaaa')
            print(name, info)
        except (KeyError, AssertionError, ValueError) as error:
            print(name, 'SKIP', error)
    canvas.save(OUT / 'valve_texture_inspection.png')
