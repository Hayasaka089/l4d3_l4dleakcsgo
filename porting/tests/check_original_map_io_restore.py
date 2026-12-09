from pathlib import Path
import tempfile,subprocess,re
r=Path.cwd();s=(r/'game/server/triggers.cpp').read_bytes().decode('latin1');a=s.index('void CTriggerPush::InputSetPushSpeed(');z=s.index('\n}',a)+2;body=s[a:z];fixture='''#include <cassert>
struct Value{float v;float Float(){return v;}};struct inputdata_t{Value value;};bool alternate=false;bool IsSimulatingOnAlternateTicks(){return alternate;}
struct CTriggerPush{float m_flSpeed=100,m_flPushSpeed=100,m_flAlternateTicksFix=0;void InputSetPushSpeed(inputdata_t&);};
'''+body+'''
int main(){CTriggerPush p;inputdata_t d={{250}};p.InputSetPushSpeed(d);assert(p.m_flSpeed==250&&p.m_flPushSpeed==250);alternate=true;p.m_flAlternateTicksFix=.5;p.InputSetPushSpeed(d);assert(p.m_flPushSpeed==125);d.value.v=0;p.InputSetPushSpeed(d);assert(p.m_flPushSpeed==0);d.value.v=-30;p.InputSetPushSpeed(d);assert(p.m_flPushSpeed==-15);}
'''
with tempfile.TemporaryDirectory(dir=r/'porting/tests',prefix='map_push_') as d:
 p=Path(d);(p/'test.cpp').write_text(fixture);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
props=(r/'game/server/props.cpp').read_bytes().decode('latin1');assert '"StartGlowing", InputSetGlowEnabled' in props and '"StopGlowing", InputSetGlowDisabled' in props
print('PASS: production push speed including alternate ticks, zero and reverse; prop glow inputs dispatch existing replicated glow handlers')
