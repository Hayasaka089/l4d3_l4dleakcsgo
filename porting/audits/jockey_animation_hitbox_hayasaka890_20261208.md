# Jockey animation and hitbox synchronization - 2026-12-08

Scope: source-level repair for POSTTLS-009, Valve Source-1-Games issue #8016 (2026-05-22).
The issue demonstrates a reported discrepancy, not proof that its entire video shows an engine defect. Interpolation and historical hitboxes must be distinguished.
Reference: https://github.com/ValveSoftware/Source-1-Games/issues/8016

## Confirmed code discrepancies
- Server SetupBones merged any parented entity by name, whereas the client uses EF_BONEMERGE.
- Grouped studio trace and swept-box trace assumed unscaled orthonormal matrices, despite Jockey scaling by survivor character.
- Mounted Jockey was excluded from lag compensation. Historical records omitted normalized pose, render orientation, scale and hitbox set.
- Rider copied victim cycle before both animation updates were complete; victim lean could also be written before the victim's own update.
- Bot/human replacement and stale attachment could leave incorrect scale or parent state.

## Changes
- Restrict bone merging to EF_BONEMERGE. Normalize scaled bone basis for grouped and swept trace while retaining original hitgroup priority; use authored dimensions, not enlarged hitboxes.
- Route scaled players away from scaled prop collision. Invalidate bones when changing scale.
- Capture and restore historical poses (24 normalized parameters), model index, render angle, scale, hitbox set, sequence and bounded overlays; wrap cycles only for looping sequences. Preserve changes caused by damage. Invalidate cached bones on restore.
- Rewind parent before child; snapshot live transforms before rewinding, restore child local transform before parent. Do not blend across different parent handles. Enable mounted Jockey eligibility, preserving carry-victim exclusion.
- Final paired animation pass on client and server: reciprocal relationship, valid models, alive players, correct activities; align cycle and feet yaw and write paired lean after both updates. Server pass precedes lag history and also runs when unlag is disabled.
- Repair stale parent and scale on ride end and replacement.

## Assets
Runtime gameinfo mounts Steam retail VPKs with update first. Read-only extraction metadata:
- update/models/infected/jockey.mdl: v49, 23176 bytes, SHA256 9eb54b4720b67ccd507c81660993e4dbb7215170381d3ed7564bfdb77ada4cf5.
- left4dead2/models/infected/jockey.mdl: v49, 23072 bytes, SHA256 ff7d0aad210172bafd28a88d17d13ac9cb177842d9a59601c442a835bb6a0b7b.
- left4dead2/models/infected/anim_jockey.mdl: v49, 52704 bytes, SHA256 65c381da75294c567f876f1350606c214389647b854345e0db7d22dca106e131.
No MDL edits; version and hashes do not certify individual sequences or boxes. No demonstrated asset corruption.

## Verification
12 passing isolated Release x64 compilations across four batches (8 distinct units, including bonesetup); final six units rebuilt successfully. Eleven final source hashes verified. Full linking, deployment and runtime validation NOT performed. No increment to runtime validated post-TLS counter.

Tests still required: dedicated/local, 0/50/100 ms latency; Rochelle/Zoey/Coach/Ellis; mount, dismount during trace, bot/human swaps, PVS return, head/body hits; compare historical boxes with sv_showlagcompensation 1, not merely current server boxes. Check parent/scale transitions and other parented models. Client phase across packet delay and Jockey leap (#8270) remain separate follow-ups.

Backups and logs: porting/backups/jockey_*_hayasaka890_20261208* and porting/logs/jockey_*_hayasaka890_20261208*.
