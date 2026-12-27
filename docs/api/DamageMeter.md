# DamageMeter

`C_DamageMeter` gives the damage, the healing and the other totals of you
and your group, one set for each fight. The functions take and give the
enumerations `Enum.DamageMeterType`, `Enum.DamageMeterSessionType` and
`Enum.DamageMeterSourceDisplayType`. A damage meter window also has
`Enum.DamageMeterStyle`, `Enum.DamageMeterVisibility` and
`Enum.DamageMeterNumbers`.

The meter counts nothing while the cvar `damageMeterEnabled` is off. When you
turn it off, the meter clears all sessions.

## Damage meter sessions

A session is one fight. Each session has a `sessionID`. The IDs count up and
start again at 1 after a reset. The meter keeps the last 30 sessions. When
a 31st session starts, the oldest session goes out of the list.

- **Start.** A session starts when you or a group member in view goes into
  combat. A hit between your group and an enemy also starts one. Periodic
  damage does not start a session. The session has the name of the first enemy
  that your group fights.
- **End.** When nobody in your group in view is in combat, the session stays
  open for 3 seconds. A hit in that time starts the 3 seconds again. If combat
  starts again in that time, the same session continues. If not, the session
  ends. Its duration stops at the time when the combat ended, or at the last
  hit if that was later. Periodic damage does not change these times. Your own
  death does not end the session while your group fights.
- **After the end.** An interrupt, a dispel or a death that comes after the end
  of a session is part of that session, until the next session starts.
