"""Read public Steam Workshop metadata/VPK scripts without installing or running mods.

Catalog entries, archives with scripts, static findings and runtime verification
are separate counts. A Scripts tag or a binding name match proves no compatibility.
"""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import time
import urllib.error
import urllib.parse
import urllib.request

from audit_l4d2_script_corpus import read_pack, dependencies
from audit_l4d2_vscript_document import source_binding_candidates

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'porting/references/workshop'
AGENT = 'L4D3-CompatibilityAudit/1.0'


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix(path.suffix + '.tmp')
    temp.write_text(json.dumps(data, ensure_ascii=True, indent=2) + '\n', encoding='utf8')
    temp.replace(path)


def catalog_data(html):
    match = re.search(r'<script[^>]*id="valve-ssr-data"[^>]*>(.*?)</script>', html, re.S)
    if not match:
        raise ValueError('Steam SSR metadata missing; no guessed item IDs')
    page = json.loads(match[1])
    queries = json.loads(page['renderContext']['queryData'])['queries']
    loader = [json.loads(x) for x in page['loaderData'] if isinstance(x, str) and x.startswith('{')]
    query = next(x['serverQuery'] for x in loader if 'serverQuery' in x)
    if query['appid'] != 550 or query['required_tags'] != ['Scripts']:
        raise ValueError('Steam ignored the requested app/tag filter')
    data = next(x['state']['data'] for x in queries
                if isinstance(x['state'].get('data'), dict)
                and 'results' in x['state']['data'] and 'total_count' in x['state']['data'])
    if data.get('eresult') != 1:
        raise ValueError('Steam catalog returned an unsuccessful result')
    return data, query


def request(url, limit):
    parsed = urllib.parse.urlsplit(url)
    if parsed.scheme != 'https' or parsed.hostname not in ('steamcommunity.com', 'cdn.steamusercontent.com'):
        raise ValueError('Only public Steam HTTPS URLs are allowed')
    with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': AGENT}), timeout=25) as response:
        final = urllib.parse.urlsplit(response.url)
        if final.scheme != 'https' or final.hostname not in ('steamcommunity.com', 'cdn.steamusercontent.com'):
            raise ValueError('Unexpected download redirect')
        payload = response.read(limit + 1)
        if len(payload) > limit:
            raise ValueError('Response exceeds the requested size limit')
        return payload


def collect(target, delay):
    path = OUT / 'catalog.json'
    result = json.loads(path.read_text()) if path.exists() else {
        'scope': 'Public app550 Scripts-tag candidates, not confirmed VScript mods',
        'items': {}, 'pages': [], 'next_page': 1, 'runtime_verified': 0}
    while len(result['items']) < target:
        number = result['next_page']
        url = 'https://steamcommunity.com/workshop/browse/?' + urllib.parse.urlencode({
            'appid': 550, 'requiredtags[]': 'Scripts', 'browsesort': 'mostrecent',
            'actualsort': 'mostrecent', 'numperpage': 30, 'p': number, 'l': 'english'})
        cache = OUT / 'catalog_pages' / f'{number:04d}.json'
        try:
            if cache.exists():
                stored = json.loads(cache.read_text()); data, query = stored['data'], stored['query']
            else:
                data, query = catalog_data(request(url, 4 * 1024 * 1024).decode('utf8'))
                if data['current_page'] != number:
                    raise ValueError('Steam returned a different page')
                save(cache, {'url': url, 'data': data, 'query': query})
            if not data['results']:
                result['stop_reason'] = 'catalog_exhausted'; break
            for item in data['results']:
                if item.get('consumer_appid') == 550 and item.get('file_type') == 0:
                    result['items'][item['publishedfileid']] = item
            result['pages'].append(number); result['next_page'] = number + 1
            result['steam_tag_total'] = data['total_count']
            result['catalog_count'] = len(result['items'])
            result.pop('stop_reason', None); save(path, result)
            print(f"CATALOG page={number} unique_candidates={len(result['items'])}", flush=True)
            if number >= data['total_pages']:
                result['stop_reason'] = 'catalog_exhausted'; break
            time.sleep(delay)
        except (urllib.error.HTTPError, urllib.error.URLError, ValueError, KeyError) as error:
            result['stop_reason'] = str(error)
            if isinstance(error, urllib.error.HTTPError):
                result['retry_after'] = error.headers.get('Retry-After')
            # Stop on throttling/errors. A later explicit invocation can resume.
            print('CATALOG stopped:', error, flush=True); break
    save(path, result)


