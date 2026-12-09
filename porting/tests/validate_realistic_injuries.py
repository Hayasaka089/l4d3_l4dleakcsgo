"""Injury specification scenarios and integration checks; never builds the game."""
from source_text import SourceText
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[2]
def read(name):
    data = (root / name).read_bytes()
    try:
        return SourceText(data.decode('utf-8')).replace('\r\n', '\n')
    except UnicodeDecodeError:
        return SourceText(data.decode('cp1252')).replace('\r\n', '\n')

server = read('game/server/terror/TerrorPlayer.cpp')
shared = read('game/shared/terror/SharedTerrorPlayer.cpp')
client = read('game/client/terror/ClientTerrorPlayer.cpp')
medkit = read('game/shared/terror/weapons/l4d_support_items.cpp')
def default(name, text=server):
    return float(re.search(r'ConVar\s+' + name + r'\(\s*"' + name + r'", "([\d.]+)"', text).group(1))

threshold = default('survivor_injury_fall_threshold')
full = default('survivor_injury_fall_damage_full')
leg_time = default('survivor_injury_leg_recovery_time')
burn_time = default('survivor_injury_burn_recovery_time')
burn_onset = default('survivor_injury_burn_threshold')
burn_limit = default('survivor_injury_burn_health_limit')
rest = default('survivor_injury_checkpoint_recovery')
speed_floor = default('survivor_injury_speed_scale', shared)
assert default('survivor_realistic_injuries', shared) == 0

for member in ['m_flLegInjury', 'm_flBurnInjury']:
    assert 'SendPropFloat(SENDINFO(' + member + ')' in server
    assert 'RecvPropFloat(RECVINFO(' + member + ')' in client
    assert 'DEFINE_FIELD(' + member + ', FIELD_FLOAT)' in server
    assert 'FIELD(float, ' + member + ') \\\n' in server
    assert 'pBot->' + member + ' = ' + member in server
for key in ['legInjury', 'burnInjury', 'injuryHealthPenalty', 'injuryRecoveryDelay']:
    assert 'data->Set' in server and '"' + key + '"' in server
assert server.count('RecordRealisticInjury(info, flOriginalDamage)') == 1
damage_path = server.split('int CTerrorPlayer::OnTakeDamage_Alive(', 1)[1].split('bool CTerrorPlayer::AllowDamage(', 1)[0]
assert damage_path.index('if (!AllowDamage(info))') < damage_path.index('RecordRealisticInjury(info, flOriginalDamage)')
assert 'UpdateHealthBuffer();\n    UpdateRealisticInjuries();' in server
assert 'ResetRealisticInjuries();' in server.split('void CTerrorPlayer::Spawn()', 1)[1].split('OnITExpired', 1)[0]
assert 'GetInjurySpeedScale() < 0.95f' in read('game/shared/terror/terrorplayeranimstate.cpp')
heal = medkit.split('void CFirstAidKit::OnActionComplete()', 1)[1]
assert heal.index('TreatRealisticInjuries();') < heal.index('GetProposedHealAmount(') < heal.index('TakeHealth(')
assert 'MIN(flMaxHeal, (float)pTarget->GetMaxHealth())' in medkit
cap = server.split('void CTerrorPlayer::ApplyInjuryHealthLimit()', 1)[1].split('void CTerrorPlayer::UpdateRealisticInjuries()', 1)[0]
assert 'if (GetHealth() > GetMaxHealth()) SetHealth(GetMaxHealth());' in cap
assert 'IsIncapacitated() || IsHangingFromLedge()' in cap
assert 'baseHealth * 0.4f' in cap
assert 'if (GetHealthBuffer() > bufferLimit) SetHealthBuffer(bufferLimit);' in cap
assert 'now - MAX(m_flInjuryLastUpdate, m_flInjuryRecoveryAfter)' in server

# Independent gameplay expectations. These do not execute or validate C++ binaries.
cases = []
def fall(damage):
    return 0 if damage < threshold else min(1, max(.2, (damage-threshold)/(max(threshold+1, full)-threshold)))
