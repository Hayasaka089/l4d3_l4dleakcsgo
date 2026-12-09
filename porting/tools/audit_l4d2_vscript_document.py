"""Inventory the supplied L4D2 API document against source binding candidates.

Read-only source inspection. A binding candidate is never a behavior/parity
claim: preprocessing, inheritance, signatures and implementations need review.
"""
from pathlib import Path
import argparse
import collections
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[2]
DOCUMENT = Path('C:/Users/GUSTAVO POLONIO/.codex/attachments/25aff931-4b3f-49c4-bcde-1c7492046f2f/Texto pegado.txt')

def inventory(document=DOCUMENT, bindings=None):
    text = document.read_text(encoding='utf-8-sig')
    owners = set(re.findall(r'^\d+\.\d+\s+(\w+)\s*$', text, re.M))
    owners.update(('Vector', 'QAngle', 'Vector2D, Vector4D', 'Quaternion'))
    owner, section = 'Global', 'overview'
    entries = []
    for line, content in enumerate(text.splitlines(), 1):
        if content in owners:
            owner, section = content, 'class'
        elif content in ('Scripted Mode', 'Global Functions', 'Squirrel Standard Library'):
            owner, section = 'Global', content
        if '\t' not in content:
            continue
        columns = content.split('\t')
        if len(columns) < 2:
            continue
        signature = columns[1].strip()
        match = re.search(r'\b([A-Za-z_]\w*)\s*\(', signature)
        if not match:
            continue
        entries.append(dict(owner=owner, name=match[1], signature=signature,
                            document_line=line, section=section))

    if bindings is None:
        bindings = source_binding_candidates()
    for entry in entries:
        entry['binding_name_candidates'] = bindings.get(entry['name'], [])
        entry['status'] = 'binding_candidate_behavior_pending' if entry['binding_name_candidates'] else 'binding_not_found_review_required'
    return dict(document=str(document), document_sha256=hashlib.sha256(document.read_bytes()).hexdigest(),
                scope='All tabular function signatures extracted from supplied document; narrative hooks and overload continuations require additional review.',
                limitation='Name matches only, not class-resolved or preprocessed. No runtime, signature, inheritance or behavioral completeness claim.',
                functions=entries)


def source_binding_candidates():
    bindings = collections.defaultdict(list)
    for directory in (ROOT / 'game', ROOT / 'vscript'):
        for path in directory.rglob('*'):
            if path.suffix not in ('.cpp', '.h', '.nut'):
                continue
            source = path.read_bytes().decode('latin1')
            # Do not count commented-out registrations as implementation.
            source = re.sub(r'("(?:\\.|[^"\\])*"|\x27(?:\\.|[^\x27\\])*\x27)|/\*.*?\*/|//[^\n]*',
                            lambda m: m[1] if m[1] else '\n' * m[0].count('\n'), source, flags=re.S)
            patterns = (
                r'DEFINE_SCRIPTFUNC\s*\(\s*(\w+)\s*,',
                r'DEFINE_SCRIPTFUNC_NAMED\s*\(\s*\w+\s*,\s*"(\w+)"',
                r'ScriptRegisterFunctionNamed\s*\([^,]+,\s*\w+\s*,\s*"(\w+)"',
                r'ScriptInitFunctionBindingNamed\s*\([^,]+,\s*\w+\s*,\s*"(\w+)"',
                r'ScriptRegisterFunction\s*\([^,]+,\s*(\w+)\s*,',
                r'\bfunction\s+(\w+)\s*\(',
                # Squirrel math types register through SQRegFunction arrays.
                # These remain name candidates; the owning class/path needs review.
                r'\{\s*"(\w+)"\s*,\s*\w+(?:<[^>{}\n]+>)?\s*,\s*-?\d+\s*,\s*(?:"[^"]*"|NULL)\s*\}',
            )
            for pattern in patterns:
                for match in re.finditer(pattern, source):
                    name = match[1]
                    bindings[name].append(dict(file=str(path.relative_to(ROOT)).replace('\\', '/'),
                                               line=source.count('\n', 0, match.start()) + 1))
    return bindings

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--document', action='append', type=Path)
    parser.add_argument('--output', type=Path,
                        default=ROOT / 'porting/logs/l4d2_vscript_document_inventory.json')
    args = parser.parse_args()
    bindings = source_binding_candidates()
    reports = [inventory(document, bindings) for document in args.document or [DOCUMENT]]
    report = reports[0] if len(reports) == 1 else {'references': reports}
    out = args.output
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
    for item in reports:
        print(item['document'])
        print('Document signatures:', len(item['functions']))
        print('No binding-name candidate:', sum(not row['binding_name_candidates'] for row in item['functions']))
    print('All entries retain pending behavior status; narrative hooks require separate review.')
