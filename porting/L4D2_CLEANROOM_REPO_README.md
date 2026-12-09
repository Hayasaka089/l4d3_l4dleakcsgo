# left4dead3-l4dleak

Clean-room implementation of Left 4 Dead 2 gameplay behavior for the CS:GO
Source branch.

The goal is to preserve the retail L4D2 gameplay contract while adapting it to
the CSGO engine interfaces: survivor and infected lifecycles, weapons, movement,
AI, Director, entities, game modes, networking, HUD, audio, and GameUI.

## Code layout

- `game/shared/l4d2`: shared gameplay contracts, network state, prediction,
  movement and weapon logic.
- `game/server/l4d2`: authoritative player, infected, AI, Director, entity,
  mode, damage, inventory, and persistence logic.
- `game/client/l4d2`: client player representation, prediction consumers,
  animation, effects, HUD, audio presentation, spectator, and GameUI.

## Source and asset policy

This repository does not contain copied source files, assets, or substantial
code fragments from the leaked Valve/Turtle Rock archive. Implementations are
written independently against the CS:GO branch, public SDK interfaces, and
behavior validated from legitimate retail installations. Valve and Turtle
Rock retain ownership of their original code and assets.

## Status

Initial migration scaffold only. The three layer directories and ownership
contracts are established; the gameplay migration, project registration,
Release x64 build, and runtime validation are still in progress. Do not treat
this repository as a runnable game until those checks pass.

