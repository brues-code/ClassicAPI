# Instance

## `GetInstanceInfo()`

Returns a 9-value tuple, with degenerate values for the fields this
client doesn't actually track:

```
name, instanceType, difficultyID, difficultyName, maxPlayers,
dynamicDifficulty, isDynamic, instanceID, instanceGroupSize
```

- `name` — localized instance/zone name from `Map.dbc`.
- `instanceType` — `"none"` (open world), `"party"` (5-man dungeon),
  `"raid"`, `"pvp"` (battleground), or `"arena"` (unused).
- `difficultyID` — always `1`. There is no heroic mode.
- `difficultyName` — always `"Normal"`.
- `maxPlayers` — type-default cap: `5` for dungeons, `40` for raids,
  `40` for battlegrounds, `0` for open world. **See caveat below.**
- `dynamicDifficulty` — always `0`.
- `isDynamic` — always `false`.
- `instanceID` — current map ID. The field is named "instanceID" but
  it's really the `Map.dbc` row ID.
- `instanceGroupSize` — mirrors `maxPlayers` (no per-group-config
  variants).

```lua
/dump GetInstanceInfo()
-- In Stormwind:    "Kalimdor",   "none", 1, "Normal",  0, 0, false,   1,  0
-- In Deadmines:    "Deadmines",  "party",1, "Normal",  5, 0, false,  36,  5
-- In Molten Core:  "Molten Core","raid", 1, "Normal", 40, 0, false, 409, 40
```

**Caveat on `maxPlayers`.** There is no per-instance cap data
client-side. The server enforces caps when it denies entry, but the
client gets no other cap data. So the function returns the type's
canonical max. **Zul'Gurub and AQ20 return `40` instead of
their true `20`; non-AV battlegrounds (WSG `10`, AB `15`) return `40`
instead of their true cap; any custom raid on a private server
(e.g. Turtle WoW) returns `40` regardless of its real cap.** Addons
that need exact caps must supply their own per-mapID table.

## `IsActiveBattlefieldArena()`

Returns `isArena, isRegistered`, two booleans.

- `isArena` is `true` while the player is in an arena match. It becomes
  `true` when the arena map loads. The open-world free-for-all arenas (for
  example the Gurubashi Arena) are not arena matches, and return `false`.
- `isRegistered` (a rated match) is always `false`. The client gets no data
  about rated matches.

```lua
local isArena = IsActiveBattlefieldArena()
if UnitIsDeadOrGhost("player") and not isArena then
    -- not in an arena: point at the corpse
end
```

## `C_InstanceEncounter.AddBossCreatureID(creatureID)` / `C_InstanceEncounter.RemoveBossCreatureID(creatureID)` / `C_InstanceEncounter.GetBossCreatureIDs()`

These functions are a ClassicAPI extension. They make more creatures into
bosses. By default, only world bosses are bosses: `UnitClassification`
returns `"worldboss"` for them. Most dungeon bosses are only elite, so they
are not bosses by default.

- `AddBossCreatureID(creatureID)` adds a creature ID to the boss list. The
  creature ID is the value that `UnitCreatureID` returns.
- `RemoveBossCreatureID(creatureID)` removes a creature ID from the boss
  list.
- Both functions also accept a table of creature IDs, such as
  `{646, 647}`. The functions read the table from index 1 to the first
  `nil`.
- `GetBossCreatureIDs()` returns a table of the creature IDs on the boss
  list, from the lowest to the highest.

A creature on the boss list is a boss in the same way as a world boss. This
applies to:
- the [`bossN`](NamePlate.md#unit-tokens-bossn) unit tokens and
  [`INSTANCE_ENCOUNTER_ENGAGE_UNIT`](Events.md#instance_encounter_engage_unit-event);
- the `ENCOUNTER_START` and `ENCOUNTER_END` lines of the
  [combat log file](CombatLog.md#combat-log-file-advancedcombatlogging);
- the [damage meter sessions](DamageMeter.md#damage-meter-sessions).

There is one boss list for all addons. When one addon adds a creature ID,
the `bossN` tokens change for all addons.

The boss list obeys these rules:
- The boss list is empty after each login and after each `/reload`. Add
  your creature IDs again when your addon loads.
- If you remove a creature ID during an encounter, the bosses with that ID
  keep their tokens until the encounter ends.
- If more than one creature has the same listed ID, each one that your group
  fights joins the encounter. The encounter ends as a kill only when all of
  them are dead. Only the first five bosses get a `bossN` token.
- The creature ID must be a number from 0 to 4294967295. Other values cause
  an error. If one entry in a table is not correct, the error names its
  index, and the function makes no change to the boss list.

```lua
-- In the main file of your addon:
C_InstanceEncounter.AddBossCreatureID(639) -- Edwin VanCleef
C_InstanceEncounter.AddBossCreatureID({646, 647}) -- Mr. Smite, Captain Greenskin
```
