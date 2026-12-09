"""Exercise actual DirectorChallengeMode convar apply/restore transitions.

Runs the production RestoreModeConvars, UpdateModeConvars and
ApplyModeConvars methods in a deterministic C++ harness. The fake catalog
models official inherited base/mutation layering; it is not the engine VM.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/terror/Director/DirectorChallengeMode.cpp").read_text(
    encoding="utf-8"
)


def method(name):
    start = source.index(f"void CDirectorChallengeMode::{name}(")
    opening = source.index("{", start)
    end, depth = opening + 1, 1
    while depth:
        if source[end] == "{":
            depth += 1
        elif source[end] == "}":
            depth -= 1
        end += 1
    return source[start:end]


implementations = "\n".join(
    method(name)
    for name in ("RestoreModeConvars", "UpdateModeConvars", "ApplyModeConvars")
)

cpp = r"""
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#define FCVAR_NEVER_AS_STRING 1
int V_stricmp(const char* a,const char* b){return _stricmp(a,b);}
int Q_stricmp(const char* a,const char* b){return _stricmp(a,b);}
struct CUtlString {
    char text[128]{};
    CUtlString()=default;
    CUtlString(const char* value){*this=value;}
    CUtlString& operator=(const char* value){
        strcpy_s(text,sizeof(text),value?value:"");return *this;
    }
    const char* Get() const{return text;}
};
template<class T> class CUtlVector {
    T entries[24]{};
    int count=0;
public:
    void AddToTail(T value){assert(count<24);entries[count++]=value;}
    int Count() const{return count;}
    T operator[](int index)const{return entries[index];}
};
class KeyValues {
    char key[128]{},text[128]{};
    KeyValues* child=nullptr;
    KeyValues* next=nullptr;
public:
    class AutoDelete {
        KeyValues* ptr;
    public:
        explicit AutoDelete(KeyValues* p):ptr(p){}
        ~AutoDelete(){if(ptr)ptr->deleteThis();}
    };
    explicit KeyValues(const char* name){strcpy_s(key,sizeof(key),name);}
    ~KeyValues(){
        while(child){KeyValues* old=child;child=child->next;old->next=nullptr;delete old;}
    }
    void deleteThis(){delete this;}
    const char* GetName()const{return key;}
    KeyValues* FindKey(const char* name){
        for(KeyValues* p=child;p;p=p->next)
            if(!_stricmp(p->key,name))return p;
        return nullptr;
    }
    void SetString(const char* name,const char* value){
        KeyValues* dest=nullptr;
        if(name&&*name){
            dest=FindKey(name);
            if(!dest){dest=new KeyValues(name);dest->next=child;child=dest;}
        } else dest=this;
        strcpy_s(dest->text,sizeof(dest->text),value?value:"");
    }
    const char* GetString(const char* name=nullptr,const char* fallback="") const{
        if(!name||!*name)return text;
        for(KeyValues* p=child;p;p=p->next)
            if(!_stricmp(p->key,name))return p->text;
        return fallback;
    }
    float GetFloat()const{return float(atof(text));}
    KeyValues* GetFirstValue(){return child;}
    KeyValues* GetNextValue(){return next;}
    KeyValues* CreateSection(const char* name){
        KeyValues* dest=new KeyValues(name);dest->next=child;child=dest;
        return dest;
    }
};
struct FakeFileSystem {};
FakeFileSystem files,*filesystem=&files;
bool IsTerrorModeName(const char* name){
    if(!name||!*name)return false;
    for(const char*p=name;*p;++p)
        if(!isalnum((unsigned char)*p)&&*p!='_')return false;
    return true;
}
void LoadTerrorModeCatalog(FakeFileSystem*,KeyValues*){}
KeyValues* LoadTerrorModeDefinition(FakeFileSystem*,KeyValues*,const char* name){
    KeyValues* mode=new KeyValues(name);
    KeyValues* values=mode->CreateSection("convar");
    if(!_stricmp(name,"coop")){
        mode->SetString("base","coop");
        values->SetString("z_common_limit","30");
    } else if(!_stricmp(name,"versus")){
        mode->SetString("base","versus");
        values->SetString("z_common_limit","25");
    } else if(!_stricmp(name,"mutation1")){
        mode->SetString("base","coop");
        values->SetString("z_common_limit","40");
        values->SetString("director_mob_spawn_min_interval","5");
    } else if(!_stricmp(name,"mutation2")){
        mode->SetString("base","versus");
        values->SetString("z_common_limit","45");
        values->SetString("pain_pills_decay_rate","0.8");
        values->SetString("mp_gamemode","tankrun"); // Must never override selection
    } else {mode->deleteThis();return nullptr;}
    return mode;
}
struct RegistryValue {
    char name[80],value[80];
};
RegistryValue variables[]={
    {"z_common_limit","60"},
    {"director_mob_spawn_min_interval","15"},
    {"pain_pills_decay_rate","0.27"},
    {"mp_gamemode","coop"}
};
RegistryValue* FindVariable(const char* name){
    for(auto& item:variables)if(!_stricmp(item.name,name))return &item;
    return nullptr;
}
struct ConVarRef {
    RegistryValue* var;
    ConVarRef(const char* name,bool):var(FindVariable(name)){}
    bool IsValid()const{return var!=nullptr;}
    bool IsFlagSet(int)const{return false;}
    const char* GetString()const{return var->value;}
    float GetFloat()const{return float(atof(var->value));}
    void SetValue(const char* value){
        assert(var);
        strcpy_s(var->value,sizeof(var->value),value);
    }
};
int cvarInstance=1,*cvar=&cvarInstance;
struct Globals {int maxClients=2;} globals,*gpGlobals=&globals;
int anchorCount=0;
float anchorOldRates[8]{};
struct CTerrorPlayer {
    bool connected=true,survivor=true;
    bool IsConnected()const{return connected;}
    bool IsSurvivor()const{return survivor;}
    float GetHealthBuffer()const{return 28;}
    void SetHealthBuffer(float){
        assert(anchorCount<8);
        anchorOldRates[anchorCount++]=ConVarRef("pain_pills_decay_rate",true).GetFloat();
    }
} players[2];
CTerrorPlayer* UTIL_PlayerByIndex(int index){return &players[index-1];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* player){return player;}
struct Director {
    char mode[80]="coop";
    const char* GetGameMode()const{return mode;}
    void SetMode(const char* value){strcpy_s(mode,sizeof(mode),value);}
} director,*TheDirector=&director;
class CDirectorChallengeMode {
public:
    KeyValues* m_pSavedModeConvars=nullptr;
    CUtlString m_ConvarMode;
    void RestoreModeConvars();
    void UpdateModeConvars();
    void ApplyModeConvars(const char* mode);
};
""" + implementations + r"""
void expect(const char* key,const char* value){
    RegistryValue* v=FindVariable(key);
    assert(v&&strcmp(v->value,value)==0);
}
int main(){
    CDirectorChallengeMode challenge;
    challenge.UpdateModeConvars(); // base coop
    expect("z_common_limit","30");
    expect("director_mob_spawn_min_interval","15");
    challenge.UpdateModeConvars(); // same mode must be no-op
    expect("z_common_limit","30");

    director.SetMode("mutation1");
    challenge.UpdateModeConvars(); // restore coop, base then mutation
    expect("z_common_limit","40");
    expect("director_mob_spawn_min_interval","5");
    expect("pain_pills_decay_rate","0.27");

    director.SetMode("mutation2");
    challenge.UpdateModeConvars();
    expect("z_common_limit","45");
    expect("director_mob_spawn_min_interval","15"); // no mutation1 leak
    expect("pain_pills_decay_rate","0.8");
    expect("mp_gamemode","coop"); // mutation cannot hijack mode selection
    assert(anchorCount==0); // application does not reanchor twice

    director.SetMode("coop");
    challenge.UpdateModeConvars();
    expect("z_common_limit","30");
    expect("pain_pills_decay_rate","0.27");
    expect("director_mob_spawn_min_interval","15");
    assert(anchorCount==2); // one reanchor per connected survivor
    assert(anchorOldRates[0]==0.8f&&anchorOldRates[1]==0.8f);

    challenge.RestoreModeConvars();
    expect("z_common_limit","60");
    expect("pain_pills_decay_rate","0.27");
    expect("director_mob_spawn_min_interval","15");
    assert(!challenge.m_pSavedModeConvars);
    expect("mp_gamemode","coop");
    puts("PASS: actual inherited mutation convars apply/restore without mode hijack or stale settings");
}
"""

with tempfile.TemporaryDirectory(prefix="mutation_convars_") as directory:
    code = Path(directory) / "convars.cpp"
    executable = Path(directory) / "convars.exe"
    code.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(code), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
