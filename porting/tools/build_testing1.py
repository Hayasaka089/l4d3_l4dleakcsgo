"""Build testing1: connected Source feature laboratories with an operable cinema.

Uses the existing destruction generator's convex brush and house implementation.
All new textures are generated locally and embedded in the final BSP pak lump.
"""
from pathlib import Path
import argparse
import hashlib
import io
import json
import re
import shutil
import struct
import subprocess
import zipfile
from build_destruction_district import District

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'
OUT = ROOT / 'porting/testing1'
TOOLS = ROOT / 'runtime/maptools/bin'
ASSETS = {}

# Small native bitmap alphabet keeps this builder independent of Pillow/fonts.
FONT = dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/+%.:', [
 '01110100011000111111100011000110001','11110100011000111110100011000111110',
 '01111100001000010000100001000001111','11110100011000110001100011000111110',
 '11111100001000011110100001000011111','11111100001000011110100001000010000',
 '01111100001000010111100011000101111','10001100011000111111100011000110001',
 '11111001000010000100001000010011111','00111000100001000010100101001001100',
 '10001100101010011000101001001010001','10000100001000010000100001000011111',
 '10001110111010110101100011000110001','10001110011010110011100011000110001',
 '01110100011000110001100011000101110','11110100011000111110100001000010000',
 '01110100011000110001101011001001101','11110100011000111110101001001010001',
 '01111100001000001110000010000111110','11111001000010000100001000010000100',
 '10001100011000110001100011000101110','10001100011000110001100010101000100',
 '10001100011000110101101011101110001','10001100010101000100010101000110001',
 '10001100010101000100001000010000100','11111000010001000100010001000011111',
 '01110100011001110101110011000101110','00100011000010000100001000010001110',
 '01110100010000100010001000100011111','11110000010000101110000010000111110',
 '00010001100101010010111110001000010','11111100001000011110000010000111110',
 '01110100001000011110100011000101110','11111000010001000100010000100001000',
 '01110100011000101110100011000101110','01110100011000101111000010000101110',
 '00000000000000011111000000000000000','00001000100001000100010000100010000',
 '00000001000010011111001000010000000','11001110100001000100010001011110011',
 '00000000000000000000000000011000110','00000001100011000000001100011000000']))


