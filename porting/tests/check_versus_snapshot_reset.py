from pathlib import Path
import re, sys, subprocess, tempfile
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack
steam = Path(sys.argv[1]) if len(sys.argv)>1 else Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
paths = {'resource/ui/versusmodescoreboard.res','resource/ui/versusmodescoreboard_survivor.res','resource/ui/versusmodescoreboard_tiebreak.res'}
assets = {}
for layer in ('left4dead2','left4dead2_dlc1','left4dead2_dlc2','left4dead2_dlc3','update'):
    assets.update(read_pack(steam/layer/'pak01_dir.vpk',lambda k:k in paths))
assert paths <= assets.keys()
for path,controls in [('resource/ui/versusmodescoreboard.res',{'TieBreakerPanel':'EditablePanel','CampaignScore_Yours_Score':'Label','CampaignScore_Enemy_Score':'Label'}),('resource/ui/versusmodescoreboard_survivor.res',{'Category_Chapter_Score':'Label','CompletionProgressBar':'CVersusModeLevelProgressBar'}),('resource/ui/versusmodescoreboard_tiebreak.res',{'YourTeamBonus':'Label','EnemyTeamBonus':'Label'})]:
    for name,kind in controls.items():
        assert re.search(r'"'+name+r'"\s*\{\s*"ControlName"\s*"'+kind+r'"',assets[path].decode('latin1'),re.I),(path,name)
source=(ROOT/'game/client/terror/hud/VersusHud.cpp').read_text()
def method(name):
    i=source.index('void '+name+'('); j=source.index('{',i); k=j+1; depth=1
    while depth:
        depth+=(source[k]=='{')-(source[k]=='}'); k+=1
    return source[i:k]
program=r'''
#include <assert.h>
#include <stddef.h>
#include <string.h>
struct KeyValues { int values[5]; int GetInt(const char* key){const char* keys[]={"t1","t2","c1","c2","tiebreak"}; for(int i=0;i<5;++i)if(!strcmp(key,keys[i]))return values[i];return 0;} };
struct Panel {bool visible=true; void SetVisible(bool v){visible=v;}};
struct CVersusModeScoreboard {int TeamScore[2]{},ChapterScore[2]{}; bool HasScoreData=false,HasTieBreak=false,SecondHalf=false; int AnimationStage=0,AnimatedTeam=0,LastCountedScore=0; float StageEndTime=0,CounterStartTime=0,NextScoreSoundTime=0; Panel panel; Panel* TieBreaker=&panel;
void ClearScoreData(); void ResetScoreAnimation(); void SetData(KeyValues*); void StartScoreAnimation(){ResetScoreAnimation();AnimationStage=1;SecondHalf=true;}
int score(int i,int replicated){return HasScoreData?TeamScore[i]:replicated;}
};
'''+ '\n'.join(method('CVersusModeScoreboard::'+n) for n in ('ClearScoreData','ResetScoreAnimation','SetData'))+r'''
int main(){CVersusModeScoreboard s; KeyValues kv{{900,800,300,200,1}};
s.SetData(&kv); assert(s.HasScoreData && s.HasTieBreak && s.score(0,5)==900 && s.ChapterScore[1]==200); kv.values[0]=100; assert(s.score(0,5)==900);
s.SetData(NULL); assert(!s.HasScoreData && !s.HasTieBreak && s.score(0,555)==555 && s.ChapterScore[1]==0);
s.SetData(&kv); s.panel.visible=true; s.AnimationStage=10; s.ClearScoreData(); assert(!s.HasScoreData && !s.HasTieBreak && !s.SecondHalf && !s.panel.visible && s.AnimationStage==0 && s.TeamScore[0]==0 && s.TeamScore[1]==0 && s.ChapterScore[0]==0 && s.ChapterScore[1]==0 && s.score(1,222)==222);
KeyValues zero{{0,0,0,0,0}};s.SetData(&zero);assert(s.HasScoreData && s.score(0,555)==0);
}
'''
assert 'Scoreboard->ClearScoreData();' in method('CFullscreenVersusModeScoreboard::Reset')
with tempfile.TemporaryDirectory() as t:
    cpp=Path(t)/'test.cpp';exe=Path(t)/'test.exe';cpp.write_text(program,encoding='utf-8')
    subprocess.run(['clang++','-std=c++17',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: retail Versus controls and extracted snapshot methods: copy, null fallback, reset, valid zero score')
