# L4D2 walking view bob

Reference client.so SHA256:
168f366407515081d237911e19974c67f55fe0b8c19c0119b0fb92febf08643d.
Original function: ELF 0x7ec510 / export FUN_007fc510.

Recovered the enabled-by-default cl_viewbob system instead of using CSGO's
cl_use_new_headbob landing dip. C_ClientTerrorPlayer overrides the existing
virtual CalcViewBob hook; viewmodel bob remains independent.

Native ConVars, defaults and construction flags were checked at ELF
0x3bdd6b–0x3bdf42 and against the supplied console list:

- cl_viewbob 1
- cl_viewbob_cyclerate_run 0.4
- cl_viewbob_cyclerate_walk 0.8
- cl_viewbob_cyclerate_duck 0.6
- cl_viewbob_scale 0.01
- cl_viewbob_scale_duck 0.02
- cl_viewbob_up 0.5

The phase clock advances once per render frame, using the observed player's
clock in first-person observation. Displacement is cached per view owner and
calculated at most once per curtime. In air, a paused frame or a duck transition,
the cached displacement is retained. Horizontal estimated velocity determines
amplitude. The two-part sine cycle uses up as its split and combines
0.3 + 0.7*sin(phase), clamped to [-7,4] units. These constants were independently
read from binary data at 0xb3b998, 0xb3b9a0, 0xb34aa8, 0xb35064 and 0xb3b990.

Default run at 220 units/s spans -0.88 to 2.2 units; walk at 85 spans -0.34
to 0.85; crouch at 75 spans -0.6 to 1.5. An offline translation check compared
30,003 sample phases with the native truncation/sine expression (maximum
double-precision discrepancy 1.67e-13). This checks the equation translation,
not compiled floating-point results or game visuals.

Invalid period/up settings retain the cached displacement rather than dividing
by zero. This is an explicit defensive difference from the raw native arithmetic.
No network fields, scripts, map files, HUD or viewmodel assets changed.
No compilation, deployment or game launch performed.
