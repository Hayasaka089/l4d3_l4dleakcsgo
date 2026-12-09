from pathlib import Path
import re, json, hashlib, datetime, shutil, sys
from audit_l4d2_script_corpus import read_pack, LAYERS, ROOT
G=ROOT.parent/'game/left4dead3'
S=ROOT/'game/client/terror/resource'
B=ROOT/'porting'/('ui_resources_repair_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
B.mkdir(parents=True)
records=[]
def sha(b): return hashlib.sha256(b).hexdigest()
def put(p,b,why):
    old=p.read_bytes() if p.exists() else None
    if old==b:return
    rel=p.relative_to(ROOT.parent)
    if old is not None:
        q=B/'before'/rel; q.parent.mkdir(parents=True,exist_ok=True); q.write_bytes(old)
    p.parent.mkdir(parents=True,exist_ok=True); p.write_bytes(b)
    assert p.read_bytes()==b
    records.append(dict(path=rel.as_posix(),before=sha(old) if old is not None else None,after=sha(b),reason=why))
def missing(p,b,why):
    if not p.exists(): put(p,b,why)
steam=Path('C:/Program Files (x86)/Steam/steamapps/common')
def retail(title,layers,select):
    result={}
    for layer in layers:
        folder=steam/title/layer
        for k,b in read_pack(folder/'pak01_dir.vpk',select).items(): result[k]=(b,layer)
    return result
def decode(b):
    return b.decode('utf-16' if b.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig',errors='strict')
# Localisation: preserve all existing entries, move trailing entries into Tokens, normalize line endings.
translations={
'Achievement_ProgressLabel':('Progress','Progreso'),
'LobbyAdvanced_VoteCalls':('Vote calls','Votaciones permitidas'),
'LobbyAdvanced_GlobalVotes':('Global votes','Votaciones globales'),
'LobbyAdvanced_SpectatorVotes':('Spectator votes','Votaciones de espectadores'),
'LobbyAdvanced_ImprovedVotes':('Improved voting','Votaciones mejoradas'),
'LobbyAdvanced_AntiCheatz':('Anti-cheat','Antitrampas'),
'MainMenu_SteamServersCount':('Steam servers (%s1)','Servidores de Steam (%s1)'),
'SteamServers_Subtitle':('Find available servers','Busca servidores disponibles'),
'SteamServers_Title':('Steam servers','Servidores de Steam'),
'ModeSelect_Filter_Mode_Custom_Tip':('Show custom game modes','Mostrar modos de juego personalizados')}
for lang in ('english','spanish','latam'):
    p=S/f'l4d360ui_{lang}.txt'
    t=decode(p.read_bytes())
    t=re.sub(r'\r+\n','\n',t)
    lines=t.splitlines()
    braces=[i for i,l in enumerate(lines) if l.strip()=='}']
    assert len(braces)==2, (lang,braces)
    a,z=braces
    tail=lines[a+1:z]
    lines=lines[:a]+['\t'+l.lstrip() if not l.strip() else '\t\t'+l.lstrip() for l in tail]+lines[z:]
    # The first closing brace is now the root closing brace; add Tokens close.
    existing={k.lower() for k in re.findall(r'^\s*"([^"\r\n]+)"\s*"', '\n'.join(lines),re.M)}
    additions=[]
    for k,values in translations.items():
        k='L4D360UI_'+k
        if k.lower() not in existing: additions.append('\t\t"'+k+'" "'+values[lang!='english']+'"')
    lines[-1:-1]=additions+['\t}']
    b=('\r\n'.join(lines)+'\r\n').encode('utf-16')
    put(p,b,'normalize UTF-16 and repair Tokens scope, add referenced UI labels')
    put(G/'resource'/p.name,b,'synchronize corrected localization')
# Exact retail UI resources referenced literally by current source; preserve existing overrides.
refs=set()
for p in (ROOT/'game/client/terror').rglob('*.cpp'):
    t=p.read_text(encoding='utf-8',errors='replace')
    refs.update(x.replace('\\','/').lower() for x in re.findall(r'"(resource[/\\][^"\r\n]+?\.res)"',t,re.I) if '%' not in x)
ui=retail('Left 4 Dead 2',LAYERS,lambda k:k.startswith('resource/ui/') and k.endswith('.res'))
for k in sorted(refs):
    if k in ui: missing(G/k,ui[k][0],'retail UI '+ui[k][1])
# Restore referenced original material pairs only when absent; retail packs are also mounted.
images=set()
for p in (G/'resource').rglob('*.res'):
    try: t=decode(p.read_bytes())
    except UnicodeError: continue
    for x in re.findall(r'(?i)"(?:image|imageName|imageDefault|imageSelected|imageNormal|imageDisabled)"\s*"([^"]+)"',t):
        x=x.replace('\\','/').lower()
        if x.startswith('../vgui/'): x=x[8:]
        elif x.startswith('vgui/'): x=x[5:]
        if x and '%' not in x and '..' not in x and not x.startswith('#'): images.add('materials/vgui/'+x.removesuffix('.vmt').removesuffix('.vtf'))
# Exact sprite UVs from retail scripts; aliases protect L4D3 shared materials.
for style,title,layers in [(1,'left 4 dead',('left4dead','left4dead_dlc3')),(2,'Left 4 Dead 2',LAYERS)]:
    assets=retail(title,layers,lambda k:k.startswith('materials/vgui/hud/') and k.endswith(('.vmt','.vtf')) and ('/icon' in k or '/s_equip_bg_' in k or '/scalablepanel_bgblack' in k))
    scripts=retail(title,layers,lambda k:k.endswith('.txt') and (k.startswith('scripts/weapon_') or k.startswith('scripts/melee/')))
    icons={}
    for k,(b,layer) in scripts.items():
        t=re.sub(r'//[^\r\n]*','',b.decode('latin1'))
        m=re.search(r'(?i)"?TextureData"?\s*\{',t)
        if not m: continue
        for key,block in re.findall(r'"?([\w]+)"?\s*\{([^{}]*)\}',t[m.end():]):
            if key not in ('weapon','weapon_s','weapon_dual','weapon_dual_s','ammo','sprite_active'): continue
            pairs=dict(re.findall(r'"([^"]+)"\s*"([^"]+)"',block))
            file=pairs.get('file','').replace('\\','/').lower()
            if not file.startswith('vgui/hud/') or not all(x in pairs for x in ('width','height')): continue
            vmt='materials/'+file+'.vmt'; vtf='materials/'+file+'.vtf'
            if vmt not in assets or vtf not in assets: continue
            alias='vgui/hud/retail'+str(style)+'/'+file.rsplit('/',1)[-1]
            # Keep original VTF bytes; rewrite only material texture reference for isolated alias.
            material=assets[vmt][0]
            material,n=re.subn(rb'(?i)'+re.escape(file.encode()).replace(b"/",rb"[\\/]"),alias.encode(),material)
            if not n: continue
            missing(G/('materials/'+alias+'.vmt'),material,'retail isolated material '+vmt)
            missing(G/('materials/'+alias+'.vtf'),assets[vtf][0],'retail original texture '+vtf)
            name=Path(k).stem
            name=('melee_'+name if k.startswith('scripts/melee/') else name+'_'+key)
            icons['retail'+str(style)+'_'+name]={'file':alias,**{x:pairs.get(x,'0') for x in ('x','y','width','height')}}
    # L4D1 retail weapon scripts mostly define font glyphs, already present in weapon_glyphs.
    if style==1:
        glyph=G/'resource/hudstyles/l4d1/weapon_glyphs.txt'
        if glyph.exists():
            for name,block in re.findall(r'"(retail1_[^"]+)"\s*\{([^{}]+)\}',glyph.read_text()):
                if name not in icons: icons[name]=dict(re.findall(r'"([^"]+)"\s*"([^"]+)"',block))
    data='"WeaponIcons"\n{\n "TextureData"\n {\n'+''.join('  "'+k+'" { '+' '.join('"'+a+'" "'+v+'"' for a,v in vals.items())+' }\n' for k,vals in sorted(icons.items()))+' }\n}\n'
    if icons:
        rel=f'resource/hudstyles/l4d{style}/weapon_icons.txt'
        missing(G/rel,data.encode(),'retail weapon script UV/glyph definitions')
        missing(ROOT/'porting/resources/weapon_recovery'/rel,data.encode(),'versionable definitions')
    print('weapon icons',style,len(icons),flush=True)
    if style==2:
        for stem in ('s_equip_bg_inactive','s_equip_bg_active','scalablepanel_bgblack_outlinegrey','scalablepanel_bgblack_outlinewhite'):
            for ext in ('.vmt','.vtf'):
                k='materials/vgui/hud/'+stem+ext
                if k in assets: missing(G/k,assets[k][0],'original retail frame')
# Reconstruct only compatibility layout from current owner contract, not new bitmap art.
def block(name,typ,x,y,w,h,extra='',children=''):
    return f' "{name}" {{ "ControlName" "{typ}" "fieldName" "{name}" "xpos" "{x}" "ypos" "{y}" "wide" "{w}" "tall" "{h}" "visible" "1" "enabled" "1" {extra}\n{children} }}\n'
def layout(retail2):
    out='"Resource/UI/HUD/HudWeaponSelection.res"\n{\n'
    for i in range(5):
        w=53 if i<2 else 24
        h=28 if i==0 else 24
        y=[10,41,68,95,122][i]
        x=100-10-w
        children=''
        for name,img in [('Background','hud/scalablepanel_bgblack_outlinegrey'),('Pulse','hud/scalablepanel_bgblack_outlinewhite')]:
            children+=block(name,'ImagePanel',0,0,w,h,f'"image" "{img}" "scaleImage" "1" "drawcolor" "255 255 255 255"')
        if retail2:
            for name,img in [('RetailBackground','hud/s_equip_bg_inactive'),('RetailPulse','hud/s_equip_bg_active')]:
                children+=block(name,'ScalableImagePanel',0,0,w,h,f'"image" "{img}" "scaleImage" "1" "src_corner_width" "16" "src_corner_height" "16" "draw_corner_width" "8" "draw_corner_height" "8"')
        children+=block('WeaponIcon','Panel',24 if i==1 else 2,2,w-(26 if i==1 else 4),h-4)
        children+=block('ItemIcon','ImagePanel',2,2,w-4,h-4,'"scaleImage" "1"')
        children+=block('Number','Label',0,0,8,10,'"font" "HudNumbersSmall" "labelText" "" "visible" "0"')
        children+=block('PrimaryAmmo','Label',1,0,22,14,'"font" "HudAmmo" "labelText" "" "textAlignment" "east"')
        children+=block('ReserveAmmo','Label',1,14,22,12,'"font" "HudAmmoSmall" "labelText" "" "textAlignment" "east"')
        out+=block('Slot'+str(i+1),'EditablePanel',x,y,w,h,'"paintbackground" "0"',children)
    return (out+'}\n').encode()
for rel,isretail in [('resource/UI/HUD/HudWeaponSelection.res',False),('resource/hudstyles/l4d2/resource/UI/HUD/HudWeaponSelection.res',True)]:
    data=layout(isretail)
    missing(G/rel,data,'compatibility layout reconstructed from CHudWeaponSelection; original art')
    missing(ROOT/'porting/resources/weapon_recovery'/rel,data,'versionable layout')
# GameUI materials: only exact existing retail references, no replacements.
assets=retail('Left 4 Dead 2',LAYERS,lambda k:k.endswith(('.vmt','.vtf')) and any(k==x+'.vmt' or k==x+'.vtf' for x in images)) if False else retail('Left 4 Dead 2',LAYERS,lambda k:k.endswith(('.vmt','.vtf')) and k.rsplit('.',1)[0] in images)
for k,(b,layer) in assets.items():
    if k.endswith('.vmt'):
        missing(G/k,b,'retail referenced UI material '+layer)
        for texture in re.findall(rb'(?i)"?\$basetexture"?\s+"?([^"\s}]+)',b):
            target='materials/'+texture.decode('latin1').replace('\\','/').lower()+'.vtf'
            if target in assets: missing(G/target,assets[target][0],'retail referenced texture '+layer)
    else: missing(G/k,b,'retail referenced UI texture '+layer)
unresolved=[k for k in sorted(refs) if not (G/k).exists() and k not in ui]
(B/'manifest.json').write_text(json.dumps({'changes':records,'unresolved_literal_resources':unresolved},indent=2),encoding='utf8')
print('MANIFEST',B,'changes',len(records),'unresolved',unresolved,flush=True)

