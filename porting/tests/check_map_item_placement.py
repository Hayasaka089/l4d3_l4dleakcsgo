from pathlib import Path
import subprocess,tempfile
r=Path.cwd();s=(r/'game/shared/terror/weapons/l4d_weapon_spawn.cpp').read_text(encoding='utf-8');a=s.index('\tconst bool simulate =',s.index('void CWeaponSpawn::ApplySpawnSettings'));z=s.index('\tif ( m_solidity == 0 )',a);code=s[a:z]
assert 'UTIL_TraceHull' not in s[s.index('void CWeaponSpawn::ApplySpawnSettings'):s.index('void CWeaponSpawn::ConfigureWeapon')]
for name in ['SpawnWeapon','KillWeapon','SpawnAmmo','SpawnMelee']:assert '"'+name+'", Input'+name in s
fixture='''#include <cassert>
struct Vector{float x,y,z;};const Vector vec3_origin={};enum{MOVETYPE_NONE};
struct IPhysicsObject{Vector origin,angles;bool motion=true,awake=true;void SetPosition(Vector a,Vector b,bool){origin=a;angles=b;}void EnableMotion(bool b){motion=b;}void Wake(){awake=true;}void Sleep(){awake=false;}};
struct Entity{Vector origin={2,3,88},angles={0,30,90},velocity={1,2,3};IPhysicsObject*p;int move=7;IPhysicsObject*VPhysicsGetObject(){return p;}Vector GetAbsOrigin(){return origin;}Vector GetAbsAngles(){return angles;}void SetMoveType(int x){move=x;}void SetAbsVelocity(Vector v){velocity=v;}};
struct Spawner{int flags;bool HasSpawnFlags(int x){return (flags&x)!=0;}void Apply(Entity*physical){
'''+code+'''
}};int main(){IPhysicsObject p;Entity e;e.p=&p;Spawner fixed={0};fixed.Apply(&e);assert(e.origin.z==88&&p.origin.z==88&&p.angles.z==90&&!p.motion&&!p.awake);Spawner dynamic={1};dynamic.Apply(&e);assert(p.motion&&p.awake&&p.origin.z==88);Spawner suspended={17};suspended.Apply(&e);assert(!p.motion);e.p=nullptr;fixed.Apply(&e);assert(e.move==MOVETYPE_NONE&&e.velocity.z==0&&e.origin.z==88);}
'''
with tempfile.TemporaryDirectory(dir=r/'porting/tests',prefix='map_spawn_') as d:
 p=Path(d);(p/'test.cpp').write_text(fixture);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
print('PASS: production fixed-item authored pose and physics synchronized, flag1 simulates, flag16 stays fixed, no-physics fallback frozen; four spawner inputs registered')
