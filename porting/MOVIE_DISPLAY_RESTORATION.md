# World movies and startup intros — 2026-11-02

Terror world panels use CFFmpegVideoMaterial instead of the unavailable IBik
interface. scripts/vgui_screens.txt now registers movie_display_screen; its
absence was an independent blocker. The original CSGO panel implementation
remains under the non-TERROR branch.

Movie groups share a reference-counted decoder and one audio queue. Disabling
all screens or pausing pauses playback without seeking. Master takeover resets
the group; SetMovie replaces the owner's decoder. Slaves retain independent
dimensions and UV rectangles. Failed filenames can be changed and retried.

Added mapper keys: mute, volume (0–10), noscanline, custom_uv, u_min, u_max,
v_min, v_max. Existing forceprecache now also opens the client decoder before
Enable. Initialization preserves map UVs. Display text is networked and drawn.
An optional movie_display.fgd is deployed beside the game's base FGD.

On Windows, FFmpeg audio is downmixed to stereo 48 kHz PCM with short waveOut
queues. One group uses the largest gain of its enabled screens: quadratic
distance attenuation, silence beyond 1024 units, and 0.2 gain through solid
brushes. Per-screen mute/volume and user volume apply. This is a deliberate
local attenuation policy, not HRTF positioning or full engine audio routing.
Non-Windows audio is currently unavailable; video still uses FFmpeg.

World movie texture materials have IGNOREZ and NOFOG disabled. The existing
DrawPanelIn3DSpace depth test is retained. Visual fog, edge occlusion, scanlines,
group takeover and long-running audio synchronization still need map testing.

Startup movies enter FFmpeg from CGame::PlayVideoAndWait on Windows Terror
builds. Playlist: Valve, then L4D2. Letterboxing, PCM audio, input pumping,
debounced Escape/Space/Enter skipping and normal startup skip flags remain.
Retail BIK files are copied from the installed L4D2 content, not committed.

Validation: isolated Release x64 compilation of changed engine/client/server
translation units; native FFmpeg probe decodes RGBA video and stereo PCM from
both installed BIK files and verifies seeking to the start. The source/resource
contract test checks matching send/receive schemas, mapper keys and resources.
These checks do not establish runtime parity. No DLL link/deployment or game
launch has been validated for this change; playable binaries remain unchanged.

## Other FFmpeg containers

Movie filenames are no longer restricted to BIK. For example, use
`moviefilename = media/clip.mp4` or `SetMovie media/clip.webm`. Loose local files
are probed by contents and require an available video decoder. The service
advertises suffixes exposed by the loaded demuxers, with a BIK alias because
that probe-only demuxer does not advertise extensions. Container suffixes do
not guarantee that every possible codec inside them is available.

Production receive/drain logic has been tested against MP4/H.264, WebM/VP9,
MKV/H.264 and BIK, including delayed output, true end-of-stream and loops.
AAC and Opus were also decoded/downmixed in the native codec probe. Tests use
short synthetic clips and the retail Valve movie; variable-rate scheduling,
long-duration sync and final in-game presentation remain unverified.
