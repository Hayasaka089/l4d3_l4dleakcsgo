"""Exercise production Versus update/next-map lookup with deterministic sinks.

No game DLL or runtime launch. The handoff test covers a direct map with a
stale session campaign and the distinction between a genuine last chapter and
an unrelated campaign. The update test covers the committed escape boundary.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def extract(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    start = source.index(signature)
    cursor = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[cursor] == "{") - (source[cursor] == "}")
        cursor += 1
    return source[start:cursor]


lookup = extract("game/shared/terror/TerrorGameRules.cpp",
                 "static const char *FindNextTerrorVersusMap()")
update = extract("game/server/terror/Director/DirectorVersusMode.cpp",
                 "void CDirectorVersusMode::Update( void )")

cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define STRING(x) (x)
#define Q_stricmp _stricmp
struct Globals { const char *mapname="a1"; } globals, *gpGlobals=&globals;
struct KeyValues {
    const char *name; const char *campaign=""; int chapter=1;
    explicit KeyValues(const char *n):name(n){}
    struct AutoDelete { KeyValues *value; explicit AutoDelete(KeyValues *v):value(v){} ~AutoDelete(){delete value;} };
    void SetString(const char*,const char*){}
    const char *GetString(const char*,const char*){return campaign;}
    const char *GetName()const{return name;}
    int GetInt(const char*,int)const{return chapter;}
};
struct ConVarRef { ConVarRef(const char*,bool){} bool IsValid()const{return true;} const char *GetString()const{return "versus";} };
struct Text { const char *name; const char *Get()const{return name;} };
struct MissionChapterInfo_t { Text m_strMap; };
struct IMatchSession { KeyValues settings{"session"}; KeyValues *GetSessionSettings(){return &settings;} } session;
struct IMatchFramework { IMatchSession *GetMatchSession(){return &session;} } framework;
IMatchFramework *GetTerrorMatchFramework(){return &framework;}
struct Match {
    MissionChapterInfo_t a[2]{{{"a1"}},{{"a2"}}}, b[2]{{{"b1"}},{{"b2"}}};
    KeyValues mission{"A"}, chapter{"1"};
    int directLookups=0;
    const char *GetCurrentMissionName(){return "";}
    int GetNumChapters(const char *campaign,const char*){return (!strcmp(campaign,"A")||!strcmp(campaign,"B"))?2:0;}
    const MissionChapterInfo_t *GetMapInfo(const char *campaign,const char *mode,int index){
        if(index<1||index>GetNumChapters(campaign,mode))return nullptr;
        return !strcmp(campaign,"A")?&a[index-1]:&b[index-1];
    }
    const char *ResolveMapName(const char *campaign,const char *mode,int index){
        auto p=GetMapInfo(campaign,mode,index); return p?p->m_strMap.Get():"";
    }
    KeyValues *GetMapInfoByBspName(KeyValues*,const char *map,KeyValues **out){
        ++directLookups;
        if(!strcmp(map,"a1")||!strcmp(map,"a2")){
            *out=&mission;chapter.chapter=map[1]-'0';return &chapter;
        }
        return nullptr;
    }
} match, *g_pMatchExtTerror=&match;
struct Rules {
    bool versus=true,escaped=false,allDown=false;
    int survivorCount=4,aliveCount=4,recomputes=0;
    bool IsVersusMode()const{return versus;}
    bool IsFinaleEscapeCommitted()const{return escaped;}
    bool AreAllSurvivorsIncapacitatedOrDead()const{return allDown;}
    int GetSurvivorCount()const{return survivorCount;}
    int GetAliveSurvivorCount()const{return aliveCount;}
    void RecomputeVersusCompletion(){++recomputes;}
} rules;
Rules *TerrorGameRules(){return &rules;}
struct Director { bool left=false,intro=false,transition=false; bool HasSurvivorLeftSafeArea()const{return left;} bool IsInIntro()const{return intro;} bool IsInTransition()const{return transition;} } director,*TheDirector=&director;
struct ForceStartCvar { float GetFloat()const{return 90;} } versus_force_start_time;
struct Timer { bool started=false,elapsed=false; float delay=0; bool HasStarted()const{return started;} bool IsElapsed()const{return elapsed;} void Start(float t){started=true;delay=t;} void Invalidate(){started=false;elapsed=false;} };
struct CDirectorVersusMode {
    bool m_bRoundFinished=false; Timer m_RoundTimer; int forced=0,completed=0;
    void ForceStart(){++forced;}
    void OnRoundComplete(){++completed;m_bRoundFinished=true;}
    void Update();
};
''' + lookup + '\n' + update + r'''
int main(){
    session.settings.campaign="A";
    assert(!strcmp(FindNextTerrorVersusMap(),"a2")&&match.directLookups==0);
    globals.mapname="a2";
    assert(!strcmp(FindNextTerrorVersusMap(),"")&&match.directLookups==0);
    globals.mapname="a1"; session.settings.campaign="B";
    assert(!strcmp(FindNextTerrorVersusMap(),"a2")&&match.directLookups==1);
    session.settings.campaign="missing";
    assert(!strcmp(FindNextTerrorVersusMap(),"a2")&&match.directLookups==2);
    session.settings.campaign="";
    assert(!strcmp(FindNextTerrorVersusMap(),"a2")&&match.directLookups==3);
    globals.mapname="unknown";
    assert(!strcmp(FindNextTerrorVersusMap(),"")&&match.directLookups==4);
    CDirectorVersusMode mode;
    rules.escaped=true; rules.allDown=true;
    mode.Update(); assert(!mode.completed&&!mode.forced&&!rules.recomputes&&!mode.m_RoundTimer.started);
    rules.escaped=false; rules.allDown=false;
    mode.Update(); assert(mode.m_RoundTimer.started&&mode.m_RoundTimer.delay==90&&rules.recomputes==1);
    mode.m_RoundTimer.elapsed=true; mode.Update(); assert(mode.forced==1);
    rules.allDown=true; mode.Update(); assert(mode.completed==1);
    mode.Update(); assert(mode.completed==1&&rules.recomputes==3);
    puts("PASS: production Versus committed escape, force-start timer, idempotent defeat, and six chapter lookup cases");
}
'''

with tempfile.TemporaryDirectory(prefix="mode_result_handoff_") as directory:
    path = Path(directory) / "probe.cpp"
    executable = path.with_suffix(".exe")
    path.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(path), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
