"""Real C7M3 map finale relay -> event -> pre-finale and custom-finale scripts.

VMF 2928773: relay_advance_finale_state.OnTrigger has authored actions
  button_counter_1.Add(1) delay 0
  button_counter_2.Add(1) delay .33
  button_counter_3.Add(1) delay 1
  generator_started_event.FireEvent delay 0
VMF 3099450: logic_game_event.eventName='generator_started'.
Only the authored source relay is triggered. Verify that its first counter
starts the retail c7m3_port script transition and enters custom finale stage 1;
no synthetic gameevent or added outputs.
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


def run(root, timeout, isolated_concurrent=False):
    root = root.resolve()
    common.require_exclusive_game_session(root, isolated_concurrent)
    game = root / 'left4dead3'
    tag = 'authored_finale_event_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    previous_log = common.LOG
    common.LOG = log
    result = dict(success=False, map='c7m3_port', mode='coop',
                  source_vmf='porting/l4d2_maps/sources/c7m3_port.vmf',
                  source_ids=[2928773, 3099450], synthetic_event=False,
                  stimulus='authored relay_advance_finale_state.Trigger',
                  samples={}, checks={}, errors=[])
    proc = conn = None
    held = []
    configs = {p: p.read_bytes() if p.exists() else None
               for p in (game/'cfg'/n for n in ('config.cfg', 'video.txt', 'video.cfg'))}

    def send(command):
        if ';' in command:
            raise ValueError('Console command separator rejected')
        common.require_owned_listener(proc, netport)
        conn.send(command)

    def query(name, expr, timeout_seconds=9):
        marker = 'FNL_' + secrets.token_hex(8)
        start = log.stat().st_size if log.exists() else 0
        send('script printl("'+marker+' "+('+expr+'))')
        deadline = time.monotonic() + timeout_seconds
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Owned process exited at '+name)
            match = re.search(r'^'+marker+r' ([^\r\n]*)\r?$', common.read_since(start), re.M)
            if match:
                value = match.group(1).strip()
                result['samples'][name] = value
                return value
            time.sleep(.1)
        raise RuntimeError('Missing readback: '+name)

    def check(name, matches):
        result['checks'][name] = bool(matches)
        if not matches:
            result['errors'].append('Failed contract: '+name)

    try:
        for kind in ('client', 'server'):
            result[kind+'_sha256'] = hashlib.sha256((game/'bin/x64'/(kind+'.dll')).read_bytes()).hexdigest()
        (serverport, clientport, netport), held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed',
               '-w', '640', '-h', '480', '-console', '-condebug', '-port', str(serverport),
               '+clientport', str(clientport), '-netconport', str(netport),
               '-netconpassword', password, '+con_logfile', log.name, '+sv_lan', '1',
               *(['-allowmultiple'] if isolated_concurrent else []),
               '+mp_gamemode', 'coop', '+map', 'c7m3_port']
        common.require_exclusive_game_session(root, isolated_concurrent)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            result['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, netport, timeout):
                raise RuntimeError('Owned netconsole unavailable')
            conn = common.PersistentConsole(password, netport, proc)
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                try:
                    status = query('session', 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                    if status == 'c7m3_port coop 2':
                        break
                except RuntimeError:
                    if proc.poll() is not None:
                        raise
                time.sleep(.2)
            else:
                raise RuntimeError('C7M3 Coop game session unavailable')
            send('sv_cheats 1')
            send('director_debug 1')
            send('gameui_hide')
            send('changelevel_inhibit 1')
            send('script ::fnlRelay <- Entities.FindByName(null,"relay_advance_finale_state")')
            send('script ::fnlEvent <- Entities.FindByName(null,"generator_started_event")')
            send('script ::fnlTrigger <- Entities.FindByName(null,"generator_start_model")')
            send('script ::fnlHost <- GetListenServerHost()')
            check('authored_entities', query('authored_entities',
                  'fnlRelay!=null && fnlRelay.GetClassname()=="logic_relay" && fnlEvent!=null && fnlEvent.GetClassname()=="logic_game_event" && fnlTrigger!=null && fnlTrigger.GetClassname()=="trigger_finale"') == 'true')
            send('script ::fnlFinaleAreas <- {}')
            send('script NavMesh.GetAllAreas(fnlFinaleAreas)')
            send('script ::fnlBestFinaleArea <- null')
            send('script foreach(k,a in fnlFinaleAreas) if(a.HasSpawnAttributes(64) && fnlBestFinaleArea==null) fnlBestFinaleArea=a')
            send('script if(fnlBestFinaleArea!=null) fnlHost.SetOrigin(fnlBestFinaleArea.GetCenter()+Vector(0,0,8))')
            send('script fnlHost.SetVelocity(Vector(0,0,-100))')
            time.sleep(.25)
            send('script fnlHost.SetVelocity(Vector(0,0,0))')
            time.sleep(.5)
            check('host_in_finale_nav_area', query(
                'host_finale_nav_area',
                'NavMesh.GetNavArea(fnlHost.GetOrigin(),128.0)!=null && NavMesh.GetNavArea(fnlHost.GetOrigin(),128.0).HasSpawnAttributes(64)'
            ) == 'true')
            check('authored_relay_four_actions', query('relay_action_count',
                  'EntityOutputs.GetNumElements(fnlRelay,"OnTrigger")') == '4')
            outputs = []
            for i in range(4):
                send('script ::fnlAction <- {}')
                send(f'script EntityOutputs.GetOutputTable(fnlRelay,"OnTrigger",fnlAction,{i})')
                row = query('action_'+str(i), 'fnlAction.target+"|"+fnlAction.input+"|"+fnlAction.parameter+"|"+fnlAction.delay+"|"+fnlAction.times_to_fire').split('|')
                if len(row) != 5:
                    raise RuntimeError('Invalid authored action')
                outputs.append((row[0], row[1], row[2], float(row[3]), int(row[4])))
            expected = [('generator_started_event', 'FireEvent', '', 0., -1),
                        ('button_counter_1', 'Add', '1', 0., -1),
                        ('button_counter_2', 'Add', '1', .33, -1),
                        ('button_counter_3', 'Add', '1', 1., -1)]
            check('four_authored_contracts', sorted(outputs) == sorted(expected))

            send('script ::fnlEvents <- []')
            send('script ::fnlCallback <- { OnGameEvent_generator_started=function(p) { ::fnlEvents.append(Time()) } }')
            send('script __CollectGameEventCallbacks(fnlCallback)')
            check('event_baseline', query('baseline', 'fnlEvents.len()') == '0')
            start_time = float(query('time_before', 'Time()'))
            log_start = log.stat().st_size if log.exists() else 0
            send('script EntFireByHandle(fnlRelay,"Trigger","",0,fnlHost,fnlHost)')
            deadline = time.monotonic() + 15
            while time.monotonic() < deadline:
                if query('await_event', 'fnlEvents.len()') == '1':
                    break
                time.sleep(.1)
            else:
                raise RuntimeError('Authored finale relay failed to dispatch generator_started')
            event_time = float(query('event_time', 'fnlEvents[0]'))
            check('callback_from_authored_relay', event_time >= start_time)
            finale_state = None
            deadline = time.monotonic() + 15
            try:
                option_fields = query(
                    'finale_options',
                    '(\"DirectorOptions\" in DirectorScript.FinaleScript.LocalScript ? DirectorScript.FinaleScript.LocalScript.DirectorOptions.A_CustomFinale_StageCount : -1)+\" \"+'
                    '(\"DirectorOptions\" in DirectorScript.FinaleScript.LocalScript ? DirectorScript.FinaleScript.LocalScript.DirectorOptions.A_CustomFinale1 : -1)'
                ).split()
                option_state = dict(stage_count=int(option_fields[0]),
                                    first_stage_value=int(option_fields[1]))
            except (RuntimeError, ValueError, IndexError):
                option_state = dict(stage_count=-1, first_stage_value=-1)
            state_expr = (
                'DirectorScript.MapScript.LocalScript.CurrentFinaleStageNumber+\" \"+'
                'DirectorScript.MapScript.LocalScript.ButtonPressCount+\" \"+'
                'DirectorScript.MapScript.LocalScript.PendingWaitAdvance+\" \"+'
                'DirectorScript.MapScript.LocalScript.CurrentFinaleStageType+\" \"+'
                'DirectorScript.MapScript.LocalScript.QueuedDelayAdvances'
            )
            while time.monotonic() < deadline:
                try:
                    fields = query('custom_finale_state', state_expr).split()
                    if len(fields) == 5:
                        finale_state = dict(stage=int(fields[0]), button_count=int(fields[1]),
                                            pending=fields[2] == 'true', stage_type=int(fields[3]),
                                            queued_delay_advances=int(float(fields[4])))
                        if finale_state['stage'] == 1:
                            break
                except (RuntimeError, ValueError):
                    pass
                time.sleep(.2)
            if finale_state is None:
                raise RuntimeError('C7M3 custom finale script did not load')
            stage1_state = dict(finale_state)

            def wait_for_event_count(expected, label, timeout=15):
                deadline = time.monotonic() + timeout
                while time.monotonic() < deadline:
                    count = int(query(label + '_count', 'fnlEvents.len()'))
                    if count >= expected:
                        return float(query(label + '_time', f'fnlEvents[{expected - 1}]'))
                    time.sleep(.1)
                raise RuntimeError(f'generator_started event {expected} did not fire')

            def wait_for_stage(expected, label, timeout=15):
                deadline = time.monotonic() + timeout
                last_state = None
                while time.monotonic() < deadline:
                    try:
                        fields = query(label + '_state', state_expr).split()
                        if len(fields) == 5:
                            last_state = dict(
                                stage=int(fields[0]), button_count=int(fields[1]),
                                pending=fields[2] == 'true', stage_type=int(fields[3]),
                                queued_delay_advances=int(float(fields[4]))
                            )
                            if last_state['stage'] == expected:
                                return last_state
                    except (RuntimeError, ValueError):
                        pass
                    time.sleep(.2)
                raise RuntimeError(
                    f'C7M3 custom finale did not reach stage {expected}: {last_state}'
                )

            # The authored relay advances its three counters at 0, 0.33 and
            # 1.0 seconds. Allow each press's delayed outputs to settle before
            # issuing the next press, then verify the script's real progression.
            time.sleep(1.25)
            second_start = float(query('time_before_second', 'Time()'))
            send('script EntFireByHandle(fnlRelay,"Trigger","",0,fnlHost,fnlHost)')
            event_time2 = wait_for_event_count(2, 'second_event')
            check('second_callback_from_authored_relay', event_time2 >= second_start)
            stage2_state = wait_for_stage(2, 'stage2')

            time.sleep(1.25)
            third_start = float(query('time_before_third', 'Time()'))
            send('script EntFireByHandle(fnlRelay,"Trigger","",0,fnlHost,fnlHost)')
            event_time3 = wait_for_event_count(3, 'third_event')
            check('third_callback_from_authored_relay', event_time3 >= third_start)
            stage4_state = wait_for_stage(4, 'stage4')

            result['custom_finale_progression'] = {
                'stage1': stage1_state, 'stage2': stage2_state, 'stage4': stage4_state
            }
            finale_state = dict(stage4_state)
            finale_state.update(option_state)
            result['custom_finale'] = finale_state
            full_log = common.read_since(0)
            finale_log = common.read_since(log_start)
            result['finale_debug_trace'] = [
                line for line in finale_log.splitlines()
                if '[FinaleOptionTrace]' in line or '[FinaleStageTrace]' in line
            ]
            check('finale_stage_manager_trace_present',
                  any('[FinaleStageTrace]' in line for line in result['finale_debug_trace']))
            check('pre_finale_script_started', 'Initiating c7m3_port script' in full_log)
            check('custom_finale_script_started',
                  'Initiating c7m3_port_finale script' in finale_log)
            check('custom_finale_options_table_visible',
                  finale_state['stage_count'] == 8 and finale_state['first_stage_value'] >= 0)
            check('custom_finale_stage_one_started', stage1_state['stage'] == 1)
            check('custom_finale_stage_two_started', stage2_state['stage'] == 2)
            check('custom_finale_stage_four_started', stage4_state['stage'] == 4)
            check('custom_finale_stage_callbacks',
                  all(re.search(rf'Beginning custom finale stage {n} of type', finale_log)
                      for n in (1, 2, 3, 4)))
            check('custom_finale_first_two_types_alternate',
                  stage1_state['stage_type'] in (0, 1) and
                  stage2_state['stage_type'] in (0, 1) and
                  stage2_state['stage_type'] != stage1_state['stage_type'])
            check('custom_finale_stage_four_type', stage4_state['stage_type'] in (0, 1))
            check('first_generator_press_count', stage1_state['button_count'] == 1)
            check('second_generator_press_count', stage2_state['button_count'] == 2)
            check('third_generator_press_count', stage4_state['button_count'] == 3)
            check('stage_one_acknowledged', not stage1_state['pending'])
            check('stage_two_acknowledged', not stage2_state['pending'])
            check('stage_four_acknowledged', not stage4_state['pending'])
            check('queued_delay_after_second_press', stage2_state['queued_delay_advances'] == 1)
            check('queued_delay_after_third_press', stage4_state['queued_delay_advances'] == 1)
            # No synthetic event injection. Ensure no repeated callback after
            # all three authored delayed counter connections have fired.
            deadline = time.monotonic() + 15
            while time.monotonic() < deadline:
                if float(query('time_after', 'Time()')) >= event_time3 + 2.0:
                    break
                time.sleep(.2)
            check('event_exactly_three', query('final_event_count', 'fnlEvents.len()') == '3')
            result['success'] = all(result['checks'].values()) and not result['errors']
    except Exception as exc:
        result['errors'].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc is not None and proc.poll() is None:
            try:
                if conn:
                    send('quit')
                    proc.wait(timeout=10)
            except Exception as exc:
                result['cleanup_warning'] = str(exc)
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
                common.require_exclusive_game_session(root, isolated_concurrent)
                for p, content in configs.items():
                    if content is None:
                        if p.exists():
                            p.unlink()
                    elif not p.exists() or p.read_bytes() != content:
                        p.write_bytes(content)
                    if (p.read_bytes() if p.exists() else None) != content:
                        raise RuntimeError('Config restore mismatch: '+str(p))
                result['config_restored'] = True
            except Exception as exc:
                result['errors'].append('Config restore: '+str(exc))
        common.LOG = previous_log
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
        result['exit_code'] = proc.poll() if proc is not None else None
        result['success'] = result['success'] and not result['errors'] and result.get('config_restored', False)
        (out/'report.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
        print(out/'report.json', flush=True)
    return result['success']


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root', type=Path, default=common.GAME)
    parser.add_argument('--startup-timeout', type=int, default=110)
    parser.add_argument('--isolated-concurrent', action='store_true')
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root, args.startup_timeout,
                              isolated_concurrent=args.isolated_concurrent) else 1)
