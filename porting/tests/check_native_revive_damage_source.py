"""Native/source revive impact policy, including requested bot exemption. No build/VM."""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1').replace('\r\n', '\n')

# Actual original OnTakeDamage_Alive: survivor team, valid revive owner,
# not hanging, human owner; excluded radiation, pure poison, burn/drown;
# attacker must exist and must not be a survivor (native teams2/4).
assert b[0x9c736c:0x9c7373] == bytes.fromhex('80bff139000000')
assert b[0x9c737e:0x9c7384] == bytes.fromhex('ff9278070000')  # owner IsBot
assert b[0x9c738f:0x9c7394] == bytes.fromhex('a900000400')
assert b[0x9c739a:0x9c739f] == bytes.fromhex('3d00000200')
assert b[0x9c73a5:0x9c73aa] == bytes.fromhex('a908400000')
assert b[0x9c73b6:0x9c73be] == bytes.fromhex('85c00f846df7ffff')
assert b[0x9c73c9] == 0xe8
assert 0x9c73ce + struct.unpack_from('<i', b, 0x9c73ca)[0] == 0x50f180
assert b[0x9c73e1] == 0xe8
assert 0x9c73e6 + struct.unpack_from('<i', b, 0x9c73e2)[0] == 0x998670

damage = s.split('int CTerrorPlayer::OnTakeDamage(', 1)[1].split('void CTerrorPlayer::', 1)[0]
assert 'reviveDecayDamage' not in damage
assert 'StopRevivingSomeone(' not in damage
pool = damage.index('if ( m_isIncapacitated || m_isHangingFromLedge )')
cancel = damage.index('StopBeingRevived( true )')
assert pool < damage.index('SetHealth( MAX( 0, (int)ceilf( flRemaining ) ) )') < cancel
assert damage.count('StopBeingRevived( true )') == 1

# Evaluate the actual production condition after translating its C++ operators.
# This checks the policy expression, not execution of the C++ damage pipeline.
match = re.search(r'if \( IsSurvivor\(\) && !m_isHangingFromLedge.*?\n\t\t\{', damage, re.S)
assert match
condition = match.group().split('if (', 1)[1].rsplit(')', 1)[0]
for expression, variable in (
    ('attacker->GetTeamNumber()', 'attacker_team'),
    ('reviver->IsBot()', 'helper_bot'),
    ('IsSurvivor()', 'survivor'),
    ('IsBot()', 'victim_bot'),
    ('m_isHangingFromLedge', 'hanging'),
):
    condition = condition.replace(expression, variable)
condition = condition.replace('&&', ' and ').replace('||', ' or ')
condition = re.sub(r'!(?!=)', 'not ', condition).replace('0.0f', '0.0')
condition = ' '.join(condition.split())
constants = dict(DMG_DO_NOT_INTERRUPT=1 << 18, DMG_POISON=1 << 17,
                 DMG_BURN=1 << 3, DMG_DROWN=1 << 14,
                 TEAM_SURVIVOR=2, TEAM_L4D1_SURVIVOR=4)


def interrupts(**changes):
    state = dict(constants, survivor=True, victim_bot=False, helper_bot=False,
                 hanging=False, flDamage=10.0, reviver=True, attacker=True,
                 damageType=2, attacker_team=3)
    state.update(changes)
    return bool(eval(condition, {'__builtins__': {}}, state))


assert interrupts()  # infected bullet/impact, human helping human on ground
assert interrupts(victim_bot=True)  # retail checks the helper, not the recipient
for exempt in (
    dict(helper_bot=True), dict(hanging=True),
    dict(flDamage=0.0), dict(flDamage=-5.0), dict(attacker=False), dict(reviver=False),
    dict(attacker_team=2), dict(attacker_team=4), dict(survivor=False),
    *(dict(damageType=constants[k]) for k in ('DMG_DO_NOT_INTERRUPT', 'DMG_BURN', 'DMG_DROWN', 'DMG_POISON')),
):
    assert not interrupts(**exempt), exempt
# Original poison exclusion is equality; a mixed impact is not pure decay.
assert interrupts(damageType=constants['DMG_POISON'] | 2)
assert not interrupts(damageType=constants['DMG_BURN'] | 2)
assert not interrupts(damageType=constants['DMG_DO_NOT_INTERRUPT'] | 2)
assert interrupts(attacker_team=0)  # physical/world impacts are not friendly fire
print('PASS: original revive-owner bot gate, ledge/damage masks and hostile-impact route; actual source policy cases including both bot roles. No compilation or runtime validation.')
