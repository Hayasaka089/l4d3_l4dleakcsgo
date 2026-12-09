"""Execute the production revive-impact block and follow-up lifetime gates."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]

def read(name):
    return (ROOT / name).read_bytes().decode('latin1').replace('\r\n', '\n')

def block(s, start):
    begin = s.index('{', start)
    depth, end = 1, begin + 1
    while depth:
        depth += (s[end] == '{') - (s[end] == '}')
        end += 1
    return s[start:end]

player = read('game/server/terror/TerrorPlayer.cpp')
begin = player.index('CTerrorPlayer *reviver = ToTerrorPlayer( m_reviveOwner.Get() );', player.index('// Retail OnTakeDamage_Alive (ELF9c7310'))
end = player.index('// World poison ticks', begin)
revive = player[begin:end]
queue = read('game/server/ai_speechqueue.cpp')
admit = block(queue, queue.index('static bool CanDispatchFollowupTo('))
follow = read('game/server/ai_expresserfollowup.cpp')
begin = follow.index('CTerrorPlayer *player = ToTerrorPlayer( pRespondent );', follow.index('static void DispatchComeback('))
comeback = follow[begin:follow.index('float delay =', begin)]
begin = follow.index('CTerrorPlayer *player = ToTerrorPlayer( GetOuter() );', follow.index('bool CAI_ExpresserWithFollowup::SpeakDispatchResponse('))
dispatch = follow[begin:follow.index('// A queued response', begin)]
cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { TEAM_SURVIVOR=2, TEAM_L4D1_SURVIVOR=4, DMG_RADIATION=1<<18, DMG_BURN=1<<3, DMG_DROWN=1<<14, DMG_POISON=1<<17 };
struct CBaseEntity {virtual ~CBaseEntity(){} int team=0;int GetTeamNumber(){return team;}};
struct CTerrorPlayer:CBaseEntity {
 bool alive=true,bot=false,muted=false,m_isHangingFromLedge=false;int cancelled=0;
 bool IsAlive(){return alive;}bool IsBot(){return bot;}bool IsSurvivor(){return team==2||team==4;}
 bool CanSpeakSurvivorResponse(bool scripted){return !muted&&(scripted||team!=4);}
 struct Owner {CTerrorPlayer* p=nullptr;CTerrorPlayer* Get(){return p;}} m_reviveOwner;
 void StopBeingRevived(bool yes){assert(yes);++cancelled;m_reviveOwner.p=nullptr;}
 void ApplyImpact(float flDamage,CBaseEntity* source,int type);
};
CTerrorPlayer* ToTerrorPlayer(CBaseEntity* e){return dynamic_cast<CTerrorPlayer*>(e);}
struct AIConcept_t {const char* name;bool scripted=false;bool IsScriptedSpeech() const{return scripted;}void SetScriptedSpeech(bool s){scripted=s;}const char* GetStringConcept(){return name;}};
bool FStrEq(const char* a,const char* b){return !strcmp(a,b);}
void CTerrorPlayer::ApplyImpact(float flDamage,CBaseEntity* source,int type){
 struct Info {CBaseEntity* p;int type;CBaseEntity* GetAttacker(){return p;}int GetDamageType(){return type;}}info{source,type};
''' + revive + '\n}\n' + admit + r'''
int responses=0;
void Comeback(CBaseEntity* pRespondent,AIConcept_t& concept){
''' + comeback + r'''
 ++responses;
}
CBaseEntity* outer=nullptr;
CBaseEntity* GetOuter(){return outer;}
bool Dispatch(AIConcept_t& concept){
''' + dispatch + r'''
 ++responses;return true;
}
int main(){
 CTerrorPlayer victim,helper;victim.team=helper.team=2; CBaseEntity infected,common,friendActor;infected.team=3;common.team=0;friendActor.team=2;
 for(int v=0;v<2;++v)for(int h=0;h<2;++h){victim.bot=v;helper.bot=h;victim.cancelled=0;victim.m_reviveOwner.p=&helper;victim.ApplyImpact(10,&infected,2);assert(victim.cancelled==!h);}
 helper.bot=false;victim.bot=false;victim.cancelled=0;victim.m_reviveOwner.p=&helper;
 victim.ApplyImpact(10,&common,DMG_POISON);victim.ApplyImpact(10,&infected,DMG_BURN|2);victim.ApplyImpact(10,&infected,DMG_RADIATION);victim.ApplyImpact(10,&infected,DMG_DROWN);victim.ApplyImpact(10,&friendActor,2);victim.ApplyImpact(0,&infected,2);victim.ApplyImpact(10,nullptr,2);assert(victim.cancelled==0);
 victim.m_isHangingFromLedge=true;victim.ApplyImpact(10,&infected,2);assert(victim.cancelled==0);victim.m_isHangingFromLedge=false;victim.ApplyImpact(10,&common,2);assert(victim.cancelled==1);
 CTerrorPlayer coach,nick,ellis,rochelle;coach.team=nick.team=ellis.team=rochelle.team=2;nick.alive=ellis.alive=rochelle.alive=false;CBaseEntity whitaker;
 AIConcept_t reply{"C1M2FirstOutsideResponse",true};
 for(auto* p:{&coach,&nick,&ellis,&rochelle}){assert(CanDispatchFollowupTo(p,reply)==p->alive);Comeback(p,reply);outer=p;assert(Dispatch(reply)==p->alive);}
 assert(responses==2);assert(CanDispatchFollowupTo(&whitaker,reply));outer=&whitaker;assert(Dispatch(reply));
 AIConcept_t death{"PlayerDeath",false};outer=&nick;assert(Dispatch(death));assert(!CanDispatchFollowupTo(&nick,death));
 nick.alive=true;assert(CanDispatchFollowupTo(&nick,reply));nick.alive=false;outer=&nick;assert(!Dispatch(reply));
 nick.alive=true;nick.team=4;reply.scripted=false;assert(!CanDispatchFollowupTo(&nick,reply));reply.scripted=true;assert(CanDispatchFollowupTo(&nick,reply));nick.muted=true;assert(!Dispatch(reply));
 puts("PASS: native helper-bot exemption, revive impacts, specific/queued/final speech admission and legitimate death line");
}
'''
# Avoid the local clang/MSVC STL version mismatch: no C++ STL headers required.
cpp = cpp.replace('for(auto* p:{&coach,&nick,&ellis,&rochelle})', 'CTerrorPlayer* survivors[]={&coach,&nick,&ellis,&rochelle}; for(auto* p:survivors)')
with tempfile.TemporaryDirectory(prefix='revive_live_dialogue_') as d:
    path = Path(d) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
