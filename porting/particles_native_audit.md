# Native CSGO particles

All 12 operator display names in the old Terror compatibility module exist in
CSGO particles sources. The native particles_inc.vpc already builds its renderer.
Removed the compatibility source from Client/Server Terror and the duplicate
builtin renderer from Client Terror. Original compatibility sources are retained
for reference; they are no longer build inputs. Entity PrecacheParticleSystem
calls remain: they declare game effects, not missing engine operators.

Runtime PCF/schema compatibility still requires an actual engine launch.
