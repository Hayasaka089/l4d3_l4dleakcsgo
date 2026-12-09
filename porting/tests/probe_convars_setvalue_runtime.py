"""Exercise retail Convars.SetValue scalar dispatch in an owned Coop VM.

No game events, callbacks or shared-process attachment. Tests real readback,
void return, rejected arguments and missing names, then restores the value.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time
from pathlib import Path

import probe_terror_gameplay as common


def run(root: Path, startup_timeout: int):
    common.require_exclusive_game_session(root)
    game = root / 'left4dead3'
    tag = 'convars_setvalue_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m2_streets', 'mode': 'coop',
              'native_reference': 'Win32 FUN_10220bb0',
              'samples': {}, 'checks': {}, 'errors': [], 'skipped': []}
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game/'cfg'/n for n in ('config.cfg', 'video.txt', 'video.cfg'))}
    held = []
    proc = conn = None
    original = None
    cvar = 'sv_script_think_interval'
    common.LOG = log

    def send(command):
        if ';' in command:
            raise ValueError('Command separator disallowed')
        common.require_owned_listener(proc, net_port)
        conn.send(command)

    def query(label, expression, limit=10):
        mark = log.stat().st_size if log.exists() else 0
        nonce = 'CV_' + secrets.token_hex(8)
        send('script printl("'+nonce+' "+('+expression+'))')
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Game exited at '+label)
            match = re.search(r'^'+nonce+r' ([^\r\n]*)\r?$', common.read_since(mark), re.M)
            if match:
                value = match[1].strip()
                report['samples'][label] = value
                return value
            time.sleep(.1)
        raise RuntimeError('No script value returned: '+label)

    def check(label, condition):
        report['checks'][label] = bool(condition)
        if not condition:
            report['errors'].append('Contract failed: '+label)

    try:
        for kind in ('client', 'server'):
            report[kind+'_sha256'] = hashlib.sha256((game/'bin/x64'/(kind+'.dll')).read_bytes()).hexdigest()
        (server_port, client_port, net_port), held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed',
               '-w', '640', '-h', '480', '-console', '-condebug', '-port', str(server_port),
               '+clientport', str(client_port), '-netconport', str(net_port),
               '-netconpassword', password, '+con_logfile', log.name, '+sv_lan', '1',
               '+mp_gamemode', 'coop', '+map', 'c1m2_streets']
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, net_port, startup_timeout):
                raise RuntimeError('No owned netconsole')
            conn = common.PersistentConsole(password, net_port, proc)
            deadline = time.monotonic() + startup_timeout
            while time.monotonic() < deadline:
                try:
                    # ConVars are server-global; waiting for a player handle
                    # unnecessarily conflates this contract with spawn timing.
                    session = query('session', 'Director.GetMapName()+" "+Director.GetGameMode()', 3)
                    if session == 'c1m2_streets coop':
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.25)
            else:
                raise RuntimeError('Coop session not initialized')

            original = query('original_string',f'Convars.GetStr("{cvar}")')
            # Restrict console fallback to a numeric literal read from the
            # owned VM; never interpolate arbitrary console text.
            if not re.fullmatch(r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?',original):
                raise RuntimeError('Unexpected initial interval: '+repr(original))
            baseline = float(query('original_float',f'Convars.GetFloat("{cvar}")'))

            def set_and_check(label, literal, expected):
                check(label+'_void',query(label+'_return',f'typeof Convars.SetValue("{cvar}",{literal})')=='null')
                actual = float(query(label+'_readback',f'Convars.GetFloat("{cvar}")'))
                check(label+'_value',abs(actual-expected)<.0001)

            for label,literal,expected in (('float','0.5',.5),('integer','2',2.0),
                                            ('bool_true','true',1.0),('bool_false','false',0.0),
                                            ('numeric_string','"0.375"',.375)):
                set_and_check(label,literal,expected)
            check('string_getter',query('string_readback',f'Convars.GetStr("{cvar}")')=='0.375')
            missing = tag+'_nonexistent'
            for getter in ('GetStr','GetFloat','GetInt','GetBool'):
                check('missing_'+getter,query('missing_'+getter,f'Convars.{getter}("{missing}")==null')=='true')
            check('missing_set_void',query('missing_set',f'typeof Convars.SetValue("{missing}",7)')=='null')
            check('missing_not_created',query('missing_after',f'Convars.GetFloat("{missing}")==null')=='true')
            # Objects and null must not coerce into a number or string. The
            # host handle is borrowed; verify it remains usable afterward.
            for label,literal in (('null','null'),('table','{}'),('array','[1]'),
                                  ('vector','Vector(1,2,3)'),('closure','function() { return 1 }')):
                set_and_check('reject_'+label,literal,.375)
            if query('host_available','GetListenServerHost()!=null')=='true':
                set_and_check('reject_entity_handle','GetListenServerHost()',.375)
                check('host_handle_valid',query('host_valid','GetListenServerHost()!=null && GetListenServerHost().IsValid()')=='true')
            else:
                report['skipped'].append('entity handle rejection: no host player in server VM')
            set_and_check('restore',json.dumps(original),baseline)
            check('exact_restore',query('restored_string',f'Convars.GetStr("{cvar}")')==original)
            report['success'] = all(report['checks'].values()) and not report['errors']
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            try:
                if conn:
                    if original is not None and re.fullmatch(r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?',original):
                        send('script Convars.SetValue("'+cvar+'",'+json.dumps(original)+')')
                        check('cleanup_interval_restore',query('cleanup_value',f'Convars.GetStr("{cvar}")')==original)
                    send('quit')
                    proc.wait(timeout=10)
            except Exception as exc:
                report['cleanup_warning'] = str(exc)
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn:
            conn.close()
        if proc and proc.poll() is not None:
            try:
                common.require_exclusive_game_session(root)
                for path, data in configs.items():
                    if data is None:
                        if path.exists():
                            path.unlink()
                    elif not path.exists() or path.read_bytes() != data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None) != data:
                        raise RuntimeError('Config restoration failed: '+str(path))
                report['config_restored'] = True
            except Exception as exc:
                report['errors'].append('Config restore: '+str(exc))
        common.LOG = old_log
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
        report['exit_code'] = proc.poll() if proc else None
        report['success'] = report['success'] and not report['errors'] and report.get('config_restored', False)
        (out/'report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print(out/'report.json', flush=True)
    return report['success']


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root', type=Path, default=common.GAME)
    parser.add_argument('--startup-timeout', type=int, default=100)
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout) else 1)
