"""Reproduce the reported window/ledge obstruction in an owned c1m1 session."""
import argparse
import hashlib
import json
import os
import re
import secrets
import subprocess
import sys
import time
from pathlib import Path

import probe_terror_gameplay as h
sys.path.insert(0, str(h.ROOT/'porting/tools'))
from audit_l4d2_script_corpus import read_pack


def expected_bounds(retail):
    key = 'maps/c1m1_hotel_commentary.txt'
    data = read_pack(retail/'update/pak01_dir.vpk', lambda k: k == key)[key]
    expected = {}
    for block in re.findall(r'\{([^{}]*)\}', data.decode('utf-8', 'replace')):
        kv = dict(re.findall(r'"([^"]+)"\s+"([^"]*)"', block))
        if kv.get('classname') != 'env_player_blocker' or kv.get('mapupdate') != '1':
            continue
        vec = lambda k: tuple(map(float, kv[k].split()))
        expected[vec('origin')] = (vec('mins'), vec('maxs'), int(kv['BlockType']))
    if not expected:
        raise RuntimeError('No authored commentary blockers')
    return expected


def compare_bounds(data, expected):
    vec = r'\(vector : \(([-\d.]+), ([-\d.]+), ([-\d.]+)\)\)'
    pattern = (r'^WALL_BLOCKER env_player_blocker .*? origin=' + vec +
               r' mins=' + vec + r' maxs=' + vec + r' angles=.*? type=(\d+) owner=(\w+)')
    observed = {}
    for m in re.finditer(pattern, data, re.M):
        x = tuple(map(float, m.groups()[:9]))
        observed[x[:3]] = (x[3:6], x[6:9], int(m[10]), m[11])
    rows = []
    for pos, want in expected.items():
        got = observed.get(pos)
        rows.append({'origin': pos, 'expected': want, 'actual': got,
                     'pass': got is not None and got[:3] == want and got[3] == 'm_blockType'})
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game-root', required=True, type=Path)
    ap.add_argument('--retail', type=Path, default=Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2'))
    ap.add_argument('--exercise-movement', action='store_true', help='Also attempt a physical walk from the reported ledge')
    args = ap.parse_args()
    expected = expected_bounds(args.retail)
    root = args.game_root.resolve()
    if (h.ROOT / 'porting').resolve() not in root.parents:
        raise RuntimeError('Use an isolated runtime')
    h.require_exclusive_game_session(root, isolated_concurrent=True)
    game = root / 'left4dead3'
    tag = 'c1m1_window_' + secrets.token_hex(6)
    out = h.OUT / tag
    out.mkdir(parents=True)
    h.LOG = game / (tag + '.log')
    ports, sockets = h.reserve_ports()
    password = secrets.token_hex(24)
    command = [str(root / 'left4dead3.exe'), '-game', str(game), '-allowmultiple',
               '-novid', '-windowed', '-w', '1280', '-h', '720', '-console',
               '-port', str(ports[0]), '+clientport', str(ports[1]), '-netconport',
               str(ports[2]), '-netconpassword', password, '+con_logfile', h.LOG.name,
               '+sv_lan', '1', '+mp_gamemode', 'coop', '+developer', '1', '+map', 'c1m1_hotel']
    report = {'samples': {}, 'errors': [], 'hashes': {}}
    script = game/'scripts/vscripts'/(tag+'.nut')
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text('''local p=GetListenServerHost();
printl("WALL_STATE "+p.GetOrigin()+" velocity="+p.GetVelocity()+" flags="+NetProps.GetPropInt(p,"m_fFlags"));
local center=Vector(2319.999512,7543.968750,2656.031250);
foreach (cls in ["env_player_blocker","env_physics_blocker","func_playerinfected_clip","func_playerghostinfected_clip","script_clip_vphysics","func_clip_vphysics"]) {
 local e=null;
 while ((e=Entities.FindByClassname(e,cls))!=null) {
  local o=e.GetOrigin(), lo=e.GetBoundingMins(), hi=e.GetBoundingMaxs();
  local type=-1, owner="none";
  foreach(prop in ["m_blockType","m_nBlockType"]) if(NetProps.HasProp(e,prop)) {type=NetProps.GetPropInt(e,prop); owner=prop;}
  printl("WALL_BLOCKER "+cls+" id="+e.GetEntityIndex()+" name="+e.GetName()+" origin="+o+" mins="+lo+" maxs="+hi+" angles="+e.GetAngles()+" type="+type+" owner="+owner);
 }
}
printl("WALL_DONE");
''', encoding='ascii')
    for f in [game/'bin/x64/client.dll', game/'bin/x64/server.dll', root/'bin/x64/engine.dll']:
        report['hashes'][f.name] = hashlib.sha256(f.read_bytes()).hexdigest()
    proc = conn = None

    def send(command):
        h.require_owned_listener(proc, ports[2])
        conn.send(command)

    def offset():
        return h.LOG.stat().st_size if h.LOG.exists() else 0

    def expect(pattern, start, timeout=10):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError('Game exited: ' + str(proc.returncode))
            match = re.search(pattern, h.read_since(start), re.M)
            if match:
                return match
            time.sleep(.15)
        raise RuntimeError('Missing evidence: ' + pattern)

    def state(label):
        start = offset()
        send('getpos_exact; script_execute '+tag)
        expect(r'^WALL_DONE\s*$', start)
        expect(r'^setpos_exact ', start)
        data = h.read_since(start)
        report['samples'][label] = data
        print(label, '\n'.join(x for x in data.splitlines() if x.startswith(('WALL_STATE', 'setpos_exact'))), flush=True)
        coords = re.search(r'WALL_STATE \(vector : \(([-\d.]+), ([-\d.]+), ([-\d.]+)\)\)', data)
        return tuple(float(x) for x in coords.groups()) if coords else None

    def walk(label, options, buttons='+forward'):
        send('-forward; -duck; -jump; ' + options + '; setpos_exact 2318.334473 7409.459961 2656.031250; setang_exact 0 89.362991 0')
        time.sleep(.35)
        pos = state(label + '_start')
        if not pos or any(abs(a-b)>32 for a,b in zip(pos,(2318.334473,7409.459961,2656.031250))):
            raise RuntimeError('Server did not reach requested position: '+str(pos))
        send(buttons)
        time.sleep(.7)
        state(label + '_moving')
        time.sleep(.6)
        state(label + '_held')
        send('-forward; -duck; -jump')
        state(label + '_end')

    try:
        for s in sockets:
            s.close()
        with (out/'stdout.log').open('wb') as stdout:
            env = dict(os.environ, VPROJECT=str(game))
            proc = subprocess.Popen(command, cwd=root, env=env, stdout=stdout, stderr=subprocess.STDOUT)
        if not h.wait_for_owned_listener(proc, ports[2], 90):
            raise RuntimeError('No owned console')
        conn = h.PersistentConsole(password, ports[2], proc)
        expect(r"Initializing Director's script", 0, 120)
        for _ in range(35):
            start = offset()
            send('script if(GetListenServerHost()!=null) printl("WALL_READY "+GetListenServerHost().GetTeam())')
            try:
                expect(r'^WALL_READY 2\s*$', start, 3)
                break
            except RuntimeError:
                if proc.poll() is not None:
                    raise
        else:
            raise RuntimeError('No survivor host')
        for _ in range(20):
            start = offset()
            send('getpos_exact')
            try:
                m = expect(r'^setpos_exact ([\d.-]+) ([\d.-]+) ([\d.-]+);setang_exact', start, 5)
                if any(abs(float(v)) > 100 for v in m.groups()):
                    break
            except RuntimeError:
                pass
        else:
            raise RuntimeError('No initialized camera')
        send('sv_cheats 1; god; nb_stop 1; engine_no_focus_sleep 0; gameui_hide; hideconsole')
        state('initial_blockers')
        report['bounds_checks'] = compare_bounds(report['samples']['initial_blockers'], expected)
        passed = sum(row['pass'] for row in report['bounds_checks'])
        print(f'Original commentary bounds: {passed}/{len(expected)} exact matches', flush=True)
        for row in report['bounds_checks']:
            if not row['pass']:
                print('MISMATCH', row, flush=True)
        if passed != len(expected):
            report['errors'].append('Authored bounds mismatch')
        if args.exercise_movement:
            time.sleep(12)
            send('director_stop')
            walk('stand', 'cl_predict 1')
            walk('duck', 'cl_predict 1', '+duck; +forward')
            walk('no_prediction', 'cl_predict 0')
            walk('turbo_physics', 'cl_predict 1; sv_turbophysics 1')
    except Exception as exc:
        report['errors'].append(str(exc))
    finally:
        if proc is not None and proc.poll() is None:
            try:
                if conn:
                    send('-forward; -duck; -jump; quit')
                proc.wait(timeout=10)
            except Exception:
                proc.terminate()
                proc.wait(timeout=10)
        if conn:
            conn.close()
        script.unlink(missing_ok=True)
        if h.LOG.exists():
            (out/'console.log').write_bytes(h.LOG.read_bytes())
        (out/'report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print(out/'report.json', report['errors'], flush=True)
    return bool(report['errors'])


if __name__ == '__main__':
    raise SystemExit(main())
