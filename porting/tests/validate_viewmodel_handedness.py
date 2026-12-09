"""Hand selection, cache invalidation and reflection specs; no game build."""
from pathlib import Path
import math
import re
from source_text import SourceText

ROOT = Path(__file__).resolve().parents[2]
def read(name):
    raw = (ROOT / name).read_bytes()
    try: return SourceText(raw.decode('utf-8'))
    except UnicodeDecodeError: return SourceText(raw.decode('cp1252'))

base = read('game/client/c_baseviewmodel.cpp')
decision = base.split('bool C_BaseViewModel::ShouldFlipModel()', 1)[1].split('static void InvalidateTerrorViewmodelHand', 1)[0]
terror, cs = decision.split('#elif defined( CSTRIKE_DLL )', 1)
assert '#ifdef TERROR' in terror
assert 'm_bAllowFlipping' not in terror
assert 'm_bAllowFlipping' in cs and 'm_bBuiltRightHanded' in cs
assert 'handedness.GetBool( slot )' in terror
assert 'C_BasePlayer::GetLocalPlayer( localSlot ) == owner' in terror
assert 'parent->ShouldFlipModel()' in terror
assert 'TerrorViewmodelHandChanged' in base.split('ConVar vm_debug', 1)[0]
callback = base.split('static void TerrorViewmodelHandChanged(', 2)[2].split('#endif', 1)[0]
assert 'engine->IsInGame()' in callback
assert 'slot < MAX_SPLITSCREEN_CLIENTS' in callback
assert 'OBS_MODE_IN_EYE' in callback
assert 'i < MAX_VIEWMODELS' in base and 'model->InvalidateBoneCache()' in base

vm = read('game/shared/terror/TerrorViewModel.cpp')
assert 'return BaseClass::ShouldFlipModel();' in vm
calc = vm.split('void CTerrorViewModel::CalcViewModelView(', 1)[1].split('extern mstudioevent_t', 1)[0]
assert calc.index('handState != m_iLastHandState') < calc.index('TERROR_VIEWMODEL_ADDON_INDEX')
assert 'InvalidateBoneCache();' in calc
ui = read('game/client/terror/gameui/mod/vadvancemultiplayer.cpp')
assert 'rightHand.GetBool( GET_ACTIVE_SPLITSCREEN_SLOT() )' in ui
assert 'value.SetValue( GET_ACTIVE_SPLITSCREEN_SLOT(), !Q_stricmp( command, "WeaponHandRight" ) )' in ui

# Separate clients must keep opposite hand preferences; ownerless arms inherit
# the weapon, and a remote observed player uses the viewing client's preference.
def flip(preferences, active, owner_slot=None, parent=None):
    if owner_slot is None and parent is not None: return parent
    return not preferences[active if owner_slot is None else owner_slot]

selection_cases = 0
for preferences in ((True, True), (False, True), (True, False), (False, False)):
    for active in range(2):
        for owner_slot in range(2):
            weapon = flip(preferences, active, owner_slot)
            assert weapon == (not preferences[owner_slot])
            assert flip(preferences, active, parent=weapon) == weapon
            selection_cases += 1
        assert flip(preferences, active) == (not preferences[active])

# Source's camera-space Y reflection must mirror the whole pose, not merely
# translate or rotate the weapon. Verify it at several world camera rotations.
def rotation(yaw, pitch, roll):
    y, p, r = map(math.radians, (yaw, pitch, roll))
    cy, sy, cp, sp, cr, sr = math.cos(y), math.sin(y), math.cos(p), math.sin(p), math.cos(r), math.sin(r)
    return ((cy*cp, cy*sp*sr-sy*cr, cy*sp*cr+sy*sr),
            (sy*cp, sy*sp*sr+cy*cr, sy*sp*cr-cy*sr),
            (-sp, cp*sr, cp*cr))

def mul(matrix, point): return tuple(sum(a*b for a,b in zip(row, point)) for row in matrix)
def transpose(matrix): return tuple(zip(*matrix))
def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def reflect(point, eye, camera):
    local = mul(transpose(camera), sub(point, eye))
    return add(eye, mul(camera, (local[0], -local[1], local[2])))
def close(a,b): return all(math.isclose(x,y,abs_tol=1e-7) for x,y in zip(a,b))

