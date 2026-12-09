"""Observe original mutation1 on a real campaign map in an owned process.

The original script removes common infected in its scheduled Update(). A
single test-owned infected is the stimulus, not a manually invoked callback.
The optional map transition exercises the normal engine shutdown/reload path.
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


def run(root: Path, startup_timeout: int, transition=False):
    common.require_exclusive_game_session(root)
    game = root / 'left4dead3'
    tag = 'mutation_lifecycle_' + secrets.token_hex(6)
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
        nonce = 'ML_' + secrets.token_hex(8)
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
        names = {'scripts/vscripts/mutation1.nuc', 'scripts/vscripts/scriptedmode.nuc'}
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
               '+mp_gamemode', 'mutation1', '+map', 'c1m2_streets']
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd, cwd=root, stdout=stdout, stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc, net_port, startup_timeout):
                raise RuntimeError('No owned netconsole')
            conn = common.PersistentConsole(password, net_port, proc)
            def wait_session(mapname, label):
                deadline = time.monotonic() + startup_timeout
                while time.monotonic() < deadline:
                    try:
                        session = query(label, 'GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"', 3)
                        if session == mapname+' mutation1 2':
                            return
                    except RuntimeError:
                        if proc.poll() is not None:
                            raise
                    time.sleep(.25)
                raise RuntimeError('Mutation session not initialized: '+mapname)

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
            check('mutation_options', query('mutation_options',
                  'ChallengeScript.DirectorOptions.cm_NoSurvivorBots+" "+ChallengeScript.DirectorOptions.cm_CommonLimit+" "+ChallengeScript.DirectorOptions.cm_MaxSpecials+" "+ChallengeScript.DirectorOptions.cm_SpecialRespawnInterval') == '1 0 2 60')
            check('merged_options', query('merged_options',
                  'SessionOptions.cm_NoSurvivorBots+" "+SessionOptions.cm_CommonLimit') == '1 0')
            check('original_callbacks', query('callback_types',
                  '(typeof ChallengeScript.Update)+" "+(typeof ChallengeScript.OnGameEvent_round_start_post_nav)') == 'function function')
            # mutation1 defines no OnActivate-specific state. Observe real
            # startup/merged options, without claiming independent activation
            # callback instrumentation or calling ScriptMode_OnActivate.
            report['activation_evidence'] = 'original StartActive and merged options; no mode-specific OnActivate marker'
            # Spawn and record a genuine living common within ONE VM command:
            # this avoids racing the scheduled original Update at admission.
            # Use a unique name and the host origin, no fake game event.
            # An immediately invoked function keeps spawn and readback atomic
            # relative to the native Director frame update. No callback is
            # replaced or manually invoked by this function.
            admitted = query('admitted','(function(z) { return z!=null && z.IsValid() ? z.GetClassname()+" "+z.GetHealth()+" "+Director.GetCommonInfectedCount()+" "+Time() : "missing" })(SpawnEntityFromTable("infected",{targetname="'+tag+'",origin=GetListenServerHost().GetOrigin()+Vector(0,0,16)}))')
            fields = admitted.split()
            if len(fields)!=4 or fields[0]!='infected' or int(fields[1])<=0 or int(fields[2])<=0:
                raise RuntimeError('No living common admitted before Update: '+admitted)
            check('real_common_admission', True)
            start = float(fields[3])
            deadline = time.monotonic()+15
            removed = False
            while time.monotonic()<deadline:
                state = query('await_update','(Entities.FindByName(null,"'+tag+'") == null)+" "+Director.GetCommonInfectedCount()+" "+Time()').split()
                if state[0]=='true' and float(state[2])>start:
                    removed = True
                    break
                time.sleep(.1)
            check('scheduled_update_removed_common', removed)
            if transition:
                send('changelevel c1m3_mall')
                wait_session('c1m3_mall', 'transition_session')
                check('transition_scope', query('transition_scope',
                      'ChallengeScript==DirectorScript.MapScript.ChallengeScript && ChallengeScript==g_ModeScript && SessionState.MapName=="c1m3_mall" && SessionState.ModeName=="mutation1"')=='true')
                report['shutdown_evidence'] = 'normal changelevel and new scope; no independent old-VM callback marker'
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
    parser.add_argument('--transition', action='store_true')
    args = parser.parse_args()
    raise SystemExit(0 if run(args.game_root.resolve(), args.startup_timeout, args.transition) else 1)
