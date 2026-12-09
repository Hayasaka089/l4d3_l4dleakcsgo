# Current priority: entire soundtrack and dynamic music

User explicitly reprioritized music before remaining output/entity preservation
and queued melee/Smoker/shove work. No compilation, deployment or game launch.
The original goal remains active; music is not considered complete from static
catalog coverage or a single repaired mode.

## Current evidence

- Local manifest audit:507 music events,47 authored tracks; six music catalogs
  covering base, DLC1/2/3, Waterfront and Lighthouse. See
  logs/music_catalog_audit.json. Duplicate keys/entries are retained by the
  auditor. VPK wave availability and mounted overrides are not verified.
- One unresolved local autoqueue:Event.ScavengeOvertimeEnd -> Event.Zombat.
  Do not invent a replacement without original caller/catalog evidence.
- No unresolved MusicTagTrack names in the local catalogs. This does not
  establish correct tagged scheduling, playback, listener routing or fades.
- Recovered Scavenge clock/intensity path, cue table and native dispatch order.
  Code sends music first, then the integer Hammer notification. Source tests
  inspect corresponding original binary data/instructions.
- Native connection state2 is PlayerDisconnected: export FUN_0046e890 sets
  this after game_playerleave. Current CBasePlayer::IsConnected excludes this
  same state and includes PlayerDisconnecting. Scavenge visits connected
  players without an alive/team/bot filter.
- Music::OnScavengeLevelChange (ELF0x8e4900/export FUN_008f4900) plays
  Event.ScavengeLevel_01..10. Native vtable0xceddc8 slot0x14c and cue table
  0xcedf1c confirmed. music_dynamic_scavenge_beat defaults1 with CHEAT0x4000
  (earlier notes calling its flags0 were incorrect; original constructor
  bytes0x3af38d prove0x4000). music_manager defaults1/CHEAT, constructor
  0x37438d. Both source registrations now match.
- Native common playback gate checks music_manager and excludes team4;
  getter export FUN_00609960 reads0x24c, whose descriptor is m_iTeamNum.
  Source special Scavenge transport avoids the survivor-only music_controller
  ownership restriction so infected/spectators receive their cues too.
- Client engagement previously muted every non-survivor stream, including
  delivered Scavenge music. scavengeLevel now remains globally engaged.
  This is not a complete restoration of spectator music ownership.

## Required next work before claiming the soundtrack restored

1. Compare the original track scheduler: tagged queues, self-tag masters,
   first cue, master replacement/disappearance, divided markers, absolute
   markers, delay intervals, loop clocks, pending queue cancellation,
   PLAY_TO_END, PLAY_SPLIT and automatic continuations. Inspect actual
   original function paths rather than only finding matching names.
2. Restore main/observed music ownership and verify all teams, death,
   incapacitation, rescue/defib, map transition, round restart, joining and
   splitscreen. Current client uses local player state and current server
   creates personal music_controller only for survivors.
3. Compare dynamic combat triggers and envelope decay, choir/intensity
   layers, mob start/stop thresholds, special-infected alerts, Tank/Witch,
   bride, concert/map overrides, proximity, damage and transitions.
4. Compare intro/checkpoint/saferoom/atmosphere, campaign postfix and cast
   variants, finale/rescue/escape/credits/loss and cleanup. Retain authored
   original tracks and sound control prefixes; verify resolved wave duration,
   random wave selection, loop markers, attenuation and duck/block/stop lists.
5. Connect and validate remaining Scavenge round/halftime/end/overtime cues,
   Versus/Survival cues and the original event contexts. Receiving one beat
   track does not prove full mode soundtrack integration.
6. Run source/binary inspection checks under the no-compile restriction.
   Audio/gameplay validation is still unproven and requires later authorized
   builds and in-game listening; do not claim otherwise.

Relevant current files: game/server/terror/Music.cpp,
game/server/terror/Director/DirectorMusicBanks.cpp,
game/server/terror/Director/DirectorScavengeMode.cpp,
game/client/terror/c_music.cpp, game/shared/terror/music_database.cpp,
game/shared/terror/music_timing.h and the authored sound catalogs.

## Witch arousal/proximity and native stop/fade semantics — 2026-10-30

- Found actual spawn-attack cause: ZombieBotBody implements Set/GetArousal but
  inherited IBody::IsArousal, which always returns true. Added its state-aware
  override. WitchIdle/Wander NEUTRAL now differs from attack/burn INTENSE.
- Compared original server Update scan (export FUN_008f0b90 region
  0x8f0e27..0x8f1c9c). Presence is independent of nav distance and intense state;
  calm cue starts with nav-route gain, including zero outside max distance.
  Preserved separate attack/burning transitions and native per-event exits:
  WitchRage/Bride1s, Attack/Burning2s. Removed invented WitchDead on range exit
  and full witch-track stop on every state change. Intro heuristic no longer
  prevents the Witch scan. Bride selection currently recognizes model name;
  native uses subtype19, whose complete population mapping remains pending.
