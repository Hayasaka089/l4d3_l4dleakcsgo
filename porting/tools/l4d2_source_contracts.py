"""Conservative source index for the preservation audits, not a C++ compiler.

Keep alternative parents visible: this tree contains multiple games and platform
branches. Finding a declaration through one path is only a review candidate.
"""
from collections import defaultdict
from pathlib import Path
import re


OUTPUT_TYPES = {
    'COutputEvent': 'void',
    'COutputInt': 'integer',
    'COutputFloat': 'float',
    'COutputString': 'string',
    'COutputEHANDLE': 'ehandle',
    'COutputVector': 'vector',
    'COutputPositionVector': 'position_vector',
    'COutputColor32': 'color255',
    'COutputVariant': 'variant',
}

MEMBER_DECLARATOR = r'\w+\s*(?:\[[^\];]+\]\s*)?'
OUTPUT_TOKENS = re.compile(
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    r'|\b(?:class|struct|abstract_class)\s+(?P<owner>\w+)\s*(?:final\s*)?(?::[^;{}]+)?\{'
    r'|\b(?P<type>' + '|'.join(OUTPUT_TYPES) + r')\s+(?P<members>'
    + MEMBER_DECLARATOR + r'(?:,\s*' + MEMBER_DECLARATOR + r')*);|[{}]'
)


def output_member_types(text):
    """Find direct class members, excluding method locals and nested class members."""
    scopes = []
    for token in OUTPUT_TOKENS.finditer(text):
        if token['owner'] or token[0] == '{':
            scopes.append(token['owner'])
        elif token[0] == '}':
            if scopes:
                scopes.pop()
        elif token['members'] and scopes and scopes[-1]:
            for member in re.finditer(MEMBER_DECLARATOR, token['members']):
                name = re.match(r'\w+', member[0])[0]
                yield scopes[-1], name, OUTPUT_TYPES[token['type']]


def source_index(root):
    parents = defaultdict(set)
    links = defaultdict(set)
    outputs = defaultdict(list)
    inputs = defaultdict(set)
    output_members = defaultdict(set)
    for folder in ('game/server', 'game/shared'):
        for path in (root / folder).rglob('*'):
            if path.suffix not in ('.h', '.cpp'):
                continue
            text = path.read_bytes().decode('latin1')
            # Do not interpret examples in comments as entity registrations.
            text = re.sub(r'"(?:\\.|[^"\\])*"|/\*.*?\*/|//[^\n]*',
                          lambda m: m[0] if m[0].startswith('"') else
                          '\n' * m[0].count('\n'), text, flags=re.S)
            if re.search(r'\bCOutput\w+\s+', text):
                for owner, member, payload_type in output_member_types(text):
                    output_members[owner, member].add(payload_type)
            for entity, cls in re.findall(
                    r'LINK_ENTITY_TO_CLASS\s*\(\s*(\w+)\s*,\s*(\w+)', text):
                links[entity.lower()].add(cls)
            for entity, cls in re.findall(
                    r'LINK_ENTITY_TO_CLASS_ALIASED\s*\(\s*(\w+)\s*,\s*(\w+)', text):
                links[entity.lower()].add('C' + cls)
            for entity, cls in re.findall(
                    r'LINK_FIXED_WEAPON_SPAWN\s*\(\s*(\w+)\s*,\s*(\w+)', text):
                links[entity.lower()].add(cls)
                parents[cls].add('CFixedWeaponSpawn')
            pattern = r'DECLARE_CLASS(?:_SIMPLE|_NOFRIEND)?\s*\(\s*(\w+)\s*,\s*([^,)]+)'
            for cls, parent in re.findall(pattern, text):
                parent = re.sub(r'\s+', '', parent)
                if re.fullmatch(r'\w+(?:<\w+>)?', parent):
                    parents[cls].add(parent)
            # A few real shim classes have no DECLARE_CLASS of their own.
            for cls, parent in re.findall(
                    r'\bclass\s+(\w+)\s*:\s*public\s+(\w+(?:\s*<\s*\w+\s*>)?)', text):
                parents[cls].add(re.sub(r'\s+', '', parent))
            for parent, alias in re.findall(r'\btypedef\s+([^;{}]+?)\s+(\w+)\s*;', text):
                parent = re.sub(r'\s+', '', parent)
                if re.fullmatch(r'\w+(?:<[\w<>]+>)?', parent):
                    parents[alias].add(parent)
            for alias, parent in re.findall(
                    r'^\s*#\s*define\s+(\w+)\s+(C\w+)\s*$', text, re.M):
                parents[alias].add(parent)
            for match in re.finditer(
                    r'BEGIN_DATADESC(?:_NO_BASE)?\s*\(\s*(\w+)\s*\)(.*?)END_DATADESC\s*\(',
                    text, re.S):
                cls, body = match[1], match[2]
                inputs[cls].update(name.lower() for name in re.findall(
                    r'DEFINE_INPUTFUNC\s*\([^,]+,\s*"([^"]+)"', body))
                inputs[cls].update(name.lower() for name in re.findall(
                    r'DEFINE_INPUT\s*\([^,]+,\s*\w+\s*,\s*"([^"]+)"', body))
                for member, name in re.findall(
                        r'DEFINE_OUTPUT\s*\(\s*([\w.\[\]]+)\s*,\s*"([^"]+)"', body):
                    outputs[cls].append(dict(name=name, member=member,
                                             file=str(path.relative_to(root))))
    for owner, declarations in outputs.items():
        for declaration in declarations:
            # Indexed array entries share the array type. Embedded members need
            # a separate owner lookup, so leave those unresolved.
            member = declaration['member'].split('[', 1)[0]
            declaration['payload_type_candidates'] = sorted(output_members[owner, member])
    return dict(parents=parents, links=links, outputs=outputs, inputs=inputs)


def inheritance(index, entity):
    pending = list(index['links'].get(entity.lower(), ()))
    seen = set()
    while pending:
        cls = pending.pop()
        if cls in seen:
            continue
        seen.add(cls)
        # CAI_ExpresserHost is a transparent base-class wrapper for datadesc
        # inheritance. Do not lose its concrete BASE_NPC template argument.
        template = re.fullmatch(
            r'CAI_(?:ExpresserHost(?:WithData)?|BlendingHost|BehaviorHost)<([\w<>]+)>', cls)
        if template:
            pending.append(template[1])
        else:
            pending.extend(index['parents'].get(cls, ()))
    return seen


def supports(index, entity, name, kind):
    if entity.lower() not in index['links']:
        return None
    for cls in inheritance(index, entity):
        if kind == 'input' and name.lower() in index['inputs'].get(cls, ()):
            return True
        if kind == 'output' and any(out['name'].lower() == name.lower()
                                    for out in index['outputs'].get(cls, ())):
            return True
    return False
