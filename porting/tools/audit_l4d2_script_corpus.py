"""Inventory installed L4D2 scripts without executing or changing game content.

Checks VPK CRCs, deployed copies and literal IncludeScript dependencies. This is
not an interpreter or proof that map-dependent script code executes correctly.
"""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import struct
import zlib

ROOT = Path(__file__).resolve().parents[2]
LAYERS = ('left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2',
          'left4dead2_dlc3', 'update')
PREFIX = 'scripts/vscripts/'
# Match strings before comments: URLs and // inside strings are not comments.
TOKENS = re.compile(r'//[^\r\n]*|/\*.*?\*/|@"(?:""|[^"])*"|'
                    r'"(?:\\.|[^"\\])*"|\x27(?:\\.|[^\x27\\])*\x27|'
                    r'[A-Za-z_]\w*|[^\s]', re.S)


def is_vscript(path):
    return path.startswith(PREFIX) and path.endswith(('.nut', '.nuc'))


def read_pack(path, select=is_vscript):
    if not path.exists():
        return {}
    with path.open('rb') as stream:
        magic, version, size = struct.unpack('<III', stream.read(12))
        if magic != 0x55aa1234 or version not in (1, 2):
            raise ValueError(f'Unsupported VPK: {path}')
        header = {1: 12, 2: 28}[version]
        stream.seek(header)
        tree = stream.read(size)

    def string(at):
        end = tree.index(0, at)
        # Some unrelated retail asset names use legacy ANSI bytes.
        return tree[at:end].decode('utf-8', errors='surrogateescape'), end + 1

    files, at = {}, 0
    while True:
        extension, at = string(at)
        if not extension:
            break
        while True:
            folder, at = string(at)
            if not folder:
                break
            while True:
                name, at = string(at)
                if not name:
                    break
                crc, preload, archive, offset, length, marker = struct.unpack_from(
                    '<IHHIIH', tree, at)
                at += 18
                if marker != 0xffff:
                    raise ValueError(f'Invalid VPK entry: {path}/{name}')
                key = f'{folder}/{name}.{extension}'.lower()
                if select(key):
                    payload = tree[at:at + preload]
                    if length:
                        source = path if archive == 0x7fff else path.with_name(
                            path.name.removesuffix('_dir.vpk') + f'_{archive:03d}.vpk')
                        with source.open('rb') as stream:
                            stream.seek(offset + (header + size if archive == 0x7fff else 0))
                            payload += stream.read(length)
                    if len(payload) != preload + length or zlib.crc32(payload) != crc:
                        raise ValueError(f'Script CRC/length mismatch: {path}/{key}')
                    files[key] = payload
                at += preload
    return files


def read_loose(path):
    return {p.relative_to(path).as_posix().lower(): p.read_bytes()
            for p in (path / PREFIX).rglob('*')
            if p.is_file() and p.suffix.lower() in ('.nut', '.nuc')}


def literal_value(token):
    if token.startswith('@"'):
        return token[2:-1].replace('""', '"')
    # Script filenames need ordinary path escapes; do not reinterpret Unicode.
    return re.sub(r'\\([\\"\x27])', r'\1', token[1:-1])


def tokens_with_lines(text):
    # Count only the interval since the previous token instead of rescanning
    # the whole prefix for every token in large community script libraries.
    tokens, line, cursor = [], 1, 0
    for match in TOKENS.finditer(text):
        line += text.count('\n', cursor, match.start())
        cursor = match.start()
        if not match.group().startswith(('//', '/*')):
            tokens.append((match.group(), line))
    return tokens


def dependencies(text):
    tokens = tokens_with_lines(text)
    includes, calls, methods = [], {}, set()
    for i, (token, line) in enumerate(tokens):
        if token in ('IncludeScript', 'DoIncludeScript', 'dofile'):
            if i + 2 < len(tokens) and tokens[i + 1][0] == '(':
                argument = tokens[i + 2][0]
                # A string followed by + is a dynamic expression, not a file.
                literal = argument.startswith(('"', '@"', "'")) and (
                    i + 3 < len(tokens) and tokens[i + 3][0] in (',', ')'))
                includes.append({'line': line, 'function': token,
                                 'literal': literal_value(argument) if literal else None})
        if token in ('Director', 'NetProps', 'NavMesh', 'Entities', 'Convars',
                     'ResponseCriteria', 'EntityOutputs') and i + 3 < len(tokens):
            if tokens[i + 1][0] == '.' and tokens[i + 3][0] == '(':
                calls.setdefault(token, set()).add(tokens[i + 2][0])
        if token == '.' and i + 2 < len(tokens) and tokens[i + 2][0] == '(':
            methods.add(tokens[i + 1][0])
    return includes, {k: sorted(v) for k, v in calls.items()}, sorted(methods)


def bare_call_candidates(text):
    """Unqualified/root call names; local shadowing still needs scope resolution."""
    tokens = [match.group() for match in TOKENS.finditer(text)
              if not match.group().startswith(('//', '/*'))]
    keywords = {'if', 'for', 'foreach', 'while', 'switch', 'catch', 'function',
                'constructor', 'class', 'return', 'throw', 'typeof', 'clone',
                'delete', 'yield', 'resume', 'in', 'instanceof'}
    return sorted({token for i, token in enumerate(tokens[:-1])
                   if re.fullmatch(r'[A-Za-z_]\w*', token)
                   and token not in keywords and tokens[i + 1] == '('
                   and (i == 0 or tokens[i - 1] not in ('.', 'function'))})


