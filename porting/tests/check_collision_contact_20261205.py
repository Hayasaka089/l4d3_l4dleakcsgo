"""Compile and exercise the actual modified C++ blocks with deterministic trace fixtures.

This is NOT an engine/physics or in-game test. Stub traces deliberately represent
contact outcomes and isolate state/ground decisions from engine geometry.
"""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
movement = (ROOT / "game/shared/gamemovement.cpp").read_text(encoding="latin1")
lunge = (ROOT / "game/shared/terror/Abilities/Lunge.cpp").read_text(encoding="latin1")


def extract(src, signature):
    start = src.index(signature)
    end = src.index("{", start) + 1
    depth = 1
    while depth:
        depth += (src[end] == "{") - (src[end] == "}")
        end += 1
    return src[start:end]


ground = extract(movement, "bool CGameMovement::CheckValidStandableGroundCandidate(")
quadrants = extract(movement, "void TracePlayerBBoxForGround(")
ability_movement = (ROOT / "game/shared/terror/Abilities/AbilityMovement.cpp").read_text(encoding="latin1")
ground_contact = extract(ability_movement, "bool TerrorAbilityGroundContactMature(")
update = extract(lunge, "void CLunge::UpdateAbility()")
landing = update[update.index("const bool landed ="):update.rindex("}")]

fixture = r'''
#include <cassert>
#include <cstdio>
#include <algorithm>
#define TERROR
#define VPROF(x)
#define MIN(a,b) std::min(float(a),float(b))
#define MAX(a,b) std::max(float(a),float(b))
struct Vector {
 float x=0,y=0,z=0;
 void Init(float a,float b,float c){x=a;y=b;z=c;}
 float operator[](int i) const {return i==0?x:i==1?y:z;}
};
struct Entity {bool player=false;bool IsPlayer() const{return player;}};
struct trace_t {
 float fraction=1; Vector endpos; bool startsolid=false,allsolid=false;
 Entity* m_pEnt=nullptr; struct {Vector normal;} plane;
 bool DidHit() const{return fraction<1 || startsolid || allsolid;}
};
struct CGameMovement {bool CheckValidStandableGroundCandidate(trace_t&,float);};
struct ITraceListData {};struct ITraceFilter {};using uint32=unsigned int;
struct Ray_t {void Init(const Vector&,const Vector&,const Vector&,const Vector&){};};
trace_t traces[4];
void DoTrace(ITraceListData*,const Ray_t&,uint32,ITraceFilter*,trace_t* t,int* i){*t=traces[(*i)++];}
struct CTerrorPlayer;
struct Handle {CTerrorPlayer* ptr=nullptr;CTerrorPlayer* Get() const{return ptr;}};
struct CTerrorPlayer {
 bool survivor=true,alive=true,hanging=false,dominated=false,ground=false;
 int move=0;
 Handle m_queuedPounceHunter;float m_queuedPounceTime=0;
 bool GetGroundEntity(){return ground;} int GetMoveType(){return move;}
 bool IsSurvivor(){return survivor;} bool IsAlive(){return alive;}
 bool IsHangingFromLedge(){return hanging;} bool IsDominatedBySpecialInfected(){return dominated;}
};
using SharedTerrorPlayerType = CTerrorPlayer;
struct Globals{float curtime=10;int maxClients=3;} globals,*gpGlobals=&globals;
CTerrorPlayer* players[4]={};
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
enum {MOVETYPE_LADDER=9};
struct {float GetFloat(){return .1f;}} z_player_zombie_land_delay;
struct CLunge {
 float m_flLungeStartTime=0; bool ended=false,recovery=false;
 void EndLunge(){ended=true;}
 void SetLungeRecovery(float){recovery=true;}
 void Landing(CTerrorPlayer* pOwner);
};
'''

