from pathlib import Path
import subprocess,tempfile
r=Path.cwd();s=(r/'game/server/player.cpp').read_bytes().decode('latin1');a=s.index('void CStripWeapons::InputStripWeaponByClassname(');z=s.index('\n}',a)+2;code=s[a:z]
f='''#include <cassert>
#include <cstring>
struct Weapon{const char*name="weapon_cola_bottles";bool removed=false;};using CBaseCombatWeapon=Weapon;
struct Entity{bool human=true;bool IsPlayer(){return human;}};
struct CBasePlayer:Entity {Weapon cola,rifle;bool owns=true;Weapon*active=&cola;int detached=0;Weapon*Weapon_OwnsThisType(const char*c){return owns&&!strcmp(c,cola.name)?&cola:nullptr;}Weapon*GetActiveWeapon(){return active;}void Weapon_Detach(Weapon*w){++detached;owns=false;if(active==w)active=nullptr;}void Weapon_Switch(Weapon*w){active=w;}};
CBasePlayer*ToBasePlayer(Entity*p){return static_cast<CBasePlayer*>(p);}CBasePlayer*local=nullptr;CBasePlayer*UTIL_GetLocalPlayer(){return local;}void UTIL_Remove(Weapon*w){w->removed=true;}
struct Rules{bool deathmatch=true;bool IsDeathmatch(){return deathmatch;}Weapon*GetNextBestWeapon(CBasePlayer*p,void*){return &p->rifle;}}rules,*g_pGameRules=&rules;
struct Value{const char*s;const char*String(){return s;}};struct inputdata_t{Entity*pActivator;Value value;};struct CStripWeapons{void InputStripWeaponByClassname(inputdata_t&);};
'''+code+'''
int main(){CStripWeapons strip;CBasePlayer p;inputdata_t d={&p,{"weapon_cola_bottles"}};strip.InputStripWeaponByClassname(d);assert(!p.owns&&p.cola.removed&&p.active==&p.rifle);strip.InputStripWeaponByClassname(d);assert(p.detached==1);CBasePlayer q;d={&q,{"weapon_unknown"}};strip.InputStripWeaponByClassname(d);assert(q.owns&&!q.cola.removed);d={nullptr,{"weapon_cola_bottles"}};strip.InputStripWeaponByClassname(d);assert(q.owns);}
'''
with tempfile.TemporaryDirectory(dir=r/'porting/tests',prefix='cola_strip_') as d:
 p=Path(d);(p/'test.cpp').write_text(f);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
print('PASS: cola stripped once, remaining loadout retained and selected; unknown weapon and invalid multiplayer activator do nothing')
