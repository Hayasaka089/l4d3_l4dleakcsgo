"""Drive an owned real game process through the password-protected local netconsole.

Writes a fresh console slice per run; never attaches to or terminates another game.
Mode startup, VM compilation and gameplay observations are separate evidence.
"""
from pathlib import Path
import argparse
import csv
import json
import math
import re
import secrets
import shutil
import socket
import subprocess
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game'
LOG = GAME / 'left4dead3/console.log'
OUT = ROOT / 'porting/logs'
parser = argparse.ArgumentParser()
parser.add_argument('--modes', nargs='+', default=['coop'])
parser.add_argument('--transitions', nargs='+', default=[],
                    help='Change mp_gamemode and reload the same map in the owned server')
parser.add_argument('--exercise-survival', action='store_true',
                    help='Observe native survival_round_start after the real survival_start command')
parser.add_argument('--exercise-survival-cycle', action='store_true',
                    help='Observe Survival setup, timer, live damage, results and restart')
parser.add_argument('--map', default='c1m1_hotel')
parser.add_argument('--exercise-idle', action='store_true', help='Verify a lone living human survivor cannot go idle in an owned Coop session')
parser.add_argument('--exercise-pause', action='store_true', help='Open/close the real menu and measure the game simulation clock')
parser.add_argument('--exercise-ghost', action='store_true', help='Exercise actual Versus host team entry, ghost movement and death reservation')
parser.add_argument('--exercise-round-loss', action='store_true', help='Drive real survivor damage, round-end events, restart and Versus half exchange')
parser.add_argument('--session-network', choices=['offline', 'LAN'], help='Start a real private matchmaking session through the opt-in GameUI probe')
parser.add_argument('--survival-solo-death', action='store_true',
                    help='Exercise Survival results after damaging only the offline host')
parser.add_argument('--label', default='gameplay')
parser.add_argument('--audit', action='store_true')
parser.add_argument('--panic', action='store_true')
parser.add_argument('--panic-timeout', type=int, default=180, help='Maximum seconds to observe the panic after requesting it')
parser.add_argument('--panic-natural-seconds', type=int, default=20, help='Observe without common removal before assisted drain')
parser.add_argument('--finale', action='store_true')
parser.add_argument('--map-io', action='store_true', help='Exercise original Hard Rain fog and HDR I/O, including authored storm relays')
parser.add_argument('--fog-visual', action='store_true', help='Capture diagnostic 0/1 factor screenshots on c4m5; visual parity requires independent camera/image verification')
parser.add_argument('--brush-io', action='store_true', help='Exercise authored moving brushes on c2m2_fairgrounds')
parser.add_argument('--campaign-io', action='store_true', help='Exercise checkpoint inputs, refresh and postprocess on c1m2_streets')
parser.add_argument('--startup-timeout', type=int, default=90)
parser.add_argument('--game-root', type=Path, default=GAME, help='Isolated runtime root, must contain left4dead3.exe and left4dead3/gameinfo.txt')
parser.add_argument('--isolated-concurrent', action='store_true',
                    help='Permit a separate porting/ runtime beside an unrelated game process; never share writable game roots')
parser.add_argument('--no-shader-api', action='store_true', help='Gameplay-only runtime; no visual verification')
parser.add_argument('--disable-postprocess', action='store_true', help='Gameplay-only isolated probe while shader package is staged')
parser.add_argument('--persistent-console', action='store_true', help='Authenticate once and drain output on a single connection for the owned game')
parser.add_argument('--input-io', action='store_true', help='Compare direct AcceptInput with queued VScript input on a disposable logic_branch')
parser.add_argument('--netprop-io-contract', action='store_true',
                    help='Execute NetProps type/read-write, permanent context and connected/delayed Entity I/O in a real map')
args = None


def reserve_ports():
    """Hold three distinct TCP/UDP ports until immediately before Popen."""
    held = []
    ports = []
    try:
        while len(ports) < 3:
            tcp = socket.socket()
            udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            try:
                tcp.bind(('0.0.0.0', 0))
                port = tcp.getsockname()[1]
                udp.bind(('0.0.0.0', port))
            except OSError:
                tcp.close()
                udp.close()
                continue
            held.extend((tcp, udp))
            ports.append(port)
        return ports, held
    except BaseException:
        for sock in held:
            sock.close()
        raise


def require_exclusive_game_session(game_root, isolated_concurrent=False,
                                   game_dir_name='left4dead3', exe_name='left4dead3.exe'):
    """Never launch into or terminate a separately owned L4D3 session.

    A porting-only isolated runtime can coexist with an unrelated game, but
    only when its executable, gameinfo, write paths and process ownership are
    genuinely separate. Never bypass this check for the installed game root.
    """
    output = subprocess.check_output(
        ['tasklist', '/FI', f'IMAGENAME eq {exe_name}', '/FO', 'CSV', '/NH'],
        text=True, errors='replace')
    running = [int(row[1]) for row in csv.reader(output.splitlines())
               if len(row) >= 2 and row[0].lower() == exe_name.lower()
               and row[1].isdigit()]
    if not running:
        return
    if not isolated_concurrent:
        raise RuntimeError(f'Existing game process(es) {running}; refusing to launch another test')
    game_root = Path(game_root).resolve()
    porting = (ROOT / 'porting').resolve()
    if game_root == (ROOT.parent / 'game').resolve() or porting not in game_root.parents:
        raise RuntimeError('Concurrent tests require a distinct runtime below porting/')
    game_dir = game_root / game_dir_name
    gameinfo = (game_dir / 'gameinfo.txt').read_text(encoding='utf-8', errors='replace').lower()
    separate_write_paths = (
        'mod_write "|gameinfo_path|."' in gameinfo and
        'default_write_path "|gameinfo_path|."' in gameinfo
    )
    grouped_write_paths = (
        'game+mod+mod_write+default_write_path "|gameinfo_path|."' in gameinfo
    )
    if not (separate_write_paths or grouped_write_paths):
        raise RuntimeError('Isolated gameinfo does not confine its writable paths')
    # Query actual executable paths, not just process names or the loose
    # '-allowmultiple' flag. If CIM fails, fail closed rather than guessing.
    script = (f'Get-CimInstance Win32_Process -Filter "name=\'{exe_name}\'" | '
              'Select-Object ProcessId,ExecutablePath,CommandLine | ConvertTo-Json -Compress')
    raw = subprocess.check_output(['powershell', '-NoProfile', '-Command', script],
                                  text=True, errors='replace').strip()
    processes = json.loads(raw)
    if isinstance(processes, dict):
        processes = [processes]
    root_exe = str((game_root / exe_name).resolve()).casefold()
    root_game = str(game_dir.resolve()).casefold()
    seen = set()
    for process in processes:
        pid, path, command = process['ProcessId'], process.get('ExecutablePath'), process.get('CommandLine')
        if not path or not command:
            raise RuntimeError(f'Cannot verify ownership of existing game process {pid}')
        seen.add(pid)
        if str(Path(path).resolve()).casefold() == root_exe or root_game in command.casefold():
            raise RuntimeError(f'Isolated runtime already in use by PID {pid}')
    if set(running) != seen:
        raise RuntimeError('L4D3 process list changed during isolation check')


def listener_pids(output, port):
    """Parse Windows netstat's numeric TCP listener rows (IPv4/IPv6)."""
    owners = set()
    for line in output.splitlines():
        fields = line.split()
        if (len(fields) == 5 and fields[0].upper() == 'TCP'
                and fields[1].rsplit(':', 1)[-1] == str(port)
                and fields[2].rsplit(':', 1)[-1] == '0'
                and fields[4].isdigit()):
            owners.add(int(fields[4]))
    return owners


def require_owned_listener(proc, port):
    if proc.poll() is not None:
        raise RuntimeError('Owned game exited before console connection')
    output = subprocess.check_output(['netstat', '-ano', '-p', 'tcp'], text=True)
    owners = listener_pids(output, port)
    if owners != {proc.pid}:
        raise RuntimeError(f'Netconsole port {port} ownership mismatch: {owners}, expected {proc.pid}')


