# Original L4D2 map preservation audit — 2026-10-30

Read-only static pass: 62 VMFs, 182,603 entities, 21,585 I/O connections. No compilation, map launch or deployment in this revision.

All source VMFs retain their recorded SHA256. Static results identify candidates, not runtime compatibility guarantees. Compiler-only entities are excluded from missing-runtime counts. Shared target names and wildcards can legitimately address entities that ignore a particular input. Underscored/typo output names are preserved rather than activated.

Implemented this revision: stationary staged prop_wall_breakable, info_particle_system RGB CP1 input, explicit Witch-spawner OnStartled output. Earlier item placement, pickup output, Tank output, glow/push and inventory input restorations are retained.

| Map | Entities | I/O connections | Candidate contracts | Unresolved runtime classes |
|---|---:|---:|---:|---|
| c10m1_caves_d | 1532 | 104 | 1 | none detected |
| c10m2_drainage_d | 1843 | 80 | 2 | none detected |
| c10m3_ranchhouse_d | 2998 | 169 | 1 | none detected |
| c10m4_mainstreet_d | 3688 | 160 | 0 | none detected |
| c10m5_houseboat_d | 1945 | 112 | 1 | none detected |
| c11m1_greenhouse_d | 2060 | 168 | 1 | none detected |
| c11m2_offices_d | 3438 | 183 | 3 | none detected |
| c11m3_garage_d | 3003 | 243 | 1 | none detected |
| c11m4_terminal_d | 3111 | 262 | 1 | none detected |
| c11m5_runway_d | 690 | 127 | 1 | none detected |
| c12m1_hilltop_d | 1410 | 52 | 0 | none detected |
| c12m2_traintunnel_d | 1711 | 28 | 0 | none detected |
| c12m3_bridge_d | 1574 | 186 | 2 | none detected |
| c12m4_barn_d | 1911 | 95 | 0 | none detected |
| c12m5_cornfield_d | 1620 | 287 | 4 | none detected |
| c13m1_alpinecreek_d | 1282 | 73 | 0 | none detected |
| c13m2_southpinestream_d | 1954 | 142 | 0 | none detected |
| c13m3_memorialbridge_d | 1682 | 141 | 0 | none detected |
| c13m4_cutthroatcreek_d | 1797 | 102 | 0 | none detected |
| c14m1_junkyard_d | 4877 | 502 | 2 | none detected |
| c14m2_lighthouse_d | 2898 | 517 | 0 | none detected |
| c1m1_hotel_d | 4074 | 1695 | 5 | none detected |
| c1m2_streets_d | 3957 | 407 | 2 | none detected |
| c1m3_mall_d | 6514 | 1906 | 0 | none detected |
| c1m4_atrium_d | 2347 | 320 | 0 | none detected |
| c2m1_highway_d | 3743 | 324 | 0 | none detected |
| c2m2_fairgrounds_d | 4840 | 222 | 2 | none detected |
| c2m3_coaster_d | 2571 | 254 | 1 | none detected |
| c2m4_barns_d | 2802 | 362 | 2 | none detected |
| c2m5_concert_d | 1737 | 628 | 0 | none detected |
| c3m1_plankcountry_d | 3800 | 323 | 1 | none detected |
| c3m2_swamp_d | 1722 | 53 | 1 | none detected |
| c3m3_shantytown_d | 3140 | 197 | 0 | none detected |
| c3m4_plantation_d | 3128 | 119 | 0 | none detected |
| c4m1_milltown_a_d | 4077 | 552 | 0 | none detected |
| c4m2_sugarmill_a_d | 2861 | 226 | 0 | none detected |
| c4m3_sugarmill_b_d | 2959 | 371 | 1 | none detected |
| c4m4_milltown_b_d | 4044 | 594 | 2 | none detected |
| c4m5_milltown_escape_d | 4040 | 619 | 4 | none detected |
| c5m1_waterfront_d | 3364 | 249 | 2 | none detected |
| c5m1_waterfront_sndscape_d | 4332 | 210 | 0 | none detected |
| c5m2_park_d | 4270 | 232 | 1 | none detected |
| c5m3_cemetery_d | 5965 | 521 | 0 | none detected |
| c5m4_quarter_d | 5931 | 1007 | 2 | none detected |
| c5m5_bridge_d | 3092 | 727 | 3 | none detected |
| c6m1_riverbank_d | 5671 | 1139 | 3 | none detected |
| c6m2_bedlam_d | 5198 | 337 | 3 | none detected |
| c6m3_port_d | 3529 | 374 | 1 | none detected |
| c7m1_docks_d | 3260 | 384 | 2 | none detected |
| c7m2_barge_d | 3553 | 549 | 0 | none detected |
| c7m3_port_d | 2998 | 349 | 0 | none detected |
| c8m1_apartment_d | 2582 | 294 | 0 | none detected |
| c8m2_subway_d | 3463 | 175 | 0 | none detected |
| c8m3_sewers_d | 3357 | 290 | 2 | none detected |
| c8m4_interior_d | 3466 | 479 | 0 | none detected |
| c8m5_rooftop_d | 1360 | 303 | 1 | none detected |
| c9m1_alleys_d | 3412 | 562 | 9 | none detected |
| c9m2_lots_d | 3012 | 334 | 2 | none detected |
| credits_d | 11 | 4 | 0 | none detected |
| curling_stadium_d | 665 | 0 | 0 | none detected |
| tutorial_standards_d | 361 | 80 | 0 | none detected |
| tutorial_standards_vs_d | 371 | 81 | 0 | none detected |

## Pending semantic checks

- Original source snapshot contains deliberately disconnected outputs and targets; do not invent aliases merely to remove warnings.
- Fog skybox transitions, demo-map spawn output, physics-prop glow/Scavenge outputs and nav-region enabling remain semantic candidates.
- All new code remains uncompiled per user instruction. Staged wall destruction, particle appearance, natural Witch startle propagation, saved-game restoration and full campaign event chains require native/runtime verification.
- Community map parity cannot be established from these retail VMFs; no community map corpus was supplied for this pass.
