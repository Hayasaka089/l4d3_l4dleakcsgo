from pathlib import Path
import subprocess,tempfile,re,json
r=Path.cwd();s=(r/'game/client/terror/gameui/mod/VHybridButton.cpp').read_text(encoding='utf-8')
def fn(sig):
 a=s.index(sig);b=s.index('{',a);e=b+1;d=1
 while d:
  d+=(s[e]=='{')-(s[e]=='}');e+=1
 return s[a:e]
fns='\n'.join(fn(x) for x in ['void BaseModHybridButton::OnKeyCodePressed(', 'void BaseModHybridButton::OnKeyCodeTyped('])
names=list(dict.fromkeys(re.findall(r'\b(?:KEY_[A-Z0-9_]+|STEAMCONTROLLER_[A-Z0-9_]+)\b',fns)))
fixture='''#include <cassert>
#include <cstdio>
using KeyCode=int;namespace vgui {using KeyCode=int;}
enum {'''+','.join(names)+'''};
int GetBaseButtonCode(int x){return x;}bool IsJoystickCode(int){return false;}int GetJoystickForCode(int){return 0;}
struct KeyValues {int code;KeyValues(const char*,const char*,int x):code(x){}};
struct Panel {virtual ~Panel(){};};struct SliderControl:Panel{};struct DropDownMenu:Panel{};
enum {UISOUND_INVALID};struct CBaseModPanel {static CBaseModPanel&GetSingleton(){static CBaseModPanel p;return p;}void SetLastActiveUserId(int){}void PlayUISound(int){}};
struct Base {int pressed=-1,typed=-1;void OnKeyCodePressed(int x){pressed=x;}void OnKeyCodeTyped(int x){typed=x;}};
struct BaseModHybridButton:Base {using BaseClass=Base;bool m_bIgnoreButtonA=false,enabled=true;Panel*parent=nullptr;int forwarded=-1;Panel*GetParent(){return parent;}bool IsEnabled(){return enabled;}void CallParentFunction(KeyValues*v){forwarded=v->code;delete v;}void OnKeyCodePressed(int);void OnKeyCodeTyped(int);};
'''+fns+'''
int main(){BaseModHybridButton b;b.OnKeyCodePressed(KEY_ENTER);assert(b.pressed==KEY_XBUTTON_A);b.OnKeyCodeTyped(KEY_ENTER);assert(b.typed==-1);SliderControl s;b.parent=&s;b.pressed=-1;b.OnKeyCodePressed(KEY_RIGHT);assert(b.forwarded==KEY_RIGHT&&b.pressed==-1);DropDownMenu d;b.parent=&d;b.OnKeyCodePressed(KEY_XSTICK1_LEFT);assert(b.forwarded==KEY_XSTICK1_LEFT);b.parent=nullptr;b.OnKeyCodePressed(STEAMCONTROLLER_DPAD_UP);assert(b.pressed==KEY_XBUTTON_UP);puts("PASS: production confirmation, no typed duplicate, slider/dropdown adjustment forwarding, controller directions");}
'''
with tempfile.TemporaryDirectory(dir=r/'porting/tests',prefix='menu_input_') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(fixture);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
(r/'porting/logs/menu_navigation_checks.json').write_text(json.dumps({'production_input_fixture':'passed','crosshair_scene':'vgui/maps/c2m4_concert','in_game_verified':False},indent=2))
