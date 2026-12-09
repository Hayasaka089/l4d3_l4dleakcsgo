"""Owned HWND capture of initial campaign loading, with real map/style readbacks.
Frames are candidates for manual poster verification, not certified loading UI.
No desktop-wide capture or attachment to existing game processes.
"""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import re
import secrets
import shutil
import subprocess
import time

import probe_terror_gameplay as common


class MemoryStatus(ctypes.Structure):
    _fields_ = [('length', wintypes.DWORD), ('load', wintypes.DWORD)] + [
        (name, ctypes.c_ulonglong) for name in ('total_phys', 'avail_phys', 'total_page',
        'avail_page', 'total_virtual', 'avail_virtual', 'avail_extended')]


def capture_budget(path, pixels=0):
    status = MemoryStatus()
    status.length = ctypes.sizeof(status)
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        raise RuntimeError('GlobalMemoryStatusEx failed')
    free = shutil.disk_usage(path).free
    # Leave headroom for the game, OS and potentially incompressible PNG data.
    if free < 512*1024**2 + pixels*4 or status.avail_phys < 256*1024**2 + pixels*16:
        raise RuntimeError(f'Capture budget exhausted: disk={free}, RAM={status.avail_phys}, pixels={pixels}')
    return dict(free_disk=free, available_ram=status.avail_phys)


