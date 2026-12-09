"""Compile the real generic frame painter against a recording VGUI surface."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
source = (root / 'game/client/terror/gameui/mod/basemodframe.cpp').read_text(encoding='utf-8-sig')
scheme = (root.parent / 'game/left4dead3/resource/l4d360uischeme.res').read_text(encoding='utf-8-sig')

def value(key):
    return re.search(r'(?m)^\s*"?' + re.escape(key) + r'"?\s+"([^"\r\n]+)"', scheme).group(1)

assert value('Border.Selection') == 'DullWhite'
assert value('Frame.BgColor') == 'DarkGray'
assert value('DullWhite') == '142 142 142 255'
assert value('DarkGray') == '32 32 32 255'
assert value('FrameTitleBar.TextColor') == 'White'
assert value('White') == '231 231 231 255'
assert 'GetColor( "Frame.SmearColor", Color( 0, 0, 0, 225 ) )' in source
paint = source.split('void CBaseModFrame::DrawGenericBackground()', 1)[1].split('#define VERTICAL_GAP', 1)[0]
stub = r'''
#include <cassert>
#include <cstring>
struct Color { int v[4]; Color(int r,int g,int b,int a):v{r,g,b,a}{} int r()const{return v[0];} int g()const{return v[1];} int b()const{return v[2];} int a()const{return v[3];} };
struct IScheme { Color border{142,142,142,255}, fill{32,32,32,255}; bool useFallback=false; Color GetColor(const char* key,Color fallback){if(useFallback)return fallback; if(!strcmp(key,"Border.Selection"))return border;assert(!strcmp(key,"Frame.BgColor"));return fill;} } sch;
struct SchemeManager { IScheme* GetIScheme(int){return &sch;} } mgr;
struct Surface { Color current{0,0,0,0}; int outer=0,inner=0,partialOuter=0,partialInner=0; void DrawSetColor(Color c){current=c;} void DrawSetColor(int r,int g,int b,int a){current=Color(r,g,b,a);} void DrawFilledRect(int x,int y,int x2,int y2){assert(x>=0&&y>=0&&x2<=200&&y2<=100&&x2>x&&y2>y);bool isOuter=current.r()==sch.border.r()&&current.g()==sch.border.g()&&current.b()==sch.border.b();Color expected=isOuter?sch.border:sch.fill;assert(current.r()==expected.r()&&current.g()==expected.g()&&current.b()==expected.b());assert(current.a()>=0&&current.a()<=expected.a());bool matched=false;for(int coverage=1;coverage<=16;++coverage)matched|=current.a()==expected.a()*coverage/16;assert(matched);if(isOuter){++outer;if(current.a()<expected.a())++partialOuter;}else{++inner;if(current.a()<expected.a())++partialInner;}} } surf;
namespace vgui { SchemeManager* scheme(){return &mgr;} Surface* surface(){return &surf;} }
struct CBaseModFrame { int w=200,h=100; void GetSize(int& wide,int& tall){wide=w;tall=h;} int GetScheme(){return 1;} void DrawGenericBackground(); };
'''
cases = r'''
int main(){ CBaseModFrame frame;frame.DrawGenericBackground();assert(surf.outer>2&&surf.inner>2&&surf.partialOuter>0&&surf.partialInner>0);sch.border=Color(10,20,30,128);sch.fill=Color(40,50,60,96);surf=Surface();frame.DrawGenericBackground();assert(surf.partialOuter>0&&surf.partialInner>0);sch.border=Color(142,142,142,255);sch.fill=Color(32,32,32,255);sch.useFallback=true;frame.DrawGenericBackground();surf=Surface();frame.w=0;frame.DrawGenericBackground();assert(!surf.outer&&!surf.inner);}
'''
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'fixture.cpp'
    path.write_text(stub + '\nvoid CBaseModFrame::DrawGenericBackground()' + paint + cases)
    exe = Path(temp) / 'fixture.exe'
    compiler = shutil.which('cl')
    if compiler:
        subprocess.run([compiler, '/nologo', '/EHsc', str(path), '/Fe:' + str(exe)], cwd=temp, check=True)
    else:
        compiler = shutil.which('g++') or shutil.which('clang++')
        assert compiler, 'C++ compiler unavailable'
        flags = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH'] if 'clang' in Path(compiler).name.lower() else []
        subprocess.run([compiler, '-std=c++17', *flags, str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: mounted scheme aliases, real painter RGB/alpha and corner coverage, fallback and empty size')
