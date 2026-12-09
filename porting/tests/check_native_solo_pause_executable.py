"""Execute the actual pause admission, server state and UI dispatch fragments."""
from pathlib import Path
import hashlib
import re
import subprocess
import sys
import tempfile

import pefile

ROOT = Path(__file__).resolve().parents[2]
STEAM = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import LAYERS, read_pack, tokens_with_lines

retail = {}
for layer in LAYERS:
    retail.update(read_pack(STEAM / layer / 'pak01_dir.vpk',
                            lambda key: key == 'scripts/gamemodes.txt'))
tokens = [t for t, _ in tokens_with_lines(retail['scripts/gamemodes.txt'].decode(errors='replace'))]

def mode_fields(name):
    # Read only depth-one fields; nested convar blocks contain unquoted
    # decimal values, which the VScript tokenizer deliberately splits.
    i = tokens.index('"' + name + '"') + 1
    assert tokens[i] == '{'
    depth = 0
    result = {}
    while i < len(tokens):
        token = tokens[i]
        if token == '{': depth += 1
        elif token == '}':
            depth -= 1
            if not depth: return result
        elif depth == 1 and token.strip('"') in ('maxplayers', 'base'):
            result[token.strip('"')] = tokens[i+1].strip('"')
            i += 1
        i += 1
    raise AssertionError(name)

modes = {name: mode_fields(name) for name in ('coop','realism','versus','mutation1','mutation17')}
for name, slots in [('coop',4), ('realism',4), ('versus',8), ('mutation1',1), ('mutation17',1)]:
    assert int(modes[name]['maxplayers']) == slots, (name, modes[name])

native_path = STEAM / 'bin/engine.dll'
native = pefile.PE(str(native_path))
base = native.OPTIONAL_HEADER.ImageBase
assert native.get_data(0x1037e5c0-base, 15).lower().startswith(b'system/network\0')
assert native.get_data(0x1037d180-base, 8) == b'offline\0'
assert native.get_data(0x10133c60-base, 7) == bytes.fromhex('803d8056641000')
assert native.get_data(0x10122483-base, 5) == bytes.fromhex('e8d8170100')

