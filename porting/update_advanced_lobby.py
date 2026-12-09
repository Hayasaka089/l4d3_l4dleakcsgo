from pathlib import Path
import re, json

root = Path(__file__).resolve().parents[2]
src = root / 'l4d3-csgobranch'
legacy = Path('C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src/devtools/terror')
def read(p):
    b = p.read_bytes()
    return b.decode('utf-16' if b.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig').replace('\r\n', '\n')
def write(p, s):
    p.write_text(s, encoding='utf-8', newline='\n')
def edit(rel, old, new):
    p = src / rel
    s = read(p)
    assert old in s, (rel, old[:80])
    write(p, s.replace(old, new))

names = ['SurvivorRagdolls','SurvivorSwim','InfectedSwim','CSSWeapons','FriendlyFire','SurvivorSet','FillBots']
keys = ['survivor_ragdolls','survivor_can_swin','z_can_swim','css_weapons','friendly_fire','survivor_set','fill_bots']
defaults = [0,0,0,1,1,0,1]
cpp = 'game/client/terror/gameui/mod/vadvancedgamesettings.cpp'
edit(cpp, '"SurvivorRagdolls", "SurvivorSwim", "InfectedSwim"', ', '.join('"'+n+'"' for n in names))
edit(cpp, '"survivor_ragdolls", "survivor_can_swin", "z_can_swim"', ', '.join('"'+n+'"' for n in keys))
edit(cpp, 'settings && settings->GetInt(setting, 0) ? "Enabled" : "Disabled"', 'i == 5 ? (settings && settings->GetInt(setting, 0) == 1 ? "L4D1" : settings && settings->GetInt(setting, 0) == 2 ? "L4D2" : "Default") : (settings ? settings->GetInt(setting, (i == 3 || i == 4 || i == 6) ? 1 : 0) : (i == 3 || i == 4 || i == 6)) ? "Enabled" : "Disabled"')
edit(cpp, 'char on[64], off[64], key[128];', 'char on[64], off[64], key[128];\n        const bool survivorSet = i == 5;\n        const int value = survivorSet ? (!Q_stricmp(command, "SurvivorSetL4D1") ? 1 : !Q_stricmp(command, "SurvivorSetL4D2") ? 2 : 0) : 0;')
edit(cpp, 'if (!Q_stricmp(command, on) || !Q_stricmp(command, off))', 'if (survivorSet ? (!Q_stricmp(command, "SurvivorSetDefault") || !Q_stricmp(command, "SurvivorSetL4D1") || !Q_stricmp(command, "SurvivorSetL4D2")) : (!Q_stricmp(command, on) || !Q_stricmp(command, off)))')
edit(cpp, 'SetInt(key, !Q_stricmp(command, on))', 'SetInt(key, survivorSet ? value : !Q_stricmp(command, on))')
edit(cpp, 'SetInt(updateKey, !Q_stricmp(command, on))', 'SetInt(updateKey, survivorSet ? value : !Q_stricmp(command, on))')
mm = 'matchmaking/terror/mm_framework.cpp'
edit(mm, '"game/advanced/z_can_swim",', '"game/advanced/z_can_swim", '+', '.join('"game/advanced/'+k+'"' for k in keys[3:])+',')

convars = ['terror_allow_css_weapons','terror_friendly_fire','terror_survivor_set','terror_fill_bots']
rules = 'game/shared/terror/TerrorGameRules.cpp'
decl = '\n'.join('ConVar %s("%s", "%s", FCVAR_REPLICATED | FCVAR_RELEASE, "%s", true, 0.0f, true, %s.0f);' % (c,c,d,desc,2 if k=='survivor_set' else 1) for c,k,d,desc in zip(convars,keys[3:],defaults[3:],['Allow CS:Source weapons in weapon spawns.','Allow survivor friendly fire.','Survivor set: 0=campaign, 1=L4D1, 2=L4D2.','Fill empty teams with bots.']))
edit(rules, 'REGISTER_GAMERULES_CLASS( CTerrorGameRules );', 'REGISTER_GAMERULES_CLASS( CTerrorGameRules );\n\n'+decl)
edit(rules, 'int CTerrorGameRules::GetSurvivorSet() const\n{', 'int CTerrorGameRules::GetSurvivorSet() const\n{\n\tif (terror_survivor_set.GetInt() != 0) return terror_survivor_set.GetInt();')
edit(rules, 'bool CTerrorGameRules::IsFriendlyFireOn(void) const\n{\n\treturn true;', 'bool CTerrorGameRules::IsFriendlyFireOn(void) const\n{\n\treturn terror_friendly_fire.GetBool();')
edit('game/server/terror/TerrorPlayer.cpp', 'float CTerrorPlayer::GetFriendlyFireScale(const CTakeDamageInfo& info) const\n{', '''float CTerrorPlayer::GetFriendlyFireScale(const CTakeDamageInfo& info) const
{
    CBaseEntity *friendlyAttacker = info.GetAttacker();
    if (IsSurvivor() && friendlyAttacker && friendlyAttacker != this &&
        (friendlyAttacker->GetTeamNumber() == TEAM_SURVIVOR || friendlyAttacker->GetTeamNumber() == TEAM_L4D1_SURVIVOR) &&
        TerrorGameRules() && !TerrorGameRules()->IsFriendlyFireOn()) return 0.0f;''')
edit('game/server/terror/Director.cpp', 'void CDirector::PopulateSurvivorBots( void )\n{', 'void CDirector::PopulateSurvivorBots( void )\n{\n\tConVarRef fillBots("terror_fill_bots");\n\tif ((fillBots.IsValid() && !fillBots.GetBool()) || director_no_survivor_bots.GetBool()) return;')
edit('game/server/terror/Director.cpp', 'if (TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies() && !director_allow_infected_bots.GetBool()) return;', 'ConVarRef fillBots("terror_fill_bots");\n\tif (TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies() && (!director_allow_infected_bots.GetBool() || (fillBots.IsValid() && !fillBots.GetBool()))) return;')
spawn='game/shared/terror/weapons/l4d_weapon_spawn.cpp'
edit(spawn, 'if (!selection || !selection[0]) return;', '''if (!selection || !selection[0]) return;
    ConVarRef allowCSS("terror_allow_css_weapons");
    const bool cssEnabled = !allowCSS.IsValid() || allowCSS.GetBool();
    if (!cssEnabled) {
        const char *cs[] = { "weapon_smg_mp5", "weapon_rifle_sg552", "weapon_sniper_scout", "weapon_sniper_awp" };
        const char *fallback[] = { "weapon_smg", "weapon_rifle", "weapon_hunting_rifle", "weapon_sniper_military" };
        for (int i = 0; i < ARRAYSIZE(cs); ++i)
            if (!Q_stricmp(selection, cs[i])) { m_iszSelectedWeapon = AllocPooledString(fallback[i]); return; }
    }''')
edit(spawn, 'bool allowCS=!m_noCSWeapons', 'bool allowCS=cssEnabled && !m_noCSWeapons')
stubs='game/client/terror/gameui/mod/gameui_stubs.cpp'
apply='\n'.join('                { ConVarRef value("%s", true); if (value.IsValid()) value.SetValue(clamp(settings->GetInt("game/advanced/%s", %d), 0, %d)); }' % (c,k,d,2 if k=='survivor_set' else 1) for c,k,d in zip(convars,keys[3:],defaults[3:]))
edit(stubs, '                ConVarRef survivorRagdolls', apply+'\n                ConVarRef survivorRagdolls')
norm='\n'.join('        if (!settings->FindKey("game/advanced/%s")) settings->SetInt("game/advanced/%s", %d);' % (k,k,d) for k,d in zip(keys[3:],defaults[3:]))
edit(stubs, '        const char *swimKeys[]', norm+'\n        const char *swimKeys[]')

english = dict(Title='Advanced lobby', Description='Configure your gameplay experience.', Open='Advanced lobby', Ragdolls='Survivor ragdolls', RagdollsHint='Use ragdolls for survivor corpses.', ReadOnly='Only the lobby host can change these settings.', SurvivorSwim='Survivors can swim', InfectedSwim='Infected can swim', CSSWeapons='Enable CS:Source weapons', FriendlyFire='Friendly fire', SurvivorSet='Choose survivor set', FillBots='Fill teams with bots', Default='Default (campaign)', L4D1='L4D1 Survivors', L4D2='L4D2 Survivors')
spanish = dict(Title='Lobby avanzado', Description='Configura la experiencia de juego.', Open='Lobby avanzado', Ragdolls='Cuerpos físicos de supervivientes', RagdollsHint='Usar física en los cuerpos de supervivientes.', ReadOnly='Solo el anfitrión puede cambiar estos ajustes.', SurvivorSwim='Los supervivientes pueden nadar', InfectedSwim='Los infectados pueden nadar', CSSWeapons='Habilitar armas de CS:Source', FriendlyFire='Fuego amigo', SurvivorSet='Elegir supervivientes', FillBots='Rellenar equipos con bots', Default='Default (según la campaña)', L4D1='Supervivientes de L4D1', L4D2='Supervivientes de L4D2')
audit={}
for resource in [src/'runtime/left4dead3/resource', root/'game/left4dead3/resource']:
    ui=resource/'UI/l4d360ui'
    old=read(ui/'advancedgamesettings.res')
    # Use existing control definitions, keeping the native dropdown styling.
    blocks=[]
    for i,n in enumerate(names):
        prev='Drp'+names[i-1] if i else 'BtnBack'
        nex='Drp'+names[i+1] if i+1<len(names) else 'BtnBack'
        blocks.append(''' "Drp%s" { "ControlName" "DropDownMenu" "fieldName" "Drp%s" "xpos" "c-200" "ypos" "%d" "wide" "400" "tall" "20" "visible" "1" "enabled" "1" "navUp" "%s" "navDown" "%s"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "400" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_%s" "style" "DropDownButton" "AllCaps" "1" "command" "Flm%s" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "Flm%s" { "ControlName" "FlyoutMenu" "fieldName" "Flm%s" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvanced%s.res" "OnlyActiveUser" "1" }
''' % (n,n,105+i*23,prev,nex,'Ragdolls' if i==0 else n,n,n,n,n.lower()))
        opts=[('Default','#L4D360UI_LobbyAdvanced_Default'),('L4D1','#L4D360UI_LobbyAdvanced_L4D1'),('L4D2','#L4D360UI_LobbyAdvanced_L4D2')] if n=='SurvivorSet' else [('Enabled','#L4D360UI_MP_On'),('Disabled','#L4D360UI_MP_Off')]
        fly='"Resource/UI/L4D360UI/DropDownAdvanced%s.res"\n{\n"PnlBackground" { "ControlName" "Panel" "wide" "230" "tall" "%d" "paintbackground" "1" "paintborder" "1" }\n'%(n,len(opts)*20+5)
        for j,(suffix,label) in enumerate(opts):
            fly+='"Btn%d" { "ControlName" "L4D360HybridButton" "fieldName" "Btn%d" "xpos" "0" "ypos" "%d" "wide" "224" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn%d" "navDown" "Btn%d" "labelText" "%s" "style" "FlyoutMenuButton" "command" "%s%s" "OnlyActiveUser" "1" }\n'%(j,j,j*20,(j-1)%len(opts),(j+1)%len(opts),label,n,suffix)
        write(ui/('dropdownadvanced'+n.lower()+'.res'),fly+'}\n')
    tail=old[old.index(' "LblReadOnly"'):].replace('"220"','"270"').replace('"275"','"310"').replace('"DrpInfectedSwim"','"DrpFillBots"')
    write(ui/'advancedgamesettings.res',old[:old.index(' "DrpSurvivorRagdolls"')]+''.join(blocks)+tail)
    for language in ['english','spanish','latam']:
        p=resource/('l4d360ui_'+language+'.txt')
        b=p.read_bytes(); enc='utf-16' if b.startswith(b'\xff\xfe') else 'utf-8'
        s=read(p); existing={m.group(1).lower() for m in re.finditer(r'^\s*"([^"\n]+)"\s+"',s,re.M)}
        additions={}
        for folder in ['retail_ui_install/resource','menu_resources/resource','high_gore_update/resource']:
            source=legacy/folder/p.name
            if source.exists():
                for m in re.finditer(r'^\s*"([^"\n]+)"\s+"((?:[^"\\\n]|\\.)*)"',read(source),re.M):
                    if m.group(1).lower() not in existing and m.group(1).startswith('L4D360UI_'):
                        additions[m.group(1)]=m.group(2); existing.add(m.group(1).lower())
        translations=english if language=='english' else spanish
        additions.update({'L4D360UI_LobbyAdvanced_'+k:v for k,v in translations.items()})
        additions.update({'L4D360UI_MP_On':'On' if language=='english' else 'Activado','L4D360UI_MP_Off':'Off' if language=='english' else 'Desactivado'})
        for k,v in additions.items():
            pattern=r'(?m)^(\s*"'+re.escape(k)+r'"\s+)"(?:[^"\\\n]|\\.)*"'
            if re.search(pattern,s,re.I): s=re.sub(pattern,lambda m:m.group(1)+'"'+v+'"',s,flags=re.I)
            else:
                pos=s.rfind('}',0,s.rfind('}'))
                s=s[:pos]+'\t\t"'+k+'" "'+v+'"\n'+s[pos:]
        p.write_text(s,encoding=enc,newline='\n')
        audit[str(p.relative_to(root))]=len(additions)
write(src/'porting/advanced_lobby_update.json',json.dumps(audit,indent=2))
print(json.dumps(audit,indent=2))
