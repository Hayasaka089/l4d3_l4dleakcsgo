"""Exercise the installed Terror GameUI in one owned real Windows process.

The test uses the existing password-protected netconsole harness and never
attaches to another session. It records rendered screenshots and console
readbacks, so successful compilation is not mistaken for menu parity.

    python porting/tests/probe_l4d2_gameui_runtime.py
"""

import argparse
import json
import re
import secrets
import shutil
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as harness


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--startup-timeout', type=int, default=90)
    parser.add_argument('--loading-timeout', type=int, default=105)
    parser.add_argument('--skip-map', action='store_true')
    parser.add_argument('--skip-scheme-reload', action='store_true',
                        help='Isolate navigation from an explicit UI scheme reload')
    parser.add_argument('--map', default='c1m1_hotel')
    parser.add_argument('--game-root', type=Path, default=harness.GAME,
                        help='Isolated runtime root containing the launcher and game profile')
    parser.add_argument('--game-dir', default='left4dead3',
                        help='Directory below game-root containing gameinfo.txt')
    parser.add_argument('--exe-name', default='left4dead3.exe',
                        help='Launcher executable filename in game-root')
    parser.add_argument('--isolated-concurrent', action='store_true',
                        help='Allow a separate runtime under porting/ beside an unrelated game process')
    parser.add_argument('--gameuidll', action='store_true',
                        help='Load the separate L4D2 GameUI module instead of client.dll fallback')
    parser.add_argument('--defaultgamedir', default=None,
                        help='Engine resource/game identifier passed to -defaultgamedir')
    args = parser.parse_args()

    root = args.game_root.resolve()
    game = root / args.game_dir
    harness.require_exclusive_game_session(
        root, args.isolated_concurrent, args.game_dir, args.exe_name)
    tag = 'l4d2_gameui_' + secrets.token_hex(5)
    output = harness.OUT / tag
    output.mkdir(parents=True, exist_ok=True)
    log = game / (tag + '.log')
    harness.LOG = log
    password = secrets.token_hex(24)
    ports, held = harness.reserve_ports()
    server, client, console = ports
    command = [str(root / args.exe_name), '-game', str(game),
               '-novid', '-windowed', '-w', '1280', '-h', '720',
               '-console', '-condebug', '-allowmultiple', '-terror_pause_probe',
               '-port', str(server), '+clientport', str(client),
               '-netconport', str(console), '-netconpassword', password,
               '+con_logfile', log.name, '+developer', '1', '+sv_lan', '1']

    if args.defaultgamedir:
        command[3:3] = ['-defaultgamedir', args.defaultgamedir]

    if args.gameuidll:
        command.insert(3, '-gameuidll')

    report = {'cmd': command[:], 'game_root': str(root), 'game_dir': str(game),
              'exe_name': args.exe_name, 'gameui_dll_mode': args.gameuidll,
              'defaultgamedir': args.defaultgamedir,
              'console_log': str(log), 'phases': {},
              'screenshots': {},
              'visual_checks': {}, 'errors': [], 'owned_pid': None}
    proc = conn = None

    def offset():
        return log.stat().st_size if log.exists() else 0

    def send(command_text):
        harness.require_owned_listener(proc, console)
        conn.send(command_text)

    def expect(pattern, start, seconds, *, required=True):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            if proc.poll() is not None:
                raise RuntimeError('Game exited: %s' % proc.returncode)
            text = harness.read_since(start)
            match = re.search(pattern, text, re.M | re.I)
            if match:
                return match.group(0)
            time.sleep(.2)
        if required:
            raise RuntimeError('Missing console evidence: ' + pattern)
        return None

    def snapshot(phase):
        name = tag + '_' + phase
        send('hideconsole')
        time.sleep(.4)
        send('jpeg ' + name + ' 90')
        until = time.monotonic() + 7
        while time.monotonic() < until:
            hits = list((game / 'screenshots').glob(name + '*.jpg'))
            if hits and hits[0].stat().st_size > 0:
                target = output / (phase + '.jpg')
                shutil.copy2(hits[0], target)
                report['screenshots'][phase] = str(target)
                return
            time.sleep(.2)
        report['errors'].append('No rendered screenshot for ' + phase)

    def count_frontend_labels(phase):
        # The stock 1280x720 menu uses this left-hand vertical button area.
        # A high-contrast neutral-pixel count distinguishes rendered text from
        # the dark background without comparing moving background-movie frames.
        try:
            from PIL import Image
            path = output / (phase + '.jpg')
            if not path.exists():
                return None
            with Image.open(path) as shot:
                roi = shot.convert('RGB').crop((130, 300, 430, 570))
                return sum(1 for r, g, b in roi.getdata()
                           if min(r, g, b) > 155 and max(r, g, b) - min(r, g, b) < 35)
        except (ImportError, OSError):
            return None

    def state(phase):
        mark = offset()
        send('gameui_print_state')
        value = expect(r'\[GAMEUI\] state: activated=\d visible=\d connected=\d '
                       r'inLevel=\d background=\d basepanel=ready', mark, 10)
        report['phases'][phase] = value
        return value

    def wait_for_playable_level(seconds):
        # Director scripts start during server precache, before the client's
        # signon/level-init. Activation at that point exercises the loading
        # plaque rather than the in-game pause menu.
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            value = state('waiting_for_level')
            if 'connected=1 inLevel=1' in value:
                report['phases']['playable_level'] = value
                break
            time.sleep(1)
        else:
            raise RuntimeError('Client did not reach connected=1 inLevel=1')
        # A connected client can still be waiting for its player entity and
        # the loading plaque to finish. Match the existing pause-runtime probe
        # by requiring the real survivor, then allow the menu to settle.
        for _ in range(25):
            mark = offset()
            send('script if(GetListenServerHost()!=null) printl("GAMEUI_HOST_READY "+GetListenServerHost().GetTeam())')
            if expect(r'GAMEUI_HOST_READY 2', mark, 2, required=False):
                report['phases']['survivor_ready'] = True
                time.sleep(2)
                return
        raise RuntimeError('Local survivor did not become ready for pause')

    try:
        with (output / 'stdout.log').open('wb') as stdout:
            for port in held:
                port.close()
            proc = subprocess.Popen(command, cwd=root, stdout=stdout,
                                    stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not harness.wait_for_owned_listener(proc, console, args.startup_timeout):
                raise RuntimeError('Owned netconsole did not initialize')
            conn = harness.PersistentConsole(password, console, proc)

            deadline = time.monotonic() + args.startup_timeout
            while time.monotonic() < deadline:
                try:
                    state('startup')
                    break
                except RuntimeError:
                    time.sleep(.6)
            else:
                raise RuntimeError('GameUI main panel failed to initialize')

            send('gameui_open_mainmenu_test')
            time.sleep(1.5)
            assert 'visible=1' in state('main_menu'), 'Main menu not visible'
            snapshot('main_menu')

            # This is the actual GameSettings menu command, not a layout mock.
            send('showGameSettings')
            time.sleep(1)
            state('game_settings')
            snapshot('game_settings')
            if not args.skip_scheme_reload:
                send('ui_reloadscheme')
                time.sleep(.6)
                state('settings_scheme_reload')
                snapshot('settings_scheme_reload')

            send('gameui_open_mainmenu_test')
            time.sleep(.6)
            state('returned_to_front_screen')
            snapshot('returned_to_front_screen')
            before = count_frontend_labels('main_menu')
            after = count_frontend_labels('returned_to_front_screen')
            report['visual_checks']['frontend_label_pixels'] = {'initial': before, 'returned': after}
            if before is not None and after is not None and before > 400 and after < before * .25:
                report['errors'].append('Main menu labels disappeared after returning from GameSettings')

            if not args.skip_map:
                mark = offset()
                send('terror_pause_probe_start coop offline ' + args.map)
                report['phases']['created_game_session'] = expect(
                    r'PARITY_PAUSE_SESSION coop offline ' + re.escape(args.map),
                    mark, 30)
                report['phases']['director_loaded'] = expect(
                    r'Initializing Director.s script', mark,
                    args.loading_timeout)
                wait_for_playable_level(args.loading_timeout)
                time.sleep(1)
                state('map_loaded')
                send('sv_cheats 1; director_stop; gameui_hide')
                time.sleep(1)
                send('gameui_activate')
                time.sleep(2)
                state('pause_open')
                pause_mark = offset()
                send('terror_pause_probe_menu')
                report['phases']['pause_controls'] = expect(
                    r'PARITY_PAUSE_MENU network=offline visible=\d+ paused=\d+ idle=-?\d+ slots=\d+',
                    pause_mark, 10)
                assert 'visible=1' in report['phases']['pause_controls'], 'Pause panel missing after level signon'
                snapshot('pause')
                send('gameui_hide')
                time.sleep(.8)
                state('pause_hidden')
                send('disconnect')
                time.sleep(5)
                send('gameui_open_mainmenu_test')
                time.sleep(5)
                state('returned_after_disconnect')
                snapshot('returned_after_disconnect')

            report['success'] = not report['errors']
    except Exception as error:
        report['success'] = False
        report['errors'].append(str(error))
    finally:
        if proc and proc.poll() is None:
            if conn:
                try:
                    conn.send('quit')
                    proc.wait(timeout=6)
                except (OSError, RuntimeError, subprocess.TimeoutExpired):
                    pass
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
        if conn:
            conn.close()
        if proc:
            report['exit_code'] = proc.poll()
        (output / 'report.json').write_text(json.dumps(report, indent=2),
                                            encoding='utf-8')
        print(json.dumps({'success': report.get('success'),
                          'phases': report['phases'],
                          'errors': report['errors'],
                          'report': str(output / 'report.json')},
                         ensure_ascii=False), flush=True)
    return 0 if report.get('success') else 1


if __name__ == '__main__':
    raise SystemExit(run())