- Original client MusicMasterClip::Start export FUN_007eb380 sets natural end
  to start+duration (loops -1). Stop FUN_007eb450 uses its own authored fade,
  preserves non-loop PLAY_TO_END on negative/default stops, caps explicit fades
  to remaining duration and bypasses fade when forced. Removed guessed fade
  inheritance from future autoqueue clips and premature natural-tail fade.
- tests/check_retail_witch_music_source.py checks original export conditions
  against source and guards the inherited-always-true regression. That check,
  existing Scavenge binary/source check and whitespace inspection passed.
  No compilation, deployment, launch or audio-listening validation. Full
  soundtrack/listener/scheduler/mode fidelity remains incomplete; do not mark
  the preservation goal complete from these changes.

## Scavenge lifecycle music and checkpoint interference — 2026-10-30

- Recovered Music vtable slots0x68/6c/70/74/78 -> export
  FUN_008f4630/46c0/4750/47e0/4870. All stop all tracks with1s/default
  force=false before requesting RoundStart/Halftime/End/OvertimeStart/
  OvertimeTimeAdded. Dedicated transport now visits connected players without
  survivor/alive/bot filtering, retaining native manager/team4 play gates.
- Connected mode call sites from exports FUN_008b32f0,3430,3dd0 and native
  start ELF0x8a37d0. False noreturn truncation hides its helper call in the
  decompilation: ELF0x8a3902 directly calls0x8a5050, then start game event,
  then first info_director output. Restored event round/firsthalf fields.
  Overtime order is game event, music, then first Hammer director. Halftime
  and intermediate-round end request music before events. Match completion
  uses a separate original path; no incorrect RoundEnd cue added there.
- Client keeps Scavenge lifecycle cues engaged for infected/spectators as
  well as scavengeLevel. Current local/observed ownership elsewhere is pending.
- Native OnLeaveCheckpoint FUN_008f38b0 skips LeavingSafety in Scavenge;
  FUN_00506670 resolves the scavenge mode predicate. The generic source exit
  could instantly stop the newly submitted ScavengeRoundStart (checkpoint
  track); source now leaves that transition to Scavenge.
- Initial self-tag concern narrowed by actual catalog: levels9/10 explicitly
  comment out MusicTagTrack. Default90s startslevel9, establishing the master
  for8..1. Do not invent a silent bootstrap. Custom initial clocks that skip
  9/10 still need native behavior comparison. OvertimeTimeAdded remains an
  original requested name absent from local catalogs; preserve the mismatch
  rather than silently redirecting it to OvertimeEnd/Event.Zombat.
- Expanded check_retail_scavenge_music_source.py verifies original vtable,
  connected dispatch, hidden native call target, stop/play and event/output
  order, mode guard and authored initial cue. It and Witch/Director source
  checks passed. No compiler, deployment or game/audio validation. Entire
  soundtrack and preservation goal remain active and incomplete.

## Survival start music: player callback and real horde activation — 2026-10-30

- Original Music::OnSurvivalStart export FUN_008f3820, vtable0x2c, stops all
  with1s/forcefalse then plays Event.SurvivalStart. Source previously played
  directly from the mode with no stop, after the start event, and selected
  only living survivors.
- Restored the owning player callback: export FUN_009aa1b0 marks participation
  (field0x3ff0), then unconditionally tail-calls Music at0x3ab4/vslot0x2c.
  ELF0x99a1eb..0x99a202 confirms this beyond decompiler partial warnings.
  Native helper export FUN_008c0e80 visits connected players with no alive,
  team or bot restriction. Actual start ELF0x8afbab calls helper0x8b0e80,
  then emits survival_round_start. Source now follows that ownership/order.
- Shared the already verified one-second transport as CBaseMusic::PlayModeEvent
  (renamed from PlayScavengeEvent). Player OnSurvivalStart owns the one call;
  removed duplicate mode playback. SurvivalStart remains globally engaged on
  client for connected non-survivor recipients too.
- Removed synthetic MusicBanks::OnMegaMobSpawned from round-start notification.
  The original start dispatches participation/music and survival_round_start,
  not a fabricated spawn notification. Actual horde generation retains its
  notification in the real spawn path. Other horde/intensity rules pending.
- Native Music::StopPlaying export FUN_008f0870 explicitly gates on
  music_manager as well as playback. Corrected manager gate before explicit
  StopPlaying, event stops and the shared mode/Scavenge-level transports.
- check_retail_survival_music_source.py inspects native vtable, player tail
  callback, recipient helper, hidden native start call target, source order
  and absence of invented start horde. It, Scavenge and Witch checks passed.
  Whitespace inspection passed. No compilation/deployment/launch/listening.
