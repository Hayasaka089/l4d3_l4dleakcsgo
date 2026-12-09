"""Exercise the actual posture selector and shoulder smoothing with small fixtures."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
anim = (root / 'game/shared/terror/terrorplayeranimstate.cpp').read_text(encoding='utf-8')
start = anim.index('static bool IsCrouchingForAnimation(')
posture = anim[start:anim.index('\n// ===', start)]
client = (root / 'game/client/terror/ClientTerrorPlayer.cpp').read_text(encoding='utf-8')
start = client.index('\tif ( shoulderCamera && !IsIncapacitated()')
smooth = client[start:client.index('\t// Prediction restores', start)]
defs = (root / 'game/shared/shareddefs.h').read_text(encoding='latin1')
start = defs.index('#if defined( TERROR )\n\t#define TIME_TO_DUCK_MSECS')
timing = defs[start:defs.index('inline float FractionDucked', start)]
fixture = r'''
#include <math.h>
#define MAX(a,b) ((a) > (b) ? (a) : (b))
enum { IN_DUCK = 4, FL_DUCKING = 2 };
struct CBasePlayer {
    struct { bool m_bDucking = false; } m_Local;
    int m_nButtons = 0, flags = 0;
    bool grounded = true;
    bool GetGroundEntity() { return grounded; }
    int GetFlags() { return flags; }
};
struct QAngle { float x=0,y=0,z=0; };
float AngleNormalize(float a) {
    while (a > 180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}
struct Globals { float frametime = 0.f; } globals;
Globals *gpGlobals = &globals;
struct Player {
    bool m_bShoulderAnimationAimValid = false;
    bool constrained = false;
    QAngle m_angShoulderAnimationAim;
    bool IsIncapacitated() { return constrained; }
    bool IsHangingFromLedge() { return false; }
    bool IsDominatedBySpecialInfected() { return false; }
    bool ShouldForceThirdPerson() { return false; }
    QAngle Update(bool shoulderCamera, QAngle animationEyeAngles) {
'''
checks = r'''
int main() {
#ifdef TERROR
    static_assert(TIME_TO_DUCK_MSECS == 400, "Terror crouch timing");
    static_assert(TIME_TO_UNDUCK_MSECS == 300, "Terror stand timing");
#else
    static_assert(TIME_TO_DUCK_MSECS == 200, "CS timing preserved");
    static_assert(TIME_TO_UNDUCK_MSECS == 200, "CS timing preserved");
#endif
    CBasePlayer p;
    if (IsCrouchingForAnimation(&p)) return 1;
    p.m_Local.m_bDucking = true; p.m_nButtons = IN_DUCK;
    if (!IsCrouchingForAnimation(&p)) return 2; // duck starts before hull flag
    p.flags = FL_DUCKING; p.m_nButtons = 0;
    if (IsCrouchingForAnimation(&p)) return 3; // stand starts before hull flag
    p.m_Local.m_bDucking = false;
    if (!IsCrouchingForAnimation(&p)) return 4; // blocked under low ceiling
    p.grounded = false; p.m_Local.m_bDucking = true;
    if (!IsCrouchingForAnimation(&p)) return 5; // airborne hull still wins
    const int frameRates[] = {30, 60, 144};
    for (int fps : frameRates) {
        Player player;
        QAngle target;
        player.Update(true, target);
        target.y = 90.f; target.x = 45.f;
        globals.frametime = 1.f/fps;
        QAngle result;
        for (int i=0;i<fps/2;++i) result=player.Update(true,target);
        if (fabsf(result.y - 90.f*(1.f-expf(-6.f))) > .001f) return 6;
        if (fabsf(result.x - result.y*.5f) > .001f) return 7;
        target.y = 179.f; player.Update(false,target); player.Update(true,target);
        target.y = -179.f; result=player.Update(true,target);
        if (fabsf(result.y) < 179.f) return 8; // shortest path at +/-180
        player.constrained=true;
        player.Update(true,target);
        if (player.m_bShoulderAnimationAimValid) return 9;
    }
    return 0;
}
'''
with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parent, prefix='posture_test_') as folder:
    assert Path(folder).resolve().parent == Path(__file__).resolve().parent
    cpp = Path(folder) / 'posture.cpp'
    cpp.write_text(timing + fixture + smooth +
                   'return animationEyeAngles;\n}\n};\n' + posture + checks)
    environment = dict(os.environ, TMP=folder, TEMP=folder)
    for name, defines in [('terror', ['TERROR', 'CSTRIKE15']), ('cs', ['CSTRIKE15'])]:
        exe = Path(folder) / (name + '.exe')
        subprocess.run(['clang++', '-std=c++14', *('-D'+d for d in defines), str(cpp), '-o', str(exe)],
                       check=True, env=environment)
        subprocess.run([str(exe)], check=True)
        print(name + ': posture timing, transition/ceiling/air, shoulder 30/60/144 FPS, angle wrap and reset PASS')
