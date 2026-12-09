# Proximity voice

Advanced game settings: **Chat de proximidad**, normal voice by default. Uses
`game/advanced/proximity_voice`, synchronized through existing host-only lobby
settings and applied by the map launch path.

- `sv_voice_proximity 0`: normal voice policy.
- `sv_voice_proximity 1`: living teammates use proximity; dead speakers muted.
- `sv_voice_proximity 2`: living teammates use proximity; dead teammates can
  speak to the living or dead with non-positional echo.
- `sv_voice_proximity_range 1500`: transmission radius in world units,
  clamped to 64–10000. This is a transmission cutoff; native SNDLVL_TALKING
  supplies audible distance attenuation, which can become quiet sooner.

These are new project variables following Source naming conventions. They are
replicated and available without cheats. Disabled mode retains original voice
rules. Enabled mode retains normal listening policy and mute processing, adds
same-team routing, and marks living voice as proximity audio.
Incapacitated/pinned players are alive and can still call for help. Dead speech
requires mode 2; it retains recipient mute/block handling. Living-to-dead voice
is currently blocked in both proximity modes.

The existing engine voice sound path follows the speaker entity and uses the
native positional talking sound level. Terror engine changes prevent positional
voice from automatically ducking environmental sound. Ordinary non-positional
voice retains ducking, including simultaneous radio channels.

Rain masking results from the existing environmental mix, not a fabricated
weather detector. No additional wall-raycast filtering or custom rain DSP was
added. Text chat and character vocalizations are unchanged.

Validation: advanced resources parse, all referenced localization keys resolve,
17 options across three pages. A policy decision table covers disabled mode,
same/opposing teams, living/dead separation and range boundaries. No compilation
or in-game microphone test was performed. Spatial voice/ambient mixing requires
the updated Terror engine as well as the updated game modules.

## Microphone mouth animation and dead echo

- `survivor_voice_mouth 0/1`: survivor jaw follows decoded microphone RMS.
- `sv_voice_dead_echo_delay 0.18`: delay in seconds, bounded to 0.05–0.5.
- `sv_voice_dead_echo_gain 0.3`: wet/feedback strength, bounded to 0–0.6.

Microphone animation has a noise gate, 35 ms attack, 90 ms release and a
150 ms missing-packet timeout. Audio threads publish amplitude atomically;
entity access runs on the main thread. A Terror-only hook blends the jaw after
scene tracks and before flex rules/delayed weights/cache, without persisting
overrides in networked facial weights. Supported control aliases are jaw_drop,
jawDrop and mouth_open. Unsupported models retain their normal expressions.

The official GoldSrc SDK renderer scales a mouthopen value into a bone
controller; it does not recognize words:
https://github.com/ValveSoftware/halflife/blob/master/cl_dll/StudioModelRenderer.cpp
This implementation uses that audio-driven principle with Source flexes.
Exact word recognition and phoneme/viseme inference are NOT implemented.
No speech is sent to an external service or stored by this feature.

Echo uses a separate bounded PCM ring for each voice channel, resets on channel
assignment, and calculates delay using playback sample rate. A two-second tail
allows repetitions after speech. Mouth amplitude is sampled before echo.
Changing positional state on an active channel closes/reassigns it to prevent
stale positioning after death/respawn. Runtime changes during speech can briefly
interrupt voice while the channel is reassigned.

`porting/tests/validate_voice_system.py` covers envelope rates, impulse echo
decay at six sample rates, source policy guards and thread-boundary placement.
It does not substitute for a C++ build or microphone/model tests in-game.
