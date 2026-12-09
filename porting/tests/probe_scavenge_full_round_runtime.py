"""Real C1M4 Scavenge first half: native start, authored boundary removal, timer expiry and halftime. No synthetic events or scores. Gascan delivery/overtime are unexercised."""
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
    tag = 'scavenge_full_round_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m4_atrium', 'mode': 'scavenge',
              'source': 'porting/l4d2_maps/sources/c1m4_atrium.vmf',
              'authored_ids': [942455, 942461], 'synthetic_event': False,
              'inputs_injected': False, 'injected_commands': [], 'pre_map_cvars': {'scavenge_round_setup_time': 60, 'scavenge_round_initial_time': 20, 'scavenge_round_restart_delay': 45}, 'samples': {}, 'checks': {}, 'errors': []}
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
               '+sv_cheats', '1', '+scavenge_round_setup_time', '60', '+scavenge_round_initial_time', '20', '+scavenge_round_restart_delay', '45', '+mp_gamemode', 'scavenge', '+map', 'c1m4_atrium']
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

            # Authored VMF: OnScavengeRoundStart -> relay_scavenge_roundstart
            # -> brush_scavenge_boundary.Kill. Never fire this relay ourselves.
            send('sv_cheats 1')
            send('gameui_hide')
            send('script ::sfRules <- Entities.FindByClassname(null,"terror_gamerules")')
            send('script ::sfEvents <- {}')
            for name in ('scavenge_round_start', 'scavenge_round_halftime', 'gascan_pour_completed', 'begin_scavenge_overtime', 'round_end'):
                send('script sfEvents.OnGameEvent_'+name+' <- function(p) { printl("'+tag+' EVENT '+name+' "+Time()) }')
            send('script __CollectGameEventCallbacks(sfEvents)')
            mark = log.stat().st_size if log.exists() else 0
            def sample(label):
                raw = query(label, 'Time()+" "+NetProps.GetPropFloat(sfRules,"m_flRoundStartTime")+" "+NetProps.GetPropFloat(sfRules,"m_flRoundEndTime")+" "+NetProps.GetPropFloat(sfRules,"m_flScavengeTimeRemaining")+" "+(Entities.FindByName(null,"brush_scavenge_boundary")!=null)')
                now, start, end, remaining, boundary = raw.split()
                return dict(time=float(now), start=float(start), end=float(end), remaining=float(remaining), boundary=boundary=="true")
            initial = sample("before_start")
            report["initial_state"] = initial
            check("authored_relay_exists", query("relay", 'Entities.FindByName(null,"relay_scavenge_roundstart")!=null') == "true")
            already_started = initial["start"] > 0
            report["started_before_listener"] = already_started
            if already_started:
                # The genuine map can auto-start at Time≈8.2 before this
                # authenticated console is ready (observed at Time≈8.5).
                # Its start event cannot be reconstructed by a late listener.
                # Validate authoritative started clock + map I/O effects;
                # do not fabricate scavenge_round_start or claim a callback.
                check("native_round_started_before_listener", initial["start"] > 0 and initial["end"] == 0)
                check("authored_boundary_already_removed", not initial["boundary"])
                report["start_callback_observed"] = False
                report["start_callback_limitation"] = "Round automatically began before event listener; event not observed"
            else:
                check("authored_boundary_before_start", initial["boundary"])
            if initial["start"] == 0:
                send("scavenge_start")
                report["inputs_injected"] = True
                report["injected_commands"].append("scavenge_start")
            deadline = time.monotonic()+25
            active = None
            while time.monotonic()<deadline:
                state=sample("start_poll")
                if state["start"]>0 and not state["boundary"]:
                    active=state
                    break
                time.sleep(.2)
            if active is None:
                raise RuntimeError("No active round with authored boundary removed")
            report["active_state"]=active
            def observed(name):
                return bool(re.search(r'^'+re.escape(tag)+r' EVENT '+name+r' [0-9.eE+-]+\s*$', common.read_since(mark), re.M))
            if not already_started:
                check("real_start_event", observed("scavenge_round_start"))
                report["start_callback_observed"] = observed("scavenge_round_start")
            check("authored_boundary_removed", not active["boundary"])
            # Diagnostic timer settings are requested before map load. The
            # effective initial duration is observed rather than assumed.
            deadline=time.monotonic()+150
            ended=None
            while time.monotonic()<deadline:
                state=sample("end_poll")
                if state["start"]==active["start"] and state["end"]>state["start"]:
                    ended=state
                    break
                time.sleep(.3)
            if ended is None:
                raise RuntimeError("No genuine end of first half")
            report["ended_state"]=ended
            check("real_timer_expiry", ended["remaining"]<=.1)
            check("real_round_end_event", observed("round_end"))
            deadline=time.monotonic()+8
            while time.monotonic()<deadline and not observed("scavenge_round_halftime"):
                time.sleep(.2)
            check("real_halftime_event", observed("scavenge_round_halftime"))
            report["observed_events"]=re.findall(r'^'+re.escape(tag)+r' EVENT (\w+) ([0-9.eE+-]+)\s*$',common.read_since(mark),re.M)
            report["gascan_delivery_observed"]=observed("gascan_pour_completed")
            report["overtime_observed"]=observed("begin_scavenge_overtime")
            report["gascan_delivery_exercised"]=False
            report["scope_limitation"]="First half timer expiry and halftime only; no gascan input or overtime forced."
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
