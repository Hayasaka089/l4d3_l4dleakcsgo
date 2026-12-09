"""Forty-eight themed, connected test cells and staged saturation experiments."""
import json
import math
import struct
from pathlib import Path

THEMES = [
 ('MUERTE CONTROLADA','death'),('PANICO Y HORDAS','panic'),('LLUVIA','rain'),('PISCINA','pool'),
 ('SMOKER','smoker'),('BOOMER','boomer'),('HUNTER','hunter'),('SPITTER','spitter'),
 ('JOCKEY','jockey'),('CHARGER','charger'),('WITCH','witch'),('TANK','tank'),
 ('WITCH NOVIA','witch_bride'),('TUNEL DE VIENTO','wind'),('NIEBLA DENSA','fog'),('FUEGO','fire'),
 ('ELECTRICIDAD','sparks'),('EXPLOSIVOS','explosion'),('IMPACTO Y MASAS','mass'),('VERTEDERO','trash'),
 ('CASCADA FISICA','cascade'),('ALMACEN DE PALLETS','warehouse'),('PASARELAS METALICAS','catwalk'),('GALERIA DE CRISTAL','glass'),
 ('FRACTURA MADERA','wood'),('FRACTURA HORMIGON','concrete'),('FRACTURA LADRILLO','brick'),('PENETRACION','penetration'),
 ('BALISTICA','ballistics'),('RAGDOLLS','ragdoll'),('RESCATE Y COBERTURA','rescue'),('MEDICINA','medicine'),
 ('ARMAS MELEE','melee'),('ESCALERAS','stairs'),('ELEVADOR','elevator'),('PUERTAS INDUSTRIALES','doors'),
 ('SALA DE VAPOR','steam'),('NIEVE','snow'),('CENIZA','ash'),('TORMENTA','storm'),
 ('REFLEJOS Y AGUA','reflection'),('SOMBRAS PROYECTADAS','shadows'),('CARGA DE LUCES','lights'),('EMISION Y BLOOM','bloom'),
 ('PARTICULAS','particles'),('HUMO','smoke'),('LIQUIDOS FLEX','liquids'),('SATURACION FISICA','saturation')]

def action(target,input,param='',delay=0):
    # ESC delimiters preserve commas inside the named-zombie spawner argument.
    return '\x1b'.join((target,input,str(param),str(delay),'-1'))


