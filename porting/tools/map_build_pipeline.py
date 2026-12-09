"""Checkpointed native map builds. All products are isolated from live maps."""
from pathlib import Path
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
import shutil
import struct
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'porting/l4d2_maps'
TOOLS = ROOT / 'runtime/maptools/bin'
GAME = ROOT.parent / 'game/left4dead3'
PROFILES = {
    'preview': {'sky': 1, 'props': 1, 'bounce': 8, 'fastvis': True},
    'balanced': {'sky': 2, 'props': 1, 'bounce': 20, 'fastvis': False},
    'final': {'sky': 4, 'props': 4, 'bounce': 100, 'fastvis': False},
}
LAST_STAGE_METRICS = {}
RESOURCE_MODE = 'auto'

def resource_budget(mode, maximum, playing):
    """CPU budget/priority only; never changes lighting settings."""
    if mode == 'background' or (mode == 'auto' and playing):
        return min(4, maximum), 0x40  # IDLE_PRIORITY_CLASS
    return maximum, 0x4000  # BELOW_NORMAL_PRIORITY_CLASS

def awake_clock():
    """Windows running-time clock excludes suspend/hibernate."""
    if os.name == 'nt':
        ticks = ctypes.c_ulonglong()
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        if kernel.QueryUnbiasedInterruptTime(ctypes.byref(ticks)):
            return ticks.value / 10000000.0
    return time.monotonic()

def digest(path):
    result = hashlib.sha256()
    with Path(path).open('rb') as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b''):
            result.update(chunk)
    return result.hexdigest()

def save(path, value):
    path = Path(path)
    temp = path.with_suffix(path.suffix + '.tmp')
    temp.write_text(json.dumps(value, indent=2), encoding='utf-8')
    temp.replace(path)