def wait_for_owned_listener(proc, port, timeout):
    """Wait for an authenticated command endpoint belonging to our game only."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f'Game exited before netconsole startup: {proc.returncode}')
        owners = listener_pids(subprocess.check_output(['netstat', '-ano', '-p', 'tcp'], text=True), port)
        if owners == {proc.pid}:
            return True
        if owners:
            raise RuntimeError(f'Netconsole port {port} belongs to another process: {owners}')
        time.sleep(.25)
    return False


def classify_input_io(data, game_dir):
    # Console files are read as bytes and may contain CRLF on Windows.
    data = '\n'.join(data.splitlines())
    directory = re.search(r'^PARITY_IO_GAME_DIR (.+)$', data, re.M)
    samples = dict(re.findall(r'^PARITY_IO_SAMPLE (\w+) (true|false|0|1)$', data, re.M))
    samples = {key: value in ('true', '1') for key, value in samples.items()}
    return {
        'game_dir_verified': bool(directory and Path(directory[1].strip()).resolve() == game_dir.resolve()),
        'input_samples': samples,
        'direct_input': 'PARITY_IO_DIRECT_ACCEPTED 1' in data and samples.get('initial') is False and samples.get('direct') is True,
        'queued_input': samples.get('direct') is True and samples.get('queued') is False,
    }


PANIC_STATE = re.compile(
    r'^PARITY_PANIC_STATE (\w+) enabled=(\d+) stage=(\d+) waves=(\d+) '
    r'total=(\d+) pending=(\d+) live=(\d+) limit=(-?\d+)$',
    re.M)


def classify_panic(data):
    """Require a clean baseline, real wave progress and completion at a positive cap.

    A forced request is always a diagnostic; natural means no common-removal
    intervention after the request. STAGE_DONE alone also occurs on reset.
    """
    data = '\n'.join(data.splitlines())
    samples = []
    controls = []
    finished = []
    for line in data.splitlines():
        # Console echo may append spaces before CRLF.
        line = line.rstrip()
        control = re.fullmatch(r'PARITY_PANIC_CONTROL (\w+)', line)
        if control:
            controls.append(control[1])
        if line == 'PARITY_PANIC_FINISHED':
            finished.append(len(samples))
        match = PANIC_STATE.fullmatch(line)
        if match:
            label, enabled, stage, waves, total, pending, live, limit = match.groups()
            samples.append(dict(label=label, enabled=int(enabled), stage=int(stage),
                                waves=int(waves), total=int(total), pending=int(pending),
                                live=int(live), limit=int(limit),
                                assisted=bool(controls)))
    baseline = samples[0] if samples else {}
    cap = baseline.get('limit', 0)
    baseline_ok = (baseline.get('label') == 'baseline' and baseline.get('stage') == 4
                   and baseline.get('pending') == 0 and not baseline.get('assisted'))
    labels = [s['label'] for s in samples]
    ordered = (len(set(labels)) == len(labels)
               and len(set(controls)) == len(controls)
               and all(s['label'] == 'baseline' or
                       s['label'] == f'{"drain" if s["assisted"] else "natural"}_{i-1}'
                       for i, s in enumerate(samples))
               and all(label in labels for label in controls))
    cap_ok = bool(samples and cap > 0 and all(
        s['enabled'] == 1 and s['limit'] == cap and 0 <= s['live'] <= cap
        and 0 <= s['stage'] <= 4 for s in samples))
    admission = None
    materialized = natural_materialized = drained = complete = natural_complete = False
    previous = None
    if baseline_ok and ordered:
        for s in samples[1:]:
            if admission is None:
                if s['stage'] == 2 and s['pending'] > 0 and 0 < s['waves'] <= s['total']:
                    admission = s
            else:
                same_wave = (previous['stage'] == s['stage'] == 2
                             and previous['waves'] == s['waves']
                             and previous['total'] == s['total'] == admission['total'])
                if same_wave and previous['pending'] > s['pending'] and s['live'] > 0:
                    # ZombieManager decrements pending after SpawnCommonZombie
                    # succeeds. At cap the count can stay flat as kills free
                    # slots. A nonzero remaining queue rules out a wholesale
                    # clear; do not infer spawning from a zero queue alone.
                    if (s['live'] > previous['live'] or
                            s['pending'] > 0 and s['live'] == s['limit']):
                        materialized = True
                        natural_materialized |= not s['assisted']
                if (s['stage'] == 2 and s['pending'] == 0
                        and s['waves'] == s['total'] == admission['total']):
                    drained = True
                # A map output or scripted stage can reset the wave counters
                # after the real finished callback, before the next sample.
                # Require an independent event between the drained sample
                # and the done sample when both counters have been cleared.
                finished_after_drain = (s['waves'] == s['total'] == 0
                    and len(finished) == 1 and finished[0] == samples.index(s))
                if (drained and s['stage'] == 4 and s['pending'] == 0
                        and (s['waves'] == s['total'] == admission['total']
                             or finished_after_drain)):
                    complete = True
                    natural_complete = not s['assisted']
                    break
                # Reset clears both wave counters; never accept a later event.
                if s['stage'] == 4 or s['total'] != admission['total']:
                    break
            previous = s
    return {
        'panic_samples': samples,
        'panic_controls': controls,
        'panic_finished_callbacks': finished,
        'panic_baseline': baseline_ok,
        'panic_cap': cap,
        'panic_cap_respected': cap_ok,
        'panic_admitted': admission is not None,
        'panic_materialized': materialized,
        'panic_natural_materialized': natural_materialized,
        'panic_drained': drained,
        'panic_completed': complete,
        'panic_natural_completed': natural_complete,
        'panic_processed': bool(baseline_ok and ordered and cap_ok and admission
                                and materialized and drained and complete),
    }


def classify_checkpoint_io(data):
    """Validate the destination checkpoint, including its original open state."""
    data = '\n'.join(data.splitlines())
    doors = {label: (int(state), latch == 'true' or latch == '1')
             for label, state, latch in re.findall(
                 r'^CAMPAIGN_DOOR (\w+) (\d+) (true|false|0|1)$', data, re.M)}
    num = r'(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)'
    origin = re.search(r'^CAMPAIGN_VEC checkpoint_door '+num+' '+num+' '+num+'$', data, re.M)
    destination = bool(origin and math.dist(tuple(map(float, origin.groups())),
                                           (-7504, -4584, 438)) < 4
                       and re.search(r'^CAMPAIGN_TARGETS .*prop_door_rotating_checkpoint: checkpoint_entrance\).*info_changelevel: c1m2_c1m3_changelevel\)', data, re.M))
    expected = {'initial': (2, True), 'closed': (0, False),
                'closed_repeat': (0, False), 'opened': (2, True),
                'player_closed': (0, False)}
    return {'door_samples': doors, 'checkpoint_destination_verified': destination,
            'checkpoint_io': destination and all(doors.get(k) == v for k, v in expected.items())}


def read_since(offset):
    if not LOG.exists():
        return ''
    with LOG.open('rb') as f:
        f.seek(offset)
        return f.read().decode('utf-8', 'replace')


def wait_for(offset, marker, timeout, proc):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f'Game exited: {proc.returncode}')
        if marker in read_since(offset):
            return True
        time.sleep(.25)
    return False


class PersistentConsole:
    def __init__(self, password, port, proc):
        require_owned_listener(proc, port)
        self.conn = socket.create_connection(('127.0.0.1', port), timeout=5)
        self.conn.settimeout(.5)
        self.closed = threading.Event()
        self.failure = None
        self.conn.sendall(('PASS ' + password + '\n').encode('utf-8'))
        self.reader = threading.Thread(target=self.drain, daemon=True)
        self.reader.start()

    def drain(self):
        while not self.closed.is_set():
            try:
                if not self.conn.recv(65536):
                    self.failure = 'peer closed persistent console'
                    return
            except socket.timeout:
                continue
            except OSError as exc:
                if not self.closed.is_set():
                    self.failure = str(exc)
                return

    def send(self, command):
        if self.failure:
            raise RuntimeError(self.failure)
        self.conn.sendall((command + '\n').encode('utf-8'))

    def close(self):
        self.closed.set()
        try:
            self.conn.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.reader.join(timeout=2)
        self.conn.close()


def send(command, password, port, proc):
    # A real round transition can briefly close/reopen the game's netconsole
    # listener while the owned process remains alive. Wait for that same PID's
    # listener and retry only connection establishment; never resend a command
    # after sendall, since it may already have taken effect.
    deadline = time.monotonic() + 15
    last_error = None
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f'Owned game exited before command: {proc.returncode}')
        if not wait_for_owned_listener(proc, port, min(2, max(.25, deadline-time.monotonic()))):
            continue
        try:
            conn = socket.create_connection(('127.0.0.1', port), timeout=5)
        except ConnectionRefusedError as exc:
            last_error = exc
            time.sleep(.25)
            continue
        with conn:
            conn.sendall(('PASS ' + password + '\n' + command + '\n').encode('utf-8'))
            conn.settimeout(.5)
            try:
                while conn.recv(65536):
                    pass
            except socket.timeout:
                pass
        return
    if last_error:
        raise last_error
    raise RuntimeError(f'Owned netconsole did not return on port {port} for command: {command}')


def probe(mode):
    global LOG
    require_exclusive_game_session(GAME, args.isolated_concurrent)
    game_dir = GAME / 'left4dead3'
    if not (game_dir / 'gameinfo.txt').is_file() or not (GAME / 'left4dead3.exe').is_file():
        raise RuntimeError(f'Invalid isolated runtime: {GAME}')
    log_name = 'parity_console_' + secrets.token_hex(12) + '.log'
    LOG = game_dir / log_name
    offset = LOG.stat().st_size if LOG.exists() else 0
    password = secrets.token_hex(24)
    result = {'mode': mode, 'map': args.map, 'startup': False, 'vm_query': False}
    prefix = OUT / f'parity_{args.label}_{mode}'
    ports, reservations = reserve_ports()
    server_port, client_port, console_port = ports
    cmd = [str(GAME/'left4dead3.exe'), '-game', str(game_dir), '-novid', '-windowed',
           '-w', '800', '-h', '600', '-console', '-condebug', '-allowmultiple',
           '-port', str(server_port), '+clientport', str(client_port), '-netconport', str(console_port),
           '-netconpassword', password, '+con_logfile', log_name, '+sv_lan', '1']
    if not args.session_network:
        cmd.extend(['+mp_gamemode', mode, '+map', args.map])
    if args.session_network or args.exercise_pause or args.exercise_idle:
        cmd.insert(1, '-terror_pause_probe')
    result['session_network'] = args.session_network
    if args.input_io or args.netprop_io_contract or args.panic:
        cmd.insert(1, '-terror_io_probe')
    result['ports'] = ports
    result['console_log'] = str(LOG)
    if args.no_shader_api:
        cmd.insert(1, '-noshaderapi')
    if args.disable_postprocess:
        cmd.extend(['+mat_postprocess_enable','0'])
    result['postprocess_disabled'] = args.disable_postprocess
    result['game_root'] = str(GAME)
    result['no_shader_api'] = args.no_shader_api
    result['persistent_console'] = args.persistent_console
    persistent = None
    def send(command, password):
        if proc.poll() is not None:
            raise RuntimeError('Owned game exited before command')
        if persistent is not None:
            persistent.send(command)
        else:
            globals()['send'](command, password, console_port, proc)
    with prefix.with_suffix('.stdout.log').open('wb') as stdout:
        for sock in reservations:
            sock.close()
        proc = subprocess.Popen(cmd, cwd=GAME, stdout=stdout, stderr=subprocess.STDOUT)
        result['owned_pid'] = proc.pid
        try:
            if args.session_network:
                # Startup +commands may run before client GameUI registers its
                # test hook. Wait for the actual front-end and owned endpoint.
                if not wait_for_owned_listener(proc, console_port, args.startup_timeout):
                    raise RuntimeError('Owned netconsole unavailable for session bootstrap')
                if args.persistent_console:
                    persistent = PersistentConsole(password, console_port, proc)
                deadline = time.monotonic()+args.startup_timeout
                while time.monotonic()<deadline:
                    start = LOG.stat().st_size if LOG.exists() else 0
                    send('gameui_print_state', password)
                    if wait_for(start,'basepanel=ready',3,proc): break
                else: raise RuntimeError('GameUI did not initialize for session bootstrap')
                send(f'terror_pause_probe_start {mode} {args.session_network} {args.map}', password)
                if not wait_for(offset,f'PARITY_PAUSE_SESSION {mode} {args.session_network} {args.map}',20,proc):
                    raise RuntimeError('Real session bootstrap not accepted')
            # "Server Number" is emitted by CBaseClient::SendServerInfo only
            # for developer/multiplayer clients; it is not a listen-server
            # startup contract. Require the Director's map script AND an owned
            # netconsole before executing VScript queries instead.
            director_ready = wait_for(offset, "Initializing Director's script", args.startup_timeout, proc)
            result['startup'] = director_ready and wait_for_owned_listener(proc, console_port, 15)
            if not result['startup']:
                raise RuntimeError('Director script or owned netconsole did not initialize')
            if args.persistent_console and persistent is None:
                persistent = PersistentConsole(password, console_port, proc)
            query = ('script printl("PARITY_MODE "+Director.GetGameMode()+" BASE "+Director.GetGameModeBase()'
                     '+" SESSION "+("SessionState" in getroottable() ? SessionState.ModeName : "NONE"))')
            send(query, password)
            result['vm_query'] = wait_for(offset, 'PARITY_MODE '+mode+' BASE ', 15, proc)
            if args.transitions and not result['vm_query']:
                raise RuntimeError('Initial VScript game mode query did not answer')
            result['transitions'] = []
            for target in args.transitions:
                if not re.fullmatch(r'[a-z0-9_]+', target):
                    raise RuntimeError(f'Invalid transition mode: {target}')
                transition_offset = LOG.stat().st_size
                send('mp_gamemode ' + target, password)
                send('changelevel ' + args.map, password)
                changed = wait_for(transition_offset, "Initializing Director's script",
                                   args.startup_timeout, proc)
                if not changed or not wait_for_owned_listener(proc, console_port, 15):
                    raise RuntimeError(f'No Director restart after changing to {target}')
                send('script printl("PARITY_TRANSITION ' + target +
                     ' ACTUAL "+Director.GetGameMode()+" BASE "+Director.GetGameModeBase())', password)
                answered = wait_for(transition_offset,
                                    'PARITY_TRANSITION ' + target + ' ACTUAL ' + target + ' BASE ',
                                    15, proc)
                result['transitions'].append({'requested': target, 'director_restarted': changed,
                                              'mode_confirmed': answered})
                if not answered:
                    raise RuntimeError(f'Game mode {target} not preserved across changelevel')
            if args.exercise_ghost:
                if mode != 'versus' or args.transitions:
                    raise RuntimeError('Ghost test requires a fresh Versus session')
                send('sv_cheats 1; sb_all_bot_game 1; gameui_hide; hideconsole', password)
                # Director initialization precedes local player creation.
                for i in range(30):
                    ready=LOG.stat().st_size
                    send('script if(GetListenServerHost()!=null) printl("PARITY_GHOST_HOST_READY "+GetListenServerHost().GetTeam())',password)
                    if wait_for(ready,'PARITY_GHOST_HOST_READY ',2,proc): break
                    time.sleep(.5)
                else: raise RuntimeError('Versus host did not connect')
                def ghost_sample(tag):
                    start = LOG.stat().st_size
                    send('script ::pg <- GetListenServerHost()',password)
                    send('script if(pg!=null) printl("PARITY_GHOST '+tag+' "+Time()+" "+pg.GetTeam()+" "+pg.GetHealth()+" "+pg.IsGhost())',password)
                    send('script if(pg!=null) printl("PARITY_GHOST_EXTRA '+tag+' "+NetProps.GetPropFloat(pg,"m_flBecomeGhostAt")+" "+NetProps.GetPropInt(pg,"m_iObserverMode")+" "+pg.GetVelocity().Length())',password)
                    if not wait_for(start,'PARITY_GHOST_EXTRA '+tag+' ',8,proc):
                        raise RuntimeError('Ghost sample unavailable: '+tag)
                    data=read_since(start)
                    m=re.search(r'PARITY_GHOST '+tag+r' ([\d.eE+-]+) (\d+) (-?\d+) (true|false)',data)
                    extra=re.search(r'PARITY_GHOST_EXTRA '+tag+r' ([\d.eE+-]+) (\d+) ([\d.eE+-]+)',data)
                    if not m or not extra: raise RuntimeError('Malformed ghost sample: '+tag)
                    return dict(time=float(m[1]),team=int(m[2]),health=int(m[3]),ghost=m[4]=='true',deadline=float(extra[1]),observer=int(extra[2]),speed=float(extra[3]))
                def capture(tag):
                    name='parity_ghost_'+tag+'_'+secrets.token_hex(4)
                    send('jpeg '+name+' 95',password)
                    time.sleep(1)
                    files=list((game_dir/'screenshots').glob(name+'*.jpg'))
                    if files:
                        dest=OUT/(name+'.jpg'); shutil.copy2(files[0],dest)
                        result.setdefault('ghost_captures',[]).append(str(dest))
                samples=result['ghost_samples']={}
                for i in range(20):
                    samples['host']=ghost_sample('host')
                    if samples['host']['team'] in (2,3): break
                    time.sleep(1)
                send('director_force_versus_start; cmd jointeam 3',password)
                for i in range(35):
                    s=ghost_sample('entry'+str(i)); samples['entry']=s
                    if s['team']==3 and s['ghost']: break
                    time.sleep(1)
                else: raise RuntimeError('Host did not enter actual infected ghost state')
                capture('entry')
                send('+forward',password)
                try:
                    for i in range(4):
                        time.sleep(.25); samples['forward'+str(i)]=ghost_sample('forward'+str(i))
                finally: send('-forward',password)
                time.sleep(.4); samples['stop']=ghost_sample('stop')
                send('+duck; +forward',password)
                try:
                    time.sleep(.6); samples['duck']=ghost_sample('duck')
                finally: send('-duck; -forward',password)
                capture('ghost')
                result['ghost_entered']=True
                # Request materialization via real input, not a fabricated ghost flag.
                send('+attack',password); time.sleep(.3); send('-attack',password)
                samples['materialize']=ghost_sample('materialize')
                if samples['materialize']['ghost']:
                    raise RuntimeError('Spawn eligibility not satisfied in this location; no death cycle claimed')
                send('cmd kill',password)
                for i in range(45):
                    s=ghost_sample('death'+str(i)); samples['death'+str(i)]=s
                    if i in (1,7): capture('death'+str(i))
                    if s['ghost']: break
                    time.sleep(.8)
                result['ghost_death_cycle']=any(s['deadline']>=0 and not s['ghost'] for k,s in samples.items() if k.startswith('death')) and s['ghost']
                if not result['ghost_death_cycle']: raise RuntimeError('No real death-to-ghost cycle observed')
                capture('respawn')
            if args.exercise_round_loss:
                if mode not in ('coop', 'realism', 'versus', 'survival') or args.transitions:
                    raise RuntimeError('Round-loss probe requires a fresh supported mode')
                send('sv_cheats 1; sb_all_bot_game 1; gameui_hide; hideconsole', password)
                def sample_round(tag):
                    start=LOG.stat().st_size
                    send('script ::pr <- Entities.FindByClassname(null,"terror_gamerules")',password)
                    send('script if(pr!=null) printl("PARITY_ROUND '+tag+' "+Time()+" "+NetProps.GetPropFloat(pr,"m_flRoundEndTime")+" "+Director.AreTeamsFlipped())',password)
                    if not wait_for(start,'PARITY_ROUND '+tag+' ',8,proc): raise RuntimeError('Round state unavailable: '+tag)
                    m=re.search(r'PARITY_ROUND '+tag+r' ([\d.eE+-]+) ([\d.eE+-]+) (true|false)',read_since(start))
                    if not m:raise RuntimeError('Malformed round sample '+tag)
                    return dict(time=float(m[1]),end=float(m[2]),flipped=m[3]=='true')
                def count_survivors(tag):
                    start=LOG.stat().st_size
                    # Split commands at a safe size; every slot, including survivor_bot,
                    # is read via the player API rather than classname enumeration.
                    send('script ::paritySlot <- function(p) { if(p!=null) printl("PARITY_ROUND_PLAYER "+p.GetTeam()+" "+p.GetHealth()+" "+p.IsDead()+" "+p.IsIncapacitated()+" "+p.GetEntityIndex()) }',password)
                    for first in range(1,33,8):
                        indices=','.join(str(i) for i in range(first,first+8))
                        send('script foreach(i in ['+indices+']) paritySlot(PlayerInstanceFromIndex(i))',password)
                    send('script printl("PARITY_ROUND_PLAYER DONE '+tag+'")',password)
                    if not wait_for(start,'PARITY_ROUND_PLAYER DONE '+tag,8,proc):raise RuntimeError('Player enumeration timeout')
                    return [line.split() for line in re.findall(r'PARITY_ROUND_PLAYER (\d+ -?\d+ (?:true|false) (?:true|false) \d+)',read_since(start))]
                def wipe_survivors(people):
                    # Calls the live damage path twice per body (standing -> incap -> dead).
                    # No netprop writes, direct round-end commands or fabricated events.
                    for p in people:
                        if p[0]=='2' and p[2]=='false':
                            send('script ::ps <- PlayerInstanceFromIndex('+p[4]+')',password)
                            for k in range(2):send('script if(ps!=null && !ps.IsDead()) ps.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))',password)
                def round_capture(tag):
                    name='parity_round_'+mode+'_'+tag+'_'+secrets.token_hex(4)
                    send('jpeg '+name+' 95',password); time.sleep(.8)
                    for f in (game_dir/'screenshots').glob(name+'*.jpg'):
                        out=OUT/f.name;shutil.copy2(f,out);result.setdefault('round_captures',[]).append(str(out))
                for i in range(30):
                    start=LOG.stat().st_size
                    send('script if(GetListenServerHost()!=null) printl("PARITY_ROUND_HOST "+GetListenServerHost().GetTeam())',password)
                    if wait_for(start,'PARITY_ROUND_HOST ',2,proc):break
                    time.sleep(.5)
                else:raise RuntimeError('Round host unavailable')
                time.sleep(2)
                def register_round_events():
                    send('script ::parityRoundEvents <- { OnGameEvent_round_end=function(p){printl("PARITY_ROUND_END "+p.reason)}, OnGameEvent_round_start=function(p){printl("PARITY_ROUND_START")}, OnGameEvent_mission_lost=function(p){printl("PARITY_MISSION_LOST")} }',password)
                    send('script __CollectGameEventCallbacks(parityRoundEvents)',password)
                register_round_events()
                if mode=='versus': send('director_force_versus_start',password)
                if mode=='survival':send('survival_start',password)
                rounds=result['round_samples']=[]
                phases=2 if mode=='versus' else 1
                for half in range(phases):
                    for attempt in range(10):
                        players=count_survivors('before'+str(half)+'_'+str(attempt))
                        if sum(p[0]=='2' and p[2]=='false' for p in players)>=4:break
                        time.sleep(.5)
                    before=sample_round('before'+str(half))
                    living=sum(p[0]=='2' and p[2]=='false' and p[3]=='false' for p in players)
                    if living<4: raise RuntimeError('Four living survivors unavailable before actual round loss')
                    record={'before':before,'players_before':players};rounds.append(record)
                    start=LOG.stat().st_size
                    wipe_survivors(players)
                    if not wait_for(start,'PARITY_ROUND_END ',15,proc):raise RuntimeError('No actual round_end observed')
                    record['ended']=sample_round('ended'+str(half))
                    round_capture('ended'+str(half));time.sleep(3.2);round_capture('afterfade'+str(half))
                    if mode=='versus' and half==1:
                        record['round_events']=re.findall(r'PARITY_ROUND_END (\d+)',read_since(start));break
                    # Restart recreates VScript VM; callbacks installed in the old VM
                    # cannot be assumed to survive the new round_start dispatch.
                    # Require a real new Director initialization OR observed event,
                    # then read the actual post-restart state and living bodies.
                    deadline=time.monotonic()+35
                    while time.monotonic()<deadline:
                        data=read_since(start)
                        if 'PARITY_ROUND_START' in data or "Initializing Director's script" in data:break
                        if proc.poll() is not None:raise RuntimeError('Game exited during round restart')
                        time.sleep(.25)
                    else:raise RuntimeError('No actual round restart observed')
                    record['restart_event_callback']='PARITY_ROUND_START' in data
                    record['director_reinitialized']="Initializing Director's script" in data
                    time.sleep(2)
                    record['restarted']=sample_round('restarted'+str(half)); record['players_after']=count_survivors('after'+str(half))
                    record['mission_lost_count']=read_since(start).count('PARITY_MISSION_LOST')
                    record['round_events']=re.findall(r'PARITY_ROUND_END (\d+)',read_since(start))
                    round_capture('restarted'+str(half))
                    if record['restarted']['end']!=0 or not any(p[0]=='2' and p[2]=='false' and p[3]=='false' for p in record['players_after']):raise RuntimeError('Round state or survivors not reset')
                    if mode in ('coop','realism') and record['mission_lost_count']!=1:raise RuntimeError('mission_lost count differs from one')
                    if mode=='versus' and record['restarted']['flipped']==before['flipped']:raise RuntimeError('Versus did not exchange sides')
                    if mode=='versus':
                        register_round_events()
                        send('director_force_versus_start',password)
                result['round_loss_verified']=True
            if args.exercise_pause:
                if not args.session_network or args.transitions:
                    raise RuntimeError('Pause test requires an explicit offline/LAN session and no transitions')
                if f'PARITY_PAUSE_SESSION {mode} {args.session_network} {args.map}' not in read_since(offset):
                    raise RuntimeError('Actual matchmaking session startup was not observed')
                expected = args.session_network == 'offline'
                send('sv_cheats 1; director_stop; gameui_hide', password)
                def clock(stage):
                    start = LOG.stat().st_size
                    send('script printl("PARITY_PAUSE_CLOCK '+stage+' "+Time()+" "+Director.IsSinglePlayerGame())', password)
                    if not wait_for(start, 'PARITY_PAUSE_CLOCK '+stage+' ', 15, proc):
                        raise RuntimeError('Simulation clock query failed at '+stage)
                    m = re.search(r'PARITY_PAUSE_CLOCK '+stage+r' ([0-9.eE+-]+) (true|false)',read_since(start))
                    if not m:
                        raise RuntimeError('Malformed simulation clock at '+stage)
                    if (m[2]=='true') != expected:
                        raise RuntimeError('Director offline identity disagrees with actual session')
                    return float(m[1])
                def menu_state(stage, action=''):
                    start = LOG.stat().st_size
                    send('terror_pause_probe_menu'+(' '+action if action else ''), password)
                    if not wait_for(start, 'PARITY_PAUSE_MENU network=', 15, proc):
                        raise RuntimeError('GameUI menu query failed at '+stage)
                    m = re.search(r'PARITY_PAUSE_MENU network=(\S+) visible=(\d+) paused=(\d+) idle=(-?\d+) slots=(\d+)', read_since(start))
                    if not m:
                        raise RuntimeError('Malformed GameUI menu state at '+stage)
                    return {'network':m[1], 'visible':int(m[2]), 'paused':int(m[3]), 'idle':int(m[4]), 'slots':int(m[5])}
                # Wait for the actual local survivor (and not merely Director startup).
                for _ in range(25):
                    start = LOG.stat().st_size
                    send('script if(GetListenServerHost()!=null) printl("PARITY_PAUSE_HOST "+GetListenServerHost().GetTeam())',password)
                    if wait_for(start, 'PARITY_PAUSE_HOST 2', 2, proc): break
                else: raise RuntimeError('Pause test local survivor did not become ready')
                time.sleep(2)
                samples = result['pause_clock'] = {}
                samples['running_a'] = clock('running_a')
                time.sleep(2)
                samples['running_b'] = clock('running_b')
                send('gameui_activate', password)
                time.sleep(2)
                result['pause_menu_open'] = menu_state('open')
                samples['menu_a'] = clock('menu_a')
                time.sleep(2)
                samples['menu_b'] = clock('menu_b')
                if args.exercise_idle:
                    result['idle_menu_before'] = menu_state('idle_before','try_idle')
                    time.sleep(1)
                    result['idle_menu_after'] = menu_state('idle_after')
                send('gameui_hide', password)
                time.sleep(2)
                result['pause_menu_closed'] = menu_state('closed')
                samples['resumed_a'] = clock('resumed_a')
                time.sleep(2)
                samples['resumed_b'] = clock('resumed_b')
                opened, closed = result['pause_menu_open'], result['pause_menu_closed']
                delta = samples['menu_b']-samples['menu_a']
                result['pause_simulation_verified'] = (opened['visible']==1 and opened['paused']==int(expected) and
                    closed['visible']==0 and closed['paused']==0 and opened['slots']>=4 and
                    opened['network'].lower()==args.session_network.lower() and
                    samples['running_b']-samples['running_a']>.5 and samples['resumed_b']-samples['resumed_a']>.5 and
                    (abs(delta)<.1 if expected else delta>.5))
                if not result['pause_simulation_verified']:
                    raise RuntimeError('Pause/menu/clock transition failed; inspect recorded samples')
                if args.exercise_idle:
                    result['idle_menu_rejected'] = (result['idle_menu_before']['idle']==0 and result['idle_menu_after']['visible']==1)
                    if not result['idle_menu_rejected']:
                        raise RuntimeError('Solo AFK menu did not remain disabled')
            if args.exercise_idle:
                if mode != 'coop' or args.transitions:
                    raise RuntimeError('Idle exercise requires a fresh Coop-only session')
                send('sv_cheats 1; director_stop', password)
                idle_offset = LOG.stat().st_size
                # A live host, one human and at least one bot are required.
                # Cbuf treats semicolons as separate console commands, even in
                # inline Squirrel. Sample each occupied player slot without them.
                def idle_sample(stage):
                    start = LOG.stat().st_size
                    tag = 'PARITY_IDLE_'+stage
                    send('script if(GetListenServerHost()!=null) printl("'+tag+' HOST "+GetListenServerHost().GetTeam()+" "+GetListenServerHost().GetHealth()+" "+GetListenServerHost().IsIncapacitated())',password)
                    slots = ','.join(str(i) for i in range(1,65))
                    send('script foreach(i in ['+slots+']) if(PlayerInstanceFromIndex(i)!=null) printl("'+tag+' SLOT "+i+" "+PlayerInstanceFromIndex(i).GetTeam()+" "+IsPlayerABot(PlayerInstanceFromIndex(i)))',password)
                    send('script printl("'+tag+' DONE")',password)
                    if not wait_for(start, tag+' DONE', 10, proc):
                        return None
                    data = read_since(start)
                    host = re.search(tag+r' HOST (\d+) (\d+) (false|true)', data)
                    players = re.findall(tag+r' SLOT (\d+) (\d+) (false|true)', data)
                    if not host or not players:
                        return None
                    humans = sum(team=='2' and bot=='false' for _,team,bot in players)
                    bots = sum(team=='2' and bot=='true' for _,team,bot in players)
                    return int(host[1]),int(host[2]),humans,bots,host[3]=='true'
                def eligible(state):
                    return state is not None and state[0]==2 and state[1]>0 and state[2]==1 and state[3]>0 and not state[4]
                initial = None
                for _ in range(15):
                    initial = idle_sample('BEFORE')
                    if eligible(initial):
                        break
                    time.sleep(1)
                if not eligible(initial):
                    raise RuntimeError('No eligible solo human survivor with bots')
                result['idle_before'] = initial
                send('cmd go_away_from_keyboard', password)
                time.sleep(2)
                result['idle_after_command'] = idle_sample('COMMAND')
                if not eligible(result['idle_after_command']):
                    raise RuntimeError('Solo survivor changed state after AFK console command')
                # Explicitly target the actual host, independent of netconsole command-client context.
                send('script EntFireByHandle(GetListenServerHost(),"GoAwayFromKeyboard","",0,GetListenServerHost(),GetListenServerHost())', password)
                time.sleep(2)
                result['idle_after_input'] = idle_sample('INPUT')
                result['idle_solo_rejected'] = eligible(result['idle_after_input'])
                if not result['idle_solo_rejected']:
                    raise RuntimeError('Solo survivor changed state after AFK entity input')
            if args.exercise_survival or args.exercise_survival_cycle:
                if mode != 'survival' or args.transitions:
                    raise RuntimeError('Survival exercise requires a fresh survival-only session')
                if args.survival_solo_death and (not args.exercise_survival_cycle or args.session_network != 'offline'):
                    raise RuntimeError('Solo death requires --exercise-survival-cycle and --session-network offline')
                # The official L4D2 modevents.res declares survival_round_start.
                # Retain our listener table so VScript does not collect its callback.
                send('script ::paritySurvivalEvents <- { OnGameEvent_survival_round_start = '
                     'function(params) { printl("PARITY_SURVIVAL_EVENT START") } }', password)
                send('script __CollectGameEventCallbacks(paritySurvivalEvents)', password)
                ready_offset = LOG.stat().st_size
                send('script printl("PARITY_SURVIVAL_LISTENER_READY")', password)
                if not wait_for(ready_offset, 'PARITY_SURVIVAL_LISTENER_READY', 10, proc):
                    raise RuntimeError('Survival event listener did not initialize')
                send('sv_cheats 1', password)
                if args.exercise_survival_cycle:
                    send('sb_all_bot_game 1; gameui_hide; hideconsole', password)
                    for _ in range(30):
                        ready = LOG.stat().st_size
                        send('script if(GetListenServerHost()!=null) printl("PARITY_SURVIVAL_HOST "+GetListenServerHost().GetTeam())', password)
                        if wait_for(ready, 'PARITY_SURVIVAL_HOST ', 2, proc):
                            break
                        time.sleep(.5)
                    else:
                        raise RuntimeError('Survival host unavailable')
                    def survival_sample(tag):
                        start = LOG.stat().st_size
                        send('script ::pr <- Entities.FindByClassname(null,"terror_gamerules")', password)
                        send('script ::pm <- Entities.FindByClassname(null,"terror_player_manager")', password)
                        send('script ::ph <- GetListenServerHost()', password)
                        send('script if(pr!=null) printl("PARITY_SURVIVAL_CLOCK '+tag+' "+Time()+" "+NetProps.GetPropFloat(pr,"m_flRoundStartTime")+" "+NetProps.GetPropFloat(pr,"m_flRoundEndTime"))', password)
                        send('script if(pr!=null && pm!=null && ph!=null) printl("PARITY_SURVIVAL_RECORD '+tag+' "+NetProps.GetPropFloat(pr,"m_flTeamBestRoundTime")+" "+NetProps.GetPropFloatArray(pm,"m_flSurvivalRecordTime",ph.GetEntityIndex()))', password)
                        if not wait_for(start, 'PARITY_SURVIVAL_RECORD '+tag+' ', 8, proc):
                            raise RuntimeError('Survival state unavailable: '+tag)
                        data=read_since(start)
                        a=re.search(r'PARITY_SURVIVAL_CLOCK '+tag+r' ([\d.eE+-]+) ([\d.eE+-]+) ([\d.eE+-]+)',data)
                        b=re.search(r'PARITY_SURVIVAL_RECORD '+tag+r' ([\d.eE+-]+) ([\d.eE+-]+)',data)
                        if not a or not b:
                            raise RuntimeError('Malformed Survival sample: '+tag)
                        return dict(time=float(a[1]),start=float(a[2]),end=float(a[3]),team_best=float(b[1]),player_record=float(b[2]))
                    def survival_capture(tag):
                        name='parity_survival_'+tag+'_'+secrets.token_hex(4)
                        send('jpeg '+name+' 95',password)
                        time.sleep(.8)
                        for f in (game_dir/'screenshots').glob(name+'*.jpg'):
                            out=OUT/f.name; shutil.copy2(f,out); result.setdefault('survival_captures',[]).append(str(out))
                    result['survival_samples']={'setup':survival_sample('setup')}
                    survival_capture('setup')
                start_offset = LOG.stat().st_size
                send('survival_start', password)
                result['survival_start_command'] = wait_for(
                    start_offset, 'Survival round started.', 15, proc)
                result['survival_round_start_event'] = wait_for(
                    start_offset, 'PARITY_SURVIVAL_EVENT START', 15, proc)
                if not result['survival_start_command'] or not result['survival_round_start_event']:
                    raise RuntimeError('Native Survival start command/event was not observed')
                if args.exercise_survival_cycle:
                    samples=result['survival_samples']
                    samples['started']=survival_sample('started')
                    time.sleep(9)
                    samples['active']=survival_sample('active')
                    survival_capture('active')
                    if samples['started']['start'] <= 0 or samples['active']['start'] != samples['started']['start'] or samples['active']['time']-samples['started']['time'] < 5:
                        raise RuntimeError('Survival clock did not advance from stable start')
                    loss=LOG.stat().st_size
                    # Use live damage; no synthetic scores or round-end event.
                    send('script ::survivalDamage <- function(p) { if(p!=null && p.GetTeam()==2 && !p.IsDead()) p.TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn")) }',password)
                    if args.survival_solo_death:
                        for _ in range(2):
                            send('script survivalDamage(GetListenServerHost())', password)
                        time.sleep(.5)
                    else:
                        for _ in range(2):
                            for first in range(1,33,8):
                                indices=','.join(str(i) for i in range(first,first+8))
                                send('script foreach(i in ['+indices+']) survivalDamage(PlayerInstanceFromIndex(i))',password)
                                time.sleep(.5)
                    for i in range(15):
                        end=survival_sample('ending'+str(i))
                        if end['end']>0 and end['team_best']>0:
                            break
                        time.sleep(.3)
                    else:
                        raise RuntimeError('Real Survival end clock and record not observed')
                    if args.survival_solo_death:
                        sample_offset = LOG.stat().st_size
                        indices = ','.join(str(i) for i in range(1, 33))
                        send('script ::survivalCheckBot <- function(p) { if(p!=null && '
                             'p.GetTeam()==2 && !p.IsDead() && p!=GetListenServerHost()) '
                             'printl("PARITY_SURVIVAL_SOLO_DEATH "+p.GetEntityIndex()) }', password)
                        send('script if(Director.IsSinglePlayerGame() && GetListenServerHost().IsDead()) '
                             'foreach(i in ['+indices+']) survivalCheckBot(PlayerInstanceFromIndex(i))',
                             password)
                        result['survival_solo_death_verified'] = wait_for(
                            sample_offset, 'PARITY_SURVIVAL_SOLO_DEATH', 8, proc)
                        if not result['survival_solo_death_verified']:
                            raise RuntimeError('Offline host death with a living teammate was not observed')
                    time.sleep(1.2)
                    samples['ended']=survival_sample('ended')
                    survival_capture('results')
                    if samples['ended']['team_best'] <= 0 or samples['ended']['player_record'] <= 0:
                        raise RuntimeError('Survival record not committed')
                    if not wait_for(loss,"Initializing Director's script",40,proc):
                        raise RuntimeError('Survival restart not observed')
                    time.sleep(3)
                    samples['restarted']=survival_sample('restarted')
                    survival_capture('restarted')
                    if samples['restarted']['start'] != 0 or samples['restarted']['end'] != 0:
                        raise RuntimeError('Survival clock not reset')
                    if abs(samples['restarted']['team_best']-samples['ended']['team_best']) > .1 or abs(samples['restarted']['player_record']-samples['ended']['player_record']) > .1:
                        raise RuntimeError('Survival results delay changed the committed record')
                    result['survival_cycle_verified']=True
            if args.input_io:
                send('sv_cheats 1', password)
                send('script ::parityIO <- SpawnEntityFromTable("logic_branch",{targetname="parity_io_probe_branch",InitialValue=0})', password)
                def io_sample(label):
                    send(f'script printl("PARITY_IO_SAMPLE {label} "+NetProps.GetPropBool(parityIO,"DataMap.m_bInValue"))', password)
                    if not wait_for(offset, f'PARITY_IO_SAMPLE {label} ', 10, proc):
                        raise RuntimeError(f'Missing I/O sample {label}')
                io_sample('initial')
                send('terror_probe_direct_input', password)
                if not wait_for(offset, 'PARITY_IO_DIRECT_ACCEPTED ', 10, proc):
                    raise RuntimeError('Direct diagnostic unavailable')
                io_sample('direct')
                send('script EntFireByHandle(parityIO,"SetValue","0",0,null,null)', password)
                time.sleep(1)
                io_sample('queued')
            if args.netprop_io_contract:
                # A real script VM on a real campaign map, using disposable
                # entities. Do not infer client replication from server readback.
                send('sv_cheats 1', password)
                for attempt in range(24):
                    mark = LOG.stat().st_size
                    send('script if(GetListenServerHost()!=null) printl("PARITY_API_HOST_READY "+GetListenServerHost().GetTeam())', password)
                    if wait_for(mark, 'PARITY_API_HOST_READY ', 2, proc):
                        break
                else:
                    raise RuntimeError('No real host for API contract probe')
                send('script ::apiHost <- GetListenServerHost()', password)
                send('script ::apiRules <- Entities.FindByClassname(null,"terror_gamerules")', password)
                send('script ::apiSource <- SpawnEntityFromTable("logic_branch",{targetname="parity_api_source",InitialValue=0})', password)
                send('script ::apiTarget <- SpawnEntityFromTable("logic_branch",{targetname="parity_api_target",InitialValue=0})', password)

                def api_read(label, expression):
                    mark = LOG.stat().st_size
                    send('script printl("PARITY_API_'+label+' "+('+expression+'))', password)
                    if not wait_for(mark, 'PARITY_API_'+label+' ', 12, proc):
                        raise RuntimeError('Missing VScript API result '+label)
                    matched = re.search(r'^PARITY_API_'+re.escape(label)+r' (.+?)\s*$', read_since(mark), re.M)
                    if not matched:
                        raise RuntimeError('Malformed VScript API result '+label)
                    return matched[1].strip()

                api = result['netprop_io_samples'] = {}
                api['owner_type'] = api_read('OWNER_TYPE', 'NetProps.GetPropType(apiHost,"m_hOwnerEntity")')
                api['team_type'] = api_read('TEAM_TYPE', 'NetProps.GetPropType(apiHost,"m_iTeamNum")')
                api['round_array_type'] = api_read('ROUND_ARRAY_TYPE', 'NetProps.GetPropType(apiRules,"m_flTeamRoundTime")')
                api['round_array_count'] = api_read('ROUND_ARRAY_COUNT', 'NetProps.GetPropArraySize(apiRules,"m_flTeamRoundTime")')
                api['initial_value'] = api_read('INITIAL', 'NetProps.GetPropBool(apiTarget,"DataMap.m_bInValue")')
                send('script NetProps.SetPropBool(apiTarget,"DataMap.m_bInValue",true)', password)
                api['bool_written'] = api_read('BOOL_WRITE', 'NetProps.GetPropBool(apiTarget,"DataMap.m_bInValue")')
                send('script NetProps.SetPropInt(apiTarget,"DataMap.m_bInValue",0)', password)
                api['int_written'] = api_read('INT_WRITE', 'NetProps.GetPropInt(apiTarget,"DataMap.m_bInValue")')

                api['ontrue_exists'] = api_read('HAS_OUTPUT', 'EntityOutputs.HasOutput(apiSource,"OnTrue")')
                send('script EntityOutputs.AddOutput(apiSource,"OnTrue","parity_api_target","SetValue","1",0.3,1)', password)
                api['connected_count'] = api_read('OUTPUT_COUNT', 'EntityOutputs.GetNumElements(apiSource,"OnTrue")')
                # Native logic_branch.SetValue mutates silently; SetValueTest
                # explicitly fires OnTrue/OnFalse and tests the connected I/O.
                send('script EntFireByHandle(apiSource,"SetValueTest","1",0,null,null)', password)
                time.sleep(1)
                api['delayed_dispatch'] = api_read('DELAYED', 'NetProps.GetPropBool(apiTarget,"DataMap.m_bInValue")')
                send('script apiTarget.SetContext("parityPermanent","stay",0)', password)
                time.sleep(1)
                api['context_zero'] = api_read('CONTEXT_ZERO', 'apiTarget.GetContext("parityPermanent")')
                result['netprop_io_verified'] = (
                    api['owner_type'] == 'integer' and api['team_type'] == 'integer'
                    and api['round_array_type'] == 'array'
                    and int(api['round_array_count']) >= 2
                    and api['initial_value'] == 'false' and api['bool_written'] == 'true'
                    and api['int_written'] == '0'
                    and api['ontrue_exists'] == 'true' and int(api['connected_count']) == 1
                    and api['delayed_dispatch'] == 'true'
                    and api['context_zero'] == 'stay')
                if not result['netprop_io_verified']:
                    raise RuntimeError('Live VScript/NetProps/Entity I/O contract mismatch: '+repr(api))
            if args.audit:
                send('terror_vscript_compile_audit', password)
                result['audit_reported'] = wait_for(offset, '[VScript audit] compiled=', 30, proc)
            if args.brush_io or args.campaign_io:
                send('sv_cheats 1; director_stop; changelevel_inhibit 1', password)
                for _ in range(20):
                    send('script if (GetListenServerHost()!=null) printl("CAMPAIGN_HOST "+GetListenServerHost().GetTeam())', password)
                    if 'CAMPAIGN_HOST 2' in read_since(offset):
                        break
                    time.sleep(1)
                else:
                    raise RuntimeError('Survivor not ready')
                def fire(name, input_name, value=''):
                    send(f'script EntFireByHandle(Entities.FindByName(null,"{name}"),"{input_name}","{value}",0,GetListenServerHost(),null)', password)
                def script(line):
                    send('script '+line,password)
                def sample_vector(label, expr):
                    # Format scalar coordinates rather than depending on Vector.tostring.
                    script(f'printl("CAMPAIGN_VEC {label} "+({expr}).x+" "+({expr}).y+" "+({expr}).z)')
                if args.brush_io:
                    linear = 'red_target_1_movelinear'
                    rot = 'carousel_rotating'
                    script(f'::camLinear <- Entities.FindByName(null,"{linear}")')
                    script(f'::camRot <- Entities.FindByName(null,"{rot}")')
                    script('printl("CAMPAIGN_BRUSHES "+camLinear+" "+camRot)')
                    fire(linear,'Close')
                    time.sleep(4)
                    sample_vector('linear_initial','camLinear.GetOrigin()')
                    fire(linear,'ResetPosition','0.5')
                    time.sleep(.5)
                    sample_vector('linear_reset','camLinear.GetOrigin()')
                    script('printl("CAMPAIGN_FRACTION "+NetProps.GetPropFloat(camLinear,"DataMap.m_flStartPosition"))')
                    fire(linear,'Open')
                    time.sleep(4)
                    sample_vector('linear_open','camLinear.GetOrigin()')
                    fire(linear,'Close')
                    time.sleep(4)
                    sample_vector('linear_closed','camLinear.GetOrigin()')
                    script('::camTarget <- SpawnEntityFromTable("info_target",{targetname="parity_brush_target",origin=camLinear.GetOrigin()+Vector(16,0,0)})')
                    sample_vector('linear_target','camTarget.GetOrigin()')
                    fire(linear,'TeleportToTarget','parity_brush_target')
                    time.sleep(.5)
                    sample_vector('linear_teleport','camLinear.GetOrigin()')
                    fire(rot,'Start')
                    time.sleep(2)
                    sample_vector('rot_moved','camRot.GetAngles()')
                    fire(rot,'SnapToStartPos')
                    time.sleep(.4)
                    sample_vector('rot_snap','camRot.GetAngles()')
                    sample_vector('rot_start','NetProps.GetPropVector(camRot,"DataMap.m_angStart")')
                if args.campaign_io:
                    door = 'checkpoint_entrance'
                    script(f'::camDoor <- Entities.FindByName(null,"{door}")')
                    script('::camCheckpoint <- Entities.FindByName(null,"c1m2_c1m3_changelevel")')
                    script('::camPP <- Entities.FindByName(null,"fx_settings_interior")')
                    script('printl("CAMPAIGN_TARGETS "+camDoor+" "+camCheckpoint+" "+camPP)')
                    sample_vector('checkpoint_door', 'camDoor.GetOrigin()')
                    # InfoChangelevel schedules its first checkpoint think at
                    # 10 seconds plus entity-index jitter. Observe the authored
                    # open state after that think, before changing the door.
                    for _ in range(45):
                        script('if (Time()>12) printl("CAMPAIGN_CHECKPOINT_READY")')
                        if wait_for(offset, 'CAMPAIGN_CHECKPOINT_READY', 1, proc):
                            break
                    else:
                        raise RuntimeError('Checkpoint initial think not ready')
                    def door_sample(label):
                        script(f'printl("CAMPAIGN_DOOR {label} "+NetProps.GetPropInt(camDoor,"DataMap.m_eDoorState")+" "+NetProps.GetPropBool(camCheckpoint,"DataMap.m_bCheckpointDoorOpen"))')
                        if not wait_for(offset, 'CAMPAIGN_DOOR '+label+' ', 10, proc):
                            raise RuntimeError('Missing checkpoint door sample '+label)
                    door_sample('initial')
                    fire(door,'Unlock')
                    fire(door,'PlayerClose')
                    time.sleep(3)
                    door_sample('closed')
                    fire(door,'PlayerClose')
                    time.sleep(1)
                    door_sample('closed_repeat')
                    fire(door,'PlayerOpen')
                    time.sleep(3)
                    door_sample('opened')
                    fire(door,'PlayerClose')
                    time.sleep(3)
                    door_sample('player_closed')
                    script('EntFireByHandle(camPP,"SetGrainStrength","0.375",0,null,null)')
                    script('EntFireByHandle(camPP,"SetTopVignetteStrength","0.625",0,null,null)')
                    time.sleep(.5)
                    script('printl("CAMPAIGN_PP "+NetProps.GetPropFloatArray(camPP,"m_flPostProcessParameters",10)+" "+NetProps.GetPropFloatArray(camPP,"m_flPostProcessParameters",11))')
                    script('::camHost <- GetListenServerHost()')
                    sample_vector('spawn_initial','camHost.GetOrigin()')
                    script('camHost.SetOrigin(camHost.GetOrigin()+Vector(48,0,0))')
                    sample_vector('spawn_displaced','camHost.GetOrigin()')
                    script('EntFireByHandle(Entities.FindByClassname(null,"info_director"),"RefreshInitialSpawnPositions","",0,camHost,null)')
                    time.sleep(.5)
                    sample_vector('spawn_refreshed','camHost.GetOrigin()')
            if args.fog_visual:
                send('sv_cheats 1; director_stop; god; hideconsole', password)
                time.sleep(5)
                send('script EntFireByHandle(GetListenServerHost(),"SetFogController","fog_storm",0,null,null)', password)
                send('noclip; setpos 3843 -1659 500; setang -75 0 0; cl_drawhud 0; r_drawviewmodel 0; hideconsole', password)
                time.sleep(3)
                captures = []
                for factor in (0, 1, 0):
                    send('ent_fire fog_storm Set2DSkyboxFogFactor '+str(factor), password)
                    time.sleep(2)
                    name = 'mapio_sky_'+secrets.token_hex(6)+'_'+str(factor)
                    send('jpeg '+name+' 95', password)
                    time.sleep(2)
                    candidates = list((GAME/'left4dead3/screenshots').glob(name+'*.jpg'))
                    if candidates:
                        dest = OUT/(name+'.jpg')
                        shutil.copy2(candidates[0], dest)
                        captures.append({'factor':factor, 'file':str(dest)})
                result['visual_captures'] = captures
                result['visual_parity'] = 'unverified'
            if args.map_io:
                send('sv_cheats 1; director_stop; god; hideconsole', password)
                time.sleep(3)
                send('script printl("MAPIO_TARGETS "+Entities.FindByName(null,"fog_storm")+" "+Entities.FindByName(null,"tonemap_global"))', password)
                if not wait_for(offset, 'MAPIO_TARGETS ', 10, proc):
                    raise RuntimeError('Map I/O targets unavailable')
                def fog_sample(label):
                    entity = 'Entities.FindByName(null,"fog_storm")'
                    send('script printl("MAPIO_FOG '+label+' "+NetProps.GetPropFloat('+entity+',"m_fog.skyboxFogFactor")+" "+NetProps.GetPropFloat('+entity+',"m_fog.skyboxFogFactorLerpTo")+" "+NetProps.GetPropFloat('+entity+',"m_fog.maxdensity"))', password)
                def fog_input(name, value=''):
                    send('script EntFireByHandle(Entities.FindByName(null,"fog_storm"),"'+name+'","'+value+'",0,null,null)', password)
                fog_sample('initial')
                fog_input('Set2DSkyboxFogFactor','0.25')
                time.sleep(0.5)
                fog_sample('direct')
                fog_input('Set2DSkyboxFogFactorLerpTo','0.75')
                fog_input('StartFogTransition')
                time.sleep(0.5)
                fog_sample('pending')
                time.sleep(6)
                fog_sample('committed')
                # These are real map-authored relays, not substitute VScript events.
                send('ent_fire relay_storm_blendin Trigger', password)
                time.sleep(6)
                fog_sample('storm_in')
                send('ent_fire relay_storm_blendout Trigger', password)
                time.sleep(6)
                fog_sample('storm_out')
                send('script EntFireByHandle(Entities.FindByName(null,"tonemap_global"),"SetTonemapScale","0.5",0,null,null)', password)
                time.sleep(0.5)
                send('script printl("MAPIO_TONE direct "+Convars.GetFloat("mat_hdr_tonemapscale"))', password)
                send('script EntFireByHandle(Entities.FindByName(null,"tonemap_global"),"BlendTonemapScale","1.0 3",0,null,null)', password)
                time.sleep(1)
                send('script printl("MAPIO_TONE blend "+Convars.GetFloat("mat_hdr_tonemapscale"))', password)
                time.sleep(3)
                send('script printl("MAPIO_TONE committed "+Convars.GetFloat("mat_hdr_tonemapscale"))', password)
            if args.panic:
                # The campaign/brush/fog probes disable automatic population.
                # Restore it before evaluating panic admission in the same run.
                if args.campaign_io or args.brush_io or args.fog_visual or args.map_io:
                    send('director_start', password)
                    time.sleep(1)
                send('sv_cheats 1; z_debug_mob_spawn 1; director_debug 1', password)
                for _ in range(20):
                    send('script if (GetListenServerHost()!=null) printl("PARITY_PANIC_HOST "+GetListenServerHost().GetTeam())', password)
                    if wait_for(offset, 'PARITY_PANIC_HOST 2', 1, proc):
                        break
                else:
                    raise RuntimeError('Survivor not ready for panic test')
                send('script if (Entities.FindByClassname(null,"info_director")!=null) printl("PARITY_PANIC_TARGET "+Entities.FindByClassname(null,"info_director"))', password)
                if not wait_for(offset, 'PARITY_PANIC_TARGET ', 10, proc):
                    raise RuntimeError('No info_director target')

                # Retain the listener table because the VM stores weak refs.
                send('script ::parityPanicEvents <- { OnGameEvent_panic_event_finished = function(params) { printl("PARITY_PANIC_FINISHED") } }', password)
                send('script __CollectGameEventCallbacks(parityPanicEvents)', password)
                send('script printl("PARITY_PANIC_LISTENER_READY")', password)
                if not wait_for(offset, 'PARITY_PANIC_LISTENER_READY', 10, proc):
                    raise RuntimeError('No panic completion event listener')

                def panic_sample(label):
                    send('terror_probe_panic_state '+label, password)
                    if not wait_for(offset, 'PARITY_PANIC_STATE '+label+' ', 10, proc):
                        raise RuntimeError('Missing panic state diagnostic '+label)
                    state = classify_panic(read_since(offset))['panic_samples']
                    if not state or state[-1]['label'] != label:
                        raise RuntimeError('Malformed panic state diagnostic '+label)
                    return state[-1]

                baseline = panic_sample('baseline')
                if (baseline['stage'] != 4 or baseline['pending'] != 0 or not baseline['enabled']
                        or baseline['limit'] <= 0 or baseline['live'] > baseline['limit']):
                    raise RuntimeError('Panic requires idle Director and positive common cap')
                send('script EntFireByHandle(Entities.FindByClassname(null,"info_director"),"ForcePanicEvent","",0,null,null)', password)
                result['panic_requested'] = True
                started = time.monotonic()
                deadline = started + args.panic_timeout
                admitted = False
                assisted = False
                n = 0
                state = baseline
                last_control = float('-inf')
                while time.monotonic() < deadline:
                    # Never alter the common limit or pending queue. Remove
                    # only live common entities to free capacity after the
                    # unassisted observation period; the Director must refill it.
                    if (admitted and time.monotonic()-started >= args.panic_natural_seconds
                            and time.monotonic()-last_control >= 6
                            and state['stage'] == 2 and state['pending'] > 0 and state['live'] > 0):
                        assisted = True
                        last_control = time.monotonic()
                        send(f'echo PARITY_PANIC_CONTROL drain_{n}; ent_fire infected Kill', password)
                    time.sleep(2)
                    state = panic_sample(f'{"drain" if assisted else "natural"}_{n}')
                    n += 1
                    if state['stage'] == 2 and state['pending'] > 0:
                        admitted = True
                    if admitted and state['stage'] == 4:
                        break
                send('director_report', password)
            if args.finale:
                send('sv_cheats 1', password)
                # Server Number is printed before the local player finishes joining.
                # Never cache the host handle until its actual player bindings work.
                for attempt in range(20):
                    send('script if (GetListenServerHost()!=null) printl("PARITY_HOST_READY "+GetListenServerHost().GetTeam())', password)
                    if 'PARITY_HOST_READY 2' in read_since(offset):
                        break
                    time.sleep(1)
                else:
                    raise RuntimeError('Listen-server survivor not ready for finale health test')
                send('script ::parityPlayer <- GetListenServerHost()', password)
                send('script ::parityFinale <- Entities.FindByClassname(null,"trigger_finale")', password)
                send('script printl("PARITY_FINALE_TARGET "+parityFinale+" TEAM "+parityPlayer.GetTeam())', password)
                time.sleep(2)
                send('script EntFireByHandle(parityFinale,"ForceFinaleStart","",0,parityPlayer,null)', password)
                time.sleep(2)
                for stage, input_name in [('ready','FinaleEscapeVehicleReadyForSurvivors'),('departure','FinaleEscapeForceSurvivorPositions')]:
                    send(f'script EntFireByHandle(parityFinale,"{input_name}","",0,parityPlayer,null)', password)
                    time.sleep(2)
                    send('script parityPlayer.SetHealth(100)', password)
                    send(f'script printl("PARITY_HEALTH {stage} before="+parityPlayer.GetHealth())', password)
                    send('script parityPlayer.TakeDamage(10,0,Entities.FindByClassname(null,"worldspawn"))', password)
                    send(f'script printl("PARITY_HEALTH {stage} after="+parityPlayer.GetHealth()+" incap="+parityPlayer.IsIncapacitated())', password)
                send('script EntFireByHandle(parityFinale,"FinaleEscapeFinished","",0,parityPlayer,null)', password)
                time.sleep(3)
            time.sleep(1)
        except Exception as exc:
            result['error'] = str(exc)
        finally:
            if persistent is not None:
                result['console_peer_failure'] = persistent.failure
                persistent.close()
            result['process_exit_before_cleanup'] = proc.poll()
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=15)
            data = read_since(offset)
            if args.input_io:
                result.update(classify_input_io(data, game_dir))
            prefix.with_suffix('.log').write_text(data, encoding='utf-8')
            result['markers'] = [line for line in data.splitlines() if any(s in line for s in (
                'PARITY_MODE ', 'PARITY_HEALTH ', 'PARITY_FINALE_TARGET ', 'PARITY_PANIC_', 'PARITY_IDLE_', 'PARITY_PAUSE_', 'PARITY_GHOST ', 'MAPIO_', 'CAMPAIGN_', 'ScriptMode loaded', '[VScript audit]', 'AN ERROR HAS OCCURED',
                'FAILED to compile', 'Error running script', 'spawn retry', 'SpawnMob(', 'StartPanicEvent'))]
            if args.panic:
                result.update(classify_panic(data))
            if args.finale:
                health = {stage: {} for stage in ('ready','departure')}
                for stage,phase,value in re.findall(r'PARITY_HEALTH (ready|departure) (before|after)=(\d+)',data):
                    health[stage][phase] = int(value)
                result['finale_health'] = health
                result['finale_protection'] = all(len(x)==2 for x in health.values()) and health['ready']['after'] < health['ready']['before'] and health['departure']['after'] == health['departure']['before']
            if args.map_io:
                number = r'(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)'
                fog = {label: tuple(map(float, (current, target, density))) for label,current,target,density in re.findall(r'MAPIO_FOG (\w+) '+number+' '+number+' '+number,data)}
                tone = {label: float(value) for label,value in re.findall(r'MAPIO_TONE (\w+) '+number,data)}
                result['fog_samples'] = fog
                result['tonemap_samples'] = tone
                required = ('initial','direct','pending','committed','storm_in','storm_out')
                result['fog_io'] = all(k in fog for k in required) and abs(fog['direct'][0]-.25)<.01 and abs(fog['direct'][2]-fog['initial'][2])<.01 and abs(fog['pending'][1]-.75)<.01 and abs(fog['committed'][0]-.75)<.01
                result['storm_io'] = all(k in fog for k in ('storm_in','storm_out')) and abs(fog['storm_in'][0]-1)<.01 and abs(fog['storm_out'][0])<.01
                result['tonemap_io'] = all(k in tone for k in ('direct','blend','committed')) and abs(tone['direct']-.5)<.01 and .5<tone['blend']<1 and abs(tone['committed']-1)<.01
            if args.brush_io or args.campaign_io:
                num = r'(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)'
                vectors = {label:tuple(map(float,(x,y,z))) for label,x,y,z in re.findall(r'CAMPAIGN_VEC (\w+) '+num+' '+num+' '+num,data)}
                result['campaign_vectors'] = vectors
                def dist(a,b): return math.dist(vectors[a],vectors[b])
                if args.brush_io:
                    labels = ('linear_initial','linear_reset','linear_open','linear_closed','linear_target','linear_teleport','rot_moved','rot_snap','rot_start')
                    fraction = re.search(r'CAMPAIGN_FRACTION '+num,data)
                    result['brush_io'] = bool(all(k in vectors for k in labels) and fraction and abs(float(fraction[1])-.5)<.01 and dist('linear_initial','linear_reset')<1 and dist('linear_open','linear_closed')>10 and dist('linear_target','linear_teleport')<2 and dist('rot_snap','rot_start')<3)
                if args.campaign_io:
                    pp = re.search(r'CAMPAIGN_PP '+num+' '+num,data)
                    result.update(classify_checkpoint_io(data))
                    result['postprocess_io'] = bool(pp and abs(float(pp[1])-.375)<.01 and abs(float(pp[2])-.625)<.01)
                    result['refresh_io'] = bool(all(k in vectors for k in ('spawn_initial','spawn_displaced','spawn_refreshed')) and dist('spawn_displaced','spawn_refreshed')>10)
            prefix.with_suffix('.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps(result, ensure_ascii=True), flush=True)
    return result


if __name__ == '__main__':
    args = parser.parse_args()
    GAME = args.game_root.resolve()
    results = [probe(mode) for mode in args.modes]
    (OUT/f'parity_{args.label}_summary.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
    raise SystemExit(any(not r['startup'] or not r['vm_query'] or 'error' in r or
                         (args.exercise_pause and not r.get('pause_simulation_verified')) or
                         (args.exercise_ghost and not r.get('ghost_death_cycle')) or
                         (args.exercise_round_loss and not r.get('round_loss_verified')) or
                         (args.exercise_idle and not r.get('idle_solo_rejected')) or
                         (args.exercise_survival and not (r.get('survival_start_command') and r.get('survival_round_start_event'))) or
                         (args.exercise_survival_cycle and not r.get('survival_cycle_verified')) or
                         (args.transitions and (len(r.get('transitions', [])) != len(args.transitions)
                          or not all(item['mode_confirmed'] for item in r['transitions']))) or
                         (args.input_io and not all(r.get(k) for k in ('game_dir_verified','direct_input','queued_input'))) or
                         (args.netprop_io_contract and not r.get('netprop_io_verified')) or
                         (args.panic and not r.get('panic_processed')) or (args.finale and not r.get('finale_protection')) or (args.map_io and not all(r.get(k) for k in ('fog_io','storm_io','tonemap_io'))) or (args.brush_io and not r.get('brush_io')) or (args.campaign_io and not all(r.get(k) for k in ('checkpoint_io','postprocess_io','refresh_io'))) for r in results))
