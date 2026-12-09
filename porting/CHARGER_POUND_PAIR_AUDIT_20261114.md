# Charger pound pair: incap transition

## Pound sound clock follow-up

The user reports that animation is now satisfactory but pound sound is out of
time. CTerrorPlayer::HandleAnimEvent previously discarded animevent_t.eventtime
when routing to CCharge. CBaseAnimating::DispatchAnimEvents computes this time
from the authored event cycle and cycle rate, including sub-frame/wrap handling.
The ability used the immediate EmitSound overload with soundtime zero.

OnPoundAnimationEvent now forwards that timestamp to OnPoundImpact and all
three pound sound emissions. The existing EmitSound(soundname, soundtime)
overload passes it to the engine's SND_DELAY/server-clock scheduling path.
There is no arbitrary delay offset, added timer or change to sequence, phase,
damage, camera or animation selection. Native model impact/vocal/sound markers
remain separate. Extended check_charger_pound_pair_source.py passes, as does
focused diff whitespace validation. Audible/rendered synchronization still
needs an in-game listening check; no compilation or deployment performed.

User priority: finish Charger transitions/timing before resuming the broader
preservation work. No compilation or resource/script edits authorized.

## Change and evidence

The victim selector returned POUNDED_INCAP before examining the attacker's
direction. Damage can incapacitate the victim at an impact marker while the
Charger is still partway through a wall or ceiling sequence. The resulting
floor victim / directional attacker pair is inconsistent. Direction now wins
until that pound ends. Existing authoritative selection chooses a floor pound
at the next boundary for an incapacitated victim; the floor victim then uses
POUNDED_INCAP.

Removed the victim's separate finished/0.99 cycle restart inside the active
pound path. It changes sequence when the paired activity changes and otherwise
uses the existing attacker cycle copy with independent playback disabled.
Ordinary playback is reset at the start of each animstate update, so release
does not depend on resetting this only in one ability-end path.

Re-ran audit_special_model_events.py against the installed L4D2 mount order.
Six pound activities each have one AE_CHARGER_POUND_IMPACT; cycles range from
0.5625 to 0.6041666865. The ability still routes that event to OnPoundImpact;
no replacement fixed damage interval was added. The existing shake is in that
same handler. No model, VPK, original script or .res was changed.

check_charger_pound_pair_source.py PASS. Focused git diff --check PASS.
This is source/asset evidence and a regression correction, not proof of exact
retail animation implementation or runtime synchronization.

## Still unverified

No left4dead3 process was running during inspection. Changes were not built or
deployed under the user's no-compilation instruction. Thus visible contact,
interpolation, release and animation-event behavior are not tested in game.
Required runtime cases: all survivor models; floor/wall/ceiling; incap on each
impact; repeated loops; carry/slam/pound transitions; death/release/shove;
client/server frame-rate differences and remote-player interpolation. Do not
mark the user-requested in-game validation complete from static checks.
