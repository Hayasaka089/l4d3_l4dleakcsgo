"""Original ticket counter and resource publication contracts. No build/VM."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def read(path):
    return (ROOT / path).read_bytes().decode('latin1').replace('\r\n', '\n')


def string(at):
    return b[at:b.index(0, at)].decode()


# Native AddSurvivorDamage adds its same capped damage to3080,3084,3088.
# The third counter is read as the lottery weight, not another invented score.
assert b[0x99a7b0:0x99a7b9] == bytes.fromhex('8b83883000008d1430')
assert b[0x99a7e8:0x99a7ee] == bytes.fromhex('899388300000')
assert b[0x86f5b6:0x86f5bc] == bytes.fromhex('8b9688300000')
assert string(0xd0c511) == 'm_tankTickets'
assert struct.unpack_from('<I', b, 0x8ebf35)[0] == 0xd0c513  # save-table key sans m_
# Actual SendPropInt registration: original name, signed16 (flags0), stride4.
assert string(struct.unpack_from('<I', b, 0x7c6ea1)[0]) == 'm_iTankTickets'
assert b[0x7c6e85:0x7c6e8d] == bytes.fromhex('c744241010000000')
assert b[0x7c6e7d:0x7c6e85] == bytes.fromhex('c744241400000000')
# Resource publisher copies player3088 only in infected/human path, bots=-1.
assert b[0x9e233c:0x9e2342] == bytes.fromhex('8b9b88300000')
assert b[0x9e29d8:0x9e29df] == bytes.fromhex('c745e4ffffffff')

player = read('game/server/terror/TerrorPlayer.cpp')
header = read('game/server/terror/TerrorPlayer.h')
damage = player.split('void CTerrorPlayer::AddSurvivorDamage(', 1)[1].split('void CTerrorPlayer::ResetSurvivorDamage()', 1)[0]
assert damage.index('damage = MIN( damage, z_max_survivor_damage.GetInt() )') < damage.index('m_tankTickets += damage')
assert damage.index('m_missionSurvivorDamage += damage') < damage.index('m_tankTickets += damage')
assert 'int m_tankTickets = 0;' in header
assert 'int GetTankTickets() const { return m_tankTickets; }' in header
reset = player.split('void CTerrorPlayer::ResetSurvivorDamage()', 1)[1].split('\n}', 1)[0]
assert 'm_tankTickets = 0;' in reset
assert 'm_survivorDamage' not in player + header

server = read('game/server/terror/TerrorPlayerResource.cpp')
client = read('game/client/terror/TerrorPlayerResource.cpp')
assert 'SendPropInt( SENDINFO_ARRAY( m_iTankTickets ), 16 )' in server
assert 'RecvPropInt( RECVINFO( m_iTankTickets[0] ) )' in client
assert 'if ( player->IsZombie() )\n\t\t\tm_iTankTickets.Set( index, player->IsBot() ? -1 : player->GetTankTickets() )' in server
assert server.count('m_iTankTickets.Set( index, 0 )') == 2  # initialization and disconnected slots
assert 'V_memset( m_iTankTickets, 0, sizeof( m_iTankTickets ) )' in client
assert 'return IsPlayerIndexConnected( index ) ? m_iTankTickets[index] : 0;' in client
assert 'CNetworkArray( int, m_iTankTickets, MAX_PLAYERS + 1 )' in read('game/server/terror/TerrorPlayerResource.h')
assert 'int m_iTankTickets[MAX_PLAYERS_ARRAY_SAFE]' in read('game/client/terror/TerrorPlayerResource.h')
print('PASS: native damage/ticket identity, actual lottery weight read, signed16 resource property and player-to-client path. Reset/transfer/save lifecycle, lottery integration and runtime remain unverified.')
