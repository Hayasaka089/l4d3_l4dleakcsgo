"""Verify the actual spectator UI method consumes the same absolute clock across death states."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/client/terror/TerrorSpectatorGUI.cpp').read_text(encoding='utf-8')
begin = source.index('void CTerrorSpectatorGUI::UpdateInfectedStatus(')
end = source.index('void CTerrorSpectatorGUI::Update()', begin)
method = source[begin:end]
header = ROOT / 'game/client/terror/hud/infected_hud_state.h'
cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>
#include "infected_hud_state.h"
#define ARRAYSIZE(x) (sizeof(x)/sizeof((x)[0]))
#define V_snwprintf swprintf
enum { STATE_DEATH_ANIM=4, STATE_DEATH_WAIT_FOR_KEY=5, STATE_OBSERVER_MODE=6, SOUND_FROM_LOCAL_PLAYER=0 };
namespace vgui {
struct Panel { virtual ~Panel(){} virtual Panel* FindChildByName(const char*){return nullptr;} };
struct Label:Panel { wchar_t value[256]{}; void SetText(const wchar_t* s){wcscpy_s(value,256,s);} void SetText(const char* s){swprintf(value,256,L"%hs",s);} };
struct EditablePanel:Panel { Label label; Panel* FindChildByName(const char*) override{return &label;} };
}
struct C_ClientTerrorPlayer { int state=STATE_DEATH_ANIM, m_ghostSpawnState=0; float m_flBecomeGhostAt=999; int State_Get(){return state;} int entindex(){return 1;} };
struct C_TerrorPlayerResource { float deadline=125.8f;float GetBecomeGhostAt(int index){assert(index==1);return deadline;} } res;
C_TerrorPlayerResource* TerrorPlayerResource(){return &res;}
struct Rules { bool enabled=true,escaped=false;bool HasPlayerControlledZombies(){return enabled;}bool IsFinaleEscapeCommitted(){return escaped;} } rules;
Rules* TerrorGameRules(){return &rules;}
struct Globals { float curtime=100; } globals,*gpGlobals=&globals;
struct CLocalPlayerFilter {};
struct C_BaseEntity { static int beeps;static void EmitSound(CLocalPlayerFilter&,int,const char*){++beeps;} }; int C_BaseEntity::beeps=0;
struct Localize { const wchar_t* Find(const char*){return L"%ls";} void ConstructString(wchar_t* out,size_t bytes,const wchar_t*,int,const wchar_t* number){wcscpy_s(out,bytes/sizeof(wchar_t),number);} } localize,*g_pVGuiLocalize=&localize;
struct CTerrorSpectatorGUI { vgui::EditablePanel panel,*m_pInfectedPanel=&panel;int m_nLastRespawnSecond=-1;void UpdateInfectedStatus(C_ClientTerrorPlayer*);void UpdatePlayerLabel(vgui::Panel*,C_ClientTerrorPlayer*){}bool IsVisible(){return true;} };
''' + method + r'''
int main(){
 CTerrorSpectatorGUI gui;C_ClientTerrorPlayer player;
 gui.UpdateInfectedStatus(&player);assert(gui.panel.label.value[0]==0);
 globals.curtime=106;player.state=STATE_DEATH_WAIT_FOR_KEY;gui.UpdateInfectedStatus(&player);assert(gui.panel.label.value[0]==0);
 player.state=STATE_OBSERVER_MODE;gui.UpdateInfectedStatus(&player);assert(!wcscmp(gui.panel.label.value,L"19"));
 globals.curtime=122.5f;gui.UpdateInfectedStatus(&player);gui.UpdateInfectedStatus(&player);assert(C_BaseEntity::beeps==1);
 globals.curtime=124.2f;gui.UpdateInfectedStatus(&player);assert(!wcscmp(gui.panel.label.value,L"#L4D_pz_spawn_countdown_single"));
 globals.curtime=125.1f;gui.UpdateInfectedStatus(&player);assert(!wcscmp(gui.panel.label.value,L"#L4D_pz_spawn_spawning"));
 rules.escaped=true;gui.UpdateInfectedStatus(&player);assert(!wcscmp(gui.panel.label.value,L"#L4D_pz_survivors_escaped"));
 rules.escaped=false;res.deadline=-1;gui.UpdateInfectedStatus(&player);assert(!wcscmp(gui.panel.label.value,L"#L4D_pz_waiting_for_survivors"));
 puts("PASS: observer shows elapsed absolute resource clock, native integer countdown and terminal states");
}
'''
with tempfile.TemporaryDirectory(prefix='observer_deadline_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', '-I', str(header.parent), str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
