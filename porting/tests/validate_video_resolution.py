"""Non-build resolution initialization and resource regression checks."""
from source_text import SourceText
from pathlib import Path
import json, re
src=Path(__file__).resolve().parents[2]
code=SourceText((src/'game/client/terror/gameui/mod/vvideo.cpp').read_text(encoding='utf-8'))
activate=code[code.index('void Video::Activate('):code.index('void Video::OnThink()')]
assert 'PrepareResolutionList();' in activate
assert activate.index('PrepareResolutionList();')<activate.index('m_bControlsReady = true;')
assert 'if (m_nNumResolutionModes == 0)' not in activate
prepare=code[code.index('void Video::PrepareResolutionList()'):code.index('void Video::ApplyChanges()')]
for required in ['candidates.AddToTail(current);','aspectMenu->SetDynamicContents(true);',
                 'button->SetEnabled(supported[i]);','if (!modes.Count())',
                 'm_drpResolution->SetEnabled(true);']:
    assert required in prepare
apply=code[code.index('void Video::ApplyChanges()'):code.index('void Video::OnNotifyChildFocus(')]
assert apply.index('mat_setvideomode')<apply.index('mat_savechanges')<apply.index('host_writeconfig')

def aspect(mode):
    return min(range(3),key=lambda i:abs(mode[0]/mode[1]-(4/3,16/9,16/10)[i]))
def select(driver,active,chosen,target,limit=15):
    modes=sorted(set(m for m in driver+[active] if min(m)>0 and aspect(m)==target))
    if not modes:return [],None
    selected=min(range(len(modes)),key=lambda i:sum((a-b)**2 for a,b in zip(modes[i],chosen)))
    first=max(0,min(selected-limit//2,max(0,len(modes)-limit)))
    return modes[first:first+limit],modes[selected]
scenarios=[
    ([(640,480),(1280,720),(1920,1080),(1920,1200)],(1920,1080)),
    ([(640,480)],(1920,1080)),
    ([],(2560,1440)),
    ([(1280,720)]*3,(1600,900)),
    ([(i*160,i*90) for i in range(4,30)],(3840,2160)),
    ([(1920,1200),(1280,800)],(1920,1200))]
for driver,active in scenarios:
    modes,chosen=select(driver,active,active,aspect(active))
    assert chosen==active and active in modes
    assert len(modes)==len(set(modes)) and len(modes)<=15
assert select([(1024,768)],(1920,1080),(1920,1080),0)[1]==(1024,768)
assert select([],(1920,1080),(1920,1080),2)==([],None)
root=src.parent
for resource in [root/'game/left4dead3/resource',src/'runtime/left4dead3/resource']:
    commands=re.findall(r'"command"\s+"(_res[^"\n]+)"',SourceText((resource/'UI/l4d360ui/dropdownresolution.res').read_text()))
    assert commands==['_res'+chr(ord('0')+i) for i in range(15)]
report={'catalog_scenarios':8,'resource_command_slots':15,
        'initialization_and_save_order':'checked','compiled':False,'in_game_tested':False}
(src/'porting/video_resolution_validation.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
