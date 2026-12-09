"""Verify mounted fall banks and execute the production falling-state transition."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT/'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
source = source.replace('\r\n', '\n')
start = source.index('static bool GetSurvivorFallCue(')
cue = source[start:source.index('\nextern ConVar survivor_limit;', start)]
respiration = source.split('void CTerrorPlayer::UpdateSurvivorRespiration()', 1)[1]
predicate = respiration[respiration.index('\tconst char *concept = NULL;'):respiration.index('\n\telse if ( attacker )')]
start = respiration.index('\tif ( ( state == 20 ) !=')
end = respiration.index('\n\tif ( state != m_nSurvivorReactionState )', start)
transition = respiration[start:end]
assert 'UpdateSurvivorRespiration();' in source.split('void CTerrorPlayer::OnFalling(', 1)[1].split('// ADRENALINE', 1)[0]
assert 'FindBestResponse( criteria, response, speech )' in source
assert 'EmitTrackedSound( sound, 5.0f )' not in source
voices = ('Gambler','Producer','Coach','Mechanic','NamVet','TeenGirl','Biker','Manager')
retail = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
for tree in (ROOT.parent/'game/left4dead3', ROOT/'runtime/left4dead3'):
    text = (tree/'scripts/game_sounds_player.txt').read_bytes().decode('latin1')
    for voice in voices:
        bank = re.search(r'"Player\.Fall\.'+voice+r'"\s*\{(.*?\n\})', text, re.S)[1]
        waves = re.findall(r'"wave"\s*"([^"]+)"', bank)
        assert len(waves) >= 3 and '"CHAN_VOICE"' in bank
        for wave in waves:
            assert any((folder/'sound'/wave).is_file() for folder in retail.iterdir() if folder.is_dir()), wave

fixture = r'''
#include <cassert>
#include <cstdio>
#define MAX_PATH 260
#define Q_snprintf std::snprintf
enum { FL_ONGROUND=1, MOVETYPE_NOCLIP=8, WL_Waist=2 };
const char *GetSurvivorVoiceName(int) {return "Coach";}
''' + cue + r'''
struct CTerrorPlayer {
    int flags=0, water=0, movement=0, m_nSurvivorReactionState=0, emitted=0, stopped=0;
    bool ladder=false, ledge=false, fromLedge=false, dominated=false;
    struct Velocity {float z=-700;} velocity;
    int GetFlags(){return flags;} int GetMoveType(){return movement;}
    int GetWaterLevel(){return water;} bool IsOnLadder(){return ladder;}
    bool IsHangingFromLedge(){return ledge;} bool IsFallingFromLedge(){return fromLedge;}
    CTerrorPlayer *GetSpecialInfectedDominatingMe(){return dominated?this:nullptr;}
    Velocity GetAbsVelocity(){return velocity;} int GetSurvivorCharacter(){return 2;}
    void EmitTrackedSound(const char *){++emitted;} void StopTrackedSound(const char *){++stopped;}
    void Step(){
''' + predicate + transition + r'''
        m_nSurvivorReactionState=state;
    }
};
int main(){
    CTerrorPlayer player;
    for(int i=0;i<20;++i)player.Step();
    assert(player.emitted==1 && player.stopped==0);
    player.flags=FL_ONGROUND;player.Step();player.Step();
    assert(player.emitted==1 && player.stopped==1);
    player.flags=0;player.Step();assert(player.emitted==2);
    player.ledge=true;player.Step();assert(player.stopped==2);
    CTerrorPlayer blocked;blocked.movement=MOVETYPE_NOCLIP;blocked.Step();assert(blocked.emitted==0);
    blocked.movement=0;blocked.water=WL_Waist;blocked.Step();assert(blocked.emitted==0);
    blocked.water=0;blocked.ladder=true;blocked.Step();assert(blocked.emitted==0);
    blocked.ladder=false;blocked.dominated=true;blocked.Step();assert(blocked.emitted==0);
    blocked.dominated=false;blocked.velocity.z=-1;blocked.fromLedge=true;blocked.Step();assert(blocked.emitted==1);
    std::puts("PASS: production fall transition starts once, stops once, excludes noclip/water/ladder/pins; all 8 banks have verified stock recordings.");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='fall_audio_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'fall.cpp').write_text(fixture, encoding='utf-8')
    command = work/'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc fall.cpp /Fe:fall.exe\nif errorlevel 1 exit /b 1\nfall.exe\n')
    result = subprocess.run(['cmd.exe','/d','/c',str(command)], cwd=work, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
