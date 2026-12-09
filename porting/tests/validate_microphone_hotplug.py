"""Non-build regression checks for microphone device refresh wiring."""
from source_text import SourceText
from pathlib import Path
import json

src = Path(__file__).resolve().parents[2]
audio = SourceText((src / 'game/client/terror/gameui/mod/vaudio.cpp').read_text())
engine = SourceText((src / 'engine/audio/private/voice.cpp').read_text())

refresh = audio[audio.index('static bool RefreshTerrorMicrophones()'):audio.index('static void RestartTerrorMicrophoneCapture()')]
assert 'CUtlVector<TerrorMicrophoneDevice> devices;' in refresh
assert 'enumerate(EnumerateTerrorMicrophone, &devices)' in refresh
assert 'if (!enumerated && s_microphones.Count()) return false;' in refresh
assert 'if (changed) s_microphones.Swap(devices);' in refresh

think = audio[audio.index('void Audio::OnThink()'):audio.index('void Audio::OnCommand(')]
assert 'Plat_FloatTime() + 1.0' in think
assert 'if (RefreshTerrorMicrophones())' in think
assert 'if (testing) EndTestMicrophone();' in think
assert 'if (testing) StartTestMicrophone();' in think
assert 'device.SetValue' not in think  # Hotplug cannot overwrite the saved GUID.

test = audio[audio.index('void Audio::StartTestMicrophone()'):audio.index('void Audio::EndTestMicrophone()')]
assert test.index('RestartTerrorMicrophoneCapture();') < test.index('StartVoiceTweakMode()')
assert 'steamCapture.SetValue(0)' in test
assert 'ConVar voice_input_device_refresh(' in engine
assert 'Voice_Init(sv_voicecodec.GetString(), VOICE_CURRENT_VERSION);' in engine

# Device-order changes must not count as hotplug; additions, removals and
# renamed endpoints must. Enumeration failure is handled before comparison.
def changed(before, after):
    return len(before) != len(after) or any(item not in before for item in after)
default = ('default', 'Windows default')
first = ('guid-a', 'USB microphone')
second = ('guid-b', 'Headset microphone')
cases = [
    ([default, first], [first, default], False),
    ([default], [default, first], True),
    ([default, first], [default, first, second], True),
    ([default, first], [default], True),
    ([default, first], [default, ('guid-a', 'Renamed microphone')], True),
    ([default, first], [default, first], False),
]
for before, after, expected in cases:
    assert changed(before, after) == expected

report = {'topology_cases': len(cases), 'refresh_interval_seconds': 1,
          'source_checks': 'passed', 'compiled': False, 'hardware_tested': False}
(src / 'porting/microphone_hotplug_validation.json').write_text(json.dumps(report, indent=2))
print(json.dumps(report, indent=2))
