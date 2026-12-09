from pathlib import Path
r=Path.cwd();s=(r/'game/server/terror/Director/FinaleTrigger.cpp').read_text(encoding='utf-8');assert 'DEFINE_OUTPUT( m_OnUseCancel, "UseCancel" )' in s;assert 'DEFINE_KEYFIELD( m_flUseDuration, FIELD_FLOAT, "UseDuration" )' in s
assert 'm_OnUseCancel.FireOutput(user, this)' in s and 'm_hTimedUser = NULL;' in s
assert 'Use(player, player, USE_ON, 1)' in s
assert 'm_bCompletingTimedUse' in s and 'StandoffTimedUse' in s
base=(r/'game/server/baseentity.cpp').read_bytes().decode('latin1')
assert 'DEFINE_OUTPUT( m_OnKilled, "OnKilled" )' not in base
assert 'm_OnKilled.FireOutput' not in base
can=(r/'game/shared/terror/weapons/l4d_carryable_items.cpp').read_bytes().decode('latin1')
a=can.index('void CGasCan::Event_Killed');b=can.index('#else',a)
assert can.index('m_OnKilled.FireOutput( this, this )',a,b) < can.index('BaseClass::Event_Killed( info )',a,b)
weapon=(r/'game/shared/terror/weapons/TerrorWeapon.cpp').read_bytes().decode('latin1')
a=weapon.index('int CTerrorWeapon::OnTakeDamage');b=weapon.index('void CTerrorWeapon::Event_Killed',a)
assert weapon.index('m_takedamage = DAMAGE_NO',a,b) < weapon.index('Event_Killed( info )',a,b)
auto=(r/'game/server/logicauto.cpp').read_bytes().decode('latin1')
a=auto.index('m_OnMapSpawn.FireOutput');b=auto.index('if ( g_pGameRules->IsMultiplayer()',a)
assert auto.index('CommandLine()->FindParm( "-pressdemo" )',a,b) < auto.index('m_OnDemoMapSpawn.FireOutput(NULL, this)',a,b)
import sys
sys.path.insert(0,str(r/'porting/tools'))
from audit_l4d2_native_outputs import inventory
native=inventory()['outputs']
assert all(len(x['datamap_owners']) == 1 for x in native)
for name,owner in [('OnReachedFloor','CInfoElevatorFloor'),('OnShowMessage','CMessage'),('OnGameplayStart','CInfoDirector')]:
 assert [x['datamap_owners'] for x in native if x['name']==name] == [[owner]]