def download(max_items, max_file, max_total, delay):
    result = json.loads((OUT / 'catalog.json').read_text())
    logpath = OUT / 'downloads.json'
    log = json.loads(logpath.read_text()) if logpath.exists() else {'items': {}, 'runtime_verified': 0}
    transferred = count = 0
    for ident, item in result['items'].items():
        if ident in log['items']:
            continue
        size = int(item.get('file_size', 0))
        if not 0 < size <= max_file or not item.get('file_url'):
            continue
        if count >= max_items or transferred + size > max_total:
            break
        try:
            data = request(item['file_url'], max_file)
            if len(data) != size or data[:4] != b'4\x12\xaaU':
                raise ValueError('VPK signature or declared size mismatch')
            file = OUT / 'vpks' / f'{ident}.vpk'
            file.parent.mkdir(parents=True, exist_ok=True); file.write_bytes(data)
            scripts = read_pack(file)  # CRC and length verified for every script.
            row = {'status': 'downloaded_scripts_crc_checked', 'bytes': size,
                   'sha256': hashlib.sha256(data).hexdigest(), 'scripts': len(scripts),
                   'runtime_compatibility': 'not_verified'}
            transferred += size; count += 1
            log['items'][ident] = row; save(logpath, log)
            print(f"VPK id={ident} scripts={len(scripts)} downloaded={count}", flush=True)
            time.sleep(delay)
        except (urllib.error.HTTPError, urllib.error.URLError) as error:
            log['stop_reason'] = str(error); save(logpath, log)
            print('DOWNLOAD stopped:', error, flush=True); break
        except (ValueError, OSError) as error:
            log['items'][ident] = {'status': 'archive_error', 'error': str(error)}
            save(logpath, log)
    print(f'Downloaded this invocation: {count} archives, {transferred} bytes', flush=True)


def audit(paths, output):
    bindings = source_binding_candidates()
    spec = importlib.util.spec_from_file_location('script_ice', ROOT / 'porting/tests/audit_nuc_director.py')
    ice = importlib.util.module_from_spec(spec); spec.loader.exec_module(ice)
    result = {'scope': 'Read-only static VPK script inventory; no scripts executed',
              'limitations': ['Binding candidates are not class-resolved or behavior verified.',
                              'Dynamic includes, netprop validity, callback timing and mod conflicts require runtime tests.'],
              'archives': [], 'runtime_verified': 0}
    for path in paths:
        with path.open('rb') as stream:
            digest = hashlib.file_digest(stream, 'sha256').hexdigest()
        record = {'path': str(path), 'workshop_id': path.stem if path.stem.isdigit() else None,
                  'sha256': digest, 'scripts': [],
                  'runtime_compatibility': 'not_verified'}
        try:
            scripts = read_pack(path)
            for name, data in scripts.items():
                raw = (ice.decode(data) if name.endswith('.nuc') else data).rstrip(b'\0')
                try: text = raw.decode('utf-8-sig')
                except UnicodeDecodeError: text = raw.decode('cp1252', errors='replace')
                includes, calls, methods = dependencies(text)
                for include in includes:
                    target = include['literal']
                    include['present_in_archive'] = target is not None and any(
                        'scripts/vscripts/' + target.lower() + suffix in scripts
                        for suffix in ('', '.nut', '.nuc'))
                record['scripts'].append({'file': name, 'bytes': len(data),
                    'sha256': hashlib.sha256(data).hexdigest(), 'includes': includes,
                    'singleton_calls': calls, 'method_name_candidates': {
                        method: bindings.get(method, []) for method in methods}})
            record['status'] = 'scripts_crc_checked' if scripts else 'no_vscript_files'
        except (ValueError, OSError, IndexError, UnicodeError) as error:
            record['status'] = 'archive_error'; record['error'] = str(error)
        result['archives'].append(record)
    result['archive_count'] = len(result['archives'])
    result['archives_with_scripts'] = sum(bool(x['scripts']) for x in result['archives'])
    result['script_count'] = sum(len(x['scripts']) for x in result['archives'])
    save(output, result)
    print({k: result[k] for k in ('archive_count', 'archives_with_scripts', 'script_count', 'runtime_verified')})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['catalog', 'download', 'audit'])
    parser.add_argument('--target', type=int, default=5001)
    parser.add_argument('--delay', type=float, default=1.5)
    parser.add_argument('--max-items', type=int, default=100)
    parser.add_argument('--max-file', type=int, default=2 * 1024 * 1024)
    parser.add_argument('--max-total', type=int, default=256 * 1024 * 1024)
    parser.add_argument('--directory', type=Path, action='append')
    parser.add_argument('--output', type=Path, default=ROOT / 'porting/logs/workshop_vscript_inventory.json')
    args = parser.parse_args()
    if args.action == 'catalog': collect(args.target, max(1.5, args.delay))
    elif args.action == 'download': download(args.max_items, args.max_file, args.max_total, max(1.5, args.delay))
    else:
        paths = [p for directory in args.directory or [OUT / 'vpks'] for p in sorted(directory.glob('*.vpk'))]
        audit(paths, args.output)
