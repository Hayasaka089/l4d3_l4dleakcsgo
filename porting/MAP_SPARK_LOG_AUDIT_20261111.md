# Map spark/log audit — 2026-11-11

Read the entire supplied 4515-line debugger log:
`a05809bc-0d6d-4ffe-bb40-5020fab284e5/Texto pegado.txt`.

## Confirmed electrical-sign failure

The log reports unknown `env_sparks_omni` and `env_sparks_directional`.
The c4m3_sugarmill_b map source contains `env_spark` named
`InstanceAuto8-trafficmessage_spark`, driven by the traffic-sign timer's
StartSpark/SparkOnce inputs. The inherited CSGO EnvSpark.cpp dispatched those
missing particle definitions by default.

Original L4D2 server evidence:

- `Server/Exports/server.so_ALL_decompiled.cpp`: `FUN_0068af40` precaches
  sprites/glow01.vmt and DoSpark, without env_sparks_* particle systems.
- `FUN_0068b1a0` is SparkThink. The decompiler truncates this function after
  SetNextThink, so the remaining body was checked in the original ELF at
  0x67b1a0. It computes directional sparks, calls DoSpark at 0x67b130, fires
  OnSpark, then emits optional GlowSprite. Ghidra labels are +0x10000.
- Neither env_sparks_* nor fx_new_sparks exists as a string in that binary.
- The public Valve implementation follows the same legacy effect contract:
  https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/EnvSpark.cpp

Restored that path under TERROR, including optional sound in DoSpark. Map
Magnitude, TrailLength, MaxDelay, directional/silent/glow flags and I/O are
preserved. CSGO retains its existing particle implementation. This applies to
all env_spark entities, including custom maps; no map-name switch was added.

Verified the installed L4D2 VPK supplies effects/spark.{vmt,vtf} and
sprites/glow01.{vmt,vtf} through the existing mount. No asset replacement or
substitute/error particle is needed.

Also removed the erroneous duplicate particle-system precache of `bloodspray`
from CTerrorPlayer. UTIL_BloodSprayPrecache immediately above it already
registers the actual client effect via PrecacheEffect in server/effects.cpp.

## Other observations retained for follow-up

There are 76 wrong-parent hierarchy warnings, many near common ragdoll
creation, plus bone-access warnings. The original client has the same warning
and cleanup branch in C_BaseEntity::UnlinkFromHierarchy (FUN_0060dfc0); this
does not establish why the port enters it. No hierarchy warning was suppressed
or claimed fixed in this pass.

The log also contains unrelated inherited effect requests (snow, slime_splash,
sensor/decoy/confetti effects), malformed mission files, font-load failures
and locator warnings. This pass does not claim that all those are corrected.

## Validation

Static conditional selection verified unchanged non-Terror EnvSpark.cpp and
balanced branches. Terror selects no env_sparks_* dispatch, emits one optional
sound and preserves DoSpark -> OnSpark -> GlowSprite ordering. Directional,
silent and glow flag combinations were checked. Whitespace checks passed.

No compilation or game launch. The sign must still be checked visually in the
compiled game, along with SparkOnce and directional/silent/glow variants.
