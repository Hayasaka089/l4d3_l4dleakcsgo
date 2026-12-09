"""Read-only sampling of the explicitly selected map build, then verify and pause."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import datetime
import json
import re
import time
import argparse
import map_build_pipeline as pipeline

BASE = pipeline.BASE
parser = argparse.ArgumentParser()
parser.add_argument('--plan', type=Path, required=True)
args = parser.parse_args()
PLAN = json.loads(args.plan.read_text(encoding='utf-8-sig'))
OUT = Path(PLAN['audit_directory'])
NAME = PLAN['map']
KERNEL = ctypes.WinDLL('kernel32', use_last_error=True)
KERNEL.OpenProcess.restype = wintypes.HANDLE
KERNEL.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)]*4
KERNEL.CloseHandle.argtypes = [wintypes.HANDLE]

def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()

def load(path):
    try:
        return json.loads(Path(path).read_text(encoding='utf-8-sig'))
    except (OSError, ValueError):
        return {}

def cpu_seconds(pid):
    if not pid:
        return None
    handle = KERNEL.OpenProcess(0x1000, False, pid)
    if not handle:
        return None
    try:
        times = [wintypes.FILETIME() for _ in range(4)]
        if KERNEL.GetProcessTimes(handle, *(ctypes.byref(t) for t in times)):
            ticks = [(t.dwHighDateTime << 32) | t.dwLowDateTime for t in times]
            return (ticks[2]+ticks[3])/10000000.0
    finally:
        KERNEL.CloseHandle(handle)

def landmark(text):
    markers = ['Setting up ray-trace', 'BuildFacelights:', 'BuildVisLeafs:',
        'GatherLight:', 'FinalLightFace:', 'ThreadComputeLeafAmbient:',
        'Computing detail prop lighting', 'ThreadComputeStaticPropLighting:',
        'Slowest props', 'BasePortalVis:', 'PortalFlow:', 'Writing ']
    hits = [(text.rfind(marker), marker.rstrip(':')) for marker in markers]
    index, name = max(hits)
    if index < 0:
        return 'startup', ''
    tail = text[index:].split('\n', 1)[0]
    return name, tail[-200:]

def finish(queue):
    records = load(BASE/'compile_results.json')
    record = next((r for r in records if r['map']==NAME), {}) if isinstance(records,list) else {}
    report = {'map': NAME, 'finished_utc': utc(), 'queue': queue, 'record': record,
              'visual_validation': 'pending in game', 'verification': {}}
    try:
        assert record.get('status') in ('compiled','built_pending_install')
        manifest = load(BASE/'manifest.json')
        source = next(m for m in manifest if m['name']==NAME)
        assert source['prepared_sha256']==PLAN['vmf_sha256']==record['prepared_sha256']
        assert pipeline.digest(source['vmf'])==PLAN['vmf_sha256']
        assert record['vrad_sha256']==PLAN['tool_hashes']['vrad_dll.dll']
        for name, expected in PLAN['tool_hashes'].items():
            assert pipeline.digest(pipeline.TOOLS/name)==expected
        assert [s['stage'] for s in record['stages']]==['vbsp','vvis','ldr','hdr']
        assert all(s['exit_code']==0 and not s['failed'] for s in record['stages'])
        assert pipeline.digest(record['bsp'])==record['bsp_sha256']
        assert pipeline.lighting_valid(record['bsp'])
        if record['status']=='compiled':
            installed = pipeline.GAME/'maps'/(NAME+'.bsp')
            assert Path(record['bsp']).resolve()==installed.resolve()
            assert pipeline.digest(installed)==record['bsp_sha256']
        report['verification'] = {'source':True,'tools':True,'stages':True,
            'bsp_hash':True,'lighting_ldr_hdr':True,'installed':record['status']=='compiled'}
        report['status'] = 'verified_installed' if record['status']=='compiled' else 'verified_pending_install'
        report['stage_timings'] = [{k:s.get(k) for k in ('stage','seconds','awake_seconds','cpu_seconds')}
                                  for s in record['stages']]
        report['successful_stage_wall_seconds'] = sum(s['seconds'] for s in record['stages'])
        report['successful_stage_awake_seconds'] = sum(s.get('awake_seconds',s['seconds']) for s in record['stages'])
        report['worker_cpu_seconds'] = sum(s.get('cpu_seconds',0) for s in record['stages'])
        costs = []
        for stage in record['stages']:
            text = Path(stage['log']).read_text(encoding='latin-1')
            costs.extend({'stage':stage['stage'],'prop':int(i),'worker_elapsed_seconds':float(seconds),'model':model.strip()}
                for i,seconds,model in re.findall(r'prop (\d+): ([\d.]+) s, model ([^\r\n]+)',text))
        report['slow_props'] = costs
    except (AssertionError, OSError, KeyError, StopIteration, TypeError) as error:
        report['status'] = 'verification_failed'
        report['error'] = repr(error)
    pipeline.save(OUT/'report.json', report)
    (BASE/'PAUSED_BY_USER').write_text('Only '+NAME+' authorized; build ended. Resume other maps only on explicit request.')
    pipeline.save(BASE/'queue_status.json', {'status':'paused_by_user','map':NAME,
        'build_result':report['status'],'audit':str(OUT/'report.json'),'resume_requires_user':True})
    pipeline.save(BASE/'progress.json', {'status':'paused_by_user','map':NAME,'build_result':report['status']})
    with (OUT/'NOTES.md').open('a',encoding='utf-8') as output:
        output.write('\n## Final result\n\n'+json.dumps({k:report.get(k) for k in
            ('status','stage_timings','successful_stage_awake_seconds','worker_cpu_seconds')},indent=2)+'\n')
    print(json.dumps({'status':report['status'],'report':str(OUT/'report.json')}),flush=True)

def main():
    old_key = None
    while True:
        queue = load(BASE/'queue_status.json')
        if queue.get('maps')==[NAME] and queue.get('status') in ('finished','finished_with_failures'):
            finish(queue)
            return
        if (BASE/'PAUSED_BY_USER').exists():
            print('Pause guard present; audit stopped without restarting any worker.',flush=True)
            return
        progress = load(BASE/'progress.json')
        if progress.get('map')==NAME and progress.get('log'):
            path = Path(progress['log'])
            try:
                text = path.read_text(encoding='latin-1')
            except OSError:
                text = ''
            activity = load(path.with_suffix('.activity.json'))
            name, line = landmark(text)
            sample = {'utc':utc(),'stage':progress.get('stage'),'started':progress.get('started'),
                'landmark':name,'progress_line':line,'activity':activity,
                'cpu_seconds_now':cpu_seconds(activity.get('pid'))}
            with (OUT/'samples.jsonl').open('a',encoding='utf-8') as output:
                output.write(json.dumps(sample)+'\n')
            current_key = (progress.get('started'),name)
            if current_key != old_key:
                with (OUT/'events.jsonl').open('a',encoding='utf-8') as output:
                    output.write(json.dumps(sample)+'\n')
                old_key = current_key
            pipeline.save(OUT/'latest.json',sample)
        time.sleep(15)

if __name__=='__main__':
    main()