def singleton_binding_gaps(rows):
    owners = {
        'Director': ('game/server/terror/Director.cpp', 'CDirector'),
        'NavMesh': ('game/server/terror/terror_nav_mesh.cpp', 'TerrorNavMesh'),
        **{name: ('game/server/vscript_server.cpp', cls) for name, cls in {
            'Entities': 'CScriptEntityIterator', 'NetProps': 'CTerrorScriptNetProps',
            'Convars': 'CTerrorScriptConvars', 'EntityOutputs': 'CTerrorScriptEntityOutputs',
            'ResponseCriteria': 'CTerrorScriptResponseCriteria'}.items()}}
    gaps = []
    for owner, (filename, cls) in owners.items():
        text = (ROOT / filename).read_text(encoding='latin1')
        descriptor = re.search(r'BEGIN_(?:ENT_)?SCRIPTDESC[^\n]*\(\s*' + cls +
                               r'\s*[,)](.*?)END_SCRIPTDESC', text, re.S)
        if not descriptor:
            raise ValueError(f'Script descriptor not found: {cls}')
        body = descriptor.group(1)
        names = set(re.findall(r'DEFINE_SCRIPTFUNC\(\s*(\w+)', body))
        names.update(re.findall(r'DEFINE_SCRIPTFUNC_NAMED\(\s*\w+\s*,\s*"([^"]+)"', body))
        for row in rows:
            for method in sorted(set(row['singleton_calls'].get(owner, [])) - names):
                gaps.append({'script': row['file'], 'official_packed': row['official_packed'],
                             'owner': owner, 'method': method})
    return gaps


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--retail', type=Path, default=Path(
        'C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2'))
    parser.add_argument('--output', type=Path,
                        default=ROOT / 'porting/logs/l4d2_script_corpus.json')
    parser.add_argument('--include-loose', action='store_true',
                        help='Explicitly include local mods; default audits official packed scripts only.')
    args = parser.parse_args()
    if not (args.retail / 'left4dead2/pak01_dir.vpk').exists():
        parser.error('L4D2 base VPK not found; specify --retail')
    spec = importlib.util.spec_from_file_location(
        'script_ice', ROOT / 'porting/tests/audit_nuc_director.py')
    ice = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ice)
    effective, packed, origins = {}, {}, {}
    for layer in LAYERS:
        directory = args.retail / layer
        # Mounted retail packs precede loose files, as in playable gameinfo.txt.
        loose = read_loose(directory) if args.include_loose else {}
        archive = read_pack(directory / 'pak01_dir.vpk')
        packed.update(archive)
        for name, payload in (loose | archive).items():
            effective[name] = payload
            origins[name] = f'{layer}/' + ('pak01_dir.vpk' if name in archive else 'loose')
    playable = ROOT.parent / 'game/left4dead3'
    deployed = read_pack(playable / 'pak01_dir.vpk') | read_loose(playable)
    staged = read_loose(ROOT / 'runtime/left4dead3')
    # Local addon scripts are not part of the official Valve API/corpus audit.
    available = effective | {k: v for k, v in deployed.items()
                             if args.include_loose or k in effective}
    rows, missing = [], []
    for name, payload in sorted(available.items()):
        raw = (ice.decode(payload) if name.endswith('.nuc') else payload).rstrip(b'\0')
        try:
            text = raw.decode('utf-8-sig')
            encoding = 'utf-8'
        except UnicodeDecodeError:
            text = raw.decode('cp1252')
            encoding = 'cp1252'
        includes, calls, methods = dependencies(text)
        for include in includes:
            literal = include['literal']
            if literal is None:
                include['status'] = 'dynamic_requires_runtime'
                continue
            target = literal.replace('\\', '/').lower()
            if not target.startswith(PREFIX):
                target = PREFIX + target
            if target.endswith('.nut'):
                candidates = (target, target[:-4] + '.nuc')
            elif target.endswith('.nuc'):
                candidates = (target,)
            else:
                candidates = (target + '.nut', target + '.nuc')
            include['resolved'] = next((p for p in candidates if p in available), None)
            include['status'] = 'present' if include['resolved'] else 'missing'
            if not include['resolved']:
                missing.append({'script': name, **include})
        rows.append({'file': name, 'origin': origins.get(name, 'playable-only'),
                     'official_packed': name in packed,
                     'sha256': hashlib.sha256(payload).hexdigest(),
                     'decoded_sha256': hashlib.sha256(raw).hexdigest(),
                     'encoding': encoding, 'embedded_nul': b'\0' in raw,
                     'lines': len(text.splitlines()),
                     'playable_identical': deployed.get(name) == payload,
                     'staging_identical': staged.get(name) == payload,
                     'includes': includes, 'singleton_calls': calls,
                     'method_name_candidates': methods,
                     'execution': 'not_verified'})
    report = {
        'scope': 'Official packed scripts by default; VPK CRCs checked before decoding.',
        'include_loose_mods': args.include_loose,
        'limitations': ['No scripts executed; syntax and runtime behavior not established.',
                        'Literal dependency scan does not evaluate conditional branches.',
                        'Dynamic filenames and entity methods require runtime validation.',
                        'Loose retail files are not assumed to be official Valve content.'],
        'official_packed_count': len(packed), 'effective_count': len(rows),
        'loose_only_count': len(effective.keys() - packed.keys()),
        'official_playable_mismatches': sorted(k for k, v in packed.items()
                                              if deployed.get(k) != v),
        'official_staging_mismatches': sorted(k for k, v in packed.items()
                                            if staged.get(k) != v),
        'missing_literal_includes': missing, 'scripts': rows}
    report['singleton_binding_name_gaps'] = singleton_binding_gaps(rows)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    print(json.dumps({k: v for k, v in report.items() if k != 'scripts'}, indent=2))
    print(f'Report: {args.output}')


if __name__ == '__main__':
    main()
