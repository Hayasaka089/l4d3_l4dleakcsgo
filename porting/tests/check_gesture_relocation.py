"""Run actual gesture reset/rebind functions against relocated overlay storage."""
from pathlib import Path
import subprocess, tempfile
ROOT = Path(__file__).resolve().parents[2]
src = (ROOT/'game/shared/Multiplayer/multiplayer_animstate.cpp').read_text(encoding='latin1')
def function(signature):
 start = src.index(signature); opening = src.index('{', start); depth = 1; end = opening + 1
 while depth:
  depth += (src[end] == '{') - (src[end] == '}'); end += 1
 return src[start:end]
prefix = r"""
#include <cassert>
#include <vector>
#include <cstdio>
#define Assert assert
const int GESTURE_SLOT_COUNT=3, GESTURE_SLOT_INVALID=-1, ACT_INVALID=-1;
struct CAnimationLayer { int order=0; void SetOrder(int n) { order=n; } };
struct CBaseAnimatingOverlay { enum { MAX_OVERLAYS=15 }; };
struct CBasePlayer { std::vector<CAnimationLayer> layers; int GetNumAnimOverlays() { return (int)layers.size(); } CAnimationLayer* GetAnimOverlay(int i) { return &layers[i]; } };
struct GestureSlot_t { CAnimationLayer* m_pAnimLayer=nullptr; int m_iGestureSlot=0, m_iActivity=0; bool m_bAutoKill=true, m_bActive=true; };
struct Slots : std::vector<GestureSlot_t> { bool IsValidIndex(int i) { return i>=0 && i<(int)size(); } };
struct CMultiPlayerAnimState { CBasePlayer* player; Slots m_aGestureSlots; CBasePlayer* GetBasePlayer() { return player; } bool VerifyAnimLayerInSlot(int); void ResetGestureSlot(int); };
"""
tests = r"""
int main() {
 CBasePlayer player; player.layers.resize(3);
 CMultiPlayerAnimState state; state.player=&player; state.m_aGestureSlots.resize(3);
 for(int i=0;i<3;++i) state.m_aGestureSlots[i].m_pAnimLayer=&player.layers[i];
 auto old=std::move(player.layers); player.layers.resize(3);
 for(auto &layer:old) layer.order=42;
 state.ResetGestureSlot(1);
 assert(player.layers[1].order==15 && old[1].order==42);
 assert(state.m_aGestureSlots[1].m_pAnimLayer==&player.layers[1]);
 assert(!state.m_aGestureSlots[1].m_bActive);
 player.layers.clear(); state.ResetGestureSlot(0);
 assert(state.m_aGestureSlots[0].m_pAnimLayer==nullptr);
 state.ResetGestureSlot(-1); state.ResetGestureSlot(99);
 puts("gesture relocation checks passed");
}
"""
with tempfile.TemporaryDirectory(prefix='gesture_',dir=ROOT/'porting/tests') as folder:
 work=Path(folder); (work/'test.cpp').write_text(prefix+function('bool CMultiPlayerAnimState::VerifyAnimLayerInSlot(int slot)')+function('void CMultiPlayerAnimState::ResetGestureSlot( int iGestureSlot )')+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
 command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 /DTERROR test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