def texture(name, color, text=None, unlit=False):
    w, h = (512, 128) if text else (64, 64)
    pixels = bytearray(w*h*4)
    for y in range(h):
        for x in range(w):
            delta = 0 if text else ((x*17+y*31) % 7)-3
            rgb = tuple(max(0, min(255, c+delta)) for c in color)
            pixels[(y*w+x)*4:(y*w+x+1)*4] = bytes((*rgb,255))
    if text:
        lines = text.upper().split('|')
        scale = min(5, 480//max(1,max(len(t)*6 for t in lines)))
        for line, value in enumerate(lines):
            ox = (w-len(value)*6*scale)//2
            oy = (h-len(lines)*9*scale)//2+line*9*scale
            for k, ch in enumerate(value):
                bits = FONT.get(ch, '0'*35)
                for j, bit in enumerate(bits):
                    if bit != '1': continue
                    for dy in range(scale):
                        for dx in range(scale):
                            x, y = ox+k*6*scale+(j%5)*scale+dx, oy+(j//5)*scale+dy
                            pixels[(y*w+x)*4:(y*w+x+1)*4] = bytes((236,242,247,255))
        for y in range(6):
            for x in range(w):
                pixels[(y*w+x)*4:(y*w+x+1)*4] = bytes((71,195,208,255))
    # Source allocates/selects a complete mip chain even when an old VTF stores
    # only mip 0. Missing levels rendered uninitialized rainbow data at distance.
    mips=[bytes(pixels)]
    mw,mh=w,h
    while mw>1 or mh>1:
        nw,nh=max(1,mw//2),max(1,mh//2)
        reduced=bytearray(nw*nh*4)
        for yy in range(nh):
            for xx in range(nw):
                samples=[((min(mh-1,yy*2+dy)*mw+min(mw-1,xx*2+dx))*4) for dy in (0,1) for dx in (0,1)]
                for channel in range(4): reduced[(yy*nw+xx)*4+channel]=sum(mips[-1][i+channel] for i in samples)//4
        mips.append(bytes(reduced))
        mw,mh=nw,nh
    header = bytearray(80)
    header[:4] = b'VTF\0'
    struct.pack_into('<IIIHHIHH',header,4,7,2,80,w,h,0,1,0)
    struct.pack_into('<3f',header,32,*[(c/255.)**2.2 for c in color])
    struct.pack_into('<fI',header,48,1.,0)
    header[56]=len(mips)
    struct.pack_into('<I',header,57,0xffffffff)
    struct.pack_into('<H',header,63,1)
    base = 'materials/testing1/'+name
    ASSETS[base+'.vtf'] = bytes(header)+b''.join(reversed(mips))
    shader = 'UnlitGeneric' if unlit else 'LightmappedGeneric'
    ASSETS[base+'.vmt'] = ('"'+shader+'"\n{\n"$basetexture" "testing1/'+name+'"\n"$surfaceprop" "concrete"\n}\n').encode()
    return 'testing1/'+name


class Lab(District):
    def entity(self,properties,brushes='',connections=()):
        fields=dict(properties)
        if fields.get('classname') in ('light','light_spot','light_environment') and '_light' in fields:
            fields.setdefault('_lightHDR',fields['_light'])
        if '_ambient' in fields: fields.setdefault('_ambientHDR',fields['_ambient'])
        super().entity(fields,brushes,connections)

    def box(self,lo,hi,mat):
        self.world.append(self.solid(lo,hi,mat,64))
        if not hasattr(self,'nav_boxes'): self.nav_boxes=[]
        self.nav_boxes.append((lo,hi))

    def detail(self,lo,hi,mat):
        self.entity(dict(classname='func_detail'),self.solid(lo,hi,mat,32))

    def sign(self,name,label,x,y,z,width=256):
        mat=texture('sign_'+name,(15,25,36),label,True)
        height=width/4
        brush=self.solid((x,y,z),(x+width,y+2,z+height),mat)
        scale=width/512
        # South-facing labels have their own exact pixel-to-world mapping.
        axis=f'[-1 0 0 {(x+width)/scale}]' if y < -288 else f'[1 0 0 {-x/scale}]'
        brush=re.sub(r'"uaxis" "[^"]+"',f'"uaxis" "{axis} {scale}"',brush)
        brush=re.sub(r'"vaxis" "[^"]+"',f'"vaxis" "[0 0 -1 {(z+height)/scale}] {scale}"',brush)
        self.entity(dict(classname='func_detail'),brush)

    def text(self,name,message):
        self.entity(dict(classname='game_text',targetname=name,message=message,x=-1,y=.18,
                         color='220 240 255',holdtime=5,fadein=.1,fadeout=.3,channel=3,spawnflags=1))

    def button(self,name,label,x,y,z,actions):
        self.detail((x-40,y-8,z-40),(x+40,y+16,z),self.metal)
        self.entity(dict(classname='func_button',targetname=name,spawnflags=1025,wait=.4,sounds=3),
                    self.solid((x-28,y-16,z),(x+28,y+12,z+12),self.accent),
                    [('OnPressed',v) for v in actions]+[('OnPressed',name+'_hint,Display,,0,-1')])
        self.sign(name,label,x-64,y+20,z+28,128)
        self.text(name+'_hint',label.replace('|',' - '))

    def light(self,x,y,z,power=180,color='210 225 245',name=None):
        p=dict(classname='light',origin=f'{x} {y} {z}',_light=f'{color} {power}')
        if name: p['targetname']=name
        self.entity(p)

    def trigger(self,name,lo,hi,enter=(),leave=()):
        self.entity(dict(classname='trigger_multiple',targetname=name,spawnflags=1,wait=.2),
                    self.solid(lo,hi,'tools/toolstrigger'),
                    [('OnStartTouch',v) for v in enter]+[('OnEndTouch',v) for v in leave])

    def build(self):
        self.floor='concrete/concrete_floor_04'
        self.wall='plaster/plaster_int_14'
        self.dark='carpet/carpet02'
        self.metal='metal/metalhull003a'
        self.accent='metal/metal_ext_trim02'
        self.red='buildings/carpet004'
        self.white='tile/tile_ceiling_01'
        self.sand='concrete/concrete_ext_07'
        # Cross-shaped circulation separates four individually sealed laboratories.
        self.box((-3200,-3600,-32),(3200,3400,0),self.floor)
        self.box((-3232,-3632,0),(-3200,3432,1536),self.wall)
        self.box((3200,-3632,0),(3232,-128,1536),self.wall)
        self.box((3200,128,0),(3232,3432,1536),self.wall)
        self.box((3200,-128,208),(3232,128,1536),self.wall)
        self.box((-3200,-3632,0),(3200,-3600,1536),self.wall)
        self.box((-3200,3400,0),(3200,3432,1536),self.wall)
        self.box((-3232,-3632,1536),(3232,288,1568),self.dark)
        self.box((-3232,288,1536),(288,3432,1568),self.dark)
        self.box((288,288,1536),(3232,3432,1568),'tools/toolsskybox')
        # Lower ceilings in the circulation keep the rooms visually distinct.
        self.box((-256,-3600,320),(256,3400,352),self.wall)
        self.box((-3200,-256,320),(3200,256,352),self.wall)
        for x0,x1 in [(-3200,-256),(256,3200)]:
            mid=(x0+x1)//2
            for y in (-288,256):
                self.box((x0,y,0),(mid-112,y+32,1536),self.wall)
                self.box((mid+112,y,0),(x1,y+32,1536),self.wall)
                self.box((mid-112,y,192),(mid+112,y+32,1536),self.wall)
        for x in (-288,256):
            self.box((x,288,0),(x+32,3400,1536),self.wall)
            self.box((x,-3600,0),(x+32,-288,1536),self.wall)
        for x in (-2500,-1700,-900,0,900,1700,2500): self.light(x,0,260,180)
        for y in (-2700,-1800,-900,900,1800,2700): self.light(0,y,260,170)
        self.sign('hub','TESTING1|SOURCE LABORATORIES',-384,220,130,768)
        self.sign('cinema_entry','01 / CINE|CABINA Y PROYECCION',-2100,260,210,640)
        self.sign('house_entry','02 / CASA|DESTRUCCION Y FISICAS',1350,260,210,640)
        self.sign('dof_entry','03 / OPTICA|DOF Y VIEWPROCESS',-2100,-290,210,640)
        self.sign('range_entry','04 / CAMPO DE TIRO|BLANCOS Y ARMAMENTO',1350,-290,210,640)
        self.entity(dict(classname='info_player_start',origin='0 -80 16',angles='0 90 0'))
        for i in range(4):
            self.entity(dict(classname='info_survivor_position',origin=f'{i*44-66} -100 16',Order=i,angles='0 90 0'))
        self.entity(dict(classname='info_director',targetname='director'))
        self.entity(dict(classname='light_environment',origin='1800 2000 1300',angles='0 35 0',pitch=-60,
                         _light='255 235 205 500',_ambient='155 180 215 110',SunSpreadAngle=1))
        self.entity(dict(classname='env_cascade_light',origin='1800 2000 1300',enabled=1,StartDisabled=0,uselightenvangles=1))
        self.entity(dict(classname='env_dof_controller',targetname='lab_dof',origin='0 0 80',enabled=1,
                         near_blur=16,near_focus=100,far_focus=600,far_blur=1600,near_radius=0,far_radius=0))
        self.entity(dict(classname='postprocess_controller',targetname='lab_post',origin='0 0 96',spawnflags=1,
                         fadetime=.4,vignettestart=1,vignetteend=2,filmgrainstrength=0))
        self.entity(dict(classname='env_tonemap_controller',targetname='lab_hdr',origin='0 0 112'))
        self.entity(dict(classname='env_fog_controller',targetname='lab_fog',origin='0 0 128',spawnflags=1,
                         fogenable=0,fogcolor='130 155 175',fogcolor2='180 195 205',fogstart=300,fogend=2800,fogmaxdensity=.6))
        self.text('welcome','TESTING1: 01 Cine / 02 Casa / 03 Optica / 04 Campo de tiro. Usa E en los controles rotulados.')
        self.entity(dict(classname='logic_auto'),connections=[
            ('OnMapSpawn','director,FinishIntro,,0,-1'),
            ('OnMapSpawn','welcome,Display,,2,-1'),('OnMapSpawn','lab_hdr,SetAutoExposureMin,0.7,0,-1'),
            ('OnMapSpawn','lab_hdr,SetAutoExposureMax,1.1,0,-1'),('OnMapSpawn','lab_hdr,SetBloomScale,0.3,0,-1'),
            ('OnMapSpawn','cinema_screen,Enable,,1,-1'),('OnMapSpawn','cinema_audio*,Enable,,1.1,-1')])
        self.cinema()
        self.house()
        self.optics()
        self.range()
        from testing1_annex import build_annex
        build_annex(self)

    def cinema(self):
        # Enclosed dark auditorium: stepped rows face north, with clear side aisles.
        self.box((-3168,1000,0),(-300,3368,12),self.dark)
        self.box((-3168,3200,0),(-300,3368,1400),self.dark)
        self.box((-3168,288,1400),(-288,3400,1432),self.dark)
        for x in (-3140,-340):
            for y in range(1100,3200,160): self.detail((x,y,32),(x+24,y+100,700),self.dark)
        # Frame and curtains; the movie entity is just in front of the backing.
        self.detail((-2850,3130,140),(-650,3160,1380),self.metal)
        for x in (-3010,-650): self.detail((x,3060,80),(x+140,3130,1390),self.red)
        self.entity(dict(classname='vgui_movie_display',targetname='cinema_screen',origin='-2816 3126 160',angles='0 270 0',
                         width=2112,height=1188,moviefilename='media/l4d2_intro.bik',groupname='testing1_cinema',
                         looping=1,forceprecache=1,noscanline=1,volume=7.5))
        chairs=''
        for row in range(8):
            y=1200+row*210
            z=12+(7-row)*16
            self.box((-2940,y-70,12),(-580,y+140,z+1),self.dark)
            for col in range(16):
                if col in (7,8): continue
                x=-2820+col*140
                self.entity(dict(classname='prop_static',origin=f'{x+35} {y+32} {z+1}',angles='0 90 0',
                                 model='models/props_furniture/hotel_chair.mdl',solid=6,disableshadows=0))
            for x in (-3020,-520):
                self.detail((x,y,z+2),(x+12,y+80,z+4),self.accent)
                self.light(x,y,z+28,8,'70 150 200')
        if chairs: self.entity(dict(classname='func_detail'),chairs)
        for x in (-2600,-1750,-900):
            for y in (1500,2300,2950):
                self.light(x,y,1320,36,'190 205 235','cinema_house_lights')
                self.detail((x-24,y-24,1386),(x+24,y+24,1396),self.white)
        # Walkable elevated booth, stairs, actual viewing aperture and equipment.
        self.box((-2920,400,0),(-1050,1000,256),self.metal)
        for step in range(32):
            self.box((-1040,400+step*16,0),(-856,416+step*16,(step+1)*8),self.floor)
        self.box((-2940,380,0),(-2920,1020,780),self.dark)
        self.box((-2920,380,256),(-1050,400,780),self.dark)
        self.box((-2920,1000,256),(-1050,1020,420),self.dark)
        self.box((-2920,1000,620),(-1050,1020,780),self.dark)
        self.box((-2920,1000,420),(-2240,1020,620),self.dark)
        self.box((-1500,1000,420),(-1050,1020,620),self.dark)
        self.box((-1070,400,256),(-1050,800,780),'concrete/concrete_int_01')
        self.box((-1070,800,464),(-1050,1000,780),self.dark)
        self.sign('booth','CABINA DE PROYECCION|ESCALERA A LA DERECHA',-2420,390,660,1024)
        self.sign('booth_ops','NIVEL DE AUDIO / NO DB|E PARA OPERAR',-2740,985,650,512)
        self.light(-2450,650,720,90,'255 204 150')
        self.light(-1500,650,720,90,'255 204 150')
        self.detail((-2020,870,256),(-1770,980,350),self.metal)
        self.detail((-1980,875,350),(-1810,965,500),self.metal)
        self.detail((-1890,965,400),(-1840,1015,450),self.white)
        self.entity(dict(classname='point_spotlight',targetname='cinema_beam',origin='-1865 1026 425',angles='-9 90 0',
                         rendercolor='190 210 255',renderamt=28,SpotlightLength=2050,SpotlightWidth=100,HDRColorScale=.4,spawnflags=3))
        self.entity(dict(classname='env_projectedtexture',targetname='cinema_projector',origin='-1865 1026 425',angles='-9 90 0',
                         lightfov=55,lightcolor='175 195 230 110',brightnessscale=.25,farz=2200,nearz=16,
                         enableshadows=1,lightworld=1,spawnflags=1,texturename='effects/flashlight001'))
        # One shared decoder/audio queue. Slaves place sound within useful distance
        # of seats and the booth without duplicating the movie's PCM stream.
        for name,origin,width,height,angles in [
            ('cinema_audio_booth','-2810 980 470',320,180,'0 270 0'),
            ('cinema_audio_speaker','-1740 2050 64',1,1,'90 0 0')]:
            self.entity(dict(classname='vgui_movie_display',targetname=name,origin=origin,angles=angles,width=width,height=height,
                             moviefilename='media/l4d2_intro.bik',groupname='testing1_cinema',forcedslave=1,looping=1,noscanline=1,volume=7.5))
        self.detail((-1770,2020,0),(-1710,2080,62),self.metal)
        active=['cinema_screen','cinema_audio*']
        self.button('cinema_play','PLAY',-2780,700,300,[f'{n},Enable,,0,-1' for n in active]+['cinema_beam,LightOn,,0,-1','cinema_projector,TurnOn,,0,-1'])
        self.button('cinema_pause','PAUSE',-2600,700,300,[f'{n},Disable,,0,-1' for n in active]+['cinema_beam,LightOff,,0,-1','cinema_projector,TurnOff,,0,-1'])
        self.button('cinema_restart','RESTART',-2420,700,300,['cinema_screen,TakeOverAsMaster,,0,-1'])
        for i,(label,path) in enumerate([('L4D2 INTRO','media/l4d2_intro.bik'),('VALVE','media/valve.bik'),('CUSTOM','media/testing1_custom.mp4')]):
            self.button('movie_'+str(i),label,-2780+i*180,520,300,[f'cinema_screen,SetMovie,{path},0,-1']+[f'{n},Enable,,0.1,-1' for n in active])
        for i,vol in enumerate((0,2.5,5,7.5,10)):
            self.button('volume_'+str(i),f'VOLUME|{int(vol*10)}%',-2200+i*180,520,300,[f'{n},AddOutput,volume {vol},0,-1' for n in active])
        self.button('cinema_lights_on','HOUSE|LIGHTS ON',-1600,700,300,['cinema_house_lights,TurnOn,,0,-1'])
        self.button('cinema_lights_off','HOUSE|LIGHTS OFF',-1420,700,300,['cinema_house_lights,TurnOff,,0,-1'])
        self.button('beam_on','PROJECTOR|ON',-1240,700,300,['cinema_beam,LightOn,,0,-1','cinema_projector,TurnOn,,0,-1'])
        self.button('beam_off','PROJECTOR|OFF',-1240,520,300,['cinema_beam,LightOff,,0,-1','cinema_projector,TurnOff,,0,-1'])
        self.trigger('cinema_entry_hint',(-2000,290,0),(-1400,380,180),['cinema_hint,Display,,0,-1'])
        self.text('cinema_hint','CINE: pantalla al fondo. Cabina elevada detras de las butacas; sube por la escalera derecha. Volumen inicial 75%.')

    def house(self):
        # Actual existing structural house with floor slabs and exterior stairs.
        self.building('testing_house',1050,1450,4,640,2,'brick',hardness=80)
        self.sign('house_title','CASA DE PRUEBAS|2 PLANTAS / DESTRUCCION',1150,1390,430,896)
        for x in (650,1800,2850):
            for y in (900,2300,3100): self.light(x,y,920,320,'255 224 185')
        self.button('house_breach','BRECHA|ESTRUCTURAL',1100,750,48,['testing_house_breach,Explode,,0,-1'])
        self.button('house_warning','RESTAURAR|RECARGAR MAPA',1350,750,48,[])
        self.text('house_warning_hint','Para restaurar toda la casa y los props: map testing1. La destruccion no se revierte con un boton.')
        for i,model in enumerate(['models/props_interiors/furniture_chair03a.mdl','models/props_junk/wood_crate001a.mdl',
                                  'models/props_junk/gascan001a.mdl','models/props_junk/propanecanister001a.mdl']):
            self.entity(dict(classname='prop_physics',targetname='house_prop_'+str(i),origin=f'{1200+i*180} 1750 40',model=model,angles='0 0 0'))
        self.sign('liquids','LIQUIDOS / SUELO PLANO|EXEC TESTING1',2200,800,140,640)
        self.box((2250,400,0),(3000,1050,4),self.sand)
        self.button('fog_on','NIEBLA|ON',1650,750,48,['lab_fog,TurnOn,,0,-1'])
        self.button('fog_off','NIEBLA|OFF',1900,750,48,['lab_fog,TurnOff,,0,-1'])
        self.trigger('house_exit',(1500,240,0),(1950,330,192),['lab_fog,TurnOff,,0,-1'])
        self.sign('glass','CRISTAL Y FISICAS|DISPARA PARA ROMPER',550,2600,260,640)
        self.entity(dict(classname='func_breakable',targetname='house_glass',health=30,material=0),
                    self.solid((600,2800,0),(1200,2808,220),'glass/hotel_glass002'))
        self.entity(dict(classname='env_cubemap',origin='1800 2100 96',cubemapsize=0))
        self.entity(dict(classname='env_cubemap',origin='-1750 2000 256',cubemapsize=0))

    def optics(self):
        for x in (-2700,-1750,-700):
            for y in (-900,-1900,-2900): self.light(x,y,850,230,'175 215 245')
        self.sign('optics_title','OPTICA Y POSTPROCESADO|COMPARACION CERCA / LEJOS',-2300,-3500,550,1024)
        # Calibrated depth lane, viewed south from the controls.
        for i,distance in enumerate((128,256,512,1024,2048)):
            y=-850-distance
            self.detail((-2050,y,0),(-1450,y+18,150),self.accent if i%2 else self.red)
            self.sign('depth_'+str(i),f'{distance}|UNIDADES',-2000,y-2,175,512)
            self.entity(dict(classname='prop_physics',origin=f'-1750 {y-50} 40',model='models/props_junk/wood_crate001a.mdl'))
        self.button('dof_on','DOF|ON',-2600,-650,48,['lab_dof,SetNearBlurRadius,4,0,-1','lab_dof,SetFarBlurRadius,8,0,-1'])
        self.button('dof_off','DOF|OFF',-2370,-650,48,['lab_dof,SetNearBlurRadius,0,0,-1','lab_dof,SetFarBlurRadius,0,0,-1'])
        for i,(label,depth) in enumerate([('CERCA',256),('MEDIO',700),('LEJOS',1600)]):
            self.button('focus_'+str(i),'FOCO|'+label,-2140+i*230,-650,48,[f'lab_dof,SetFarFocusDepth,{depth},0,-1',f'lab_dof,SetFarBlurDepth,{depth+700},0,-1'])
        post=[('SetLocalContrastStrength',.4),('SetLocalContrastEdgeStrength',.3),('SetVignetteStart',.3),('SetVignetteEnd',1.1),('SetFilmGrainStrength',.25)]
        self.button('post_on','VIEWPROCESS|ON',-1220,-650,48,[f'lab_post,{k},{v},0,-1' for k,v in post])
        reset=['lab_dof,SetNearBlurRadius,0,0,-1','lab_dof,SetFarBlurRadius,0,0,-1']+[f'lab_post,{k},{v},0,-1' for k,v in [('SetLocalContrastStrength',0),('SetLocalContrastEdgeStrength',0),('SetVignetteStart',1),('SetVignetteEnd',2),('SetFilmGrainStrength',0),('SetScreenBlurStrength',0)]]
        self.button('post_off','RESET|OPTICA',-990,-650,48,reset)
        self.button('screen_blur','SCREEN BLUR|5 SEGUNDOS',-760,-650,48,['lab_post,SetScreenBlurStrength,0.3,0,-1','lab_post,SetScreenBlurStrength,0,5,-1'])
        # Global renderer controllers must be neutralized when leaving this lab.
        self.trigger('optics_cleanup',(-1900,-330,0),(-1500,-240,192),reset)
        self.button('bloom','BLOOM HDR|8 SEGUNDOS',-2800,-1100,48,['lab_hdr,SetBloomScale,1.4,0,-1','lab_hdr,SetBloomScale,0.3,8,-1'])

    def range(self):
        for x in (800,1750,2700):
            for y in (-800,-1900,-3000): self.light(x,y,900,300,'230 235 220')
        self.sign('range_title','CAMPO DE TIRO|BLANCOS A 512 / 1024 / 2048',1100,-3520,500,1280)
        for lane in range(5):
            x=650+lane*500
            self.box((x-160,-1150,0),(x+160,-1100,48),self.metal)
            self.detail((x-190,-3300,0),(x-180,-1100,6),self.accent)
            for j,y in enumerate((-1660,-2172,-3196)):
                self.detail((x-12,y+16,0),(x+12,y+40,80),self.metal)
                target=self.solid((x-64,y,80),(x+64,y+16,224),self.red)
                self.entity(dict(classname='func_breakable',targetname=f'range_target_{lane}_{j}',health=100,material=1,spawnflags=0),target,
                            [('OnBreak','range_hit,Display,,0,-1')])
                self.sign(f'target_{lane}_{j}',f'{(512,1024,2048)[j]}',x-64,y-3,240,128)
        self.text('range_hit','BLANCO DESTRUIDO - Usa REARMAR BLANCOS para crear una nueva serie.')
        # Template respawns exactly the authored targets. Kill first avoids duplicates.
        self.entity(dict(classname='point_template',targetname='range_template',spawnflags=2,
                         **{f'Template{i+1:02}':f'range_target_{i//3}_{i%3}' for i in range(15)}))
        self.button('range_reset','REARMAR|BLANCOS',2800,-700,48,['range_target_*,Kill,,0,-1','range_template,ForceSpawn,,0.1,-1'])
        self.entity(dict(classname='logic_auto'),connections=[('OnMapSpawn','range_template,ForceSpawn,,1,-1')])
        weapons=['rifle','rifle_ak47','rifle_desert','smg','smg_silenced','pumpshotgun','shotgun_chrome','autoshotgun',
                 'shotgun_spas','hunting_rifle','sniper_military','grenade_launcher','chainsaw','pistol','pistol_magnum',
                 'first_aid_kit','pain_pills','adrenaline','molotov','pipe_bomb','vomitjar','ammo']
        for i,w in enumerate(weapons):
            x=600+(i%11)*220
            y=-480-(i//11)*180
            self.detail((x-64,y-48,0),(x+64,y+48,36),self.metal)
            self.entity(dict(classname='weapon_'+w+'_spawn',origin=f'{x} {y} 40',angles='0 0 0',count=10,spawnflags=2))

    def vmf(self):
        return ('versioninfo\n{\n"editorversion" "400"\n"formatversion" "100"\n}\n'
                'world\n{\n"id" "1"\n"classname" "worldspawn"\n"skyname" "sky_l4d_c5_1_hdr"\n'
                +''.join(self.world)+'}\n'+''.join(self.entities))


def pack(bsp):
    data=bytearray(bsp.read_bytes())
    offset,size,version,code=struct.unpack_from('<4i',data,8+40*16)
    stream=io.BytesIO()
    with zipfile.ZipFile(stream,'w',zipfile.ZIP_STORED) as pak:
        if size:
            with zipfile.ZipFile(io.BytesIO(data[offset:offset+size])) as old:
                for name in old.namelist():
                    if name not in ASSETS: pak.writestr(name,old.read(name))
        for name,value in ASSETS.items(): pak.writestr(name,value)
    payload=stream.getvalue()
    data.extend(b'\0'*((-len(data))%4))
    struct.pack_into('<4i',data,8+40*16,len(data),len(payload),version,code)
    data.extend(payload)
    bsp.write_bytes(data)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--install',action='store_true')
    parser.add_argument('--generate-only',action='store_true')
    parser.add_argument('--compile-existing',action='store_true',help='Reuse the last generated VMF and its installed sign assets')
    parser.add_argument('--full-vis',action='store_true',help='Run exhaustive portal flow instead of the fast stress-map build')
    args=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    vmf=OUT/'testing1.vmf'
    manifest=OUT/'rooms.json'
    if args.compile_existing:
        vmf_text=vmf.read_text(encoding='ascii')
        rooms=json.loads(manifest.read_text())
        for mat in set(re.findall(r'"material" "(testing1/[^\"]+)"',vmf_text)):
            for suffix in ('.vmt','.vtf'):
                key='materials/'+mat+suffix
                ASSETS[key]=(GAME/key).read_bytes()
    else:
        lab=Lab()
        lab.build()
        vmf_text=lab.vmf()
        rooms=lab.room_manifest
        vmf.write_text(vmf_text,encoding='ascii')
        manifest.write_text(json.dumps(rooms,indent=2))
        for name,value in ASSETS.items():
            path=GAME/name
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(value)
    entity_count=vmf_text.count('\nentity\n')
    if args.generate_only:
        print(json.dumps(dict(vmf=str(vmf),entities=entity_count,assets=len(ASSETS))))
        return
    clip=GAME/'media/testing1_custom.mp4'
    if not clip.exists():
        ffmpeg=shutil.which('ffmpeg')
        if not ffmpeg: raise RuntimeError('Install FFmpeg or provide media/testing1_custom.mp4 for the CUSTOM movie slot')
        subprocess.run([ffmpeg,'-hide_banner','-loglevel','error','-f','lavfi','-i','testsrc2=size=1280x720:rate=24',
                        '-f','lavfi','-i','sine=frequency=440:sample_rate=48000','-t','12','-af','volume=0.10',
                        '-c:v','libx264','-preset','fast','-crf','22','-pix_fmt','yuv420p','-c:a','aac',
                        '-b:a','128k','-movflags','+faststart','-n',str(clip)],check=True,timeout=120)
    bsp=vmf.with_suffix('.bsp')
    for tool,flags in [('vbsp',[]),('vvis',[] if args.full_vis else ['-fast']),('vrad',['-both','-fast','-bounce','3'])]:
        command=[str(TOOLS/(tool+'.exe')),*flags,'-low','-threads','2','-game',str(GAME),str(vmf if tool=='vbsp' else bsp)]
        print('Compiling '+tool,flush=True)
        with (OUT/(tool+'.log')).open('wb') as log:
            result=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,cwd=TOOLS,timeout=3600)
        if result.returncode: raise RuntimeError(f'{tool} failed ({result.returncode}): see {OUT/(tool+".log")}')
        if tool=='vbsp' and '**** leaked ****' in (OUT/'vbsp.log').read_text(encoding='latin1').lower():
            raise RuntimeError('Map leaked; see the compiler pointfile')
    assert '**** leaked ****' not in (OUT/'vbsp.log').read_text(encoding='latin1').lower()
    pack(bsp)
    data=bsp.read_bytes()
    assert data[:4]==b'VBSP'
    for lump in (4,8,53):
        offset,size,_,_=struct.unpack_from('<4i',data,8+lump*16)
        assert offset>=1036 and size>0 and offset+size<=len(data), f'Missing BSP lump {lump}'
    offset,size,_,_=struct.unpack_from('<4i',data,8+40*16)
    with zipfile.ZipFile(io.BytesIO(data[offset:offset+size])) as pak:
        assert pak.testzip() is None
        assert all(pak.read(name)==value for name,value in ASSETS.items())
    from testing1_annex import write_navigation
    navigation=write_navigation(bsp,rooms)
    if args.install:
        for path in (bsp,vmf,bsp.with_suffix('.nav')): shutil.copy2(path,GAME/'maps'/path.name)
        cfg=OUT/'testing1.cfg'
        if cfg.exists(): shutil.copy2(cfg,GAME/'cfg'/cfg.name)
        assert (GAME/'maps'/bsp.name).read_bytes()==data
    lump_bytes=lambda n: struct.unpack_from('<4i',data,8+n*16)[1]
    report=dict(map='testing1',revision=3,rooms=4+len(rooms),new_rooms=len(rooms),installed=args.install,bytes=len(data),entities=entity_count,
                structural_pieces=vmf_text.count('"classname" "func_destructible"'),packed_assets=len(ASSETS),sha256=hashlib.sha256(data).hexdigest(),
                world_bounds=[[-3232,-14432,-32],[14832,14432,1568]],brushes=lump_bytes(18)//12,brushsides=lump_bytes(19)//8,
                tools=['vbsp','vvis full' if args.full_vis else 'vvis fast','vrad LDR+HDR'],visual_validation=False,navigation=navigation)
    (OUT/'validation.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))


if __name__=='__main__': main()
