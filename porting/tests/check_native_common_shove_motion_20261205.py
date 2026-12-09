from pathlib import Path
import struct, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[2]
folder=ROOT/'game/shared/terror/ZombieBot/Infected'
s=(folder/'InfectedShoved.cpp').read_text(encoding='latin1')
b=(folder/'ZombieBotBody.cpp').read_text(encoding='latin1')
native=Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
for offset,value in ((0xc92c04,.7071),(0xc92c08,-.7071),(0xbea9c8,50.),(0xbebe00,.5)):
    assert abs(struct.unpack_from('<f',native,offset)[0]-value)<1e-6
assert native[0xa0c02d:0xa0c035]==bytes.fromhex('c744240801000000')
assert 'IsWallInDirection' not in s
assert 'void ZombieBotBody::UpdateAnimationMotion()' in b
assert 'GetIntervalMovement( interval,' in b and 'position.z = origin.z;' in b
assert b.index('UpdateAnimationMotion();')<b.index('m_host->StudioFrameAdvance();',b.index('UpdateAnimationMotion();'))
start=s.index('static Activity SelectTerrorCommonShove(')
end=s.index('ActionResult<Infected>',start)
fixture=r'''
#include <cassert>
#include <cmath>
#include <cstdio>
struct Vector { float x,y,z; void Init(float a,float b,float c){x=a;y=b;z=c;} Vector operator-()const{return {-x,-y,-z};}};
float DotProduct(Vector a,Vector b){return a.x*b.x+a.y*b.y+a.z*b.z;}
enum Activity { ACT_TERROR_SHOVED_FORWARD,ACT_TERROR_SHOVED_BACKWARD,ACT_TERROR_SHOVED_LEFTWARD,ACT_TERROR_SHOVED_RIGHTWARD,ACT_TERROR_SHOVED_BACKWARD_FROM_SIT,ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT,ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT };
'''+s[start:end]+r'''
int main(){int n=0;for(int posture=0;posture<2;++posture)for(int yaw=0;yaw<360;yaw+=5)for(int angle=0;angle<360;++angle){
float a=angle*0.01745329252f,b=yaw*0.01745329252f;
Vector away={cosf(a),sinf(a),0},forward={cosf(b),sinf(b),0},facing;
auto act=SelectTerrorCommonShove(away,forward,posture!=0,facing);Vector motion=facing;
switch(act){case ACT_TERROR_SHOVED_BACKWARD:case ACT_TERROR_SHOVED_BACKWARD_FROM_SIT:motion=-facing;break;
case ACT_TERROR_SHOVED_LEFTWARD:case ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT:motion={-facing.y,facing.x,0};break;
case ACT_TERROR_SHOVED_RIGHTWARD:case ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT:motion={facing.y,-facing.x,0};break;default:break;}
assert(DotProduct(away,motion)>.9999f);float dot=DotProduct(away,forward);
if(dot>.7071f)assert(act==ACT_TERROR_SHOVED_FORWARD);
if(dot<-.7071f)assert(act==(posture?ACT_TERROR_SHOVED_BACKWARD_FROM_SIT:ACT_TERROR_SHOVED_BACKWARD));
if(!posture)assert(act<=ACT_TERROR_SHOVED_RIGHTWARD);++n;}
printf("PASS: %d directional/posture combinations (extracted production selector)\n",n);}
'''
with tempfile.TemporaryDirectory(prefix='common_shove_') as d:
    p=Path(d);(p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,check=True)
print('PASS: retail constants, motion flag and source integration')
