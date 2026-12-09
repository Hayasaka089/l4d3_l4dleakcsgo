"""Verify retail mutation content and inventory its callable script surface.

Run directly; JSON on stdout maps modes to callbacks, calls and dependencies.
Static names are not proof of runtime behavior or receiver types.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import (LAYERS, PREFIX, read_pack, read_loose,
    dependencies, bare_call_candidates, singleton_binding_gaps, tokens_with_lines)
from audit_nuc_director import decode

RETAIL = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
PLAYABLE = ROOT.parent / 'game/left4dead3'


def main():
    packed = {}
    for layer in LAYERS:
        packed.update(read_pack(RETAIL / layer / 'pak01_dir.vpk',
                                lambda k: k.startswith(PREFIX) and k.endswith(('.nut', '.nuc'))
                                or k == 'scripts/gamemodes.txt'))
    catalog = packed.pop('scripts/gamemodes.txt').decode('utf-8')
    assert len(packed) >= 314, len(packed)
    playable = read_pack(PLAYABLE / 'pak01_dir.vpk') | read_loose(PLAYABLE)
    assert not [k for k, v in packed.items() if playable.get(k) != v], 'Retail content mismatch'
    rows = {}
    for path, payload in sorted(packed.items()):
        raw = decode(payload) if path.endswith('.nuc') else payload
        try:
            source = raw.rstrip(b'\0').decode('utf-8-sig')
        except UnicodeDecodeError:
            source = raw.rstrip(b'\0').decode('cp1252')
        tokens = [t for t, _ in tokens_with_lines(source)]
        definitions = {tokens[i+1] for i, t in enumerate(tokens[:-2])
                       if t == 'function' and tokens[i+2] == '('}
        includes, singleton, methods = dependencies(source)
        resolved = []
        for include in includes:
            target = include['literal']
            if target is None:
                continue
            target = target.replace('\\', '/').lower()
            if not target.startswith(PREFIX):
                target = PREFIX + target
            candidates = (target, target[:-4]+'.nuc') if target.endswith('.nut') else (
                (target,) if target.endswith('.nuc') else (target+'.nut', target+'.nuc'))
            match = next((k for k in candidates if k in packed), None)
            assert match, (path, target)
            resolved.append(match)
        rows[path] = dict(file=path, official_packed=True, singleton_calls=singleton,
                          methods=methods, functions=sorted(definitions), includes=resolved,
                          dynamic_includes=sum(i['literal'] is None for i in includes),
                          callbacks=sorted(n.removeprefix('OnGameEvent_') for n in definitions
                                           if n.startswith('OnGameEvent_')),
                          calls=bare_call_candidates(source))
    assert not singleton_binding_gaps(rows.values()), singleton_binding_gaps(rows.values())
    registered = set()
    for name in ('game/server/vscript_server.cpp', 'game/shared/vscript_shared.cpp'):
        source = (ROOT / name).read_text(encoding='latin1')
        registered.update(re.findall(r'ScriptRegisterFunctionNamed\s*\(\s*[^,]+,\s*[^,]+,\s*"(\w+)"', source))
        registered.update(re.findall(r'ScriptRegisterFunction\s*\(\s*[^,]+,\s*(\w+)\s*,', source))
    catalog_names = set(re.findall(r'(?m)^\t"([^"\r\n]+)"\s*\{', catalog))
    names = {f'mutation{i}' for i in range(1, 21)} | {f'community{i}' for i in range(1, 7)}
    names |= {'tankrun', 'rocketdude', 'l4d1', 'l4d1coop', 'l4d1survival', 'l4d1vs', 'holdout', 'dash', 'shootzones'}
    output = {}
    for mode in sorted(names):
        roots = [PREFIX+mode+ext for ext in ('.nut', '.nuc') if PREFIX+mode+ext in rows]
        seen = set()
        pending = roots[:]
        while pending:
            path = pending.pop()
            if path in seen:
                continue
            seen.add(path)
            pending.extend(rows[path]['includes'])
        calls = {n for p in seen for n in rows[p]['calls']}
        functions = {n for p in seen for n in rows[p]['functions']}
        output[mode] = dict(catalog=mode in catalog_names, scripts=sorted(seen),
            callbacks=sorted({n for p in seen for n in rows[p]['callbacks']}),
            registered_globals=sorted(calls & registered),
            script_functions=sorted(functions),
            unresolved_bare_candidates=sorted(calls - registered - functions),
            singleton_calls={owner: sorted({method for p in seen
                for method in rows[p]['singleton_calls'].get(owner, [])})
                for owner in sorted({owner for p in seen for owner in rows[p]['singleton_calls']})},
            method_candidates=sorted({n for p in seen for n in rows[p]['methods']}))
    assert not output['mutation6']['scripts'] and not output['mutation6']['catalog']
    assert all(output[f'mutation{i}']['scripts'] for i in range(1,21) if i != 6)
    print(json.dumps(dict(official_scripts=len(rows), missing_literal_dependencies=0,
                          singleton_binding_gaps=0, modes=output), indent=2))


if __name__ == '__main__':
    main()
