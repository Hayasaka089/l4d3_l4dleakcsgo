"""Execute the actual Survival row name/avatar update blocks against mock controls.
Retail layout checks use CRC-verified Steam VPK payloads, not copied fixtures.
"""
from pathlib import Path
import re, sys, subprocess, tempfile
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack
steam = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
paths = {'resource/ui/survivalmodescoreboard.res', 'resource/ui/survivalmodescoreboardentry.res', 'resource/ui/fullscreensurvivalmodescoreboard.res'}
assets = {}
for layer in ('left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2', 'left4dead2_dlc3', 'update'):
    assets.update(read_pack(steam / layer / 'pak01_dir.vpk', lambda k: k in paths))
assert paths <= assets.keys()
for path, controls in [('resource/ui/survivalmodescoreboardentry.res', {'SurvivorName': 'Label', 'SurvivorAvatar': 'CAvatarImagePanel', 'SurvivorTime': 'Label', 'SurvivorMedal': 'CIconPanel'}), ('resource/ui/survivalmodescoreboard.res', {f'Survivor{i}Entry': 'CScoreboardEntry' for i in range(1,5)}), ('resource/ui/fullscreensurvivalmodescoreboard.res', {'CSurvivalModeScoreboard':'CSurvivalModeScoreboard'})]:
    for name, kind in controls.items():
        assert re.search(r'"'+name+r'"\s*\{\s*"ControlName"\s*"'+kind+r'"', assets[path].decode('latin1'), re.I), (path,name,kind)
source = (ROOT/'game/client/terror/SurvivalModeScoreboard.cpp').read_text()
def block(start):
    i = source.index(start); j = source.index('{',i); depth = 1; k = j+1
    while depth:
        depth += (source[k]=='{')-(source[k]=='}'); k+=1
    return source[i:k]
name = block('if ( vgui::Label *label = dynamic_cast<vgui::Label *>( row->FindChildByName( "SurvivorName" ) ) )')
avatar = block('if ( !entry.avatarBound )')
identity = re.search(r'if \( entry.index != i \|\| entry.userID != userID \)\s*entry.avatarBound = false;', source).group(0)
program = r'''
#include <assert.h>
#include <windows.h>
#include <wchar.h>
#define MAX_PLAYER_NAME_LENGTH 128
void V_UTF8ToUnicode(const char* s,wchar_t* d,size_t bytes) { assert(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, d, int(bytes/sizeof(wchar_t)))>0); }
namespace vgui { struct Panel {virtual ~Panel()=default;}; struct Label:Panel {wchar_t text[128]{}; void SetText(const wchar_t* s){wcscpy_s(text,128,s);}}; }
struct Row {vgui::Label label; vgui::Panel* FindChildByName(const char*){return &label;}};
struct Entry {int index=2,userID=10; bool avatarBound=false; const char* name=u8"#Jos\u00e9";};
struct Avatar {int bound=99, clears=0; void ClearAvatar(){bound=0;++clears;} void SetPlayerByIndex(int i){bound=i;}};
struct Resource {bool connected=true; int uid=10; bool IsConnected(int){return connected;} int GetUserID(int){return uid;}};
struct player_info_t {int userID;};
struct Engine {bool available=true; int uid=10; bool GetPlayerInfo(int,player_info_t* p){p->userID=uid;return available;}};
void update(Entry& entry, Row* row, Avatar* avatar, Resource* resource, Engine* engine){
''' + name + '\n' + avatar + r'''
}
void identity(Entry& entry,int i,int userID){
''' + identity + r'''
entry.index=i; entry.userID=userID;
}
int main(){ Entry e; Row r; Avatar a; Resource p; Engine g;
update(e,&r,&a,&p,&g); assert(wcscmp(r.label.text,L"#Jos\u00e9")==0 && a.bound==2 && e.avatarBound);
identity(e,2,11); assert(!e.avatarBound); p.uid=11;
update(e,&r,&a,&p,&g); assert(a.bound==0 && !e.avatarBound);
g.available=false; g.uid=11; update(e,&r,&a,&p,&g); assert(a.bound==0 && !e.avatarBound);
g.available=true; update(e,&r,&a,&p,&g); assert(a.bound==2 && e.avatarBound);
int clears=a.clears; p.connected=false; update(e,&r,&a,&p,&g); assert(a.bound==2 && a.clears==clears);
identity(e,3,12); update(e,&r,&a,&p,&g); assert(a.bound==0 && !e.avatarBound);
}
'''
with tempfile.TemporaryDirectory() as t:
    cpp=Path(t)/'test.cpp'; exe=Path(t)/'test.exe'; cpp.write_text(program, encoding='utf-8')
    subprocess.run(['clang++','-std=c++17',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: Steam Survival scoreboard control types; extracted production blocks preserve UTF-8 literal names, reject stale identities, retry late player info, preserve bound disconnected record avatars')

