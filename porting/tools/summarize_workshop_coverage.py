"""Refresh source-name candidates from retained Workshop audit records.

Does not redownload or execute addons. Older range reports retain the analysis
snapshot from their running worker; this separate report uses current source.
"""
from pathlib import Path
import argparse
import collections
import hashlib
import importlib.util
import json

from audit_workshop_vscript import ROOT, OUT, save
from audit_l4d2_vscript_document import source_binding_candidates
from audit_l4d2_script_corpus import bare_call_candidates, read_pack


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'porting/logs/workshop_current_source_coverage.json')
    args = parser.parse_args()
    bindings = source_binding_candidates()
    reference = json.loads((ROOT / 'porting/logs/l4d2_vscript_document_inventory.json').read_text())
    known = {row['name'] for row in reference['functions'] if row['section'] == 'class'
             and row['owner'] not in ('Hooks', 'Other', 'regexp', 'CCallChainer', 'CSimpleCallChainer')}
    known_globals = {row['name'] for row in reference['functions']
                     if row['owner'] in ('Global', 'Hooks', 'Other')}
    items = {}
    for path in sorted((OUT / 'range_audits').glob('*.json')):
        row = json.loads(path.read_text())
        if row['status'] == 'scripts_crc_checked':
            items[row['workshop_id']] = row
    installed = ROOT / 'porting/logs/workshop_installed_vscript_inventory.json'
    if installed.exists():
        for row in json.loads(installed.read_text())['archives']:
            if row['status'] == 'scripts_crc_checked':
                ident = row['workshop_id'] or row['sha256']
                items.setdefault(ident, row)
    usage = collections.defaultdict(set)
    bare_usage = collections.defaultdict(set)
    bare_cache = {}
    missing_payloads = []
    spec = importlib.util.spec_from_file_location('script_ice', ROOT / 'porting/tests/audit_nuc_director.py')
    ice = importlib.util.module_from_spec(spec); spec.loader.exec_module(ice)
    scripts = 0
    for ident, row in items.items():
        packed = None
        for script in row['scripts']:
            scripts += 1
            # Installed inventory stores this map; ranges retain original names.
            names = script.get('method_names', script.get('method_name_candidates', {}))
            for method in set(names) & known:
                usage[method].add(ident)
            digest = script['sha256']
            if digest not in bare_cache:
                blob = OUT / 'script_blobs' / (digest + '.bin')
                payload = blob.read_bytes() if blob.exists() else None
                if payload is None and row.get('path'):
                    if packed is None: packed = read_pack(Path(row['path']))
                    payload = packed.get(script['file'])
                if payload is None or hashlib.sha256(payload).hexdigest() != digest:
                    missing_payloads.append({'workshop_id': ident, 'file': script['file']})
                    continue
                raw = (ice.decode(payload) if script['file'].endswith('.nuc') else payload).rstrip(b'\0')
                try: text = raw.decode('utf-8-sig')
                except UnicodeDecodeError: text = raw.decode('cp1252', errors='replace')
                bare_cache[digest] = set(bare_call_candidates(text)) & known_globals
            for name in bare_cache[digest]:
                bare_usage[name].add(ident)
    paths = {candidate['file'] for rows in bindings.values() for candidate in rows}
    hashes = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in sorted(paths)}
    rows = [{'name': name, 'archives_using_name': len(ids), 'workshop_ids': sorted(ids),
             'current_source_candidates': bindings.get(name, []),
             'status': 'name_candidate_only_behavior_pending' if name in bindings else 'review_required_not_proven_missing'}
            for name, ids in sorted(usage.items(), key=lambda pair: (-len(pair[1]), pair[0]))]
    globals_rows = [{'name': name, 'archives_using_name': len(ids), 'workshop_ids': sorted(ids),
                     'current_source_candidates': bindings.get(name, []),
                     'status': 'name_candidate_only_behavior_pending' if name in bindings else 'review_required_not_proven_missing'}
                    for name, ids in sorted(bare_usage.items(), key=lambda pair: (-len(pair[1]), pair[0]))]
    report = {'scope': 'Current source name candidates for known documented method calls; not class/signature/behavior verified',
              'raw_range_reports': 'Retain their original worker snapshot; this report refreshes current candidates',
              'archives_with_scripts_distinct_ids': len(items), 'script_files': scripts,
              'runtime_verified': 0, 'source_sha256': hashes, 'methods': rows,
              'bare_calls_matching_documented_globals': globals_rows,
              'missing_or_changed_payloads': missing_payloads,
              'limitations': ['Same method names on different classes may refer to unrelated implementations.',
                              'Bare calls may resolve to local/script-scope functions shadowing documented globals.',
                              'VM-injected methods such as IsValid may not appear in source registration macros.',
                              'Presence does not establish compatible argument counts, inheritance, callbacks or behavior.']}
    save(args.output, report)
    print(f'Current-source snapshot: {len(items)} distinct addon IDs with scripts; {scripts} script files; no runtime claims.')
    for row in rows[:20]:
        print(row['name'], row['archives_using_name'], row['status'])


if __name__ == '__main__':
    main()
