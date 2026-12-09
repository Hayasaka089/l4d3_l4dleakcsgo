"""Prepare non-destructive CSGO-branch VMFs and a resumable compile queue."""
from pathlib import Path
import argparse, re, json, hashlib, subprocess, shutil, struct, time, math

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'porting' / 'l4d2_maps'
TOKEN = re.compile(r'//[^\n]*|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+')

def blocks(text):
    depth = 0
    name = None
    for m in TOKEN.finditer(text):
        t = m.group()
        if t.startswith('//'): continue
        if t == '{':
            if depth == 0: start = name[1]
            depth += 1
        elif t == '}':
            depth -= 1
            if depth < 0: raise ValueError('unbalanced VMF')
            if depth == 0: yield name[0], start, m.end()
        elif depth == 0: name = (t, m.start())
    if depth: raise ValueError('unbalanced VMF')

def keys(block):
    depth, pending, result = 0, None, {}
    for m in TOKEN.finditer(block):
        t = m.group()
        if t.startswith('//'): continue
        if t == '{': depth += 1; pending = None
        elif t == '}': depth -= 1; pending = None
        elif depth == 1 and t.startswith('"'):
            value = t[1:-1]
            if pending is None: pending = value
            else: result[pending] = value; pending = None
    return result

def prepare(source):
    out = BASE / 'sources'
    out.mkdir(parents=True, exist_ok=True)
    prior = {m['name']:m for m in json.loads((BASE/'manifest.json').read_text(encoding='utf-8'))} if (BASE/'manifest.json').exists() else {}
    manifest = []
    for src in sorted(source.glob('*.vmf')):
        original = src.read_bytes()
        text = original.decode('latin-1')
        chunks, removed, envs, existing, cursor = [], [], [], False, 0
        for name, start, end in blocks(text):
            if name != 'entity': continue
            kv = keys(text[start:end]); cls = kv.get('classname', '')
            if cls in ('shadow_control', 'shadowcontrol'):
                chunks.append(text[cursor:start]); cursor = end
                removed.append(kv)
            if cls == 'light_environment': envs.append(kv)
            if cls == 'env_cascade_light': existing = True
        chunks.append(text[cursor:]); text = ''.join(chunks)
        max_id = max(map(int, re.findall(r'"id"\s+"(\d+)"', text)), default=1)
        added = bool(envs and not existing)
        if added:
            env = envs[0]
            text += '\nentity\n{\n' + '\n'.join('\t"%s" "%s"' % (k,v) for k,v in {
                'id': str(max_id+1), 'classname': 'env_cascade_light',
                'origin': env.get('origin','0 0 0'), 'angles': env.get('angles','0 0 0'),
                'enabled': '1', 'StartDisabled': '0', 'uselightenvangles': '1',
                'maxshadowdistance': '2000', 'targetname': 'csgo_cascade_light',
            }.items()) + '\n}\n'
        # Refine coarse surfaces while retaining the original finer lightmaps.
        changed = [0]
        def scale(m):
            side=m.group(); lm=re.search(r'"lightmapscale"\s+"(\d+)"',side)
            plane=re.search(r'"plane"\s+"([^"]+)"',side)
            if not lm or not plane: return side
            points=[tuple(map(float,p.split())) for p in re.findall(r'\(([^)]+)\)',plane[1])]
            extent=max((math.dist(a,b) for a in points for b in points),default=0)
            # Preserve sufficiently coarse scales on large faces to respect the
            # branch's 126-luxel surface limit; finer faces retain their scale.
            minimum=2**max(0,math.ceil(math.log2(max(1,extent/120))))
            n=int(lm[1]); target=max(min(n,16),minimum)
            if target!=n:
                changed[0]+=1
                side=side[:lm.start()]+f'"lightmapscale" "{target}"'+side[lm.end():]
            return side
        text = re.sub(r'\bside\s*\{[^{}]*', scale, text)
        list(blocks(text))
        name = re.sub(r'_d$', '', src.stem)
        dst = out / (name+'.vmf')
        if dst.exists() and dst.read_bytes() != text.encode('latin-1') and hashlib.sha256(dst.read_bytes()).hexdigest()!=prior.get(name,{}).get('prepared_sha256'):
            raise RuntimeError('Refusing to overwrite changed VMF: '+str(dst))
        dst.write_bytes(text.encode('latin-1'))
        manifest.append({'name': name, 'source': str(src), 'vmf': str(dst),
                         'source_sha256': hashlib.sha256(original).hexdigest(),
                         'prepared_sha256': hashlib.sha256(dst.read_bytes()).hexdigest(),
                         'removed_shadow_controls': removed, 'csm_added': added,
                         'light_environments': len(envs), 'lightmap_faces_refined': changed[0],
                         'status': 'prepared'})
    if not manifest: raise RuntimeError('No VMF sources')
    (BASE/'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(json.dumps({'maps':len(manifest), 'removed_shadow_controls':sum(len(m['removed_shadow_controls']) for m in manifest),
                      'csm_added':sum(m['csm_added'] for m in manifest),
                      'refined_faces':sum(m['lightmap_faces_refined'] for m in manifest)}))

def compile_maps(only, geometry_only=False, samples=None, profile='final', threads=None, install=False, resources='auto'):
    from map_build_pipeline import compile_maps as build
    return build(only, geometry_only, samples, profile, threads, install, resources)

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--source',type=Path); p.add_argument('--compile',action='store_true'); p.add_argument('--geometry-only',action='store_true'); p.add_argument('--only',nargs='*'); p.add_argument('--samples',type=int,choices=[1,2,4,8,16])
    p.add_argument('--profile', choices=['preview','balanced','final'], default='final')
    p.add_argument('--threads', type=int)
    p.add_argument('--install', action='store_true')
    p.add_argument('--resources', choices=['auto','background','throughput'], default='auto')
    a = p.parse_args()
    if a.source: prepare(a.source)
    if a.compile: raise SystemExit(compile_maps(a.only,a.geometry_only,a.samples,a.profile,a.threads,a.install,a.resources))
