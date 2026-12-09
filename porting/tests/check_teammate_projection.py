"""Compile the real projection math and health fractions with varied HUD templates."""
from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/client/terror/hud/healthpanel.cpp').read_text(encoding='latin1')
a=s.index('void CHealthPanel::SetHealth(');opening=s.index('{',a);b=opening+1;depth=1
while depth:
 depth+=(s[b]=='{')-(s[b]=='}');b+=1
prefix=r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include "teammate_hud_projection.h"
#define MAX(a,b) std::max(a,b)
#define clamp(v,a,b) std::clamp(v,a,b)
struct CHealthPanel {
 bool m_bIsInfected=false,m_bDead=false;
 float m_flHealthFraction=0,m_flTempHealthFraction=0;
 int m_iCurrentHealthState=0;
 void SelectMaterialForHealthState(){} void Repaint(){}
 void SetHealth(int,int,int,bool=false,bool=false,bool=false);
};
'''
checks=r'''
int main(){
 using namespace TeammateHudProjection;
 int cases=0;
 for(int mod=0;mod<4;++mod) for(int count=1;count<=7;++count)
 for(int available: {320,640,960,1280,1920,2560}) {
   Bounds cards[7];
   for(int i=0;i<7;++i)cards[i]={i%3*(140+mod*11),mod*3,140+mod*37+(i%3)*4,80+mod*12};
   Bounds original[7];memcpy(original,cards,sizeof(cards));
   auto row=FitRow(cards,count,mod*3,available);
   assert(row.scale>0 && row.scale<=1 && row.width*row.scale<=available+0.01f);
   assert(!memcmp(cards,original,sizeof(cards)));
   float x=0;
   for(int i=0;i<count;++i){
     float source=cards[i].x+127, target=x+43;
     float translation=Translation(source,target,row.scale);
     assert(fabs(source*row.scale+translation-target)<0.001f);
     assert(fabs((source+93)*row.scale+translation-(target+93*row.scale))<0.001f);
     CHealthPanel health;
     int hp=10+i*13;
     health.SetHealth(hp,25,100);
     assert(fabs(health.m_flHealthFraction-hp/100.0f)<0.001f);
     assert(fabs(health.m_flTempHealthFraction-0.25f)<0.001f);
     health.SetHealth(0,150,300,true,false);
     assert(health.m_flHealthFraction==0 && health.m_flTempHealthFraction==0.5f);
     health.SetHealth(0,0,100,false,true);
     assert(health.m_flHealthFraction==0 && health.m_flTempHealthFraction==0 && health.m_bDead);
     x+=(cards[i].width+mod*3)*row.scale;
   }
   ++cases;
 }
 Bounds native[7], visible[7];
 for(int i=0;i<7;++i){native[i]={0,0,150,150};visible[i]=VisibleBounds(native[i],73);}
 auto clipped=FitRow(visible,7,-12,700);
 assert(clipped.top==0 && clipped.bottom==73 && clipped.width==978);
 assert(fabs(clipped.width*clipped.scale-700)<0.001f);
 for(int i=0;i<7;++i)assert(native[i].height==150 && visible[i].height==73);
 auto negative=VisibleBounds({0,-5,150,100},73);
 assert(negative.y==0 && negative.height==73);
 assert(FitRow(nullptr,0,0,0).scale==1.0f);
 puts("168 mod/count/viewport cases passed: uniform projection, unchanged templates and live/temp/incap/dead health");
}
'''
with tempfile.TemporaryDirectory(prefix='hud_projection_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s[a:b]+checks)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
 command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 /I"{ROOT / "common"}" test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