class Cell:
    def __init__(self,lab,index,title,kind,x,y):
        self.a,self.index,self.title,self.kind,self.x,self.y=lab,index,title,kind,x,y
        self.prefix=f'cell{index:02}'
        self.controls=0

    def p(self,x,y,z=0): return f'{self.x+x} {self.y+y} {z}'

    def entity(self,cls,name='',x=800,y=1500,z=32,brush='',outputs=(),**values):
        fields=dict(classname=cls,origin=self.p(x,y,z),**values)
        if name: fields['targetname']=self.prefix+'_'+name
        self.a.entity(fields,brush,outputs)
        return fields.get('targetname','')

    def brush(self,lo,hi,mat=None):
        return self.a.solid((self.x+lo[0],self.y+lo[1],lo[2]),(self.x+hi[0],self.y+hi[1],hi[2]),mat or self.a.wall,64)

    def box(self,lo,hi,mat=None):
        self.a.world.append(self.brush(lo,hi,mat))
        self.a.nav_boxes.append(((self.x+lo[0],self.y+lo[1],lo[2]),(self.x+hi[0],self.y+hi[1],hi[2])))

    def detail(self,lo,hi,mat=None): self.a.entity(dict(classname='func_detail'),self.brush(lo,hi,mat))

    def button(self,label,actions):
        n=self.controls
        self.controls+=1
        self.a.button(self.prefix+'_control'+str(n),label,self.x+250+(n%6)*220,self.y+300+(n//6)*170,48,actions)

    def prop(self,model,x,y,z=8,physics=False,name='',angles='0 0 0',**values):
        return self.entity('prop_physics' if physics else 'prop_static',name,x,y,z,model=model,
                           angles=angles,solid=6,**values)

    def finish(self):
        self.a.sign(self.prefix,self.title,self.x+350,self.y-34,220,896)
        self.a.sign(self.prefix+'_number',f'{self.index:02}',self.x+670,self.y-36,128,256)
        # Structural piers, skirtings, recessed fixtures and service ducts.
        for x in (48,1512):
            self.detail((x,48,0),(x+32,2752,16),'metal/metal_ext_trim03')
            for y in (650,1400,2150):
                self.detail((x,y,16),(x+32,y+48,700),'concrete/cinderwall02')
        for y in (900,2200):
            self.a.light(self.x+800,self.y+y,660,210,
                         ('210 225 245','255 222 175','180 220 205')[self.index%3])
            self.detail((560,y-40,710),(1040,y+40,720),'metal/metalvent002a')
        # Litter consists of real retail mesh props rather than cubes.
        litter=['models/props_fairgrounds/garbage_pile01.mdl',
                'models/props_fairgrounds/garbage_pile02.mdl',
                'models/props_junk/trashcluster01a.mdl',
                'models/props_junk/trashcluster01b.mdl']
        for i in range(20):
            x=140 if i%2 else 1400
            y=500+(i//2)*220
            self.prop(litter[(self.index+i)%len(litter)],x,y,5,angles=f'0 {(i*73+self.index*17)%360} 0')
        for i in range(6):
            self.prop('models/props_junk/garbage_metalcan002a.mdl',260+i*210,2550,24,True,
                      'litter_'+str(i),angles=f'0 {i*37} 0')
        if not self.controls:
            raise AssertionError('A themed room must contain a test control: '+self.title)

    def spawner(self,kind,count=1):
        names=[]
        for i in range(count):
            name=self.entity('commentary_zombie_spawner','spawner'+str(i),400+(i%4)*240,1600+(i//4)*96,16)
            names.append(action(name,'SpawnZombie',kind+','+self.prefix+'_enemy'+str(i)))
        self.button('GENERAR|'+('HORDA' if count>1 else kind.upper()),names)
        self.button('LIMPIAR|INFECTADOS',[action(self.prefix+'_enemy*','Kill')])

    def weather(self,kind):
        precip=self.entity('func_precipitation','weather',brush=self.brush((90,650,16),(1510,2700,700),'tools/toolsnodraw'),
                           precipitationtype=kind,renderamt=120,rendercolor='210 225 255')
        # Rain/snow is present in its own volume, density is author-controlled.
        self.button('DENSIDAD|ALTA',[action(precip,'AddOutput','renderamt 240')])
        self.button('DENSIDAD|BAJA',[action(precip,'AddOutput','renderamt 40')])

    def pool(self,reflection=False):
        # An actual water volume above the structural slab, surrounded by a deck.
        tile='tile/tile_int_04'
        for lo,hi in [((200,1000,0),(400,2700,288)),((1200,1000,0),(1400,2700,288)),
                      ((400,2500,0),(1200,2700,288)),((400,1000,0),(1200,1100,288))]: self.box(lo,hi,tile)
        self.box((400,1100,0),(1200,2500,16),tile)
        self.a.entity(dict(classname='func_water_analog',targetname=self.prefix+'_water',movedir='-1 0 0',speed=24,movedistance=96,startposition=0),
                      self.brush((400,1100,16),(1200,2500,256),'liquids/water_swamp_m1'))
        for step in range(18): self.box((200,400+step*32,0),(400,432+step*32,(step+1)*16),tile)
        self.button('SUBIR|AGUA',[action(self.prefix+'_water','Open')])
        self.button('BAJAR|AGUA',[action(self.prefix+'_water','Close')])
        self.entity('env_cubemap','cubemap',800,1800,350,cubemapsize=0)
        if reflection:
            self.a.entity(dict(classname='func_breakable',targetname=self.prefix+'_glass',health=100,material=0),
                          self.brush((500,2450,288),(1100,2460,620),'glass/hotel_glass002'))
            self.button('ROMPER|CRISTAL',[action(self.prefix+'_glass','Break')])

    def pressure(self):
        # Template holds sixteen props. Each burst is explicitly requested; the
        # high stages can deliberately exhaust the server's shared edict pool.
        for i in range(16):
            self.prop('models/props_junk/wood_crate001a.mdl',400+(i%4)*220,1200+(i//4)*300,200,True,'load_'+str(i))
        template=self.entity('point_template','factory',**{f'Template{i+1:02}':self.prefix+'_load_'+str(i) for i in range(16)})
        for count in (64,256,1024,4096):
            relay=self.entity('logic_relay','burst'+str(count),outputs=[('OnTrigger',action(template,'ForceSpawn','',i*.08)) for i in range(count//16)])
            self.button(f'+{count}|PROPS',[action(relay,'Trigger')])
        self.button('LIMPIAR|CARGA',[action(self.prefix+'_burst*','CancelPending'),action(self.prefix+'_load_*','Kill')])

    def build(self):
        k=self.kind
        if k in ('smoker','boomer','hunter','spitter','jockey','charger','witch','tank','witch_bride'):
            self.spawner(k)
            # Each special has encounter geometry suited to its attack.
            if k=='smoker': self.box((200,1600,0),(600,2300,200),'brick/brick_ext_02b')
            if k=='hunter':
                for x in (300,1100): self.box((x,1600,0),(x+200,2000,160),self.a.metal)
            if k=='charger':
                for x in (250,1200): self.box((x,700,0),(x+80,2450,128),'concrete/cinderwall02')
            if k in ('jockey','boomer','spitter'): self.box((600,1300,0),(1000,1420,96),'concrete/concrete_int_01')
            if k=='tank':
                for x in (400,1000): self.prop('models/props_junk/dumpster_2.mdl',x,2000,16,True)
            if k in ('witch','witch_bride'):
                for x in (250,1250): self.prop('models/props_furniture/hotel_chair.mdl',x,2000,8)
        elif k=='death':
            hurt=self.entity('trigger_hurt','hazard',brush=self.brush((500,1300,4),(1100,2300,192),'tools/toolstrigger'),damage=10000,damagetype=1,StartDisabled=1,spawnflags=1)
            self.detail((500,1300,0),(1100,2300,4),'metal/metal_floor_trim001')
            self.button('ARMAR|MUERTE',[action(hurt,'Enable')])
            self.button('DESARMAR',[action(hurt,'Disable')])
        elif k=='panic':
            self.spawner('common_male_tshirt_cargos',32)
            self.button('PANICO|DIRECTOR',[action('director','ForcePanicEvent')])
            for i in range(6): self.prop('models/props_junk/wood_pallet001a.mdl',300+i*180,1200,8,True)
        elif k in ('rain','snow','ash','storm'):
            self.weather({'rain':0,'snow':1,'ash':2,'storm':6}[k])
            if k=='storm':
                flash=self.entity('env_fade','flash',duration=.2,holdtime=.05,rendercolor='200 220 255',renderamt=180,spawnflags=1)
                self.button('RELAMPAGO',[action(flash,'Fade')])
        elif k in ('pool','reflection'): self.pool(k=='reflection')
        elif k=='wind':
            push=self.entity('trigger_push','wind',brush=self.brush((250,650,0),(1350,2600,240),'tools/toolstrigger'),pushdir='0 90 0',speed=650,spawnflags=1,StartDisabled=1)
            self.button('VIENTO|ON',[action(push,'Enable')]); self.button('VIENTO|OFF',[action(push,'Disable')])
        elif k=='fog':
            self.button('NIEBLA|DENSA',[action('lab_fog','SetStartDist',16),action('lab_fog','SetEndDist',650),action('lab_fog','TurnOn')])
            self.button('NIEBLA|OFF',[action('lab_fog','TurnOff')])
            self.a.trigger(self.prefix+'_cleanup',(self.x+650,self.y-80,0),(self.x+950,self.y+64,200),[action('lab_fog','TurnOff')])
        elif k=='fire':
            for i in range(6): self.entity('env_fire','fire'+str(i),400+(i%3)*350,1500+(i//3)*500,8,health=30,firesize=96,fireattack=2,firetype=0,spawnflags=0)
            self.button('ENCENDER',[action(self.prefix+'_fire*','StartFire')]); self.button('APAGAR',[action(self.prefix+'_fire*','Extinguish',0)])
        elif k=='sparks':
            for i in range(8): self.entity('env_spark','spark'+str(i),250+i*150,1800,160,Magnitude=2,TrailLength=2,MaxDelay=1,spawnflags=0)
            self.button('CHISPAS|ON',[action(self.prefix+'_spark*','StartSpark')]); self.button('CHISPAS|OFF',[action(self.prefix+'_spark*','StopSpark')])
        elif k=='explosion':
            boom=self.entity('env_explosion','blast',800,1900,80,iMagnitude=150,iRadiusOverride=500,spawnflags=2)
            self.button('EXPLOSION',[action(boom,'Explode')])
            for i in range(12): self.prop('models/props_junk/propanecanister001a.mdl',300+(i%4)*300,1400+(i//4)*350,16,True)
        elif k in ('mass','cascade'):
            for i in range(48): self.prop('models/props_junk/wood_crate001a.mdl',350+(i%6)*180,1200+(i//6)*160,280+(i%3)*90,True,'drop'+str(i),spawnflags=8)
            self.button('SOLTAR|48 CUERPOS',[action(self.prefix+'_drop*','EnableMotion')])
            if k=='mass':
                for i in range(4): self.prop('models/props_junk/dumpster_2.mdl',350+i*280,2100,32,True,'heavy'+str(i))
        elif k in ('trash','warehouse'):
            model='models/props_fairgrounds/garbage_pile01.mdl' if k=='trash' else 'models/props_junk/wood_pallet001a.mdl'
            for i in range(160): self.prop(model,250+(i%8)*150,800+((i//8)%10)*170,(i//80)*55+8,
                                          physics=k=='warehouse',name='stack'+str(i),spawnflags=8)
            for i in range(16): self.prop('models/props_junk/wood_crate001a.mdl',300+(i%4)*280,900+(i//4)*360,60,True,'movable'+str(i),spawnflags=8)
            self.button('ACTIVAR|FISICAS',[action(self.prefix+'_movable*','EnableMotion')]+([action(self.prefix+'_stack*','EnableMotion')] if k=='warehouse' else []))
        elif k in ('catwalk','stairs'):
            for i in range(32): self.box((500,650+i*48,0),(1100,698+i*48,(i+1)*8),self.a.metal if k=='catwalk' else 'concrete/concrete_ext_06')
            self.box((400,2186,0),(1200,2600,256),self.a.floor)
            for x in (400,1184): self.detail((x,2186,256),(x+16,2600,320),self.a.metal)
            self.button('LUZ DE|ESCALERA',[action('lab_hdr','SetBloomScale',.6)])
        elif k=='glass':
            for i in range(12): self.entity('func_breakable','glass'+str(i),brush=self.brush((250+i*95,1600,0),(300+i*95,1610,280),'glass/hotel_glass002'),health=30,material=0)
            self.button('ROMPER|PANELES',[action(self.prefix+'_glass*','Break')])
        elif k in ('wood','concrete','brick'):
            group=self.prefix+'_structure'
            tex={'wood':'wood/wood_ext_04','concrete':'concrete/concrete_ext_06','brick':'brick/brick_ext_02b'}[k]
            for i in range(24):
                x=250+(i%6)*180; z=(i//6)*120
                self.a.piece(group,str(i),(self.x+x,self.y+1800,z),(self.x+x+176,self.y+1832,z+116),material=k,texture=tex,hardness=75)
            self.a.entity(dict(classname='logic_destruction',targetname=group,structuralgroup=group))
            for x in (300,800,1300): self.entity('info_destructible_anchor','anchor'+str(x),x,1816,8,structuralgroup=group,radius=48)
            impulse=self.entity('env_destruction_impulse','impulse',800,1800,220,structuralgroup=group,radius=450,energy=650,direction='0 1 0')
            self.button('IMPULSO|ESTRUCTURAL',[action(impulse,'Explode')])
        elif k in ('penetration','ballistics'):
            for i,mat in enumerate(('wood/wood_ext_04','metal/metalhull003a','glass/hotel_glass002','concrete/concrete_ext_06')):
                x=180+i*320
                self.detail((x,1450,0),(x+240,1458+(i*8 if k=='penetration' else 0),180),mat)
                self.entity('func_breakable','target'+str(i),brush=self.brush((x,2200,64),(x+240,2220,240),self.a.red),health=100,material=1)
            self.button('ROMPER|BLANCOS',[action(self.prefix+'_target*','Break')])
        elif k=='ragdoll':
            for i in range(16): self.entity('prop_ragdoll','body'+str(i),350+(i%4)*260,1200+(i//4)*300,100,model='models/infected/common_male_tshirt_cargos.mdl',spawnflags=4)
            impulse=self.entity('env_physexplosion','impulse',800,1700,120,magnitude=300,radius=900,spawnflags=1)
            self.button('IMPULSO|CUERPOS',[action(impulse,'Explode')])
        elif k=='rescue':
            self.spawner('common_male_tshirt_cargos',4)
            self.entity('info_survivor_rescue','closet',800,2350,16,angles='0 270 0',rescueEyePos='0 0 64')
            for i in range(6): self.box((220+i*200,1450,0),(350+i*200,1510,100),'brick/brick_ext_02b')
            self.entity('weapon_first_aid_kit_spawn','medkit',800,900,32,count=4,spawnflags=2)
        elif k in ('medicine','melee'):
            items=['first_aid_kit','pain_pills','adrenaline','defibrillator','upgradepack_incendiary','upgradepack_explosive'] if k=='medicine' else ['melee','chainsaw']
            for i,item in enumerate(items): self.entity('weapon_'+item+'_spawn','item'+str(i),300+i*180,1200,40,count=20,spawnflags=2,melee_weapon='katana')
            if k=='medicine': self.button('DANO|25 POR SEGUNDO',[action(self.prefix+'_damage','Enable'),action(self.prefix+'_damage','Disable','',2)])
            else: self.spawner('common_male_tshirt_cargos',4)
            if k=='medicine': self.entity('trigger_hurt','damage',brush=self.brush((500,1400,0),(1100,2000,128),'tools/toolstrigger'),damage=25,StartDisabled=1,spawnflags=1)
        elif k=='elevator':
            lift=self.entity('func_movelinear','lift',brush=self.brush((500,1200,0),(1100,1800,24),self.a.metal),movedir='-1 0 0',speed=80,movedistance=400,startposition=0)
            self.box((1100,1200,0),(1400,2000,424),self.a.floor)
            self.button('SUBIR',[action(lift,'Open')]); self.button('BAJAR',[action(lift,'Close')])
        elif k=='doors':
            door=self.entity('func_door','door',brush=self.brush((400,1600,0),(1200,1632,256),'metal/freezerdoor01'),movedir='-1 0 0',speed=100,lip=8,wait=-1)
            for x in (360,1200): self.box((x,1580,0),(x+40,1660,340),self.a.metal)
            self.box((360,1580,300),(1240,1660,340),self.a.metal)
            self.button('ABRIR',[action(door,'Open')]); self.button('CERRAR',[action(door,'Close')])
        elif k in ('steam','particles','smoke'):
            for i in range(8):
                cls='env_steam' if k=='steam' else 'env_smokestack'
                self.entity(cls,'effect'+str(i),300+(i%4)*300,1400+(i//4)*600,32,InitialState=0,StartSize=8,EndSize=80,BaseSpread=20,
                            Speed=80,Rate=40,JetLength=500,SpreadSpeed=16,rendercolor='170 190 200',renderamt=130,
                            SmokeMaterial='particle/particle_smokegrenade',Twist=8)
            self.button('EFECTO|ON',[action(self.prefix+'_effect*','TurnOn')]); self.button('EFECTO|OFF',[action(self.prefix+'_effect*','TurnOff')])
        elif k in ('shadows','lights','bloom'):
            count=1 if k=='shadows' else 8
            for i in range(count):
                if k=='lights':
                    self.entity('light_dynamic','light'+str(i),200+(i%4)*360,1200+(i//4)*700,240,_light='120 180 255 180',brightness=3,distance=550,spawnflags=0)
                else:
                    self.entity('env_projectedtexture','light'+str(i),800,800,320,angles='15 90 0',lightfov=65,enableshadows=1,lightworld=1,farz=2000,nearz=8,spawnflags=0,
                                lightcolor='230 220 200 180',texturename='effects/flashlight001')
            for i in range(12): self.box((300+(i%4)*300,1400+(i//4)*330,0),(350+(i%4)*300,1450+(i//4)*330,200+i*12),self.a.metal)
            self.button('LUCES|ON',[action(self.prefix+'_light*','TurnOn')]); self.button('LUCES|OFF',[action(self.prefix+'_light*','TurnOff')])
            if k=='bloom': self.button('BLOOM|8 SEGUNDOS',[action('lab_hdr','SetBloomScale',2),action('lab_hdr','SetBloomScale',.3,8)])
        elif k=='liquids':
            self.detail((300,1000,0),(1300,2400,4),'tile/tile_int_04')
            self.button('PRUEBAS|EXEC TESTING1',[])
            self.a.text(self.prefix+'_control0_hint','Ejecuta exec testing1. Apunta al suelo y usa testing1_water / blood / fuel / ignite / clear.')
        elif k=='saturation': self.pressure()
        else: raise AssertionError(k)
        self.finish()


def build_annex(a):
    assert len(THEMES)==48 and len({k for _,k in THEMES})==48
    # Bridge joins the existing east doorway to the annex's western circulation.
    a.box((3200,-128,-32),(3800,128,0),a.floor)
    for y in (-160,128): a.box((3200,y,0),(3800,y+32,320),a.wall)
    a.box((3200,-160,320),(3800,160,352),'tile/tile_ceiling_01')
    a.box((3768,-14400,-32),(14800,14400,0),a.floor)
    for lo,hi in [((3768,-14432,0),(14832,-14400,960)),((3768,14400,0),(14832,14432,960)),
                  ((14800,-14400,0),(14832,14400,960)),((3768,-14400,0),(3800,-128,960)),
                  ((3768,128,0),(3800,14400,960)),((3768,-128,208),(3800,128,960)),
                  ((3768,-14432,960),(14832,14432,992))]: a.box(lo,hi,'concrete/concrete_int_01')
    rooms=[]
    for i,(title,kind) in enumerate(THEMES):
        col,row=i%6,i//6
        x,y=4000+col*1800,-14000+row*3500
        wall=('plaster/plaster_int_14','concrete/cinderwall02','brick/brick_ext_02b','metal/freezerwall01')[row%4]
        for lo,hi in [((x,y,0),(x+32,y+2800,960)),((x+1568,y,0),(x+1600,y+2800,960)),
                      ((x,y+2768,0),(x+1600,y+2800,960)),((x,y,0),(x+688,y+32,960)),
                      ((x+912,y,0),(x+1600,y+32,960)),((x+688,y,208),(x+912,y+32,960))]: a.box(lo,hi,wall)
        # Separate ceiling seals each room; corridor visibility is not one arena.
        a.box((x,y,736),(x+1600,y+2800,768),'tile/tile_ceiling_01')
        cell=Cell(a,i+5,title,kind,x,y)
        cell.build()
        a.light(x+800,y-180,440,110,'210 220 235')
        rooms.append(dict(number=i+5,title=title,theme=kind,origin=[x,y,0],size=[1600,2800,736],controls=cell.controls))
    a.sign('annex_link','SALAS 05 A 52|ANEXO DE SATURACION',3300,120,160,512)
    # Room rows have physical corridor signs rather than relying on chat/HUD.
    for row in range(8):
        y=-14000+row*3500
        a.light(3900,y-180,500,160)
        a.sign('row'+str(row),f'SALAS {5+row*6:02} A {10+row*6:02}|PASILLO {row+1}',4020,y-400,300,512)
    a.room_manifest=rooms


def write_navigation(bsp,rooms):
    """Author a connected ground-floor NAV in the branch's native 16/sub14 format.

    Covers the annex and the route from the hub. It is deliberately marked
    unanalyzed: elevated experiments and the original house need in-game analysis.
    """
    areas=[]
    def area(x,y,X,Y):
        areas.append(dict(bounds=(x,y,X,Y),links=[[],[],[],[]]))
        return len(areas)
    def connect(a,b,d):
        areas[a-1]['links'][d].append(b)
        areas[b-1]['links'][(d+2)%4].append(a)
    halls=[]
    for row in range(8):
        y=-14000+row*3500
        halls.append(area(3800,y-400,14800,y-32))
        if row:
            west=area(3800,y-3500-32,3968,y-400)
            connect(halls[row-1],west,2)
            connect(west,halls[row],2)
    for room in rooms:
        x,y,_=room['origin']
        row=(room['number']-5)//6
        door=area(x+688,y-32,x+912,y+64)
        connect(halls[row],door,2)
        grid=[]
        for j in range(3):
            line=[]
            for i in range(3):
                ident=area(x+64+i*490,y+64+j*880,x+64+(i+1)*490,y+64+(j+1)*880)
                line.append(ident)
                if i: connect(line[i-1],ident,1)
                if j: connect(grid[j-1][i],ident,2)
            grid.append(line)
        connect(door,grid[0][1],2)
    bridge=area(3160,-112,3800,112)
    hub=area(-128,-112,3160,112)
    connect(hub,bridge,1)
    connect(bridge,halls[4],1)
    seen={hub}; pending=[hub]
    while pending:
        for links in areas[pending.pop()-1]['links']:
            for ident in links:
                if ident not in seen: seen.add(ident); pending.append(ident)
    assert len(seen)==len(areas)
    out=bytearray(struct.pack('<4IBHB',0xFEEDFACE,16,14,bsp.stat().st_size,0,0,1))
    out+=b'default\0'+struct.pack('<HI',0,len(areas))
    for i,record in enumerate(areas):
        x,y,X,Y=record['bounds']
        out+=struct.pack('<II8f',i+1,0,x,y,0,X,Y,0,0,0)
        for links in record['links']:
            out+=struct.pack('<I',len(links))+b''.join(struct.pack('<I',n) for n in links)
        out+=struct.pack('<BIHII6fIH',0,0,0,0,0,0,0,.5,.5,.5,.5,0,0)
        visible=[i]+[j-1 for links in record['links'] for j in links]
        out+=struct.pack('<I',len(visible))+b''.join(struct.pack('<IB',n,1) for n in visible)+struct.pack('<I',0)
    out+=struct.pack('<If',0,10000.)
    path=bsp.with_suffix('.nav')
    path.write_bytes(out)
    # Independent full byte walk rejects misaligned fields and invalid references.
    data=memoryview(out); cursor=0
    def read(fmt):
        nonlocal cursor
        values=struct.unpack_from('<'+fmt,data,cursor); cursor+=struct.calcsize('<'+fmt)
        return values
    assert read('4I')==(0xFEEDFACE,16,14,bsp.stat().st_size)
    assert read('BHB')==(0,0,1)
    assert bytes(data[cursor:cursor+8])==b'default\0'; cursor+=8
    assert read('HI')==(0,len(areas))
    for i in range(len(areas)):
        ident,flags,*corners=read('II8f'); assert ident==i+1
        for direction in range(4):
            for _ in range(read('I')[0]): assert 1<=read('I')[0]<=len(areas)
        assert read('BIHII')==(0,0,0,0,0)
        read('6fIH')
        for _ in range(read('I')[0]):
            index,attribute=read('IB'); assert index<len(areas) and attribute==1
        assert read('I')==(0,)
    assert read('If')==(0,10000.) and cursor==len(data)
    return dict(areas=len(areas),connected=True,analyzed=False,scope='annex ground floor and hub bridge',bytes=len(out))
