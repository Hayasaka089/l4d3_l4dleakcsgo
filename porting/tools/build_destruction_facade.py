"""Build a separate playable three-storey destruction fixture, never a campaign replacement."""
from pathlib import Path
import argparse
import json
import shutil
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'porting/build_validation/destruction/facade'
GAME = ROOT.parent / 'game/left4dead3'
TOOLS = ROOT / 'runtime/maptools/bin'


def fixture():
    serial = 1
    entities = []

    def ident():
        nonlocal serial
        serial += 1
        return serial

    def solid(lo, hi, material):
        x, y, z = lo
        X, Y, Z = hi
        planes = [((x,y,z),(X,y,z),(X,Y,z)), ((x,Y,Z),(X,Y,Z),(X,y,Z)),
                  ((x,y,Z),(X,y,Z),(X,y,z)), ((X,Y,Z),(x,Y,Z),(x,Y,z)),
                  ((x,Y,Z),(x,y,Z),(x,y,z)), ((X,y,Z),(X,Y,Z),(X,Y,z))]
        text = 'solid\n{\n"id" "%d"\n' % ident()
        for plane in planes:
            normal_z = plane[0][2] == plane[1][2] == plane[2][2]
            normal_x = plane[0][0] == plane[1][0] == plane[2][0]
            u = '[0 1 0 0] 0.25' if normal_x else '[1 0 0 0] 0.25'
            v = '[0 -1 0 0] 0.25' if normal_z else '[0 0 -1 0] 0.25'
            text += 'side\n{\n"id" "%d"\n"plane" "%s"\n' % (
                ident(), ' '.join('(%s)' % ' '.join(map(str,p)) for p in plane))
            text += ('"material" "%s"\n"uaxis" "%s"\n"vaxis" "%s"\n'
                     '"rotation" "0"\n"lightmapscale" "16"\n"smoothing_groups" "0"\n}\n') % (material,u,v)
        return text + '}\n'

    def entity(properties, brushes='', connections=()):
        text = 'entity\n{\n"id" "%d"\n' % ident()
        text += ''.join('"%s" "%s"\n' % item for item in properties.items())
        if connections:
            text += 'connections\n{\n' + ''.join('"%s" "%s"\n' % item for item in connections) + '}\n'
        entities.append(text + brushes + '}\n')

    def piece(name, lo, hi, material='plaster/plaster_ext_04', profile='brick', brushes=None):
        entity(dict(classname='func_destructible', targetname=name, structuralgroup='facade',
                    structuralmaterial=profile, cellid='0', resistance='80' if profile=='brick' else '150',
                    debrislifetime='180', collapsedelay='0.75', damagesources='31'),
               brushes if brushes is not None else solid(lo, hi, material))

    world = 'versioninfo\n{\n"editorversion" "400"\n"formatversion" "100"\n}\n'
    world += ('world\n{\n"id" "1"\n"classname" "worldspawn"\n'
              '"skyname" "sky_l4d_c5_1_hdr"\n"detailmaterial" "detail/detailsprites"\n')
    world += solid((-1200,-1100,-32),(1200,900,0),'concrete/sidewalk_ext_01')
    for lo,hi in [((-1216,-1116,0),(-1200,916,1000)), ((1200,-1116,0),(1216,916,1000)),
                  ((-1200,-1116,0),(1200,-1100,1000)), ((-1200,900,0),(1200,916,1000)),
                  ((-1216,-1116,1000),(1216,916,1016))]:
        world += solid(lo,hi,'tools/toolsskybox')
    # A permanent curb defines the building footprint, without duplicating any wall in BSP.
    world += solid((-420,-48,0),(420,-16,8),'concrete/concrete_ext_06')
    world += '}\n'

    for floor in range(3):
        z = floor * 160
        for bay in range(3):
            x = -384 + bay * 256
            name = f'facade_wall_{floor}_{bay}'
            # Four convex brushes per bay form actual open windows/doorways.
            wall = solid((x,0,z),(x+48,16,z+144),'plaster/plaster_ext_04')
            wall += solid((x+208,0,z),(x+256,16,z+144),'plaster/plaster_ext_04')
            if floor or bay != 1:
                wall += solid((x+48,0,z),(x+208,16,z+48),'plaster/plaster_ext_04')
            wall += solid((x+48,0,z+120),(x+208,16,z+144),'plaster/plaster_ext_04')
            piece(name, None, None, brushes=wall)
            piece(f'facade_slab_{floor}_{bay}',(x,0,z+144),(x+256,288,z+160),
                  'concrete/concrete_ext_06','concrete')
            piece(f'facade_back_{floor}_{bay}',(x,272,z),(x+256,288,z+144))
        for x in (-384,-128,128,368):
            for y in (16,248):
                piece(f'facade_column_{floor}_{x}_{y}', (x,y,z),(x+16,y+24,z+144),
                      'concrete/concrete_ext_06','concrete')
        for x in (-400,384):
            piece(f'facade_side_{floor}_{x}',(x,0,z),(x+16,288,z+144))
        # Separate timber cornices expose layers when the plaster opens.
        piece(f'facade_cornice_{floor}',(-416,-12,z+138),(416,0,z+150),
              'plaster/plaster_ext_11','concrete')
        entity(dict(classname='light',origin=f'0 150 {z+100}',_light='255 207 145 100',
                    _lightHDR='-1 -1 -1 1'))

    for x in (-376,-120,136,376):
        for y in (24,264):
            entity(dict(classname='info_destructible_anchor',origin=f'{x} {y} 4',
                        radius='12',structuralgroup='facade'))
    entity(dict(classname='logic_destruction',targetname='facade_structure',structuralgroup='facade'))
    entity(dict(classname='light_environment',origin='0 -300 800',angles='0 65 0',pitch='-42',
                _light='255 241 216 600',_ambient='170 198 228 200',SunSpreadAngle='1'))
    entity(dict(classname='env_cascade_light',origin='0 -300 800',enabled='1',StartDisabled='0',uselightenvangles='1'))
    entity(dict(classname='info_player_start',origin='0 -550 16',angles='0 90 0'))
    for i in range(4):
        entity(dict(classname='info_survivor_position',origin=f'{i*48-72} -600 16',
                    angles='0 90 0',Order=str(i)))
    entity(dict(classname='info_director',targetname='facade_director'))
    entity(dict(classname='logic_auto'),connections=[('OnMapSpawn','facade_director,StopIntro,,0,-1')])
    # User-triggered demonstration; the intact building never explodes automatically.
    for name,origin,radius,energy in [('breach_a','-232 -8 94',110,450),
                                       ('breach_b','-100 -8 252',100,450),
                                       ('breach_c','-250 105 148',160,550)]:
        entity(dict(classname='env_destruction_impulse',targetname=name,origin=origin,
                    radius=str(radius),energy=str(energy),direction='0 -1 0',structuralgroup='facade'))
    entity(dict(classname='logic_relay',targetname='facade_breach'),connections=[
        ('OnTrigger','breach_a,Explode,,0,-1'),('OnTrigger','breach_b,Explode,,0.45,-1'),
        ('OnTrigger','breach_c,Explode,,0.9,-1')])
    return world + ''.join(entities)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--install', action='store_true')
    args = parser.parse_args()
    OUTPUT.mkdir(parents=True,exist_ok=True)
    vmf = OUTPUT/'destruction_facade.vmf'
    vmf.write_text(fixture(),encoding='ascii')
    bsp = vmf.with_suffix('.bsp')
    for tool,flags in [('vbsp',[]),('vvis',['-fast']),('vrad',['-both','-bounce','8'])]:
        command = [str(TOOLS/(tool+'.exe')),*flags,'-low','-threads','2','-game',str(GAME),
                   str(vmf if tool=='vbsp' else bsp)]
        with (OUTPUT/(tool+'.log')).open('wb') as log:
            result = subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,cwd=TOOLS,timeout=300)
        if result.returncode:
            raise RuntimeError(f'{tool} failed; see {OUTPUT/(tool+".log")}')
    if '**** leaked ****' in (OUTPUT/'vbsp.log').read_text(encoding='latin-1').lower():
        raise RuntimeError('Map has a BSP leak')
    data = bsp.read_bytes()
    for lump in (8,53):
        off,size,_,_ = struct.unpack_from('<4i',data,8+lump*16)
        assert off >= 1036 and size > 0 and off + size <= len(data), 'missing baked lighting'
    if args.install:
        shutil.copy2(bsp,GAME/'maps'/bsp.name)
    print(json.dumps(dict(map=str(bsp),installed=args.install,bytes=len(data)),indent=2))


if __name__ == '__main__':
    main()
