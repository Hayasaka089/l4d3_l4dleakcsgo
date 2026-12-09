import json, re, secrets, subprocess, time
from pathlib import Path
import probe_terror_gameplay as h
root=h.GAME.resolve(); h.require_exclusive_game_session(root)
tag='video_perf_'+secrets.token_hex(4); out=h.OUT/tag; out.mkdir(parents=True)
h.LOG=root/'left4dead3'/(tag+'.log'); ports,held=h.reserve_ports(); password=secrets.token_hex(24)
report={'samples':{},'errors':[]}; p=c=None

def send(s):
    h.require_owned_listener(p,ports[2]); c.send(s)
def offset(): return h.LOG.stat().st_size if h.LOG.exists() else 0
def wait(pattern,start=0,timeout=30):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if p.poll() is not None: raise RuntimeError('game exited '+str(p.returncode))
        m=re.search(pattern,h.read_since(start),re.M)
        if m: return m
        time.sleep(.25)
    raise RuntimeError('missing '+pattern)
def sample(name,settings):
    start=offset(); send(settings+'; fps_max 300; engine_no_focus_sleep 0; gameui_hide; hideconsole'); time.sleep(2)
    send('setpos_exact -6512 -1088 390; setang_exact 0 150 0; getpos_exact'); wait(r'^setpos_exact ',start)
    send('vprof_on'); time.sleep(1); send('vprof_reset'); time.sleep(.5); start=offset(); time.sleep(5); send('vprof_generate_report'); wait(r'END VPROF REPORT',start); send('vprof_off'); data=h.read_since(start)
    (out/(name+'.log')).write_text(data,encoding='utf-8'); timing=re.search(r'Average ([\d.]+) fps, ([\d.]+) ms per frame',data); report['samples'][name]={'fps':float(timing[1]) if timing else None,'ms':float(timing[2]) if timing else None}; print(name,report['samples'][name],flush=True)
try:
    for s in held: s.close()
    with (out/'stdout.log').open('wb') as f:
        p=subprocess.Popen([str(root/'left4dead3.exe'),'-game',str(root/'left4dead3'),'-terror_pause_probe','-novid','-windowed','-w','1280','-h','720','-console','-condebug','-port',str(ports[0]),'+clientport',str(ports[1]),'-netconport',str(ports[2]),'-netconpassword',password,'+con_logfile',h.LOG.name,'+sv_lan','1','+mp_gamemode','coop'],cwd=root,stdout=f,stderr=subprocess.STDOUT)
    print('PID',p.pid,'log',h.LOG,flush=True)
    if not h.wait_for_owned_listener(p,ports[2],40): raise RuntimeError('no console listener')
    c=h.PersistentConsole(password,ports[2],p)
    send('echo VIDEO_PROBE_READY; cvarlist'); wait(r'VIDEO_PROBE_READY',0,30); time.sleep(2)
    send('echo VIDEO_EXACT_BEGIN; r_rootlod; cl_detaildist; cl_detailfade; r_decals; r_drawflecks; mat_software_aa_strength; mat_software_aa_quality; mat_local_contrast_enable; mat_vignette_enable; mat_depth_blur_strength_override; mat_dof_enabled; cl_ragdoll_limit; cl_ragdoll_maxcount; cl_ragdoll_maxcount_generic; cl_ragdoll_maxcount_gib; cl_ragdoll_maxcount_special; cl_ragdoll_physics_enable; cl_phys_maxticks; cl_impacteffects_limit_general; cl_impacteffects_limit_exit; cl_impacteffects_limit_water; cl_player_max_decal_count; cl_footstep_fx; r_threaded_particles; r_threadeddetailprops; cl_particle_fallback_base; cl_particle_fallback_multiplier; cl_particle_sim_fallback_threshold_ms; cl_ejectbrass; r_maxmodeldecal; r_shadowfromworldlights; r_shadow_half_update_rate; r_shadowmaxrendered; r_RainParticleDensity; r_queued_decals; r_queued_ropes; mat_reduceparticles; echo VIDEO_EXACT_END'); wait(r'VIDEO_EXACT_END',0,30)
    send('terror_pause_probe_start coop offline c1m2_streets')
    (out/'cvarlist.log').write_text(h.read_since(0),encoding='utf-8'); print('cvarlist captured',offset(),flush=True)
    try: wait(r"Initializing Director.s script",0,30)
    except RuntimeError:
        send('map c1m2_streets'); wait(r"Initializing Director.s script",0,60)
    for _ in range(20):
        start=offset(); send('getpos_exact')
        try:
            m=wait(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact',start,3)
            if any(abs(float(x))>100 for x in m.groups()): break
        except RuntimeError: pass
    else: raise RuntimeError('camera not ready')
    send('sv_cheats 1; god; director_stop; nb_stop 1'); time.sleep(1)
    sample('old_low','exec terror_lowend.cfg')
    sample('candidate_low','terror_video_effects 0; terror_video_volumetrics 0; terror_video_reflections 0; terror_video_shadows 0; terror_ultra_reflections 0; terror_ultra_surface_reflections 0; mat_reducefillrate 1; mat_bumpmap 0; mat_specular 0; mat_motion_blur_enabled 0; mat_software_aa_strength 0; mat_local_contrast_enable 0; r_shadowrendertotexture 0; r_flashlightdepthtexture 0; r_shadows 0; r_rootlod 2; cl_detaildist 400; cl_detailfade 250; r_propsmaxdist 1000; r_decals 128; r_drawflecks 0; mat_queue_mode -1')
except Exception as e: report['errors'].append(str(e)); print('ERROR',e,flush=True)
finally:
    if p and p.poll() is None:
        try:
            if c: send('quit')
            p.wait(timeout=6)
        except Exception: p.terminate(); p.wait(timeout=10)
    if c: c.close()
    (out/'report.json').write_text(json.dumps(report,indent=2),encoding='utf-8'); print(out/'report.json',flush=True)
