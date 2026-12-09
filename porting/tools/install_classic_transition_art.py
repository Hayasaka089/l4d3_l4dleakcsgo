"""Install only the verified L4D1 transition assets and isolated advice aliases.

Run with the games closed. Keep each replaced file and its previous hash.
"""
from pathlib import Path
from datetime import datetime
import hashlib
import json
import re
import shutil
import subprocess

from audit_l4d2_script_corpus import read_pack

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game' / 'left4dead3'
RETAIL = Path('C:/Program Files (x86)/Steam/steamapps/common/left 4 dead/left4dead')
STAGE = ROOT / 'porting/staged_l4d1_transition_art'
NAMES = ('Revive', 'Heal', 'Shove', 'Items', 'Boomer', 'Witch', 'Smoker', 'Tank', 'Hunter')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def ensure_idle():
    output = subprocess.check_output(['powershell', '-NoProfile', '-Command',
        "Get-Process left4dead3,left4dead3_x86,left4dead2,left4dead,cl,link,lib,MSBuild -ErrorAction SilentlyContinue | ForEach-Object {$_.ProcessName}; exit 0"], text=True)
    if output.strip():
        raise RuntimeError('Active game/build: ' + output.strip())


def main():
    ensure_idle()
    originals = read_pack(RETAIL / 'pak01_dir.vpk', lambda s: s in {
        f'materials/vgui/{name}.{ext}' for name in ('checkpointclock', 'tipgraphic') for ext in ('vmt', 'vtf')})
    entries = {}
    for path in sorted(STAGE.rglob('*')):
        if not path.is_file():
            continue
        rel = path.relative_to(STAGE).as_posix()
        data = path.read_bytes()
        if path.suffix == '.vtf':
            original = 'materials/vgui/' + path.name
            assert data == originals[original], original
            note = 'Retail VPK CRC checked; unchanged VTF'
            original_hash = digest(originals[original])
        elif path.suffix == '.vmt':
            original = 'materials/vgui/' + path.name
            original_hash = digest(originals[original])
            note = 'Retail VMT with isolated base texture path'
        else:
            original = 'resource/ui/transitionstatssurvivorplayer.res'
            source = RETAIL / original
            original_hash = digest(source.read_bytes()) if source.exists() else None
            note = 'Retail row layout adapted to isolated health material and outline control'
        entries[rel] = (data, original, original_hash, note)

    # Copy only original advice strings; keep their existing localization intact.
    for path in sorted((RETAIL / 'resource').glob('left4dead_*.txt')):
        source = path.read_bytes()
        # Some old retail catalogs have a trailing incomplete UTF-16 code unit.
        raw = source[:len(source) & ~1].decode('utf-16', errors='surrogatepass') if source[:2] in (b'\xff\xfe', b'\xfe\xff') else source.decode('utf-8-sig', errors='strict')
        lang = path.stem.removeprefix('left4dead_')
        lines = []
        for name in NAMES:
            match = re.search(r'^\s*"L4D_Tip_' + name + r'"\s+"((?:\\.|[^"\\])*)"', raw, re.M | re.I)
            if match:
                lines.append(f'\t\t"L4D1_TransitionTip_{name}"\t"{match.group(1)}"')
        if not lines:
            continue
        data = ('"lang"\n{\n\t"Language" "' + lang + '"\n\t"Tokens"\n\t{\n' + '\n'.join(lines) + '\n\t}\n}\n').encode('utf-16', errors='surrogatepass')
        rel = f'resource/hudstyles/l4d1/resource/transitiontips_{lang}.txt'
        entries[rel] = (data, path.relative_to(RETAIL).as_posix(), digest(source), 'Original localized text, unique token names only')
    assert len(entries) > 5 and any(k.endswith('transitiontips_english.txt') for k in entries)

    ensure_idle()
    backup = ROOT / 'porting/deployment_backup' / ('classic_transition_art_' + datetime.now().strftime('%Y%m%d_%H%M%S'))
    manifest = {}
    for rel, (data, original, original_hash, note) in entries.items():
        dest = GAME / rel
        previous = None
        if dest.exists():
            previous = digest(dest.read_bytes())
            old = backup / rel
            old.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(dest, old)
            assert digest(old.read_bytes()) == previous
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        assert digest(dest.read_bytes()) == digest(data)
        manifest[rel] = {'installed_sha256': digest(data), 'previous_sha256': previous,
                         'retail_path': original, 'retail_sha256': original_hash, 'note': note}
    (ROOT / 'porting/hud_classic_transition_art.json').write_text(json.dumps({'backup': str(backup), 'files': manifest}, indent=2), encoding='utf-8')
    print(f'Installed and verified {len(entries)} isolated files; backup: {backup}')


if __name__ == '__main__':
    main()
