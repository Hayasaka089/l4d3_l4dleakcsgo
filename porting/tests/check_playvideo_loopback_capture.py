"""Compare actual WASAPI endpoint recordings with the decoded source tracks.

No third-party Python packages. The endpoint contains the whole device mix;
source correlation and zero-master measurements distinguish movie audio from
ambient menu audio. This does not measure A/V lip-sync or speaker acoustics.
"""
import argparse
from array import array
import json
import math
from pathlib import Path
import subprocess

RATE = 4000


def pcm(path):
    return array('h', subprocess.check_output([
        'ffmpeg', '-v', 'error', '-i', str(path), '-map', '0:a:0',
        '-ac', '1', '-ar', str(RATE), '-f', 's16le', '-']))


def rms(data):
    return math.sqrt(sum(x*x for x in data)/max(1,len(data))) / 32768


def source_matches(source, recorded):
    # Search an independent lag for each window; monotonic and consistent lags
    # are expected from a correctly paced movie. A pure tone is periodic, so
    # its correlation verifies content but cannot determine unique latency.
    results = []
    n = RATE // 10
    prefix = [0]
    for x in recorded:
        prefix.append(prefix[-1] + x*x)
    for second in (2, 5, 8, 11, 14):
        if (second+1)*RATE >= len(source):
            continue
        # Choose the most energetic 100 ms window near the requested second.
        starts = range(second*RATE, (second+1)*RATE-n, n)
        start = max(starts, key=lambda i: sum(x*x for x in source[i:i+n]))
        a = source[start:start+n]
        aa = sum(x*x for x in a)
        if aa < n*16:
            continue
        # WASAPI begins just before sending playvideo. Permit modest negative
        # lag for endpoint packet alignment; never count audio after EOF.
        lo = max(0, start-RATE//4)
        hi = min(len(recorded)-n, start+RATE*2)
        best = (-1.0, None, None)
        for j in range(lo, hi+1):
            bb = prefix[j+n]-prefix[j]
            if bb < n*16:
                continue
            dot = sum(x*y for x,y in zip(a,recorded[j:j+n]))
            c = dot/math.sqrt(aa*bb)
            if c > best[0]:
                best = (c, (j-start)/RATE, math.sqrt(bb/aa))
        results.append(dict(source_time=start/RATE, correlation=best[0], lag_seconds=best[1], rms_gain=best[2]))
    return results


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('capture_dir', type=Path)
    p.add_argument('--game-root', type=Path, default=Path(__file__).resolve().parents[3]/'game')
    args=p.parse_args()
    report=json.loads((args.capture_dir/'result.json').read_text(encoding='utf-8'))
    assert len(report['cases'])==4 and all(c['pass'] for c in report['cases'])
    audio={name:pcm(args.capture_dir/(name+'.wav')) for name in ('baseline','case0','case1','case2','case3','restored')}
    result={'endpoint_rms':{k:rms(v) for k,v in audio.items()}, 'cases':{}}
    for idx in (0,1):
        case=report['cases'][idx]
        source=pcm(args.game_root/'left4dead3'/'media'/case['asset'])
        matches=source_matches(source,audio['case'+str(idx)])
        result['cases'][str(idx)]={'asset':case['asset'],'source_rms':rms(source),'matches':matches}
    # The interval 2..10 s is inside both 12-second MP4 playbacks.
    audible=rms(audio['case0'][2*RATE:10*RATE])
    muted=rms(audio['case2'][2*RATE:10*RATE])
    result['mp4_mid_playback_rms']={'volume_0_65':audible,'volume_zero':muted}
    result['source_match_pass']=all(sum(m['correlation']>.80 for m in c['matches'])>=2 for c in result['cases'].values())
    result['master_mute_pass']=audible>0.0001 and muted<audible*0.01
    result['original_settings_restored']=report['original']==report['restored']
    (args.capture_dir/'loopback_analysis.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,indent=2))
    return int(not all(result[k] for k in ('source_match_pass','master_mute_pass','original_settings_restored')))


if __name__=='__main__':
    raise SystemExit(main())
