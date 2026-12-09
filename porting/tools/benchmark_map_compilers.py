"""Small isolated A/B fixture. Never installs a map or resumes campaign queues."""
from pathlib import Path
import argparse
import json
import shutil
import struct
import time
import zipfile
import io
import map_build_pipeline as pipeline

ROOT = pipeline.ROOT
BASE = ROOT / 'porting/compiler_benchmark'
TOOLS = BASE / 'tools/bin'

def fixture(blocker=False, mixed=False, stress=False):
    counter = 1
    def ident():
        nonlocal counter
        counter += 1
        return counter
    def solid(lo, hi, material):
        x,y,z = lo; X,Y,Z = hi
        planes = [((x,y,z),(X,y,z),(X,Y,z)), ((x,Y,Z),(X,Y,Z),(X,y,Z)),
                  ((x,y,Z),(X,y,Z),(X,y,z)), ((X,Y,Z),(x,Y,Z),(x,Y,z)),
                  ((x,Y,Z),(x,y,Z),(x,y,z)), ((X,y,Z),(X,Y,Z),(X,Y,z))]
        text = 'solid\n{\n"id" "%d"\n' % ident()
        for plane in planes:
            text += 'side\n{\n"id" "%d"\n' % ident()
            text += '"plane" "%s"\n' % ' '.join('(%s)' % ' '.join(map(str,p)) for p in plane)
            # Choose nonparallel tangent axes for each plane.
            a,b,c = plane
            normal_z = a[2] == b[2] == c[2]
            normal_x = a[0] == b[0] == c[0]
            u = '[0 1 0 0] 0.25' if normal_x else '[1 0 0 0] 0.25'
            v = '[0 -1 0 0] 0.25' if normal_z else '[0 0 -1 0] 0.25'
            text += ('"material" "%s"\n"uaxis" "%s"\n"vaxis" "%s"\n'
                     '"rotation" "0"\n"lightmapscale" "32"\n"smoothing_groups" "0"\n}\n') % (material,u,v)
        return text + '}\n'
    text = 'versioninfo\n{\n"editorversion" "400"\n"formatversion" "100"\n}\n'
    text += 'world\n{\n"id" "1"\n"classname" "worldspawn"\n"skyname" "sky_l4d_c1_1_hdr"\n'
    text += solid((-272,-272,-32),(272,272,0),'concrete/concrete_floor_10')
    for lo,hi in [((-272,-272,0),(-256,272,272)),((256,-272,0),(272,272,272)),
                  ((-256,-272,0),(256,-256,272)),((-256,256,0),(256,272,272)),
                  ((-256,-256,256),(256,256,272))]:
        text += solid(lo,hi,'tools/toolsskybox')
    if blocker:
        text += solid((24,24,0),(48,48,100),'tools/toolsblocklight')
    if stress:
        text += solid((-4,-256,0),(4,256,230),'concrete/concrete_floor_10')
    text += '}\n'
    entities = [dict(classname='light_environment',origin='0 0 200',angles='0 125 0',pitch='-32',
                     _light='255 232 195 406',_ambient='175 195 210 112',SunSpreadAngle='1'),
                dict(classname='info_player_start',origin='0 0 24'),
                dict(classname='env_cascade_light',origin='0 0 200',enabled='1',StartDisabled='0',uselightenvangles='1')]
    for i in range(12):
        models = ['models/props_furniture/hotel_chair.mdl',
                  'models/props_urban/plastic_chair001.mdl',
                  'models/props_unique/elevator_pulley01.mdl']
        entities.append(dict(classname='prop_static',origin=f'{-180+(i%4)*110} {-140+(i//4)*120} 1',
                             angles=f'0 {i*23} 0',model=models[i%3] if mixed else models[0],
                             solid='6',disableshadows='0',disableselfshadowing='0'))
    if stress:
        for y in (-160, 0, 160):
            entities.append(dict(classname='prop_static', origin=f'70 {y} 1',angles='0 125 0',
                model='models/props_urban/fence001_256.mdl',solid='6'))
        for i in range(8):
            entities.append(dict(classname='light',origin=f'100 {-160+i*40} 80',
                                 _light='230 180 120 100',_lightHDR='-1 -1 -1 1'))
        entities.append(dict(classname='light_directional',origin='0 0 200',angles='0 20 0',
                             pitch='-35',_light='175 195 210 30',SunSpreadAngle='1'))
    for entity in entities:
        text += 'entity\n{\n"id" "%d"\n' % ident()
        text += ''.join('"%s" "%s"\n' % item for item in entity.items()) + '}\n'
    return text