def extract(path, signature):
    source = (ROOT / path).read_text(encoding='latin1')
    start = source.index(signature)
    opening = source.index('{', start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

single = extract('engine/baseserver.cpp', 'bool CBaseServer::IsSinglePlayerGame() const')
direct = extract('engine/sv_main.cpp', 'static bool IsTerrorDirectSoloMode()')
pausable = extract('engine/sv_main.cpp', 'bool CGameServer::IsPausable( void ) const')
setpause = extract('engine/baseserver.cpp', 'void CBaseServer::SetPaused( bool paused )')
simulating = extract('engine/sv_main.cpp', 'bool SV_IsSimulating( void )')
activated = extract('game/client/terror/gameui/gameui_interface.cpp', 'void CGameUI::OnGameUIActivated()')
hidden = extract('game/client/terror/gameui/gameui_interface.cpp', 'void CGameUI::OnGameUIHidden()')
engine_activated = extract('engine/vgui_baseui_interface.cpp', 'void CEngineVGui::ActivateGameUI()')
engine_toggle = re.search(r'#if defined\( CSTRIKE15 \)[\s\S]*?\n#endif', engine_activated)[0]
open_menu = activated[activated.index('if ( IsInLevel()'):activated.index('SetSavedThisMenuSession')].strip()
close_menu = re.search(r'engine->ClientCmd_Unrestricted\( "unpause nomsg" \);', hidden)[0]

entries = []
for name in ('coop','realism','versus','mutation1','mutation17'):
    entry = modes[name]
    entries.append('{"%s", %s, "%s"}' % (name, entry['maxplayers'], entry.get('base','')))
entries.extend(['{"inherited", -1, "mutation17"}', '{"cycle", -1, "cycle"}', '{"override", 4, "mutation1"}'])

cpp = r'''
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define TERROR 1
#define CSTRIKE15 1
#define Q_stricmp _stricmp
#ifndef _WIN32
#undef Q_stricmp
#define Q_stricmp strcasecmp
#endif
struct Mode { const char *name; int slots; const char *base; };
static Mode modes[] = { MODE_ENTRIES };
struct KeyValues {
 const char *network; const Mode *mode;
 KeyValues(const char *n=""):network(n),mode(0){}
 const char *GetString(const char *key,const char *fallback) const {
  if(!strcmp(key,"system/network"))return network;
  if(!strcmp(key,"base")&&mode)return mode->base;
  return fallback;
 }
 int GetInt(const char *key,int fallback)const{return mode&&!strcmp(key,"maxplayers")?mode->slots:fallback;}
 struct AutoDelete { KeyValues *p; AutoDelete(KeyValues *v):p(v){} ~AutoDelete(){delete p;} operator KeyValues*(){return p;} };
};
struct IMatchSession { KeyValues *settings; KeyValues *GetSessionSettings(){return settings;} };
struct Framework { IMatchSession *session; IMatchSession *GetMatchSession(){return session;} } framework;
Framework *g_pMatchFramework=&framework;
int filesystem; int *g_pFileSystem=&filesystem;
struct CUtlString { char s[80]; CUtlString(const char *v){strcpy(s,v);} const char *Get(){return s;} CUtlString&operator=(const char *v){strcpy(s,v);return *this;} };
bool IsTerrorModeName(const char *v){return v&&*v;}
void LoadTerrorModeCatalog(int*,KeyValues*){}
KeyValues *LoadTerrorModeDefinition(int*,KeyValues*,const char *name){for(auto &m:modes)if(!strcmp(m.name,name)){auto *k=new KeyValues;k->mode=&m;return k;}return 0;}
static const char *modeName="coop";
struct ConVarRef { ConVarRef(const char*,bool){} bool IsValid(){return true;} const char *GetString(){return modeName;} };
struct CV { int value; int GetInt()const{return value;} bool GetBool()const{return value!=0;} };
CV sv_pausable={0},sv_pausable_dev={1},sv_pausable_dev_ds={0},developer={0};
struct ServerGameClients { int maxHumans; int GetMaxHumanPlayers(){return maxHumans;} } clients={4},*serverGameClients=&clients;
enum State { ss_dead,ss_loading,ss_active,ss_paused };
struct CSVCMsg_SetPause_t { bool paused; void set_paused(bool b){paused=b;} };
struct CBaseServer {
 State m_State=ss_active; bool dedicated=false; int m_nMaxclients=32; int broadcasts=0;
 bool IsDedicated()const{return dedicated;} bool IsSinglePlayerGame()const;
 bool IsActive()const{return m_State==ss_active||m_State==ss_paused;}
 bool IsPaused()const{return m_State==ss_paused;}
 bool IsMultiplayer()const{return m_nMaxclients>1;}
 virtual bool IsPausable()const=0; void SetPaused(bool);
 void BroadcastMessage(CSVCMsg_SetPause_t &m){assert(m.paused==IsPaused());++broadcasts;}
};
struct CGameServer: CBaseServer {bool IsPausable()const; bool IsPlayingSoloAgainstBots()const{return true;}} sv;
bool NET_IsDedicated(){return sv.dedicated;}
bool g_LostVideoMemory=false; bool Con_IsVisible(){return false;}
struct LocalClient {bool IsActive(){return true;}} localClient;
LocalClient &GetBaseLocalClient(){return localClient;}
struct EngineUI {bool ShouldPause(){return false;}} ui;
EngineUI *EngineVGui(){return &ui;}
SINGLE
DIRECT
PAUSABLE
SETPAUSE
SIMULATING
struct MenuPanel {bool loading=false; bool IsLevelLoading(){return loading;}} panel;
MenuPanel *TryGetUiBaseModPanelClass(){return &panel;}
bool IsInLevel(){return sv.IsActive();}
struct Engine {bool IsDrawingLoadingImage(){return panel.loading;} void ClientCmd_Unrestricted(const char *cmd){if(!strcmp(cmd,"setpause nomsg"))sv.SetPaused(true);else if(!strcmp(cmd,"unpause nomsg"))sv.SetPaused(false);else assert(false);}} engineObject,*engine=&engineObject;
int Cbuf_GetCurrentPlayer(){return 0;}
void Cbuf_AddText(int,const char *cmd){assert(!strcmp(cmd,"pause\n"));if(sv.IsPausable())sv.SetPaused(!sv.IsPaused());}
void OpenMenu(){
 OPEN_MENU
 ENGINE_TOGGLE
}
void CloseMenu(){ CLOSE_MENU }
void check(bool expected){assert(sv.IsPausable()==expected);OpenMenu();assert(sv.IsPaused()==expected);assert(SV_IsSimulating()!=expected);CloseMenu();assert(!sv.IsPaused());assert(SV_IsSimulating());}
int main(){
 KeyValues offline("offline"),live("LIVE"),lan("LAN"); IMatchSession session={&offline}; framework.session=&session;
 // Coop/Realism offline retain the engine capacity, independent of survivor_limit.
 check(true); modeName="realism";check(true); modeName="mutation1";clients.maxHumans=1;check(true);
 session.settings=&live;check(false);session.settings=&lan;check(false);
 sv.m_nMaxclients=1;check(false);sv.m_nMaxclients=32;
 session.settings=&offline;sv.dedicated=true;check(false);sv.dedicated=false;
 framework.session=0;modeName="coop";check(false);modeName="realism";check(false);
 modeName="mutation1";check(true);modeName="mutation17";check(true);modeName="inherited";check(true);
 modeName="override";check(false);modeName="cycle";check(false);modeName="missing";check(false);
 modeName="mutation1";sv.dedicated=true;check(false);sv.dedicated=false;
 // Repeated opens/closes, loading, session switch while paused and disconnect.
 framework.session=&session;OpenMenu();assert(sv.IsPaused());OpenMenu();assert(sv.IsPaused());
 session.settings=&live;CloseMenu();assert(!sv.IsPaused());check(false);
 session.settings=&offline;panel.loading=true;OpenMenu();assert(!sv.IsPaused());panel.loading=false;
 OpenMenu();sv.m_State=ss_loading;CloseMenu();assert(sv.m_State==ss_loading);
 sv.m_State=ss_active;check(true);sv.m_State=ss_dead;OpenMenu();CloseMenu();assert(sv.m_State==ss_dead);
 sv.m_State=ss_active;session.settings=&live;sv_pausable.value=1;check(true);sv_pausable.value=0;check(false);
 assert(sv.m_nMaxclients==32);puts("PASS: offline and authored solo mode admission, actual menu commands/server pause and simulation transitions");
}
'''
for key, value in [('MODE_ENTRIES', ','.join(entries)), ('SINGLE',single), ('DIRECT',direct), ('PAUSABLE',pausable), ('SETPAUSE',setpause), ('SIMULATING',simulating), ('OPEN_MENU',open_menu), ('ENGINE_TOGGLE',engine_toggle), ('CLOSE_MENU',close_menu)]:
    cpp = re.sub(r'\b'+key+r'\b',lambda _:value,cpp)
with tempfile.TemporaryDirectory(prefix='solo_pause_') as d:
    source = Path(d)/'test.cpp'
    exe = Path(d)/'test.exe'
    source.write_text(cpp,encoding='utf-8')
    subprocess.run(['clang++','-std=c++17',str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Steam engine SHA256:',hashlib.sha256(native_path.read_bytes()).hexdigest())
