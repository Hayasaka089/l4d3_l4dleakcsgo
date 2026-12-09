"""Isolated ABBA map-tool regressions; no deployment or campaign queue changes."""
from pathlib import Path
import argparse
import datetime
import json
import re
import shutil
import sys
import time
import uuid
import struct

import map_build_pipeline as pipeline
from benchmark_map_compilers import fixture, payloads
from prepare_l4d2_maps import blocks, keys


def lighting_payloads(path):
    result=payloads(path)
    raw=path.read_bytes()
    for lump in (51,52,55,56):
        offset,size,_,_=struct.unpack_from('<4i',raw,8+16*lump)
        result[str(lump)]=raw[offset:offset+size]
    offset,size,_,_=struct.unpack_from('<4i',raw,8+16*35)
    count=struct.unpack_from('<i',raw,offset)[0]
    for i in range(count):
        ident,flags,version,start,length=struct.unpack_from('<IHHii',raw,offset+4+16*i)
        result['gamelump_%08x'%ident]=raw[start:start+length]
    return result


def scene(case):
    text = fixture(blocker=True, mixed=True, stress=True)
    if case == 'detail':
        # A renderable detail brush keeps positive leaf-face entries, exercising
        # the filtered list's retained intersections as well as empty lists.
        world = next(text[a:b] for kind,a,b in blocks(text) if kind == 'world')
        candidate = None
        for hit in re.finditer(r'\bsolid\s*\{',world):
            depth = 1
            end = hit.end()
            while depth:
                if world[end] == '{': depth += 1
                elif world[end] == '}': depth -= 1
                end += 1
            part = world[hit.start():end]
            if 'tools/toolsblocklight' in part:
                candidate = part
                break
        assert candidate
        candidate = re.sub(r'"id" "(\d+)"',lambda m:'"id" "%d"'%(int(m[1])+70000),candidate)
        candidate = candidate.replace('tools/toolsblocklight','concrete/concrete_floor_10')
        def move(match):
            points=[]
            for coord in re.findall(r'\(([^)]+)\)',match[0]):
                x,y,z=map(float,coord.split())
                points.append('(%g %g %g)'%(x+80,y+80,z))
            return '"plane" "'+' '.join(points)+'"'
        candidate = re.sub(r'"plane" "[^"]+"',move,candidate)
        text += '\nentity\n{\n"id" "70000"\n"classname" "func_detail"\n'+candidate+'\n}\n'
    elif case in ('retail_props','c4_props'):
        models = ['models/props_urban/fire_hydrant001.mdl',
                  'models/DeadBodies/cemetary/barricade_c.mdl',
                  'models/props_vehicles/Hmmwv_supply.mdl']
        if case == 'c4_props':
            models = ['models/props_vehicles/pickup_truck_78.mdl',
                      'models/props_vehicles/suv_2001.mdl',
                      'models/DeadBodies/cemetary/oval_192_a.mdl']
        parts, cursor, count = [], 0, 0
        for kind, start, end in blocks(text):
            part = text[start:end]
            if kind != 'entity' or keys(part).get('classname') != 'prop_static':
                continue
            parts.append(text[cursor:start])
            if count < (3 if case == 'c4_props' else 6):
                part = re.sub(r'"model" "[^"]+"', '"model" "'+models[count % 3]+'"', part)
                parts.append(part)
            cursor = end
            count += 1
        parts.append(text[cursor:])
        text = ''.join(parts)
    elif case == 'skybox':
        _, start, end = next(b for b in blocks(text) if b[0] == 'world')
        world = text[start:end]
        geometry = world[world.index('solid\n{'):world.rfind('}')]
        geometry = re.sub(r'"id" "(\d+)"', lambda m: '"id" "%d"' % (int(m[1])+50000), geometry)
        def shift_plane(match):
            coords = re.findall(r'\(([^)]+)\)', match[0])
            shifted=[]
            for coord in coords:
                x,y,z=map(float,coord.split())
                shifted.append('(%g %g %g)' % (x+4096,y,z))
            return '"plane" "'+' '.join(shifted)+'"'
        geometry = re.sub(r'"plane" "[^"]+"',shift_plane,geometry)
        text = text[:end-1] + geometry + text[end-1:]
        text += '\nentity\n{\n"id" "60000"\n"classname" "sky_camera"\n"origin" "4032 -128 128"\n"scale" "16"\n}\n'
        text += '\nentity\n{\n"id" "60001"\n"classname" "prop_static"\n"origin" "4140 0 1"\n"angles" "0 45 0"\n"model" "models/props_urban/fence001_256.mdl"\n"solid" "6"\n}\n'
    if case == 'surfaces':
        # Two regions separated by the stress fixture's wall: 64 point lights,
        # multiple styles, a spot and bumped concrete. No props dilute the
        # direct-surface measurement. Alpha/retail cases exercise props separately.
        text = text.replace('"lightmapscale" "32"','"lightmapscale" "8"')
        pieces, cursor = [], 0
        for kind, start, end in blocks(text):
            if kind == 'entity' and keys(text[start:end]).get('classname') in ('prop_static','light'):
                pieces.append(text[cursor:start]); cursor = end
        pieces.append(text[cursor:]); text = ''.join(pieces)
        for i in range(64):
            x = -200 + (i % 8) * 56
            y = -196 + (i // 8) * 56
            text += '\nentity\n{\n"id" "%d"\n"classname" "light"\n"origin" "%d %d 180"\n"_light" "230 180 120 25"\n"style" "%d"\n}\n' % (80000+i,x,y,32 if i % 11 == 0 else 0)
        text += '\nentity\n{\n"id" "81000"\n"classname" "light_spot"\n"origin" "100 100 190"\n"angles" "80 200 0"\n"_light" "100 150 230 60"\n"_inner_cone" "25"\n"_cone" "50"\n}\n'
    if case == 'displacement':
        # Displacement brushes do not seal the void. Keep a separate solid
        # floor below the raised terrain so this fixture remains watertight.
        floor_start=text.index('solid\n{')
        floor_end=text.index('{',floor_start)+1
        depth=1
        while depth:
            if text[floor_end]=='{': depth+=1
            elif text[floor_end]=='}': depth-=1
            floor_end+=1
        seal=re.sub(r'"id" "(\d+)"',lambda m:'"id" "%d"'%(int(m[1])+90000),text[floor_start:floor_end])
        text=text[:floor_end]+'\n'+seal+'\n'+text[floor_end:]
        disp = 'dispinfo\n{\n"power" "2"\n"startposition" "[-272 272 0]"\n"flags" "0"\n"elevation" "0"\n"subdiv" "0"\n'
        for block in ('normals','distances','alphas'):
            disp += block+'\n{\n'
            for row in range(5):
                values = ['0 0 1']*5 if block == 'normals' else [str(4+(2-abs(row-2))*(2-abs(col-2))*2) if block == 'distances' else '0' for col in range(5)]
                disp += '"row%d" "%s"\n'%(row,' '.join(values))
            disp += '}\n'
        disp += 'triangle_tags\n{\n}\nallowed_verts\n{\n"10" "-1 -1 -1 -1 -1 -1 -1 -1 -1 -1"\n}\n}\n'
        top = re.search(r'side\n\{\n"id" "\d+"\n"plane" "\(-272 272 0\) \(272 272 0\) \(272 -272 0\)".*?\n\}',text,re.S)
        assert top
        text=text[:top.end()-1]+disp+text[top.end()-1:]
        # Retain the original unnormalized sampler for the ignore-normal path.
        text=text.replace('"disableselfshadowing" "0"','"disableselfshadowing" "0"\n"ignorenormals" "1"',2)
        text=re.sub(r'"origin" "([^"\n]+) 1"',lambda m:'"origin" "'+m[1]+' 16"',text)
    return text


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--case',choices=['alpha','retail_props','skybox','detail','surfaces','c4_props','displacement'],default='alpha')
    parser.add_argument('--pair',action='store_true')
    parser.add_argument('--candidate',type=Path)
    parser.add_argument('--baseline',type=Path)
    parser.add_argument('--fast',action='store_true')
    parser.add_argument('--noao',action='store_true')
    args=parser.parse_args()
    root=pipeline.ROOT/'porting/compiler_optimization_v4'
    # Source's legacy mounted-content resolver expands relative paths into a
    # fixed-size buffer. Keep the isolated executable directory short.
    output=root/('v_'+uuid.uuid4().hex[:8])
    tools=output/'tools/bin'
    tools.mkdir(parents=True)
    for src in pipeline.TOOLS.iterdir():
        if src.is_file(): shutil.copy2(src,tools/src.name)
    baseline=output/'baseline.dll'
    candidate=output/'candidate.dll'
    shutil.copy2(args.baseline or root/'vrad_baseline.dll',baseline)
    shutil.copy2(args.candidate or pipeline.ROOT/'utils/vrad/build_maptools/x64/Release/vrad_dll.dll',candidate)
    pipeline.TOOLS=tools
    pipeline.RESOURCE_MODE='background'
    vmf=output/'fixture.vmf'
    vmf.write_text(scene(args.case))
    bsp=vmf.with_suffix('.bsp')
    for tool in ('vbsp','vvis'):
        rc=pipeline.run_stage([str(tools/(tool+'.exe')),'-low','-threads','2','-game',str(pipeline.GAME),str(vmf if tool=='vbsp' else bsp)],output/(tool+'.log'),2)
        assert rc==0,tool
    assert '**** leaked ****' not in (output/'vbsp.log').read_text(encoding='latin-1').lower()
    if args.case == 'displacement':
        assert struct.unpack_from('<4i',bsp.read_bytes(),8+16*26)[1]>0
    unlit=output/'unlit.bsp'
    shutil.copy2(bsp,unlit)
    rad=output/'fixture.rad'
    rad.write_text('forcetextureshadow models/props_urban/fence001_256.mdl\n')
    variants=[('baseline_1',baseline),('candidate_1',candidate),('candidate_2',candidate),('baseline_2',baseline)]
    if args.pair: variants=variants[:2]
    runs=[]
    reference=None
    matches={}
    for label,dll in variants:
        shutil.copy2(dll,tools/'vrad_dll.dll')
        shutil.copy2(unlit,bsp)
        log=output/(label+'.log')
        command=[str(tools/'vrad.exe'),'-both','-final','-low','-threads','2','-bounce','100','-extrasky','4','-staticpropsamplescale','4','-StaticPropLighting','-StaticPropPolys','-textureshadows','-lights',str(rad),'-game',str(pipeline.GAME),str(bsp)]
        if args.fast: command.insert(1,'-fast')
        if args.noao: command.insert(1,'-noao')
        start=time.perf_counter()
        rc=pipeline.run_stage(command,log,2)
        assert rc==0 and pipeline.lighting_valid(bsp),label
        text=log.read_text(encoding='latin-1')
        assert not any(e in text.lower() for e in ('fatal error','could not load',"can't load")),label
        data=lighting_payloads(bsp)
        if reference is None:
            reference=data
            matches={name:True for name in data}
        assert reference.keys()==data.keys()
        for name in data: matches[name] &= reference[name]==data[name]
        shutil.copy2(bsp,output/(label+'.bsp'))
        runs.append({'variant':label,'wall_seconds':time.perf_counter()-start,
                     **pipeline.LAST_STAGE_METRICS,'tool_sha256':pipeline.digest(dll),
                     'alpha_loaded':'Loaded alpha texture' in text,
                     'reuse':re.findall(r'Exact vertex lighting reuse: ([^\r\n]+)',text),
                     'ambient':re.findall(r'Ambient sky work: ([^\r\n]+)',text)})
        pipeline.save(output/'progress.json',{'runs':runs,'payloads_equal_so_far':all(matches.values())})
        print(label+': '+json.dumps(runs[-1]),flush=True)
        assert all(matches.values()),'Lighting output differs'
    result={'case':args.case,'order':'pair' if args.pair else 'ABBA','runs':runs,
            'identical_payloads':matches,'all_equal':all(matches.values()),'installed':False,
            'settings':{'sky_samples':4,'prop_samples':4,'max_bounces':100,'both':True,'full_vvis':True,'fast':args.fast,'noao':args.noao},
            'scope':'Small isolated fixtures with real retail assets, not a complete large-map speed result.'}
    if args.case in ('alpha','skybox'): assert all(r['alpha_loaded'] for r in runs)
    old=[r for r in runs if r['variant'].startswith('baseline')]
    new=[r for r in runs if r['variant'].startswith('candidate')]
    for metric in ('cpu_seconds','wall_seconds'):
        a=sum(r[metric] for r in old)/len(old)
        b=sum(r[metric] for r in new)/len(new)
        result[metric+'_reduction_percent']=100*(1-b/a)
    pipeline.save(output/'result.json',result)
    pipeline.save(root/(args.case+'_latest.json'),{'result':str(output/'result.json')})
    print(json.dumps({'result':str(output/'result.json'),'all_equal':result['all_equal'],
                      'cpu_reduction_percent':result['cpu_seconds_reduction_percent'],
                      'wall_reduction_percent':result['wall_seconds_reduction_percent']}),flush=True)


if __name__=='__main__':main()
