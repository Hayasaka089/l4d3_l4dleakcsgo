"""Exercise native VScript entity-think scheduling in an owned campaign.

Callbacks are installed, never manually invoked. Check recurring explicit
intervals, external cancellation, self-removal and level teardown.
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
    tag = 'vscript_think_lifecycle_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m2_streets', 'mode': 'coop',
              'manual_callback_invocation': False, 'samples': {}, 'checks': {}, 'errors': []}
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game/'cfg'/n for n in ('config.cfg', 'video.txt', 'video.cfg'))}
    held = []
    proc = conn = None
    old_interval = None
    common.LOG = log

    def send(command):
        if ';' in command:
            raise ValueError('Command separator disallowed')
        common.require_owned_listener(proc, net_port)
        conn.send(command)

    def query(label, expression, limit=10):
        mark = log.stat().st_size if log.exists() else 0
        nonce = 'TH_' + secrets.token_hex(8)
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
            def wait_session(mapname):
                deadline = time.monotonic() + startup_timeout
                while time.monotonic() < deadline:
                    try:
                        session = query('session_'+mapname, 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                        if session == mapname+' coop 2': return
                    except RuntimeError:
                        if proc.poll() is not None: raise
                    time.sleep(.25)
                raise RuntimeError('Session not initialized: '+mapname)

            def await_value(label, expression, predicate, timeout=15):
                deadline = time.monotonic()+timeout
                while time.monotonic()<deadline:
                    value = query(label, expression)
                    if predicate(value): return value
                    time.sleep(.1)
                raise RuntimeError('Timed out: '+label)

            def advance(seconds):
                start = float(query('clock_start','Time()'))
                return float(await_value('clock_advance','Time()',lambda x: float(x)>=start+seconds))

            wait_session('c1m2_streets')
            send('sv_cheats 1')
            send('gameui_hide')
            send('hideconsole')
            old_interval = float(query('old_interval','Convars.GetFloat("sv_script_think_interval")'))
            # The default interval is read from the live server cvar. Its
            # setter currently rejects numeric ScriptVariant_t in this port;
            # that is a distinct Convars binding defect and must not skew
            # the AddThinkToEnt cancellation acceptance test.
            check('default_interval_read', 0.0 < old_interval <= 1.0)
            report['convar_setter_tested'] = False
            send('script ::thEnt <- SpawnEntityFromTable("logic_script",{targetname="'+tag+'"})')
            check('scope_validated',query('validate','thEnt!=null && thEnt.ValidateScriptScope()')=='true')
            send('script ::thScope <- thEnt.GetScriptScope()')
            send('script ::thTimes <- []')
            send('script thScope.ProbeTick <- function() { return [::thTimes.append(Time()),0.1][1] }')
            check('scope_self',query('scope_self','thScope.self==thEnt')=='true')
            check('baseline',query('baseline','thTimes.len()')=='0')
            start = float(query('schedule_time','Time()'))
            send('script AddThinkToEnt(thEnt,"ProbeTick")')
            await_value('recurring_count','thTimes.len()',lambda x: int(x)>=5)
            # Snapshot a fixed prefix; count may increase between readbacks.
            times = [float(x) for x in query('first_five','thTimes[0]+" "+thTimes[1]+" "+thTimes[2]+" "+thTimes[3]+" "+thTimes[4]').split()]
            report['tick_times'] = times
            check('initial_default_delay',times[0]>=start+old_interval-.03)
            check('explicit_return_interval',all(.06<=b-a<=.16 for a,b in zip(times,times[1:])))
            send('script AddThinkToEnt(thEnt,null)')
            advance(.3)
            stopped = int(query('stopped_count','thTimes.len()'))
            advance(1.0)
            check('cancel_stable',int(query('after_cancel','thTimes.len()'))==stopped)
            # A separate entity kills itself from inside its real scheduled
            # callback. Return a valid interval to expose stale rescheduling.
            kill_name = tag+'_kill'
            send('script ::thKill <- SpawnEntityFromTable("info_target",{targetname="'+kill_name+'"})')
            check('kill_scope_validated',query('kill_validate','thKill!=null && thKill.ValidateScriptScope()')=='true')
            send('script ::thKillTimes <- []')
            send('script ::thKillScope <- thKill.GetScriptScope()')
            send('script thKillScope.ProbeKill <- function() { return [::thKillTimes.append(Time()),self.Kill(),0.1][2] }')
            send('script AddThinkToEnt(thKill,"ProbeKill")')
            await_value('kill_observed','(Entities.FindByName(null,"'+kill_name+'") == null)+" "+thKillTimes.len()',lambda x: x=='true 1')
            advance(1.0)
            check('no_callback_after_self_kill',query('kill_count_final','thKillTimes.len()')=='1')
            # Restart the original entity so it owns a pending think when the
            # map changes. The unique root marker and entity must disappear.
            send('script AddThinkToEnt(thEnt,"ProbeTick")')
            await_value('restart_count','thTimes.len()',lambda x: int(x)>stopped)
            send('script ::thOldMapMarker <- "'+tag+'"')
            send('changelevel c1m3_mall')
            wait_session('c1m3_mall')
            check('old_entity_removed',query('old_entity','Entities.FindByName(null,"'+tag+'") == null')=='true')
            check('old_vm_scope_removed',query('old_vm','!("thOldMapMarker" in getroottable()) && !("thScope" in getroottable()) && !("thTimes" in getroottable())')=='true')
            check('interval_unchanged',abs(float(query('restored_interval','Convars.GetFloat("sv_script_think_interval")'))-old_interval)<.001)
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
