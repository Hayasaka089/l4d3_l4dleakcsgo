"""Verify the original C1M2 store-door -> alarm relay -> instructor event.

Uses the installed campaign and original Hammer connections. The sole stimulus
is the map door's native Open input, with the real host as activator. No event
injection, synthetic entity, or output modification. Run only after deployment.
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
    tag = 'authored_game_event_' + secrets.token_hex(6)
    out = common.OUT / tag
    out.mkdir(parents=True)
    log = game / (tag + '.log')
    old_log = common.LOG
    common.LOG = log
    report = dict(success=False, map='c1m2_streets', samples={}, checks={}, errors=[],
                  stimulus='native Open input on authored store_doors',
                  chain=['store_doors.OnOpen', 'store_alarm_relay.Trigger',
                         'store_item_proxy.GenerateGameEvent', 'explain_store_item'])
    report['native_manual_event_contract'] = (
        'L4D2 Win32 server.dll FUN_102362a0 fires GenerateGameEvent even '
        'when StartDisabled; only automatic visibility dispatch is disabled')
    proc = conn = None
    held = []
    configs = {}

    def send(cmd):
        if ';' in cmd:
            raise ValueError('Console splits semicolons')
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def query(label, expression, limit=8):
        nonce = 'AGE_' + secrets.token_hex(8)
        mark = log.stat().st_size if log.exists() else 0
        send('script printl("'+nonce+' "+('+expression+'))')
        deadline = time.monotonic()+limit
        while time.monotonic()<deadline:
            if proc.poll() is not None:
                raise RuntimeError('Owned process exited')
            m = re.search(r'^'+nonce+r' ([^\r\n]+)\r?$', common.read_since(mark), re.M)
            if m:
                report['samples'][label] = m[1].strip()
                return m[1].strip()
            time.sleep(.1)
        raise RuntimeError('Missing readback: '+label)

    def check(label, condition):
        report['checks'][label] = bool(condition)
        if not condition:
            raise RuntimeError('Failed check: '+label)

    def actions(entity, output):
        count = int(query(entity+'_count',f'EntityOutputs.GetNumElements({entity},"{output}")'))
        if not 0 <= count <= 128:
            raise RuntimeError('Unexpected output count')
        values = []
        for i in range(count):
            send('script ::ageAction <- {}')
            send(f'script EntityOutputs.GetOutputTable({entity},"{output}",ageAction,{i})')
            row = query(entity+'_action_'+str(i), 'ageAction.target+"|"+ageAction.input+"|"+ageAction.parameter+"|"+ageAction.delay+"|"+ageAction.times_to_fire').split('|')
            if len(row)!=5: raise RuntimeError('Malformed output action')
            values.append(dict(target=row[0],input=row[1],parameter=row[2],delay=float(row[3]),count=int(row[4])))
        return values

    try:
        common.require_exclusive_game_session(root)
        for module in ('client','server'):
            path = game/'bin/x64'/(module+'.dll')
            report[module+'_sha256'] = hashlib.sha256(path.read_bytes()).hexdigest()
        for path in (game/'cfg'/n for n in ('config.cfg','video.txt','video.cfg')):
            configs[path] = path.read_bytes() if path.exists() else None
        (server,client,console),held = common.reserve_ports()
        password = secrets.token_hex(24)
        cmd = [str(root/'left4dead3.exe'),'-game',str(game),'-novid','-windowed','-w','800','-h','600',
               '-console','-condebug','-port',str(server),'+clientport',str(client),'-netconport',str(console),
               '-netconpassword',password,'+con_logfile',log.name,'+sv_lan','1','+mp_gamemode','coop','+map','c1m2_streets']
        common.require_exclusive_game_session(root)
        for sock in held: sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc = subprocess.Popen(cmd,cwd=root,stdout=stdout,stderr=subprocess.STDOUT)
            report['owned_pid'] = proc.pid
            if not common.wait_for_owned_listener(proc,console,timeout):
                raise RuntimeError('Owned console unavailable')
            conn = common.PersistentConsole(password,console,proc)
            deadline = time.monotonic()+timeout
            while time.monotonic()<deadline:
                try:
                    ready = query('session','GetListenServerHost()!=null ? Director.GetMapName()+" "+Director.GetGameMode()+" "+GetListenServerHost().GetTeam() : "pending"',3)
                    if ready=='c1m2_streets coop 2': break
                except RuntimeError:
                    if proc.poll() is not None: raise
                time.sleep(.25)
            else: raise RuntimeError('Requested Coop map not initialized')
            send('sv_cheats 1')
            send('gameui_hide')
            send('director_stop')
            send('changelevel_inhibit 1')
            send('script ::ageHost <- GetListenServerHost()')
            for var,name,cls in (('ageDoor','store_doors','prop_door_rotating'),('ageRelay','store_alarm_relay','logic_relay'),('ageProxy','store_item_proxy','info_game_event_proxy')):
                send(f'script ::{var} <- Entities.FindByName(null,"{name}")')
                check(var+'_authored_class',query(var+'_class',f'{var}!=null ? {var}.GetClassname() : "missing"')==cls)
            door_actions = actions('ageDoor','OnOpen')
            relay_actions = actions('ageRelay','OnTrigger')
            # Original VMF has two doors named store_doors (ids 111896 and
            # 183080). Only id 183080 owns the alarm relay output. Do not
            # assume FindByName returns that one first.
            alarm_action = dict(target='store_alarm_relay',input='Trigger',parameter='',delay=0.0,count=1)
            if alarm_action not in door_actions:
                send('script ::ageDoor = Entities.FindByName(ageDoor,"store_doors")')
                check('second_store_door_exists',query('second_store_door','ageDoor!=null')=='true')
                door_actions = actions('ageDoor','OnOpen')
            report['authored_actions'] = dict(door=door_actions,relay=relay_actions)
            check('door_to_relay',alarm_action in door_actions)
            check('relay_to_proxy',dict(target='store_item_proxy',input='GenerateGameEvent',parameter='',delay=0.0,count=-1) in relay_actions)
            send('script ::ageReceived <- []')
            send('script ::ageCallbacks <- { OnGameEvent_explain_store_item=function(p) { ::ageReceived.append({t=Time(),uid=("userid" in p ? p.userid : -1),subject=("subject" in p ? p.subject : -1)}) } }')
            send('script __CollectGameEventCallbacks(ageCallbacks)')
            check('baseline',query('baseline','ageReceived.len()')=='0')
            report['host_userid'] = int(query('host_userid','ageHost.GetPlayerUserId()'))
            report['proxy_entindex'] = int(query('proxy_entindex','ageProxy.GetEntityIndex()'))
            check('proxy_initially_enabled',query('proxy_initially_enabled',
                  'NetProps.GetPropBool(ageProxy,"DataMap.m_disabled")')=='false')
            # Retail InputGenerateGameEvent (Win32 FUN_102362a0) never
            # consults m_bDisabled. Use the *authored* relay to exercise its
            # input after Disable, not a synthetic FireGameEvent call.
            send('script EntFireByHandle(ageProxy,"Disable","",0,ageHost,ageHost)')
            deadline = time.monotonic()+8
            while time.monotonic()<deadline:
                if query('wait_disabled','NetProps.GetPropBool(ageProxy,"DataMap.m_disabled")')=='true':
                    break
                time.sleep(.1)
            else: raise RuntimeError('Proxy Disable input did not execute')
            check('proxy_disabled',query('proxy_disabled',
                  'NetProps.GetPropBool(ageProxy,"DataMap.m_disabled")')=='true')
            before = float(query('before_open','Time()'))
            send('script EntFireByHandle(ageDoor,"Open","",0,ageHost,ageHost)')
            deadline = time.monotonic()+15
            while time.monotonic()<deadline:
                if int(query('await_event','ageReceived.len()'))>0: break
                time.sleep(.15)
            else: raise RuntimeError('Original door chain did not deliver explain_store_item')
            fields = query('event_payload','ageReceived[0].t+" "+ageReceived[0].uid+" "+ageReceived[0].subject').split()
            event = dict(time=float(fields[0]),userid=int(fields[1]),subject=int(fields[2]))
            report['event'] = event
            check('event_after_stimulus',event['time']>=before)
            # Missing event schema keys are explicitly preserved as -1, not
            # synthesized. Subject identifies the actual proxy when declared.
            check('event_context',event['subject'] in (-1,report['proxy_entindex']) and event['userid'] in (-1,0,report['host_userid']))
            check('authored_event_ignores_visibility_disable',query('proxy_still_disabled',
                  'NetProps.GetPropBool(ageProxy,"DataMap.m_disabled")')=='true')
            remaining = actions('ageDoor','OnOpen')
            report['remaining_door_actions'] = remaining
            check('authored_once_consumed',not any(a['target']=='store_alarm_relay' and a['input']=='Trigger' for a in remaining))
            check('single_event',query('final_event_count','ageReceived.len()')=='1')
            result_time = float(query('final_time','Time()'))
            report['simulation_elapsed'] = result_time-before
            report['success'] = True
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        for sock in held: sock.close()
        if proc is not None and proc.poll() is None:
            try:
                if conn:
                    send('quit')
                    proc.wait(timeout=10)
            except Exception as exc:
                report['cleanup_warning'] = str(exc)
            if proc.poll() is None:
                proc.terminate()
                try: proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=10)
        if conn: conn.close()
        if proc is not None:
            report['owned_exit'] = proc.poll()
            for path,content in configs.items():
                if content is None: path.unlink(missing_ok=True)
                else: path.write_bytes(content)
        if log.exists():
            (out/'console.log').write_bytes(log.read_bytes())
            log.unlink()
        common.LOG = old_log
        (out/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report,indent=2))
    print('Evidence: '+str(out))
    return report['success']


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-root',type=Path,default=common.GAME)
    parser.add_argument('--startup-timeout',type=int,default=90)
    args = parser.parse_args()
    raise SystemExit(0 if probe(args.game_root,args.startup_timeout) else 1)
