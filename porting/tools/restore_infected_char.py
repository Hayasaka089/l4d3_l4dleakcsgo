"""Prepare the original burn atlas bindings and deploy the matching shader atomically.

Default: stage only; --apply installs only with the game stopped and all tests passed.
Original base textures, normals, wound and rain masks are never overwritten.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import struct

import rebuild_retail_rain_masks as retail

ROOT = retail.ROOT
GAME = retail.GAME.parent
STAGE = ROOT / 'porting/infected_char_stage_20261205'
SRC = ROOT / 'materialsystem/stdshaders'


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def stage():
    STAGE.mkdir(exist_ok=False)
    entries = retail.index_vpks()
    manifest = {}
    def put(rel, data, original=None):
        dest = STAGE / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        manifest[rel] = {'new':sha(dest),'original':original}

    for path in sorted((retail.GAME/'materials/models/infected').rglob('*.vmt')):
        if path.parent.name not in retail.SPECIALS:
            continue
        raw = path.read_bytes()
        t = raw.decode('latin1')
        if retail.param(t,'phong') != '1' or retail.param(t,'phongwarptexture'):
            continue
        assert not retail.param(t,'charburntexture'), path
        detail = retail.norm(retail.param(t,'detail'))
        is_burn = retail.param(t,'detailblendmode') == '2' and detail in (
            'models/infected/common/l4d2/ci_burning','effects/burned','overlays/burnt002')
        burn = detail if is_burn else ('effects/burned' if 'l4d1' in path.stem else 'models/infected/common/l4d2/ci_burning')
        key = 'materials/'+burn+'.vtf'
        assert key in entries and retail.retail(entries,key).startswith(b'VTF\0'), key
        scale = retail.param(t,'detailscale') if is_burn else '4'
        scale = scale or '4'
        nl = '\r\n' if '\r\n' in t else '\n'
        pos = t.index('{')+1
        t=t[:pos]+nl+nl.join(['    "$charburn" "0"',f'    "$charburntexture" "{burn}"',f'    "$charburnscale" "{scale}"',f'    "$charburnreplacedetail" "{int(is_burn)}"'])+nl+t[pos:]
        # Copy the raw replicated burn amount before any authored Multiply/Clamp.
        # Existing BurnLevel / BBQLevel and blood detail proxies remain unchanged.
        match = re.search(r'(?i)\bProxies\b["\s]*\{',t)
        proxy=nl+'    BurnLevel'+nl+'    {'+nl+'        resultVar "$charburn"'+nl+'    }'+nl
        if match:
            t=t[:match.end()]+proxy+t[match.end():]
        else:
            pos=t.rfind('}');t=t[:pos]+nl+'    Proxies'+nl+'    {'+proxy+'    }'+nl+t[pos:]
        rel=path.relative_to(GAME).as_posix()
        put(rel,t.encode('latin1'),sha(path))

    for name in ('ci_body_include.vmt','bp_body_include.vmt'):
        path=retail.GAME/'materials/models/infected/common/l4d2'/name
        raw=path.read_bytes()
        assert retail.param(raw.decode('latin1'),'detailblendfactor')=='0'
        # Restore the authored signed-red detail coverage (not global saturation).
        new,n=re.subn(rb'(?im)^(\s*\$DETAILBLENDFACTOR\s+)0(?=\s|$)',rb'\g<1>1',raw)
        assert n==1,path
        put(path.relative_to(GAME).as_posix(),new,sha(path))

    dll=SRC/'build_terror/x64/Release/stdshader_dx9.dll'
    raw=dll.read_bytes(); pe=struct.unpack_from('<I',raw,60)[0]
    assert raw[pe:pe+4]==b'PE\0\0' and struct.unpack_from('<H',raw,pe+4)[0]==0x8664
    for name in ('phong_ps20b.fxc','infected_material_fxc.h','infected_ps30.fxc'):
        rel='platform/shaders/src/'+name
        put(rel,(SRC/name).read_bytes(),sha(GAME/rel) if (GAME/rel).exists() else None)
    rel='bin/x64/stdshader_dx9.dll'
    put(rel,raw,sha(GAME/rel))
    (STAGE/'manifest.json').write_text(json.dumps(manifest,indent=2))
    print('Staged',len(manifest),'files; VMTs',sum(p.endswith('.vmt') for p in manifest))


def deploy(runtime_only=False):
    results=json.loads((ROOT/'porting/shader_build/infected_char_20261205/results.json').read_text())
    assert len(results)>0 and all(r['hr']>=0 for r in results),'HLSL failures'
    if not runtime_only:
        # No replacement of a loaded game DLL or mismatch between source and DLL.
        running=subprocess.run(['powershell','-NoProfile','-Command',
            'if(Get-Process left4dead3,left4dead3_dedicated,srcds -ErrorAction SilentlyContinue){exit 1}; exit 0']).returncode
        assert running==0,'Close the game before applying the prepared update.'
    manifest=json.loads((STAGE/'manifest.json').read_text())
    backup=ROOT/'porting'/('infected_char_deploy_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
    plan=[]
    for target in ([ROOT/'runtime'] if runtime_only else [ROOT/'runtime',GAME]):
        for rel,h in manifest.items():
            source=STAGE/rel; dest=target/rel; old=sha(dest) if dest.exists() else None
            assert sha(source)==h['new']
            assert old in (h['original'],h['new']),('unexpected concurrent edit',dest)
            if old==h['new']:continue
            saved=backup/target.name/rel
            if old:
                saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,saved);assert sha(saved)==old
            plan.append((source,dest,saved,old,h['new']))
    backup.mkdir(parents=True,exist_ok=True)
    (backup/'manifest.json').write_text(json.dumps([[str(x) if isinstance(x,Path) else x for x in p] for p in plan],indent=2))
    done=[]
    try:
        for source,dest,saved,old,new in plan:
            assert (sha(dest) if dest.exists() else None)==old
            dest.parent.mkdir(parents=True,exist_ok=True)
            temp=dest.with_name(dest.name+'.char.tmp');assert not temp.exists()
            shutil.copy2(source,temp);os.replace(temp,dest);done.append((dest,saved,old));assert sha(dest)==new
    except Exception:
        for dest,saved,old in reversed(done):
            if old:shutil.copy2(saved,dest)
            else:dest.unlink()
        raise
    print('PASS',len(plan),'files; backup',backup)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--apply',action='store_true')
    parser.add_argument('--runtime-only',action='store_true')
    args=parser.parse_args()
    if args.apply or args.runtime_only:deploy(args.runtime_only)
    else:stage()
