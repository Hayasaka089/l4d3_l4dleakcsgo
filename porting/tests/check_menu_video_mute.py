"""Compile the actual menu music gain and nested video lifetime methods."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
panel = (root / 'game/client/terror/gameui/mod/basemodpanel.cpp').read_text(encoding='utf-8-sig')
engine = (root / 'engine/audio/private/snd_dma.cpp').read_text(encoding='utf-8-sig')

def extract(name):
    start = panel.index(name)
    brace = panel.index('{', start)
    depth = 1
    for i in range(brace+1, len(panel)):
        depth += (panel[i] == '{') - (panel[i] == '}')
        if not depth:
            return panel[start:i+1]
    raise AssertionError(name)

assert 'ch->sfx->m_bIsMusic && V_stristr( nameBuf, "mainmenu" )' in engine
assert 'gain = gain * snd_menumusic_volume.GetFloat();' in engine
assert 'gain = gain * snd_musicvolume.GetFloat();' in engine
start = extract('bool CBaseModPanel::StartBackgroundMusic(')
assert 'MenuMusicChannelGain(' in start and 'm_nVideoPlaybackCount' in start
assert 'snd_musicvolume' not in start
assert 'EmitAmbientSound( pSample, m_flAppliedBackgroundMusicVolume, pitch )' in start
assert 'V_stristr( pSample, "mainmenu" )' in start
assert 'ApplyBackgroundMusicVolume();' in extract('void CBaseModPanel::RunFrame(')
stub = r'''
#include <cassert>
#include <cmath>
#include <cstring>
float menuVolume=0.5f; bool valid=true;
struct ConVarRef { ConVarRef(const char*n,bool){assert(!strcmp(n,"snd_menumusic_volume"));} bool IsValid(){return valid;} float GetFloat(){return menuVolume;} };
float clamp(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
struct EngineSound {int calls=0;float gain=-1;void SetVolumeByGuid(int guid,float v){assert(guid==7);++calls;gain=v;}} sound;
EngineSound* enginesound=&sound;
#define BACKGROUND_MUSIC_DUCK 0.15f
struct CBaseModPanel {
 bool playing=true,m_bBackgroundMusicNativeMenuGain=false;
 int m_nBackgroundMusicGUID=7,m_nVideoPlaybackCount=0;
 float m_flBackgroundMusicTrackVolume=0.8f,m_flBackgroundMusicVolume=1,m_flAppliedBackgroundMusicVolume=-1;
 bool IsBackgroundMusicPlaying(){return playing;}
 void ApplyBackgroundMusicVolume();void BeginVideoPlayback();void EndVideoPlayback();void UpdateBackgroundMusicVolume(float);
};
'''
cases = r'''
void equal(float a,float b){assert(std::fabs(a-b)<0.0001f);}
int main(){
 CBaseModPanel p;p.ApplyBackgroundMusicVolume();equal(sound.gain,.4f);int calls=sound.calls;p.ApplyBackgroundMusicVolume();assert(sound.calls==calls);
 p.BeginVideoPlayback();equal(sound.gain,0);p.BeginVideoPlayback();assert(p.m_nVideoPlaybackCount==2);p.EndVideoPlayback();equal(sound.gain,0);
 menuVolume=.25f;p.UpdateBackgroundMusicVolume(.5f);equal(sound.gain,0);p.EndVideoPlayback();equal(sound.gain,.015f);p.EndVideoPlayback();assert(p.m_nVideoPlaybackCount==0);
 p.UpdateBackgroundMusicVolume(1);equal(sound.gain,.03f);menuVolume=.5f;p.ApplyBackgroundMusicVolume();equal(sound.gain,.06f);
 p.m_bBackgroundMusicNativeMenuGain=true;p.ApplyBackgroundMusicVolume();equal(sound.gain,.12f); // engine applies menu gain itself
 p.playing=false;calls=sound.calls;p.BeginVideoPlayback();assert(sound.calls==calls);equal(MenuMusicChannelGain(false,1,1,p.m_nVideoPlaybackCount),0);p.EndVideoPlayback();assert(sound.calls==calls);
 valid=false;equal(MenuMusicChannelGain(false,1,1,0),1);equal(MenuMusicChannelGain(false,2,2,0),1);assert(menuVolume==.5f);
}
'''
names = ['static float MenuMusicChannelGain(', 'void CBaseModPanel::ApplyBackgroundMusicVolume(', 'void CBaseModPanel::BeginVideoPlayback(', 'void CBaseModPanel::EndVideoPlayback(', 'void CBaseModPanel::UpdateBackgroundMusicVolume(']
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'fixture.cpp'
    path.write_text(stub + '\n'.join(map(extract, names)) + cases)
    exe = Path(temp) / 'fixture.exe'
    compiler = shutil.which('cl')
    if compiler:
        cmd = [compiler, '/nologo', '/EHsc', str(path), '/Fe:' + str(exe)]
    else:
        compiler = shutil.which('g++') or shutil.which('clang++')
        assert compiler, 'C++ compiler unavailable'
        cmd = [compiler, '-std=c++17', str(path), '-o', str(exe)]
        if 'clang' in Path(compiler).name.lower():
            cmd += ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH']
    subprocess.run(cmd, cwd=temp, check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: actual per-GUID gain, nested video mute, live preference/fade restoration and native menu gain exclusion')
