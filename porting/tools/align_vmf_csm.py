"""Align prepared VMFs with the single-color CSM runtime; never compile maps."""
from pathlib import Path
import hashlib
import json
import shutil
import time
from tune_vmf_lighting import BASE, ENTITY, kv, setkey, light, fmt

def main():
    manifest = json.loads((BASE / 'manifest.json').read_text(encoding='utf-8'))
    backup = BASE / 'backup' / ('csm_alignment_' + time.strftime('%Y%m%d-%H%M%S'))
    backup.mkdir(parents=True)
    shutil.copy2(BASE / 'manifest.json', backup / 'manifest.json')
    report = []
    for m in manifest:
        path = Path(m['vmf'])
        before = path.read_text(encoding='latin-1')
        assert hashlib.sha256(Path(m['source']).read_bytes()).hexdigest() == m['source_sha256']
        edits = []
        def edit(match):
            s = match.group()
            k = kv(s)
            if k.get('classname') == 'light_environment':
                # Runtime CEnvLight reads only _light, while VRAD respects HDR.
                # Keep the authored HDR energy, including its 0.7 night scale,
                # and make the runtime/LDR sun agree with it.
                rgb = light(k.get('_lightHDR', '')) or light(k.get('_light', ''))
                assert rgb is not None, m['name']
                rgb[3] *= float(k.get('_lightscaleHDR', '1'))
                # Runtime uses integer components/intensity. Quantize both sides.
                value = fmt([round(x) for x in rgb])
                s = setkey(s, '_light', value)
                s = setkey(s, '_lightHDR', '-1 -1 -1 1')
                s = setkey(s, '_lightscaleHDR', '1')
            elif k.get('classname') == 'env_cascade_light':
                # Current client explicitly uses 400; don't advertise 1200
                # in VMFs when that value cannot affect the renderer.
                s = setkey(s, 'maxshadowdistance', '400')
                s = setkey(s, 'uselightenvangles', '1')
            if s != match.group():
                edits.append({'id': k.get('id'), 'before': k, 'after': kv(s)})
            return s
        after = ENTITY.sub(edit, before)
        # Whole-file comparison excluding only these two entity classes also
        # verifies geometry, local/directional fill, fog, tonemap and I/O.
        def unchanged(s):
            return ENTITY.sub(lambda x: '' if kv(x.group()).get('classname') in
                              ('light_environment', 'env_cascade_light') else x.group(), s)
        assert unchanged(before) == unchanged(after), m['name']
        if edits:
            shutil.copy2(path, backup / path.name)
            path.write_text(after, encoding='latin-1')
        m['prepared_sha256'] = hashlib.sha256(path.read_bytes()).hexdigest()
        m['csm_alignment'] = {'version': 2, 'requires_fixed_vrad': True,
                              'visual_validation': 'pending', 'compiled': False}
        m['status'] = 'prepared_visual_candidate'
        report.append({'map': m['name'], 'changes': edits,
                       'preserved_non_sun_entities_and_geometry': True})
    (BASE / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    result = {'backup': str(backup), 'maps': report, 'compiled': False,
              'originals_verified': True, 'visual_validation': 'pending'}
    (BASE / 'csm_alignment_report.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps({'audited': len(report), 'changed': sum(bool(r['changes']) for r in report),
                      'backup': str(backup), 'compiled': False}))

if __name__ == '__main__':
    main()
