"""Live EntityOutputs and native logic_branch dispatch on installed C1M2.

Run explicitly after deployment. Never attach to an existing game.
The map is real; the tested connections are disposable probe entities.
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


def probe(root, timeout):
    root = root.resolve()
    game = root / 'left4dead3'
    tag = 'entity_io_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + '.log')
    previous_log = common.LOG
    result = dict(success=False, map='c1m2_streets', samples={}, checks={}, errors=[])
    proc = conn = None
    held = []
    names = {k: tag + '_' + k for k in ('source', 'target', 'activator', 'caller')}
    configs = {}
    common.LOG = log

    def send(cmd):
        if ';' in cmd:
            raise ValueError('Console command separator is not supported')
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def query(label, expression, limit=8):
        nonce = 'EIO_' + secrets.token_hex(8)
        mark = log.stat().st_size if log.exists() else 0
        send('script printl("'+nonce+' "+('+expression+'))')
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Owned game exited')
            m = re.search(r'^'+nonce+r' ([^\r\n]+)\r?$', common.read_since(mark), re.M)
            if m:
                value = m[1].strip()
                result['samples'][label] = value
                return value
            time.sleep(.05)
        raise RuntimeError('Missing readback: '+label)

    def check(label, condition):
        result['checks'][label] = bool(condition)
        if not condition:
            raise RuntimeError('Failed check: '+label)

    def state(label):
        expression = 'Time()+" "+' + '+" "+'.join(
            'NetProps.GetPropBool(eio_'+k+',"DataMap.m_bInValue")' for k in names)
        fields = query(label, expression).split()
        if len(fields) != 5 or any(x not in ('true','false','0','1') for x in fields[1:]):
            raise RuntimeError('Invalid state: '+repr(fields))
        return float(fields[0]), tuple(x in ('true','1') for x in fields[1:])

    def advance(until, label):
        deadline = time.monotonic()+20
        while time.monotonic()<deadline:
            sample = state(label)
            if sample[0]>=until:
                return sample
            time.sleep(.1)
        raise RuntimeError('Simulation clock did not advance')

    try:
        common.require_exclusive_game_session(root)
        for module in ('client','server'):
            dll = game / 'bin/x64' / (module+'.dll')
            result[module+'_sha256'] = hashlib.sha256(dll.read_bytes()).hexdigest()
        for path in (game/'cfg'/n for n in ('config.cfg','video.txt','video.cfg')):
            configs[path] = path.read_bytes() if path.exists() else None
        (server, client, console), held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed',
               '-w','800','-h','600','-console','-condebug','-port',str(server),
               '+clientport',str(client),'-netconport',str(console),'-netconpassword',password,
               '+con_logfile',log.name,'+sv_lan','1','+mp_gamemode','coop','+map','c1m2_streets']
        common.require_exclusive_game_session(root)
        for sock in held: sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd,cwd=root,stdout=stdout,stderr=subprocess.STDOUT)
            result['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc,console,timeout):
                raise RuntimeError('Owned netconsole unavailable')
            conn = common.PersistentConsole(password,console,proc)
            deadline = time.monotonic()+timeout
            while time.monotonic()<deadline:
                try:
                    ready = query('session','GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"',3)
                    if ready=='c1m2_streets coop 2': break
                except RuntimeError:
                    if proc.poll() is not None: raise
                time.sleep(.25)
            else: raise RuntimeError('C1M2 Coop survivor session unavailable')
            send('sv_cheats 1')
            send('gameui_hide')
            send('director_stop')
            send('changelevel_inhibit 1')
            check('authored_map_entity', query('map_checkpoint','Entities.FindByName(null,"checkpoint_entrance")!=null')=='true')
            for k,name in names.items():
                send('script ::eio_'+k+' <- SpawnEntityFromTable("logic_branch",{targetname="'+name+'",InitialValue=0})')
            check('initial', state('initial')[1]==(False,False,False,False))
            # !activator must resolve to the original activator. !caller must
            # resolve to the firing branch, NOT the input's original caller.
            delay = 4.0
            for target,value in ((names['target'],'1'),('!activator','1'),('!caller','0')):
                send(f'script EntityOutputs.AddOutput(eio_source,"OnTrue","{target}","SetValue","{value}",{delay},1)')
            check('registered_three', query('registered','EntityOutputs.GetNumElements(eio_source,"OnTrue")')=='3')
            for i in range(3):
                send('script ::eio_action <- {}')
                send(f'script EntityOutputs.GetOutputTable(eio_source,"OnTrue",eio_action,{i})')
                query('action_'+str(i),'eio_action.target+" "+eio_action.input+" "+eio_action.parameter+" "+eio_action.delay+" "+eio_action.times_to_fire')
            before = state('before')[0]
            send('script EntFireByHandle(eio_source,"SetValueTest","1",0,eio_activator,eio_caller)')
            # EntFireByHandle queues even a zero-delay input. Netconsole can
            # process the immediately following script query in the same
            # simulation frame, before the input has reached AcceptInput.
            # First observe the *actual* fire, then start the output delay.
            fired = None
            fire_deadline = time.monotonic()+10
            while time.monotonic()<fire_deadline:
                sample = state('await_source_fire')
                actions = query('await_fire_actions','EntityOutputs.GetNumElements(eio_source,"OnTrue")')
                if sample[1][0] and actions=='0':
                    fired = sample
                    break
                time.sleep(.1)
            check('source_input_processed', fired is not None)
            early = state('early')
            check('early_before_delay', early[0]<fired[0]+delay and early[1]==(True,False,False,False))
            check('once_actions_consumed', query('after_fire_actions','EntityOutputs.GetNumElements(eio_source,"OnTrue")')=='0')
            late = advance(fired[0]+delay+1,'late')
            check('delayed_target_and_context', late[1]==(False,True,True,False))
            # Clear both receivers using actual inputs, then repeat the source
            # test. An unconsumed action would change them after the delay.
            for k in ('target','activator'):
                send('script EntFireByHandle(eio_'+k+',"SetValue","0",0,null,null)')
            reset = state('reset')
            check('reset', reset[1]==(False,False,False,False))
            send('script EntFireByHandle(eio_source,"SetValueTest","1",0,eio_activator,eio_caller)')
            second = advance(reset[0]+delay+1,'second')
            check('once_only', second[1]==(True,False,False,False))
            for k in names:
                send('script EntFireByHandle(eio_'+k+',"Kill","",0,null,null)')
            check('entity_cleanup', query('cleanup',' && '.join('Entities.FindByName(null,"'+n+'") == null' for n in names.values()))=='true')
            result['success'] = True
    except Exception as exc:
        result['errors'].append(str(exc))
    finally:
        for sock in held: sock.close()
        if proc is not None and proc.poll() is None:
            try:
                if conn:
                    send('quit')
                    proc.wait(timeout=10)
            except Exception as exc:
                result['cleanup_warning'] = str(exc)
            if proc.poll() is None:
                proc.terminate()
                try: proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn: conn.close()
        if proc is not None:
            result['owned_exit'] = proc.poll()
            for path, content in configs.items():
                if content is None: path.unlink(missing_ok=True)
                else: path.write_bytes(content)
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
            log.unlink()
        common.LOG = previous_log
        (out/'result.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,indent=2))
    print('Evidence: '+str(out))
    return result['success']


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root',type=Path,default=common.GAME)
    parser.add_argument('--startup-timeout',type=int,default=90)
    args = parser.parse_args()
    raise SystemExit(0 if probe(args.game_root,args.startup_timeout) else 1)
