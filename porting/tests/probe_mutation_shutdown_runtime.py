"""Observe engine-dispatched mutation shutdown and replacement callbacks.

Install observation hooks in the real mutation scope, never invoke them manually.
Exercise a normal changelevel with a different requested mutation.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time
from pathlib import Path
import sys

import probe_terror_gameplay as common

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import LAYERS, read_pack


def run(root: Path, startup_timeout: int, transition=True, isolated_concurrent=False):
    common.require_exclusive_game_session(root, isolated_concurrent)
    game = root / 'left4dead3'
    tag = 'mutation_shutdown_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True, exist_ok=False)
    log = game / (tag + '.log')
    old_log = common.LOG
    report = {'success': False, 'map': 'c1m2_streets', 'mode': 'mutation1',
              'source': 'scripts/vscripts/mutation1.nuc', 'synthetic_event': False,
              'manual_callback_invocation': False, 'transition_requested': transition,
              'samples': {}, 'checks': {}, 'errors': []}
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
        nonce = 'MS_' + secrets.token_hex(8)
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
        # The private gameinfo mounts Valve's original VPKs; the scripts are
        # not loose files in the temporary game root. Read their *source*
        # from installed, CRC-verified VPK entries, without extracting them.
        retail = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
        names = {'scripts/vscripts/mutation1.nuc', 'scripts/vscripts/scriptedmode.nuc', 'scripts/vscripts/mutation2.nuc'}
        scripts = {}
        for layer in LAYERS:
            scripts.update(read_pack(retail/layer/'pak01_dir.vpk', lambda name: name in names))
        if not names.issubset(scripts):
            raise RuntimeError('Original mutation1 / scriptedmode missing from mounted retail VPKs')
        report['mutation_script_sha256'] = hashlib.sha256(scripts['scripts/vscripts/mutation1.nuc']).hexdigest()
        report['scriptedmode_sha256'] = hashlib.sha256(scripts['scripts/vscripts/scriptedmode.nuc']).hexdigest()
        report['original_script_source'] = str(retail) + '/[mounted retail VPK layers]'
        for kind in ('client', 'server'):
            report[kind+'_sha256'] = hashlib.sha256((game/'bin/x64'/(kind+'.dll')).read_bytes()).hexdigest()
        (server_port, client_port, net_port), held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed',
               '-w', '640', '-h', '480', '-console', '-condebug', '-port', str(server_port),
               '+clientport', str(client_port), '-netconport', str(net_port),
               '-netconpassword', password, '+con_logfile', log.name, '+sv_lan', '1',
               *(['-allowmultiple'] if isolated_concurrent else []), '+mp_gamemode', 'mutation1', '+map', 'c1m2_streets']
        common.require_exclusive_game_session(root, isolated_concurrent)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, net_port, startup_timeout):
                raise RuntimeError('No owned netconsole')
            conn = common.PersistentConsole(password, net_port, proc)
            def wait_session(mapname, label, mode='mutation1'):
                deadline = time.monotonic() + startup_timeout
                while time.monotonic() < deadline:
                    try:
                        session = query(label, 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                        if session == mapname+' '+mode+' 2':
                            return
                    except RuntimeError:
                        if proc.poll() is not None:
                            raise
                    time.sleep(.25)
                raise RuntimeError('Mutation session not initialized: '+mapname)

            def start_gameplay(label):
                if query(label, 'Director.HasAnySurvivorLeftSafeArea()') == 'true':
                    return
                send('director_start')
                send('script ::msAreas <- {}')
                send('script NavMesh.GetNavAreasInRadius(GetListenServerHost().GetOrigin(),1024,msAreas)')
                send('script ::msOutside <- null')
                send('script foreach(a in msAreas) if(!(a.GetSpawnAttributes() & 2048)) msOutside=a')
                if query(label+'_nav', 'msOutside!=null') != 'true':
                    raise RuntimeError('No non-checkpoint NAV area for '+label)
                send('script GetListenServerHost().SetOrigin(msOutside.GetCenter()+Vector(0,0,8))')
                deadline = time.monotonic() + 10
                while time.monotonic() < deadline:
                    if query(label, 'Director.HasAnySurvivorLeftSafeArea()') == 'true':
                        return
                    time.sleep(.25)
                raise RuntimeError('Gameplay did not start for '+label)

            wait_session('c1m2_streets', 'session')
            send('sv_cheats 1')
            send('gameui_hide')
            send('hideconsole')
            check('original_load_message', 'Activating Mutation 1' in common.read_since(0) and
                  'ScriptMode loaded mutation1 and now Initializing' in common.read_since(0))
            check('root_scope_aliases', query('scope_aliases',
                  'ChallengeScript==DirectorScript.MapScript.ChallengeScript && ChallengeScript==g_ModeScript && g_MapScript==DirectorScript.MapScript') == 'true')
            check('session_state', query('session_state',
                  'SessionState.ModeName+" "+SessionState.MapName+" "+SessionState.StartActive') == 'mutation1 c1m2_streets true')
            # Observe the native dispatcher separately from its mode callback.
            # Preserve the original function and receiver; never call it from Python.
            marker = 'MS_SHUTDOWN_'+tag
            dispatch = 'MS_DISPATCH_'+tag
            key = tag+'_saved'
            send('script ::msOldScope <- ChallengeScript')
            send('script ::msOldMarker <- "'+tag+'"')
            send('script ::msReason <- -1')
            send('script ::msNext <- ""')
            check('original_dispatcher',query('dispatcher','typeof g_MapScript.ScriptMode_OnShutdown')=='function')
            send('script ::msOriginalShutdown <- g_MapScript.ScriptMode_OnShutdown')
            send('script g_MapScript.ScriptMode_OnShutdown <- function(r,n) { return [::msReason=r,::msNext=n,printl("'+dispatch+' "+r+" "+n),::msOriginalShutdown.call(this,r,n)][3] }')
            send('script ChallengeScript.OnShutdown <- function(...) { return [printl("'+marker+'"),SaveTable("'+key+'",{token="'+tag+'",reason=::msReason,nextmap=::msNext})] }')
            check('hook_installed',query('hook','typeof ChallengeScript.OnShutdown')=='function')
            check('no_early_shutdown',marker not in common.read_since(0))
            # Exercise scheduled original Update before leaving the map.
            admitted=query('admitted','(function(z) { return z!=null && z.IsValid() ? z.GetHealth()+" "+Time() : "missing" })(SpawnEntityFromTable("infected",{targetname="'+tag+'",origin=GetListenServerHost().GetOrigin()+Vector(0,0,16)}))')
            check('real_common_admission',len(admitted.split())==2 and float(admitted.split()[0])>0)
            deadline=time.monotonic()+15
            removed=False
            while time.monotonic()<deadline:
                if query('scheduled_update','Entities.FindByName(null,"'+tag+'") == null')=='true':
                    removed=True
                    break
                time.sleep(.2)
            check('scheduled_update_removed_common',removed)
            start_gameplay('gameplay_before_exit')
            send('director_stop')
            send('changelevel_pause_interval 0')
            send('script ::msExit <- Entities.FindByName(null,"c1m2_c1m3_changelevel")')
            send('script ::msDoor <- Entities.FindByName(null,"checkpoint_entrance")')
            check('authored_exit_and_door',query('checkpoint_entities','msExit!=null && msDoor!=null && msExit.GetClassname()=="info_changelevel" && msDoor.GetClassname()=="prop_door_rotating_checkpoint"')=='true')
            check('authored_destination',query('destination','NetProps.GetPropString(msExit,"DataMap.m_map")')=='c1m3_mall')
            # VMF trigger 164224 spans x[-7720,-7192], y[-4800,-4592],
            # z[384,624]; door 163368 at (-7504,-4584,438). Controlled
            # positioning, not a ChangeLevel input or fabricated event.
            send('script ::msEvents <- { OnGameEvent_map_transition=function(p) { printl("MS_AUTHORED_'+tag+' "+Time()) } }')
            send('script __CollectGameEventCallbacks(msEvents)')
            send('script GetListenServerHost().SetOrigin(Vector(-7456,-4696,400))')
            time.sleep(1.5)
            report['samples']['exit_occupancy']=query('exit_occupancy','Director.IsAnySurvivorInExitCheckpoint()')
            report['samples']['door_state_before']=query('door_state_before','NetProps.GetPropInt(msDoor,"DataMap.m_eDoorState")')
            report['samples']['changing_before']=query('changing_before','NetProps.GetPropInt(msExit,"DataMap.m_bChanging")')
            offset = log.stat().st_size if log.exists() else 0
            send('script EntFireByHandle(msDoor,"Close","",0,GetListenServerHost(),msDoor)')
            wait_session('c1m3_mall','same_mode_transition')
            observed=common.read_since(offset)
            matches = re.findall(r'^'+re.escape(marker)+r'\s*$',observed,re.M)
            args = re.findall(r'^'+re.escape(dispatch)+r' ([^\r\n]*)\r?$',observed,re.M)
            report['shutdown_markers'] = matches
            report['shutdown_dispatch_args'] = args
            check('authored_map_transition',bool(re.search(r'^MS_AUTHORED_'+re.escape(tag)+r' [0-9.eE+-]+',observed,re.M)))
            check('shutdown_once',len(matches)==1)
            check('shutdown_reason_map',args==['3 c1m3_mall'])
            check('old_vm_removed',query('old_vm','!("msOldMarker" in getroottable()) && !("msOldScope" in getroottable())')=='true')
            check('new_scope_aliases',query('new_scope','ChallengeScript==DirectorScript.MapScript.ChallengeScript && ChallengeScript==g_ModeScript && g_MapScript==DirectorScript.MapScript')=='true')
            send('script ::msRestored <- {}')
            send('script RestoreTable("'+key+'",msRestored)')
            check('shutdown_persistence',query('restored','("token" in msRestored) ? msRestored.token+" "+msRestored.reason+" "+msRestored.nextmap : "missing"')==tag+' 3 c1m3_mall')
            send('script ::msConsumed <- {}')
            send('script RestoreTable("'+key+'",msConsumed)')
            check('restore_consumed',query('consumed','msConsumed.len()')=='0')
            # Record the administrative replacement separately: no claim
            # that this path is equivalent to DirectorChangelevel.
            marker2 = 'MS_REPLACE_'+tag
            send('script ChallengeScript.OnShutdown <- function(...) { printl("'+marker2+'") }')
            start_gameplay('gameplay_before_replacement')
            offset2 = log.stat().st_size if log.exists() else 0
            send('mp_gamemode mutation2')
            send('changelevel c1m2_streets')
            wait_session('c1m2_streets','replacement_session','mutation2')
            matches2 = re.findall(r'^'+re.escape(marker2)+r'\s*$',common.read_since(offset2),re.M)
            report['replacement_shutdown_markers'] = matches2
            report['replacement_route']='administrative mode change + changelevel, separate from authored DirectorChangelevel'
            check('replacement_shutdown_once',len(matches2)==1)
            check('replacement_scope',query('replacement_scope','ChallengeScript==DirectorScript.MapScript.ChallengeScript && ChallengeScript==g_ModeScript && SessionState.ModeName=="mutation2" && SessionState.MapName=="c1m2_streets"')=='true')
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
                common.require_exclusive_game_session(root, isolated_concurrent)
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
    parser.add_argument('--isolated-concurrent', action='store_true')
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout, isolated_concurrent=args.isolated_concurrent) else 1)
