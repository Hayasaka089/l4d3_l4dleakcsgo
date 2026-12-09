"""One-time follow-up edits requested by the user. Never invokes a compiler."""
from pathlib import Path
import re, json

root=Path(__file__).resolve().parents[2]; src=root/'l4d3-csgobranch'
def read(p):
    b=p.read_bytes(); return b.decode('utf-16' if b.startswith(b'\xff\xfe') else 'utf-8-sig').replace('\r\n','\n')
def write(p,s): p.write_text(s,encoding='utf-8',newline='\n')
def edit(rel,old,new):
    p=src/rel;s=read(p);assert old in s,(rel,old[:80]);write(p,s.replace(old,new))
renames={
 'terror_pass_throwables':'survivor_can_pass_throwers',
 'terror_allow_incap':'survivor_can_be_incapacitated',
 'terror_allow_ledge':'survivor_can_hang',
 'terror_low_health_slow':'survivor_limp_enabled',
 'terror_permanent_death':'survivor_permanent_death',
 'terror_friendly_fire':'survivor_friendly_fire_mode',
 'terror_survivor_set':'survivor_set_override',
 'terror_allow_css_weapons':'director_allow_cs_weapons',
 'terror_fill_bots':'director_fill_teams_with_bots',
}
files=['game/shared/terror/TerrorGameRules.cpp','game/server/terror/TerrorPlayer.cpp','game/server/terror/Director.cpp','game/shared/terror/SharedTerrorPlayer.cpp','game/shared/terror/terrorgamemovement.cpp','game/shared/terror/weapons/l4d_throwables.cpp','game/shared/terror/weapons/l4d_weapon_spawn.cpp','game/client/terror/gameui/mod/gameui_stubs.cpp']
for rel in files:
    p=src/rel;s=read(p)
    for old,new in renames.items():s=s.replace(old,new)
    write(p,s)
rules='game/shared/terror/TerrorGameRules.cpp'
p=src/rules;s=read(p)
passdecl=next(line for line in s.splitlines() if line.startswith('ConVar survivor_can_pass_throwers('))
s=s.replace(passdecl+'\n','')
s=re.sub(r'^ConVar terror_allow_rescue\([^\n]+\n','',s,flags=re.M)
s=s.replace('return terror_allow_rescue.GetBool() && IsCoopMode();','return IsCoopMode();')
s=s.replace('3=fire.", true, 0.0f, true, 3.0f','3=fire, 4=explosions.", true, 0.0f, true, 4.0f')
s=s.replace('return survivor_friendly_fire_mode.GetBool();','ConVarRef friendlyFire("mp_friendlyfire");\n\treturn survivor_friendly_fire_mode.GetInt() != 0 && (!friendlyFire.IsValid() || friendlyFire.GetBool());')
write(p,s)
throwers='game/shared/terror/weapons/l4d_throwables.cpp'
edit(throwers,'// Return true only when secondary attack',passdecl+'\n\n// Return true only when secondary attack')
player='game/server/terror/TerrorPlayer.cpp'
edit(player,'const int mode = friendlyFire.GetInt();','ConVarRef masterFriendlyFire("mp_friendlyfire");\n        const int mode = masterFriendlyFire.IsValid() && !masterFriendlyFire.GetBool() ? 0 : friendlyFire.GetInt();')
edit(player,'if (mode == 0 || (mode == 2 && !gunfire) || (mode == 3 && !fire)) return 0.0f;', 'const bool explosion = (info.GetDamageType() & DMG_BLAST) != 0 || info.GetDamageCustom() == 1;\n        if (mode == 0 || (mode == 2 && !gunfire) || (mode == 3 && !fire) || (mode == 4 && !explosion)) return 0.0f;')
stubs='game/client/terror/gameui/mod/gameui_stubs.cpp'
edit(stubs,'"game/advanced/friendly_fire", 1), 0, 3)', '"game/advanced/friendly_fire", 1), 0, 4)')
edit(stubs,'{ ConVarRef value("terror_allow_rescue", true); if (value.IsValid()) value.SetValue(settings->GetInt("game/advanced/allow_rescue", 1) != 0); }','{ ConVarRef value("sv_rescue_disabled", true); if (value.IsValid()) value.SetValue(settings->GetInt("game/advanced/allow_rescue", 1) == 0); }')
edit(stubs,'                ConVarRef survivorRagdolls', '''                { ConVarRef value("mp_friendlyfire", true); if (value.IsValid()) value.SetValue(settings->GetInt("game/advanced/friendly_fire", 1) != 0); }
                {
                    ConVarRef radius("vomitjar_radius_survivors", true);
                    ConVarRef infectedRadius("vomitjar_radius", true);
                    if (radius.IsValid()) radius.SetValue(settings->GetInt("game/advanced/vomit_teammates", 0) ?
                        (radius.GetFloat() > 0.0f ? radius.GetFloat() : infectedRadius.IsValid() ? MAX(1.0f, infectedRadius.GetFloat()) : 110.0f) : 0.0f);
                }
                ConVarRef survivorRagdolls''')
edit(stubs,'        if (!settings->FindKey("game/advanced/allow_rescue")) settings->SetInt("game/advanced/allow_rescue", 1);','''        if (!settings->FindKey("game/advanced/allow_rescue"))
        {
            ConVarRef disabled("sv_rescue_disabled", true);
            settings->SetInt("game/advanced/allow_rescue", !disabled.IsValid() || !disabled.GetBool());
        }
        if (!settings->FindKey("game/advanced/vomit_teammates"))
        {
            ConVarRef radius("vomitjar_radius_survivors", true);
            settings->SetInt("game/advanced/vomit_teammates", radius.IsValid() && radius.GetFloat() > 0.0f);
        }''')