assert [x['datamap_owners'] for x in native if x['name']=='OnKilled']==[['CGasCan']]
assert [x['datamap_owners'] for x in native if x['name']=='OnDemoMapSpawn']==[['CLogicAuto']]
train=(r/'game/server/trains.cpp').read_bytes().decode('latin1');assert 'DEFINE_OUTPUT( m_OnNext, "OnNext" )' in train and 'm_OnNext.FireOutput( pNext, this )' in train
relay=(r/'game/server/logicrelay.cpp').read_bytes().decode('latin1')
a=relay.index('void CLogicRelay::InputTrigger');trigger=relay[a:]
assert trigger.index('m_hTriggerCaller = inputdata.pCaller') < trigger.index('m_OnTrigger.FireOutput( inputdata.pActivator, this )')
assert trigger.index('m_OnTrigger.FireOutput') < trigger.index('m_bWaitForRefire = true') < trigger.index('g_EventQueue.AddEvent')
assert 'm_OnTrigger.GetMaxDelay() + 0.001, this, this' in trigger
a=relay.index('void CLogicRelay::InputCancelPending');b=relay.index('void CLogicRelay::InputDisable',a)
assert relay.index('g_EventQueue.CancelEvents( this )',a,b) < relay.index('m_bWaitForRefire = false',a,b)
queue=(r/'game/server/cbase.cpp').read_bytes().decode('latin1')
dispatch=queue.split('void CEventQueue::ServiceEvents( void )',1)[1].split('void CC_DumpEventQueue()',1)[0]
early_unlink=dispatch.split('#ifdef TERROR',1)[1].split('#endif',1)[0]
late_unlink=dispatch.split('#ifndef TERROR',1)[1].split('#endif',1)[0]
assert 'RemoveEvent( pe );' in early_unlink and 'RemoveEvent( pe );' in late_unlink
assert dispatch.index('#ifdef TERROR') < dispatch.index('->AcceptInput(') < dispatch.index('#ifndef TERROR')
assert dispatch.index('delete pe;') < dispatch.rindex('pe = m_Events.m_pNext;')
from audit_l4d2_native_outputs import RETAIL
from struct import unpack_from
binary=RETAIL.read_bytes()
assert binary[0x6de37c:0x6de384] == bytes.fromhex('c744240c00000000')
assert binary[0x6de38a:0x6de397] == bytes.fromhex('895c24088b06893c2489442404')
assert unpack_from('<d',binary,0xbf8cf0)[0] == .001
assert binary[0x6de32a:0x6de331] == bytes.fromhex('c6837504000000')
counter=(r/'game/server/logicentities.cpp').read_bytes().decode('latin1')
a=counter.index('BEGIN_DATADESC( CMathCounter )');b=counter.index('END_DATADESC()',a)
import re
counter_desc=re.sub(r'#ifndef TERROR\r?\n.*?#endif', '', counter[a:b], flags=re.S)
assert set(re.findall(r'DEFINE_OUTPUT\([^,]+,\s*"([^"]+)"',counter_desc)) == {'OutValue','OnHitMin','OnHitMax','OnGetValue'}
assert set(row['name'] for row in native if row['datamap_owners']==['CMathCounter']) == {'OutValue','OnHitMin','OnHitMax','OnGetValue'}
assert '"SetMaxValueNoFire"' not in counter_desc and '"SetMinValueNoFire"' not in counter_desc
a=counter.index('void CMathCounter::InputGetValue');b=counter.index('void CMathCounter::InputEnable',a)
assert 'm_OnGetValue.Set( flOutValue, inputdata.pActivator, inputdata.pCaller )' in counter[a:b]
assert binary[0x6d91ef:0x6d91f4] == bytes.fromhex('8b50048b38')
case_outputs={row['name'] for row in native if row['datamap_owners']==['CLogicCase']}
assert case_outputs == {f'OnCase{i:02d}' for i in range(1,17)} | {'OnDefault'}
a=counter.index('void CLogicCase::InputValue');b=counter.index('int CLogicCase::BuildCaseMap',a)
case_input=counter[a:b]
assert '!stricmp(STRING(m_nCase[i]), pszValue)' in case_input
assert 'm_OnCase[i].FireOutput( inputdata.pActivator, this )' in case_input
assert 'm_OnDefault.Set( inputdata.value, inputdata.pActivator, this )' in case_input
assert case_input.index('return;') < case_input.index('m_OnDefault.Set')
assert binary[0x6d8af6:0x6d8b08] == bytes.fromhex('895c2408c744240c000000008b0089442404')
a=counter.index('void CLogicCase::InputPickRandomShuffle');b=counter.index('\n}',a)+2
shuffle=re.sub(r'#ifndef TERROR\r?\n.*?#endif', '', counter[a:b], flags=re.S)
assert 'nCaseCount--' not in shuffle
assert shuffle.index('m_OnCase[nCase].FireOutput') < shuffle.index('m_nShuffleCases--') < shuffle.index('m_nLastShuffleCase = nCase')
assert binary[0x6dad1f:0x6dad24] == bytes.fromhex('e9fefeffff')
assert binary[0x6dac28:0x6dac2b] == bytes.fromhex('83e801')
assert {row['name'] for row in native if row['datamap_owners']==['CLogicCompare']} == {'OnEqualTo','OnNotEqualTo','OnGreaterThan','OnLessThan'}
a=counter.index('void CLogicCompare::DoCompare');b=counter.index('int CLogicCompare::DrawDebugTextOverlays',a)
compare=counter[a:b]
assert 'm_OnEqualTo.Set(flInValue, pActivator, this)' in compare
assert compare.index('m_OnNotEqualTo.Set') < compare.index('if (flInValue > m_flCompareValue)')
assert binary[0x6daf08:0x6daf16] == bytes.fromhex('f30f1045b40f2f8344040000777a')
assert {row['name'] for row in native if row['datamap_owners']==['CLogicBranch']} == {'OnTrue','OnFalse'}
assert {row['name'] for row in native if row['datamap_owners']==['CLogicBranchList']} == {'OnAllTrue','OnAllFalse','OnMixed'}
a=counter.index('void CLogicBranch::UpdateValue');b=counter.index('bool CLogicBranch::GetLogicBranchState',a)
branch=counter[a:b]
assert branch.index('m_bInValue = bNewValue') < branch.index('g_EventQueue.AddEvent') < branch.index('if ( eFire == LOGIC_BRANCH_FIRE )')
assert 'g_EventQueue.AddEvent( pEntity, "_OnLogicBranchChanged", 0, this, this )' in branch
for name in ('True','False'):
    assert f'm_On{name}.FireOutput( pActivator, this )' in branch
# Changed notification targets the resolved listener; removal instead targets
# the branch itself in retail. Preserve that quirk rather than silently fixing it.
assert binary[0x6db2c5:0x6db2c9] == bytes.fromhex('89442404')
assert binary[0x6d8245:0x6d8249] == bytes.fromhex('895c2404')
a=counter.index('void CLogicBranch::UpdateOnRemove');b=counter.index('void CLogicBranch::InputSetValue',a)
assert 'g_EventQueue.AddEvent( this, "_OnLogicBranchRemoved", 0, this, this )' in counter[a:b]
a=counter.index('void CLogicBranchList::InputTest');b=counter.index('int CLogicBranchList::DrawDebugTextOverlays',a)
listener=counter[a:b]
assert listener.index('m_eLastState = LOGIC_BRANCH_LISTENER_NOT_INIT') < listener.index('DoTest( inputdata.pActivator )')
for name,state,address,encoded in (
    ('AllTrue','ALL_TRUE',0x6dbb0f,'c7809404000001000000'),
    ('AllFalse','ALL_FALSE',0x6dbb64,'c7809404000002000000'),
    ('Mixed','MIXED',0x6dbbb2,'c7809404000003000000')):
    assert listener.index(f'm_On{name}.FireOutput( pActivator, this )') < listener.index(f'm_eLastState = LOGIC_BRANCH_LISTENER_{state};')
    assert binary[address:address+10] == bytes.fromhex(encoded)
