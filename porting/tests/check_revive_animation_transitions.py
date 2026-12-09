"""Exercise the production recovery state machine and stationary head yaw."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
anim = (ROOT / 'game/shared/terror/terrorplayeranimstate.cpp').read_text(encoding='utf-8')
server = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')


def function(text, signature):
    start = text.index(signature)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


assert 'ACT_TERROR_INCAP_TO_STAND' not in function(server, 'void CTerrorPlayer::OnRevived()')
assert 'desired != ACT_TERROR_INCAP_TO_STAND' in function(anim, 'void CTerrorPlayerAnimState::ComputeSequences(')

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using std::clamp;
#define MAX(a,b) ((a)>(b)?(a):(b))
enum Activity { ACT_INVALID=-1, ACT_DIESIMPLE=1, ACT_TERROR_INCAP_TO_STAND=2, ACT_IDLE=3 };
struct CTerrorPlayer {
    bool incap=false, alive=true, survivor=true, ledge=false, pinned=false, fall=false, collapseAvailable=true;
    bool classicCollapse=false, invalidCollapse=false;
    int sequence=9; float cycle=.3f;
    struct Handle { CTerrorPlayer *p=nullptr; CTerrorPlayer *Get(){return p;} } m_reviveOwner;
    bool IsSurvivor(){return survivor;} bool IsAlive(){return alive;} bool IsIncapacitated(){return incap;}
    bool IsHangingFromLedge(){return ledge;} bool IsFallingFromLedge(){return false;} bool IsDominatedBySpecialInfected(){return pinned;}
    bool HasSurvivorFallBody(){return fall;}
    int LookupSequence(const char *name){return collapseAvailable && !strcmp(name,classicCollapse?"Death":"Collapse_to_Incap")?10:-1;}
    CTerrorPlayer* GetModelPtr(){return this;}
    int SelectWeightedSequence(Activity a){return a==ACT_TERROR_INCAP_TO_STAND?11:10;}
    Activity GetSequenceActivity(int seq){return seq==10?ACT_DIESIMPLE:ACT_TERROR_INCAP_TO_STAND;}
    bool IsSequenceLooping(int){return false;} float SequenceDuration(int){return 1.4f;}
    int GetSequence(){return sequence;} void SetCycle(float f){cycle=f;} void ResetSequence(int s){sequence=s;}
};
using CBasePlayer=CTerrorPlayer;
using CStudioHdr=CTerrorPlayer;
static bool IsTerrorBodySequence(CTerrorPlayer* p,int sequence){return sequence>=0 && !p->invalidCollapse;}
struct CTerrorPlayerAnimState {
    CTerrorPlayer *player; bool m_bWasIncapacitated=false, m_bWasBeingRevived=false;
    int m_nIncapCollapseSequence=-1, m_nSpecificMainSequence=-1, starts=0;
    Activity m_eSpecificMainActivity=ACT_INVALID;
    bool m_bSpecificMainSequencePersistent=false; float m_flSpecificMainSequenceStartTime=-1;
    CTerrorPlayer* GetTerrorPlayer(){return player;}
    void StartSpecificMainSequence(Activity a,int seq,bool persistent){
        ++starts;m_eSpecificMainActivity=a;m_nSpecificMainSequence=seq;
        m_bSpecificMainSequencePersistent=persistent;m_flSpecificMainSequenceStartTime=1;
        player->sequence=seq;player->cycle=0;
    }
    void UpdateIncapacitatedSequence();
};
''' + function(anim, 'static int FindIncapCollapseSequence(') + '\n' + function(anim, 'void CTerrorPlayerAnimState::UpdateIncapacitatedSequence()') + '\n' + function(anim, 'static float TerrorStationaryHeadYaw(') + r'''
int main(){
    CTerrorPlayer victim,helper; CTerrorPlayerAnimState state{&victim};
    // Instant recovery between animation updates: never starts collapse or get-up.
    state.UpdateIncapacitatedSequence(); victim.incap=true; victim.incap=false;
    state.UpdateIncapacitatedSequence(); assert(state.starts==0);
    // Instant recovery from an already rendered collapse: release without resetting its cycle.
    victim.incap=true; state.UpdateIncapacitatedSequence(); assert(state.starts==1);
    victim.cycle=.45f; victim.incap=false; state.UpdateIncapacitatedSequence();
    assert(state.m_nSpecificMainSequence==-1 && victim.cycle==.45f && state.starts==1);
    // Assisted recovery uses one sequence and exits at its final phase.
    victim.incap=true; state.UpdateIncapacitatedSequence(); victim.m_reviveOwner.p=&helper;
    state.UpdateIncapacitatedSequence(); assert(state.m_eSpecificMainActivity==ACT_TERROR_INCAP_TO_STAND);
    int starts=state.starts; victim.cycle=.85f; state.UpdateIncapacitatedSequence(); assert(state.starts==starts);
    victim.incap=false; victim.m_reviveOwner.p=nullptr; state.UpdateIncapacitatedSequence();
    assert(state.m_nSpecificMainSequence==-1 && victim.cycle==.999f && state.starts==starts);
    // A genuine interrupted revive still returns to the downed transition.
    victim.incap=true; state.UpdateIncapacitatedSequence(); victim.m_reviveOwner.p=&helper;
    state.UpdateIncapacitatedSequence(); victim.m_reviveOwner.p=nullptr; state.UpdateIncapacitatedSequence();
    assert(state.m_eSpecificMainActivity==ACT_DIESIMPLE);
    // Captures and physical falls must not trigger an independent collapse.
    CTerrorPlayer captured; captured.incap=true;captured.pinned=true;
    CTerrorPlayerAnimState capturedState{&captured};capturedState.UpdateIncapacitatedSequence();assert(!capturedState.starts);
    CTerrorPlayer missing;missing.incap=true;missing.collapseAvailable=false;
    CTerrorPlayerAnimState missingState{&missing};missingState.UpdateIncapacitatedSequence();assert(!missingState.starts);
    CTerrorPlayer classic;classic.incap=true;classic.classicCollapse=true;
    CTerrorPlayerAnimState classicState{&classic};classicState.UpdateIncapacitatedSequence();
    assert(classicState.starts==1 && classic.sequence==10 && classic.cycle==0);
    classic.cycle=.35f;classicState.UpdateIncapacitatedSequence();assert(classicState.starts==1 && classic.cycle==.35f);
    CTerrorPlayer invalid;invalid.incap=true;invalid.classicCollapse=true;invalid.invalidCollapse=true;
    CTerrorPlayerAnimState invalidState{&invalid};invalidState.UpdateIncapacitatedSequence();assert(!invalidState.starts);
    // Cross +/-180 in both directions without snapping the neck to the other limit.
    for(float side : {1.f,-1.f}){
        float yaw=side*50; yaw=TerrorStationaryHeadYaw(side*179,yaw,-60,60,1.f/60);
        const float before=yaw; yaw=TerrorStationaryHeadYaw(-side*179,yaw,-60,60,1.f/60);
        assert(yaw*side>0 && fabsf(yaw-before)<10);
        yaw=TerrorStationaryHeadYaw(-side*90,yaw,-60,60,1.f/60);
        assert(yaw*side>0); // No one-frame reversal on leaving the rear region.
        for(int i=0;i<120;++i) yaw=TerrorStationaryHeadYaw(-side*90,yaw,-60,60,1.f/60);
        assert(fabsf(yaw+side*60)<.01f);
    }
    float samples[3];int n=0;
    for(int fps:{30,60,144}){
        float yaw=0;for(int i=0;i<fps/2;++i)yaw=TerrorStationaryHeadYaw(45,yaw,-60,60,1.f/fps);
        samples[n++]=yaw;
    }
    assert(fabsf(samples[0]-samples[1])<.01f && fabsf(samples[0]-samples[2])<.01f);
    assert(TerrorStationaryHeadYaw(50,10,-60,60,0)==10);
    puts("PASS: instant and assisted revive, cancellation, capture, yaw seam, 30/60/144 FPS, pause");
}
'''

setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='revive_anim_', dir=ROOT/'porting/tests') as temp:
    work = Path(temp)
    (work/'check.cpp').write_text(fixture, encoding='utf-8')
    command = work/'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
                       'cl /nologo /EHsc /std:c++17 check.cpp /Fe:check.exe\n'
                       'if errorlevel 1 exit /b 1\ncheck.exe\n', encoding='ascii')
    result = subprocess.run(['cmd.exe','/d','/c',str(command)], cwd=work, check=True)
