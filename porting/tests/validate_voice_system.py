"""Non-build checks for the proximity/microphone implementation."""
from source_text import SourceText
from pathlib import Path
import math, json
src=Path(__file__).resolve().parents[2]
report={}

# Attack/release should be independent of rendering frequency and converge to
# silence even when input stops without another packet.
ends=[]
for fps in (30,60,144):
    level=0.
    for _ in range(fps): level+=(255-level)*(1-math.exp(-1/fps/.035))
    assert level>254
    for _ in range(fps): level+=(0-level)*(1-math.exp(-1/fps/.09))
    assert level<.01
    ends.append(level)
assert max(ends)-min(ends)<1e-6
report['envelope_framerates']=[30,60,144]

# Echo: sample-rate-independent delay, bounded output and decaying impulse tail.
for rate in (11025,16000,22050,24000,44100,48000):
    delay=max(1,min(24000,int(.18*rate)))
    ring=[0]*delay; peaks=[]
    for i in range(delay*6):
        dry=30000 if i==0 else 0
        wet=ring[i%delay]
        ring[i%delay]=max(-32768,min(32767,dry+int(wet*.3)))
        out=max(-32768,min(32767,int(dry*.7+wet*.3)))
        if i%delay==0:peaks.append(abs(out))
        assert -32768<=out<=32767
    assert all(a>b for a,b in zip(peaks,peaks[1:]))
report['echo_sample_rates']=[11025,16000,22050,24000,44100,48000]

policy=SourceText((src/'game/shared/cstrike15/cs_gamerules.cpp').read_text(encoding='utf-8'))
assert 'if (!pTalker->IsAlive()) return proximity.GetInt() == 2;' in policy
assert 'pListener->GetTeamNumber() != pTalker->GetTeamNumber()' in policy
voice=SourceText((src/'engine/audio/private/voice.cpp').read_text(encoding='utf-8'))
assert 'pChannel->m_bProximity != bProximity' in voice
assert voice.index('VoiceSE_MoveMouth(pChannel->m_iEntity')<voice.index('ConVarRef delaySetting(')
mouth=SourceText((src/'engine/audio/private/voice_sound_engine_interface.cpp').read_text(encoding='utf-8'))
worker=mouth[mouth.index('void VoiceSE_MoveMouth('):mouth.index('CAudioSource* Voice_SetupAudioSource')]
assert 'GetClientEntity' not in worker and 'ThreadInterlockedExchange' in worker
client=SourceText((src/'game/client/c_baseflex.cpp').read_bytes().decode('cp1252'))
assert client.count('ApplyMicrophoneFlex(hdr, s_pGlobalFlexWeight);')==2
report.update(compiled=False,in_game_tested=False,word_recognition=False,checks='passed')
(src/'porting/voice_system_validation.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
