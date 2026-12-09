"""Survival HUD/result ownership and late-snapshot regression checks; no build."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
def read(name):
    data = (ROOT / name).read_bytes()
    try:
        return data.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return data.decode('cp1252').replace('\r\n', '\n')

mode = read('game/server/terror/Director/DirectorSurvivalMode.cpp')
director = read('game/server/terror/Director.cpp')
score = read('game/client/terror/SurvivalModeScoreboard.cpp')
timer = read('game/client/terror/hud/SurvivalTimerHud.cpp')
hud = read('game/client/hud_redraw.cpp')
build = read('vgui2/vgui_controls/BuildGroup.cpp')

# The engine's actual per-frame HUD dispatcher must reach the timer, rather
# than relying on VGUI's repaint/think scheduling for a gameplay clock.
assert 'pElement->Think();' in hud
assert 'void CHudSurvivalTimer::Think()' in timer
assert 'virtual void Think() override;' in read('game/client/terror/hud/SurvivalTimerHud.h')
assert 'rules->GetRoundEndTime() : gpGlobals->curtime' in timer
assert 'SetHudTime( this, "CurrentTimeDigits", elapsed + 0.005f )' in timer

# SDK BuildGroup matches the block key, not fieldName. Retail's fullscreen
# resource uses CSurvivalModeScoreboard for a child named SurvivalModeScoreboard.
assert 'char const *keyName = controlKeys->GetName()' in build
assert '!Q_stricmp(panelName, keyName)' in build
loader = read('game/client/terror/TerrorControlResource.h')
assert 'panel->FindChildByName( fieldName, false )' in loader
assert 'settings->SetName( child->GetName() )' in loader
assert 'LoadSurvivalPresentation( this, "resource/UI/FullscreenSurvivalModeScoreboard.res"' in score
presentation = score.split('static void LoadSurvivalPresentation(', 1)[1].split('bool GetTerrorSurvivalLeaderboardName', 1)[0]
assert 'LoadTerrorControlResource( panel, file, self );' in presentation
assert 'if ( !present ) child->SetVisible( false );' in presentation
assert 'rules->GetRoundEndTime() == m_flCapturedEndTime' in score
assert 'if ( !m_bCaptured && resource' not in score

loss = director.split('void CDirector::OnMissionLost', 1)[1].split('void CDirector::OnEndScenario', 1)[0]
assert loss.index('IsSurvivalMode()') < loss.index('OnFinaleLost()')
survival_branch = loss.split('IsSurvivalMode()', 1)[1].split('OnFinaleLost()', 1)[0]
assert 'EndSurvivalRound();' in survival_branch and 'return;' in survival_branch
assert 'Event.ScenarioLose' not in mode
assert 'UTIL_ScreenFade' not in mode and 'm_EndingFadeTimer' not in mode
assert 'player->UpdateSurvivalRecordTime( m_flLastRoundTime )' in mode
assert mode.index('player->UpdateSurvivalRecordTime( m_flLastRoundTime )') < mode.index('m_ResultsTimer.Start( 1.0f )')
print('Passed HUD dispatch, retail results panel ownership, late snapshot refresh, record-before-results and Survival-only loss flow. Runtime verification pending.')
