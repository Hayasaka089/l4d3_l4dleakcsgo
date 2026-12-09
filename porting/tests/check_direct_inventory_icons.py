"""Exercise the real direct-sprite setter and draw path without a VGUI window."""
from pathlib import Path
import subprocess, tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/client/game_controls/IconPanel.cpp').read_bytes().decode('latin1')
def extract(signature):
    a=s.index(signature); opening=s.index('{',a); b=opening+1; depth=1
    while depth:
        depth+=(s[b]=='{')-(s[b]=='}'); b+=1
    return s[a:b]
prefix=r'''
#include <cassert>
#include <cstring>
#include <cstdio>
#include <algorithm>
#define TERROR 1
#define MIN(a,b) std::min(a,b)
#define MAX(a,b) std::max(a,b)
struct Color {};
struct Base { void Paint() {} };
struct CHudTexture {
 int width,height,calls=0,x=0,y=0,w=0,h=0;
 int Width(){return width;} int Height(){return height;}
 void DrawSelf(int a,int b,int c,int d,Color) {++calls;x=a;y=b;w=c;h=d;}
 void DrawSelf(int a,int b,Color c) {DrawSelf(a,b,width,height,c);}
};
struct CIconPanel : Base {
 using BaseClass=Base;
 CHudTexture* m_icon=nullptr;
 char m_szIcon[128]="old_named_icon";
 bool m_bScaleImage=true;
 Color m_IconColor;
 int width=20,height=12;
 void GetBounds(int&x,int&y,int&w,int&h){x=y=0;w=width;h=height;}
 void SetIconTexture(CHudTexture*);
 void Paint();
};
'''
checks=r'''
int main(){
 CIconPanel panel;
 CHudTexture sprite{32,64};
 panel.SetIconTexture(&sprite);
 assert(panel.m_szIcon[0]==0 && panel.m_icon==&sprite);
 panel.Paint();
 assert(sprite.calls==1 && sprite.w==6 && sprite.h==12 && sprite.x==7 && sprite.y==0);
 CHudTexture wide{64,16};
 panel.SetIconTexture(&wide);panel.Paint();
 assert(wide.calls==1 && wide.w==20 && wide.h==5 && wide.x==0 && wide.y==3);
 panel.SetIconTexture(nullptr);panel.Paint();
 assert(wide.calls==1 && sprite.calls==1);
 panel.SetIconTexture(&sprite);panel.m_bScaleImage=false;panel.Paint();
 assert(sprite.calls==2 && sprite.w==32 && sprite.h==64);
 puts("Direct inventory icons: pointer binding, replacement, removal and aspect ratio passed");
}
'''
with tempfile.TemporaryDirectory(prefix='inventory_icons_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+extract('void CIconPanel::SetIconTexture(')+extract('void CIconPanel::Paint(')+checks)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
 command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
