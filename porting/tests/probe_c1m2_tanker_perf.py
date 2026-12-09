"""Measure real c1m2 frame costs in an owned, isolated listen server.

Use a separate runtime with the same installed binaries/content. No changes
to the installed game or any other process. VProf measures CPU scopes; it
does not establish GPU execution time. Position/angle are controlled inputs.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time
from collections import Counter
from pathlib import Path

import probe_terror_gameplay as h


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game-root', required=True, type=Path)
    ap.add_argument('--seconds', type=float, default=5)
    ap.add_argument('--resolution', nargs=2, default=['1280', '720'])
    args = ap.parse_args()
    root = args.game_root.resolve()
    h.require_exclusive_game_session(root, isolated_concurrent=True)
    if (h.ROOT / 'porting').resolve() not in root.parents:
        raise RuntimeError('Use a separate porting runtime, never the installed game')
    tag = 'tanker_perf_' + secrets.token_hex(6)
    out = h.OUT / tag
    out.mkdir(parents=True)
    game = root / 'left4dead3'
    h.LOG = game / (tag + '.log')
    ports, held = h.reserve_ports()
    password = secrets.token_hex(24)
    command = [str(root/'left4dead3.exe'), '-game', str(game), '-allowmultiple',
               '-novid', '-windowed', '-w', args.resolution[0], '-h', args.resolution[1],
               '-console', '-condebug', '-port', str(ports[0]), '+clientport', str(ports[1]),
               '-netconport', str(ports[2]), '-netconpassword', password,
               '+con_logfile', h.LOG.name, '+sv_lan', '1', '+mp_gamemode', 'coop',
               '+developer', '1', '+map', 'c1m2_streets']
    report = {'runtime': str(root), 'samples': {}, 'errors': [], 'binary_sha256': {}}
    for name in ('client.dll', 'server.dll'):
        report['binary_sha256'][name] = hashlib.sha256((game/'bin/x64'/name).read_bytes()).hexdigest()
    report['binary_sha256']['datacache.dll'] = hashlib.sha256((root/'bin/x64/datacache.dll').read_bytes()).hexdigest()
    conn = proc = None

    def send(s):
        h.require_owned_listener(proc, ports[2])
        conn.send(s)

    def offset():
        return h.LOG.stat().st_size if h.LOG.exists() else 0

    def expect(pattern, start, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Owned game exited: ' + str(proc.returncode))
            m = re.search(pattern, h.read_since(start), re.M)
            if m:
                return m
            time.sleep(.2)
        raise RuntimeError('Missing evidence: ' + pattern)

    def sample(label, position, yaw, extra=''):
        send('setpos_exact ' + position + '; setang_exact 0 ' + str(yaw) + ' 0; gameui_hide; hideconsole')
        if extra:
            send(extra)
        time.sleep(2)
        start = offset()
        send('getpos_exact')
        match = expect(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact ([\d.-]+) ([\d.-]+) ([\d.-]+)', start, 20)
        state = h.read_since(start)
        if any(abs(float(actual)-float(wanted)) > 80 for actual, wanted in zip(match.groups()[:3], position.split())):
            send('setpos_exact ' + position + '; setang_exact 0 ' + str(yaw) + ' 0')
            time.sleep(.3)
            start = offset()
            send('getpos_exact')
            match = expect(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact ([\d.-]+) ([\d.-]+) ([\d.-]+)', start, 20)
            state = h.read_since(start)
            if any(abs(float(actual)-float(wanted)) > 80 for actual, wanted in zip(match.groups()[:3], position.split())):
                raise RuntimeError('Camera did not reach requested position: ' + match[0])
        start = offset()
        send('vprof_on')
        expect(r'^VProf enabled\.', start)
        time.sleep(1)
        start = offset()
        send('vprof_reset')
        expect(r'^VProf reset\.', start)
        time.sleep(.5)
        start = offset()
        time.sleep(args.seconds)
        send('vprof_generate_report')
        expect(r'\*+ END VPROF REPORT \*+', start, 25)
        send('vprof_generate_report_hierarchy')
        time.sleep(1)
        send('vprof_off')
        data = h.read_since(start)
        (out/(label+'.log')).write_text(state+'\n'+data, encoding='utf-8')
        frames = re.search(r'(\d+) frames sampled for ([\d.]+) seconds', data)
        timing = re.search(r'Average ([\d.]+) fps, ([\d.]+) ms per frame', data)
        report['samples'][label] = {'position_readback': state, 'frame_count': int(frames[1]) if frames else 0,
            'fps': float(timing[1]) if timing else None, 'ms_per_frame': float(timing[2]) if timing else None,
            'log': str(out/(label+'.log'))}
        print(label, report['samples'][label]['fps'], flush=True)

    def trace_opens():
        start = offset()
        send('fs_report_sync_opens 1')
        time.sleep(2)
        send('fs_report_sync_opens 0')
        time.sleep(.5)
        data = h.read_since(start)
        (out/'sync_opens.log').write_text(data, encoding='utf-8')
        report['sync_open_paths'] = Counter(re.findall(r'File::Open\( (.*?) \) on main thread', data)).most_common(40)
        print('sync opens', report['sync_open_paths'][:12], flush=True)

    try:
        for s in held:
            s.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(command, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
        if not h.wait_for_owned_listener(proc, ports[2], 90):
            raise RuntimeError('No owned console')
        conn = h.PersistentConsole(password, ports[2], proc)
        expect(r"Initializing Director's script", 0, 120)
        for _ in range(25):
            start = offset()
            send('script if(GetListenServerHost()!=null) printl("TANKER_READY "+GetListenServerHost().GetTeam())')
            try:
                expect(r'^TANKER_READY 2\s*$', start, 3)
                break
            except RuntimeError:
                if proc.poll() is not None:
                    raise
        else:
            raise RuntimeError('No living host team')
        # Wait for the client to finish loading and enter an actual camera,
        # not merely the server-side player allocation during signon.
        for _ in range(20):
            start = offset()
            send('getpos_exact')
            try:
                m = expect(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact', start, 6)
                if any(abs(float(v)) > 100 for v in m.groups()):
                    break
            except RuntimeError:
                if proc.poll() is not None:
                    raise
        else:
            raise RuntimeError('Client camera never initialized')
        send('sv_cheats 1; god; fps_max 300; engine_no_focus_sleep 0; gameui_hide; hideconsole')
        time.sleep(2)
        # Tanker origin from BSP: -6856 -896 384.664. Compare same approach
        # camera looking toward and away from the truck, then suppress draws
        # and AI separately. All changes confined to this disposable session.
        send('setpos_exact -6512 -1088 390; setang_exact 0 150 0')
        time.sleep(.3)
        trace_opens()
        sample('near_toward', '-6512 -1088 390', 150)
        sample('near_away', '-6512 -1088 390', 330)
        sample('approach', '-6100 -900 490', 180)
        sample('near_no_ai', '-6512 -1088 390', 150, 'director_stop; nb_stop 1')
        sample('near_no_render', '-6512 -1088 390', 150, 'mat_norendering 1')
        send('mat_norendering 0; nb_stop 0; director_start')
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        if proc is not None and proc.poll() is None:
            try:
                if conn:
                    send('quit')
                proc.wait(timeout=10)
            except Exception:
                proc.terminate()
                proc.wait(timeout=10)
        if conn:
            conn.close()
        (out/'report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print(out/'report.json', flush=True)
    return 1 if report['errors'] or not all(v['frame_count'] for v in report['samples'].values()) else 0


if __name__ == '__main__':
    raise SystemExit(main())