assert fall(0) == fall(14) == 0; cases.append('small falls ignored')
assert fall(15) == .2 and fall(70) == fall(200) == 1; cases.append('bounded fall severity')
assert min(220, 220 * speed_floor) == 110; cases.append('severe injury caps run speed')
assert min(85, 220 * speed_floor) == 85; cases.append('no stacking with slower health state')
assert '* (IsAdrenalineActive() ? 0.65f : 1.0f)' not in shared; cases.append('adrenaline cannot repair structural leg injury')
assert abs(max(0, 1 - 240/leg_time) - .5) < 1e-6; cases.append('gradual recovery')
assert max(0, 1 - leg_time/leg_time) == 0; cases.append('full recovery')
delay = default('survivor_injury_recovery_delay')
assert max(0, 10-max(9.75, delay)) == 0
assert max(0, 20.25-max(19.75, delay)) == .25
cases.append('recovery waits for damage cooldown')
def cap_health(base, burn):
    penalty = min(int(burn_limit), int(base*.4), int(max(0, burn-burn_onset)*.5))
    return base-penalty
assert cap_health(100, 8) == 100; cases.append('brief fire does not reduce maximum')
assert cap_health(100, 80) == 65; cases.append('burn health loss bounded')
assert cap_health(20, 80) == 12 and cap_health(1, 80) == 1; cases.append('custom low health pools survive')
assert cap_health(100, 80*.6) == 81; cases.append('medkit partially restores health ceiling')
assert 'm_flLegInjury *= 0.5f;' in server; cases.append('medkit stabilizes rather than erases leg injury')
assert max(0, 1-rest/leg_time) == .875; cases.append('chapter rest is partial')
restore = server.split('void CTerrorPlayer::TransitionRestore()', 1)[1].split('void CTerrorPlayer::OnBeginChangeLevel(', 1)[0]
assert 'data->SetFloat("legInjury"' not in restore and 'data->SetFloat("burnInjury"' not in restore
assert min(20, cap_health(100, 0)) == 20; cases.append('maximum-health recovery grants no health')
assert min(99, max(0, cap_health(100, 80)-1)) == 64
cases.append('old temporary health respects reduced ceiling')


for member in ['m_flArmInjury', 'm_flConcussion', 'm_flBleeding', 'm_flPainReliefUntil']:
    assert 'SendPropFloat(SENDINFO(' + member + ')' in server
    assert 'RecvPropFloat(RECVINFO(' + member + ')' in client
    assert 'FIELD(float, ' + member + ') ' in server
    assert 'pBot->' + member + ' = ' + member in server
assert 'm_nInjuryTraceTick == gpGlobals->tickcount' in server
assert 'm_hInjuryTraceAttacker.Get() == info.GetAttacker()' in server
assert 'm_bInjuryBleedDamage || damage <= 0.0f' in server
assert 'm_bInjuryBleedDamage = true;' in server and 'm_bInjuryBleedDamage = false;' in server
assert 'm_flBleeding = 0.0f;' in server.split('void CTerrorPlayer::TreatRealisticInjuries()',1)[1]
assert 'GetInjuryReloadScale()' in read('game/shared/terror/weapons/base_shotgun.cpp')
assert 'GetInjuryHandlingScale()' in read('game/shared/terror/weapons/terrorgun.cpp')
assert 'SuppressInjuryPain(45.0f)' in medkit
assert 'data->SetFloat("painReliefRemaining"' in server

# Network capture calls .Get(); plain fields must use the local capture path.
network_fields = server.split('#define SURVIVOR_BODY_NETWORK_FIELDS(FIELD)', 1)[1].split('#define SURVIVOR_BODY_LOCAL_FIELDS(FIELD)', 1)[0]
local_fields = server.split('#define SURVIVOR_BODY_LOCAL_FIELDS(FIELD)', 1)[1].split('#define', 1)[0]
assert 'm_flBleedAccumulator' not in network_fields
assert 'FIELD(float, m_flBleedAccumulator)' in local_fields
header = '\n'.join(read(name) for name in ['game/server/terror/TerrorPlayer.h', 'game/server/cstrike/cs_player.h', 'game/server/player.h'])
for member in re.findall(r'FIELD\([^,]+,\s*(m_\w+)\)', network_fields):
    assert re.search(r'CNetwork(?:Var|Handle|Vector|QAngle|Array|String)\s*\([^;]*\b' + member + r'\b', header), member

report = {'source_integration': 'passed', 'specification_scenarios': cases,
          'compiled': False, 'in_game_tested': False}
(root / 'porting/realistic_injuries_validation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))
