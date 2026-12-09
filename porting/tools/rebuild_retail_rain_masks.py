"""Restore missing wetness assets from mounted retail atlases, using VTFEdit's VTFLib.

Staging only by default. --apply installs the generated masks and narrow material
extensions after the shader build is verified. Never edits original VTFs/VPKs.
"""
import argparse
import ctypes as C
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import zlib

from PIL import Image, ImageDraw, ImageFilter, ImageChops

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'
RUNTIME = ROOT / 'runtime/left4dead3'
STEAM = Path(r'C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
VTFEDIT = Path("C:/Program Files/Nem's Tools/VTFEdit")
SPECIALS = ('hunter', 'boomer', 'smoker', 'hulk', 'witch', 'charger', 'jockey', 'spitter')
SURVIVORS = ('biker', 'manager', 'namvet', 'teenangst', 'producer', 'mechanic', 'gambler', 'coach')
RELEVANT = re.compile(r'^materials/models/(?:survivors/|infected/(?:common|'+'|'.join(SPECIALS)+r')/)')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def index_vpks():
    entries = {}
    for folder in ('update', 'left4dead2_dlc3', 'left4dead2_dlc2', 'left4dead2_dlc1', 'left4dead2'):
        p = STEAM / folder / 'pak01_dir.vpk'
        if not p.is_file():
            continue
        with p.open('rb') as f:
            signature, version, length = struct.unpack('<III', f.read(12))
            assert signature == 0x55aa1234 and version in (1, 2)
            header = 28 if version == 2 else 12
            f.seek(header)
            tree = f.read(length)
        pos = 0

        def string():
            nonlocal pos
            end = tree.index(0, pos)
            value = tree[pos:end].decode('latin1')
            pos = end+1
            return value

        while (ext := string()):
            while (directory := string()):
                while (name := string()):
                    crc, preload, archive, offset, size, term = struct.unpack_from('<IHHIIH', tree, pos)
                    pos += 18
                    prefix = tree[pos:pos+preload]
                    pos += preload
                    assert term == 0xffff
                    key = (directory+'/'+name+'.'+ext).lower()
                    if ext == 'vtf' or (ext == 'vmt' and RELEVANT.match(key)):
                        entries.setdefault(key, (p, header+length, archive, offset, size, prefix, crc))
    return entries


def retail(entries, key):
    p, start, archive, offset, size, data, crc = entries[key]
    if size:
        payload = p if archive == 0x7fff else p.with_name(p.name.replace('_dir.vpk', f'_{archive:03d}.vpk'))
        with payload.open('rb') as f:
            f.seek(offset + (start if archive == 0x7fff else 0))
            data += f.read(size)
    assert zlib.crc32(data) == crc, key
    return data


def norm(name):
    return name.replace('\\', '/').lower().removesuffix('.vtf')


def resize_data(image, size):
    # Pillow premultiplies RGBA during ordinary resize. Here alpha is a fourth
    # independent material data channel, not transparency.
    return Image.merge('RGBA', tuple(c.resize(size, Image.Resampling.BOX) for c in image.split()))


def param(text, key):
    # Handles retail's "$diffuseexp 1 $phong 1" on one line.
    m = re.search(r'(?i)(?:^|\s)"?\$'+re.escape(key)+r'"?\s+(?:"([^"\r\n]+)"|([^\s{}]+))', text)
    return (m.group(1) or m.group(2)) if m else ''


class VTFEditCodec:
    def __init__(self):
        self.directory = os.add_dll_directory(str(VTFEDIT))
        self.lib = C.CDLL(str(VTFEDIT/'VTFLib.dll'))
        for name, args, result in (
            ('vlInitialize', [], C.c_ubyte), ('vlCreateImage', [C.POINTER(C.c_uint)], C.c_ubyte),
            ('vlBindImage', [C.c_uint], C.c_ubyte), ('vlImageLoadLump', [C.c_void_p,C.c_uint,C.c_ubyte], C.c_ubyte),
            ('vlImageGetData', [C.c_uint]*4, C.c_void_p),
            ('vlImageConvertToRGBA8888', [C.c_void_p,C.c_void_p,C.c_uint,C.c_uint,C.c_int], C.c_ubyte),
            ('vlImageSave', [C.c_char_p], C.c_ubyte), ('vlGetLastError', [], C.c_char_p)):
            fn = getattr(self.lib, name); fn.argtypes = args; fn.restype = result
        assert self.lib.vlInitialize()
        ident = C.c_uint(); assert self.lib.vlCreateImage(C.byref(ident)); assert self.lib.vlBindImage(ident)

    def load(self, data):
        buf = C.create_string_buffer(data)
        assert self.lib.vlImageLoadLump(buf, len(data), 0), self.lib.vlGetLastError()

    def image(self, data):
        self.load(data)
        w,h,fmt = self.lib.vlImageGetWidth(),self.lib.vlImageGetHeight(),self.lib.vlImageGetFormat()
        rgba = C.create_string_buffer(w*h*4)
        assert self.lib.vlImageConvertToRGBA8888(self.lib.vlImageGetData(0,0,0,0), rgba,w,h,fmt), self.lib.vlGetLastError()
        return Image.frombytes('RGBA',(w,h),rgba.raw)

    def save(self, image, path):
        # Supply the linear data and all mip levels, then VTFEdit's VTFLib
        # serializes and reopens the result. No lossy color compression.
        w,h = image.size; mips = [image]
        while mips[-1].size != (1,1):
            a,b = mips[-1].size
            mips.append(resize_data(mips[-1], (max(1,a//2),max(1,b//2))))
        head = bytearray(80); head[:4] = b'VTF\0'
        struct.pack_into('<IIIHHIHH',head,4,7,2,80,w,h,0x2000,1,0)
        struct.pack_into('<fI',head,48,1.0,0)  # RGBA8888, not sRGB
        head[56] = len(mips); struct.pack_into('<I',head,57,0xffffffff); struct.pack_into('<H',head,63,1)
        self.load(bytes(head)+b''.join(m.tobytes() for m in reversed(mips)))
        path.parent.mkdir(parents=True,exist_ok=True)
        assert self.lib.vlImageSave(os.fsencode(path)), (path,self.lib.vlGetLastError())
        decoded = self.image(path.read_bytes())
        assert decoded.tobytes() == image.tobytes(), ('roundtrip',path)
        assert self.lib.vlImageGetMipmapCount() == len(mips), path


# Coordinates of visible UV islands inspected in the retail atlas contact sheet.
# The existing L4D2 recipes are preserved; L4D1 and special infected use their
# own atlas islands rather than a global skin-color rule.
SKIN_RECTS = {
    'gambler_body': [(0.64,.50,1,.76)],
    'mechanic_body_color': [(.55,.46,1,1)],
    'coach_body_color': [(.655,0,1,1)],
    'producer_body_color': [(0,0,1,.18),(.82,0,1,.965)],
    'francis_color': [(.60,0,1,.57),(0,.81,.47,1)],
    'louis_color': [(.30,0,.57,.48),(.56,.27,1,.52),(.42,.84,.57,1),(.76,.83,.92,1)],
    'bill_color': [(.58,0,1,.46)],
    'zoey_color': [(.56,0,1,.39)],
    'hunter_l4d1': [(0,.59,.28,.79),(0,.82,.31,1)],
    'hunter_01': [(0,.50,1,1),(.72,.29,.86,.47)],
    'smoker': [(0,0,.55,1),(.68,.0,1,.14)],
    'smoker_l4d1': [(0,0,1,.42),(.40,.40,.81,.70)],
    'boomer': [(0,0,1,.40),(0,.54,.52,.75)],
    'boomer_color': [(0,0,1,.44),(0,.48,.64,.73)],
    'boomette_color': [(0,0,1,.37),(0,.34,1,.57),(0,.69,1,1)],
    'charger_diffuse': [(0,0,.70,.52),(.55,.47,.83,1)],
    'jockey_body_color': [(0,0,.21,1),(.79,0,1,1),(.25,.42,.75,.85),(.22,0,.78,.39)],
    'spitter_color': [(0,.40,1,1),(.39,.24,1,.74)],
}
LEATHER_RECTS = {
    'gambler_body': [(.29,.15,.49,.40),(0,.965,1,1)],
    'mechanic_body_color': [(.76,.32,1,.47)],
    'coach_body_color': [(.43,.63,.79,1)],
    'producer_body_color': [(.58,.55,.82,1),(0,.965,1,1)],
    'francis_color': [(0,.03,.59,.58),(0,.59,.38,.79)],
    'bill_color': [(.66,.72,1,1)],
    'louis_color': [(.31,.82,.42,.99),(.91,.83,1,1)],
    'zoey_color': [(0,.96,.5,1)],
}
CLOTH_RECTS = {
    'tank_color': [(.36,0,1,.23)],
    'hulk_l4d1': [(.28,0,1,.24)],
    'hulk_traincar_01': [(.36,0,1,.23)],
    'witch': [(0,.31,.53,.56),(.42,.47,.62,.64)],
}


def in_rects(x,y,rects):
    return any(a <= x <= c and b <= y <= d for a,b,c,d in rects)


def create_masks(base, image, normal, packed, common):
    size = 256 if common else 512
    color = resize_data(image,(size,size))
    if normal is not None:
        normal = resize_data(normal,(size,size))
    name = Path(base).name
    skin_only = ('head' in name or 'tongue' in name or 'exploded' in name or 'tank_color' in name or name.startswith('hulk_') or name == 'witch')
    if 'hair' in name or 'dress' in name or 'veil' in name:
        skin_only = False
    lum = color.getchannel('A') if packed else color.convert('L')
    smooth = lum.filter(ImageFilter.GaussianBlur(4 if common else 5))
    lp = list(lum.getdata()); sp = list(smooth.getdata()); cp = list(color.getdata())
    np = list(normal.getdata()) if normal else None
    response, classes = [], []
    for i,(r,g,b,a) in enumerate(cp):
        x,y = (i%size+.5)/size,(i//size+.5)/size
        if packed:
            # Retail InfectedSurface decodes signed skin/clothing from full-res B.
            s,c = max(0,2*b-255),max(0,255-2*b)
            cls = (s,c,0,0) if s+c else (0,255,0,0)
        else:
            warm = r-g > 6 and g-b > 3
            # For inspected mixed atlases, constrain warm pixels to anatomy islands.
            skin = skin_only or (in_rects(x,y,SKIN_RECTS.get(name,())) and (warm or 'infected/' in base))
            if in_rects(x,y,CLOTH_RECTS.get(name,())):
                skin = False
            if common and not skin_only:
                skin = warm and (r-b > 24) and 'lower' not in name
            leather = in_rects(x,y,LEATHER_RECTS.get(name,())) and not skin
            cls = (255,0,0,0) if skin else (0,0,255,0) if leather else (0,255,0,0)
        classes.append(cls)
        weave = max(-.2,min(.2,(sp[i]-lp[i])/127.5))
        relief = 0.0
        if np:
            nx,ny = np[i][:2]; relief = min(1,((nx/127.5-1)**2+(ny/127.5-1)**2)**.5)
        absorption = max(.70,min(1,.90+weave+relief*.08))
        film = max(.25,min(.90,.45+relief*.4+weave))
        # Retain original normal relief; a low mask avoids flattening skin pores.
        flatten = .16 if cls[1] > cls[0] else .05
        response.append((round(absorption*255),round(film*255),round(flatten*255),255))
    masks=[]
    for pixels in (response,classes):
        out=Image.new('RGBA',(size,size));out.putdata(pixels);masks.append(out)
    return masks


def proxy_variables():
    result = ['    "$wetness" "1"','    "$wetdrytime" "30"','    "$wetheight" "0"',
              '    "$wetrainrate" "0.2"','    "$wetstate" "[0 0 0 0]"',
              '    "$wetbands0" "[0 0 0 0]"','    "$wetbands1" "[0 0 0 0]"',
              '    "$wetbonecount" "0"']
    # Existing CharacterWetness expects its full proxy variable contract. The
    # Phong/Infected paths consume the retained height bands without VS changes.
    result += [f'    "$wetbone{i}" "[0 0 0 0]"' for i in range(32)]
    return '\n'.join(result)+'\n'


def add_proxy(text, fields):
    if re.search(r'(?i)\bCharacterWetness\b',text):
        return text
    pos = text.index('{')+1
    text = text[:pos]+'\n'+fields+text[pos:]
    match = re.search(r'(?i)\bProxies\b["\s]*\{',text)
    if match:
        return text[:match.end()]+'\n    CharacterWetness\n    {\n    }\n'+text[match.end():]
    pos=text.rfind('}')
    return text[:pos]+'\n    Proxies\n    {\n        CharacterWetness {}\n    }\n'+text[pos:]


def add_refs(text, base):
    refs = f'    "$wetmask" "{base}_water_mask"\n    "$wetmaterialmask" "{base}_water_material_mask"\n'
    if param(text,'wetmask'):
        assert norm(param(text,'wetmask'))==base+'_water_mask', 'Unexpected existing wet mask'
        return text
    if re.match(r'(?is)^\s*"?patch\b',text):
        m = re.search(r'(?i)\binsert\b["\s]*\{',text)
        if m: return text[:m.end()]+'\n'+refs+text[m.end():]
        pos=text.rfind('}')
        return text[:pos]+'\n    insert\n    {\n'+refs+'    }\n'+text[pos:]
    return add_proxy(text,proxy_variables()+refs)


def build(stage):
    entries = index_vpks(); material_data={}
    for key in entries:
        if key.endswith('.vmt'):
            # Preserve any current intentional local parameters, not stale recovery copies.
            local=GAME/key
            data=local.read_bytes() if local.is_file() else retail(entries,key)
            material_data[key]=data.decode('latin1').replace('\r\n','\n')
    def info(key, stack=()):
        if key in stack or key not in material_data: return ('', '', '', '', '')
        t=material_data[key]; shader=t.strip().splitlines()[0].strip('" ').lower()
        # Some VMTs start with comments; use the first token before the root brace.
        shader=re.sub(r'//[^\n]*','',t[:t.index('{')]).strip().strip('"').lower() if '{' in t else shader
        parent=re.search(r'(?i)\binclude\s+"([^"\n]+)"',t)
        inherited=info(norm(parent.group(1)),stack+(key,)) if shader=='patch' and parent else ('','','','','')
        return (inherited[0] if shader=='patch' else shader,
                norm(param(t,'basetexture')) or inherited[1],norm(param(t,'bumpmap')) or inherited[2],
                param(t,'phong') or inherited[3],param(t,'disablevariation') or inherited[4])

    wanted={}; overrides={}; omitted=[]; packed_count=0
    for key,t in material_data.items():
        shader,base,normal,phong,disable=info(key)
        common='/infected/common/' in key
        if not base or 'materials/'+base+'.vtf' not in entries: continue
        if common:
            # Wound/gib/utility shaders are not character surfaces.
            if shader!='infected' or '/body_wounds/' in key: continue
        elif shader!='vertexlitgeneric' or phong!='1':
            if shader=='vertexlitgeneric': omitted.append(key)
            continue
        if not common and any(param(t,p) for p in ('compress','wrinkle','stretch','normalcompress','normalwrinkle','normalstretch')) and (param(t,'envmap') or param(t,'selfillum')=='1'):
            omitted.append(key);continue
        packed=common and disable!='1'
        previous=wanted.setdefault(base,(normal,packed,common))
        assert previous[1:]==(packed,common),('conflicting atlas classification',base,previous)
        if not common:
            overrides[key]=add_refs(t,base)
    # Bile patch variants inherit wetness/proxy state from this retail template.
    shared='materials/models/survivors/survivors_it_shared.vmt'
    if shared in material_data: overrides[shared]=add_proxy(material_data[shared],proxy_variables())
    # Enable the same state on Infected root templates. Their patch descendants
    # retain all original wound, palette and variation parameters. The shader
    # resolves the mask path from the effective base texture, not from a model name.
    for key,t in material_data.items():
        if '/infected/common/' not in key or '/body_wounds/' in key:continue
        if re.match(r'(?is)^\s*"?infected\b',t) and not param(t,'rttshadowbuild')=='1':
            overrides[key]=add_proxy(t,proxy_variables())
    codec=VTFEditCodec(); report=[]
    for i,(base,(normal,packed,common)) in enumerate(sorted(wanted.items())):
        source='materials/'+base+'.vtf'; raw=retail(entries,source)
        # A local override would mean our UV source is not the active texture.
        for target in (GAME,RUNTIME):
            local=target/source
            if local.exists(): assert sha(local.read_bytes())==sha(raw), ('non-retail base texture',local)
        im=codec.image(raw)
        nkey='materials/'+normal+'.vtf'; normalim=codec.image(retail(entries,nkey)) if normal and nkey in entries else None
        masks=create_masks(base,im,normalim,packed,common)
        outputs=[]
        for suffix,mask in zip(('_water_mask','_water_material_mask'),masks):
            path=stage/('materials/'+base+suffix+'.vtf'); codec.save(mask,path)
            outputs.append({'path':path.relative_to(stage).as_posix(),'sha256':sha(path.read_bytes()),'size':mask.size})
        report.append({'base':base,'source':str(entries[source][0]),'source_sha256':sha(raw),
                       'packed':packed,'common':common,'masks':outputs})
        if packed: packed_count+=1
        if (i+1)%25==0: print('VTFLib encoded and verified',i+1,'/',len(wanted),flush=True)
    for key,t in overrides.items():
        path=stage/key;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(t.replace('\n','\r\n').encode('latin1'))
    codec.lib.vlShutdown()
    manifest={'atlases':report,'materials':{k:sha((stage/k).read_bytes()) for k in overrides},'omitted_non_phong_or_wrinkle':omitted,
              'packed':packed_count,'original_textures_modified':0,'codec':'VTFEdit VTFLib'}
    (stage/'manifest.json').write_text(json.dumps(manifest,indent=2))
    print('PASS',len(report),'atlases',len(report)*2,'VTF masks',len(overrides),'VMT extensions',packed_count,'packed',flush=True)


def deploy(stage):
    manifest=json.loads((stage/'manifest.json').read_text());files=dict(manifest['materials'])
    for row in manifest['atlases']:
        for m in row['masks']:files[m['path']]=m['sha256']
    backup=ROOT/'porting'/('retail_rain_masks_deploy_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'));backup.mkdir()
    plan=[]
    for target in (RUNTIME,GAME):
        for rel,new in files.items():
            assert sha((stage/rel).read_bytes())==new
            dest=target/rel; saved=backup/('runtime' if target==RUNTIME else 'game')/rel
            old=sha(dest.read_bytes()) if dest.exists() else None
            if old:
                saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,saved);assert sha(saved.read_bytes())==old
            plan.append({'dest':str(dest),'source':str(stage/rel),'backup':str(saved),'old':old,'new':new})
    (backup/'manifest.json').write_text(json.dumps(plan,indent=2));done=[]
    try:
        for x in plan:
            dest=Path(x['dest']);assert (sha(dest.read_bytes()) if dest.exists() else None)==x['old']
            dest.parent.mkdir(parents=True,exist_ok=True);temp=dest.with_name(dest.name+'.rain.tmp');assert not temp.exists()
            shutil.copy2(x['source'],temp);os.replace(temp,dest);done.append(x);assert sha(dest.read_bytes())==x['new']
    except Exception:
        for x in reversed(done):
            dest=Path(x['dest'])
            if x['old']:shutil.copy2(x['backup'],dest)
            else:dest.unlink()
        raise
    print('PASS deployed',len(plan),'files, backup:',backup,flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--stage',type=Path,required=True);parser.add_argument('--apply',action='store_true');args=parser.parse_args()
    if args.apply:deploy(args.stage)
    else:
        args.stage.mkdir(parents=True,exist_ok=False);build(args.stage)
