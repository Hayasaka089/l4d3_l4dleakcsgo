"""Compare both production tip tables against installed retail mod_textures."""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'porting/tools'))
from audit_l4d2_script_corpus import read_pack
src=(ROOT/'game/client/terror/hud/TransitionStats.cpp').read_text()
steam=Path('C:/Program Files (x86)/Steam/steamapps/common')
classic=(steam/'left 4 dead/left4dead/scripts/mod_textures.txt').read_text(encoding='latin1')
modern={}
for layer in ('left4dead2','left4dead2_dlc1','left4dead2_dlc2','left4dead2_dlc3','update'):
    modern.update(read_pack(steam/'Left 4 Dead 2'/layer/'pak01_dir.vpk',lambda n:n=='scripts/mod_textures.txt'))

def table(text):
    result={}
    for name,body in re.findall(r'"(tip_[^"]+|clock_1)"\s*\{([^}]+)\}',text):
        result[name]=tuple(int(re.search(r'"'+key+r'"\s*"(\d+)"',body)[1]) for key in ('x','y','width','height'))
    return result
for prefix,retail in [('ClassicTip',table(classic)),('SequelTip',table(modern['scripts/mod_textures.txt'].decode('latin1')))]:
    rows=re.findall(r'\{\s*"'+prefix+r'(\w+)",\s*(\d+),\s*(\d+)(?:,\s*(\d+))?\s*\}',src)
    assert len(rows)==9,(prefix,rows)
    for name,x,y,size in rows:
        size=int(size or 128)
        assert (int(x),int(y),size,size)==retail['tip_'+name.lower()],(prefix,name)
    print('PASS',prefix,'9 retail atlas rectangles')
assert table(classic)['clock_1']==(0,0,64,64)
print('PASS original classic clock rectangle')
