"""Read-only shot telemetry and authored speech fallback checks. No build/VM/game."""
from pathlib import Path
import re
import struct
ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/left4dead2")
def read(file):
    return (ROOT / file).read_bytes().decode("latin1").replace("\r\n", "\n")
shared = read("game/shared/cstrike15/cs_player_shared.cpp")
assert '#ifndef TERROR\n\t// [menglish] Increment the shots fired for this player' in shared
telemetry = shared.split('#ifndef TERROR\n\t// [menglish]',1)[1].split('#endif',1)[0]
assert "CCS_GameStats.Event_ShotFired" in telemetry
assert "CheckForWeaponFiredAchievement" in telemetry
assert "#ifndef TERROR\n\tif ( iPenetrationKills >= 2 )" in shared
# Confirm why the old call is invalid for script-only weapons.
stats = read("game/server/cstrike15/cs_gamestats.cpp")
assert "GetEconItemView()->GetItemIndex()" in stats
scene = read("game/client/c_sceneentity.cpp").split("CChoreoScene *C_SceneEntity::LoadScene(",1)[1].split("void C_SceneEntity::LoadSceneFromFile",1)[0]
assert scene.count("return loadAuthoredScene();") == 2
assert "if ( !pScene )\n\t\tpScene = loadAuthoredScene();" in scene
assert 'ReadFile( loadfile, "GAME", source )' in scene
assert "source.PutChar( 0 )" in scene and "pBuffer[bufsize] = 0" in scene
assert "ChoreoLoadScene( loadfile, this," in scene
wave = read("engine/audio/private/snd_wave_source.cpp")
fallback = wave.split("CSentence *CAudioSourceWave::LoadMountedWaveSentence(",1)[1].split("CSentence *CAudioSourceWave::GetSentence",1)[0]
assert 'Open( path, "rb", "GAME" )' in fallback
assert "position + 8 + (uint64)chunk[1] > end" in fallback
assert "chunk[1] <= 1024 * 1024" in fallback
assert "position += 8 + (uint64)chunk[1] + ( chunk[1] & 1 )" in fallback
assert "InitFromDataChunk" in fallback and "MakeRuntimeOnly" in fallback
assert "chunk[0] == WAVE_VALVEDATA" in fallback
get_sentence = wave.split("CSentence *CAudioSourceWave::GetSentence",1)[1].split("const char *CAudioSourceWave::GetName",1)[0]
assert "m_bTriedMountedSentence || !m_pSfx" in fallback
assert fallback.index("m_bTriedMountedSentence = true;") < fallback.index("Open( path")
assert "m_pTempSentence->GetRuntimePhonemeCount() == 0" in get_sentence
assert "sentence->GetRuntimePhonemeCount() == 0" in get_sentence
assert get_sentence.count("LoadMountedWaveSentence( true )") == 2
assert "!requirePhonemes || sentence->GetRuntimePhonemeCount() > 0" in fallback
flex = read("game/client/c_baseflex.cpp")
on_new_model = flex.split("CStudioHdr *C_BaseFlex::OnNewModel()", 1)[1].split("// init to invalid setting", 1)[0]
assert "InitPhonemeMappings();" in on_new_model
assert get_sentence.index("m_pTempSentence &&") < get_sentence.index("m_bNoSentence == true")
# Actual c5m1 voice, not a synthetic approximation: read its original VDAT.
files = list((RETAIL / "sound/player/survivor/voice/gambler").glob("worldc5m1b*.wav"))
assert files
phonemes = 0
for file in files:
    data = file.read_bytes()
    assert data[:4] == b"RIFF" and data[8:12] == b"WAVE"
    pos = 12
    chunks = []
    while pos + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, pos)
        assert pos + 8 + size <= len(data)
        if tag == b"VDAT":
            text = data[pos+8:pos+8+size].decode("latin1")
            assert text.startswith("VERSION 1.0")
            phonemes += len(re.findall(r"^\d+ \S+ [0-9.]+ [0-9.]+",text,re.M))
            chunks.append(tag)
        pos += 8 + size + (size & 1)
    assert b"VDAT" in chunks
assert phonemes > 0
print(f"PASS: Terror shot path excludes econ statistics/CS firing achievements; all client scene failure paths recover authored VCD; bounded once-per-source VDAT recovery; {len(files)} original c5m1 WAVs with {phonemes} phoneme tags. Runtime unverified.")
