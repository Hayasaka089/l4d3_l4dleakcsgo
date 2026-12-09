"""Compile extracted production functions and exercise membership / perception parity."""
from pathlib import Path
import subprocess, re
root=Path(__file__).resolve().parents[2]
client=(root/'game/client/terror/c_infected.cpp').read_text(encoding='cp1252')
attack=(root/'game/shared/terror/ZombieBot/Infected/InfectedAttack.cpp').read_text(encoding='cp1252')
vision=(root/'game/shared/terror/ZombieBot/Infected/ZombieBotVision.cpp').read_text(encoding='cp1252')
def function(source,signature):
    start=source.index(signature); opening=source.index('{',start); end=opening+1; depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}'); end+=1
    return source[start:end]
cls=client[client.index('class CTerrorBulletStore'):client.index('static CTerrorBulletStore s_BulletStore')]
methods='\n'.join(function(cls,s) for s in ('void Update( float )','void LevelShutdownPreEntity()','int AddVictim(','void RetargetVictim(','int Find( C_BaseAnimating'))
gate=re.search(r'if \( distance >= 40000\.0f && from && to && !from->IsPotentiallyVisible\( to \) \)',vision).group()
assert attack.count('me->GetAttractionTarget()')==1 and 'IsValidEnemy( m_victim, attraction )' in attack
assert 'if ( needsWoundSync )' in client and 'SpawnExplosionFragments();' in client
fixture=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <map>
#include <vector>
#include <random>
struct H {int key; int ToInt()const{return key;}};
struct C_BaseEntity {H h; bool alive=true,player=false,intro=false,valid=true;int team=0;bool IsAlive()const{return alive;}bool IsPlayer()const{return player;}int GetTeamNumber()const{return team;}H GetRefEHandle()const{return h;}};
using C_BaseAnimating=C_BaseEntity; using CBaseEntity=C_BaseEntity;
static std::map<int,C_BaseEntity*> registry;
struct EHANDLE {int key=-1;EHANDLE& operator=(C_BaseEntity* p){key=p?p->h.key:-1;return *this;}C_BaseEntity* Get()const{auto i=registry.find(key);return i==registry.end()?nullptr:i->second;}int ToInt()const{return key;}};
template<class T>struct Vec:std::vector<T>{int Count()const{return int(this->size());}int AddToTail(const T& t){this->push_back(t);return Count()-1;}void FastRemove(int i){(*this)[i]=this->back();this->pop_back();}void Purge(){this->clear();}void PurgeAndDeleteElements(){this->clear();}};
template<class K,class V>struct CUtlMap {std::map<K,int> slots;std::vector<V> values;int Find(K k)const{auto i=slots.find(k);return i==slots.end()?-1:i->second;}int InvalidIndex()const{return -1;}void Insert(K k,V v){slots[k]=int(values.size());values.push_back(v);}V operator[](int i)const{return values[i];}void RemoveAll(){slots.clear();values.clear();}void Purge(){RemoveAll();}};
struct TerrorBulletVictim {EHANDLE entity;};
struct CTerrorBulletStore {CUtlMap<int,int> m_victimIndex;bool m_indexDirty=false;Vec<TerrorBulletVictim> victims;Vec<int> models;
'''+methods+r'''
int Linear(C_BaseAnimating* e){for(int i=0;i<victims.Count();++i)if(victims[i].entity.Get()==e)return i;return -1;}
};
constexpr int TEAM_SURVIVOR=2;
struct Infected{static bool IsIntroSurvivor(C_BaseEntity* e){return e&&e->intro;}};
struct InfectedAttack {bool IsValidEnemy(C_BaseEntity*,C_BaseEntity*)const;};
'''+function(attack,'bool InfectedAttack::IsValidEnemy(')+r'''
struct Area{bool visible;int calls=0;bool IsPotentiallyVisible(Area*){++calls;return visible;}};
bool NewGate(float distance,Area* from,Area* to){
'''+gate+r''' return true;return false;}
bool OldGate(float distance,Area* from,Area* to){return from&&to&&!from->IsPotentiallyVisible(to)&&distance>=40000.f;}
int main(){
 CTerrorBulletStore store;std::vector<C_BaseEntity> ents(256);for(int i=0;i<256;++i){ents[i].h.key=i+8192;registry[ents[i].h.key]=&ents[i];}
 auto check=[&]{for(auto& e:ents)if(registry.count(e.h.key))assert(store.Find(&e)==store.Linear(&e));};
 std::mt19937 r(3);for(int step=0;step<500;++step){int i=r()%256;auto* e=&ents[i];if(!registry.count(e->h.key))registry[e->h.key]=e;switch(r()%5){case 0:if(store.victims.Count()<128){TerrorBulletVictim v;v.entity=e;store.AddVictim(v);}break;case 1:if(store.victims.Count())store.RetargetVictim(r()%store.victims.Count(),e);break;case 2:registry.erase(e->h.key);store.Update(0);break;case 3:e->player=true;e->alive=false;store.Update(0);break;case 4:if(step%31==0)store.LevelShutdownPreEntity();break;}check();}
 store.LevelShutdownPreEntity();TerrorBulletVictim v;v.entity=&ents[0];registry[ents[0].h.key]=&ents[0];store.AddVictim(v);assert(store.Find(&ents[0])==0);int old=ents[0].h.key;registry.erase(old);ents[0].h.key=old+65536;registry[ents[0].h.key]=&ents[0];assert(store.Find(&ents[0])==-1);store.Update(0);assert(store.victims.Count()==0);
 InfectedAttack a;for(int mask=0;mask<32;++mask){C_BaseEntity e;e.alive=mask&1;e.intro=mask&2;e.player=mask&4;e.team=(mask&8)?TEAM_SURVIVOR:3;C_BaseEntity* lure=(mask&16)?&e:nullptr;bool oldResult=e.alive&&!e.intro&&(&e==lure||(e.player&&e.team==TEAM_SURVIVOR));assert(a.IsValidEnemy(&e,lure)==oldResult);}assert(!a.IsValidEnemy(nullptr,nullptr));
 Area area{false},to{true};for(bool visible:{false,true})for(float distance:{0.f,39999.f,40000.f,40001.f})for(bool fromNull:{false,true})for(bool toNull:{false,true}){area.visible=visible;Area* f=fromNull?nullptr:&area;Area* t=toNull?nullptr:&to;assert(OldGate(distance,f,t)==NewGate(distance,f,t));}area.calls=0;for(int i=0;i<10000;++i)assert(!NewGate(100.f,&area,&to));assert(area.calls==0);for(int i=0;i<10000;++i)OldGate(100.f,&area,&to);assert(area.calls==10000);
 puts("PASS: 500 mutation rounds vs linear lookup, duplicate/retarget/prune/serial reuse, 32 enemy states, 32 NAV combinations; nearby NAV traversals 10000 -> 0");}
'''
out=root/'porting/build_validation/common_cpu_render_20261204';out.mkdir(parents=True,exist_ok=True);(out/'probe.cpp').write_text(fixture,encoding='ascii'); setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');(out/'check.cmd').write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++17 /EHsc /O2 /MD probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n');res=subprocess.run(['cmd.exe','/d','/c',str(out/'check.cmd')],cwd=out,capture_output=True,text=True);(out/'result.txt').write_text(res.stdout+res.stderr);print(res.stdout+res.stderr);raise SystemExit(res.returncode)
