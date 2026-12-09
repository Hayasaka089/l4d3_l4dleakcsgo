"""Resume a public Workshop VPK script audit using HTTP byte ranges.

Never installs or executes addons. Verifies each script's VPK length/CRC and
retains its bytes, metadata and static API inventory. Runtime status stays pending.
"""
import argparse
import concurrent.futures
import hashlib
import importlib.util
import json
import struct
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib

from audit_workshop_vscript import ROOT, OUT, AGENT, save
from audit_l4d2_script_corpus import dependencies
from audit_l4d2_vscript_document import source_binding_candidates

STOP = threading.Event()


def retryable_record(row):
    if row.get('status') != 'audit_error':
        return False
    if row.get('retryable'):
        return True
    # Recognize transient failures retained by the earlier auditor version.
    text = row.get('error', '').lower()
    return any(term in text for term in (
        'getaddrinfo failed', 'timed out', 'temporary failure',
        'remote end closed connection', 'connection reset',
        'http error 429', 'http error 500', 'http error 502',
        'http error 503', 'http error 504', 'batch stopped after steam',
        'surrogates not allowed'))


def needs_audit(item, previous):
    if previous is None or retryable_record(previous):
        return True
    return (item.get('file_url') != previous.get('file_url')
            or str(item.get('file_size')) != str(previous.get('file_size'))
            or item.get('hcontent_file') != previous.get('hcontent_file'))


def adjust_summary(summary, row, sign):
    summary['archives_examined'] += sign
    summary['archives_with_scripts'] += sign * (row['status'] == 'scripts_crc_checked')
    summary['script_count'] += sign * len(row['scripts'])
    summary['errors'] += sign * (row['status'] == 'audit_error')
    summary['bytes_transferred'] += sign * row.get('bytes_transferred', 0)


class RemoteVPK:
    def __init__(self, url, size):
        parsed = urllib.parse.urlsplit(url)
        if parsed.scheme != 'https' or parsed.hostname != 'cdn.steamusercontent.com':
            raise ValueError('Not a public Steam CDN URL')
        self.url, self.size, self.transferred = url, size, 0
        self.initial = self.fetch(0, min(size, 65536))

    def fetch(self, start, length):
        if STOP.is_set():
            raise InterruptedError('Batch stopped after Steam network failure/throttling')
        if length == 0:
            return b''
        if start < 0 or length < 0 or length > 32 * 1024 * 1024 or start + length > self.size:
            raise ValueError('VPK range outside declared file or audit size limit')
        req = urllib.request.Request(self.url, headers={
            'User-Agent': AGENT, 'Range': f'bytes={start}-{start + length - 1}'})
        with urllib.request.urlopen(req, timeout=25) as response:
            final = urllib.parse.urlsplit(response.url)
            if final.scheme != 'https' or final.hostname != 'cdn.steamusercontent.com':
                raise ValueError('Unexpected range redirect')
            expected = f'bytes {start}-{start + length - 1}/{self.size}'
            if response.status != 206 or response.headers.get('Content-Range') != expected:
                raise ValueError('Steam did not honor the exact byte range')
            data = response.read(length + 1)
            if len(data) != length:
                raise ValueError('Truncated or oversized range response')
            self.transferred += length
        time.sleep(0.5)
        return data

    def read(self, start, length):
        if start + length <= len(self.initial):
            return self.initial[start:start + length]
        return self.fetch(start, length)

    def scripts(self):
        magic, version, size = struct.unpack('<III', self.read(0, 12))
        if magic != 0x55aa1234 or version not in (1, 2):
            raise ValueError('Not a supported VPK')
        header = 12 if version == 1 else 28
        tree = self.read(header, size)
        at = 0

        def string():
            nonlocal at
            end = tree.index(0, at)
            value = tree[at:end].decode('utf8', errors='surrogateescape')
            at = end + 1
            return value

        result = {}
        while True:
            extension = string()
            if not extension: break
            while True:
                folder = string()
                if not folder: break
                while True:
                    name = string()
                    if not name: break
                    crc, preload, archive, offset, length, marker = struct.unpack_from('<IHHIIH', tree, at)
                    at += 18
                    if marker != 0xffff or at + preload > len(tree):
                        raise ValueError('Malformed VPK directory entry')
                    key = f'{folder}/{name}.{extension}'.lower()
                    if extension.lower() in ('nut', 'nuc') and key.startswith('scripts/vscripts/'):
                        if key in result:
                            raise ValueError('Duplicate normalized script filename')
                        if length and archive != 0x7fff:
                            raise ValueError('Script needs an external VPK archive segment')
                        payload = tree[at:at + preload] + self.read(header + size + offset, length)
                        if zlib.crc32(payload) != crc or len(payload) != preload + length:
                            raise ValueError('Script CRC/length mismatch')
                        result[key] = payload
                    at += preload
        return result


