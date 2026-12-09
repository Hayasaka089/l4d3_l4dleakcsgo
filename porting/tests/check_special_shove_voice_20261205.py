"""Source contracts and local retail ELF references; not a gameplay test."""
from pathlib import Path
import struct

root = Path(__file__).resolve().parents[2]
def read(path):
    return (root / path).read_text(encoding='utf-8', errors='replace')

def section(s, start, end):
    return s.split(start, 1)[1].split(end, 1)[0]

player = read('game/server/terror/TerrorPlayer.cpp')
bot = read('game/server/terror/SurvivorBot/survivor_bot.cpp')
attack = read('game/server/terror/SurvivorBot/behavior/survivor_attack.cpp')
leap = read('game/shared/terror/Abilities/Leap.cpp')
hunter = read('game/server/terror/InfectedBot/behavior/hunter_lunge_at_victim.cpp')
cover = read('game/server/terror/InfectedBot/behavior/hunter_leap_to_cover.cpp')
tongue = read('game/shared/terror/Abilities/Tongue.cpp')
throwable = read('game/shared/terror/weapons/l4d_throwables.cpp')
shove = section(player, 'void CTerrorPlayer::OnShovedBySurvivor(', 'static ConVar versus_shove_hunter_fov(')
assert shove.index('bot->OnShoved( pShover )') < shove.index('StartStagger( source,')
counter = section(player, 'bool CTerrorPlayer::TryCounterSpecialLeap(', 'void CTerrorPlayer::OnShovedByLunge(')
assert 'IsShoving()' in counter and 'IsLookingTowards(' in counter
assert counter.index('m_shoveHitEntities.AddToTail( attacker )') < counter.index('attacker->OnShovedBySurvivor(')
assert 'gpGlobals->curtime < m_flShoveEndTime' in player
assert 'TryCounterSpecialLeap(' in leap
assert 'me->CanBash()' in attack and '!tankPlayer->IsStaggering()' in attack
assert 'sb_dont_bash.GetBool()' in section(bot, 'void SurvivorBot::PressMeleeButton(', 'bool SurvivorBot::TryFireAt(')
assert 'weapon->m_flNextSecondaryAttack' in section(bot, 'bool SurvivorBot::CanBash()', 'void SurvivorBot::PressMeleeButton(')
assert 'HunterLeapToCover( true )' in hunter and '!m_interruptedPounce' in cover
assert 'StartActivationTimer(' not in section(tongue, 'void CTongue::OnStunned(', 'void CTongue::OnDestroy()')
assert 'weapon->StartShoveCooldown();' in throwable
ride = section(player, 'void CTerrorPlayer::OnLeptOnSurvivor(', 'void CTerrorPlayer::BeginPounceRecovery()')
assert '"SurvivorJockeyed"' in ride and '"SurvivorJockeyedOther"' in ride
assert '"PlayerHelp"' not in ride

b = Path(r'C:\ReverseEngineering\L4D2\Server\Binary\server.so').read_bytes()
for ref, ptr in [(0x9b09fd, 0x10085dc), (0x930165, 0x100289c), (0x9b0dfb, 0x1007cfc), (0x55f751, 0xfa5b9c), (0x9a9ac7, 0x100983c)]:
    assert struct.unpack_from('<I', b, ref)[0] == ptr, hex(ref)
assert b[0xd229a0:].startswith(b'Shoved during Pounce - trying to escape now\0')
print('PASS: shove admission, event ordering, counter ownership, retreat, cooldown, speech dispatch and retail ELF references. Runtime unverified.')