driver = r'''
int main(){
 int count=0;
 Entity prop,player;player.player=true;CGameMovement move;
 // Real production candidate predicate: props/players, no hit, penetration,
 // slope threshold and ordinary contact, including steep Hunter ground.
 for(int kind=0;kind<3;++kind)
 for(int start=0;start<2;++start) for(int all=0;all<2;++all)
 for(int hit=0;hit<2;++hit) for(float normal:{-.1f,.4f,.7f,1.f})
 for(float threshold:{.3f,.7f}){
   trace_t t;t.m_pEnt=kind==0?nullptr:kind==1?&prop:&player;
   t.fraction=hit?.5f:1.f;t.startsolid=start;t.allsolid=all;t.plane.normal.z=normal;
   bool expected=kind!=0&&hit&&!start&&!all&&(kind==2||normal>=threshold);
   assert(move.CheckValidStandableGroundCandidate(t,threshold)==expected);++count;
 }
 // Sweep contact: invalid quadrant must not mask valid later quadrant.
 // Preserve full hull endpos/fraction rather than snapping into the prop.
 for(int winner=0;winner<4;++winner)for(float threshold:{.3f,.7f})
 for(int invalid=0;invalid<3;++invalid)for(int overwrite=0;overwrite<2;++overwrite){
   for(int i=0;i<4;++i){
     traces[i]={};traces[i].m_pEnt=&prop;traces[i].fraction=.25f;
     traces[i].endpos.z=float(i+1);traces[i].plane.normal.z=invalid==2?.1f:1.f;
     traces[i].startsolid=invalid==0;traces[i].allsolid=invalid==1;
   }
   traces[winner].startsolid=traces[winner].allsolid=false;
   traces[winner].plane.normal.z=threshold;
   trace_t full;full.fraction=.125f;full.endpos.z=42;
   int n=0;
   TracePlayerBBoxForGround(nullptr,{},{},{},{},0,nullptr,full,threshold,overwrite,&n);
   assert(n==winner+1);assert(!full.startsolid&&!full.allsolid);
   assert(full.fraction==(overwrite?.125f:.25f));
   assert(full.endpos.z==(overwrite?42.f:float(winner+1)));++count;
 }
 // Accepted victim exists independently of proximity fallback. Ordinary
 // landing defers recovery; ladder, death, invalid target and missing queue do not.
 for(int grounded=0;grounded<2;++grounded)for(int ladder=0;ladder<2;++ladder)
 for(float elapsed:{.25f,.5f,.75f,2.f})
 for(int queued=0;queued<2;++queued)for(int live=0;live<2;++live)
 for(int survivor=0;survivor<2;++survivor)for(int hanging=0;hanging<2;++hanging)
 for(int dominated=0;dominated<2;++dominated)for(float deadline:{0.f,9.f,10.f,11.f})
 for(int slot=1;slot<=3;++slot){
   CTerrorPlayer hunter,target,other;CLunge ability;
   hunter.ground=grounded;hunter.move=ladder?MOVETYPE_LADDER:0;
   ability.m_flLungeStartTime=globals.curtime-elapsed;
   target.m_queuedPounceHunter.ptr=queued?&hunter:&other;
   target.m_queuedPounceTime=deadline;target.alive=live;target.survivor=survivor;
   target.hanging=hanging;target.dominated=dominated;
   for(auto& p:players)p=nullptr;players[slot]=&target;
   ability.Landing(&hunter);
   bool accepted=queued&&deadline>0&&live&&survivor&&!hanging&&!dominated;
   bool expected=ladder||(grounded&&elapsed>.5f&&!accepted);
   assert(ability.ended==expected&&ability.recovery==expected);++count;
 }
 printf("PASS: %d compiled C++ decision/trace-fixture cases; no engine or map runtime.\n",count);
}
'''

with tempfile.TemporaryDirectory(prefix="terror_collision_") as temp:
    temp = Path(temp)
    cpp = temp / "collision.cpp"
    exe = temp / "collision.exe"
    cpp.write_text("#include <initializer_list>\n" + fixture + ground + "\n" + quadrants + "\n" + ground_contact +
                   "\nvoid CLunge::Landing(CTerrorPlayer* pOwner){\n" + landing + "\n}\n" + driver)
    vs = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat"
    cmd = temp / "compile.cmd"
    cmd.write_text(f'@echo off\ncall "{vs}" >nul\ncl /nologo /EHsc /O2 /W3 "{cpp}" /Fe:"{exe}"\nexit /b %errorlevel%\n')
    subprocess.run(["cmd.exe", "/d", "/c", str(cmd)], cwd=temp, check=True)
    subprocess.run([str(exe)], cwd=temp, check=True)