def payloads(path):
    data = path.read_bytes()
    result = {}
    for i in (8,53):
        off,size,version,cc = struct.unpack_from('<4i',data,8+16*i)
        result[str(i)] = data[off:off+size]
    off,size,version,cc = struct.unpack_from('<4i',data,8+16*40)
    with zipfile.ZipFile(io.BytesIO(data[off:off+size])) as archive:
        for name in archive.namelist():
            if name.endswith('.vhv'):
                result[name] = archive.read(name)
    return result

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--blocker', action='store_true')
    parser.add_argument('--mixed', action='store_true')
    parser.add_argument('--stress', action='store_true')
    parser.add_argument('--alpha', action='store_true')
    args = parser.parse_args()
    pipeline.RESOURCE_MODE = 'background'
    TOOLS.mkdir(parents=True,exist_ok=True)
    # Independent copies: never mutate tools or outputs used by other builds.
    for source in pipeline.TOOLS.iterdir():
        if source.is_file() and not (TOOLS/source.name).exists():
            shutil.copy2(source,TOOLS/source.name)
    original_dll = pipeline.TOOLS/'vrad_dll.dll'
    optimized_dll = ROOT/'utils/vrad/build_maptools/x64/Release/vrad_dll.dll'
    pipeline.TOOLS = TOOLS
    vmf = BASE/'compiler_fixture.vmf';vmf.write_text(fixture(args.blocker,args.mixed,args.stress))
    bsp = vmf.with_suffix('.bsp')
    for tool,flags in [('vbsp',[]),('vvis',[])]:
        code = pipeline.run_stage([str(TOOLS/(tool+'.exe')),*flags,'-low','-threads','2',
                    '-game',str(pipeline.GAME),str(vmf if tool=='vbsp' else bsp)],BASE/(tool+'.log'),2)
        assert code==0,tool
    assert '**** leaked ****' not in (BASE/'vbsp.log').read_text(encoding='latin-1').lower()
    unlit = BASE/'unlit.bsp';shutil.copy2(bsp,unlit)
    results = []; outputs = []
    variants = [('baseline_1',original_dll),('optimized_1',optimized_dll),
                ('optimized_2',optimized_dll),('baseline_2',original_dll)]
    if args.alpha:
        variants = variants[:2]  # Alpha regression case; timing is not ABBA.
        (BASE/'fixture.rad').write_text('forcetextureshadow models/props_urban/fence001_256.mdl\n')
    for label,dll in variants:
        shutil.copy2(dll,TOOLS/'vrad_dll.dll');shutil.copy2(unlit,bsp)
        started = time.perf_counter()
        command = [str(TOOLS/'vrad.exe'),'-both','-low','-threads','2','-bounce','20',
                   '-extrasky','4','-staticpropsamplescale','4','-StaticPropLighting',
                   '-StaticPropPolys','-textureshadows','-game',str(pipeline.GAME),str(bsp)]
        if args.alpha:
            command[1:1] = ['-lights', str(BASE/'fixture.rad')]
        code = pipeline.run_stage(command,BASE/(label+'.log'),2)
        assert code==0 and pipeline.lighting_valid(bsp),label
        output = BASE/(label+'.bsp');shutil.copy2(bsp,output);outputs.append(payloads(output))
        results.append({'build':label,'seconds':time.perf_counter()-started,
                        **pipeline.LAST_STAGE_METRICS,'vrad_sha256':pipeline.digest(dll)})
    assert all(outputs[0].keys()==output.keys() for output in outputs[1:])
    matches = {name:all(outputs[0][name]==output[name] for output in outputs[1:]) for name in outputs[0]}
    result = {'runs':results,'identical_lighting_payloads':matches,
              'all_equal':all(matches.values()),'installed':False}
    result['blocker_fixture'] = args.blocker
    result['mixed_models'] = args.mixed
    result['stress'] = args.stress
    result['alpha_loaded'] = all('Loaded alpha texture' in (BASE/(label+'.log')).read_text(encoding='latin-1') for label,_ in variants) if args.alpha else False
    result_name = 'results' + ('_mixed' if args.mixed else '') + ('_blocker' if args.blocker else '') + ('_stress' if args.stress else '') + ('_alpha' if args.alpha else '') + '.json'
    pipeline.save(BASE/result_name,result)
    print(json.dumps(result),flush=True)
    assert result['all_equal'], 'Lighting output differs; investigate before deployment'
    if args.alpha:
        assert result['alpha_loaded'], 'Alpha regression did not load an alpha shadow texture'

if __name__=='__main__':main()
