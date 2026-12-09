"""Compile production first-person locomotion against representative player states.

The routine runs on slot 0 for guns, carried items and infected claws. Model
authored move_x owns the main step cycle; only models lacking it receive bob.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/shared/terror/TerrorViewModel.cpp").read_text(encoding="utf-8")
header = (ROOT / "game/shared/terror/TerrorViewModel.h").read_text(encoding="utf-8")
start = source.index("void CTerrorViewModel::ApplyLocomotion(")
opening = source.index("{", start)
level = 1
end = opening + 1
while level:
    level += (source[end] == "{") - (source[end] == "}")
    end += 1
locomotion = source[start:end]

assert 'cl_viewmodel_locomotion( "cl_viewmodel_locomotion", "1"' in source
assert "if ( ViewModelIndex() == TERROR_VIEWMODEL_ADDON_INDEX && GetMoveParent() )" in source
assert "ApplyLocomotion( owner, origin, angles );" in source
assert "m_iMoveXPoseParameter >= 0 ? 0.0f : m_flLocomotionAmount" in locomotion
assert "m_nLocomotionFrame" in header

fixture = r"""
#include <cmath>
#include <cassert>
template<class T> T clamp(T a,T lo,T hi) {return a<lo?lo:(a>hi?hi:a);}
#define MAX(a,b) ((a)>(b)?(a):(b))
enum {PITCH=0,YAW=1,ROLL=2, FL_ONGROUND=1, FL_DUCKING=2,
      MOVETYPE_LADDER=9, MOVETYPE_NOCLIP=8};
struct Vector {
 float x=0,y=0,z=0;
 Vector()=default;
 Vector(float a,float b,float c):x(a),y(b),z(c){}
 void operator+=(const Vector &b){x+=b.x;y+=b.y;z+=b.z;}
 float Length2D() const{return sqrtf(x*x+y*y);}
};
Vector operator*(const Vector &v,float f){return Vector(v.x*f,v.y*f,v.z*f);}
float DotProduct(const Vector &a,const Vector &b){return a.x*b.x+a.y*b.y+a.z*b.z;}
struct QAngle {
 float v[3];
 QAngle(float pitch=0,float yaw=0,float roll=0):v{pitch,yaw,roll}{}
 float operator[](int i) const {return v[i];}
 float &operator[](int i) {return v[i];}
};
void AngleVectors(const QAngle &a,Vector *fw,Vector *right,Vector *up){
 float y=a[YAW]*3.1415926535f/180.f;
 if(fw) *fw=Vector(cosf(y),sinf(y),0);
 if(right) *right=Vector(sinf(y),-cosf(y),0);
 if(up) *up=Vector(0,0,1);
}
struct ConVar { bool enabled=true;bool GetBool() const{return enabled;}} cl_viewmodel_locomotion;
struct Time {int framecount=0;float frametime=1.0f/60;} timeState, *gpGlobals=&timeState;
struct Prediction {bool predicted=false;bool InPrediction() const{return predicted;}} predictionState,*prediction=&predictionState;
struct CBasePlayer {
 bool alive=true;int flags=FL_ONGROUND;int moveType=0;
 float maxSpeed=220;Vector velocity;
 Vector GetAbsVelocity() const {return velocity;}
 float MaxSpeed() const {return maxSpeed;}
 bool IsAlive() const {return alive;}
 int GetFlags() const {return flags;}
 int GetMoveType() const {return moveType;}
};
struct CTerrorViewModel {
 int index=0,m_nLocomotionFrame=-1,m_iMoveXPoseParameter=-1;
 float m_flLocomotionPhase=0,m_flLocomotionAmount=0,m_flLocomotionSide=0;
 int ViewModelIndex() const{return index;}
 void ApplyLocomotion(CBasePlayer *owner,Vector &origin,QAngle &angles);
};
""" + locomotion + r"""
static bool near(float a,float b){return fabsf(a-b)<0.000001f;}
int main(){
 CBasePlayer player;
 CTerrorViewModel vm;
 Vector origin;
 QAngle ang;
 vm.ApplyLocomotion(&player,origin,ang);
 assert(near(vm.m_flLocomotionAmount,0)&&near(origin.z,0)&&near(ang[ROLL],0));

 player.velocity=Vector(220,0,0);
 for(int i=0;i<32;i++){
   ++gpGlobals->framecount;
   origin=Vector();ang=QAngle();
   vm.ApplyLocomotion(&player,origin,ang);
 }
 assert(vm.m_flLocomotionAmount>0.8f);
 assert(vm.m_flLocomotionPhase>0.f);
 assert(fabsf(origin.y)+fabsf(origin.z)>0.01f);
 float phase=vm.m_flLocomotionPhase;
 origin=Vector();ang=QAngle();
 vm.ApplyLocomotion(&player,origin,ang);
 assert(near(vm.m_flLocomotionPhase,phase)); // second view render in same frame

 vm.m_iMoveXPoseParameter=0; // authored idle movement takes precedence
 origin=Vector();ang=QAngle();
 vm.ApplyLocomotion(&player,origin,ang);
 assert(near(origin.x,0)&&near(origin.y,0)&&near(origin.z,0));

 player.velocity=Vector(0,220,0);
 for(int i=0;i<24;i++){
   ++gpGlobals->framecount;
   origin=Vector();ang=QAngle();
   vm.ApplyLocomotion(&player,origin,ang);
 }
 assert(vm.m_flLocomotionSide < -0.7f);
 assert(ang[ROLL] > 0.1f); // strafe shifts every first-person item

 float runningAmount=vm.m_flLocomotionAmount;
 player.flags=FL_ONGROUND | FL_DUCKING;
 for(int i=0;i<28;i++){
  ++gpGlobals->framecount;origin=Vector();ang=QAngle();
  vm.ApplyLocomotion(&player,origin,ang);
 }
 assert(vm.m_flLocomotionAmount<runningAmount);
 assert(vm.m_flLocomotionAmount>0.5f);

 float before=vm.m_flLocomotionAmount;
 player.flags=0;
 for(int i=0;i<15;i++){
  ++gpGlobals->framecount;origin=Vector();ang=QAngle();
  vm.ApplyLocomotion(&player,origin,ang);
 }
 assert(vm.m_flLocomotionAmount<before);
 CTerrorViewModel addon;addon.index=1;
 origin=Vector();ang=QAngle();
 addon.ApplyLocomotion(&player,origin,ang);
 assert(addon.m_nLocomotionFrame==-1&&near(origin.z,0)); // arms inherit parent

 cl_viewmodel_locomotion.enabled=false;
 vm.ApplyLocomotion(&player,origin,ang);
 assert(vm.m_nLocomotionFrame==-1 && near(vm.m_flLocomotionAmount,0));
}
"""
with tempfile.TemporaryDirectory(prefix="terror_vm_motion_") as folder:
    path = Path(folder) / "viewmodel_motion.cpp"
    exe = Path(folder) / "viewmodel_motion.exe"
    path.write_text(fixture, encoding="utf-8")
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    "-Wall", "-Wextra", "-Werror", str(path), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

print("PASS: compiled production locomotion; run, authored idle, strafe, airborne, second render, addon and opt-out")
