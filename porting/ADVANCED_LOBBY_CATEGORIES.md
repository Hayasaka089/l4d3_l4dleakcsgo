# Advanced lobby categories

The 24-option Steam registry keeps its original order. The UI maps every option
exactly once into six categories: combat/equipment, survivor health, world,
communication, match/teams, and rooms/slots. Match/teams contains survivor cast,
bot fill and addon policy; it is available when configuring games without a
lobby, including offline games. Only rooms/slots (campaign/team capacity) is
disabled without an active online or LAN game lobby. Search filters can inspect
all six categories because they only set private search preferences, not another
host's game settings. Category ordering does not change the Steam rules protocol.

Defaults resets every editable category in a single session update using registry
defaults. It refuses the entire reset if default capacity cannot hold existing
members. Offline configuration resets gameplay/team rules, including cast,
bots and addon policy, while preserving lobby capacity fields.
Search defaults means Any for all filters. Guests/locked sessions cannot change
settings or reset them. Opening advanced options through the normal session
editor retains session ownership checks instead of passing a raw offline pointer.

The game-lobby caption appends a translated Modified suffix when any applicable
advanced setting differs from the registry default. Inactive-mode slot settings
are ignored. Restoring defaults removes the suffix for all members through the
existing lobby update path. No persistent modified flag can become stale.

Resources and base/TU tokens exist in both runtime trees for all 29 languages.
The resource validator now reads the authored dialog rather than regenerating
the previous numbered pages over category controls.

Validation: validate_advanced_lobby.py, tests/validate_advanced_categories.py and
tests/validate_lobby_capacity_filters.py passed. No compilation or live game test
was performed. Layout fit, controller navigation, host/guest updates and title
appearance require in-game verification after building.
