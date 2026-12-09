"""Retail spectator resource branches and executable split/overlap admission."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import read_pack

steam = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
assets = {}
keys = {'resource/ui/spectatorinfected.res', 'resource/ui/spectatorsurvivor.res',
        'resource/ui/spectator.res'}
for layer in ('left4dead2', 'left4dead2_dlc1', 'left4dead2_dlc2', 'left4dead2_dlc3', 'update'):
    assets.update(read_pack(steam / layer / 'pak01_dir.vpk', lambda k: k in keys))
assert keys <= assets.keys()
infected = assets['resource/ui/spectatorinfected.res'].decode('latin1')
for condition, value in [('if_overlap_scavenge_can', '78'), ('if_overlap_scavenge_timer', '93'),
                         ('if_split_screen_vertical', 'r100')]:
    assert re.search(r'"' + condition + r'"\s*\{\s*"ypos"\s*"' + value + r'"', infected)
for key in keys:
    label = re.search(r'"playerlabel"\s*\{(.*?)(?=\n\t"|\Z)', assets[key].decode('latin1'), re.S).group(1)
    assert not re.search(r'"font"', label, re.I), key

native = Path(r'C:\ReverseEngineering\L4D2\Steam_Win32_20261127\export\client.dll.txt')
with native.open(encoding='utf-8', errors='replace') as f:
    lines = []
    inside = False
    for line in f:
        if 'FUN_102cc950 @' in line:
            inside = True
        elif inside and '----- FUN_' in line:
            break
        if inside:
            lines.append(line)
native = ''.join(lines)
for token in ('if_split_screen_vertical', 'if_split_screen_top', 'if_split_screen_bottom',
              'if_overlap_scavenge_can', 'if_overlap_scavenge_timer', 'SpectatorTarget'):
    assert token in native, token

cpp = r'''
#include "spectator_layout_conditions.h"
#include <assert.h>
#include <stdio.h>
int main(){
 for(int split=0;split<=1;++split)for(int vertical=0;vertical<=1;++vertical)
 for(int slot=0;slot<=1;++slot)for(int timer=0;timer<=1;++timer)for(int can=0;can<=1;++can){
  const unsigned f=GetTerrorSpectatorLayoutConditions(split,vertical,slot,timer,can);
  assert(bool(f&SPEC_LAYOUT_SPLIT)==bool(split));
  assert(bool(f&SPEC_LAYOUT_VERTICAL)==bool(split&&vertical));
  assert(bool(f&SPEC_LAYOUT_HORIZONTAL)==bool(split&&!vertical));
  assert(bool(f&SPEC_LAYOUT_LEFT)==bool(split&&vertical&&slot==0));
  assert(bool(f&SPEC_LAYOUT_RIGHT)==bool(split&&vertical&&slot==1));
  assert(bool(f&SPEC_LAYOUT_TOP)==bool(split&&!vertical&&slot==0));
  assert(bool(f&SPEC_LAYOUT_BOTTOM)==bool(split&&!vertical&&slot==1));
  assert(bool(f&SPEC_LAYOUT_SCAVENGE_TIMER)==bool(timer&&(!split||vertical||slot==0)));
  assert(bool(f&SPEC_LAYOUT_SCAVENGE_CAN)==bool(!timer&&can&&(!split||(!vertical&&slot==0))));
 }
 // Actual retail infected InfectedState Y: default 14, can 78, timer 93.
 auto y=[](unsigned f){return f&SPEC_LAYOUT_SCAVENGE_TIMER?93:f&SPEC_LAYOUT_SCAVENGE_CAN?78:14;};
 assert(y(GetTerrorSpectatorLayoutConditions(false,false,0,true,true))==93);
 assert(y(GetTerrorSpectatorLayoutConditions(true,false,0,false,true))==78);
 assert(y(GetTerrorSpectatorLayoutConditions(true,false,1,true,true))==14);
 assert(y(GetTerrorSpectatorLayoutConditions(true,true,1,false,true))==14);
 assert(y(GetTerrorSpectatorLayoutConditions(false,false,0,false,false))==14);
 puts("PASS: 32 layout combinations and retail overlap Y transitions");
}
'''
with tempfile.TemporaryDirectory(prefix='spectator_layout_') as d:
    source = Path(d) / 'test.cpp'
    exe = Path(d) / 'test.exe'
    source.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', '-I', str(ROOT / 'game/client/terror/hud'),
                    str(source), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
