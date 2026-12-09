"""Capture original Steam L4D1 HUD states in an owned local session.
Never attach to another game or overwrite its resources. Captures are named
for requested states, not certified states: review screenshots and console.
"""
from pathlib import Path
import csv, hashlib, json, secrets, shutil, subprocess, time, sys
import probe_terror_gameplay as common

STEAM = Path(r'C:\Program Files (x86)\Steam\steamapps\common\left 4 dead')
GAME = STEAM / 'left4dead'


def ensure_idle():
    for name in ('left4dead.exe', 'left4dead2.exe', 'left4dead3.exe', 'left4dead3_x86.exe'):
        output = subprocess.check_output(['tasklist', '/FI', 'IMAGENAME eq '+name, '/FO', 'CSV', '/NH'], text=True, errors='replace')
        if any(row and row[0].lower() == name for row in csv.reader(output.splitlines())):
            raise RuntimeError('Existing game '+name+'; refusing to interrupt it')


def main():
    ensure_idle()
    resolution = (1920, 1080) if '--fullhd' in sys.argv else (1280, 720)
    tag = secrets.token_hex(5)
    out = common.OUT / ('l4d1_hud_corpus_' + tag)
    out.mkdir()
    result = {'game': 'Steam L4D1', 'captures': [], 'errors': [], 'client_sha256': hashlib.sha256((GAME/'bin/client.dll').read_bytes()).hexdigest()}
    common.LOG = GAME/'console.log'
    previous = common.LOG.read_bytes() if common.LOG.exists() else b''
    cfg = GAME/'cfg'
    configs = {cfg/n: (cfg/n).read_bytes() if (cfg/n).exists() else None for n in ('config.cfg','video.cfg','video.txt')}
    ports, held = common.reserve_ports()
    server, client, console = ports
    password = secrets.token_hex(24)
    proc = peer = None
    def record():
        (out/'report.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    def send(command):
        if proc.poll() is not None: raise RuntimeError('Owned retail process exited')
        peer.send(command)
    def capture(label, command='', delay=1.0):
        if command: send(command)
        time.sleep(delay)
        name = 'classic_'+tag+'_'+label
        send('jpeg '+name+' 95')
        deadline = time.monotonic()+6
        while time.monotonic()<deadline:
            files = list((GAME/'screenshots').glob(name+'*.jpg'))
            if files:
                dest = out/(label+'.jpg')
                shutil.copy2(files[0], dest)
                from PIL import Image
                with Image.open(dest) as im:
                    if im.size != resolution: raise RuntimeError(f'Wrong engine capture size: {im.size}, expected {resolution}')
                result['captures'].append({'requested_state':label,'commands':command,'file':dest.name,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest(),'visual_verified':False})
                print('CAPTURE '+label, flush=True); record(); return
            time.sleep(.2)
        result['errors'].append('No engine capture: '+label); record()
    def level(mode, name):
        send('disconnect; mp_gamemode '+mode+'; map '+name)
        # L4D1 has no L4D2 VScript host readback. Wait for a map load, then
        # record status in the console for later validation of actual state.
        time.sleep(13)
        send('sv_cheats 1; hideconsole; gameui_hide; status; mp_gamemode')
        time.sleep(2)
    def window_capture(label, command, seconds):
        # Use engine screenshots only: never capture unrelated desktop content.
        send(command)
        end = time.monotonic() + seconds
        names = []
        while time.monotonic() < end and proc.poll() is None:
            name = f'classic_{tag}_{label}_{len(names):03}'
            send('jpeg '+name+' 95'); names.append(name)
            time.sleep(.65)
        time.sleep(2)
        count = 0
        for name in names:
            files = list((GAME/'screenshots').glob(name+'*.jpg'))
            if not files: continue
            dest = out/(name[len('classic_'+tag+'_'):]+'.jpg')
            shutil.copy2(files[0],dest)
            result['captures'].append({'requested_state':label,'commands':command,'file':dest.name,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest(),'visual_verified':False})
            count+=1
        print('ENGINE CAPTURES', label, count, flush=True); record()
    def loading_surface():
        # Pillow's window-specific Windows capture uses the selected HWND,
        # never a desktop bounding box. Reject foreign windows and blank frames.
        import ctypes
        from ctypes import wintypes
        from PIL import ImageGrab, ImageStat
        u = ctypes.windll.user32
        handles = []
        callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        @callback
        def visit(hwnd, unused):
            pid = wintypes.DWORD(); u.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            rect = wintypes.RECT()
            if pid.value == proc.pid and u.IsWindowVisible(hwnd) and u.GetClientRect(hwnd, ctypes.byref(rect)) and rect.right >= 640 and rect.bottom >= 360:
                handles.append(hwnd)
            return True
        u.EnumWindows(visit, 0)
        if not handles:
            result['errors'].append('No owned visible game window'); return
        hwnd = handles[0]
        send('hideconsole; mp_gamemode coop')
        time.sleep(.6)
        send('map l4d_hospital02_subway')
        end = time.monotonic() + 18; count = 0
        while time.monotonic() < end and proc.poll() is None:
            pid = wintypes.DWORD(); u.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            if pid.value != proc.pid: break
            im = ImageGrab.grab(window=hwnd).convert('RGB')
            if max(ImageStat.Stat(im.resize((64,36))).stddev) > 8:
                dest=out/f'loading_window_{count:03}.jpg';im.save(dest,quality=92)
                result['captures'].append({'requested_state':'loading_window','file':dest.name,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest(),'visual_verified':False}); count+=1
            time.sleep(.15)
        print('OWNED WINDOW CAPTURES',count,flush=True);record()
    def transition():
        send('mp_gamemode coop')
        window_capture('initial_loading', 'map l4d_hospital02_subway', 16)
        send('sv_cheats 1; hideconsole; gameui_hide; director_stop; god 1; find warp; find sb_; status')
        time.sleep(2)
        capture('before_checkpoint')
        send('ent_fire checkpoint_exit open; warp_all_survivors_to_checkpoint')
        time.sleep(4)
        capture('inside_checkpoint')
        window_capture('checkpoint_closing', 'ent_fire checkpoint_entrance close', 24)
        capture('after_checkpoint', 'status')
    try:
        for sock in held: sock.close()
        cmd = [str(STEAM/'left4dead.exe'), '-game','left4dead','-novid','-windowed','-w',str(resolution[0]),'-h',str(resolution[1]),'-console','-condebug','-port',str(server),'+clientport',str(client),'-netconport',str(console),'-netconpassword',password,'+sv_lan','1']
        proc = subprocess.Popen(cmd, cwd=STEAM)
        result['pid'] = proc.pid; record()
        if not common.wait_for_owned_listener(proc,console,45): raise RuntimeError('Owned retail console did not start')
        peer = common.PersistentConsole(password,console,proc)
        if '--weapon-only' in sys.argv:
            level('coop','l4d_hospital02_subway')
            send('developer 0; con_notifytime 0; director_stop; god 1; give rifle; give first_aid_kit; give pain_pills; give pipe_bomb; status')
            for slot,label in [(1,'primary'),(2,'pistol'),(3,'throwable'),(4,'medkit'),(5,'pills')]:
                capture(label,'slot'+str(slot),2)
            send('status')
        elif '--loading-only' in sys.argv:
            loading_surface()
        elif '--transition-only' in sys.argv:
            transition()
        elif '--death-only' in sys.argv:
            # Focused retail death reference, with actual damage/kill, not a
            # synthetic viewport command. Capture the normal and dead HUD.
            level('coop','l4d_hospital02_subway')
            send('director_stop; god 0; log on; hideconsole; gameui_hide; status')
            capture('coop_normal', delay=1.0)
            send('hurtme 150')
            capture('incapacitated', delay=1.0)
            send('kill; status')
            capture('death', delay=3.0)
            capture('death_spectator', delay=3.0)
            send('log off')
        else:
            capture('main_menu','hideconsole',3)
            level('coop','l4d_hospital02_subway')
            send('director_stop; god 1; give pumpshotgun; give first_aid_kit; give pain_pills; give pipe_bomb')
            capture('coop_normal','slot1'); capture('coop_scoreboard','+showscores'); send('-showscores')
            capture('coop_choose_team','chooseteam'); send('cancelselect; gameui_hide; hideconsole')
            capture('pistol','slot2'); capture('dual_pistol','give pistol; slot2')
            for slot,label in [(3,'throwable'),(4,'medkit'),(5,'pills')]: capture(label,'slot'+str(slot))
            capture('pause','gameui_activate'); send('gameui_hide; hideconsole')
            send('god 0; hurtme 40; slot4; +attack'); capture('healing',delay=1.4); send('-attack')
            send('hurtme 150'); capture('incapacitated',delay=1.0)
            send('kill'); capture('death',delay=2)
            level('versus','l4d_vs_hospital02_subway')
            send('sb_all_bot_game 1')
            capture('versus_scoreboard','+showscores'); send('-showscores')
            capture('versus_choose_team','chooseteam'); send('cancelselect; gameui_hide; hideconsole')
            send('director_force_versus_start; jointeam 3'); capture('infected_ghost',delay=3)
            capture('infected_scoreboard','+showscores'); send('-showscores')
            for name in ('boomer','smoker','hunter','tank'):
                capture('infected_'+name+'_attempt','z_spawn '+name+'; +attack',2); send('-attack')
            capture('infected_death','kill',2)
            level('survival','l4d_sv_lighthouse')
            capture('survival_setup'); capture('survival_scoreboard','+showscores'); send('-showscores')
            capture('survival_timer_attempt','survival_start',4)
            send('kill'); capture('survival_death',delay=2)
    except Exception as exc:
        result['errors'].append(str(exc))
    finally:
        if peer:
            try: peer.send('quit')
            except Exception: pass
            peer.close()
        if proc:
            try: proc.wait(timeout=12)
            except subprocess.TimeoutExpired: proc.terminate(); proc.wait(timeout=12)
            result['owned_exit_code']=proc.returncode
        for path, data in configs.items():
            if data is not None and (not path.exists() or path.read_bytes() != data): path.write_bytes(data)
        if common.LOG.exists():
            data=common.LOG.read_bytes(); (out/'console.log').write_bytes(data[len(previous):] if data.startswith(previous) else data)
        record()
    print(str(out),flush=True)
    return int(not result['captures'] or bool(result['errors']))


if __name__=='__main__': raise SystemExit(main())
