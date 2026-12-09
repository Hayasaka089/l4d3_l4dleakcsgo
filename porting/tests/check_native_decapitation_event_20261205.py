"""Verify retail event schema and execute the actual cutout event gate with test doubles."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack

steam = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
payload = read_pack(steam / 'update/pak01_dir.vpk', lambda key: key == 'resource/modevents.res')
catalog = payload['resource/modevents.res'].decode('latin1')
schema = re.search(r'"infected_decapitated"\s*\{([^}]+)\}', catalog).group(1)
assert re.findall(r'"(\w+)"\s*"(\w+)"', schema) == [('userid', 'short'), ('weapon', 'string')]

src = (ROOT / 'game/shared/terror/ZombieBot/Infected/Infected.cpp').read_text(encoding='latin1')
fn = src[src.index('void Infected::RecordWound('):]
predicate = re.search(r'const bool firstAuthoredDecapitation = .*?;', fn, re.S).group(0)
start = fn.index('if ( firstAuthoredDecapitation )')
end = fn.index('Vector bloodDir = -direction;', start)
emitter = fn[start:end]
assert fn.count('CreateEvent( "infected_decapitated" )') == 1
assert fn.index('if ( slot < 0 )') < fn.index(predicate) < fn.index('m_nHeadGoreStyle = ( slash') < start
assert fn.index('m_additionalWounds.Set( slot - 2, id );') < start
fixture = r'''
#include <cassert>
#include <cstring>
#include <cstdio>
enum { HITGROUP_HEAD=1 };
struct Entity { virtual ~Entity(){} };
struct CTerrorPlayer:Entity { int GetUserID(){return 42;} };
struct CTerrorMeleeWeapon:Entity { const char *GetResponseRulesWeaponName(){return "katana";} };
CTerrorPlayer *ToTerrorPlayer(Entity *e){return dynamic_cast<CTerrorPlayer*>(e);}
struct Info { Entity *attacker,*weapon,*inflictor; Entity *GetAttacker(){return attacker;} Entity *GetWeapon(){return weapon;} Entity *GetInflictor(){return inflictor;} };
struct IGameEvent { int userid=0; const char *weapon=nullptr; void SetInt(const char *k,int v){assert(!strcmp(k,"userid"));userid=v;} void SetString(const char *k,const char *v){assert(!strcmp(k,"weapon"));weapon=v;} };
struct Manager { IGameEvent event; int count=0; bool available=true; IGameEvent *CreateEvent(const char *name){assert(!strcmp(name,"infected_decapitated"));return available?&event:nullptr;} void FireEvent(IGameEvent *e){assert(e->userid==42&&!strcmp(e->weapon,"katana"));++count;} } manager;
Manager *gameeventmanager=&manager;
struct Infected { bool common=true; int m_nHeadGoreStyle=0; void apply(bool,bool,int,int,Info); };
bool FClassnameIs(Infected *i,const char *name){return i->common&&!strcmp(name,"infected");}
void Infected::apply(bool authoredDecapitation,bool bestDefinition,int hitgroup,int kind,Info info){struct {int hitgroup,kind;} w={hitgroup,kind};
''' + predicate + r'''
// Match the preceding production commit of the selected head state.
if(hitgroup==HITGROUP_HEAD && kind==2) m_nHeadGoreStyle=1;
''' + emitter + r'''
}
int main(){CTerrorPlayer p; CTerrorMeleeWeapon m; Entity other; int n=0;
for(int mask=0;mask<256;++mask){Infected z;z.common=mask&1;bool authored=mask&2,definition=mask&4,head=mask&8,sever=mask&16,prior=mask&32,player=mask&64,weapon=mask&128; z.m_nHeadGoreStyle=prior?1:0;manager.count=0;manager.available=true;z.apply(authored,definition,head?1:2,sever?2:0,{player?static_cast<Entity*>(&p):&other,weapon?static_cast<Entity*>(&m):&other,nullptr});assert(manager.count==(z.common&&authored&&definition&&head&&sever&&!prior&&player&&weapon));++n;}
Infected a; manager.count=0; a.apply(true,true,1,2,{&p,nullptr,&m});a.apply(true,true,1,2,{&p,&m,&m});assert(manager.count==1);
Infected b; manager.available=false; b.apply(true,true,1,2,{&p,&m,&m});assert(manager.count==1);
printf("PASS: %d gate combinations, inflictor fallback, repeat and unavailable event\n",n);}
'''
with tempfile.TemporaryDirectory(prefix='decap_event_') as directory:
    p = Path(directory)
    (p / 'test.cpp').write_text(fixture)
    (p / 'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    subprocess.run(['cmd', '/d', '/c', str(p / 'test.cmd')], cwd=p, check=True)
print('PASS: original VPK schema and committed cutout event ordering')
