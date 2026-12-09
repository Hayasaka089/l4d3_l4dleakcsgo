"""Validate/generate the advanced lobby resources without building the game."""
from pathlib import Path
import re, json
root=Path(__file__).resolve().parents[2]; src=root/'l4d3-csgobranch'
def read(p):
    b=p.read_bytes();return b.decode('utf-16' if b.startswith(b'\xff\xfe') else 'utf-8-sig').replace('\r\n','\n')
cpp=read(src/'game/client/terror/gameui/mod/vadvancedgamesettings.cpp')
registry=read(src/'public/terror_advanced_options.h')
options=re.findall(r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}',registry)
assert len(options)>=22
def block(name,props,children=''):
    return ' "%s" { %s\n%s }\n'%(name,' '.join('"%s" "%s"'%(k,v) for k,v in props.items()),children)
ui='"Resource/UI/L4D360UI/AdvancedGameSettings.res"\n{\n'
ui+=block('AdvancedGameSettings',dict(ControlName='Frame',fieldName='AdvancedGameSettings',xpos=0,ypos=0,wide='f0',tall=360))
for i,(name,key,initial,maximum) in enumerate(options):
    lo=(i//7)*7;hi=min(lo+7,len(options))
    prev='Drp'+options[i-1][0] if i>lo else 'BtnPrevPage'
    nex='Drp'+options[i+1][0] if i+1<hi else 'BtnNextPage'
    button=block('BtnDropButton',dict(ControlName='L4D360HybridButton',fieldName='BtnDropButton',xpos=0,ypos=0,wide=430,tall=20,labelText='#L4D360UI_LobbyAdvanced_'+('Ragdolls' if i==0 else name),style='DropDownButton',AllCaps=0,command='Flm'+name,ActivationType=1,OnlyActiveUser=1))
    ui+=block('Drp'+name,dict(ControlName='DropDownMenu',fieldName='Drp'+name,xpos='c-215',ypos=105+(i%7)*23,wide=430,tall=20,visible=int(i<7),enabled=1,navUp=prev,navDown=nex),button)
    ui+=block('Flm'+name,dict(ControlName='FlyoutMenu',fieldName='Flm'+name,visible=0,wide=0,tall=0,zpos=4,InitialFocus='Btn0',ResourceFile='resource/UI/L4D360UI/dropdownadvanced'+name.lower()+'.res',OnlyActiveUser=1))
ui+=block('LblReadOnly',dict(ControlName='Label',fieldName='LblReadOnly',xpos='c-215',ypos=263,wide=430,tall=20,labelText='#L4D360UI_LobbyAdvanced_ReadOnly',font='Default',wrap=1))
ui+=block('LblPage',dict(ControlName='Label',fieldName='LblPage',xpos='c-215',ypos=82,wide=430,tall=18,labelText='#L4D360UI_LobbyAdvanced_Page1',font='Default'))
ui+=block('BtnPrevPage',dict(ControlName='L4D360HybridButton',fieldName='BtnPrevPage',xpos='c-215',ypos=286,wide=205,tall=18,labelText='#L4D360UI_LobbyAdvanced_PrevPage',AllCaps=1,style='DefaultButton',command='PrevPage',navUp='BtnBack',navDown='DrpSurvivorRagdolls',navRight='BtnNextPage'))
ui+=block('BtnNextPage',dict(ControlName='L4D360HybridButton',fieldName='BtnNextPage',xpos='c+10',ypos=286,wide=205,tall=18,labelText='#L4D360UI_LobbyAdvanced_NextPage',AllCaps=1,style='DefaultButton',command='NextPage',navUp='DrpFillBots',navDown='BtnBack',navLeft='BtnPrevPage'))
ui+=block('BtnBack',dict(ControlName='L4D360HybridButton',fieldName='BtnBack',xpos='c-215',ypos=315,wide=240,tall=18,labelText='#L4D360UI_Back',AllCaps=1,style='RedButton',command='Back',navUp='BtnNextPage',navDown='BtnPrevPage'))+'}\n'

# A small strict KeyValues reader catches broken blocks, missing values and
# duplicate sibling controls, rather than merely counting braces.
def parse(text):
    tokens=re.findall(r'"((?:[^"\\]|\\.)*)"|([{}])',re.sub(r'//[^\n]*','',text))
    words=[a if a else b for a,b in tokens]; index=0
    def group(nested=False):
        nonlocal index
        result=[]
        while index<len(words):
            key=words[index];index+=1
            if key=='}':
                assert nested,'Unexpected closing brace';return result
            assert key!='{'
            assert index<len(words),'Missing value for '+key
            value=words[index];index+=1
            if value=='{':value=group(True)
            else:assert value!='}','Missing value for '+key
            result.append((key,value))
        assert not nested,'Unclosed block'
        return result
    return group()
report={}
for resource in [src/'runtime/left4dead3/resource',root/'game/left4dead3/resource']:
    base=resource/'UI/l4d360ui';ui=read(base/'advancedgamesettings.res')
    ast=parse(ui);controls=ast[0][1];names=[k for k,v in controls]
    assert len(names)==len(set(names)), 'Duplicate control'
    flyouts=[read(base/'dropdownadvancedcategory.res')];parse(flyouts[0]);commands=set()
    categories=re.findall(r'"command"\s+"Category(\d+)"',flyouts[0])
    assert categories==list(map(str,range(6))),categories
    for name,key,initial,maximum in options:
        p=base/('dropdownadvanced'+name.lower()+'.res');s=read(p);parse(s);flyouts.append(s)
        cmds=re.findall(r'"command"\s+"([^"\n]+)"',s);assert len(cmds)==int(maximum)+2,(name,cmds)
        commands.update(cmds)
    for lang in [p.stem.removeprefix('l4d360ui_') for p in resource.glob('l4d360ui_*.txt')]:
        text=read(resource/('l4d360ui_'+lang+'.txt'));parse(text)
        if lang.startswith('tu_'):
            text += '\n' + read(resource/('l4d360ui_'+lang[3:]+'.txt'))
        tokens={m.lower() for m in re.findall(r'^\s*"(L4D360UI_[^"\n]+)"\s+"',text,re.M)}
        refs=set(re.findall(r'#(L4D360UI_\w+)',ui+'\n'.join(flyouts)+cpp))
        refs.discard('L4D360UI_LobbyAdvanced_Page')
        refs.update('L4D360UI_LobbyAdvanced_Page'+str(page) for page in range(1,(len(options)+6)//7+1))
        assert all(r.lower() in tokens for r in refs),[r for r in refs if r.lower() not in tokens]
    report[str(resource.relative_to(root))]={'options':len(options),'categories':len(categories),'flyout_commands':len(commands),'languages':sorted(p.stem.removeprefix('l4d360ui_') for p in resource.glob('l4d360ui_*.txt')),'keyvalues':'valid','localization_refs':'resolved'}
report['compiled']=False
(src/'porting/advanced_lobby_validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