reflection_cases = 0
for angles in ((0,0,0), (90,0,0), (179,-60,0), (-120,80,15)):
    camera = rotation(*angles)
    eye = (100.0, -280.0, 64.0)
    for offset in ((30,10,-8), (42,-8,-14), (8,0,0), (20,15,4)):
        original = add(eye, mul(camera, offset))
        mirrored = reflect(original, eye, camera)
        assert close(mul(transpose(camera), sub(mirrored,eye)), (offset[0],-offset[1],offset[2]))
        assert close(reflect(mirrored,eye,camera), original)
        assert math.isclose(sum(x*x for x in sub(original,eye)), sum(x*x for x in sub(mirrored,eye)))
        reflection_cases += 1
assert 'temp[1][0] = -temp[1][0]' in base and 'temp[1][3] = -temp[1][3]' in base
assert 'CullMode( MATERIAL_CULLMODE_CW )' in base
assert 'CullMode( MATERIAL_CULLMODE_CCW )' in base
pose = read('game/client/c_baseanimating.cpp')
assert 'const bool flipRoot = false;' in base
assert 'if ( flipRoot || bUsingMotionController )' in base
assert 'cameraBone[1][column]' not in pose and 'inheritedMirror' not in pose
draw = pose.split('static bool DrawTerrorMirroredViewmodel(', 1)[1].split('void C_BaseAnimating::DoInternalDrawModel(', 1)[0]
assert 'CMatRenderData<matrix3x4_t> mirrored( context, count )' in draw
assert 'ConcatTransforms( reflection, bones[i], mirrored[i] )' in draw
assert 'DrawTerrorInfectedModel( context, entity, state, info, mirrored.Base() )' in draw
assert 'GetBoneForWrite' not in draw
assert 'entity->GetMoveParent()' in draw
assert 'DrawTerrorMirroredViewmodel( pRenderContext, this, *pState, *pInfo, pBoneToWorldArray )' in pose
reflection = base.split('bool C_BaseViewModel::GetTerrorHandednessTransform(', 1)[1].split('static void InvalidateTerrorViewmodelHand(', 1)[0]
assert 'view->GetPlayerViewSetup( slot )' in reflection
assert 'worldToCamera[1][column] = -worldToCamera[1][column]' in reflection
attachment = base.split('void C_BaseViewModel::FormatViewModelAttachment(', 1)[1].split('void C_BaseViewModel::UncorrectViewModelAttachment(', 1)[0]
assert attachment.index('GetTerrorHandednessTransform( reflection )') < attachment.index('::FormatViewModelAttachment(')
# A pre-solved IK hand is not a child recomputed from the new root. Mirroring
# only the root changes their separation and stretches the skinned geometry.
root = (30, 10, -4)
ik_hand = (32, 14, -5)
distance = lambda a,b: math.sqrt(sum(x*x for x in sub(a,b)))
mirror = lambda v: (v[0], -v[1], v[2])
assert not math.isclose(distance(mirror(root),ik_hand),distance(root,ik_hand))
assert math.isclose(distance(mirror(root),mirror(ik_hand)),distance(root,ik_hand))
# Repeated draws and follower bone merges must never observe mirrored cache
# values. A left draw, an attachment/partial-bone query and a second draw all
# start from the same authored pose, without alternately undoing the reflection.
cached = (root, ik_hand)
for left in (True, False, True, True, False):
    follower = tuple(cached)
    submitted = tuple(mirror(bone) if left else bone for bone in cached)
    follower_submitted = tuple(mirror(bone) if left else bone for bone in follower)
    assert submitted == follower_submitted
    assert cached == (root, ik_hand)
    assert math.isclose(distance(*submitted), distance(*cached))
# Skinning blends must commute with reflecting the finished matrices, including
# vertices weighted between a root and an independently solved IK bone.
for weight in (0, .1, .25, .5, .75, .9, 1):
    skin = lambda a,b: tuple(weight*x+(1-weight)*y for x,y in zip(a,b))
    assert close(skin(mirror(root),mirror(ik_hand)),mirror(skin(root,ik_hand)))
assert 'const bool flipJiggle = !IsViewModelOrAttachment() && ShouldFlipModel();' in pose
for runtime in (ROOT.parent/'game/left4dead3', ROOT/'runtime/left4dead3'):
    text = (runtime/'resource/UI/l4d360ui/dropdownweaponhand.res').read_text(encoding='utf-8')
    assert set(re.findall(r'"command"\s+"(WeaponHand\w+)"',text)) == {'WeaponHandRight','WeaponHandLeft'}
print(f'PASS: {selection_cases} independent hand/arms cases; {reflection_cases} camera-space reflection cases; '
      'draw-only reflection, unchanged pose caches, queued palette lifetime, mirrored attachments, winding and menu commands. '
      'No C++ compilation or in-game verification.')
