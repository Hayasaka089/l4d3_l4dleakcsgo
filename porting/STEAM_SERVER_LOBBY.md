# Steam servers and lobby integration

Source integration only; no compilation, Steam server session or in-game visual
verification was performed in this change.

Local/listen and offline games apply the lobby's native ConVars and start the
selected chapter. Dedicated/group selections use Steam server discovery, query
server rules, then reserve an empty compatible server using the engine's
`INetSupport::ReserveServer`, following `matchmaking/ds_searcher.cpp`. The small
reservation payload contains the map and capacity rather than full lobby metadata.
The reservation cookie is published before `SetLobbyGameServer`; joining peers
install it through `UpdateClientReservation`. Cancellation, lobby closure, leader
changes and the 45-second deadline release outstanding callbacks/requests.

Dedicated selection requires the requested map, mode, difficulty, every known
advanced rule and effective team capacities. It does not remotely change the
administrator's settings. `group` also requires the leader's membership in an
advertised Steam group. Failed reservations try another compatible candidate.
Official allocation requires a game coordinator and is explicitly unavailable;
VAC status and community server tags are not proof of Valve official ownership.

The game server advertises a versioned effective rules snapshot once per second
via FCVAR_NOTIFY and the engine's existing Steam game-server rules implementation.
Both runtime trees contain `gamerulescvars.txt`, the engine's public-rule allowlist.
This covers server.cfg/admin changes on dedicated servers, rather than trusting
the lobby's requested metadata. Missing or unsupported rule values stay unknown.
Changing the option registry requires updating the snapshot protocol/mapping.

Public searches combine Steam lobbies, Internet servers and LAN servers. A2S rules
queries complete before advanced filters are applied. Bots are excluded from human
occupancy, and advertised physical capacity is capped by effective team sizes.
Default slot preferences compare effective mode capacities. Direct dedicated
Internet joins remain subject to the native lobby requirement; dedicated rows
are therefore not offered as direct joins. Create a lobby and choose dedicated
to reserve one. Existing access-control defaults have not been changed.

An accepted Terror reservation on an already active compatible server reports
success immediately; CS game-type/mapgroup reconfiguration is skipped. The game
DLL replaces the requested slot count with its authoritative human capacity.
This avoids waiting for a CS changelevel that Terror does not request.

Lobby presentation also resolves title localization before drawing, falls back
to a base-mode title for unsupported modes, and applies the native button style,
uppercase rendering, wider caption and existing settings icon to the advanced
settings entry. Both resource trees are updated. Visual fit needs an in-game
check at the supported resolutions/languages after the user builds.

Read-only checks: `tests/validate_server_lobby_integration.py` and
`tests/validate_lobby_capacity_filters.py`. Live discovery, reservation retries,
two-client cookies, firewall/NAT reachability, groups and server changes remain
runtime validation items. These changes do not add a standalone dedicated
launcher project or a Valve backend.
