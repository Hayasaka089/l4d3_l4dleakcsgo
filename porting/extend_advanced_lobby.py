"""One-time source/resource edit for the extended advanced lobby. Does not build."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[2]
src = root / 'l4d3-csgobranch'
def read(p):
    b=p.read_bytes()
    return b.decode('utf-16' if b.startswith(b'\xff\xfe') else 'utf-8-sig').replace('\r\n','\n')
def write(p,s): p.write_text(s,encoding='utf-8',newline='\n')
def edit(rel,old,new):
    p=src/rel; s=read(p)
    assert old in s,(rel,old[:90])
    write(p,s.replace(old,new))

extra=[('PassThrowables','pass_throwables',0),('AllowIncap','allow_incap',1),('AllowLedge','allow_ledge',1),('LowHealthSlow','low_health_slow',1),('AllowRescue','allow_rescue',1),('PermanentDeath','permanent_death',0)]
rules='game/shared/terror/TerrorGameRules.cpp'
edit(rules,'"Allow survivor friendly fire.", true, 0.0f, true, 1.0f','"Friendly fire: 0=off, 1=all, 2=gunfire, 3=fire.", true, 0.0f, true, 3.0f')
declarations='\n'.join('ConVar terror_%s("terror_%s", "%d", FCVAR_REPLICATED | FCVAR_RELEASE, "%s", true, 0.0f, true, 1.0f);'%(k,k,d,desc) for (_,k,d),desc in zip(extra,['Pass throwables to teammates with secondary attack.','Allow survivor incapacitation instead of immediate death.','Allow survivors to hang from ledges.','Slow survivors at low health.','Allow survivor rescue closets.','Keep dead survivors dead across chapter transitions.']))
edit(rules,'REGISTER_GAMERULES_CLASS( CTerrorGameRules );','REGISTER_GAMERULES_CLASS( CTerrorGameRules );\n\n'+declarations)
edit(rules,'return IsCoopMode();\n}', 'return terror_allow_rescue.GetBool() && IsCoopMode();\n}')
player='game/server/terror/TerrorPlayer.cpp'
edit(player,'if (IsSurvivor() && !IsOnThirdStrike() && !witchKills && !IsFallingFromLedge())','ConVarRef allowIncap("terror_allow_incap");\n\t\tif (IsSurvivor() && allowIncap.GetBool() && !IsOnThirdStrike() && !witchKills && !IsFallingFromLedge())')
edit(player,'''    if (IsSurvivor() && friendlyAttacker && friendlyAttacker != this &&
        (friendlyAttacker->GetTeamNumber() == TEAM_SURVIVOR || friendlyAttacker->GetTeamNumber() == TEAM_L4D1_SURVIVOR) &&
        TerrorGameRules() && !TerrorGameRules()->IsFriendlyFireOn()) return 0.0f;''','''    if (IsSurvivor() && friendlyAttacker && friendlyAttacker != this &&
        (friendlyAttacker->GetTeamNumber() == TEAM_SURVIVOR || friendlyAttacker->GetTeamNumber() == TEAM_L4D1_SURVIVOR))
    {
        ConVarRef friendlyFire("terror_friendly_fire");
        const int mode = friendlyFire.GetInt();
        // Incendiary bullets are gunfire; ground flames are fire.
        const bool gunfire = (info.GetDamageType() & (DMG_BULLET | DMG_BUCKSHOT)) != 0;
        const bool fire = !gunfire && (info.GetDamageType() & (DMG_BURN | DMG_SLOWBURN)) != 0;
        if (mode == 0 || (mode == 2 && !gunfire) || (mode == 3 && !fire)) return 0.0f;
    }''')
edit(player,'void CTerrorPlayer::OnIncapacitatedAsSurvivor(const CTakeDamageInfo& info)\n{','''void CTerrorPlayer::OnIncapacitatedAsSurvivor(const CTakeDamageInfo& info)
{
    ConVarRef allowIncap("terror_allow_incap");
    if (!allowIncap.GetBool())
    {
        if (!IsAlive()) return;
        SetHealth(0);
        m_lifeState = LIFE_DYING;
        Event_Killed(info);
        return;
    }''')
edit(player,'void CTerrorPlayer::OnLedgeGrabbed(const Vector& vecEdgePos)\n{','void CTerrorPlayer::OnLedgeGrabbed(const Vector& vecEdgePos)\n{\n    ConVarRef allowLedge("terror_allow_ledge");\n    if (!allowLedge.GetBool()) return;')
edit(player,'    const bool incap = data->GetBool("incapacitated");','''    const bool incap = data->GetBool("incapacitated");
    ConVarRef permanentDeath("terror_permanent_death");
    if (dead && permanentDeath.GetBool())
    {
        // Restore death without a second kill event or a new defibrillator
        // corpse. Explicit rescue/scripted respawns retain their normal paths.
        RemoveAllItems(true);
        RemoveAllAmmo();
        SetHealth(0);
        SetHealthBuffer(0.0f);
        m_lifeState = LIFE_DEAD;
        pl.deadflag = true;
        m_takedamage = DAMAGE_NO;
        m_bSpawnedAtCheckpoint = false;
        m_bIsAwayFromKeyboard = false;
        AddEffects(EF_NODRAW);
        AddSolidFlags(FSOLID_NOT_SOLID);
        SetGroundEntity(NULL);
        m_bTransitioned = true;
        data->SetInt("restoreState", 1);
        SetDoingRestore(false);
        State_Transition(STATE_OBSERVER_MODE);
        StartObserverMode(OBS_MODE_CHASE);
        return;
    }''')
edit(player,'if (!IsSurvivor() || !TheDirector || !TheDirector->GetScriptValue("cm_TempHealthOnly", 0)) return;', 'if (!IsAlive() || !IsSurvivor() || !TheDirector || !TheDirector->GetScriptValue("cm_TempHealthOnly", 0)) return;')
shared='game/shared/terror/SharedTerrorPlayer.cpp'
edit(shared,'if (IsGoingToDie() && GetHealthBuffer() <= 0.0f && GetHealth() <= 1)','ConVarRef lowHealthSlow("terror_low_health_slow");\n    if (lowHealthSlow.GetBool() && IsGoingToDie() && GetHealthBuffer() <= 0.0f && GetHealth() <= 1)')
edit(shared,'return GetTotalHealth() < survivor_limp_health.GetFloat() ? 150.0f : 220.0f;', 'return lowHealthSlow.GetBool() && GetTotalHealth() < survivor_limp_health.GetFloat() ? 150.0f : 220.0f;')
edit(shared,'if (!IsAdrenalineActive() && IsGoingToDie())','ConVarRef lowHealthSlow("terror_low_health_slow");\n    if (lowHealthSlow.GetBool() && !IsAdrenalineActive() && IsGoingToDie())')
edit('game/shared/terror/terrorgamemovement.cpp','    m_pTerrorPlayer->ClearGrabTarget();\n    if (!TheTerrorNavMesh','    m_pTerrorPlayer->ClearGrabTarget();\n    ConVarRef allowLedge("terror_allow_ledge");\n    if (!allowLedge.GetBool()) return;\n    if (!TheTerrorNavMesh')
mm='matchmaking/terror/mm_framework.cpp'
edit(mm,'"game/advanced/fill_bots",', '"game/advanced/fill_bots", '+', '.join('"game/advanced/%s"'%k for _,k,_ in extra)+',')
stubs='game/client/terror/gameui/mod/gameui_stubs.cpp'
p=src/stubs; s=read(p)
# Remove the redundant defaults accidentally inserted in the launch path.
start=s.index('                if (!settings->FindKey("game/advanced/css_weapons"))')
end=s.index('const char *swimKeys[]',start)
s=s[:start]+'                '+s[end:]
s=s.replace('"game/advanced/friendly_fire", 1), 0, 1)', '"game/advanced/friendly_fire", 1), 0, 3)')
apply='\n'.join('                { ConVarRef value("terror_%s", true); if (value.IsValid()) value.SetValue(settings->GetInt("game/advanced/%s", %d) != 0); }'%(k,k,d) for _,k,d in extra)
s=s.replace('                ConVarRef survivorRagdolls',apply+'\n                ConVarRef survivorRagdolls')
norm='\n'.join('        if (!settings->FindKey("game/advanced/%s")) settings->SetInt("game/advanced/%s", %d);'%(k,k,d) for _,k,d in extra)
idx=s.index('        const char *swimKeys[]',s.index('static void NormalizeTerrorSettings'))
s=s[:idx]+norm+'\n'+s[idx:]; write(p,s)

# Build a second page using the same native dropdown/flyout controls.
allnames=['SurvivorRagdolls','SurvivorSwim','InfectedSwim','CSSWeapons','FriendlyFire','SurvivorSet','FillBots']+[n for n,_,_ in extra]
en={'PassThrowables':'Pass throwables','AllowIncap':'Survivors can be incapacitated','AllowLedge':'Survivors can hang from ledges','LowHealthSlow':'Slow survivors at low health','AllowRescue':'Survivors can be rescued','PermanentDeath':'Permanent death','FFAll':'Enabled (all damage)','FFGunfire':'Weapon gunfire only','FFFire':'Player-caused fire only','FFOff':'Disabled','PrevPage':'Previous page','NextPage':'Next page','Page1':'Game settings (1/2)','Page2':'Survivor rules (2/2)'}
es={'PassThrowables':'Arrojables pasables','AllowIncap':'¿Supervivientes pueden incapacitarse?','AllowLedge':'¿Supervivientes pueden colgarse?','LowHealthSlow':'¿Reducir velocidad con poca vida?','AllowRescue':'¿Supervivientes pueden ser rescatados?','PermanentDeath':'Muerte permanente','FFAll':'Activado (todos los daños)','FFGunfire':'Solo disparos de arma','FFFire':'Solo fuego provocado','FFOff':'Deshabilitado','PrevPage':'Página anterior','NextPage':'Página siguiente','Page1':'Configuración de juego (1/2)','Page2':'Reglas de supervivientes (2/2)'}
for resource in [src/'runtime/left4dead3/resource',root/'game/left4dead3/resource']:
    ui=resource/'UI/l4d360ui'; old=read(ui/'advancedgamesettings.res'); blocks=[]
    for i,n in enumerate(allnames):
        page=i//7; lo=page*7; hi=min(lo+7,len(allnames))
        prev='Drp'+allnames[i-1] if i>lo else 'BtnPrevPage'
        nex='Drp'+allnames[i+1] if i+1<hi else 'BtnNextPage'
        blocks.append(''' "Drp%s" { "ControlName" "DropDownMenu" "fieldName" "Drp%s" "xpos" "c-215" "ypos" "%d" "wide" "430" "tall" "20" "visible" "%d" "enabled" "1" "navUp" "%s" "navDown" "%s"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_%s" "style" "DropDownButton" "AllCaps" "1" "command" "Flm%s" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "Flm%s" { "ControlName" "FlyoutMenu" "fieldName" "Flm%s" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvanced%s.res" "OnlyActiveUser" "1" }
'''%(n,n,105+(i%7)*23,1 if page==0 else 0,prev,nex,'Ragdolls' if i==0 else n,n,n,n,n.lower()))
        if n=='SurvivorSet': opts=[('Default','LobbyAdvanced_Default'),('L4D1','LobbyAdvanced_L4D1'),('L4D2','LobbyAdvanced_L4D2')]
        elif n=='FriendlyFire': opts=[('Enabled','LobbyAdvanced_FFAll'),('Gunfire','LobbyAdvanced_FFGunfire'),('Fire','LobbyAdvanced_FFFire'),('Disabled','LobbyAdvanced_FFOff')]
        else: opts=[('Enabled','MP_On'),('Disabled','MP_Off')]
        fly='"Resource/UI/L4D360UI/DropDownAdvanced%s.res"\n{\n"PnlBackground" { "ControlName" "Panel" "wide" "245" "tall" "%d" "paintbackground" "1" "paintborder" "1" }\n'%(n,len(opts)*20+5)
        for j,(suffix,label) in enumerate(opts):
            fly+='"Btn%d" { "ControlName" "L4D360HybridButton" "fieldName" "Btn%d" "xpos" "0" "ypos" "%d" "wide" "239" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn%d" "navDown" "Btn%d" "labelText" "#L4D360UI_%s" "style" "FlyoutMenuButton" "command" "%s%s" "OnlyActiveUser" "1" }\n'%(j,j,j*20,(j-1)%len(opts),(j+1)%len(opts),label,n,suffix)
        write(ui/('dropdownadvanced'+n.lower()+'.res'),fly+'}\n')
    tail=''' "LblReadOnly" { "ControlName" "Label" "fieldName" "LblReadOnly" "xpos" "c-215" "ypos" "263" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_ReadOnly" "font" "Default" "wrap" "1" }
 "LblPage" { "ControlName" "Label" "fieldName" "LblPage" "xpos" "c-215" "ypos" "82" "wide" "430" "tall" "18" "labelText" "#L4D360UI_LobbyAdvanced_Page1" "font" "Default" }
 "BtnPrevPage" { "ControlName" "L4D360HybridButton" "fieldName" "BtnPrevPage" "xpos" "c-215" "ypos" "286" "wide" "205" "tall" "18" "labelText" "#L4D360UI_LobbyAdvanced_PrevPage" "AllCaps" "1" "style" "DefaultButton" "command" "PrevPage" "navUp" "BtnBack" "navDown" "DrpSurvivorRagdolls" "navRight" "BtnNextPage" }
 "BtnNextPage" { "ControlName" "L4D360HybridButton" "fieldName" "BtnNextPage" "xpos" "c+10" "ypos" "286" "wide" "205" "tall" "18" "labelText" "#L4D360UI_LobbyAdvanced_NextPage" "AllCaps" "1" "style" "DefaultButton" "command" "NextPage" "navUp" "DrpFillBots" "navDown" "BtnBack" "navLeft" "BtnPrevPage" }
 "BtnBack" { "ControlName" "L4D360HybridButton" "fieldName" "BtnBack" "xpos" "c-215" "ypos" "315" "wide" "240" "tall" "18" "labelText" "#L4D360UI_Back" "AllCaps" "1" "style" "RedButton" "command" "Back" "navUp" "BtnNextPage" "navDown" "BtnPrevPage" }
}
'''
    write(ui/'advancedgamesettings.res',old[:old.index(' "DrpSurvivorRagdolls"')]+''.join(blocks)+tail)
    for lang in ['english','spanish','latam']:
        p=resource/('l4d360ui_'+lang+'.txt'); s=read(p); enc='utf-16' if p.read_bytes().startswith(b'\xff\xfe') else 'utf-8'
        for k,v in (en if lang=='english' else es).items():
            pos=s.rfind('}',0,s.rfind('}')); s=s[:pos]+'\t\t"L4D360UI_LobbyAdvanced_'+k+'" "'+v+'"\n'+s[pos:]
        p.write_text(s,encoding=enc,newline='\n')
print('Extended source, launch/session settings, localization and two-page resources. No build run.')
