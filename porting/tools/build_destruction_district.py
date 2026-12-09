"""Build a large, independent destruction district without starting the game."""
from pathlib import Path
import argparse
import json
import shutil
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'porting/build_validation/destruction/district'
GAME = ROOT.parent / 'game/left4dead3'
TOOLS = ROOT / 'runtime/maptools/bin'
WORLD_HALF = 16000  # Leave room for the sky seal inside the engine's +/-16384 range.
SKY_HEIGHT = 16000
TEXTURES = {
    'brick': 'brick/brick_ext_02b', 'wood': 'wood/wood_ext_04',
    'plaster': 'plaster/plaster_ext_18a', 'concrete': 'concrete/concrete_ext_06',
    'metal': 'metal/metalstair004b', 'glass': 'glass/glasswindow007a',
}


class District:
    def __init__(self):
        self.serial = 1
        self.entities = []
        self.world = []
        self.buildings = []
        self.pieces = 0
        self.fixture_models = 0

    def fixture(self, properties, brushes, connections=()):
        self.fixture_models += 1
        self.entity(properties, brushes, connections)

    def ident(self):
        self.serial += 1
        return self.serial

    def solid(self, lo, hi, material, lightmap=32):
        x, y, z = lo
        X, Y, Z = hi
        assert x < X and y < Y and z < Z
        planes = [((x,y,z),(X,y,z),(X,Y,z)), ((x,Y,Z),(X,Y,Z),(X,y,Z)),
                  ((x,y,Z),(X,y,Z),(X,y,z)), ((X,Y,Z),(x,Y,Z),(x,Y,z)),
                  ((x,Y,Z),(x,y,Z),(x,y,z)), ((X,y,Z),(X,Y,Z),(X,Y,z))]
        result = 'solid\n{\n"id" "%d"\n' % self.ident()
        for plane in planes:
            nz = plane[0][2] == plane[1][2] == plane[2][2]
            nx = plane[0][0] == plane[1][0] == plane[2][0]
            u = '[0 1 0 0] 0.25' if nx else '[1 0 0 0] 0.25'
            v = '[0 -1 0 0] 0.25' if nz else '[0 0 -1 0] 0.25'
            result += 'side\n{\n"id" "%d"\n"plane" "%s"\n' % (
                self.ident(), ' '.join('(%s)' % ' '.join(map(str,p)) for p in plane))
            result += ('"material" "%s"\n"uaxis" "%s"\n"vaxis" "%s"\n'
                       '"rotation" "0"\n"lightmapscale" "%d"\n"smoothing_groups" "0"\n}\n') % (material,u,v,lightmap)
        return result + '}\n'

    def entity(self, properties, brushes='', connections=()):
        result = 'entity\n{\n"id" "%d"\n' % self.ident()
        result += ''.join('"%s" "%s"\n' % item for item in properties.items())
        if connections:
            result += 'connections\n{\n' + ''.join('"%s" "%s"\n' % item for item in connections) + '}\n'
        self.entities.append(result + brushes + '}\n')

    def piece(self, group, name, lo=None, hi=None, material='brick', texture=None, brushes=None, origin=None, **settings):
        self.pieces += 1
        # Keep rotating bodies centered near their own geometry, especially
        # when they are spawned near the edge of the network coordinate range.
        if origin is None:
            origin = tuple((a+b)//2 for a,b in zip(lo,hi))
        fields = dict(classname='func_destructible', targetname=f'{group}_{name}',
                      structuralgroup=group, structuralmaterial=material, cellid=0,
                      origin=' '.join(map(str,origin)),
                      hardness=100, resistance=0, fragmentsize=1,
                      debrislifetime=75, collapsedelay=.8, damagesources=31)
        if group == 'timber_tower':
            fields['fracturephysics'] = 2
        fields.update(settings)
        self.entity(fields, brushes if brushes is not None else self.solid(lo, hi, texture or TEXTURES[material]))

    def anchor(self, group, x, y):
        self.entity(dict(classname='info_destructible_anchor', structuralgroup=group,
                         targetname=f'{group}_support_{x}_{y}', origin=f'{x} {y} 8', radius=24))

    def building(self, group, x, y, bays, depth, floors, material, hardness=100):
        width, story = bays*256, 176
        slabmat = 'wood' if material == 'wood' else 'metal' if material == 'metal' else 'concrete'
        slabtex = 'wood/milflr002' if slabmat == 'wood' else TEXTURES[slabmat]
        self.buildings.append(dict(group=group, material=material, origin=[x,y,0],
                                   size=[width,depth,story*floors], floors=floors, hardness=hardness))
        # Foundations are visible; no permanent world brush duplicates a wall.
        apron = 240 if floors > 1 else 32
        self.world.append(self.solid((x-32,y-32,0),(x+width+apron,y+max(depth,384)+32,8),'concrete/sidewalk_ext_01'))
        for level in range(floors):
            z = 8+level*story
            for bay in range(bays):
                bx = x+bay*256
                for rear in (False,True):
                    by = y+depth-16 if rear else y
                    texture = TEXTURES[material]
                    wall = self.solid((bx,by,z),(bx+40,by+16,z+160),texture)
                    wall += self.solid((bx+216,by,z),(bx+256,by+16,z+160),texture)
                    door = level == 0 and not rear and (
                        bay == bays//2 or group in ('concrete_garage', 'brick_warehouse') and bay % 2 == 0
                    )
                    if not door:
                        wall += self.solid((bx+40,by,z),(bx+216,by+16,z+56),texture)
                    wall += self.solid((bx+40,by,z+128),(bx+216,by+16,z+160),texture)
                    self.piece(group,f'wall_{level}_{bay}_{int(rear)}',material=material,
                               brushes=wall,origin=(bx+128,by+8,z+80),hardness=hardness)
                # Slabs are divided into room-sized plates, not building-sized debris.
                self.piece(group,f'floor_{level}_{bay}',(bx,y,z+160),(bx+256,y+depth,z+176),
                           material=slabmat,texture=slabtex,hardness=hardness)
                if level == 0:
                    self.anchor(group,bx+20,y+8)
                    self.anchor(group,bx+20,y+depth-8)
            for side,bx in enumerate((x,x+width-16)):
                texture = TEXTURES[material]
                if level > 0 and side == 1:
                    # Doorway from the exterior balcony, with actual open space under the lintel.
                    wall = self.solid((bx,y+16,z),(bx+16,y+32,z+160),texture)
                    wall += self.solid((bx,y+120,z),(bx+16,y+depth-16,z+160),texture)
                    wall += self.solid((bx,y+32,z+128),(bx+16,y+120,z+160),texture)
                else:
                    wall = self.solid((bx,y+16,z),(bx+16,y+depth-16,z+160),texture)
                self.piece(group,f'side_{level}_{side}',material=material,brushes=wall,
                           origin=(bx+8,y+depth//2,z+80),hardness=hardness)
                if level == 0:
                    for by in (y+80,y+depth-80): self.anchor(group,bx+8,by)
            # Interior columns, attached to walls and slabs.
            for col,bx in enumerate(range(x+248,x+width-32,256)):
                self.piece(group,f'post_{level}_{col}',(bx,y+16,z),(bx+16,y+40,z+160),
                           material=slabmat,hardness=hardness*1.3)
            # The stairs run beside the balconies, so the walking route stays open.
            balcony_edge = x+width+112
            sx = balcony_edge + level*104
            if level > 0:
                deck = self.solid((x+width,y,z-16),(balcony_edge,y+384,z),slabtex)
                deck += self.solid((balcony_edge,y+352,z-16),(sx-104+88,y+384,z),slabtex)
                if level < floors-1:
                    deck += self.solid((balcony_edge,y,z-16),(sx+88,y+16,z),slabtex)
                self.piece(group,f'balcony_{level}',material=slabmat,brushes=deck,
                           origin=(x+width+56,y+192,z-8),hardness=hardness)
            if level < floors-1:
                steps = ''
                for step in range(22):
                    steps += self.solid((sx,y+step*16,z),(sx+88,y+(step+1)*16,z+(step+1)*8),slabtex)
                self.piece(group,f'stairs_{level}',material=slabmat,brushes=steps,
                           origin=(sx+44,y+176,z+88),hardness=hardness)
                if level == 0: self.anchor(group,sx+44,y+16)
            self.entity(dict(classname='light',origin=f'{x+width//2} {y+depth//2} {z+120}',
                             _light='255 221 178 150',_lightHDR='-1 -1 -1 1'))
        self.entity(dict(classname='logic_destruction', targetname=group+'_structure',structuralgroup=group))
        self.entity(dict(classname='env_destruction_impulse',targetname=group+'_breach',
                         structuralgroup=group,origin=f'{x+width//2-100} {y+8} 90',
                         radius=88,energy=300,direction='0 -1 0'))

    def test_station(self, name, x, y, number, message, actions, texture):
        self.world.append(self.solid((x-24,y-16,0),(x+24,y+24,42),TEXTURES['concrete']))
        self.world.append(self.solid((x-40,y+28,0),(x+40,y+36,100),texture))
        # Raised digits are visible in the world even with HUD text disabled.
        digits = {
            '0': ('111','101','101','101','111'), '1': ('010','110','010','010','111'),
            '2': ('111','001','111','100','111'), '3': ('111','001','111','001','111'),
            '4': ('101','101','111','001','001'), '5': ('111','100','111','001','111'),
            '6': ('111','100','111','101','111'),
            '7': ('111','001','010','010','010'), '8': ('111','101','111','101','111'),
        }
        letters = ''
        for digit, character in enumerate(f'{number:02}'):
            for row, bits in enumerate(digits[character]):
                start = 0
                while start < 3:
                    if bits[start] == '0':
                        start += 1
                        continue
                    end = start + 1
                    while end < 3 and bits[end] == '1':
                        end += 1
                    left = x-24+digit*28
                    bottom = 91-row*7-6
                    letters += self.solid((left+start*7,y+26,bottom),
                                          (left+end*7-1,y+28,bottom+6),TEXTURES['plaster'])
                    start = end
        self.entity(dict(classname='func_detail'), letters)
        self.entity(dict(classname='game_text',targetname=name+'_hint',message=message,
                         x=-1,y=.20,holdtime=7,fadein=.1,fadeout=.35,color='255 240 210 255',channel=2))
        self.fixture(dict(classname='func_button',targetname=name,spawnflags=1025,wait=1,sounds=3),
                    self.solid((x-16,y-20,42),(x+16,y+12,48),texture),
                    [('OnPressed',name+'_hint,Display,,0,-1'),*actions])

    def demo_yards(self):
        # Four touching pieces and a fifth beyond a wide, visible firebreak.
        for i, x in enumerate((-432,-352,-272,-192,-16)):
            self.piece('demo_fire',f'board_{i}',(x,1112,8),(x+80,1128,120),material='wood',
                       hardness=55,woodgrain=2,burntime=24,burninterval=2,burnspread=18,
                       burnerosion=36,fragmentcount=6)
            self.anchor('demo_fire',x+40,1120)
        self.entity(dict(classname='logic_destruction',structuralgroup='demo_fire'))
        self.world.append(self.solid((-456,1080,0),(88,1152,8),'concrete/sidewalk_ext_01'))
        self.world.append(self.solid((-104,1082,8),(-24,1110,10),TEXTURES['metal']))
        # Both sides are inside the rain volume. The final board is sheltered.
        self.world.append(self.solid((-38,1082,160),(96,1160,174),TEXTURES['metal']))
        for x in (-38,88):
            self.world.append(self.solid((x,1148,0),(x+8,1160,160),TEXTURES['metal']))
        self.fixture(dict(classname='func_precipitation',targetname='demo_rain',preciptype=0,
                          renderamt=0,rendercolor='200 214 225'),
                     self.solid((-470,970,1),(118,1190,420),'tools/toolstrigger'))
        self.entity(dict(classname='logic_branch',targetname='demo_rain_switch',InitialValue=0),
                    connections=[('OnTrue','demo_rain,Alpha,80,0,-1'),
                                 ('OnTrue','demo_fire_board_0,IgniteAt,-356 1108 30,0.15,-1'),
                                 ('OnTrue','demo_fire_board_4,IgniteAt,24 1108 30,0.15,-1'),
                                 ('OnFalse','demo_rain,Alpha,0,0,-1')])
        self.piece('demo_crack','panel',(360,844,8),(584,864,156),material='plaster',
                   resistance=100,crackstart=15,fragmentcount=10,breakmode=1)
        self.anchor('demo_crack',420,854)
        self.entity(dict(classname='logic_destruction',structuralgroup='demo_crack'))
        self.world.append(self.solid((330,818,0),(614,890,8),'concrete/sidewalk_ext_01'))
        # Open sides make the falling load and the breach visible from the plaza.
        for x in (408,696):
            self.piece('demo_load',f'column_{x}',(x,1360,8),(x+48,1536,128),hardness=180)
            self.anchor('demo_load',x+24,1448)
        self.piece('demo_load','floor',(408,1360,128),(744,1536,144),material='plaster',
                   hardness=60,fragmentcount=12)
        self.entity(dict(classname='logic_destruction',structuralgroup='demo_load'))
        self.fixture(dict(classname='func_physbox',targetname='demo_load_crate',health=0),
                     self.solid((542,1412,146),(610,1480,202),'wood/milbeams002'))
        self.entity(dict(classname='env_destruction_impulse',targetname='demo_load_cut',
                         structuralgroup='demo_load',origin='576 1448 135',radius=104,energy=360))

    def plaza(self):
        # A permanent pavilion frames the control row without covering the views.
        self.world.append(self.solid((-992,93,0),(288,274,4),'concrete/sidewalk_ext_01'))
        for x in (-980,276):
            self.world.append(self.solid((x,242,4),(x+16,258,190),TEXTURES['metal']))
        self.world.append(self.solid((-996,226,182),(296,276,192),TEXTURES['metal']))
        for x in range(-960,268,80):
            self.world.append(self.solid((x,94,4),(x+40,100,6),TEXTURES['plaster']))
        self.entity(dict(classname='game_text',targetname='district_welcome',spawnflags=1,
                         message='DISTRITO DE DEMOLICION | Mandos 01-08 frente a ti. | Norte: fuego, lluvia y carga. Este: grietas.',
                         x=-1,y=.16,holdtime=10,fadein=.25,fadeout=1,color='255 240 210 255',channel=1))
        for i, classname in enumerate(('weapon_pumpshotgun_spawn','weapon_rifle_spawn',
                                       'weapon_molotov_spawn','weapon_pipe_bomb_spawn','weapon_ammo_spawn')):
            self.entity(dict(classname=classname,origin=f'{-900+i*64} 340 20',count=5))

    def build(self):
        w, h = WORLD_HALF, SKY_HEIGHT
        self.world.append(self.solid((-w,-w,-128),(w,w,0),'concrete/sidewalk_ext_01',128))
        for lo,hi in [((-w-16,-w-16,0),(-w,w+16,h)),((w,-w-16,0),(w+16,w+16,h)),
                      ((-w,-w-16,0),(w,-w,h)),((-w,w,0),(w,w+16,h)),
                      ((-w-16,-w-16,h),(w+16,w+16,h+16))]:
            self.world.append(self.solid(lo,hi,'tools/toolsskybox',256))
        # Broad central streets, junctions and sidewalks organize the large district.
        for lo,hi in [((-w+128,-240,-1),(w-128,240,1)),((-240,-w+128,-1),(240,w-128,1))]:
            self.world.append(self.solid(lo,hi,'concrete/concrete_ext_06',128))
        for x,y,bays,depth,floors,mat,name,hard in [
            (-1856,800,4,512,3,'brick','brick_apartments',120),
            (800,800,3,448,2,'wood','timber_lodge',70),
            (-1856,-1600,3,448,2,'plaster','plaster_house',60),
            (800,-1500,4,640,1,'concrete','concrete_garage',220),
            (-4800,1100,5,768,2,'brick','brick_warehouse',150),
            (3800,1100,2,320,3,'wood','timber_tower',100),
            (-4600,-2400,3,512,1,'metal','metal_workshop',180),
            (3500,-2400,3,512,2,'plaster','plaster_apartments',100),
            (-13500,10400,4,576,2,'brick','northwest_depot',120),
            (12200,12800,3,512,2,'wood','northeast_house',65),
            (-14000,-13200,3,640,1,'metal','southwest_shed',140),
            (13000,-12000,3,448,2,'plaster','southeast_house',70),
            (-8700,4100,4,576,3,'brick','rail_apartments',120),
            (8000,4600,4,704,2,'metal','east_foundry',175),
            (-8100,-5700,3,576,2,'wood','south_carpentry',72),
            (7950,-4800,4,512,2,'plaster','south_arcade',85)]:
            self.building(name,x,y,bays,depth,floors,mat,hard)
        # Window panes touch the garage jambs and have their own break profile.
        for i in (1,3):
            self.piece('concrete_garage',f'glass_{i}',(840+i*256,-1496,64),(1016+i*256,-1492,136),
                       material='glass',hardness=50)
        for i,mat in enumerate(TEXTURES):
            for j,hard in enumerate((25,100,300)):
                x,y = -1800+i*560,3500+j*320
                group=f'test_{mat}_{hard}'
                self.piece(group,'panel',(x,y,8),(x+240,y+16,168),material=mat,hardness=hard,
                           fragmentcount=(4,12,24)[j])
                self.anchor(group,x+24,y+8)
                self.entity(dict(classname='logic_destruction',structuralgroup=group))
        # Smaller destructible objects provide nearby collision and splinter tests.
        for i in range(12):
            x=-3100+i*512
            group=f'fence_{i}'
            for k in range(4):
                self.piece(group,f'plank_{k}',(x+k*28,2800,8),(x+k*28+20,2812,108),material='wood',hardness=35)
                self.anchor(group,x+k*28+10,2806)
            self.entity(dict(classname='logic_destruction',structuralgroup=group))
        for i in range(8):
            x=-900+(i%4)*480; y=-500 if i<4 else 440
            group=f'bench_{i}'
            brushes=self.solid((x,y,24),(x+112,y+40,32),'wood/milbeams002')
            for bx in (x+8,x+88): brushes+=self.solid((bx,y+8,0),(bx+16,y+32,24),TEXTURES['metal'])
            self.piece(group,'seat',material='wood',brushes=brushes,origin=(x+56,y+20,16),hardness=60)
            self.anchor(group,x+16,y+20)
            self.entity(dict(classname='logic_destruction',structuralgroup=group))
        for target, x, y in [('timber_charge',1080,764),('brick_charge',-1580,764),
                             ('plaster_charge',-1580,-1636)]:
            self.entity(dict(classname='env_explosion',targetname=target,origin=f'{x} {y} 65',
                             iMagnitude=320,iRadiusOverride=180))
            self.entity(dict(classname='prop_fuel_barrel',origin=f'{x-80} {y} 20'))
            self.entity(dict(classname='weapon_pipe_bomb_spawn',origin=f'{x+80} {y} 22',count=5))
            self.entity(dict(classname='weapon_molotov_spawn',origin=f'{x+120} {y} 22',count=5))
        self.entity(dict(classname='env_fire',targetname='timber_fire_source',origin='1080 790 12',
                         firesize=64,fireattack=.6,damagescale=1,spawnflags=16))
        self.plaza()
        self.demo_yards()
        self.test_station('test_fire',-900,166,1,'01 FUEGO | Enciende la primera tabla al norte. Mira el frente y la separacion.',
                          [('OnPressed','demo_fire_board_0,IgniteAt,-356 1108 30,0,-1')],TEXTURES['brick'])
        self.test_station('test_stop_fire',-740,166,2,'02 APAGAR | Apaga las tablas. Las zonas carbonizadas conservan su dano.',
                          [('OnPressed','demo_fire_board_*,Extinguish,,0,-1')],TEXTURES['concrete'])
        self.test_station('test_blast',-580,166,3,'03 EXPLOSION | Detona las cargas de ladrillo y yeso.',
                          [('OnPressed','brick_charge,Explode,,0,-1'),
                           ('OnPressed','plaster_charge,Explode,,1.25,-1')],TEXTURES['brick'])
        self.test_station('test_fall',-420,166,4,'04 COLAPSO | Retira los apoyos de la torre de madera al este.',
                          [('OnPressed','timber_tower_support*,Disable,,0,-1')],TEXTURES['wood'])
        self.test_station('test_load',-260,166,5,'05 CARGA | Abre la losa al noreste. La caja pierde su apoyo y cae.',
                          [('OnPressed','demo_load_cut,Explode,,0,-1')],TEXTURES['metal'])
        self.test_station('test_aim',-100,166,6,'06 BRECHAS | sv_cheats 1. Apunta a una pared y usa destruction_breach. Luego cambia de pared.',
                          [],TEXTURES['concrete'])
        self.test_station('test_rain',60,166,7,'07 LLUVIA | Activa la lluvia y prende dos tablas al norte. Compara al aire libre y bajo techo.',
                          [('OnPressed','demo_rain_switch,ToggleTest,,0,-1')],TEXTURES['metal'])
        self.test_station('test_crack',220,166,8,'08 GRIETAS | Cada pulsacion acumula dano. El panel queda firme hasta superar su resistencia.',
                          [('OnPressed','demo_crack_panel,ApplyDamage,24,0,-1')],TEXTURES['brick'])
        self.entity(dict(classname='light_environment',origin='0 0 1800',angles='0 55 0',pitch=-42,
                         _light='255 239 213 200',_ambient='175 197 220 85',SunSpreadAngle=2))
        self.entity(dict(classname='env_cascade_light',origin='0 0 1800',enabled=1,StartDisabled=0,
                         uselightenvangles=1,maxshadowdistance=1800))
        self.entity(dict(classname='info_player_start',origin='-500 0 24',angles='0 70 0'))
        for i in range(4):
            self.entity(dict(classname='info_survivor_position',origin=f'{-540+i*48} -60 24',angles='0 70 0',Order=i))
        self.entity(dict(classname='info_director',targetname='district_director'))
        self.entity(dict(classname='logic_auto'),connections=[('OnMapSpawn','district_director,StopIntro,,0,-1'),
                                                            ('OnMapSpawn','district_welcome,Display,,1,-1')])
        world='versioninfo\n{\n"editorversion" "400"\n"formatversion" "100"\n}\nworld\n{\n"id" "1"\n"classname" "worldspawn"\n"skyname" "sky_l4d_afternoon01_hdr"\n'
        return world+''.join(self.world)+'}\n'+''.join(self.entities)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--install',action='store_true')
    args=parser.parse_args()
    OUTPUT.mkdir(parents=True,exist_ok=True)
    district=District()
    vmf=OUTPUT/'destruction_district.vmf'
    vmf.write_text(district.build(),encoding='ascii')
    bsp=vmf.with_suffix('.bsp')
    for tool,flags in [('vbsp',[]),('vvis',['-fast']),('vrad',['-both','-bounce','4'])]:
        command=[str(TOOLS/(tool+'.exe')),*flags,'-low','-threads','2','-game',str(GAME),str(vmf if tool=='vbsp' else bsp)]
        with (OUTPUT/(tool+'.log')).open('wb') as log:
            result=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,cwd=TOOLS,timeout=600)
        if result.returncode:
            raise RuntimeError(f'{tool} failed; see {OUTPUT/(tool+".log")}')
    if '**** leaked ****' in (OUTPUT/'vbsp.log').read_text(encoding='latin-1').lower():
        raise RuntimeError('Map has a BSP leak')
    data=bsp.read_bytes()
    for lump in (8,53):
        off,size,_,_=struct.unpack_from('<4i',data,8+lump*16)
        assert off>=1036 and size>0 and off+size<=len(data),'missing baked lighting'
    off,size,_,_=struct.unpack_from('<4i',data,8+14*16)
    models=size//48
    assert models == district.pieces+district.fixture_models+1 and models<1024
    report=dict(map=str(bsp),installed=args.install,bytes=len(data),extent=[2*WORLD_HALF,2*WORLD_HALF,SKY_HEIGHT],
                brush_models=models,entities=len(district.entities),buildings=district.buildings)
    (OUTPUT/'validation.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    if args.install:
        shutil.copy2(bsp,GAME/'maps'/bsp.name)
        shutil.copy2(vmf,GAME/'maps'/vmf.name)
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
