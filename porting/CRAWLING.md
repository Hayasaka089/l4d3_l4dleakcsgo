# Incapacitated crawling

The advanced game settings include `allow_crawling`, applied to the existing
`survivor_allow_crawling` variable before launching the map. Defaults to off.
Host-only lobby edits and offline settings follow the existing advanced menu.

- `survivor_allow_crawling 0/1`: original permission variable.
- `survivor_crawl_speed 15`: original base speed, bounded to 0–250 units/sec.
- `survivor_crawl_back_speed 1`: new backward multiplier, bounded to 0–1.
- `survivor_crawl_side_speed 1`: new lateral multiplier, bounded to 0–1.

The latter two variables are project extensions using the existing naming
structure; they are not claimed to exist in retail L4D2. They replicate to
the client for prediction. Lower multipliers slow the selected direction;
diagonal input cannot exceed the base speed. Zero base speed prevents input.

Crawling requires a living, incapacitated survivor with no ledge hang/fall,
special-infected domination, tongue choke or revival in progress. Jumping,
climbing and shoving remain unavailable while incapacitated. Gravity,
collisions, moving platforms and external impulses use the existing movement
pipeline. Existing crawl animations are retained; no new directional animation
assets were introduced.

Validation: resource/localization references and 24 arithmetic cases covering
forward/back/left/right, diagonals, analog input and zero multipliers. The final
code was not compiled or tested in-game, per the user's standing instruction.