def key(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()

def checkpoint_metadata(path, signature):
    """Partial files and unsuccessful stages are never reusable products."""
    try:
        cached = json.loads(path.with_suffix('.json').read_text())
        step = cached['stage']
        if (cached.get('signature') == signature and step['exit_code'] == 0
                and not step['failed'] and cached['sha256'] == digest(path)):
            return cached
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def lighting_valid(path, indices=(8, 53)):
    size_on_disk = Path(path).stat().st_size
    with Path(path).open('rb') as source:
        data = source.read(1036)
    if data[:4] != b'VBSP' or len(data) < 1036:
        return False
    for i in indices:
        offset, size, version, fourcc = struct.unpack_from('<4i', data, 8 + i * 16)
        if offset < 1036 or size <= 0 or offset + size > size_on_disk:
            return False
    return True

def game_running():
    # Query Windows directly so a hung console utility cannot leave a compiler suspended.
    # Fail closed when process visibility is unavailable.
    if os.name != 'nt':
        return True

    class ProcessEntry(ctypes.Structure):
        _fields_ = [('dwSize', wintypes.DWORD), ('cntUsage', wintypes.DWORD),
                    ('th32ProcessID', wintypes.DWORD), ('th32DefaultHeapID', ctypes.c_size_t),
                    ('th32ModuleID', wintypes.DWORD), ('cntThreads', wintypes.DWORD),
                    ('th32ParentProcessID', wintypes.DWORD), ('pcPriClassBase', wintypes.LONG),
                    ('dwFlags', wintypes.DWORD), ('szExeFile', wintypes.WCHAR * 260)]

    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    snapshot = kernel.CreateToolhelp32Snapshot
    snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    snapshot.restype = wintypes.HANDLE
    first = kernel.Process32FirstW
    next_process = kernel.Process32NextW
    for lookup in (first, next_process):
        lookup.argtypes = [wintypes.HANDLE, ctypes.POINTER(ProcessEntry)]
        lookup.restype = wintypes.BOOL
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    handle = snapshot(0x00000002, 0)  # TH32CS_SNAPPROCESS
    if handle in (None, ctypes.c_void_p(-1).value):
        return True

    game_names = {'left4dead3.exe', 'left4dead3_x86.exe', 'hl2.exe', 'csgo.exe'}
    entry = ProcessEntry()
    entry.dwSize = ctypes.sizeof(entry)
    try:
        if not first(handle, ctypes.byref(entry)):
            return True
        while True:
            if entry.szExeFile.casefold() in game_names:
                return True
            if not next_process(handle, ctypes.byref(entry)):
                return ctypes.get_last_error() != 18  # ERROR_NO_MORE_FILES
    finally:
        kernel.CloseHandle(handle)


def run_stage(command, log, threads):
    LAST_STAGE_METRICS.clear()
    awake_started = awake_clock()
    if log.exists():
        attempts = log.parent / 'attempt_logs'
        attempts.mkdir(exist_ok=True)
        shutil.copy2(log, attempts / (log.stem + '_' + str(time.time_ns()) + log.suffix))
    with log.open('wb') as output:
        if os.name == 'nt':
            # Suspend before startup so the thread pool sees only the CPUs we
            # allow. Affinity also limits legacy tool workers outside that pool.
            startup = subprocess.STARTUPINFO()
            startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            startup.wShowWindow = 0
            import _winapi
            hp, ht, pid, tid = _winapi.CreateProcess(
                None, subprocess.list2cmdline(command), None, None, True,
                0x4 | subprocess.IDLE_PRIORITY_CLASS | subprocess.CREATE_NO_WINDOW,
                None, str(TOOLS), startup_with_handles(startup, output))
            kernel = ctypes.WinDLL('kernel32', use_last_error=True)
            kernel.SetProcessAffinityMask.argtypes = [wintypes.HANDLE, ctypes.c_size_t]
            kernel.GetProcessAffinityMask.argtypes = [wintypes.HANDLE,
                ctypes.POINTER(ctypes.c_size_t), ctypes.POINTER(ctypes.c_size_t)]
            kernel.SetPriorityClass.argtypes = [wintypes.HANDLE, wintypes.DWORD]
            process_mask, system_mask = ctypes.c_size_t(), ctypes.c_size_t()
            ok = kernel.GetProcessAffinityMask(int(hp), ctypes.byref(process_mask), ctypes.byref(system_mask))
            available = [i for i in range(64) if process_mask.value & (1 << i)]
            def adjust():
                budget, priority = resource_budget(RESOURCE_MODE, threads,
                    game_running() if RESOURCE_MODE == 'auto' else False)
                mask = sum(1 << i for i in available[-budget:])
                return (kernel.SetProcessAffinityMask(int(hp), mask) and
                        kernel.SetPriorityClass(int(hp), priority)), budget, priority
            adjusted, budget, priority = adjust() if ok else (False, 0, 0)
            mask = sum(1 << i for i in available[-budget:])
            if not ok or not mask or not adjusted:
                _winapi.TerminateProcess(hp, 1)
                _winapi.CloseHandle(ht)
                _winapi.CloseHandle(hp)
                raise ctypes.WinError(ctypes.get_last_error())
            kernel.ResumeThread.argtypes = [wintypes.HANDLE]
            if kernel.ResumeThread(int(ht)) == 0xffffffff:
                _winapi.TerminateProcess(hp, 1)
                _winapi.CloseHandle(ht)
                _winapi.CloseHandle(hp)
                raise ctypes.WinError(ctypes.get_last_error())
            _winapi.CloseHandle(ht)
            try:
                next_check = time.monotonic()
                heartbeat = log.with_suffix('.activity.json')
                while _winapi.WaitForSingleObject(hp, 1000) == _winapi.WAIT_TIMEOUT:
                    if time.monotonic() >= next_check:
                        # Reapply after the native -low option is parsed, then
                        # react when a game opens/closes without losing a pass.
                        adjusted, budget, priority = adjust()
                        try:
                            save(heartbeat, {'pid': pid, 'updated': time.time(),
                                 'awake_seconds': awake_clock() - awake_started,
                                 'cpu_budget': budget, 'priority_class': priority,
                                 'mode': RESOURCE_MODE, 'limits_applied': bool(adjusted)})
                        except OSError:
                            pass  # A telemetry write must not abandon a running bake.
                        next_check = time.monotonic() + 15
                times = [wintypes.FILETIME() for _ in range(4)]
                kernel.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
                if kernel.GetProcessTimes(int(hp), *(ctypes.byref(t) for t in times)):
                    ticks = [(t.dwHighDateTime << 32) | t.dwLowDateTime for t in times]
                    LAST_STAGE_METRICS.clear()
                    LAST_STAGE_METRICS['cpu_seconds'] = (ticks[2] + ticks[3]) / 10000000.0
                LAST_STAGE_METRICS['awake_seconds'] = awake_clock() - awake_started
                try:
                    save(heartbeat, {'pid': pid, 'status': 'exited',
                                     'exit_code': _winapi.GetExitCodeProcess(hp), **LAST_STAGE_METRICS})
                except OSError:
                    pass
                return _winapi.GetExitCodeProcess(hp)
            finally:
                _winapi.CloseHandle(hp)
        return subprocess.run(command, cwd=TOOLS, stdout=output,
                              stderr=subprocess.STDOUT).returncode

def startup_with_handles(startup, output):
    import msvcrt
    handle = msvcrt.get_osfhandle(output.fileno())
    os.set_handle_inheritable(handle, True)
    startup.dwFlags |= subprocess.STARTF_USESTDHANDLES
    startup.hStdOutput = handle
    startup.hStdError = handle
    startup.hStdInput = None
    # Restrict inheritance to the log handle; do not leak queue-lock handles.
    startup.lpAttributeList = {'handle_list': [handle]}
    return startup

def compile_maps(*args, **kwargs):
    # Protect direct CLI builds as well as the queue entry point.
    import msvcrt
    BASE.mkdir(parents=True, exist_ok=True)
    with (BASE / 'pipeline.lock').open('a+b') as lock:
        lock.seek(0); lock.write(b'0'); lock.flush(); lock.seek(0)
        try:
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError:
            raise RuntimeError('Another map pipeline is already running')
        return _compile_maps(*args, **kwargs)

def _compile_maps(only, geometry_only=False, samples=None, profile='final',
                 threads=None, install=False, resources='auto'):
    if (BASE / 'PAUSED_BY_USER').exists():
        raise RuntimeError('Compilation paused by user; explicit resume required.')
    from prepare_l4d2_maps import blocks, keys
    global RESOURCE_MODE
    if resources not in ('auto', 'background', 'throughput'):
        raise ValueError('Invalid resource mode')
    RESOURCE_MODE = resources
    threads = threads or (max(1, min(4, (os.cpu_count() or 2) // 3)) if resources == 'background'
                          else max(1, (os.cpu_count() or 2) - 2))
    if not 1 <= threads <= (os.cpu_count() or 1):
        raise ValueError('Invalid thread count')
    settings = dict(PROFILES[profile])
    if samples:
        settings.update(sky=samples, props=samples)
    manifest = json.loads((BASE / 'manifest.json').read_text())
    # Increment this file after changing mounted materials/models/lights.rad.
    # Asset edits are external to VMFs and must invalidate their lighting cache.
    revision_path = BASE / 'asset_cache_revision.txt'
    asset_revision = revision_path.read_text() if revision_path.exists() else '1'
    selected = [m for m in manifest if not only or m['name'] in only]
    if only:
        if set(only) - {m['name'] for m in selected}:
            raise ValueError('Unknown selected map')
        selected.sort(key=lambda m: only.index(m['name']))
    result_path = BASE / ('geometry_results.json' if geometry_only else 'compile_results.json')
    records = {r['map']: r for r in json.loads(result_path.read_text())} if result_path.exists() else {}
    failed = False
    for m in selected:
        if (BASE / 'PAUSED_BY_USER').exists():
            return 2
        name = m['name']
        text = Path(m['vmf']).read_text(encoding='latin-1')
        assert digest(m['vmf']) == m['prepared_sha256'], 'Source changed: ' + name
        # Strip lighting-only point entities for the geometry cache identity.
        # All other bytes (including logic/brushes/lightmap scale) still count.
        parts, cursor = [], 0
        for kind, start, end in blocks(text):
            if kind == 'entity' and keys(text[start:end]).get('classname') in (
                    'light_environment', 'light_directional', 'light', 'light_spot',
                    'env_cascade_light', 'shadow_control'):
                parts.append(text[cursor:start]); cursor = end
        parts.append(text[cursor:])
        geometry_text = ''.join(parts)
        vbsp_flags = ['-decompileplanes'] if name == 'c2m3_coaster' else []
        vis_flags = ['-fast'] if settings['fastvis'] else []
        geometry_key = key(['geometry-v2', asset_revision, geometry_text,
                            digest(TOOLS / 'vbsp.exe'), vbsp_flags])
        vis_key = key([geometry_key, digest(TOOLS / 'vvis.exe'),
                       digest(TOOLS / 'vvis_dll.dll'), vis_flags])
        legacy_geometry = key(['pipeline-v1', asset_revision, geometry_text,
                               digest(TOOLS / 'vbsp.exe'), digest(TOOLS / 'vvis_dll.dll'), settings['fastvis']])
        legacy_build = BASE / 'build_cache' / name / legacy_geometry
        legacy_light = key([m['prepared_sha256'], digest(TOOLS / 'vrad_dll.dll'), settings])
        legacy_geometry_ok = None
        build = BASE / 'build_cache' / name / geometry_key
        build.mkdir(parents=True, exist_ok=True)
        vmf = build / (name + '.vmf')
        shutil.copy2(m['vmf'], vmf)
        bsp = vmf.with_suffix('.bsp')
        stages = [('vbsp', vbsp_flags, geometry_key),
                  ('vvis', vis_flags, vis_key)]
        light_key = key([vis_key, m['prepared_sha256'], digest(TOOLS / 'vrad.exe'),
                         digest(TOOLS / 'vrad_dll.dll'), settings])
        if not geometry_only:
            flags = ['-StaticPropLighting', '-StaticPropPolys', '-textureshadows',
                     '-bounce', str(settings['bounce']), '-extrasky', str(settings['sky']),
                     '-staticpropsamplescale', str(settings['props'])]
            stages += [('ldr', ['-ldr'] + flags, light_key), ('hdr', ['-hdr'] + flags, light_key)]
        record = {'map': name, 'status': 'building', 'prepared_sha256': m['prepared_sha256'],
                  'vrad_sha256': digest(TOOLS / 'vrad_dll.dll'), 'profile': profile,
                  'settings': settings, 'threads': threads, 'stages': []}
        record['resources'] = resources
        previous_checkpoint = None
        for stage, flags, identity in stages:
            if (BASE / 'PAUSED_BY_USER').exists():
                save(BASE / 'progress.json', {'status': 'paused_by_user', 'map': name,
                                              'next_stage': stage})
                return 2
            tool = 'vrad' if stage in ('ldr', 'hdr') else stage
            checkpoint = build / (stage + '_' + identity + '.bsp')
            stamp = checkpoint.with_suffix('.json')
            signature = key([identity, stage, flags, digest(TOOLS / (tool + '.exe'))])
            # A checkpoint is accepted only with its own completion marker and
            # byte hash. A partial active BSP is never reused.
            cached = checkpoint_metadata(checkpoint, signature)
            if not cached and legacy_build.exists():
                # Import verified v1 products once instead of discarding work.
                # Old lighting keys omitted the VVIS executable: both upstream
                # signatures must match before any lighting can be imported.
                old_identity = legacy_geometry if stage in ('vbsp', 'vvis') else legacy_light
                old_path = legacy_build / (stage + '_' + old_identity + '.bsp')
                old_signature = key([old_identity, stage, flags, digest(TOOLS / (tool + '.exe'))])
                if stage in ('ldr', 'hdr') and legacy_geometry_ok is None:
                    legacy_geometry_ok = True
                    for old_stage, old_flags in [('vbsp', vbsp_flags), ('vvis', vis_flags)]:
                        old_upstream = legacy_build / (old_stage + '_' + legacy_geometry + '.bsp')
                        expected = key([legacy_geometry, old_stage, old_flags,
                                        digest(TOOLS / (old_stage + '.exe'))])
                        if not checkpoint_metadata(old_upstream, expected):
                            legacy_geometry_ok = False
                            break
                if stage in ('vbsp', 'vvis') or legacy_geometry_ok:
                    cached = checkpoint_metadata(old_path, old_signature)
                    if cached:
                        shutil.copy2(old_path, checkpoint)
                        cached = dict(cached, signature=signature, imported_from=str(old_path))
                        save(stamp, cached)
            if cached:
                previous_checkpoint = checkpoint
                record['stages'].append(cached['stage'])
                continue
            if previous_checkpoint:
                shutil.copy2(previous_checkpoint, bsp)
            if stage == 'ldr':
                # Lighting changes need fresh entities, while retaining cached
                # geometry and PVS. VBSP -onlyents does not rebuild either.
                cmd = [str(TOOLS / 'vbsp.exe'), '-onlyents', '-low', '-threads', str(threads),
                       '-game', str(GAME), str(vmf)]
                entity_log = build / 'onlyents.log'
                entity_code = run_stage(cmd, entity_log, threads)
                entity_text = entity_log.read_text(encoding='latin-1').lower()
                if entity_code != 0 or 'fatal error' in entity_text or '**** leaked ****' in entity_text:
                    raise RuntimeError('Entity refresh failed: ' + name)
            log = build / (stage + '.log')
            command = [str(TOOLS / (tool + '.exe')), *flags, '-low', '-threads', str(threads),
                       '-game', str(GAME), str(vmf if stage == 'vbsp' else bsp)]
            started = time.time()
            save(BASE / 'progress.json', {'map': name, 'stage': stage, 'status': 'running',
                 'started': started, 'log': str(log), 'threads': threads, 'profile': profile})
            print(name + ': ' + stage, flush=True)
            code = run_stage(command, log, threads)
            content = log.read_text(encoding='latin-1').lower()
            errors = [line for line in content.splitlines() if 'error:' in line and
                      "doesn't have a $bottommaterial" not in line]
            bad = code != 0 or bool(errors) or any(x in content for x in
                   ('**** leaked ****', 'fatal error', "can't load", 'could not load'))
            if not bsp.exists():
                bad = True
            if not bad and stage in ('ldr', 'hdr'):
                bad = not lighting_valid(bsp, (8,) if stage == 'ldr' else (8, 53))
            step = {'tool': tool, 'stage': stage, 'command': command, 'exit_code': code,
                    'failed': bad, 'log': str(log), 'seconds': time.time() - started}
            step.update(LAST_STAGE_METRICS)
            record['stages'].append(step)
            if bad:
                record['status'] = 'failed'; failed = True; break
            shutil.copy2(bsp, checkpoint)
            save(stamp, {'signature': signature, 'sha256': digest(checkpoint), 'stage': step})
            previous_checkpoint = checkpoint
        else:
            # Restore the final verified product even when every stage was cached.
            shutil.copy2(previous_checkpoint, bsp)
            assert digest(m['vmf']) == m['prepared_sha256'], 'Source changed during build'
            record.update(status='geometry_compiled' if geometry_only else 'built_pending_install',
                          bsp=str(bsp), bsp_sha256=digest(bsp))
            if install and not geometry_only and not game_running():
                target = GAME / 'maps' / bsp.name
                backup = BASE / 'backup' / ('deploy_' + str(time.time_ns()))
                backup.mkdir(parents=True)
                if target.exists():
                    shutil.copy2(target, backup / target.name)
                temp = target.with_suffix('.bsp.pending')
                try:
                    shutil.copy2(bsp, temp)
                    assert digest(temp) == digest(bsp)
                    if not game_running():
                        temp.replace(target)
                        record.update(status='compiled', bsp=str(target))
                except PermissionError:
                    record['install_note'] = 'Map in use; verified build retained'
            elif install and not geometry_only:
                record['install_note'] = 'Game running; verified build retained'
        records[name] = record
        save(result_path, list(records.values()))
    save(BASE / 'progress.json', {'status': 'finished_with_failures' if failed else 'finished',
                                'maps': [m['name'] for m in selected]})
    return 1 if failed else 0
