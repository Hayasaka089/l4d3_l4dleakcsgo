"""Owned-process playvideo lifecycle probe. Run only after other game tests stop.

python porting/tests/probe_playvideo_runtime.py
Optional --loopback: builds native Windows SDK WASAPI capture (no Python packages).
Recordings include ALL endpoint audio, not just L4D3; close other audio apps.
Compare baseline, playback, muted-master playback and post-video WAVs manually
or against aligned source PCM. A PCM-open log alone is not audible-output proof.
"""
import argparse
import json
import re
import secrets
import subprocess
import time
import wave
import shutil
from pathlib import Path

import probe_terror_gameplay as harness

ASSETS = ('testing1_custom - copia.mp4', 'valve.bik')
NUM = r'[-+]?\d+(?:\.\d+)?'


def media_info(path):
    data = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-show_entries',
        'format=duration:stream=codec_type,codec_name,channels',
        '-of', 'json', str(path)], text=True))
    assert {s['codec_type'] for s in data['streams']} >= {'audio', 'video'}, path
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root', type=Path, default=harness.GAME)
    parser.add_argument('--loopback', action='store_true')
    parser.add_argument('--startup-timeout', type=int, default=90)
    parser.add_argument('--inspect-only', action='store_true', help='Inspect assets without starting game')
    args = parser.parse_args()
    root = args.game_root.resolve()
    game = root / 'left4dead3'
    assets = {name: media_info(game / 'media' / name) for name in ASSETS}
    if args.inspect_only:
        print(json.dumps(assets, indent=2))
        return 0
    harness.require_exclusive_game_session(root)
    if args.loopback:
        from build_playvideo_wasapi_capture import build
        capture_exe = build()
    tag = 'playvideo_' + secrets.token_hex(6)
    out = harness.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + '.log')
    harness.LOG = log
    password = secrets.token_hex(24)
    ports, held = harness.reserve_ports()
    server, client, console = ports
    cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid',
           '-windowed', '-w', '800', '-h', '600', '-console',
           '-port', str(server), '+clientport', str(client),
           '-netconport', str(console), '-netconpassword', password,
           '+con_logfile', log.name, '+developer', '1', '+sv_lan', '1']
    result = dict(assets=assets, console_log=str(log), cases=[], loopback=args.loopback)
    proc = conn = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(command):
        harness.require_owned_listener(proc, console)
        conn.send(command)

    def wait_line(start, regex, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError(f'Game exited: {proc.returncode}')
            match = re.search(regex, harness.read_since(start), re.M)
            if match:
                return match
            time.sleep(.2)
        raise RuntimeError(f'Missing console evidence: {regex}')

    def sample(label):
        start = offset()
        send('echo PV_SAMPLE_' + label + '; volume; snd_menumusic_volume')
        values = {}
        for name in ('volume', 'snd_menumusic_volume'):
            values[name] = float(wait_line(start, rf'^"{name}"\s*=\s*"({NUM})"', 8)[1])
        return values

    def screenshot(label):
        name = tag + '_' + label
        send('jpeg ' + name + ' 95')
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            candidates = list((game/'screenshots').glob(name+'*.jpg'))
            if candidates and candidates[0].stat().st_size:
                shutil.copy2(candidates[0], out/(label+'.jpg'))
                return str(out/(label+'.jpg'))
            time.sleep(.1)
        raise RuntimeError('Screenshot unavailable: '+label)

    def record(label, seconds):
        if not args.loopback:
            return None
        child = subprocess.Popen([str(capture_exe), str(out/(label+'.wav')), str(seconds)],
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        # READY is emitted only after the endpoint starts capturing.
        ready = child.stdout.readline()
        if not ready.startswith('READY '):
            remaining, _ = child.communicate(timeout=10)
            raise RuntimeError('WASAPI failed: '+ready+remaining)
        return (child, label, ready, seconds)

    def finish_capture(handle):
        if handle is None:
            return
        child, label, ready, seconds = handle
        try:
            remaining, _ = child.communicate(timeout=seconds+10)
        except subprocess.TimeoutExpired:
            child.kill()
            child.communicate()
            raise
        (out/(label+'.capture.log')).write_text(ready+remaining)
        if child.returncode or 'DONE frames=' not in remaining:
            raise RuntimeError('WASAPI capture failed: '+label)
        with wave.open(str(out/(label+'.wav')), 'rb') as wav:
            result.setdefault('captures', {})[label] = dict(
                channels=wav.getnchannels(), rate=wav.getframerate(),
                frames=wav.getnframes(), sample_width=wav.getsampwidth(),
                diagnostics=ready+remaining)

    try:
        with (out/'stdout.log').open('wb') as stdout:
            for sock in held:
                sock.close()
            harness.require_exclusive_game_session(root)
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            result['owned_pid'] = proc.pid
            if not harness.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError('Owned console unavailable')
            conn = harness.PersistentConsole(password, console, proc)
            deadline = time.monotonic() + args.startup_timeout
            while time.monotonic() < deadline:
                start = offset()
                send('gameui_print_state')
                if harness.wait_for(start, 'basepanel=ready', 3, proc):
                    break
            else:
                raise RuntimeError('GameUI not ready')
            original = sample('original')
            result['original'] = original
            try:
                send('volume 0.65; snd_menumusic_volume 0.37; hideconsole')
                baseline = sample('baseline')
                result['baseline'] = baseline
                result['baseline_screenshot'] = screenshot('baseline')
                t = record('baseline', 3)
                finish_capture(t)
                for idx, (asset, master, abort) in enumerate([
                    (ASSETS[0], .65, False), (ASSETS[1], .65, False),
                    (ASSETS[0], 0, False), (ASSETS[1], .65, True)]):
                    duration = float(assets[asset]['format']['duration'])
                    label = f'case{idx}'
                    send(f'volume {master}')
                    before = sample(label+'_before')
                    case = dict(asset=asset, master=master, abort=abort, before=before)
                    result['cases'].append(case)
                    start = offset()
                    marker = 'PV_DONE_' + label + '_' + secrets.token_hex(4)
                    capture = record(label, 7 if abort else duration+4)
                    started = time.monotonic()
                    send(f'playvideo_exitcommand_nointerrupt "{asset}" echo {marker}')
                    try:
                        wait_line(start, r'^FFmpeg video ".*" size: \d+ \d+', 10)
                        case['pcm_open'] = bool(wait_line(start, r'^\[FFVideo\] PCM output opened: \d+ channels, 48000 Hz, 16-bit', 8))
                        case['during'] = sample(label+'_during')
                        case['during_screenshot'] = screenshot(label+'_during')
                        if abort:
                            send('stopvideos')
                        wait_line(start, r'^'+re.escape(marker)+r'\s*$', duration+20)
                        case['elapsed'] = time.monotonic()-started
                        case['close_seconds'] = float(wait_line(start, r'^VideoPanel::OnClose\(\) played video for ('+NUM+r') seconds', 5)[1])
                        case['after'] = sample(label+'_after')
                        case['after_screenshot'] = screenshot(label+'_after')
                        for phase in ('before','during','after'):
                            assert abs(case[phase]['volume']-master)<.01, case
                            assert abs(case[phase]['snd_menumusic_volume']-.37)<.01, case
                        # This branch has no registered vgui_panel_active ConVar.
                        # Lifecycle evidence is the actual decoder open, screenshot,
                        # VideoPanel::OnClose and exit-command marker above.
                        if not abort:
                            assert abs(case['close_seconds']-duration)<3, case
                        else:
                            assert case['close_seconds']<duration-2, case
                        case['pass'] = True
                    finally:
                        finish_capture(capture)
                t = record('restored', 3)
                finish_capture(t)
            finally:
                if proc.poll() is None:
                    send(f"volume {original['volume']}; snd_menumusic_volume {original['snd_menumusic_volume']}")
                    result['restored'] = sample('restored')
                    for key in ('volume', 'snd_menumusic_volume'):
                        assert abs(result['restored'][key]-original[key]) < .01
    except Exception as exc:
        result['error'] = repr(exc)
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
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
        (out/'result.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps(result, indent=2))
    print(out)
    return int('error' in result or bool(result.get('capture_errors')) or
               len(result['cases']) != 4 or not all(c.get('pass') for c in result['cases']))


if __name__ == '__main__':
    raise SystemExit(main())
