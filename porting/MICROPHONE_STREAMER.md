# Microphone selection and Streamer Mode

Audio includes a native DropDownMenu backed by a FlyoutMenu in audio.res and
dropdownmicrophonedevice.res. Audio cpp enumerates Windows DirectSound capture
devices on opening, builds FlyoutMenuButton entries and preserves selection by
GUID. The selector uses DropDownButton and their normal scheme fonts. Keyboard
and controller navigation are provided, with columns after eight entries.
Devices refresh whenever the list opens. GUIDs, rather than
transient enumeration indices, persist in `voice_input_device` (archive).
Changing that variable reinitializes voice capture. An unavailable explicit
device falls back to the Windows default; the saved GUID is retained for when
the device reconnects. Selecting through Audio disables Steam capture, since
Steam capture does not expose the engine's DirectSound device selector.
Other platforms keep their existing recording backend/default selection.

While Audio is visible, enumeration also runs once per real-time second, even
when gameplay is paused. GUID/name comparisons ignore enumeration order and
preserve the last snapshot on transient enumeration failures. Actual changes
rebuild the open or closed flyout, retaining the highlighted device when it
still exists and never overwriting the selected GUID. Capture is reopened on
topology changes; an active microphone test resumes afterward. Starting a new
test always reopens the selected endpoint before entering voice tweak mode, so
the playback and meter use that microphone. Refresh is synchronous through the
internal, non-archived `voice_input_device_refresh` pulse.

Advanced Multiplayer includes `streamer_mode 0/1`, archived, default 0.
Activation clears existing visible console output. The engine filters normal
and colored console presentation; messages identified as sensitive skip the
debug-log/redirect path. The console panel also filters local command echo in
Terror builds. Redaction replaces the entire message with a fixed placeholder.
Command execution and settings are unchanged.

Recognized patterns include Windows absolute paths and UNC shares, common
Unix home directories, IPv4/IPv6-like endpoints, long numeric IDs, Steam/XUID
markers and password/token/authentication/secret markers. Matching is
deliberately conservative and may hide innocent diagnostics. This is a console
presentation feature, not a guarantee that every possible secret is detected.
It does not sanitize pre-existing log files, text currently being typed into
the console, unrelated UI overlays or external applications.

Validation: changed resource syntax, English/Spanish/Latam token coverage,
capture fallback and filter call-site checks. No compilation or physical
microphone test has been performed. Engine, game client and the Terror VGUI
library must include the changes for the complete behavior.

Microphone UI labels, default entry, hint and unavailable-device notice are
translated in all 29 shipped language variants, including tu_ catalogs, in both
resource trees (116 files, UTF-16 BOM). Manufacturer device names stay as reported
by Windows. No compilation or physical-device UI test has been performed.
