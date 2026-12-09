"""Compile the real gesture update against a small clock fixture (requires clang++)."""
from pathlib import Path
import subprocess
import tempfile
import os

root = Path(__file__).resolve().parents[2]
source = (root / 'game/shared/Multiplayer/multiplayer_animstate.cpp').read_text(encoding='latin1')
start = source.index('void CMultiPlayerAnimState::UpdateGestureLayer(')
end = source.index('\nextern ConVar mp_facefronttime;', start)
function = source[start:end]
fixture = r'''
struct CStudioHdr {};
struct Layer {
    float cycle = .25f, previous = .125f, rate = .5f;
    bool m_bSequenceFinished = false;
    int m_nActivity = 1;
    float GetCycle() { return cycle; }
    int GetSequence() { return 1; }
    float GetPlaybackRate() { return rate; }
    void SetCycle(float value) { cycle = value; }
    void SetPrevCycle(float value) { previous = value; }
};
struct GestureSlot_t {
    Layer *m_pAnimLayer;
    bool m_bAutoKill = true;
    int m_iGestureSlot = 0, m_iActivity = 1;
};
struct CBasePlayer { float GetSequenceCycleRate(CStudioHdr *, int) { return 2.f; } };
struct Globals { float frametime = .1f; } globals;
Globals *gpGlobals = &globals;
enum { ACT_INVALID = -1 };
struct CMultiPlayerAnimState {
    CBasePlayer player;
    int resets = 0, events = 0;
    CBasePlayer *GetBasePlayer() { return &player; }
    void ResetGestureSlot(int) { ++resets; }
    void RunGestureSlotAnimEventsToCompletion(GestureSlot_t *) { ++events; }
    void UpdateGestureLayer(CStudioHdr *, GestureSlot_t *);
};
'''
checks = r'''
int main() {
    CMultiPlayerAnimState state;
    CStudioHdr hdr;
    Layer layer;
    GestureSlot_t slot{&layer};
    state.UpdateGestureLayer(&hdr, &slot);
#if defined(TERROR) && !defined(CLIENT_DLL)
    // The engine has already advanced this cycle: leave it untouched.
    if (layer.cycle != .25f || layer.previous != .125f) return 1;
    layer.cycle = 1.f;
#elif defined(TERROR)
    if (layer.cycle < .3499f || layer.cycle > .3501f) return 2;
    layer.cycle = .99f;
#else
    if (layer.cycle < .4499f || layer.cycle > .4501f) return 3;
    layer.cycle = .99f;
#endif
    state.UpdateGestureLayer(&hdr, &slot);
    if (state.resets != 1) return 4;
    state.resets = 0;
    slot.m_bAutoKill = false;
    layer.cycle = 1.f;
    state.UpdateGestureLayer(&hdr, &slot);
    if (state.resets || layer.cycle != 1.f) return 5;
    return 0;
}
'''
with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parent, prefix='gesture_clock_') as folder:
    assert Path(folder).resolve().parent == Path(__file__).resolve().parent
    cpp = Path(folder) / 'gesture_clock.cpp'
    cpp.write_text(fixture + function + checks)
    environment = dict(os.environ, TMP=folder, TEMP=folder)
    for name, defines in [('terror_server', ['TERROR']), ('terror_client', ['TERROR', 'CLIENT_DLL']),
                          ('legacy_server', []), ('legacy_client', ['CLIENT_DLL'])]:
        exe = Path(folder) / (name + '.exe')
        subprocess.run(['clang++', '-std=c++14', *('-D' + d for d in defines), str(cpp), '-o', str(exe)], check=True, env=environment)
        subprocess.run([str(exe)], check=True)
        print(name + ': PASS')
