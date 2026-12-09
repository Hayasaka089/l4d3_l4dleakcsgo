import json, re, secrets, subprocess, time
import probe_terror_gameplay as h
root=h.GAME.resolve(); h.require_exclusive_game_session(root)
tag='video_validate_'+secrets.token_hex(4); out=h.OUT/tag; out.mkdir(parents=True); h.LOG=root/'left4dead3'/(tag+'.log'); ports,held=h.reserve_ports(); password=secrets.token_hex(24)
report={'preset':{},'samples':{},'errors':[]}; p=c=None

def send(s):
    h.require_owned_listener(p,ports[2]); c.send(s)
def offset(): return h.LOG.stat().st_size if h.LOG.exists() else 0
def wait(pattern,start=0,timeout=20):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if p.poll() is not None: raise RuntimeError('game exited '+str(p.returncode))
        m=re.search(pattern,h.read_since(start),re.M)
        if m: return m
        time.sleep(.25)
    raise RuntimeError('missing '+pattern)
def query(label, names):
    start=offset(); send('echo '+label+'_BEGIN; '+'; '.join(names)+'; echo '+label+'_END'); wait(label+'_END',start); data=h.read_since(start); (out/(label+'.log')).write_text(data,encoding='utf-8'); return data
try:
    for s in held: s.close()
    with (out/'stdout.log').open('wb') as f:
        p=subprocess.Popen([str(root/'left4dead3.exe'),'-game',str(root/'left4dead3'),'-novid','-windowed','-w','1280','-h','720','-console','-condebug','-port',str(ports[0]),'+clientport',str(ports[1]),'-netconport',str(ports[2]),'-netconpassword',password,'+con_logfile',h.LOG.name,'+sv_lan','1','+mp_gamemode','coop'],cwd=root,stdout=f,stderr=subprocess.STDOUT)
    print('PID',p.pid,'log',h.LOG,flush=True)
    if not h.wait_for_owned_listener(p,ports[2],40): raise RuntimeError('no console listener')
    c=h.PersistentConsole(password,ports[2],p)
    cfg=root/'left4dead3/cfg/terror_lowend.cfg'; pairs=dict(re.findall(r'^(\w+)\s+"([^"]+)"',cfg.read_text(),re.M)); names=list(pairs)
    before=query('VIDEO_BEFORE',names); start=offset(); send('exec terror_lowend.cfg; echo VIDEO_PRESET_DONE'); wait('VIDEO_PRESET_DONE',start); data=h.read_since(start); (out/'exec.log').write_text(data,encoding='utf-8'); report['preset']['unknown']=re.findall(r'Unknown command "([^"]+)"',data)
    after=query('VIDEO_AFTER',names+['cl_detaildist','cl_detailfade']); report['preset']['readback']=after; print('preset unknown:',report['preset']['unknown'],flush=True)
    send('map c1m2_streets'); wait(r"Initializing Director.s script",0,60)
    start=offset(); send('connect 127.0.0.1:'+str(ports[0])); time.sleep(3)
    for _ in range(12):
        start=offset(); send('getpos_exact')
        try:
            m=wait(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact',start,3)
            if any(abs(float(x))>100 for x in m.groups()): break
        except RuntimeError: pass
    else: raise RuntimeError('camera not ready; map loaded but no measurable client gameplay')
    print('camera',m.group(),flush=True)
    report['camera']=m.group(); send('sv_cheats 1; god; director_stop; nb_stop 1; fps_max 300; engine_no_focus_sleep 0; gameui_hide; hideconsole'); time.sleep(1)
    for label,settings in [('new_low','exec terror_lowend.cfg'),('new_low_software','mat_queue_mode 0')]:
        start=offset(); send(settings+'; fps_max 300; gameui_hide; hideconsole'); time.sleep(2); send('setpos_exact -6512 -1088 390; setang_exact 0 150 0; getpos_exact'); m=wait(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact',start)
        if any(abs(float(x)-y)>80 for x,y in zip(m.groups(),[-6512,-1088,390])): raise RuntimeError('camera mismatch '+m.group())
        send('vprof_on'); time.sleep(1); send('vprof_reset'); time.sleep(.5); start=offset(); time.sleep(5); send('vprof_generate_report'); wait('END VPROF REPORT',start); send('vprof_off'); data=h.read_since(start); (out/(label+'.log')).write_text(data,encoding='utf-8'); timing=re.search(r'Average ([\d.]+) fps, ([\d.]+) ms per frame',data); report['samples'][label]={'fps':float(timing[1]) if timing else None,'ms':float(timing[2]) if timing else None}; print(label,report['samples'][label],flush=True)
except Exception as e: report['errors'].append(str(e)); print('ERROR',e,flush=True)
finally:
    if p and p.poll() is None:
        try:
            if c: send('quit')
            p.wait(timeout=6)
        except Exception: p.terminate(); p.wait(timeout=10)
    if c: c.close()
    (out/'report.json').write_text(json.dumps(report,indent=2),encoding='utf-8'); print(out/'report.json',flush=True)
