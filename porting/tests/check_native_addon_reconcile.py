"""Exercise Valve reconciliation adapted for Terror using an in-memory filesystem."""
from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'engine/filesystem_engine.cpp').read_text(encoding='latin1');start=s.index('void ReconcileAddonListFile(');opening=s.index('{',start);end=opening+1;depth=1
while depth:
 depth+=(s[end]=='{')-(s[end]=='}');end+=1
prefix=r"""
#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
#define MAX_PATH 260
#define ARRAYSIZE(a) (sizeof(a)/sizeof(a[0]))
#define ADDONLIST_FILENAME "addonlist.txt"
#define CORRECT_PATH_SEPARATOR '/'
#define FOR_EACH_VEC(a,i) for(int i=0;i<(a).Count();++i)
#define V_snprintf snprintf
#define V_stricmp _stricmp
#define V_strrchr strrchr
#define V_strlen strlen
void V_strncat(char* a,const char*b,int n){strncat_s(a,n,b,_TRUNCATE);}
const char*V_GetFileExtension(const char*p){auto s=strrchr(p,'.');return s?s+1:nullptr;}
struct CUtlString:std::string{using std::string::string;operator const char*()const{return c_str();}bool operator==(const CUtlString&b)const{return compare(b)==0;}};
template<class T>struct CUtlVector:std::vector<T>{int Count()const{return (int)this->size();}void AddToTail(T n){this->push_back(n);}int Find(const T&n){auto p=std::find(this->begin(),this->end(),n);return p==this->end()?-1:(int)(p-this->begin());}bool IsValidIndex(int i){return i>=0&&i<Count();}};
struct IFileSystem;
struct KeyValues{
 std::string name;int value=0;KeyValues*next=nullptr;std::vector<KeyValues*>entries;
 KeyValues(const char*n):name(n){}~KeyValues(){for(auto p:entries)delete p;}
 KeyValues*FindKey(const char*n){for(auto p:entries)if(p->name==n)return p;return nullptr;}
 void SetInt(const char*n,int v){auto p=FindKey(n);if(!p){p=new KeyValues(n);if(!entries.empty())entries.back()->next=p;entries.push_back(p);}p->value=v;}
 KeyValues*GetFirstSubKey(){return entries.empty()?nullptr:entries[0];}KeyValues*GetNextKey(){return next;}const char*GetName(){return name.c_str();}
 void RemoveSubKey(KeyValues*p){entries.erase(std::remove(entries.begin(),entries.end(),p),entries.end());for(size_t i=0;i<entries.size();++i)entries[i]->next=i+1<entries.size()?entries[i+1]:nullptr;}
 bool SaveToFile(IFileSystem*,const char*,const char* =nullptr);void deleteThis(){delete this;}
};
struct Entry{std::string name;bool directory;};using FileFindHandle_t=int;
struct IFileSystem{
 std::vector<Entry>local,workshop;std::vector<Entry>*active=nullptr;int cursor=0;bool saved=false;
 std::vector<std::pair<std::string,int>>result;
 const char*FindFirst(const char*pattern,int*h){active=strstr(pattern,"workshop/")?&workshop:&local;cursor=0;*h=1;return active->empty()?nullptr:(*active)[0].name.c_str();}
 const char*FindNext(int){return ++cursor<(int)active->size()?(*active)[cursor].name.c_str():nullptr;}
 bool FindIsDirectory(int){return (*active)[cursor].directory;}void FindClose(int){}
 bool FileExists(const char*p){return strstr(p,"/valid/addoninfo.txt")||strstr(p,"addonlist.txt");}void RemoveFile(const char*){}
};
bool KeyValues::SaveToFile(IFileSystem*f,const char*p,const char*id){assert(std::string(p)=="addonlist.txt"&&id&&std::string(id)=="DEFAULT_WRITE_PATH");f->saved=true;for(auto e:entries)f->result.push_back({e->name,e->value});return true;}
bool LoadAddonListFile(const char*,KeyValues*&list){list=new KeyValues("AddonList");list->SetInt("disabled.vpk",0);list->SetInt("missing.vpk",1);list->SetInt("workshop/77.vpk",0);return true;}
"""
tests=r"""
int main(){IFileSystem fs;fs.local={{"disabled.vpk",false},{"new.vpk",false},{"split_dir.vpk",false},{"split_000.vpk",false},{"valid",true},{"invalid",true},{"workshop",true}};fs.workshop={{"77.vpk",false},{"88.vpk",false}};
 ReconcileAddonListFile(&fs,"/game/");assert(fs.saved);
 auto get=[&](const char*n){for(auto e:fs.result)if(e.first==n)return e.second;return -1;};
 assert(get("disabled.vpk")==0&&get("workshop/77.vpk")==0);
 assert(get("new.vpk")==1&&get("split_dir.vpk")==1&&get("workshop/88.vpk")==1&&get("valid")==1);
 assert(get("split_000.vpk")==-1&&get("invalid")==-1&&get("missing.vpk")==-1&&get("workshop")==-1);
 puts("native addon reconciliation checks passed");}
"""
with tempfile.TemporaryDirectory(prefix='native_addons_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s[start:end]+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 /DTERROR test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
