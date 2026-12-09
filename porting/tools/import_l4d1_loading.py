"""Stage retail L4D1/L4D2 loading art and nested style resources.

The default output is staging only. Copy this tree into the game on an
authorized deployment, or explicitly pass --dest to choose another root.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path

from audit_l4d2_script_corpus import ROOT, read_pack


def wanted(path):
    return (path.startswith('materials/vgui/loadingscreen_') and
            path.endswith(('.vmt', '.vtf'))) or path in (
        'materials/vgui/common/l4d_spinner.vmt', 'materials/engine/l4d_spinner.vtf')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--steam-root', type=Path, default=Path(
        r'C:\Program Files (x86)\Steam\steamapps\common\left 4 dead'))
    parser.add_argument('--steam-root-l4d2', type=Path, default=Path(
        r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2'))
    parser.add_argument('--dest', type=Path, default=ROOT / 'porting/resources/l4d1_loading')
    args = parser.parse_args()
    assets, source = {}, {}
    for layer in ('left4dead', 'left4dead_dlc3'):
        base = args.steam_root / layer
        for path, data in read_pack(base / 'pak01_dir.vpk', wanted).items():
            assets[path] = data
            source[path] = layer
    provenance = {}

    def write(path, data, original, layer):
        dest = args.dest / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        provenance[path] = {'layer': layer, 'original_sha256': hashlib.sha256(original).hexdigest(),
                            'staged_sha256': hashlib.sha256(data).hexdigest()}

    for path, data in assets.items():
        name = Path(path).name
        if path.endswith('.vmt'):
            data = re.sub(rb'(?i)(\$basetexture\s+")[^"\r\n]+',
                          lambda m: m[1] + b'vgui/l4d1_loading/' + Path(name).stem.encode(), data)
        write('materials/vgui/l4d1_loading/' + name, data, assets[path], source[path])

    base = args.steam_root / 'left4dead'
    original = (base / 'resource/ui/l4d360ui/loadingprogress.res').read_bytes()
    # Separate names avoid mutating the modern controls when switching style.
    layout = re.sub(rb'(?m)("(?:ProTotalProgress|WorkingAnim|LoadingText|LocalizedCampaign\w+|PlayerName\w+|PlayingAs\w+)")',
                    lambda m: b'"Classic' + m[1][1:], original)
    layout = layout.replace(b'common/l4d_spinner', b'l4d1_loading/l4d_spinner')
    # Only controls used by the classic renderer are needed; shared Frame,
    # BGImage and Poster remain owned by the existing window.
    layout = re.sub(rb'(?ms)^\t"(?:LoadingProgress|BGImage|Poster)"\s*\{.*?^\t\}[^\S\r\n]*\r?\n', b'\n', layout)
    modern = (ROOT.parent / 'game/left4dead3/resource/ui/l4d360ui/loadingprogress.res').read_bytes()
    end = modern.rindex(b'}')
    layout = modern[:end] + b'\r\n' + layout[layout.index(b'{') + 1:layout.rindex(b'}')] + b'\r\n' + modern[end:]
    write('resource/hudstyles/l4d1/resource/ui/l4d360ui/loadingprogress.res', layout, original, 'left4dead')
    default = (base / 'resource/ui/l4d360ui/loadingposterdefault.res').read_bytes()
    write('resource/hudstyles/l4d1/resource/ui/l4d360ui/loadingscreen_default.res', default, default, 'left4dead')

    for layer in ('left4dead', 'left4dead_dlc3'):
        for mission in (args.steam_root / layer / 'missions').glob('*.txt'):
            original = mission.read_bytes()
            block = re.search(rb'(?ms)^\s*"poster"\s*\{(.*?)^\s*\}', original)
            if not block:
                continue
            image = re.search(rb'(?i)"posterImage"\s*"([^"\r\n]+)"', block[1])
            if not image:
                continue
            name = image[1].decode('ascii').lower()
            if 'materials/vgui/' + name + '.vtf' not in assets:
                continue
            data = b'"poster"\n{' + block[1] + b'}\n'
            write('resource/hudstyles/l4d1/resource/ui/l4d360ui/' + name + '.res', data, original, layer)
    for path in assets:
        if path.endswith('.vmt'):
            assert (args.dest / 'materials/vgui/l4d1_loading' / (Path(path).stem + '.vtf')).is_file(), path

    # The sequel's posters already match the mounted retail assets. Import
    # only its layout/default data and the six small bar/spinner assets.
    sequel_files = {
        'resource/ui/l4d360ui/loadingprogress.res',
        'resource/ui/l4d360ui/loadingposterdefault.res',
        'materials/vgui/loadingbar.vmt', 'materials/vgui/loadingbar.vtf',
        'materials/vgui/loadingbar_bg.vmt', 'materials/vgui/loadingbar_bg.vtf',
        'materials/vgui/common/l4d_spinner.vmt', 'materials/engine/l4d_spinner.vtf',
    }
    sequel, sequel_source = {}, {}
    for layer in ('left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2', 'left4dead2_dlc3', 'update'):
        archive = args.steam_root_l4d2 / layer / 'pak01_dir.vpk'
        if archive.is_file():
            for path, data in read_pack(archive, lambda p: p in sequel_files).items():
                sequel[path], sequel_source[path] = data, layer
    assert set(sequel) == sequel_files, f'Missing L4D2 files: {sequel_files - set(sequel)}'
    for path, original in sequel.items():
        data = original
        if path.startswith('resource/'):
            dest_path = 'resource/hudstyles/l4d2/' + path
        else:
            name = Path(path).name
            dest_path = 'materials/vgui/hud/l4d2/' + name
            if path.endswith('.vmt'):
                data = re.sub(rb'(?i)(\$basetexture\s+")[^"\r\n]+',
                              lambda m: m[1] + b'vgui/hud/l4d2/' + Path(name).stem.encode(), data)
        write(dest_path, data, original, sequel_source[path])
    (args.dest / 'manifest.json').write_text(json.dumps(provenance, indent=2), encoding='utf-8')
    print(f'Staged {len(provenance)} verified files at {args.dest}')


if __name__ == '__main__':
    main()
