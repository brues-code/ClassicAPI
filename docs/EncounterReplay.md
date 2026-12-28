# Encounter replay

`/replay` opens a window that plays back a combat log in 3D. It shows the map,
each player in its own gear, each creature, doors and other objects, and spell
areas on the ground. You see their moves, casts, auras, health and deaths.

The DLL contains the replay window, so you do not install it.

## Record a log

1. Open the game menu and click **AddOn Options**.
2. Select the **Network** category.
3. Set **Combat Log File** to **Advanced, with Movement**.
4. Type `/combatlog` to start the log.
5. After the fight, type `/combatlog` again to stop the log.

Then type `/replay` to open the window.

## Damage meter of the replay

The replay window also shows a damage meter. It counts the fight up to the
time of the replay, so it changes as the replay plays.

## For addon authors

[`C_CombatLogReplay`](api/CombatLogReplay.md) gives the same data to addons.
That page also describes the log files.
