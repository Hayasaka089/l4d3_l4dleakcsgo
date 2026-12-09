"""Observe original C1M4 Scavenge map-mode I/O without triggering outputs.

VMF id 942455: info_gamemode.OnScavenge -> relay_scavenge.Trigger;
OnScavengePostIO -> temp_position_spawner / temp_scavenge_items /
temp_scavenge_misc.ForceSpawn. The authored relay kills coop-only entities.
No test-owned entities or synthetic mode events are introduced.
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
    tag = 'authored_scavenge_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m4_atrium', 'mode': 'scavenge',
              'source': 'porting/l4d2_maps/sources/c1m4_atrium.vmf',
              'authored_ids': [942455, 942461], 'synthetic_event': False,
              'inputs_injected': False, 'samples': {}, 'checks': {}, 'errors': []}
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game/'cfg'/n for n in ('config.cfg', 'video.txt', 'video.cfg'))}
    held = []
    proc = conn = None
    common.LOG = log

    def send(command):
        if ';' in command:
            raise ValueError('Command separator disallowed')
        common.require_owned_listener(proc, net_port)
        conn.send(command)

    def query(label, expression, limit=10):
        mark = log.stat().st_size if log.exists() else 0
        nonce = 'AS_' + secrets.token_hex(8)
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
               '+mp_gamemode', 'scavenge', '+map', 'c1m4_atrium']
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
                    session = query('session', 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode() : "pending"', 3)
                    if session == 'c1m4_atrium scavenge':
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.25)
            else:
                raise RuntimeError('Scavenge session not initialized')

            # These entities originate from VMF 942455 and 942461.
            check('authored_gamemode_exists', query('gamemode',
                  'Entities.FindByClassname(null,"info_gamemode")!=null') == 'true')
            check('authored_scavenge_relay_exists', query('relay',
                  'Entities.FindByName(null,"relay_scavenge")!=null') == 'true')
            check('authored_position_template_exists', query('template',
                  'Entities.FindByName(null,"temp_position_spawner")!=null') == 'true')
            send('script ::asMode <- Entities.FindByName(null,"info_gamemode")')
            check('mode_on_scavenge_one_action', query('on_scavenge_count',
                  'EntityOutputs.GetNumElements(asMode,"OnScavenge")') == '1')
            check('mode_on_scavenge_postio_three_actions', query('on_scavenge_post_count',
                  'EntityOutputs.GetNumElements(asMode,"OnScavengePostIO")') == '3')
            # PostSpawnActivate and PreRoundActivate are part of the natural
            # engine lifecycle. Never trigger OnScavenge with EntFire.
            deadline = time.monotonic() + 25
            while time.monotonic() < deadline:
                clock = float(query('clock', 'Time()'))
                if clock >= 12:
                    break
                time.sleep(.25)
            check('authored_coop_survivor_positions_killed', query('coop_positions_removed',
                  'Entities.FindByName(null,"survivor_pos_coop_start")==null') == 'true')
            check('authored_coop_atrium_door_killed', query('coop_door_removed',
                  'Entities.FindByName(null,"door_coop_atrium")==null') == 'true')
            check('authored_scavenge_positions_spawned', query('scavenge_positions',
                  'Entities.FindByName(null,"scavenge_position1")!=null') == 'true')
            report['success'] = all(report['checks'].values()) and not report['errors']
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            try:
                if conn:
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
