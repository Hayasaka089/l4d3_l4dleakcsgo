"""Compare native portrait color and generate a test of production health state.

The generated C++ exercises SetHealth with dead/alive transitions, including
positive HP on a dead player. It does not launch or render the game.
"""
from pathlib import Path
import struct
import re

root = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Client/Exports/client.so_ALL_decompiled.cpp').read_text()
start = native.index('//===== FUN_00856e00')
body = native[start:native.index('//===== ', start + 15)]
assert "0xc8000100) - 1" in body and "param_1 + 0x371" in body
dead_color = ((0xffffffff & 0xc8000100) - 1) & 0xffffffff
assert struct.pack('<I', dead_color) == bytes((255, 0, 0, 200))
for file in ['teamdisplay.cpp', 'localplayerdisplay.cpp']:
    text = (root / 'game/client/terror/hud' / file).read_text()
    assert re.search(r'SetDrawColor\(.*Color\( 255, 0, 0, 200 \).*Color\( 255, 255, 255, 255 \)', text)

source = (root / 'game/client/terror/hud/healthpanel.cpp').read_text()
start = source.index('void CHealthPanel::SetHealth(')
end = source.index('//-----------------------------------------------------------------------------', start)
function = source[start:end]
test = r'''
#include <algorithm>
#include <cstdio>
#define MAX(a,b) ((a)>(b)?(a):(b))
template<class T> T clamp(T v,T lo,T hi) { return std::min(hi,std::max(lo,v)); }
struct CHealthPanel {
 bool m_bIsInfected=false,m_bDead=false;
 float m_flHealthFraction=0,m_flTempHealthFraction=0;
 int m_iCurrentHealthState=0;
 void SelectMaterialForHealthState() {}
 void Repaint() {}
 void SetHealth(int,int,int,bool,bool,bool);
};
''' + function + r'''
int main() {
 CHealthPanel panel;
 for(int hp : {-10,0,1,100,999}) for(int buffer : {0,50,100}) {
  panel.SetHealth(80,20,100,false,false,false);
  if(panel.m_bDead || panel.m_flHealthFraction!=0.8f) return 1;
  panel.SetHealth(hp,buffer,100,false,true,false);
  if(!panel.m_bDead || panel.m_flHealthFraction!=0 || panel.m_flTempHealthFraction!=0) return 2;
  panel.SetHealth(100,0,100,false,false,false);
  if(panel.m_bDead || panel.m_flHealthFraction!=1 || panel.m_iCurrentHealthState!=0) return 3;
 }
 panel.SetHealth(0,300,300,true,false,false);
 if(panel.m_flHealthFraction!=0 || panel.m_flTempHealthFraction!=1 || panel.m_bDead) return 4;
 std::puts("PASS: 15 death/give-health/respawn sequences and incap pool; native red portrait RGBA 255,0,0,200.");
}
'''
(root / 'porting/build_validation/dead_hud_behavior.cpp').write_text(test)
print('PASS native color and portrait call sites; generated production SetHealth transition test.')
