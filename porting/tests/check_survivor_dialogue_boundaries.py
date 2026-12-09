"""Compile actual registration, identity and entity-I/O code with narrow engine adapters."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
player = (root/'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
followup = (root/'game/server/ai_expresserfollowup.cpp').read_bytes().decode('latin1')
policy = (root/'game/shared/terror/survivor_speech_policy.h').read_text()
orator = (root/'game/server/flex_expresser.cpp').read_bytes().decode('latin1')

def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    end, depth = opening + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#define TERROR
#define STRING(x) (x)
#define Assert(x) assert(x)
enum { TEAM_L4D1_SURVIVOR=4 };
struct CBaseEntity { virtual ~CBaseEntity()=default; const char *name="";const char *GetEntityName(){return name;} std::string classname; bool ClassMatches(const char *value){return classname==value;} };
struct AI_CriteriaSet {
 struct Item {std::string key,value;float weight;}; std::vector<Item> items;
 int GetCount(){return int(items.size());}
 const char *GetName(int i){return items[i].key.c_str();}
 const char *GetValue(int i){return items[i].value.c_str();}
 float GetWeight(int i){return items[i].weight;}
 void AppendCriteria(const char *key,const char *value,float weight=1) {
  std::string k=key,v=value;
  for(auto &item:items)if(item.key==k){item.value=v;item.weight=weight;return;}
  items.push_back({k,v,weight});
 }
 void Merge(const char *input) {
  std::string s=input;size_t start=0;
  while(start<s.size()) {
   auto end=s.find(',',start);auto token=s.substr(start,end-start);auto colon=token.find(':');
   if(colon!=std::string::npos) AppendCriteria(token.substr(0,colon).c_str(),token.substr(colon+1).c_str());
   if(end==std::string::npos)break;start=end+1;
  }
 }
 std::string Value(const char *key){for(auto &i:items)if(i.key==key)return i.value;return {};}
};
struct inputdata_t {
 struct {const char *text;const char *String(){return text;}} value;
 CBaseEntity *pActivator=nullptr,*pCaller=nullptr;
};
struct CAI_Expresser {virtual ~CAI_Expresser()=default;template<class T>void Connect(T*){} };
struct CAI_ExpresserWithFollowup:CAI_Expresser {explicit CAI_ExpresserWithFollowup(CBaseEntity*){}};
struct CResponseQueue {
 std::vector<CBaseEntity *> hosts;
 int GetNumExpresserTargets(){return int(hosts.size());}
 CBaseEntity *GetExpresserHost(int i){return hosts[i];}
 void AddExpresserHost(CBaseEntity *p){assert(std::find(hosts.begin(),hosts.end(),p)==hosts.end());hosts.push_back(p);}
} queue;
struct {CResponseQueue *GetQueue(){return &queue;}} g_ResponseQueueManager;
struct CTerrorPlayer: CBaseEntity {
 int team=0,character=3;
 CAI_Expresser *m_pSurvivorExpresser=nullptr;
 struct {CTerrorPlayer *owner=nullptr;} m_survivorSpeechSink;
 std::string spoken; AI_CriteriaSet spokenCriteria;
 bool IsSurvivor(){return team==2;}
 int GetTeamNumber(){return team;}
 int GetSurvivorCharacter(){return character;}
 CAI_Expresser *GetExpresser();
 bool SpeakResponseInput(inputdata_t &,CBaseEntity *receiver=nullptr);
 bool SpeakIfAllowed(const char *concept,AI_CriteriaSet *criteria,bool=false,bool=true){spoken=concept;spokenCriteria=*criteria;return true;}
 ~CTerrorPlayer(){delete m_pSurvivorExpresser;}
};
CTerrorPlayer *ToTerrorPlayer(CBaseEntity *p){return dynamic_cast<CTerrorPlayer *>(p);}
const char *GetSurvivorVoiceNameForCharacter(int character,bool=false) {
 const char *voices[]={"Gambler","Producer","Coach","Mechanic","NamVet","TeenGirl","Biker","Manager"};
 return voices[character];
}
struct {
 CBaseEntity *FindEntityProcedural(const char *value,CBaseEntity *self,CBaseEntity *activator,CBaseEntity *caller) {
  if(!_stricmp(value,"!activator"))return activator;
  if(!_stricmp(value,"!caller"))return caller;
  if(!_stricmp(value,"!self"))return self;
  return nullptr;
 }
} gEntList;
'''
fixture += r'''
#define MAKE_STRING(x) (x)
#define AssertMsg1(condition,...) assert(condition)
struct IResponseSystem {} responseCatalogue;
struct { IResponseSystem *m_pResponseSystem=nullptr; } g_TerrorPlayerResources;
int precacheCalls=0;
IResponseSystem *PrecacheCustomResponseSystem(const char *name) {
 assert(!strcmp(name,"scripts/talker/terror_player.txt"));++precacheCalls;return &responseCatalogue;
}
struct CFlexExpresser : CBaseEntity {
 IResponseSystem *GetResponseSystem();
 static CFlexExpresser *AsFlexExpresser(CBaseEntity *);
};
'''
fixture += '\n'.join([
    function(policy, 'inline bool SurvivorSplitSpeechInput('),
    function(player, 'CAI_Expresser *CTerrorPlayer::GetExpresser()'),
    function(followup, 'static const char *GetResponseName('),
    function(player, 'bool CTerrorPlayer::SpeakResponseInput('),
    function(player, 'IResponseSystem *TerrorGetSurvivorResponseSystem()'),
    function(orator, 'IResponseSystem *CFlexExpresser::GetResponseSystem('),
    function(orator, 'CFlexExpresser * CFlexExpresser::AsFlexExpresser('),
])
fixture += r'''
int main() {
 CFlexExpresser virgil;virgil.classname="func_orator";
 assert(CFlexExpresser::AsFlexExpresser(&virgil)==&virgil);
 assert(virgil.GetResponseSystem()==TerrorGetSurvivorResponseSystem() && precacheCalls==1);
 g_TerrorPlayerResources.m_pResponseSystem=nullptr;
 assert(virgil.GetResponseSystem()==&responseCatalogue && precacheCalls==2);
 virgil.classname="prop_talker";assert(CFlexExpresser::AsFlexExpresser(&virgil)==&virgil);
 char concept[128],modifiers[1024];
 assert(!SurvivorSplitSpeechInput(nullptr,concept,128,modifiers,1024));
 assert(!SurvivorSplitSpeechInput(" ,\t ",concept,128,modifiers,1024));
 assert(!SurvivorSplitSpeechInput(" ,\t ",concept,1,modifiers,1024));
 assert(!SurvivorSplitSpeechInput("introC1M1",concept,4,modifiers,1024));
 assert(!SurvivorSplitSpeechInput("event A:123456",concept,128,modifiers,3));
 assert(SurvivorSplitSpeechInput("  introC1M1\tFrom:Mechanic",concept,128,modifiers,1024));
 // Real whitespace and both accepted separator conventions.
 assert(SurvivorSplitSpeechInput("  event\tWhoDidIt:!Activator, Subject:Mechanic ",concept,128,modifiers,1024));
 CTerrorPlayer ellis,nick,zoey;nick.character=0;zoey.character=5;
 ellis.GetExpresser();assert(queue.hosts.empty());
 ellis.team=2;ellis.GetExpresser();ellis.GetExpresser();assert(queue.hosts.size()==1);
 nick.team=2;nick.GetExpresser();zoey.team=4;zoey.GetExpresser();assert(queue.hosts.size()==3);
 queue.hosts.clear();ellis.GetExpresser();assert(queue.hosts.size()==1); // next-level queue rebuild
 assert(!strcmp(GetResponseName(&ellis),"Mechanic"));
 ellis.name="map_intro_actor";assert(!strcmp(GetResponseName(&ellis),"Mechanic"));
 assert(!strcmp(GetResponseName(&zoey),"TeenGirl"));
 CBaseEntity caller;caller.name="cola_delivered";
 assert(!strcmp(GetResponseName(&caller),"cola_delivered"));
 inputdata_t input;input.value.text="TrainUnhooked WhoDidIt:!Activator Subject:!Caller";
 input.pActivator=&ellis;input.pCaller=&caller;
 assert(nick.SpeakResponseInput(input,&caller));
 assert(nick.spoken=="TrainUnhooked");
 assert(nick.spokenCriteria.Value("WhoDidIt")=="Mechanic");
 assert(nick.spokenCriteria.Value("Subject")=="cola_delivered");
 input.value.text="introC1M1";assert(ellis.SpeakResponseInput(input));assert(ellis.spoken=="introC1M1");
 input.value.text="Event,WhoDidIt:!Activator,Subject:Mechanic";assert(nick.SpeakResponseInput(input));
 assert(nick.spoken=="Event" && nick.spokenCriteria.Value("Subject")=="Mechanic");
 puts("PASS: player registration, canonical identity, contextual I/O, func_orator recognition and shared level catalogue");
}
'''
out = root/'porting/build_validation/dialogue_restore_probe'
out.mkdir(parents=True, exist_ok=True)
(out/'probe.cpp').write_text(fixture)
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
command = out/'check.cmd'
command.write_text(f'''@echo off
call "{setup}" >nul
cl /nologo /std:c++17 /EHsc /O2 /MD probe.cpp /Fe:probe.exe
if errorlevel 1 exit /b 1
probe.exe
''')
result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=out, capture_output=True, text=True)
(out/'result.txt').write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr)
raise SystemExit(result.returncode)
