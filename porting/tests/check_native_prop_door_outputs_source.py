"""Inspect retail rotating-door outputs without compiling or running the game."""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_native_outputs import RETAIL, inventory

binary = RETAIL.read_bytes()
records = {row['name']: row for row in inventory()['outputs']
           if row['datamap_owners'] == ['CBasePropDoor']}
for name, member in (
    ('OnOpen', '0x1714'), ('OnFullyOpen', '0x16e4'),
    ('OnClose', '0x16fc'), ('OnFullyClosed', '0x16cc'),
    ('OnBlockedClosing', '0x166c'), ('OnBlockedOpening', '0x1684'),
    ('OnUnblockedClosing', '0x169c'), ('OnUnblockedOpening', '0x16b4'),
    ('OnLockedUse', '0x172c'),
):
    assert records[name]['member_offset'] == member

# OnOpen from DoorOpen uses the door as both arguments. OpenIfUnlocked
# first emits OnOpen with the supplied activator, then tail-calls DoorOpen.
# OnFullyOpen uses the door as both arguments.
for address, setup in (
    (0x7e4236, '8d8314170000c744240c00000000895c2408895c2404890424'),
    (0x7e450b, '8d8314170000895c2408897c2404c744240c00000000890424'),
    (0x7e369c, '8d83e4160000c744240c00000000890424895c2408895c2404'),
    # Close movement, explicit Close input, and completion.
    (0x7e47c3, '8d86fc160000c744240c000000008974240889742404890424'),
    (0x7e4900, '895c2408c744240c000000008b00894424048d83fc160000890424'),
    (0x7e3828, '8d83cc160000894c2404890424c744240c00000000895c2408'),
    # Opening/closing obstruction and the two locked-use branches.
    (0x7e5753, '895c240881c38416000089742404891c24c744240c00000000'),
    (0x7e5805, '895c240881c36c16000089742404891c24c744240c00000000'),
    (0x7e5266, '8b4510c744240c00000000897c2404891c2489442408'),
    (0x7e52f2, '8b4510c744240c00000000897c2404891c2489442408'),
    # EndBlocked picks an output after setting up the shared arguments.
    (0x7d6716, '8d86b4160000890424'),
    (0x7d6770, '8d869c160000890424'),
):
    expected = bytes.fromhex(setup)
    call = address + len(expected)
    assert binary[address:call] == expected and binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == 0x62df10
assert binary[0x7e4536] == 0xe9
assert 0x7e453b + struct.unpack_from('<i', binary, 0x7e4537)[0] == 0x7e4030
assert binary[0x7d66fd:0x7d6716] == bytes.fromhex(
    '83bef415000003c744240c000000008974240889742404745a')

source = (ROOT / 'game/server/props.cpp').read_bytes().decode('latin1')
io = source.split('void CBasePropDoor::OpenIfUnlocked(', 1)[1].split(
    'void CBasePropDoor::InputToggle', 1)[0]
begin = source.split('void CBasePropDoor::DoorOpen(', 1)[1].split(
    'void CBasePropDoor::DoorOpenMoveDone', 1)[0]
done = source.split('void CBasePropDoor::DoorOpenMoveDone(', 1)[1].split(
    'm_hActivator = NULL;', 1)[0]
assert io.index('m_OnOpen.FireOutput(pActivator, this)') < io.index('DoorOpen(pOpenAwayFrom)')
assert begin.index('BeginOpening(pOpenAwayFrom)') < begin.index('m_OnOpen.FireOutput(this, this)')
assert done.index('SetDoorState( DOOR_STATE_OPEN )') < done.index('m_OnFullyOpen.FireOutput(this, this)')
assert done.index('m_OnFullyOpen.FireOutput(this, this)') < done.index('OnDoorOpened()')
close_input = source.split('void CBasePropDoor::InputClose(', 1)[1].split(
    'void CBasePropDoor::InputOpen', 1)[0]
close = source.split('void CBasePropDoor::DoorClose(', 1)[1].split(
    'void CBasePropDoor::DoorCloseMoveDone', 1)[0]
closed = source.split('void CBasePropDoor::DoorCloseMoveDone(', 1)[1].split(
    'void CBasePropDoor::MasterStartBlocked', 1)[0]
assert close_input.index('m_OnClose.FireOutput(inputdata.pActivator, this)') < close_input.index('DoorClose()')
assert close.index('BeginClosing()') < close.index('m_OnClose.FireOutput(this, this)')
assert closed.index('SetDoorState( DOOR_STATE_CLOSED )') < closed.index('m_OnFullyClosed.FireOutput(m_hActivator, this)')
assert 'm_OnBlockedClosing.FireOutput(pOther, this)' in source
assert 'm_OnBlockedOpening.FireOutput( pOther, this )' in source
assert 'm_OnLockedUse.FireOutput( pActivator, pCaller )' in source
unblocked = source.split('void CBasePropDoor::EndBlocked(', 1)[1].split(
    'void CBasePropDoor::OnEndBlocked(', 1)[0]
assert unblocked.index('pLinkedDoor->OnEndBlocked()') < unblocked.index('if (IsDoorClosing())')
assert unblocked.index('if (IsDoorClosing())') < unblocked.index('m_OnUnblockedClosing.FireOutput(this, this)')
assert unblocked.index('m_OnUnblockedOpening.FireOutput(this, this)') < unblocked.index('\n\tOnEndBlocked();')
# The checkpoint leaf inherits PlayerOpen and the output owner through
# CPropDoorRotating. The native input forwards both input handles to use.
assert binary[0x7e69ad:0x7e69b7] == bytes.fromhex('c7057c60f400a060f400')
assert binary[0x7e5adf:0x7e5ae9] == bytes.fromhex('c705ac60f400bc60f400')
input_type, _, _, _, input_name, _, input_fn = struct.unpack_from('<7I', binary, 0xf439a0)
assert input_type == 0 and binary[input_name:input_name + 11] == b'PlayerOpen\0'
assert input_fn == 0x7d37c0
assert binary[0x7d3807:0x7d3825] == bytes.fromhex(
    'c744240c010000008b5304895424088b13890c2489542404ff90c0040000')
assert source.count('DEFINE_INPUTFUNC( FIELD_VOID, "PlayerOpen", InputPlayerOpen )') == 1
player_open = source.split('void CBasePropDoor::InputPlayerOpen(', 1)[1].split('#endif', 1)[0]
assert 'door->GetMaster()' in player_open and 'SF_DOOR_IGNORE_USE' in player_open
assert 'door->OnUse( inputdata.pActivator, inputdata.pCaller, USE_ON, 0.0f )' in player_open
print('PASS: nine retail output records, twelve firing sites and inherited PlayerOpen dispatch.')