- Next soundtrack fidelity: checkpoint_0/checkpoint_2 native track-instance
  naming and3s exits; original EnterCheckpoint GameOver sound/SafeRoom path;
  observed-player ownership and personal-state events; other scheduler,
  combat/finale/mode gaps remain in the earlier full checklist. No full
  soundtrack or entity/mode parity claimed; preservation goal remains active.

## Music StopCommand routing and checkpoint exits — 2026-10-30

- Corrected an earlier interpretation: native Music::StopPlaying's final
  bool is stopTrack, NOT clip force. Client export FUN_007e7fd0 branches to
  STOPTRACK -> FUN_007edcf0, otherwise event stop -> FUN_007edc40; both pass
  false as the underlying MusicMasterClip force argument. Previous notes
  describing the caller bool as force are superseded by this evidence.
- Added separate SDK MUSIC_CMD_STOP_TRACK7 without renumbering existing
  commands. Server StopPlaying selects command from bStopTrack and sends
  clipforcefalse. StopTrack uses the track command; ambient_music preserves
  its prior resolved-track stop selection explicitly. Client event stops
  match the event only, track stops match the actual track only; neither
  accidentally stops a different event or a different track's tag master.
  The all sentinel belongs to event/all routing, not a track named all.
- Tank defeat's native (..."tank",2s,true) now means track exit with2s fade,
  not forced immediate silence. MusicMasterClip's separate internal force
  still bypasses fades as verified earlier; the two bools are distinct.
- Checkpoint names are logical commands, not authored tracks/instances.
  Server exports FUN_008f3590/38b0 request checkpoint_0/_2 with3s; client
  FUN_007e7fd0 detects Checkpoint and calls FUN_007edd50 on the resolved
  opening with5s, which resolves its MusicTrack and stops that track.
  Source remembers the actual MissionStart/CheckPointIntro authored track
  (including campaign variants) and implements this5s override; source exit
  now emits the native checkpoint request rather than default StopTrack.
- EnterCheckpoint FUN_008f5220 stops all with1s; MissionWon FUN_008f5150 and
  MissionLost FUN_008f52f0 stop all with-1/authored fade. Corrected source
  chapter transition/win and both existing loss paths. StopPlaying preserves
  negative fade instead of clamping to zero. Credits handling/client global
  cleanup and the native GameOver command are still separate pending work;
  do not claim those reproduced merely from fade parameter restoration.
- check_retail_music_stop_source.py compares original command dispatch,
  false clip-force arguments, checkpoint special resolution/constants and
  mission/boss requests with source transport/target matching. It and Witch,
  Scavenge, Survival and Director checks passed; diff whitespace check passed.
  No compiler, deployment, launch or audio validation. Entire fidelity goal
  and full soundtrack restoration remain active and incomplete.

## GameOver command, end-state gates and HUD audio ownership — 2026-10-30

- Recovered client GeneralCommand export FUN_007e8400: GameOver sets Music
  field0x3c true only. It is neither a sound nor a global sound mute command;
  earlier notes calling it a GameOver sound are superseded. PlayCommand
  FUN_007e85b0 tests this state together with MusicParameters. Server native
  Win/EnterCheckpoint/Loss callbacks issue stop -> GameOver -> authored cue.
- Added SDK GameOver command8, retaining other opcode values. Source now sends
  the end-state signal in both mission-loss paths and win/chapter transition,
  after the original stop request and before playback. Client marks ended;
  AFTER_MISSION_END metadata governs requests, including SafeRoom variants.
  Removed the server's extra blanket post-win PlayEvent exclusion (automatic
  scanning remains stopped at mission end as before).
- Removed invented credit-audio ownership from StatsCrawl. Original message
  wrapper export FUN_0084dbc0 -> FUN_0084db50 opens/updates the crawl UI; it
  does not submit ScenarioWin or globally enumerate/stop all active sounds.
  The HUD no longer starts/restarts music or stops it in ClearCrawl. Removed
  unused credit audio API/globals: no forced StopAllMusic/one-song gate from
  opening the crawl, no suppression of later native stop commands, no global
  StopSoundByGuid sweep killing unrelated audio. Win music belongs to server
  request and authored clip lifetime; campaign credits UI remains unchanged.
- SoundEmitter fallback entries without GameData use default flags0, so now
  honor dead/mission-ended gates too. Emit the exact resolved rndwave sample
  used for duration, loop and volume metadata instead of choosing a second
  random wave through script emission; normalize sound prefixes for duration.
- check_retail_music_gameover_source.py compares native general state/order
  with source transport, client metadata gate, removed HUD coupling and
  consistent fallback wave selection. It and five previous checks passed;
  changed-file diff whitespace check passed. No compiler/deploy/launch/audio
  proof. Remaining full soundtrack work includes observed ownership, dynamic
  per-track capacity versus current8-layer cap, scheduler/queue details,
  other dynamic combat/finale/mode rules and end-to-end sound availability.
  Goal is active and incomplete; these changes do not prove full parity.
