# First-person action body, corpse camera and capture audio removal

User request: cl_firstperson_actions follows the dead survivor until the normal
death-view interval ends, then roaming; reuse the first-person body to retain
hands/torso/legs without the head; remove capture-specific Steam Audio changes;
continue restoring special-infected shove travel from retail evidence.

Implemented corpse eye attachment camera (head-bone/position fallback) in
CalcDeathCamView and routed freezecam through it only for the local dead
survivor with the option enabled. Existing death timers are unchanged.
The option is userinfo so observer selection can choose roaming after the
death interval; forcecamera and reserved-bot spectator restrictions still win.

The existing draw-only bone mask now accepts the local ragdoll as well as the
live player. Action/corpse draws mask only the head/neck branch and preserve
hands. Those draws retain original world-space transforms; ordinary armed
first person keeps the existing arm mask and camera-relative body offset.
Other players, shadow and reflection passes retain the full model. No physics
bones are edited. Custom skeletons still use the prior hitgroup fallback.

Removed capture focus convars, actor ID publication, background duck/voice
boost and PZAttack volume boost. Environmental water/ghost processing and
positional event tags remain; captures no longer select an extra audio mix.

Corrected a prior restoration mistake: native StartStagger branches on
GetTeamNumber()==3, not ZombieClass==Tank. At ELF 0x99eb94 the team branch
selects the z_tank_max_stagger_distance ConVar for infected. The ordinary
branch uses survivor_max_tongue_stagger_distance. Constructors at 0x3b8655
and 0x3b8145 establish those identities. Restored infected cap400 (configured
by the existing ConVar), rather than the erroneous special-infected cap200.
This is a cap, not a claim that every shove must travel exactly400 units.
Actual travel and all individual shove behavior still require verification
of animation, duration, acceleration and collision; no guessed per-class
distance table was introduced.

Checks: check_action_death_body_source.py and check_native_stagger_team_cap.py
PASS. Focused diff whitespace check PASS. No game compilation/deployment or
runtime camera/body/shove validation. No .res, original script or map edits.
