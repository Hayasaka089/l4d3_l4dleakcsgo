"""Execute the actual score category renderer against retail control defaults."""
from pathlib import Path
import re, sys, subprocess, tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack
steam = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
key = 'resource/ui/versusmodescoreboard_survivor.res'
assets = {}
for layer in ('left4dead2','left4dead2_dlc1','left4dead2_dlc2','left4dead2_dlc3','update'):
    found = read_pack(steam/layer/'pak01_dir.vpk', lambda k: k == key)
    if found:
        print('Retail resource layer:', layer)
        assets.update(found)
res = assets[key].decode('latin1')
for category in ('SurvivalBonus','DefibPenalty'):
    for suffix, prop in (('', 'enabled'), ('_Score', 'visible')):
        block = re.search(r'"Category_'+category+suffix+r'"\s*\{([^}]+)\}',res).group(1)
        assert re.search(r'"'+prop+r'"\s*"0"',block)
source = (ROOT/'game/client/terror/hud/VersusHud.cpp').read_text()
a = source.index('static void UpdateVersusScoreCategory(')
b = source.index('\nvoid CVersusModeScoreboard::UpdateScores()',a)
program = r'''
#include <cassert>
#include <cstdio>
#include <string>
#include <cstring>
#define Q_snprintf snprintf
namespace vgui { struct Panel {
 bool enabled=false,visible=false; std::string text; Panel *category=nullptr,*score=nullptr;
 Panel *FindChildByName(const char *name){return strstr(name,"_Score")?score:category;}
 void SetEnabled(bool v){enabled=v;} void SetVisible(bool v){visible=v;}
}; }
void SetHudText(vgui::Panel *p,const char *name,const char *text){p->FindChildByName(name)->text=text;}
''' + source[a:b] + r'''
int main(){
 vgui::Panel root,category,score; root.category=&category;root.score=&score;
 auto update=[&](bool show,int count,int unit){UpdateVersusScoreCategory(&root,"Category_SurvivalBonus","Category_SurvivalBonus_Score",show,count,unit);};
 update(false,0,25);assert(!category.enabled&&!score.visible&&score.text.empty());
 update(true,0,25);assert(category.enabled&&score.visible&&score.text.empty());
 update(true,3,25);assert(score.text=="3x25");
 update(true,4,25);assert(score.text=="4x25");
 update(false,4,25);assert(!category.enabled&&!score.visible&&score.text.empty());
 update(true,2,50);assert(category.enabled&&score.visible&&score.text=="2x50");
}
'''
assert 'played && ( !animated || AnimationStage >= 5 )' in source
assert 'played && ( !animated || AnimationStage >= 7 )' in source
with tempfile.TemporaryDirectory() as t:
    cpp=Path(t)/'test.cpp'; exe=Path(t)/'test.exe'; cpp.write_text(program)
    setup=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat')
    command=Path(t)/'build.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\n')
    subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=t,check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: retail score control defaults and executable category reveal/count/reset')
