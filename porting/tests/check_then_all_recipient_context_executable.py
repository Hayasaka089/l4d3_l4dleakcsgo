"""Execute the production THEN ALL branch with per-recipient criteria adapters."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/ai_speechqueue.cpp').read_text(encoding='latin1')
start = source.index('case kDRT_ALL:')
branch = source[start:source.index('\n\tdefault:', start)]
cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stddef.h>
#define TERROR
struct Vector {float x=0;Vector operator-(Vector v)const{return {x-v.x};}float LengthSqr()const{return x*x;}};
struct CBaseEntity;
struct AIConcept_t {CBaseEntity* speaker=nullptr;void SetSpeaker(CBaseEntity* p){speaker=p;}};
struct AI_CriteriaSet {int subject=0,derived=0;float issuerDistance=0;void Merge(AI_CriteriaSet* p){subject=p->subject;}void AppendCriteria(const char*,float v){issuerDistance=v;}};
float UTIL_VarArgs(const char*,double d){return (float)d;}
struct AI_Response {};
struct CBaseEntity {int id=0;bool alive=true,allowed=true;Vector pos;int spoken=0;Vector GetAbsOrigin(){return pos;}bool IsAlive(){return alive;}void ModifyOrAppendDerivedCriteria(AI_CriteriaSet& c){c.derived=c.subject+id;}};
struct CAI_Expresser {CBaseEntity* owner;void GatherCriteria(AI_CriteriaSet* c,AIConcept_t& concept,void*){assert(concept.speaker==owner);c->subject=1;c->derived=1+owner->id;}bool FindResponse(AI_Response&,AIConcept_t& concept,AI_CriteriaSet* c){assert(concept.speaker==owner);return c->subject==20&&c->derived==20+owner->id;}bool SpeakDispatchResponse(AIConcept_t& concept,AI_Response*,AI_CriteriaSet* c){assert(concept.speaker==owner&&c->derived==20+owner->id);++owner->spoken;concept.SetSpeaker(owner);return true;}};
CBaseEntity actors[]={{0,true,true,{0}},{1,true,true,{10}},{2,true,true,{20}},{3,true,true,{30}},{4,false,true,{5}},{5,true,true,{100}},{6,true,false,{8}}};
CAI_Expresser expressers[]={{actors},{actors+1},{actors+2},{actors+3},{actors+4},{actors+5},{actors+6}};
int GetNumExpresserTargets(){return 8;}
CBaseEntity* GetExpresserHost(int i){return i<7?actors+i:nullptr;}
bool CanDispatchFollowupTo(CBaseEntity* p,const AIConcept_t&){return p&&p->allowed;}
CAI_Expresser* InferExpresserFromBaseEntity(CBaseEntity* p){return &expressers[p->id];}
enum { kDRT_ALL=2 };struct Response {AIConcept_t m_concept;};
bool Run(Response& response){AI_CriteriaSet deferredCriteria;deferredCriteria.subject=20;CBaseEntity* pIssuer=&actors[0];CBaseEntity* pTarget=nullptr;CAI_Expresser* pEx=nullptr;float followupMaxDistSq=2500;switch(kDRT_ALL){
''' + branch + r'''
 }return false;}
int main(){Response r;r.m_concept.SetSpeaker(&actors[0]);assert(Run(r));assert(r.m_concept.speaker==&actors[0]);assert(actors[0].spoken==0);for(int i=1;i<=3;++i)assert(actors[i].spoken==1);for(int i=4;i<7;++i)assert(actors[i].spoken==0);puts("PASS: three eligible recipients retain independent speakers and merged Subject criteria");}
'''
with tempfile.TemporaryDirectory(prefix='then_all_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
