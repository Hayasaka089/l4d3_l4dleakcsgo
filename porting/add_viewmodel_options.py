from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
translations = {
'english': ('Weapon hand','Right','Left','HL2 weapon sway'),
'spanish': ('Mano del arma','Derecha','Izquierda','Balanceo del arma de HL2'),
'latam': ('Mano del arma','Derecha','Izquierda','Balanceo del arma de HL2'),
'brazilian': ('Mão da arma','Direita','Esquerda','Balanço da arma do HL2'),
'portuguese': ('Mão da arma','Direita','Esquerda','Balanço da arma do HL2'),
'french': ('Main de l’arme','Droite','Gauche','Balancement de l’arme HL2'),
'german': ('Waffenhand','Rechts','Links','HL2-Waffenschwanken'),
'italian': ('Mano dell’arma','Destra','Sinistra','Oscillazione arma HL2'),
'russian': ('Рука с оружием','Правая','Левая','Покачивание оружия HL2'),
'ukrainian': ('Рука зі зброєю','Права','Ліва','Погойдування зброї HL2'),
'polish': ('Ręka z bronią','Prawa','Lewa','Kołysanie broni HL2'),
'czech': ('Ruka se zbraní','Pravá','Levá','Pohupování zbraně HL2'),
'slovak': ('Ruka so zbraňou','Pravá','Ľavá','Pohupovanie zbrane HL2'),
'danish': ('Våbenhånd','Højre','Venstre','Våbensving fra HL2'),
'dutch': ('Wapenhand','Rechts','Links','Wapenbeweging uit HL2'),
'finnish': ('Asekäsi','Oikea','Vasen','HL2-aseheilunta'),
'swedish': ('Vapenhand','Höger','Vänster','Vapensvaj från HL2'),
'norwegian': ('Våpenhånd','Høyre','Venstre','Våpensvai fra HL2'),
'hungarian': ('Fegyvertartó kéz','Jobb','Bal','HL2 fegyverlengés'),
'romanian': ('Mâna armei','Dreapta','Stânga','Balansul armei HL2'),
'bulgarian': ('Ръка с оръжие','Дясна','Лява','Поклащане на оръжието HL2'),
'greek': ('Χέρι όπλου','Δεξί','Αριστερό','Ταλάντωση όπλου HL2'),
'turkish': ('Silah eli','Sağ','Sol','HL2 silah salınımı'),
'japanese': ('武器を持つ手','右','左','HL2風の武器の揺れ'),
'korean': ('무기를 드는 손','오른손','왼손','HL2 무기 흔들림'),
'koreana': ('무기를 드는 손','오른손','왼손','HL2 무기 흔들림'),
'schinese': ('持枪手','右手','左手','HL2武器摆动'),
'tchinese': ('持槍手','右手','左手','HL2武器擺動'),
'thai': ('มือที่ถืออาวุธ','ขวา','ซ้าย','การแกว่งอาวุธแบบ HL2'),
'vietnamese': ('Tay cầm vũ khí','Phải','Trái','Độ lắc vũ khí HL2'),
}
def load(path):
    raw=path.read_bytes()
    encoding='utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
    return raw.decode(encoding), encoding
def dropdown(name, y, prev, nex, label, commands, filename):
    return f'''
 "Drp{name}" {{ "ControlName" "DropDownMenu" "fieldName" "Drp{name}" "xpos" "c-270" "ypos" "{y}" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "{prev}" "navDown" "{nex}"
 "BtnDropButton" {{ "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_{label}" "tooltiptext" "#L4D360UI_MP_{label}" "AllCaps" "1" "style" "DropDownButton" "command" "Flm{name}" "ActivationType" "1" "OnlyActiveUser" "1" }} }}
 "Flm{name}" {{ "ControlName" "FlyoutMenu" "fieldName" "Flm{name}" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/{filename}" "OnlyActiveUser" "1" }}
'''
for runtime in (root.parent/'game/left4dead3', root/'runtime/left4dead3'):
    folder=runtime/'resource/UI/l4d360ui'
    path=folder/'advancemultiplayer.res'; text, enc=load(path)
    # Existing settings retain their typography and 20-pixel controls.
    for old,new in ((319,300),(347,324),(375,348),(405,372)):
        text=re.sub(r'("ypos"\s*)"'+str(old)+'"', lambda m:m[1]+f'"{new}"',text)
    text=text.replace('"navDown" "BtnDone"\n "BtnDropButton"', '"navDown" "DrpWeaponHand"\n "BtnDropButton"')
    text=text.replace('"navUp" "DrpStreamerMode"', '"navUp" "DrpViewmodelSway"')
    at=text.rfind('}')
    text=text[:at]+dropdown('WeaponHand',396,'DrpStreamerMode','DrpViewmodelSway','WeaponHand',None,'dropdownweaponhand.res')+dropdown('ViewmodelSway',420,'DrpWeaponHand','BtnDone','ViewmodelSway',None,'dropdownviewmodelsway.res')+text[at:]
    path.write_bytes(text.encode(enc))
    template, _=load(folder/'dropdowncastercamera.res')
    for file,prefix,label in [('dropdownweaponhand.res','WeaponHand','WeaponHand'),('dropdownviewmodelsway.res','ViewmodelSway','ViewmodelSway')]:
        result=template.replace('DropDownCasterCamera','DropDown'+prefix).replace('L4D360UI_MP_CasterCameraHint','L4D360UI_MP_'+label)
        if prefix=='WeaponHand':
            result=result.replace('CasterCameraEnabled','WeaponHandRight').replace('CasterCameraDisabled','WeaponHandLeft').replace('L4D360UI_MP_On','L4D360UI_MP_HandRight').replace('L4D360UI_MP_Off','L4D360UI_MP_HandLeft')
        else: result=result.replace('CasterCameraEnabled','ViewmodelSwayEnabled').replace('CasterCameraDisabled','ViewmodelSwayDisabled')
        (folder/file).write_text(result,encoding='utf-8')
    for path in (runtime/'resource').glob('l4d360ui_*.txt'):
        language=path.stem.removeprefix('l4d360ui_').removeprefix('tu_')
        assert language in translations,language
        text,enc=load(path)
        values=translations[language]
        addition=''.join(f'\n\t\t"L4D360UI_MP_{key}" "{value}"' for key,value in zip(('WeaponHand','HandRight','HandLeft','ViewmodelSway'),values))+'\n'
        at=text.rfind('}'); at=text.rfind('}',0,at)
        assert at>=0
        path.write_bytes((text[:at]+addition+text[at:]).encode(enc))
print('Two dropdowns and four translated labels installed in both runtime trees, base and TU catalogs.')