assert {row['name'] for row in native if row['datamap_owners']==['CMathRemap']} == {'OutValue'}
assert {row['name'] for row in native if row['datamap_owners']==['CMathColorBlend']} == {'OutColor'}
a=counter.index('void CMathColorBlend::InputValue');b=counter.index('void CC_Global_Set',a)
blend=counter[a:b]
for channel in 'rgba':
    assert f'Color.{channel} = m_OutColor1.{channel} + ( ( m_OutColor2.{channel} - m_OutColor1.{channel} ) * flInvRange ) * flInputDelta;' in blend
assert 'm_OutValue.Set(Color, inputdata.pActivator, this)' in blend
# Native reciprocal, delta*reciprocal, then input multiplication and truncation.
assert binary[0x6d7958:0x6d795c] == bytes.fromhex('f30f5ec8')
assert binary[0x6d7969:0x6d7971] == bytes.fromhex('f30f59c1f30f59c2')
import struct
f32=lambda value: struct.unpack('<f',struct.pack('<f',value))[0]
# Range 0..100, input 10, channel range 0..10 exposes the old SDK rounding.
assert int(f32(f32(10.0*10.0)/100.0)) == 1
assert int(f32(f32(10.0*f32(1.0/100.0))*10.0)) == 0
assert {row['name'] for row in native if row['datamap_owners']==['CEnvGlobal']} == {'Counter'}
a=counter.index('void CEnvGlobal::InputGetCounter');b=counter.index('void CEnvGlobal::InputToggle',a)
global_counter=counter[a:b]
assert global_counter.index('GlobalEntity_IsInTable') < global_counter.index('GlobalEntity_Add(') < global_counter.index('m_outCounter.Set(')
assert 'm_outCounter.Set( GlobalEntity_GetCounter( m_globalstate ), inputdata.pActivator, this )' in global_counter
# FIELD_INTEGER (5); activator saved from inputdata[0], entity caller, delay 0.
assert binary[0x6d7d9d:0x6d7da5] == bytes.fromhex('c744240405000000')
assert binary[0x6d7dd4:0x6d7ddc] == bytes.fromhex('895c240c897c2408')
assert binary[0x6d7de5:0x6d7ded] == bytes.fromhex('c744241000000000')
a=counter.index('void CMathRemap::InputValue');b=counter.index('class CMathColorBlend',a)
remap=counter[a:b]
assert '((flValue - m_flInMin) * (m_flOut2 - m_flOut1)) / (m_flInMax - m_flInMin)' in remap
assert 'SF_MATH_REMAP_IGNORE_OUT_OF_RANGE' in remap
assert 'SF_MATH_REMAP_CLAMP_OUTPUT_TO_RANGE' in remap
assert remap.index('if ( m_bEnabled == true )') < remap.index('m_OutValue.Set(flRemappedValue, inputdata.pActivator, this)')
assert binary[0x6d937f:0x6d9387] == bytes.fromhex('c744241000000000')
assert {row['name'] for row in native if row['datamap_owners']==['CLogicLineToEntity']} == {'Line'}
a=counter.index('void CLogicLineToEntity::Think');b=counter.index('const int SF_MATH_REMAP_IGNORE_OUT_OF_RANGE',a)
line=counter[a:b]
assert 'if (!pDest || !pSrc || !pDest->edict() || !pSrc->edict())' in line
assert 'm_Line.Set( vec3_origin, this, this )' in line
assert 'SetNextThink( gpGlobals->curtime + 10 )' in line
assert 'VectorSubtract( pDest->GetAbsOrigin(), pSrc->GetAbsOrigin(), delta )' in line
assert 'm_Line.Set(delta, this, this)' in line
assert 'SetNextThink( gpGlobals->curtime + 0.01f )' in line
# Native Think virtual slot 0xc89d2c resolves to 0x6d8f90. Both output
# paths send a vector (FIELD_VECTOR=3), self/self, zero delay.
assert struct.unpack_from('<I',binary,0xc89d2c)[0] == 0x6d8f90
for address in (0x6d9009,0x6d9154):
    assert binary[address:address+10] == bytes.fromhex('c7835004000003000000')
for address in (0x6d9064,0x6d9181):
    assert binary[address:address+8] == bytes.fromhex('895c240c895c2408')
assert struct.unpack_from('<f',binary,0xbf9520)[0] == 10.0
assert struct.unpack_from('<f',binary,0xbfb980)[0] == f32(.01)
# End entity is resolved into ESI, start into EDI. Subtract start origin.
assert binary[0x6d910f:0x6d9117] == bytes.fromhex('f30f5c97e0020000')
print('Source/binary inspection passed: gascan, press-demo, train/standoff, relay, counter, case, compare, branch, remap, color, global and line contracts. No compiler or game invoked.')