menu='game/client/terror/gameui/mod/vadvancedgamesettings.cpp'
edit(menu,'{ "FriendlyFire", "friendly_fire", 1, 3 }','{ "FriendlyFire", "friendly_fire", 1, 4 }')
edit(menu,'{ "PermanentDeath", "permanent_death", 0, 1 }','{ "PermanentDeath", "permanent_death", 0, 1 },\n    { "VomitTeammates", "vomit_teammates", 0, 1 }')
edit(menu,'{ "Disabled", "Enabled", "Gunfire", "Fire" }','{ "Disabled", "Enabled", "Gunfire", "Fire", "Explosions" }')
edit(menu,'return values[clamp(value, 0, 3)];','return values[clamp(value, 0, 4)];')
edit('matchmaking/terror/mm_framework.cpp','"game/advanced/permanent_death",','"game/advanced/permanent_death", "game/advanced/vomit_teammates",')

# Each population has its own radius. A custom survivor radius must also work
# when it exceeds the infected radius, without enlarging infected effects.
edit(throwers,'for (CEntitySphereQuery query(GetAbsOrigin(), vomitjar_radius.GetFloat()); query.GetCurrentEntity(); query.NextEntity())','for (CEntitySphereQuery query(GetAbsOrigin(), MAX(vomitjar_radius.GetFloat(), vomitjar_radius_survivors.GetFloat())); query.GetCurrentEntity(); query.NextEntity())')
edit(throwers,'''        CTerrorPlayer *player = ToTerrorPlayer(entity);'''.replace('        ','\t\t'),'''\t\tCTerrorPlayer *player = ToTerrorPlayer(entity);
        const float radius = player && player->IsSurvivor() ? vomitjar_radius_survivors.GetFloat() : vomitjar_radius.GetFloat();
        if (radius <= 0.0f || (entity->GetAbsOrigin() - GetAbsOrigin()).LengthSqr() > Square(radius)) continue;''')

for resource in [src/'runtime/left4dead3/resource',root/'game/left4dead3/resource']:
    ui=resource/'UI/l4d360ui';p=ui/'advancedgamesettings.res';s=read(p)
    # Last row of the second page, copied from the existing boolean control.
    start=s.index(' "DrpPermanentDeath"');end=s.index(' "LblReadOnly"',start)
    control=s[start:end].replace('PermanentDeath','VomitTeammates').replace('permanentdeath','vomitteammates').replace('"220"','"243"').replace('"navUp" "DrpAllowRescue"','"navUp" "DrpPermanentDeath"')
    s=s[:end]+control+s[end:]
    start=s.index(' "DrpPermanentDeath"');end=s.index(' "DrpVomitTeammates"',start)
    s=s[:start]+s[start:end].replace('"navDown" "BtnNextPage"','"navDown" "DrpVomitTeammates"')+s[end:]
    write(p,s)
    fly=read(ui/'dropdownadvancedpermanentdeath.res').replace('PermanentDeath','VomitTeammates')
    write(ui/'dropdownadvancedvomitteammates.res',fly)
    p=ui/'dropdownadvancedfriendlyfire.res'
    opts=[('Enabled','FFAll'),('Gunfire','FFGunfire'),('Fire','FFFire'),('Explosions','FFExplosions'),('Disabled','FFOff')]
    fly='"Resource/UI/L4D360UI/DropDownAdvancedFriendlyFire.res"\n{\n"PnlBackground" { "ControlName" "Panel" "wide" "245" "tall" "105" "paintbackground" "1" "paintborder" "1" }\n'
    for j,(suffix,label) in enumerate(opts):
        fly+='"Btn%d" { "ControlName" "L4D360HybridButton" "fieldName" "Btn%d" "xpos" "0" "ypos" "%d" "wide" "239" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn%d" "navDown" "Btn%d" "labelText" "#L4D360UI_LobbyAdvanced_%s" "style" "FlyoutMenuButton" "command" "FriendlyFire%s" "OnlyActiveUser" "1" }\n'%(j,j,j*20,(j-1)%5,(j+1)%5,label,suffix)
    write(p,fly+'}\n')
    for lang in ['english','spanish','latam']:
        p=resource/('l4d360ui_'+lang+'.txt');s=read(p);enc='utf-16' if p.read_bytes().startswith(b'\xff\xfe') else 'utf-8'
        additions={'FFExplosions':'Player-caused explosions only' if lang=='english' else 'Por explosiones provocadas','VomitTeammates':'Survivors can bile their teammates' if lang=='english' else '¿Pueden vomitar a su propio equipo?'}
        for k,v in additions.items():
            pos=s.rfind('}',0,s.rfind('}'));s=s[:pos]+'\t\t"L4D360UI_LobbyAdvanced_'+k+'" "'+v+'"\n'+s[pos:]
        p.write_text(s,encoding=enc,newline='\n')
write(src/'porting/advanced_lobby_commands.json',json.dumps({'custom_commands':renames,'existing_commands':['mp_friendlyfire','sv_rescue_disabled','vomitjar_radius_survivors'],'compiled':False},indent=2))
print('Added explosion friendly fire, teammate bile, native-style command names and throwable handoff configuration. No compilation.')
