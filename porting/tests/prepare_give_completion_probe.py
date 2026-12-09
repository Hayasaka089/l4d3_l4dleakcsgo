"""Extract production give completion into a controlled registry/filesystem test."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
source = (root / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')

def block(signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

table = block('const char *const s_weaponNames[]') + ';'
functions = '\n'.join(block(signature) for signature in (
    'static void AddTerrorGiveSuggestion(', 'static int CompareTerrorGiveSuggestions(', 'int TerrorGiveCompletion('))
test = r'''
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <set>
#define COMMAND_COMPLETION_MAXITEMS 64
#define COMMAND_COMPLETION_ITEM_LENGTH 64
#define ARRAYSIZE(a) (sizeof(a)/sizeof(a[0]))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define Q_stricmp _stricmp
#define Q_strnicmp _strnicmp
#define Q_strlen strlen
#define Q_snprintf snprintf
#define CHECK(x) do { if(!(x)) {printf("FAILED %s at %d\n",#x,__LINE__);return 1;} } while(0)
void V_StripExtension(const char *src,char *dst,int size) {
 snprintf(dst,size,"%s",src);char *dot=strrchr(dst,'.');if(dot)*dot=0;
}
struct CUtlString {
 std::string text; CUtlString(const char *v):text(v){}
 const char *String() const{return text.c_str();}
};
template<class T>struct CUtlVector {
 std::vector<T> data;
 int Count()const{return int(data.size());}
 void AddToTail(T value){data.push_back(value);}
 T &operator[](int i){return data[i];}
 void Sort(int(*compare)(const T*,const T*)) {
  std::sort(data.begin(),data.end(),[&](const T&a,const T&b){return compare(&a,&b)<0;});
 }
};
struct Factory {
 std::set<std::string> names;
 void *FindFactory(const char *name){return names.count(name)?this:NULL;}
}factory;
Factory *EntityFactoryDictionary(){return &factory;}
typedef int FileFindHandle_t;
enum {FILESYSTEM_INVALID_FIND_HANDLE=-1};
struct Files {
 std::vector<std::string> names;
 const char *FindFirstEx(const char*,const char*,int *h){*h=0;return names.empty()?NULL:names[0].c_str();}
 const char *FindNext(int &h){++h;return h<int(names.size())?names[h].c_str():NULL;}
 void FindClose(int){}
}files;
Files *filesystem=&files;
typedef int MeleeWeaponInfoHandle_t;
struct CMeleeWeaponInfo {const char *m_szClassName;};
struct CMeleeWeaponInfoStore {
 std::vector<CMeleeWeaponInfo> entries={{"katana"},{"fireaxe"}};
 int GetFirstIndex(){return entries.empty()?-1:0;}
 int GetInvalidIndex(){return -1;}
 int GetNextIndex(int i){return ++i<int(entries.size())?i:-1;}
 const CMeleeWeaponInfo *GetMeleeWeaponInfo(int i){return &entries[i];}
}store;
CMeleeWeaponInfoStore *GetMeleeWeaponInfoStore(){return &store;}
''' + table + '\n' + functions + r'''
bool Has(char commands[64][64],int count,const char *expected){for(int i=0;i<count;++i)if(!strcmp(commands[i],expected))return true;return false;}
int main(){
 factory.names={"weapon_ammo_pack","weapon_pistol","weapon_adrenaline","weapon_melee","weapon_custom"};
 files.names={"weapon_ammo_pack.txt","weapon_custom.txt","weapon_missing.txt","weapon_melee.txt"};
 char commands[64][64];int count=TerrorGiveCompletion("give ",commands);
 CHECK(Has(commands,count,"give ammo_pack")&&Has(commands,count,"give health")&&Has(commands,count,"give katana")&&Has(commands,count,"give custom"));
 CHECK(!Has(commands,count,"give melee")&&!Has(commands,count,"give missing"));
 for(int i=1;i<count;++i)CHECK(strcmp(commands[i-1],commands[i])<0);
 count=TerrorGiveCompletion("give am",commands);CHECK(count==2&&Has(commands,count,"give ammo")&&Has(commands,count,"give ammo_pack"));
 count=TerrorGiveCompletion("GIVE\tAM",commands);CHECK(count==2);
 count=TerrorGiveCompletion("give weapon_am",commands);CHECK(count==1&&Has(commands,count,"give weapon_ammo_pack"));
 CHECK(TerrorGiveCompletion(NULL,commands)==0&&TerrorGiveCompletion("gi",commands)==0&&TerrorGiveCompletion("giver",commands)==0);
 for(int i=0;i<100;++i){char name[80];snprintf(name,sizeof(name),"weapon_custom_%03d",i);factory.names.insert(name);files.names.push_back(std::string(name)+".txt");}
 CHECK(TerrorGiveCompletion("give ",commands)==64);
 printf("PASS production completion: ammo_pack, prefix, case, melee/custom scripts, duplicates, sorting and 64-result limit.\n");
}
'''
(root / 'porting/build_validation/give_completion_probe.cpp').write_text(test)
print('Generated production give completion probe.')
