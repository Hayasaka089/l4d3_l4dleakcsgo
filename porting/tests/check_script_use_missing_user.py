"""Compare the retail missing-user branch with scripted use; no build/game."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_bytes().decode('latin1')
think = native.split('//===== FUN_00903050 @', 1)[1].split('//===== FUN_00903290 @', 1)[0]
# Independent retail evidence: invalid serial, invalid handle and null user
# all return before either release or output dispatch. Keep the interrupted
# valid-user path distinct; it DOES emit OnUseCanceled after stopping.
early = think.split('return;', 1)[0]
assert 'param_1 + 0x478' in early
assert 'uVar2 == 0xffffffff' in early
assert '*(uint *)(puVar7 + 8) != uVar2 >> 0xc' in early
assert 'piVar3 == (int *)0x0' in early
assert 'FUN_0063df10' not in early and 'FUN_00902600' not in early
assert 'FUN_00902600(param_1);\r\n  FUN_0063df10(param_1 + 0x4ac,piVar3,param_1,0);' in think

source = (ROOT / 'game/server/terror/FuncButtonTimed.cpp').read_text()
point = source.split('class CPointScriptUseTarget :', 1)[1]
entry = point.split('void ScriptUseThink()', 1)[1].split('bool CanStartUse', 1)[0]
assert entry.index('if ( !m_user )') < entry.index('return;') < entry.index('BaseClass::UseThink();')
assert 'SetThink( &CPointScriptUseTarget::ScriptUseThink )' in point
assert 'DEFINE_THINKFUNC( ScriptUseThink )' in point
brush = source.split('class CPointScriptUseTarget :', 1)[0]
assert 'SetThink( &CFuncButtonTimed::UseThink )' in brush
assert 'ScriptUseThink' not in brush

stop = native.split('//===== FUN_00902600 @', 1)[1].split('//===== ', 1)[0]
assert stop.index('param_1 + 0x46c') < stop.index('FUN_009a81c0(piVar3)') < stop.index('"PlayerUsingMe"')
release = brush.split('void CFuncButtonTimed::Cancel()', 1)[1].split('void CFuncButtonTimed::Use(', 1)[0]
assert release.index('player->StopUseActions()') < release.index('OnUseReleased()')
callback = point.split('void FinishScriptUse(', 1)[1].split('void OnUseReleased()', 1)[0]
assert '"PlayerUsingMe"' not in callback
released = point.split('void OnUseReleased()', 1)[1].split('void OnUseFinished(', 1)[0]
assert '"PlayerUsingMe", ScriptVariant_t( (HSCRIPT)NULL )' in released
completion = brush.split('void CFuncButtonTimed::UseThink()', 1)[1].split('void CFuncButtonTimed::InputEnable', 1)[0]
assert completion.index('OnUseStopping(') < completion.index('CFuncButtonTimed::Cancel()') < completion.index('OnUseFinished(')
interrupted = point.split('void Cancel() OVERRIDE', 1)[1].split('public:', 1)[0]
assert interrupted.index('FinishScriptUse(') < interrupted.index('BaseClass::Cancel()') < interrupted.index('m_OnUseCanceled.FireOutput')
print('PASS: retail invalid-user return, valid-user interruption output, separate script think and save descriptor. No runtime parity claim.')
print('PASS: native stop callback/action/user ordering and completion/interruption source paths.')

duration = native.split('//===== FUN_00901b70 @', 1)[1].split('//===== ', 1)[0]
assert '*(undefined4 *)(param_1 + 0x450) = param_2;' in duration
assert 'if (' not in duration
setter = point.split('void SetProgressBarFinishTime(', 1)[1].split('void SetProgressBarCurrentProgress(', 1)[0]
assert 'm_useTime = time;' in setter and 'MAX(' not in setter and 'IsFinite' not in setter
progress = point.split('void SetProgressBarCurrentProgress(', 1)[1].split('void StopUse()', 1)[0]
assert 'm_previousProgress = progress;' in progress and 'IsFinite' not in progress
assert 'if ( m_useTime.Get() > 0.0f )' in progress
print('PASS: retail duration raw store and source progress fraction gate; action-clock/runtime behavior remains unverified.')
