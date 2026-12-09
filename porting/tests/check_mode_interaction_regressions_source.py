"""Read-only native/source audit. Does not compile, launch or execute scripts."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path('C:/ReverseEngineering/L4D2')


def read(name):
    return (ROOT / name).read_bytes().decode('utf-8').replace('\r\n', '\n')


server = (NATIVE / 'Server/Binary/server.so').read_bytes()
client = (NATIVE / 'Client/Binary/client.so').read_bytes()
# Original safe-area enumeration: get current area, skip null, test CHECKPOINT
# (byte 0x12d, bit 3 == spawn attribute 0x800). No campaign-index comparison.
assert server[0x8826e6:0x8826fd] == bytes.fromhex(
    'ff902c05000085c00f848cfefffff6802d01000008743b')
player = read('game/server/terror/TerrorPlayer.cpp')
safe = player.split('bool CTerrorPlayer::IsInSafeArea() const', 1)[1].split('\n}', 1)[0]
assert 'HasSpawnAttributes( SPAWN_CHECKPOINT )' in safe
assert 'IsInInitialCheckpoint_NoLandmark' not in safe
director = read('game/server/terror/Director.cpp')
assert '!pPlayer->GetLastKnownArea() || pPlayer->IsInSafeArea()' in director
scavenge = read('game/server/terror/Director/DirectorScavengeMode.cpp')
assert 'm_PrepareTimer.HasStarted() && m_PrepareTimer.IsElapsed()' in scavenge
assert 'TheDirector->OnFirstSurvivorLeftSafeArea( true );' in scavenge

# CS +use drops the occupied slot before Touch. That block must not participate
# in a Terror build: doing so destroys the single pistol needed for dual merge.
use = read('game/shared/baseplayer_shared.cpp').split('void CBasePlayer::PlayerUse', 1)[1]
use = use.split('ConVar\tsv_suppress_viewpunch', 1)[0]
assert '#if defined( CSTRIKE15 ) && !defined( TERROR )' in use
assert 'pPlayer->HandleDropWeapon( pPlayerWeapon, true )' in use  # CS preserved
assert 'pUseEntity->AcceptInput( "Use", this, this, emptyVariant, USE_TOGGLE )' in use
equip = player.split('void CTerrorPlayer::Weapon_Equip(', 1)[1].split('void ', 1)[0]
assert equip.index('pExistingGun->EquipSecondWeapon( pIncomingGun->Clip1() );') < equip.index('Weapon_Drop( old )')

# Native four-lane renderer issues DrawFilledRect for both background and fill,
# not DrawTexturedRect with health-bar art. Surface vtable offset 0x30.
assert client[0x888603:0x888606] == bytes.fromhex('ff5230')
assert client[0x88867f:0x888682] == bytes.fromhex('ff5230')
assert struct.unpack_from('<f', client, 0xb3864c)[0] == 2.0
paint = read('game/client/terror/hud/VersusHud.cpp').split(
    'void CVersusModeLevelProgressBar::Paint()', 1)[1].split('DECLARE_BUILD_FACTORY', 1)[0]
assert paint.count('DrawFilledRect') == 2
assert 'DrawTextured' not in paint and 'healthbar_withglow' not in paint
assert 'HudIcons().GetIcon( "icon_skull" )' in paint

# A recovered or temporarily animation-restricted Tank cannot inherit an old
# OnStuck deadline. Keep the real unseen/stuck fail-safes for unreachable bots.
tank = read('game/server/terror/InfectedBot/behavior/tank_attack.cpp')
assert 'if ( !me->GetLocomotionInterface()->IsStuck() )\n\t\tm_stuckTimer.Invalidate();' in tank
update = tank.split('ActionResult<TankBot> TankAttack::Update(', 1)[1]
assert update.index('me->IsGhost()') < update.index('if ( UpdateStuckTarget( me ) )')
assert 'tank_stuck_time_suicide.GetFloat()' in tank
assert 'tank_visibility_tolerance_suicide.GetFloat()' in tank

# Static map pickups retain their authored transform and a stable idle pose;
# physics-enabled items still wake and simulate, rather than being floor-snapped.
spawn = read('game/shared/terror/weapons/l4d_weapon_spawn.cpp').split(
    'void CWeaponSpawn::ApplySpawnSettings(', 1)[1].split('void CWeaponSpawn::ConfigureWeapon', 1)[0]
assert spawn.index('physical->SetAbsOrigin( GetAbsOrigin() )') < spawn.index('physics->SetPosition(')
assert 'animating && !simulate' in spawn
assert 'animating->SetPlaybackRate( 0.0f )' in spawn
assert 'physics->EnableMotion( simulate )' in spawn
assert 'if ( simulate ) physics->Wake();' in spawn
assert 'DropToFloor' not in spawn
print('PASS: native checkpoint classification and plain Versus bars; Terror +use bypasses CS slot drop; recovered Tank deadline cleared; static spawn pose/transform preserved. Runtime unverified.')
