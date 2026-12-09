"""Owned Coop host death with living teammates; lossless style 1 -> 2 -> 1 evidence."""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import time

import probe_terror_gameplay as common


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--guard-only', action='store_true')
    parser.add_argument('--map', default='c8m1_apartment')
    parser.add_argument('--startup-timeout', type=int, default=120)
    args = parser.parse_args()
    root = common.GAME.resolve()
    try:
        common.require_exclusive_game_session(root)
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        print('BLOCKED: '+str(exc))
        return 2
    if args.guard_only:
        print('PASS: guard-only, no launch')
        return 0
    from PIL import Image, ImageStat
    game = root/'left4dead3'
    tag = 'classic_death_'+secrets.token_hex(6)
    out = common.OUT/tag
    out.mkdir(parents=True, exist_ok=False)
    configs = {p: p.read_bytes() if p.exists() else None for p in
               (game/'cfg'/n for n in ('config.cfg','video.txt','video.cfg'))}
    old_log = common.LOG
    common.LOG = game/(tag+'.log')
    password = secrets.token_hex(24)
    (server, client, console), held = common.reserve_ports()
    command = [str(root/'left4dead3.exe'), '-game', str(game), '-novid', '-windowed', '-noborder',
               '-w','1280','-h','720','-console','-condebug','-port',str(server),'+clientport',str(client),
               '-netconport',str(console),'-netconpassword',password,'+con_logfile',common.LOG.name,
               '+developer','0','+con_notifytime','0','+sv_lan','1','+mp_gamemode','coop','+map',args.map]
    report = dict(map=args.map, resolution=[1280,720], captures={}, errors=[], success=False,
                  dll_hashes={n:hashlib.sha256((game/'bin/x64'/n).read_bytes()).hexdigest() for n in ('client.dll','server.dll')})
    proc = conn = None
    original_style = None

    def offset():
        return common.LOG.stat().st_size if common.LOG.exists() else 0

    def send(cmd):
        common.require_owned_listener(proc, console)
        conn.send(cmd)

    def expect(pattern, mark, timeout=10):
        until = time.monotonic()+timeout
        while time.monotonic()<until:
            if proc.poll() is not None:
                raise RuntimeError('Owned game exited')
            match = re.search(pattern,common.read_since(mark),re.M)
            if match:
                return match
            time.sleep(.2)
        raise RuntimeError('Missing evidence: '+pattern)

    def style():
        mark = offset()
        send('ui_style_l4d')
        return int(expect(r'^\s*"ui_style_l4d"\s*=\s*"?([0-4])(?:\.0+)?"?(?=\s|$)',mark)[1])

    def roster():
        nonce = 'DEATH_'+secrets.token_hex(5)
        mark = offset()
        send('script if(GetListenServerHost()!=null) printl("'+nonce+' HOST "+GetListenServerHost().GetEntityIndex())')
        send('script ::deathProbe <- function(p) { if(p!=null && p.GetTeam()==2) printl("'+nonce+' "+p.GetEntityIndex()+" "+p.IsDead()+" "+p.IsIncapacitated()+" "+p.GetHealth()+" "+p.GetModelName()) }')
        for first in range(1,33,8):
            send('script foreach(i in ['+','.join(map(str,range(first,first+8)))+']) deathProbe(PlayerInstanceFromIndex(i))')
        send('script printl("'+nonce+' DONE")')
        expect('^'+nonce+r' DONE\s*$',mark)
        data = common.read_since(mark)
        host = re.search('^'+nonce+r' HOST (\d+)\s*$',data,re.M)
        rows = re.findall('^'+nonce+r' (\d+) (true|false) (true|false) (-?\d+) (\S+)\s*$',data,re.M)
        players = {int(i):dict(dead=d=='true',incap=k=='true',health=int(h),model=m.lower()) for i,d,k,h,m in rows}
        if not host or len(rows)!=4 or len(players)!=4 or int(host[1]) not in players:
            raise RuntimeError('Expected four survivors and host: '+repr(rows))
        return dict(host=int(host[1]),players=players)

    def valid(state, dead, baseline=None):
        if baseline and (state['host']!=baseline['host'] or set(state['players'])!=set(baseline['players'])):
            return False
        for idx,p in state['players'].items():
            if p['dead'] != (dead and idx==state['host']) or p['incap'] or (not p['dead'] and p['health']<=0):
                return False
            if baseline and p['model']!=baseline['players'][idx]['model']:
                return False
        return True

    def wait_roster(dead, baseline=None, timeout=30):
        until = time.monotonic()+timeout
        while time.monotonic()<until:
            try:
                state=roster()
                if valid(state,dead,baseline):
                    return state
            except RuntimeError:
                if proc.poll() is not None:
                    raise
            time.sleep(.4)
        raise RuntimeError('Requested roster state not reached')

    def capture(label, wanted, dead, baseline):
        send('ui_style_l4d '+str(wanted)+'; gameui_hide; hideconsole')
        time.sleep(1.8)
        before = roster()
        if not valid(before,dead,baseline) or style()!=wanted:
            raise RuntimeError('State/style mismatch before '+label)
        name = tag+'_'+label
        send('hideconsole')
        time.sleep(.3)
        send('screenshot '+name)
        until = time.monotonic()+12
        target=out/(label+'.png')
        while time.monotonic()<until:
            hits=list((game/'screenshots').glob(name+'*.tga'))
            if len(hits)>1:
                raise RuntimeError('Ambiguous screenshot')
            if hits:
                try:
                    with Image.open(hits[0]) as im:
                        im.load()
                        if im.format!='TGA' or im.size!=(1280,720):
                            raise RuntimeError('Invalid TGA format/resolution')
                        rgb=im.convert('RGB')
                        if max(ImageStat.Stat(rgb.resize((64,36))).stddev)<4:
                            raise RuntimeError('Blank frame')
                        pixels=hashlib.sha256(rgb.tobytes()).hexdigest()
                        rgb.save(target,'PNG')
                    with Image.open(target) as im:
                        if hashlib.sha256(im.convert('RGB').tobytes()).hexdigest()!=pixels:
                            raise RuntimeError('Lossless conversion mismatch')
                    break
                except OSError:
                    pass
            if proc.poll() is not None:
                raise RuntimeError('Owned game exited during capture')
            time.sleep(.2)
        else:
            raise RuntimeError('Missing complete TGA: '+label)
        after=roster()
        if not valid(after,dead,baseline) or style()!=wanted:
            raise RuntimeError('State/style mismatch after '+label)
        report['captures'][label]=dict(path=str(target),style=wanted,before=before,after=after,
            tga_sha256=hashlib.sha256(hits[0].read_bytes()).hexdigest(),pixel_sha256=pixels,
            png_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),visual_verified=False)
        print('CAPTURE '+str(target),flush=True)

    try:
        common.require_exclusive_game_session(root)
        for sock in held:
            sock.close()
        with (out/'stdout.log').open('wb') as stdout:
            proc=subprocess.Popen(command,cwd=root,stdout=stdout,stderr=subprocess.STDOUT)
            report['owned_pid']=proc.pid
            if not common.wait_for_owned_listener(proc,console,args.startup_timeout):
                raise RuntimeError('Owned netconsole not ready')
            conn=common.PersistentConsole(password,console,proc)
            expect(r'Initializing Director.s script',0,args.startup_timeout)
            baseline=wait_roster(False,timeout=args.startup_timeout)
            original_style=style()
            send('sv_cheats 1; director_stop; sb_stop 1; sb_dont_shoot 1; sb_revive_friend_distance 0; sb_all_bot_game 1; gameui_hide; hideconsole')
            time.sleep(28 if args.map=='c8m1_apartment' else 5)
            baseline=wait_roster(False,baseline)
            report['initial_roster']=baseline
            capture('style1_alive',1,False,baseline)
            # Real damage/death route, no direct NetProp writes. Only host is damaged.
            for _ in range(2):
                send('script if(!GetListenServerHost().IsDead()) GetListenServerHost().TakeDamage(10000,0,Entities.FindByClassname(null,"worldspawn"))')
                time.sleep(.6)
            report['death_readback']=wait_roster(True,baseline)
            time.sleep(2)
            for label,wanted in (('style1_dead',1),('style2_dead',2),('style1_dead_return',1)):
                capture(label,wanted,True,baseline)
            report['success']=True
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        for sock in held:
            sock.close()
        if proc and proc.poll() is None:
            if conn:
                try:
                    if original_style is not None:
                        send('ui_style_l4d '+str(original_style))
                        if style()!=original_style:
                            raise RuntimeError('Style restoration mismatch')
                    send('quit')
                    proc.wait(timeout=10)
                except (RuntimeError,OSError,subprocess.SubprocessError) as exc:
                    report['errors'].append('Cleanup: '+str(exc))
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
                for path,data in configs.items():
                    if data is None:
                        if path.exists(): path.unlink()
                    elif not path.exists() or path.read_bytes()!=data:
                        path.write_bytes(data)
                    if (path.read_bytes() if path.exists() else None)!=data:
                        raise RuntimeError('Config restoration mismatch: '+str(path))
                report['config_restored']=True
            except (RuntimeError,OSError,subprocess.SubprocessError) as exc:
                report['errors'].append('Cleanup: '+str(exc))
        common.LOG=old_log
        report['success']=report['success'] and not report['errors']
        (out/'report.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
        print(str(out/'report.json'),flush=True)
    return 0 if report['success'] else 1


if __name__=='__main__':
    raise SystemExit(main())