def inspect(item, bindings, ice):
    ident = item['publishedfileid']
    if not ident.isdigit():
        raise ValueError('Invalid Workshop ID')
    report = {'workshop_id': ident, 'title': item.get('title'), 'file_url': item.get('file_url'),
              'file_size': item.get('file_size'), 'hcontent_file': item.get('hcontent_file'),
              'time_updated': item.get('time_updated'), 'scripts': [],
              'runtime_compatibility': 'not_verified'}
    remote = None
    try:
        remote = RemoteVPK(item['file_url'], int(item['file_size']))
        scripts = remote.scripts()
        for name, payload in scripts.items():
            digest = hashlib.sha256(payload).hexdigest()
            # Store by hash, never interpret an untrusted VPK name as a disk path.
            file = OUT / 'script_blobs' / (digest + '.bin')
            file.parent.mkdir(parents=True, exist_ok=True)
            if not file.exists(): file.write_bytes(payload)
            raw = (ice.decode(payload) if name.endswith('.nuc') else payload).rstrip(b'\0')
            try: text = raw.decode('utf-8-sig')
            except UnicodeDecodeError: text = raw.decode('cp1252', errors='replace')
            includes, calls, methods = dependencies(text)
            report['scripts'].append({'file': name, 'bytes': len(payload), 'sha256': digest,
                'decoded_sha256': hashlib.sha256(raw).hexdigest(), 'includes': includes,
                'singleton_calls': calls,
                'methods_without_binding_name_candidate': sorted(set(methods) - bindings),
                'method_names': methods})
        report['status'] = 'scripts_crc_checked' if scripts else 'no_vscript_files'
        if len(remote.initial) == remote.size:
            report['full_archive_sha256'] = hashlib.sha256(remote.initial).hexdigest()
        report['script_content_identity'] = hashlib.sha256(''.join(
            key + ':' + hashlib.sha256(value).hexdigest() for key, value in sorted(scripts.items()))
            .encode('utf8', errors='surrogateescape')).hexdigest()
    except (ValueError, OSError, KeyError, IndexError, struct.error, UnicodeError) as error:
        report['status'] = 'audit_error'; report['error'] = str(error)
        transient_http = isinstance(error, urllib.error.HTTPError) and error.code in (429, 500, 502, 503, 504)
        transient_network = (isinstance(error, (urllib.error.URLError, TimeoutError, ConnectionError))
                             and not isinstance(error, urllib.error.HTTPError))
        if transient_http or transient_network:
            report['retryable'] = True
            report['network_failure'] = True
            # A single slow CDN object is not proof of a whole-network outage.
            # Throttling/DNS failures stop immediately; repeated timeouts are
            # bounded by the coordinator's consecutive failure threshold.
            dns_failure = 'getaddrinfo failed' in str(error).lower() or 'temporary failure in name resolution' in str(error).lower()
            if transient_http or dns_failure:
                STOP.set()
            if isinstance(error, urllib.error.HTTPError):
                report['retry_after'] = error.headers.get('Retry-After')
    report['bytes_transferred'] = remote.transferred if remote else 0
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--max-items', type=int, default=5001)
    parser.add_argument('--workers', type=int, choices=(1, 2, 3), default=3)
    args = parser.parse_args()
    catalog = json.loads((OUT / 'catalog.json').read_text())
    directory = OUT / 'range_audits'
    directory.mkdir(parents=True, exist_ok=True)
    prior = {path.stem: json.loads(path.read_text()) for path in directory.glob('*.json')}
    todo = [item for ident, item in catalog['items'].items()
            if item.get('file_url') and needs_audit(item, prior.get(ident))][:args.max_items]
    bindings = set(source_binding_candidates())
    spec = importlib.util.spec_from_file_location('script_ice', ROOT / 'porting/tests/audit_nuc_director.py')
    ice = importlib.util.module_from_spec(spec); spec.loader.exec_module(ice)
    summary = {'catalog_candidates': len(catalog['items']), 'archives_examined': 0,
               'archives_with_scripts': 0, 'script_count': 0, 'errors': 0,
               'bytes_transferred': 0, 'runtime_verified': 0,
               'scope': 'Static CRC-checked scripts only; no mod installed or executed'}
    for row in prior.values():
        adjust_summary(summary, row, 1)
    print(f'Resuming {len(todo)} pending/version-changed/retryable archives; previous IDs remain deduplicated.', flush=True)
    stop_announced = False
    consecutive_network_failures = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
        remaining = iter(todo)
        pending = {}
        for _ in range(args.workers):
            item = next(remaining, None)
            if item is not None:
                pending[pool.submit(inspect, item, bindings, ice)] = item['publishedfileid']
        while pending:
            future = next(concurrent.futures.as_completed(pending))
            pending.pop(future)
            if future.cancelled():
                continue
            row = future.result()
            consecutive_network_failures = (consecutive_network_failures + 1
                                            if row.get('network_failure') else 0)
            if consecutive_network_failures >= 8:
                STOP.set()
            ident = row['workshop_id']
            if ident in prior:
                previous = prior[ident]
                digest = hashlib.sha256(json.dumps(previous, sort_keys=True).encode('utf8')).hexdigest()
                save(OUT / 'range_audit_history' / ident / (digest + '.json'), previous)
                adjust_summary(summary, previous, -1)
            save(directory / (row['workshop_id'] + '.json'), row)
            prior[ident] = row
            adjust_summary(summary, row, 1)
            save(OUT / 'range_audit_summary.json', summary)
            print(f"RANGE examined={summary['archives_examined']} with_vscript={summary['archives_with_scripts']} scripts={summary['script_count']} errors={summary['errors']}", flush=True)
            if STOP.is_set():
                for task in pending: task.cancel()
                # Drain the already running workers so their successful reports
                # are retained as well; cancelled queued IDs remain pending.
                if not stop_announced:
                    print('Stopping after Steam network failure/throttling; retaining in-flight reports.', flush=True)
                    stop_announced = True
            else:
                item = next(remaining, None)
                if item is not None:
                    pending[pool.submit(inspect, item, bindings, ice)] = item['publishedfileid']
    save(OUT / 'range_audit_summary.json', summary)


if __name__ == '__main__':
    main()
