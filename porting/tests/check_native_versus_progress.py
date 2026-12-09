"""Exercise the actual four-lane Versus renderer with replicated team snapshots."""
from pathlib import Path
import subprocess,tempfile
import pefile
ROOT=Path(__file__).resolve().parents[2]
retail=Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\left4dead2\bin')
client=pefile.PE(str(retail/'client.dll')); server=pefile.PE(str(retail/'server.dll'))
for image,address,hexbytes in [(client,0x102ecc39,'e87204f9ff'),
                               (client,0x102ecc69,'e84204f9ff'),
                               (client,0x102ecce1,'e8fa03f9ff'),
                               (client,0x102eccea,'83f8ff'),
                               (server,0x102e0064,'c7843708040000ffffffff')]:
    expected=bytes.fromhex(hexbytes)
    assert image.get_data(address-image.OPTIONAL_HEADER.ImageBase,len(expected))==expected
rules_source=(ROOT/'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='latin1')
assert 'm_iVersusSurvivorDeathDistance.Set( i, -1 );' in rules_source
s=(ROOT/'game/client/terror/hud/VersusHud.cpp').read_text(encoding='latin1')
a=s.index('void CVersusModeLevelProgressBar::Paint()');o=s.index('{',a);b=o+1;depth=1
while depth:
 depth+=(s[b]=='{')-(s[b]=='}');b+=1
prefix=r'''
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
#define MAX(a,b) std::max(a,b)
#define MIN(a,b) std::min(a,b)
#define clamp(x,a,b) std::clamp(x,a,b)
struct Color {Color(int,int,int,int){}};
struct Rect {int x,y,right,bottom;};
struct Scheme {Color GetColor(const char*,Color fallback){return fallback;}} schemeInstance;
namespace vgui {
 struct Surface {std::vector<Rect> fills,skulls;int created=0,bound=0;void DrawSetColor(Color){} void DrawSetColor(int,int,int,int){}
 void DrawFilledRect(int x,int y,int r,int b){fills.push_back({x,y,r,b});}
 int CreateNewTextureID(){return ++created;}void DrawSetTextureFile(int,const char*,bool,bool){}void DrawSetTexture(int id){bound=id;}
 void DrawTexturedRect(int x,int y,int r,int b){if(bound==2)fills.push_back({x,y,r,b});else skulls.push_back({x,y,r,b});}
 void DrawTexturedSubRect(int x,int y,int r,int b,float,float,float,float){fills.push_back({x,y,r,b});}} surfaceInstance;
 Surface* surface(){return &surfaceInstance;}
 struct Schemes {Scheme* GetIScheme(int){return &schemeInstance;} int GetProportionalScaledValueEx(int,int v){return v;}} schemes;
 Schemes* scheme(){return &schemes;}
}
struct CHudTexture {void DrawSelf(int x,int y,int w,int h,Color)const{vgui::surfaceInstance.skulls.push_back({x,y,x+w,y+h});}} skullIcon;
struct Icons {const CHudTexture* GetIcon(const char*){return &skullIcon;}} icons;
Icons& HudIcons(){return icons;}
struct Local {bool IsSurvivor(){return true;}int GetSurvivorCharacter(){return 0;}} local;
Local* GetLocalTerrorPlayer(){return &local;}
struct Rules {bool flipped=false;int maximum=400;int m_iVersusDistancePerSurvivor[8]={50,100,25,0,100,0,0,0};
 int m_iVersusSurvivorDeathDistance[8]={-1,-1,-1,-1,-1,-1,-1,-1};
 bool AreTeamsFlipped(){return flipped;}int GetVersusMaxCompletionScore(){return maximum;}int GetVersusTeamFor(Local*){return 0;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct CVersusModeLevelProgressBar {int m_team=0,m_barX=10,m_barY=8,m_barWidth=158,m_barHeight=4,m_gap=3,m_skullSize=14,m_skullY=-5,m_skullTexture=-1,m_fillTexture=-1,m_backgroundTexture=-1;float m_fraction=1;
 bool m_hasPlayed=true,m_animated=false;
 char m_barColor[64]="VersusBrown",m_localColor[64]="VersusSelected",m_backgroundColor[64]="VersusDarkGrey";
 int GetScheme(){return 0;}int GetWide(){return 173;} void Paint();};
'''
checks=r'''
int main(){
 CVersusModeLevelProgressBar panel;
 panel.Paint();auto& surface=vgui::surfaceInstance;
 assert(surface.fills.size()==8 && surface.skulls.empty());
 int widths[]={79,158,39,2};
 for(int i=0;i<4;++i){auto fill=surface.fills[2*i+1];assert(fill.right-fill.x==widths[i]);assert(fill.y==8+i*7);}
 surface.fills.clear();panel.m_fraction=0.5f;panel.m_animated=true;panel.Paint();
 // Shared native reveal frontier: 50/100/25/0 at 50% -> 50/50/25/0.
 assert(surface.fills[1].right-surface.fills[1].x==79);
 assert(surface.fills[3].right-surface.fills[3].x==79);
 assert(surface.fills[5].right-surface.fills[5].x==39);
 rules.m_iVersusSurvivorDeathDistance[0]=40;surface.skulls.clear();surface.fills.clear();panel.Paint();assert(surface.skulls.size()==1);
 assert(surface.fills[1].right-surface.fills[1].x==63);
 panel.m_fraction=.25f;surface.skulls.clear();surface.fills.clear();panel.Paint();assert(surface.skulls.empty());
 assert(surface.fills[1].right-surface.fills[1].x==39);
 rules.m_iVersusSurvivorDeathDistance[1]=100;panel.m_fraction=1;surface.skulls.clear();panel.Paint();
 assert(surface.skulls.size()==2 && surface.created==0);
 for(auto skull:surface.skulls)assert(skull.x>=0 && skull.right<=173);
 panel.m_team=-1;rules.flipped=true;surface.fills.clear();surface.skulls.clear();panel.Paint();
 assert(surface.fills[1].right-surface.fills[1].x==158 && surface.skulls.empty());
 panel.m_hasPlayed=false;surface.fills.clear();panel.Paint();
 assert(surface.fills.size()==8 && surface.skulls.empty());
 for(int i=0;i<4;++i)assert(surface.fills[i*2+1].right-surface.fills[i*2+1].x==2);
 puts("Versus HUD passed: four lanes, individual distances, score animation, skulls, clipping and team swap");
}
'''
with tempfile.TemporaryDirectory(prefix='versus_hud_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s[a:b]+checks)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
 command=work/'check.cmd';command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
