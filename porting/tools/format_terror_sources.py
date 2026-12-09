"""Format Terror-owned C++ only, refusing any non-whitespace token changes.

Default is a read-only audit. --apply writes after checking literals, operators,
comment contents and preprocessor token spelling. It never builds or edits original CS
sources. Original bytes are retained in a content-addressed local backup.
"""
import argparse
import bisect
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
STYLE = {
    'BasedOnStyle': 'Microsoft',
    'UseTab': 'ForIndentation',
    'IndentWidth': 4,
    'TabWidth': 4,
    'ColumnLimit': 110,
    'BreakBeforeBraces': 'Allman',
    'AllowShortFunctionsOnASingleLine': 'Empty',
    'AllowShortIfStatementsOnASingleLine': 'Never',
    'AllowShortLoopsOnASingleLine': False,
    'AllowShortBlocksOnASingleLine': 'Never',
    'AllowShortCaseLabelsOnASingleLine': False,
    'SortIncludes': False,
    'SortUsingDeclarations': False,
    'ReflowComments': False,
    'FixNamespaceComments': False,
    'IncludeBlocks': 'Preserve',
    'PointerAlignment': 'Right',
    'SpaceBeforeParens': 'ControlStatements',
    'SpacesInParentheses': True,
    'BreakStringLiterals': False,
    'MaxEmptyLinesToKeep': 2,
    'NamespaceIndentation': 'None',
    # Source's X-macro catalogs and matchmaking accumulator are statements,
    # not function calls to pack onto an ever-changing shared line.
    'StatementMacros': ['M', 'AVERAGE_MATCH_FIELD'],
}
OWNED_ROOTS = [ROOT / 'game' / side / 'terror' for side in ('client', 'server', 'shared')]
OWNED_ROOTS += [ROOT / 'matchmaking/terror']
PUBLIC_HEADERS = [ROOT / 'public/terror_advanced_options.h', ROOT / 'public/terror_server_rules.h']
# Tokenize literals/comments before punctuation, including raw strings. Preserve
# comment wording too: formatter cannot reword decompilation notes/contracts.
TOKEN = re.compile(
    r'R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"'
    r'|(?:u8|u|U|L)?"(?:\\.|[^"\\])*"'
    r"|(?:u8|u|U|L)?'(?:\\.|[^'\\])*'"
    r'|//[^\r\n]*|/\*.*?\*/|[A-Za-z_][A-Za-z_0-9]*'
    r'|(?:\d+(?:\.\d*)?|\.\d+)(?:[eEpP][+-]?\d+)?[A-Za-z_0-9]*'
    r'|>>=|<<=|->\*|\.\.\.|::|->|\+\+|--|&&|\|\||==|!=|<=|>=|<<|>>|\+=|-=|\*=|/=|%=|&=|\|=|\^=|##|[^\s]',
    re.S,
)


def token_signature(text):
    text = text.replace('\r\n', '\n')
    # Escaped newlines are physical formatting, not preprocessing tokens.
    text = re.sub(r'\\\r?\n', '', text)
    tokens = []
    for match in TOKEN.finditer(text):
        value = match.group()
        if value.startswith(('//', '/*')):
            # Comment indentation/trailing spaces are formatting too; retain
            # every word and punctuation mark, including copyright notices.
            value = re.sub(r'\s+', ' ', value).rstrip()
        tokens.append(value)
    return tokens


def separate_definitions(text):
    """Keep a blank line between adjacent inline method definitions.

    clang-format 12 predates SeparateDefinitionBlocks. This is whitespace only
    and its result still goes through the same token/preprocessor checks.
    """
    protected = [(m.start(), m.end()) for m in TOKEN.finditer(text)
                 if m.group().startswith(('R"', '"', "'", '//', '/*', 'L"', 'u"', 'U"', 'u8"'))]
    starts = [span[0] for span in protected]

    def insert(match):
        index = bisect.bisect_right(starts, match.start()) - 1
        if index >= 0 and match.start() < protected[index][1]:
            return match.group()
        return match.group() + '\n'

    return re.sub(
        r'(^[ \t]*}\n)(?=[ \t]*(?:(?:virtual|static|inline|const|explicit)\s+)*'
        r'(?:[\w:<>&*]+[ \t]+)+[*&]*[\w:~]+[ \t]*\()',
        insert, text, flags=re.M,
    )


def directives(text):
    """A physical newline must not move tokens into/out of a #define body."""
    text = re.sub(r'\\\r?\n', '', text.replace('\r\n', '\n'))
    return [token_signature(line) for line in text.splitlines() if line.lstrip().startswith('#')]


