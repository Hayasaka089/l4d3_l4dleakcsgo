"""Action/corpse presentation and capture-mix removal; no build or launch."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
read = lambda p: (ROOT / p).read_bytes().decode('latin1')
client = read('game/client/terror/ClientTerrorPlayer.cpp')
server = read('game/server/terror/TerrorPlayer.cpp')
render = read('game/client/c_baseanimating.cpp')
camera = client.split('void C_ClientTerrorPlayer::CalcDeathCamView(', 1)[1].split('static ConVar cl_viewbob', 1)[0]
physical_eyes = client.split('static bool CalcTerrorRagdollEyeView(', 1)[1].split('void C_ClientTerrorPlayer::CalcDeathCamView', 1)[0]
assert 'm_hRagdoll.Get()' in camera and 'LookupAttachment( "eyes" )' in physical_eyes
assert 'LookupBone( "ValveBiped.Bip01_Head1" )' in physical_eyes
assert 'LookupBone( "bip_head" )' in physical_eyes
corpse_gate = client.split('bool C_ClientTerrorPlayer::UsesFirstPersonCorpseView()', 1)[1].split('static bool TraceTerrorActionCamera', 1)[0]
assert 'OBS_MODE_DEATHCAM' in corpse_gate and 'OBS_MODE_FREEZECAM' in corpse_gate
assert 'UsesFirstPersonCorpseView()' in camera
assert 'void C_ClientTerrorPlayer::CalcFreezeCamView' in camera
body = client.split('bool C_ClientTerrorPlayer::DrawFirstPersonLegs(', 1)[1].split('bool C_ClientTerrorPlayer::ShouldDraw()', 1)[0]
assert 'body == m_hRagdoll.Get()' in body and 'CurrentViewID() == VIEW_MAIN' in body
assert 'STUDIO_SHADOWDEPTHTEXTURE' in body and 'cutRootCount = lowerBodyOnly ? 0 : ( actionBody ? 1' in body
assert 'subject->SetupBones' in body and 'subject->LookupBone' in body
assert 'if ( actionBody )\n\t\tcutRoots[0] = subject->LookupBone( "ValveBiped.Bip01_Head1" )' in body.replace('\r\n', '\n')
viewmodel = read('game/shared/terror/TerrorViewModel.cpp')
draw = viewmodel.split('bool CTerrorViewModel::ShouldDraw()', 1)[1].split('CStudioHdr *CTerrorViewModel::OnNewModel()', 1)[0]
assert 'owner == viewer && owner->UsesAnimatedFirstPersonActionView()' in draw
assert 'owner->ShouldDrawFirstPersonLegs()' in draw
weapon = read('game/client/c_basecombatweapon.cpp')
assert 'pOwner->GetActiveWeapon() == this' in weapon
assert 'The body action uses its world item' in weapon
assert 'Vector offset( 0, 0, 0 );' in body and 'if ( !actionBody )' in body
assert 'if ( !body )\n\t\toffset.z = GetActionGroundCorrection' in body.replace('\r\n', '\n')
assert 'DrawFirstPersonLegs( *pState, *pInfo, pBoneToWorldArray, this )' in render
assert 'FCVAR_ARCHIVE | FCVAR_USERINFO' in client
calc = client.split('void C_ClientTerrorPlayer::CalcView(', 1)[1].split('bool C_ClientTerrorPlayer::IsSpecialInfectedExternalViewActive()', 1)[0]
assert calc.index('UpdateExternalView();') < calc.index('BaseClass::CalcView(') < calc.index('GetAttachment( eyes, target, angles )')
assert 'const Vector lens = target + forward * 4.0f;' in calc
assert 'TraceTerrorActionCamera( this, NULL, anchor, lens, eyeOrigin )' in calc
assert 'physics->GetRagdollOrigin() + VEC_DEAD_VIEWHEIGHT' in camera
assert 'CalcTerrorRagdollEyeView( this, corpse, anchor, eyeOrigin, eyeAngles )' in camera
assert 'TraceTerrorActionCamera( player, body, anchor, target, eyeOrigin )' in physical_eyes
assert 'CalcTerrorRagdollEyeView( this, body, anchor, eyeOrigin, eyeAngles )' in calc
trace = client.split('static bool TraceTerrorActionCamera(', 1)[1].split('void C_ClientTerrorPlayer::CalcDeathCamView', 1)[0]
assert 'UTIL_TraceHull(' in trace and 'MASK_SOLID' in trace
assert trace.index('trace.startsolid || trace.allsolid') < trace.index('position = trace.endpos')
view_render = read('game/client/viewrender.cpp').split('bool CViewRender::ShouldDrawViewModel(', 1)[1].split('bool CViewRender::UpdateRefractIfNeededByList', 1)[0]
assert 'local->GetObserverMode() == OBS_MODE_NONE && local->UsesAnimatedFirstPersonActionView()' in view_render
external = client.split('void C_ClientTerrorPlayer::UpdateExternalView()', 1)[1]
action = external.split('if ( UsesFirstPersonFallView() || UsesAnimatedFirstPersonActionView() )', 1)[1].split('const bool bWantExternalView', 1)[0]
assert 'ResetExternalView( true )' in action and 'input->CAM_ToFirstPerson()' in action
assert 'SetDesiredCameraOffset( vec3_origin )' in action
assert 'SetForcedThirdPerson( false )' in action and 'ThirdPersonSwitch( false )' in action
fall_gate = client.split('bool C_ClientTerrorPlayer::UsesFirstPersonFallView()', 1)[1].split('bool C_ClientTerrorPlayer::UsesFirstPersonCorpseView()', 1)[0]
assert all(s in fall_gate for s in ('cl_firstperson_actions.GetBool()', 'IsLocalPlayer()', 'IsSurvivor()', 'IsAlive()', 'OBS_MODE_NONE', 'ShouldDrawSurvivorFallBody()', 'render->GetViewEntity() == entindex()'))
assert 'IsSurvivorFallBody( body ) && UsesFirstPersonFallView()' in body
assert 'local->UsesFirstPersonFallView()' in view_render
assert 'terrorOwner->UsesFirstPersonFallView()' in read('game/client/c_baseviewmodel.cpp')
assert 'player && player->UsesFirstPersonFallView()' in read('game/client/terror/TerrorClientMode.cpp')
assert 'firstPersonActions && atoi( firstPersonActions ) && WantsRoamingObserverMode()' in server
for file in ('engine/audio/private/snd_dma.cpp', 'engine/audio/private/snd_channels.h',
             'game/client/terror/c_music.cpp', 'game/client/terror/c_music.h',
             'game/client/terror/ClientTerrorPlayer.cpp'):
    text = read(file)
    for obsolete in ('snd_terror_capture_', 'm_flCaptureMix', 'captureFocus'):
        assert obsolete not in text, (file, obsolete)
print('PASS: corpse/action camera/render gates, shared head-only body mask, observer preference and removal of capture audio controls. Runtime visuals/interpolation are unverified.')