def probe(root, wanted, args):
    # Match Pillow's physical pixels instead of DPI-virtualized HWND sizes.
    dpi = ctypes.windll.user32
    dpi.SetProcessDpiAwarenessContext.argtypes = [ctypes.c_void_p]
    dpi.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    dpi.SetThreadDpiAwarenessContext.argtypes = [ctypes.c_void_p]
    dpi.SetThreadDpiAwarenessContext.restype = ctypes.c_void_p
    dpi.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    from PIL import Image, ImageGrab, ImageStat
    common.require_exclusive_game_session(root)
    game = root / 'left4dead3'
    tag = 'hud_loading_' + str(wanted) + '_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + '.log')
    common.LOG = log
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game / 'cfg' / n for n in ('config.cfg', 'video.cfg', 'video.txt'))}
    password = secrets.token_hex(24)
    ports, held = common.reserve_ports()
    server, client, console = ports
    w, h = args.resolution
    cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed', '-noborder',
           '-w', str(w), '-h', str(h), '-console', '-condebug', '-port', str(server),
           '+clientport', str(client), '-netconport', str(console), '-netconpassword', password,
           '+con_logfile', log.name, '+sv_lan', '1']
    result = dict(style=wanted, requested_map=args.map, requested_resolution=[w,h], resolution=None,
                  captures=[], errors=[], success=False, window_diagnostics=[], rejected_frames={})
    result['dll_hashes'] = {n: hashlib.sha256((game/'bin/x64'/n).read_bytes()).hexdigest()
                            for n in ('client.dll', 'server.dll')}
    proc = conn = None
    user32 = ctypes.windll.user32
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.IsWindowVisible.argtypes = [wintypes.HWND]
    user32.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user32.IsIconic.argtypes = [wintypes.HWND]
    user32.IsWindow.argtypes = [wintypes.HWND]
    callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(command):
        common.require_owned_listener(proc, console)
        conn.send(command)

    def expect(pattern, mark, timeout=10):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if proc.poll() is not None: raise RuntimeError('Owned process exited')
            m = re.search(pattern, common.read_since(mark), re.M)
            if m: return m
            time.sleep(.1)
        raise RuntimeError('Missing readback: '+pattern)

    def read_style():
        mark = offset()
        send('ui_style_l4d')
        return int(expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)', mark)[1])

    def describe(hwnd):
        if not hwnd or not user32.IsWindow(hwnd) or proc.poll() is not None:
            return None
        pid = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value != proc.pid:
            return None
        client_rect, window_rect = wintypes.RECT(), wintypes.RECT()
        if not user32.GetClientRect(hwnd, ctypes.byref(client_rect)) or not user32.GetWindowRect(hwnd, ctypes.byref(window_rect)):
            return None
        return dict(hwnd=int(hwnd), pid=pid.value, visible=bool(user32.IsWindowVisible(hwnd)),
                    minimized=bool(user32.IsIconic(hwnd)),
                    client_size=[client_rect.right-client_rect.left, client_rect.bottom-client_rect.top],
                    window_size=[window_rect.right-window_rect.left, window_rect.bottom-window_rect.top])

    def eligible(info):
        return bool(info and info['visible'] and not info['minimized'] and all(
            640 <= size[0] <= 7680 and 360 <= size[1] <= 4320
            for size in (info['client_size'], info['window_size'])))

    def owned(hwnd):
        return eligible(describe(hwnd))

    def find_window():
        candidates = []
        @callback
        def visit(hwnd, unused):
            info = describe(hwnd)
            if info: candidates.append(info)
            return True
        user32.EnumWindows(visit, 0)
        if not result['window_diagnostics'] or result['window_diagnostics'][-1] != candidates:
            if len(result['window_diagnostics']) < 100: result['window_diagnostics'].append(candidates)
        handles = [info['hwnd'] for info in candidates if eligible(info)]
        if len(handles) > 1: raise RuntimeError('Ambiguous owned game window: '+repr(candidates))
        return handles[0] if handles else None

    def reject(reason):
        rejected = result['rejected_frames']
        rejected[reason] = rejected.get(reason,0)+1

    def capture(hwnd, elapsed):
        before = describe(hwnd)
        if not eligible(before): return reject('not_owned_or_visible')
        pixels = max(size[0]*size[1] for size in (before['client_size'],before['window_size']))
        result['last_budget'] = capture_budget(out,pixels)
        with ImageGrab.grab(window=hwnd) as raw:
            im = raw.convert('RGB')
        after = describe(hwnd)
        if before != after: return reject('window_changed_during_grab')
        # Pillow captures a window, not necessarily its client area. Never resize
        # or label its measured pixels as the requested engine resolution.
        if list(im.size) not in (before['client_size'],before['window_size']):
            result['last_unmatched_capture_size'] = list(im.size)
            return reject('unmatched_dimensions')
        if max(ImageStat.Stat(im.resize((64,36))).stddev) < 5: return reject('blank')
        digest = hashlib.sha256(im.tobytes()).hexdigest()
        if result['captures'] and result['captures'][-1]['pixel_sha256'] == digest: return
        path = out / ('loading_%04d.png' % len(result['captures']))
        im.save(path, 'PNG')
        with Image.open(path) as decoded:
            decoded.load()
            if decoded.size != im.size or decoded.format != 'PNG': raise RuntimeError('Invalid PNG')
        actual = list(im.size)
        if result['resolution'] is None: result['resolution'] = actual
        elif result['resolution'] != actual: result['mixed_capture_resolutions'] = True
        result['captures'].append(dict(file=path.name, elapsed=round(elapsed,3), hwnd=int(hwnd),
                                       actual_resolution=actual, client_size=before['client_size'],
                                       window_size=before['window_size'], requested_resolution_match=actual==[w,h],
                                       sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                                       pixel_sha256=digest, visual_verified=False))

    try:
        result['initial_budget'] = capture_budget(out,w*h)
        with (out/'stdout.log').open('wb') as stdout:
            common.require_exclusive_game_session(root)
            for sock in held: sock.close()
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            result['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, console, args.timeout): raise RuntimeError('Owned console not ready')
            conn = common.PersistentConsole(password, console, proc)
            original = read_style()
            result['original_style'] = original
            send('ui_style_l4d '+str(wanted))
            send('mp_gamemode coop')
            send('hideconsole')
            time.sleep(1)
            result['style_before_map'] = read_style()
            if result['style_before_map'] != wanted: raise RuntimeError('Wrong style before map')
            deadline = time.monotonic()+5
            hwnd = None
            while time.monotonic()<deadline and not hwnd:
                hwnd = find_window()
                if not hwnd: time.sleep(.2)
            # A menu window may not exist until the first map creates it.
            # Continue the real load and keep trying to locate only our HWND.
            result['owned_window_before_map'] = bool(hwnd)
            send('developer 1')
            mark = offset()
            start = time.monotonic()
            send('map '+args.map)
            # No further console requests while synchronous load blocks the game.
            # Capture only the owned HWND, rechecking its PID before and after.
            while time.monotonic()-start < args.capture_seconds:
                if proc.poll() is not None: raise RuntimeError('Owned game exited during loading')
                if not owned(hwnd): hwnd = find_window()
                if hwnd:
                    try: capture(hwnd, time.monotonic()-start)
                    except OSError as exc:
                        errors = result.setdefault('capture_errors', [])
                        if len(errors)<20: errors.append(str(exc))
                time.sleep(.15)
            nonce = 'HUDLOAD_'+secrets.token_hex(5)
            end = time.monotonic()+args.timeout
            while time.monotonic()<end:
                mark = offset()
                send('script if(GetListenServerHost()!=null) printl("'+nonce+' "+Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam())')
                try:
                    m = expect(r'^'+nonce+r' (\S+) (\S+) (\d+)\s*$', mark, 5)
                except RuntimeError:
                    if proc.poll() is not None: raise
                    continue
                if m[1] == args.map and m[2] == 'coop' and int(m[3]) == 2:
                    result['destination'] = dict(map=m[1], mode=m[2], team=int(m[3]))
                    break
            else: raise RuntimeError('Destination not verified')
            result['style_after_map'] = read_style()
            if result['style_after_map'] != wanted: raise RuntimeError('Wrong style after map')
            if log.exists():
                result['classic_poster_readbacks'] = re.findall(r'^\[ClassicPoster\].*$', log.read_text(errors='replace'), re.M)
            if not result['captures']: raise RuntimeError('No valid owned window frames; map/credit readbacks retained')
            result['success'] = True
    except Exception as exc:
        result['errors'].append(str(exc))
    finally:
        for sock in held: sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    if 'original_style' in result: send('ui_style_l4d '+str(result['original_style']))
                    send('quit')
                    proc.wait(timeout=10)
                except (OSError, RuntimeError, subprocess.TimeoutExpired) as exc:
                    result['errors'].append('Cleanup: '+str(exc))
            if proc.poll() is None:
                proc.terminate()
                try: proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill(); proc.wait(timeout=10)
        if conn: conn.close()
        if proc and proc.poll() is not None:
            for path, data in configs.items():
                try:
                    if data is None:
                        if path.exists(): path.unlink()
                    elif not path.exists() or path.read_bytes()!=data: path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None)!=data: raise RuntimeError(str(path))
                except (OSError,RuntimeError) as exc: result['errors'].append('Config restore: '+str(exc))
            result['config_restored'] = not any(e.startswith('Config restore:') for e in result['errors'])
        if log.exists():
            result['classic_poster_readbacks'] = re.findall(r'^\[ClassicPoster\].*$', log.read_text(errors='replace'), re.M)
        result['success'] = result['success'] and not result['errors']
        result['exit_code'] = proc.poll() if proc else None
        (out/'report.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
        print(str(out/'report.json'),flush=True)
    return result['success']


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--styles', nargs='+', type=int, choices=(1,2), default=[1,2])
    p.add_argument('--resolution', nargs=2, type=int, default=[1280,720])
    p.add_argument('--map', choices=('c1m1_hotel','c1m2_streets','c1m3_mall','c8m1_apartment'), default='c1m1_hotel')
    p.add_argument('--timeout', type=int, default=120)
    p.add_argument('--capture-seconds', type=float, default=20)
    p.add_argument('--guard-only', action='store_true')
    args = p.parse_args()
    if not (640 <= args.resolution[0] <= 7680 and 360 <= args.resolution[1] <= 4320 and 0 < args.capture_seconds <= 60 and args.timeout > 0): p.error('Invalid capture parameters')
    root = common.GAME.resolve()
    common.require_exclusive_game_session(root)
    if args.guard_only:
        print('PASS exclusive guard; no launch'); return 0
    results = [probe(root, wanted, args) for wanted in dict.fromkeys(args.styles)]
    return 0 if all(results) else 1


if __name__ == '__main__':
    raise SystemExit(main())