def decode(raw):
    if raw.startswith(b'\xef\xbb\xbf'):
        return raw.decode('utf-8-sig'), 'utf-8-sig'
    try:
        return raw.decode('utf-8'), 'utf-8'
    except UnicodeDecodeError:
        return raw.decode('cp1252'), 'cp1252'


def inspect_file(path, formatter, apply):
    original = path.read_bytes()
    text, encoding = decode(original)
    before = token_signature(text)
    result = subprocess.run(
        [formatter, '--style=' + json.dumps(STYLE), '--assume-filename=' + str(path)],
        input=text.encode('utf-8'), capture_output=True,
    )
    row = {'path': path.relative_to(ROOT).as_posix(), 'bytes': len(original),
           'lines': len(text.splitlines()), 'long_lines_before': sum(len(s) > 160 for s in text.splitlines())}
    if result.returncode:
        row.update(status='formatter_error', detail=result.stderr.decode('utf-8', errors='replace')[:1000])
        return row
    formatted = separate_definitions(result.stdout.decode('utf-8').replace('\r\n', '\n'))
    after = token_signature(formatted)
    if before != after:
        # Preserve the old Source spelling of nested template closers (> >).
        # Do not accept the formatter's C++11 rewrite to a different >> token.
        legacy_style = dict(STYLE, Standard='Cpp03')
        legacy = subprocess.run(
            [formatter, '--style=' + json.dumps(legacy_style), '--assume-filename=' + str(path)],
            input=text.encode('utf-8'), capture_output=True,
        )
        if not legacy.returncode:
            candidate = separate_definitions(legacy.stdout.decode('utf-8').replace('\r\n', '\n'))
            if before == token_signature(candidate):
                formatted, after = candidate, before
    if before != after or directives(text) != directives(formatted):
        row.update(status='rejected_token_change', tokens_before=len(before), tokens_after=len(after))
        return row
    newline = '\r\n' if b'\r\n' in original else '\n'
    output = formatted.replace('\n', newline).encode(encoding)
    row.update(tokens=len(before), long_lines_after=sum(len(s) > 160 for s in formatted.splitlines()),
               semantic_tokens='identical')
    if output == original:
        row['status'] = 'unchanged'
        return row
    row['status'] = 'formatted' if apply else 'needs_format'
    if apply:
        # Do not overwrite a human/another task's edits made during formatting.
        if path.read_bytes() != original:
            row['status'] = 'concurrent_edit_skipped'
            return row
        digest = hashlib.sha256(original).hexdigest()
        backup = ROOT / 'porting/style_backup' / (digest + '.bin')
        backup.parent.mkdir(parents=True, exist_ok=True)
        if not backup.exists():
            backup.write_bytes(original)
        row['original_sha256'] = digest
        path.write_bytes(output)
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    formatter = shutil.which('clang-format') or 'C:/Program Files/LLVM/bin/clang-format.exe'
    version = subprocess.check_output([formatter, '--version'], text=True).strip()
    files = sorted({p for owned in OWNED_ROOTS for p in owned.rglob('*')
                    if p.suffix.lower() in ('.cpp', '.h') and p.is_file()} | set(PUBLIC_HEADERS))
    report = {'scope': [p.relative_to(ROOT).as_posix() for p in OWNED_ROOTS],
              'formatter': version, 'apply': args.apply, 'compiled': False, 'files': []}
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futures = {pool.submit(inspect_file, p, formatter, args.apply): p for p in files}
        for number, future in enumerate(as_completed(futures), 1):
            try:
                report['files'].append(future.result())
            except Exception as error:
                report['files'].append({'path': futures[future].relative_to(ROOT).as_posix(),
                                        'status': 'error', 'detail': str(error)})
            if number % 100 == 0:
                print(f'Checked {number}/{len(files)} files', flush=True)
    report['files'].sort(key=lambda row: row['path'])
    report['summary'] = {status: sum(row['status'] == status for row in report['files'])
                         for status in sorted({row['status'] for row in report['files']})}
    destination = ROOT / 'porting/terror_style_validation.json'
    if destination.exists():
        previous = json.loads(destination.read_text(encoding='utf-8'))
        originals = {row['path']: row.get('original_sha256') for row in previous.get('files', [])}
        for row in report['files']:
            if originals.get(row['path']):
                row['original_sha256'] = originals[row['path']]
    destination.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps(report['summary']))
    return int(any(row['status'] in ('needs_format', 'formatter_error', 'error', 'rejected_token_change', 'concurrent_edit_skipped')
                   for row in report['files']))


if __name__ == '__main__':
    raise SystemExit(main())