- **Boss encounter.** When an encounter starts, a session that is 3 seconds old
  or less becomes the session of the encounter. An older session ends, and a
  new session starts. The name of the session is `(!) ` and the name of the
  first boss, for example `(!) Onyxia`. The session continues after the boss
  dies, until the combat ends. The encounter is the one that `ENCOUNTER_START`
  and `ENCOUNTER_END` show in the [combat log file](CombatLog.md#combat-log-file-advancedcombatlogging).

Until your group fights an enemy, the session has no name, and `name`
is an empty string.

There are three session types:

| `Enum.DamageMeterSessionType` | What it holds |
|---|---|
| `Overall` | All the sessions since the last reset. |
| `Current` | The last session. It stays after the fight ends. |
| `Expired` | The sessions that went out of the list of 30 since the last reset. |

For `Overall` and `Expired`, the duration is the sum of the durations of
their sessions. The time between fights is not part of it.

`C_DamageMeter.ResetAllCombatSessions()` clears the sessions. The cvar
`damageMeterResetOnNewInstance` also clears them: when it is on, entering
an instance clears the sessions. Entering the same instance again does not
clear them. A logout clears them too, with no `DAMAGE_METER_RESET`, so each
login starts with no sessions. The sessions are not saved.

## Damage meter functions

| Function | Returns |
|---|---|
| `GetAvailableCombatSessions()` | An array of the kept sessions, oldest first. Each has `sessionID`, `name` and `durationSeconds`. |
| `GetCombatSessionFromID(sessionID, type [, buf])` | A `DamageMeterCombatSession` for the session with that ID. |
| `GetCombatSessionFromType(sessionType, type [, buf])` | A `DamageMeterCombatSession` for the session type. |
| `GetCombatSessionSourceFromID(sessionID, type, sourceGUID, sourceCreatureID [, buf])` | A `DamageMeterCombatSessionSource`: the spells of one source in the session with that ID. |
| `GetCombatSessionSourceFromType(sessionType, type, sourceGUID, sourceCreatureID [, buf])` | A `DamageMeterCombatSessionSource` for the session type. |
| `GetSessionDurationSeconds(sessionType)` | The duration of the session in seconds. Nil when the session type has no session. |
| `IsDamageMeterAvailable()` | `true, ""`. |
| `ResetAllCombatSessions()` | Nothing. It clears all sessions and sends `DAMAGE_METER_RESET`. |

`type` is an `Enum.DamageMeterType`. For a session ID that the meter does not
keep, or a `type` that is not a value of the enumeration, you get an empty
session: no sources, and `0` for the amounts.

To find a source, give its `sourceGUID`. For a creature, give its
`sourceCreatureID` and `nil` for `sourceGUID`. Use the values from the
`DamageMeterCombatSource`.

**Refill a table instead (ClassicAPI extension).** `buf` is a table that
an earlier call returned. The function writes the session or the source into
`buf` and returns it. It also writes into the tables that are already in
`buf`: the `combatSources` or `combatSpells` array, the table at each index,
and the `combatSpellDetails` of each spell. It makes a new table only for an
index that has none.

The function sets the entries after the last one to `nil`. When the new
source does not have a field (`sourceGUID`, `sourceCreatureID`,
`factionGroup`, `durationSeconds`), the function sets that field to `nil`.
Your own fields in these tables stay.

Use this form in code that reads the meter on each update. In combat, the
meter changes on each frame. A new table for each source each time makes the
garbage collector run often. On this client, each collection stops the game
for a moment. Do not keep a source table as a record of one source. After a
refill, the table at an index holds the source that is now at that index.

```lua
local session = C_DamageMeter.GetCombatSessionFromType(
    Enum.DamageMeterSessionType.Current, Enum.DamageMeterType.DamageDone)
for i, source in ipairs(session.combatSources) do
    print(i, source.name, source.totalAmount, source.amountPerSecond)
end
```

## Damage meter types

| `Enum.DamageMeterType` | What it counts |
|---|---|
| `DamageDone`, `Dps` | The damage that your group did. Damage to a member of your group is not part of it. |
| `HealingDone`, `Hps` | The healing that your group did, without overhealing. |
| `Absorbs` | Always empty. |
| `Interrupts` | One for each interrupt. The spells are the spells that were interrupted. |
| `Dispels` | One for each dispel. The spells are the auras that were removed. |
| `DamageTaken` | The damage that you and each member of your party or raid took. |
| `AvoidableDamageTaken` | Always empty. |
| `Deaths` | The deaths of you and the members of your party or raid. The spell of a death is the last hit that the unit took before it died. |
| `EnemyDamageTaken` | The damage that each enemy took from your group. |

Your group is you, your party or raid, and the units that one of you
controls. The damage or the healing of a pet, a guardian or a totem counts
for its owner. Its spells show the name of the pet in `creatureName`. The
damage that a pet, a guardian or a totem takes, and its death, do not count.

An enemy is a hostile or a neutral unit. A neutral creature that your group
fights is an enemy.

Absorbed damage is part of the damage, also when the target absorbed the full
hit. In a dungeon or a raid, overkill is not part of the damage. Overkill is the
damage of the last hit that is more than the health that the target had.

A death keeps the last 10 hits that the unit took in the 5 seconds before it
died.

`amountPerSecond` is `totalAmount` divided by the duration of the session.
A melee swing has the spell ID of Attack (`6603`).

## Damage meter tables

A `DamageMeterCombatSession` has `combatSources`, an array of
`DamageMeterCombatSource`, and `maxAmount`, `totalAmount` and
`durationSeconds`. The sources are in order of `totalAmount`, the highest
first. For `Deaths`, the order is the time of the death, the earliest first.

A `DamageMeterCombatSource` has these fields:

| Field | Value |
|---|---|
| `sourceGUID` | The GUID of a player or a pet, as `UnitGUID` gives it. Nil for a creature. |
| `sourceCreatureID` | The creature ID of a creature. Nil for a player or a pet. All creatures with one creature ID are one source. |
| `name`, `classFilename` | `classFilename` is the class of a player, for example `MAGE`, and empty for other units. |
| `classification` | As `UnitClassification` gives it. |
| `totalAmount`, `amountPerSecond` | For `Deaths`, `totalAmount` is the number of deaths. |
| `isLocalPlayer` | `true` for you. |
| `deathTimeSeconds` | For `Deaths`: the seconds from the start of the session to the last death of the source. `-1` for `Overall` and `Expired`. `0` for the other types. |
| `sourceDisplayType` | `Enum.DamageMeterSourceDisplayType`: `Ally` for your group, `Enemy` for an enemy, and `None` for other units. |
| `factionGroup` | `Alliance` or `Horde` for a player. Nil for other units. |
| `deathRecapID` | For `Deaths`: the [death recap](DeathRecap.md) of the death, for you and the members of your party or raid. `0` when the death has no recap. |
| `specIconID` | Always `0`. |

A `DamageMeterCombatSessionSource` has `combatSpells`, an array of
`DamageMeterCombatSpell` with the highest amount first, and `maxAmount` and
`totalAmount`. `totalAmount` is the sum of its spells. For `Deaths`, this
is the damage of the hits that killed the source.

A `DamageMeterCombatSpell` has `spellID`, `totalAmount`, `amountPerSecond`,
`creatureName`, `overkillAmount`, `isAvoidable` (always `false`), `isDeadly`
and `combatSpellDetails`. For `DamageTaken`, `EnemyDamageTaken` and
`Deaths`, there is one entry for each spell and each unit that used it, and
`combatSpellDetails` names that unit. For the other types, there is one
entry for each spell, and `combatSpellDetails.unitName` is empty.
`combatSpellDetails` has `unitName`, `unitClassFilename`, `classification`,
`isPet` (always `false`), `isMob`, `amount` and `specIconID` (always `0`).

The meter's events are under [Events](Events.md#damage_meter_combat_session_updated--damage_meter_current_session_updated--damage_meter_reset-events).

## Damage meter cvars (`damageMeterEnabled`, `damageMeterResetOnNewInstance`)

| Cvar | Default | Value |
|---|---|---|
| `damageMeterEnabled` | `0` | `1` turns on the damage meter. `0` turns it off and clears all sessions. |
| `damageMeterResetOnNewInstance` | `0` | `1` clears all sessions each time you enter an instance other than the last one. |

Each character has its own values for the two cvars. The game saves them in
`WTF\Account\<account>\<realm>\<character>\config-cache.wtf`.
