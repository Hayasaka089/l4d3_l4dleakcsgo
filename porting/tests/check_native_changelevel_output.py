"""Check trigger_changelevel's native output route without building the game."""

import argparse
from pathlib import Path
import struct


def check_order(text, *parts):
    cursor = 0
    for part in parts:
        cursor = text.index(part, cursor) + len(part)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("retail_server", type=Path)
    args = parser.parse_args()
    retail = args.retail_server.read_bytes()
    source = (Path(__file__).resolve().parents[2] / "game/server/triggers.cpp").read_bytes()

    def destination(address):
        assert retail[address] == 0xE8
        return address + 5 + struct.unpack_from("<i", retail, address + 1)[0]

    assert destination(0xB12593) == 0xB122C0
    assert destination(0xB1237D) == 0x62DF10
    assert destination(0xB12385) == 0xB11E60
    assert destination(0xB123C6) == 0x8640D0
    assert retail[0xB123A8:0xB123AE] == bytes.fromhex("ff929c000000")
    assert struct.unpack_from("<I", retail, 0xC1BFA8 + 0x9C)[0] == 0x8E6640
    assert retail[0xCEE310:0xCEE310 + len(b"Preparing player entities for changelevel")] == (
        b"Preparing player entities for changelevel"
    )
    assert destination(0x8E66A7) == 0x8EAD60
    assert retail[0x8EADC8:0x8EADCE] == bytes.fromhex("ff90c4080000")
    assert struct.unpack_from("<I", retail, 0xD0B6A8 + 0x8C4)[0] == 0x8E63D0
    assert retail[0x8EADB4:0x8EADBD] == bytes.fromhex("83be6c1f0000027411")
    assert destination(0x8E63DB) == 0x4F6480
    assert retail[0x8E63E2:0x8E63E4] == bytes.fromhex("740c")
    assert retail[0x8E63F5:0x8E63FD] == bytes.fromhex("ff907807000084c0")
    assert struct.unpack_from("<I", retail, 0xD0B6A8 + 0x778)[0] == 0x796CA0
    assert retail[0x796CA7:0x796CB4] == bytes.fromhex("8b8050010000c1e80883e001c3")
    assert retail[0x8E63FD:0x8E63FF] == bytes.fromhex("0f85")
    assert 0x8E6403 + struct.unpack_from("<i", retail, 0x8E63FF)[0] == 0x8E652B
    assert retail[0x3FCC6F:0x3FCC77] == bytes.fromhex("8bb35001000009f7")
    assert retail[0x8E652E:0x8E6536] == bytes.fromhex("c744240420000000")
    assert destination(0x8E6536) == 0x3FCC60
    for address in (0x8E6433, 0x8E65BE):
        assert retail[address:address + 7] == bytes.fromhex("80b8dc17000000")
    assert destination(0x8E65B6) == 0x515540
    assert destination(0x8E6443) == 0x98EA00
    assert retail[0x8E65E4:0x8E65EA] == bytes.fromhex("ff9270040000")
    assert struct.unpack_from("<I", retail, 0xD0B6A8 + 0x470)[0] == 0x9C6620
    assert destination(0x8E65F0) == destination(0x5155E4) == 0xB19B70
    assert retail[0x5155DB:0x5155E1] == bytes.fromhex("ff9070040000")
    assert retail[0x5155EB:0x5155F6] == bytes.fromhex("897c240889742404891c24")
    assert retail[0x5155F6:0x5155FC] == bytes.fromhex("ff9020070000")
    assert destination(0x51564C) == 0x50F180
    assert destination(0x8640F6) == 0x88ED40
    assert retail[0x8640E6:0x8640E9] == bytes.fromhex("8b7510")
    assert retail[0x864102:0x864108] == bytes.fromhex("897510895d0c")
    assert retail[0x86410B:0x86410D] == bytes.fromhex("8b02")
    assert retail[0x864113:0x864115] == bytes.fromhex("ffe0")
    assert retail[0xB12588:0xB12590] == bytes.fromhex("c744240400000000")

    assert destination(0xB11F17) == 0xB11D40
    assert destination(0xB11D6A) == 0xB11C20
    assert destination(0xB11D93) == 0xB08BF0
    assert destination(0xB11D04) == 0xB11580
    for address, name in ((0xB11EF5, b"OutsideTransition"), (0xB11F51, b"InsideTransition")):
        operands = retail[address - 12:address + 8]
        assert operands[:12] == bytes.fromhex("897c24108974240c89742408")
        name_address = struct.unpack_from("<I", operands, 16)[0]
        assert retail[name_address:name_address + len(name) + 1] == name + b"\0"

    landmark = source.split(b"CBaseEntity *CChangeLevel::FindLandmark(", 1)[1]
    landmark = landmark.split(b"void CChangeLevel::InputChangeLevel(", 1)[0]
    check_order(landmark, b"FindEntityByName( NULL, pLandmarkName )", b'"info_landmark"',
                b"FindEntityByName( pentLandmark, pLandmarkName )", b"return NULL")

    membership = source.split(b"bool CChangeLevel::IsEntityInTransition(", 1)[1]
    membership, notify = membership.split(b"void CChangeLevel::NotifyEntitiesOutOfTransition()", 1)
    check_order(membership, b"InTransitionVolume(", b"TRANSITION_VOLUME_SCREENED_OUT", b"FindLandmark(",
                b"GetPVSForCluster(", b"WorldSpaceSurroundingBounds(", b"CheckBoxInPVS(")
    notify = notify.split(b"void CChangeLevel::WarnAboutActiveLead(", 1)[0]
    check_order(notify, b"FCAP_NOTIFY_ON_TRANSITION", b"FCAP_ACROSS_TRANSITION|FCAP_FORCE_TRANSITION",
                b"!IsEntityInTransition( pEnt )", b'AcceptInput( "OutsideTransition", this, this, emptyVariant, 0 )',
                b'AcceptInput( "InsideTransition", this, this, emptyVariant, 0 )')

    volume = source.split(b"int CChangeLevel::InTransitionVolume(", 1)[1]
    volume = volume.split(b"int CChangeLevel::BuildChangeLevelList(", 1)[0]
    check_order(volume, b"FCAP_FORCE_TRANSITION", b"TRANSITION_VOLUME_PASSED", b"GetRootMoveParent()",
                b"TRANSITION_VOLUME_NOT_FOUND", b'"trigger_transition"', b"TestEntityTriggerIntersection_Accurate(",
                b"TRANSITION_VOLUME_PASSED", b"TRANSITION_VOLUME_SCREENED_OUT", b"return inVolume")

    spawn = source.split(b"void CChangeLevel::Spawn( void )", 1)[1]
    spawn, activate = spawn.split(b"void CChangeLevel::Activate( void )", 1)
    check_order(spawn, b"SF_CHANGELEVEL_NOTOUCH", b"SF_TRIGGER_ALLOW_CLIENTS | SF_TRIGGER_ALLOW_ALL",
                b"SetThink( &CChangeLevel::CheckChangeLevelThink )", b"SetNextThink(")
    activate = activate.split(b"static char st_szNextMap", 1)[0]
    check_order(activate, b"MapLoad_NewGame", b"SF_CHANGELEVEL_CHAPTER", b"RemoveSolidFlags(", b"SetTouch( NULL )")
    assert b"SetNextThink(" not in activate and b"SetThink(" not in activate

    handoff = source.split(b"void CChangeLevel::ChangeLevelNow(", 1)[1]
    handoff, poll = handoff.split(b"void CChangeLevel::CheckChangeLevelThink()", 1)
    check_order(handoff, b"m_bTouched = true", b"FindLandmark(", b"m_hActivator = pActivator",
                b"m_OnChangeLevel.FireOutput(pActivator, this)", b"NotifyEntitiesOutOfTransition();",
                b"g_pGameRules->OnBeginChangeLevel( st_szNextMap, NULL )",
                b"TheDirector->DirectorChangelevel( st_szNextMap, st_szNextSpot )")
    rules = (Path(__file__).resolve().parents[2] / "game/shared/terror/TerrorGameRules.cpp").read_bytes()
    rules_handoff = rules.split(b"void CTerrorGameRules::OnBeginChangeLevel(", 1)[1].split(
        b"bool CTerrorGameRules::InRoundRestart(", 1
    )[0]
    check_order(rules_handoff, b"EndCinematicCamera()", b"CaptureTerrorCampaignStats( nextMapName )")
    player_source = (Path(__file__).resolve().parents[2] / "game/server/terror/TerrorPlayer.cpp").read_bytes()
    capture = player_source.split(b"void CaptureTerrorCampaignStats(", 1)[1].split(
        b"void RestoreTerrorCampaignStats(", 1
    )[0]
    check_order(capture, b"!player->IsConnected()", b"player->OnBeginChangeLevel( nextMap )",
                b"!prepared && !captureVersusStats", b"player->GetTeamNumber() != TEAM_SURVIVOR")
    assert b"IsGenericCooperativeMode()" not in capture and b"IsSoloMode()" not in capture
    prepare = player_source.split(b"bool CTerrorPlayer::OnBeginChangeLevel(", 1)[1].split(
        b"void CTerrorPlayer::SaveChangeLevelState(", 1
    )[0]
    check_order(prepare, b"IsVersusMode()", b"return false;",
                b"IsEffectActive( EF_ITEM_BLINK )", b"return false;",
                b"GetActiveWeapon()", b"backpack->ResolveActionForChangeLevel()",
                b"UpdateMissionStats()", b"SaveChangeLevelState( nextMap )", b"return true;")
    assert b"EF_NODRAW" not in prepare
    checkpoint = source.split(b"void InfoChangelevel::CheckpointThink()", 1)[1].split(
        b"BEGIN_DATADESC( CChangeLevel )", 1
    )[0]
    pending = checkpoint.split(b"m_bChanging = true;", 1)[1]
    assert b"OnBeginChangeLevel(STRING(m_map))" not in pending
    assert b"CaptureTerrorCampaignStats(" not in pending
    check_order(pending, b"player->UpdateMissionStats()", b"player->ShowTransitionStats()",
                b"player->OnMissionWon()")
    effects = (Path(__file__).resolve().parents[2] / "public/const.h").read_bytes()
    effect_bit = effects.split(b"EF_ITEM_BLINK", 1)[1].split(b",", 1)[0]
    assert int(effect_bit.split(b"=", 1)[1].strip(), 16) == 1 << 8
    drop = player_source.split(b"void CTerrorPlayer::Weapon_Drop(", 1)[1].split(
        b"Vector CTerrorPlayer::Weapon_ShootPosition(", 1
    )[0]
    check_order(drop, b"BaseClass::Weapon_Drop(", b'CreateEvent( "weapon_drop" )',
                b'SetInt( "userid"', b'SetInt( "propid"', b'SetString( "item"', b"FireEvent( event )")
    backpack = (Path(__file__).resolve().parents[2] / "game/shared/terror/weapons/base_backpack_item.cpp").read_bytes()
    resolve = backpack.split(b"void CBaseBackpackItem::ResolveActionForChangeLevel()", 1)[1].split(
        b"void CBaseBackpackItem::ConsumeCompletedAction(", 1
    )[0]
    check_order(resolve, b"!m_bPerformingAction", b"GetChangeLevelActionTarget()", b"transitionTarget->IsPlayer()",
                b"playerTarget->IsAlive()", b"playerTarget->IsSurvivor()", b"!playerTarget->IsIncapacitated()",
                b"PrepareActionCompletion( owner.Get() )", b"CancelAction()", b"item->IsMarkedForDeletion()",
                b"owner->Weapon_Drop( item.Get() )", b"UTIL_Remove( item.Get() )",
                b"item->OnActionComplete( owner.Get(), actionTarget.Get(), true )")
    ordinary = backpack.split(b"void CBaseBackpackItem::CompleteAction()", 1)[1].split(b"#ifndef", 1)[0]
    check_order(ordinary, b"PrepareActionCompletion( owner.Get() )",
                b"OnActionComplete( owner.Get(), m_hActionTarget.Get(), false )")
    support = (Path(__file__).resolve().parents[2] / "game/shared/terror/weapons/l4d_support_items.cpp").read_bytes()
    defib_target = support.split(b"CBaseEntity *CItemDefibrillator::GetChangeLevelActionTarget() const", 1)[1]
    assert b"return m_hDefibCorpse.Get();" in defib_target.split(b"#endif", 1)[0]
    for weapon, effect in ((b"CFirstAidKit", b"pTarget->TakeHealth("),
                           (b"CItemDefibrillator", b"pTarget->OnRevivedByDefibrillatorInternal("),
                           (b"CBaseUpgradePack", b"CreateEntityByName( GetBoxClassname() )"),
                           (b"CItemAmmoPack", b"target->SetAmmoCount(")):
        handler = support.split(b"void " + weapon + b"::OnActionComplete(", 1)[1].split(b"#endif", 1)[0]
        if weapon == b"CItemAmmoPack":
            check_order(handler, b'CreateEvent( "ammo_pack_used" )', b"FireEvent( event )",
                        b"target = recipient.Get()", b"weapon = GetRefillWeapon( target )",
                        effect, b'"GivenAmmo"', b"giver.Get() != recipient.Get()",
                        b'"GivenAmmoDelayed"', b"gpGlobals->curtime + 1.0f",
                        b"CFollowupTargetSpec_t( listener )", b"if ( !dropped && pack && giver",
                        b"ConsumeCompletedAction(")
        else:
            check_order(handler, effect, b"if ( !dropped )", b"ConsumeCompletedAction(")
        assert b"GetTerrorPlayerOwner()" not in handler
    director_source = (Path(__file__).resolve().parents[2] / "game/server/terror/Director.cpp").read_bytes()
    director_handoff, director_prepare = director_source.split(b"void CDirector::DirectorChangelevel(", 1)[1].split(
        b"void CDirector::OnBeginChangeLevel(", 1)
    check_order(director_handoff, b"TerrorSetTransitionLandmark( nextMap, landmark )",
                b"ShutdownScriptedMode( 3, nextMap )", b"engine->ChangeLevel( nextMap, NULL )")
    assert director_prepare.startswith(b")")
    assert b"ShutdownScriptedMode" not in director_prepare.split(b"void CDirector::OnRoundStart(", 1)[0]
    poll = poll.split(b"void CChangeLevel::TouchChangeLevel", 1)[0]
    check_order(poll, b"TEAM_SURVIVOR", b"!IsTouching( player )", b"TEAM_ZOMBIE", b"IsTouching( player )",
                b"if ( !survivorInside )", b"m_hTouchingEntities", b"TS_AT_BOTTOM", b"ChangeLevelNow( NULL )")
    print("PASS: trigger_changelevel native output route and source guards")


if __name__ == "__main__":
    main()
