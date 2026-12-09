"""Check the real mounted sentence cancellation sound and its producer."""
from pathlib import Path
import re
import sys
import wave

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / "game/left4dead3"
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import read_pack, LAYERS

source = (ROOT / "game/server/baseflex.h").read_bytes().decode("latin1")
stop = source.split("SentenceStop( void )", 1)[1].split("virtual float", 1)[0]
assert re.search(r'#ifdef TERROR\s*(?://[^\n]*\n\s*)?EmitSound\( "AI_BaseNPC\.SentenceStop" \);', stop)
assert re.search(r'#else\s*EmitSound\( "Default\.Null" \);', stop)
assert 'PrecacheScriptSound( "AI_BaseNPC.SentenceStop" )' in (
    ROOT / "game/server/ai_basenpc.cpp").read_bytes().decode("latin1")

manifest = (GAME / "scripts/game_sounds_manifest.txt").read_text()
assert re.search(r'"precache_file"\s+"scripts/game_sounds_terror.txt"', manifest)

def definition(payload):
    match = re.search(rb'"AI_BaseNPC\.SentenceStop"\s*\{([^{}]+)\}', payload)
    if match is None:
        return None
    return dict(re.findall(rb'"([^"]+)"\s+"([^"]+)"', match[1]))

local = definition((GAME / "scripts/game_sounds_terror.txt").read_bytes())
assert local is not None
assert local[b"channel"] == b"CHAN_VOICE"
assert local[b"wave"] == b"common/null.wav"

steam = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
retail = None
for layer in LAYERS:
    files = read_pack(steam / layer / "pak01_dir.vpk",
                      lambda k: k == "scripts/game_sounds_terror.txt")
    for payload in files.values():
        retail = definition(payload) or retail
assert retail == local, (retail, local)

with wave.open(str(steam / "left4dead2/sound/common/null.wav"), "rb") as sample:
    assert sample.getsampwidth() == 1
    assert sample.getnframes() > 0
    assert set(sample.readframes(sample.getnframes())) <= {127, 128, 129}

print("PASS: SentenceStop uses the existing retail voice-channel cancellation sound")
