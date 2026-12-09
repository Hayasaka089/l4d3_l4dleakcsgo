"""Offline auditor checks. Does not download, install, compile or run game scripts."""
from pathlib import Path
import json
import sys
import tempfile
import urllib.error

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import audit_workshop_ranges as audit

ITEM = {'publishedfileid': '1', 'file_url': 'https://cdn.steamusercontent.com/test',
        'file_size': '10', 'hcontent_file': 'version-a'}


def check_exception(error, *, stop, retry):
    audit.STOP.clear()
    def fail(*args):
        raise error
    audit.RemoteVPK = fail
    row = audit.inspect(ITEM, set(), None)
    assert row['status'] == 'audit_error'
    assert audit.STOP.is_set() == stop
    assert bool(row.get('retryable')) == retry
    return row


original_remote = audit.RemoteVPK
original_inspect = audit.inspect
original_bindings = audit.source_binding_candidates
original_out = audit.OUT
original_argv = sys.argv[:]
try:
    check_exception(TimeoutError('The read operation timed out'), stop=False, retry=True)
    check_exception(urllib.error.URLError('[Errno 11001] getaddrinfo failed'), stop=True, retry=True)
    check_exception(urllib.error.HTTPError(ITEM['file_url'], 429, 'Too Many Requests', {}, None), stop=True, retry=True)
    check_exception(ValueError('Script CRC/length mismatch'), stop=False, retry=False)
    assert not audit.needs_audit(ITEM, dict(ITEM, status='no_vscript_files'))
    assert audit.needs_audit(dict(ITEM, hcontent_file='version-b'), dict(ITEM, status='no_vscript_files'))

    with tempfile.TemporaryDirectory() as directory:
        audit.OUT = Path(directory)
        audit.save(audit.OUT / 'catalog.json', {
            'items': {str(i): dict(ITEM, publishedfileid=str(i)) for i in range(20)}})
        audit.source_binding_candidates = lambda: {}
        def timeout(item, bindings, ice):
            return dict(item, workshop_id=item['publishedfileid'], status='audit_error',
                        scripts=[], error='timed out', retryable=True,
                        network_failure=True, bytes_transferred=0)
        audit.inspect = timeout
        audit.STOP.clear()
        sys.argv = ['offline-test', '--workers', '1', '--max-items', '20']
        audit.main()
        summary = json.loads((audit.OUT / 'range_audit_summary.json').read_text())
        assert audit.STOP.is_set()
        assert 8 <= summary['archives_examined'] < 20
        assert summary['errors'] == summary['archives_examined']

        def success(item, bindings, ice):
            return dict(item, workshop_id=item['publishedfileid'], status='scripts_crc_checked',
                        scripts=[{'file': 'scripts/vscripts/example.nut'}], bytes_transferred=10)
        audit.inspect = success
        audit.STOP.clear()
        audit.main()
        summary = json.loads((audit.OUT / 'range_audit_summary.json').read_text())
        assert summary['archives_examined'] == summary['archives_with_scripts'] == 20
        assert summary['script_count'] == 20 and summary['errors'] == 0
        assert len(list((audit.OUT / 'range_audits').glob('*.json'))) == 20
        assert list((audit.OUT / 'range_audit_history' / '0').glob('*.json'))
finally:
    audit.RemoteVPK = original_remote
    audit.inspect = original_inspect
    audit.source_binding_candidates = original_bindings
    audit.OUT = original_out
    sys.argv = original_argv
    audit.STOP.clear()

print('PASS: isolated timeout, DNS/throttling stop, repeated-failure bound, version change, history and deduplicated resume; offline auditor only.')
