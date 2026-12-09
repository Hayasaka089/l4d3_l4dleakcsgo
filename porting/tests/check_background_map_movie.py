"""Compile the actual menu/movie state predicates and exercise transitions."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
ui = root / 'game/client/terror/gameui'
panel = (ui / 'mod/basemodpanel.cpp').read_text(encoding='utf-8-sig')
movie = (ui / 'vgui/nb_header_footer.cpp').read_text(encoding='utf-8-sig')
interface = (ui / 'gameui_interface.cpp').read_text(encoding='utf-8-sig')

def function(source, name):
    start = source.index(name)
    start = source.index('{', start)
    depth = 1
    for end in range(start + 1, len(source)):
        depth += (source[end] == '{') - (source[end] == '}')
        if not depth:
            return source[start + 1:end]
    raise AssertionError(name)

run = function(panel, 'void CBaseModPanel::RunFrame()')
paint = function(panel, 'void CBaseModPanel::PaintBackground()')
update = function(movie, 'void CBackgroundMovie::Update()')
layout_pred = re.search(r'const bool bMenuLayout = [^;]+;', run).group()
run_pred = re.search(r'const bool bShouldDrawMovie = [^;]+;', run).group()
paint_pred = re.search(r'const bool bShouldDrawMovie = [^;]+;', paint).group()
movie_guard = update[:update.index('const char *szMovie')]
assert 'if ( bMenuLayout )' in run and 'if ( bShouldDrawMovie && BackgroundMovie() )' in run
assert paint.index('if ( !bShouldDrawMovie )') < paint.index('DrawFilledRect') < paint.index('DrawTexturedSubRect')
assert paint.index('return;') < paint.index('DrawFilledRect')
assert 'ActivateBackgroundEffects();' in paint[:paint.index('return;')]
header = function(movie, 'void CNB_Header_Footer::PaintBackground()')
assert header.index('BackgroundMovie()->Update()') < header.index('BackgroundMovie()->SetTextureMaterial()') < header.index('DrawTexturedSubRect')
clear = function(movie, 'void CBackgroundMovie::ClearCurrentMovie()')
assert 'm_pMaterial = nullptr' in clear and 'm_pStaticMaterial = nullptr' in clear
stub = r'''
#include <cassert>
struct Engine { bool ingame=false, background=false; const char* name=""; bool IsInGame(){return ingame;} bool IsLevelMainMenuBackground(){return background;} const char* GetLevelName(){return name;} } e;
Engine* engine=&e;
struct CGameUI { bool IsInLevel(); bool IsInBackgroundLevel(); } ui;
CGameUI& GameUI(){return ui;}
bool m_LevelLoading=false;
namespace BaseModUI { struct CBaseModPanel { static CBaseModPanel* GetSingletonPtr(){static CBaseModPanel p;return &p;} bool IsLevelLoading(){return m_LevelLoading;} }; }
struct Movie { int clears=0, frames=0; void ClearCurrentMovie(){++clears;} void Update(); } movie;
'''
code = stub
for name in ('IsInLevel', 'IsInBackgroundLevel'):
    code += 'bool CGameUI::'+name+'(){'+function(interface, 'bool CGameUI::'+name+'()')+'}\n'
code += 'bool layout(){'+layout_pred+'return bMenuLayout;}\n'
code += 'bool runMovie(){'+layout_pred+run_pred+'return bShouldDrawMovie;}\n'
code += 'bool paintMovie(){'+paint_pred+'return bShouldDrawMovie;}\n'
code += 'void Movie::Update(){'+movie_guard+'++frames;}\n'
code += r'''
void check(bool draw, bool layoutExpected){
 assert(runMovie()==draw);assert(paintMovie()==draw);assert(layout()==layoutExpected);
 int before=movie.frames, clears=movie.clears;movie.Update();
 assert(movie.frames-before==int(draw));assert(movie.clears-clears==int(!draw));
}
int main(){
 check(true,true); // ordinary disconnected main menu
 m_LevelLoading=true;check(false,false);
 e.ingame=true;e.background=true;e.name="maps/background01.bsp";
 m_LevelLoading=false;check(false,true); // 3D menu, layout remains alive
 e.ingame=false;check(false,true); // background flag before engine reports in-game
 e.ingame=true;e.background=false;e.name="maps/c1m1_hotel.bsp";check(false,false);
 m_LevelLoading=true;check(false,false);
 e.ingame=false;e.name="";m_LevelLoading=false;check(true,true); // resume video
}
'''
with tempfile.TemporaryDirectory() as temp:
    source = Path(temp) / 'fixture.cpp'
    source.write_text(code)
    exe = Path(temp) / 'fixture.exe'
    compiler = shutil.which('cl')
    if compiler:
        subprocess.run([compiler, '/nologo', '/EHsc', str(source), '/Fe:' + str(exe)], cwd=temp, check=True)
    else:
        compiler = shutil.which('g++') or shutil.which('clang++')
        assert compiler, 'C++ compiler unavailable'
        flags = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH'] if 'clang' in Path(compiler).name.lower() else []
        subprocess.run([compiler, '-std=c++17', *flags, str(source), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: map_background transition, no movie updates/draws, menu layout and movie restoration')
