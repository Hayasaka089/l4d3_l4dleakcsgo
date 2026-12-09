"""Capture the real frontends at 1280x720 in sequential, owned processes.

Engine JPEGs are the evidence, not simulated menus or desktop captures.
Input is limited to the owned foreground game and verified client dimensions.
The optional action list permits navigating a newly observed menu layout.
"""
import argparse
import ctypes as C
from ctypes import wintypes as W
import json
from pathlib import Path
import secrets
import shutil
import subprocess
import time

from PIL import Image
import probe_terror_gameplay as common
from probe_native_l4d2_hud import STEAM, ensure_idle


def run(side, actions):
    ensure_idle()
    retail = side == 'l4d2'
    root = STEAM if retail else common.GAME.resolve()
    game = root / ('left4dead2' if retail else 'left4dead3')
    tag = f'gameui_visual_{side}_{secrets.token_hex(5)}'
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + '.log')
    common.LOG = log
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game/'cfg'/n for n in ('config.cfg', 'video.cfg', 'video.txt'))}
    ports, held = common.reserve_ports()
    server, client, console = ports
    password = secrets.token_hex(24)
    exe = root / ('left4dead2.exe' if retail else 'left4dead3.exe')
    cmd = [str(exe), '-game', str(game), '-novid', '-windowed', '-w', '1280',
           '-h', '720', '-console', '-port', str(server), '+clientport', str(client),
           '-netconport', str(console), '-netconpassword', password,
           '+con_logfile', log.name, '+sv_lan', '1']
    result = {'side': side, 'pid': None, 'captures': [], 'errors': []}
    proc = peer = None
    u = C.windll.user32
    u.GetForegroundWindow.restype = W.HWND

    def record():
        (out/'report.json').write_text(json.dumps(result, indent=2), encoding='utf-8')

    def send(command):
        common.require_owned_listener(proc, console)
        peer.send(command)

    def click(x, y):
        windows = []
        callback = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
        @callback
        def visit(hwnd, unused):
            pid, rect = W.DWORD(), W.RECT()
            u.GetWindowThreadProcessId(hwnd, C.byref(pid))
            if (pid.value == proc.pid and u.IsWindowVisible(hwnd) and
                    u.GetClientRect(hwnd, C.byref(rect)) and rect.right >= 640 and rect.bottom >= 360):
                windows.append((hwnd, rect.right, rect.bottom))
            return True
        u.EnumWindows(visit, 0)
        if len(windows) != 1:
            raise RuntimeError(f'Expected one owned visible game window, found {windows}')
        hwnd, width, height = windows[0]
        result['input_client_size'] = [width, height]
        if abs(width / height - 1280 / 720) > .04:
            raise RuntimeError(f'Unexpected client aspect ratio {width}x{height}')
        if u.GetForegroundWindow() != hwnd:
            u.ShowWindow(hwnd, 9)  # SW_RESTORE, owned game only
            u.SetForegroundWindow(hwnd)
            time.sleep(.4)
        if not (0 <= x < 1280 and 0 <= y < 720):
            raise RuntimeError('Click outside owned client')
        p = W.POINT(round(x * width / 1280), round(y * height / 720))
        if u.GetForegroundWindow() != hwnd:
            # No global pointer input when Windows won't activate the game.
            # Deliver window-local messages only to the verified game HWND.
            local = p.x | (p.y << 16)
            result['input_method'] = 'owned_hwnd_messages'
            for message, flags in ((0x0200, 0), (0x0201, 1), (0x0202, 0)):
                if not u.PostMessageW(hwnd, message, flags, local):
                    raise RuntimeError('Owned window rejected pointer message')
                time.sleep(.15)
            time.sleep(1.3)
            return
        result['input_method'] = 'owned_foreground'
        if not u.ClientToScreen(hwnd, C.byref(p)):
            raise RuntimeError('ClientToScreen failed')
        u.SetCursorPos(p.x, p.y)
        time.sleep(.15)
        if u.GetForegroundWindow() != hwnd:
            raise RuntimeError('Foreground changed; no input sent')
        u.mouse_event(2, 0, 0, 0, 0)
        u.mouse_event(4, 0, 0, 0, 0)
        time.sleep(1.3)

    def capture(label):
        send('hideconsole')
        time.sleep(.5)
        name = tag + '_' + label
        send('jpeg ' + name + ' 95')
        until = time.monotonic() + 8
        while time.monotonic() < until:
            files = list((game/'screenshots').glob(name+'*.jpg'))
            if files and files[0].stat().st_size:
                target = out/(label+'.jpg')
                shutil.copy2(files[0], target)
                with Image.open(target) as im:
                    if im.size != (1280, 720):
                        raise RuntimeError(f'Unexpected engine frame size {im.size}')
                result['captures'].append(label)
                record()
                print('CAPTURE', target, flush=True)
                return target
            time.sleep(.2)
        raise RuntimeError('No engine frame: '+label)

    try:
        for sock in held:
            sock.close()
        proc = subprocess.Popen(cmd, cwd=root)
        result['pid'] = proc.pid
        record()
        if not common.wait_for_owned_listener(proc, console, 60):
            raise RuntimeError('Owned netconsole did not initialize')
        peer = common.PersistentConsole(password, console, proc)
        if not retail:
            send('gameui_open_mainmenu_test')
        time.sleep(5)
        capture('startup')
        for action in actions:
            parts = action.split(':')
            if parts[0] == 'click' and len(parts) == 3:
                click(int(parts[1]), int(parts[2]))
            elif parts[0] == 'capture' and len(parts) == 2:
                if not parts[1].replace('_', '').isalnum():
                    raise ValueError('Invalid capture label')
                capture(parts[1])
            else:
                raise ValueError('Invalid action: '+action)
    except Exception as exc:
        result['errors'].append(str(exc))
    finally:
        if proc and proc.poll() is None:
            if peer:
                try:
                    send('quit')
                    proc.wait(timeout=10)
                except Exception:
                    pass
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=10)
        if peer:
            peer.close()
        if proc:
            result['exit_code'] = proc.returncode
        for p, old in configs.items():
            if old is not None and (not p.exists() or p.read_bytes() != old):
                p.write_bytes(old)
        record()
    print(json.dumps(result), flush=True)
    return int(bool(result['errors']))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('side', choices=('l4d2', 'l4d3'))
    parser.add_argument('actions', nargs='*')
    args = parser.parse_args()
    raise SystemExit(run(args.side, args.actions))
