"""Retail Win32 102ed790: all bar rectangles precede skulls; proportional_int fields scale separately."""
from pathlib import Path
import subprocess, tempfile, sys, re
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'porting/tools'))
from audit_l4d2_script_corpus import read_pack
steam=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
key='resource/ui/versusmodescoreboard_survivor.res'
assets={}
for layer in ('left4dead2','left4dead2_dlc1','left4dead2_dlc2','left4dead2_dlc3','update'):
    assets.update(read_pack(steam/layer/'pak01_dir.vpk',lambda k:k==key))
resource=assets[key].decode('latin1')
for k,v in {'bar_x':10,'bar_y':8,'bar_w':158,'bar_h':4,'bar_gap':3,'skull_size':14,'skull_y':-5}.items():
    assert re.search(r'"'+k+r'"\s*"'+str(v)+r'"',resource)
# Reuse the established mock renderer and extract the current production Paint.
fixture=(ROOT/'porting/tests/check_native_versus_progress.py').read_text()
prefix=fixture.split("prefix=r'''",1)[1].split("'''",1)[0]
prefix=prefix.replace('std::vector<Rect> fills,skulls;', 'std::vector<Rect> fills,skulls; std::vector<char> order;')
prefix=prefix.replace('fills.push_back({x,y,r,b});}',"fills.push_back({x,y,r,b});order.push_back('B');}",1)
prefix=prefix.replace('vgui::surfaceInstance.skulls.push_back({x,y,x+w,y+h});',"vgui::surfaceInstance.skulls.push_back({x,y,x+w,y+h});vgui::surfaceInstance.order.push_back('S');")
prefix=prefix.replace('return v;','return (int)(v*1.25f);')
s=(ROOT/'game/client/terror/hud/VersusHud.cpp').read_text()
a=s.index('void CVersusModeLevelProgressBar::Paint()'); b=s.index('DECLARE_BUILD_FACTORY',a)
checks=r'''
int main(){
 CVersusModeLevelProgressBar p;
 rules.m_iVersusSurvivorDeathDistance[0]=40;
 rules.m_iVersusSurvivorDeathDistance[1]=80;
 p.Paint();auto &surface=vgui::surfaceInstance;
 assert(surface.order.size()==10);
 for(int i=0;i<8;++i)assert(surface.order[i]=='B');
 assert(surface.order[8]=='S'&&surface.order[9]=='S');
 // Independently scaled 8,4,3 => firstY 10, height 5, gap 3.
 for(int i=0;i<4;++i)assert(surface.fills[i*2].y==10+i*8);
 assert(surface.skulls[0].y==4&&surface.skulls[1].y==12);
 surface.order.clear();p.m_hasPlayed=false;p.Paint();
 assert(surface.order.size()==8);
 for(char op:surface.order)assert(op=='B');
}
'''
with tempfile.TemporaryDirectory() as t:
    work=Path(t);(work/'test.cpp').write_text(prefix+s[a:b]+checks)
    setup=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat')
    command=work/'check.cmd';command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
print('PASS: retail resource geometry, two-pass Paint order, fractional scale, unplayed lanes')
