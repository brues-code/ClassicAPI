# CombatLogReplay

These functions read a combat log file and its movement file, and give the
position, the look and the combat events of each unit at any time. The
replay window (`/replay`) uses them. To record a log for replay, set the
Combat Log File menu to Advanced, with Movement, then turn on combat logging. These functions are a ClassicAPI extension.

The functions read the files on a separate thread, so the game does not
stop. Two events tell when a read is complete:

1. Call `C_CombatLogReplay.GetLogs()` to get the list of logs.
2. Call `C_CombatLogReplay.GetEncounters(logName)`. The first call starts
   the read and returns nil.
3. When `COMBAT_LOG_REPLAY_ENCOUNTERS_READY` fires, call `GetEncounters`
   again for the encounters and the length of the log.
4. Call `C_CombatLogReplay.LoadReplay(logName, startTime, endTime)` for one
   part of the log.
5. When `COMBAT_LOG_REPLAY_LOADED` fires with `success`, read the replay
   with the functions below.

Times are in seconds. For `GetEncounters` and `LoadReplay`, a time is from
the start of the log. For all other functions, a time is from the start of
the replay. A unit is a number, `unitIndex`, its index in the list of
`GetUnits`.

## Logs and replays

| Function | Returns |
|---|---|
| `GetLogs()` | An array of logs in the `Logs` folder, newest first. Each has `name` (the file name without `.txt`), `size` in bytes, `modified`, and `hasMovement`, which is `true` when the log has a movement file. |
| `GetEncounters(logName)` | `encounters, duration`. Each encounter has `encounterID`, `encounterName`, `difficultyID`, `groupSize`, `mapID`, `success` (nil when the log has no end for it), `startTime` and `endTime`. Nil while the log is read. |
| `LoadReplay(logName, startTime, endTime)` | `true` when the load started. `false` when `GetEncounters` did not read the log yet, or when `endTime` is before `startTime`. |
| `GetReplayInfo()` | A table with `logName`, `startTime`, `duration`, `mapID` (`-1` when the log does not give it), `hasMovement`, `firstUnitTime` and `numUnits`. `firstUnitTime` is when the first unit is in view: `0`, or a moment later for a replay that starts at the beginning of the log, because the movement file starts one frame after the log. Nil when no replay is loaded. |
| `GetUnits()` | An array of units. Each has `guid`, `name`, `isPlayer`, `creatureID` and `petOwnerIndex`. `petOwnerIndex` is the player that owned the unit when it came into view, for a pet, a guardian or a totem. It is nil for a unit that came into view without an owner, for example a creature that a player charms later, and for a log without a movement file. |
| `GetTimeOfDay(time)` | The time of day of the game at `time`, which lit the world: `0` is midnight and `0.5` is noon. [`scene:SetWorldTimeOfDay`](ModelScene.md#scenesetworldtimeofdaytimeofday--scenegetworldtimeofday--sceneclearworldtimeofday) takes it. Nil when the movement file does not have the time. |

A `name` comes from the log. If the log does not name the unit, the name
comes from the `UNIT_NAME` lines of the movement file, then from the name
cache or the creature cache of your client. If none has it, `name` is nil. `C_CreatureInfo.RequestLoadCreatureByID` gets the
name of a creature from the server.

## Units at a time

| Function | Returns |
|---|---|
| `GetUnitPosition(unitIndex, time)` | `x, y, z, facing, speed, isFalling, isJumping`. Nil while the unit is not in view. The position is on the map of the replay. `speed` is in yards per second, and `0` while the unit stands. |
| `GetUnitLook(unitIndex, time)` | `displayID, nativeDisplayID, mountDisplayID, scale, standState, form, stealthed, sheathState, isDead, mainHandDisplayID, offHandDisplayID, rangedDisplayID`. The last three are the held items of a creature, `0` for none. |
| `GetUnitHeldItem(unitIndex, time, inventorySlot)` | `itemDisplayID, itemClass, itemSubclass, inventoryType, sheatheType` for slot `16`, `17` or `18` of a creature. These are the values that [`actor:SetHeldItem`](ModelScene.md#actorsethelditeminventoryslot--itemdisplayid-itemclass-itemsubclass-inventorytype-sheathetype) takes. |
| `GetUnitAppearances(unitIndex)` | An array of the bodies of a player, in time order. Each has `time`, `raceID`, `classID`, `sex`, `skin`, `face`, `hairStyle`, `hairColor`, `facialHair`, the five tabard emblem values when the log has them, and `items`, a list of `ItemTransmogInfo` for slots 1 to 19. The table fits [`actor:SetModelByCharacterAppearance`](ModelScene.md#actorsetmodelbycharacterappearanceappearance). |
| `GetUnitHealth(unitIndex, time)` | `health, maxHealth`. They come from the `UNIT_POWER` lines of the movement file, or else from the data of `advancedCombatLogging`. Nil before the log gives them. `0` after the unit dies. |
| `GetUnitPower(unitIndex, time)` | `powerType, power, maxPower` from the movement file. Rage is in tenths. Nil when the file has no power for the unit. |
| `GetUnitState(unitIndex, time)` | `targetIndex, ownerIndex, flags, level, factionTemplate, attackTargetIndex, reaction, isTapDenied, ownerTitle` from the movement file. `ownerTitle` is the owner line of the unit tooltip, as the client that recorded the log wrote it, for example "Name's Pet" or "Name's Guardian". It is nil when the unit had no owner in sight. `attackTargetIndex` is the unit that it attacks with melee swings. `flags` is `UNIT_FIELD_FLAGS`: `0x40000` stunned, `0x80000` in combat, `0x400000` confused, `0x800000` fleeing. `reaction` is the reaction of the unit to the player who recorded the log, as `UnitReaction` gives it: 1 hated to 8 exalted. `isTapDenied` is true when another player tapped the unit, as `UnitIsTapDenied`. Nil when the file has no state for the unit. |
| `GetUnitSelectionColor(unitIndex, time)` | `red, green, blue, alpha`: the color that `UnitSelectionColor(unit)` gave the unit for the player who recorded the log. Nil when the movement file has no state for the unit. |
| `GetUnitAuras(unitIndex, time)` | An array of auras. Each has `spellID`, `auraType` (`BUFF` or `DEBUFF`), `sourceIndex`, `applied` and `applications`. With the `UNIT_AURAS` lines of the movement file, all the auras of the unit are known. Without them, only the auras that the log saw applied are known. `sourceIndex` is known only for an aura that the log saw applied. `applications` comes from the movement file or from the dose events of the log. `expirationTime` is when the aura ended in the log, because it expired or because something removed it. It is nil when the aura did not end in the loaded part of the log while the unit was in view. `duration` is the time in seconds from the last application, refresh or added stack of the aura to `expirationTime`. It is nil when one of the two is not known, for example for an aura that the unit had when it came into view. `isHidden` is true for an aura that `UnitBuff` and `UnitDebuff` do not list. |
| `GetUnitWeapons(unitIndex, time)` | The item class and subclass of the main hand and the off hand. |
| `GetUnitDeaths(unitIndex)` | An array of the times when the unit died. |
| `GetUnitCast(unitIndex, time)` | `spellID, startTime, endTime, stopTime, isChannel, interrupted, interrupterIndex` of the last cast or channel that the unit started by `time`. Nil when it started none. `endTime` is when the cast was due to end. `stopTime` is when it stopped, and is nil when the log does not say. `interrupted` is `true` for a cast that stopped before its end. `interrupterIndex` is the unit whose interrupt stopped it. |
| `GetUnitGuild(unitIndex, time)` | `guildName, guildRankName, guildRankIndex` of a player, as `GetGuildInfo(unit)` gave them on the client that recorded the log. `guildRankIndex` is `0` for the guild master. Nil when the player had no guild, or before that client knew the guild. |
| `GetUnitPVPName(unitIndex, time)` | The name of a player with its PvP rank title, as the client that recorded the log showed it in its tooltip and over the head of the player. A medal is on a second line. Nil before the movement file gives it. |
| `GetUnitRaidTargetIndex(unitIndex, time)` | The raid target mark of the unit, `1` (star) to `8` (skull), as `GetRaidTargetIndex` gives it. Nil when it has none. The log has marks only while its recorder was in a group, and a new mark shows from the next line of the unit. |

A unit is dead from its death until it next casts, attacks or is
resurrected, or until it goes out of view. A hidden helm or a hidden cloak
has no item in `items`.

A cast ends at its `SPELL_CAST_SUCCESS` or `SPELL_CAST_FAILED`, at a
`SPELL_INTERRUPT` of it, or at the death of its caster. The combat log does
not show other stops, for example when the caster moves or is stunned, and
it does not show when a channel ends. `GetUnitCast` gets these times from the
`UNIT_CAST` lines of the movement file. Without these lines, a cast with no
end in the combat log has no bar, and there are no channels.

The combat log does not show some casts, for example Opening on a door or a
chest. `GetUnitCast` also gives these casts from the `UNIT_CAST` lines.

## Game objects and ground areas

These come from the movement file. Without it, the lists are empty. A game
object is a number, `objectIndex`, its index in the list of `GetGameObjects`.

| Function | Returns |
|---|---|
| `GetGameObjects()` | An array of the game objects that were in view during the replay. Each has `guid`, `name` and `gameObjectID`. `name` is nil when neither the recorder nor your client has a name for it. |
| `GetGameObjectInfo(objectIndex, time)` | `x, y, z, yaw, pitch, roll, scale, displayID, gameObjectType, state, flags, ownerIndex`. Nil while the object is not in view. `yaw`, `pitch` and `roll` turn the model as `actor:SetYaw`, `actor:SetPitch` and `actor:SetRoll` take them. `displayID` is a `GameObjectDisplayInfo.dbc` id. `state` is `0` for an open door and `1` for a closed door. `ownerIndex` is the unit that made the object, for example the hunter of a trap. |
| `GetGroundAreas()` | An array of the ground areas of spells, in the order that they came into view. Each has `spellID`, `sourceIndex`, `x`, `y`, `z`, `facing`, `radius` in yards, `areaType`, `startTime`, and `endTime`, which is nil when the area stayed past the end of the replay. `startTime` is negative for an area that was there before the replay started. [`actor:SetModelBySpellArea`](ModelScene.md#actorsetmodelbyspellareaspellid-radius--areatype) shows an area. |
| `GetDamageMeterSession(type, time [, buf])` | The damage meter of the replay up to `time`, as a `DamageMeterCombatSession` from [`C_DamageMeter`](DamageMeter.md#damage-meter-functions). `type` is an `Enum.DamageMeterType`. |
| `GetDamageMeterSessionSource(type, time, sourceGUID, sourceCreatureID [, buf])` | One source of the replay's damage meter up to `time`, as a `DamageMeterCombatSessionSource`. Give the `sourceGUID` or the `sourceCreatureID` from the session's source. `buf` refills a table, as in [`C_DamageMeter`](DamageMeter.md#damage-meter-functions). |

The replay's damage meter is one session. It starts at the first hit
between the recorder's group and an enemy, and it does not stop
before the end of the replay. Periodic damage does not start it. Before that
first hit, the session is empty.
The meter counts as [`C_DamageMeter`](DamageMeter.md#damage-meter-types) does. The group
and the enemies are as the recorder's client saw them. `isLocalPlayer`
is `true` for the recorder. Without a movement file, the class of a player
is empty, and the damage and the healing of a pet have the pet as their
source.

## `C_CombatLogReplay.GetEvents(startTime, endTime)`

Returns an array of the combat log events from `startTime` up to, but not
including, `endTime`, in time order. Each event has:

| Field | Value |
|---|---|
| `time` | The time of the event. |
| `event` | The subevent, as the log names it, for example `SPELL_CAST_START` or `SWING_DAMAGE`. |
| `sourceIndex`, `destIndex` | The units. Nil when the source or the target is not a unit. |
| `spellID`, `spellName` | For spell events. `spellName` is the name in the log, also for a spell that your client does not have. |
| `auraType` | `BUFF` or `DEBUFF`, for aura events. |
| `castTime` | For a `SPELL_CAST_START`: the seconds until the cast succeeded, failed, was interrupted or stopped, or the caster died. |
| `castFailed` | For a `SPELL_CAST_START` with a `castTime`: `true` when the cast failed or was interrupted. |
| `extraSpellID`, `extraSpellName` | For a `SPELL_INTERRUPT`: the spell that it interrupted, and its name in the log. |
| `castTargetIndex` | For a `SPELL_CAST_START`: the target of the `SPELL_CAST_SUCCESS` that ended the cast. Nil when the cast did not go off or had no unit as its target. |
| `text` | For an `EMOTE`: the text of the raid boss emote. |
| `endsCast` | `true` for a `SPELL_CAST_SUCCESS` or `SPELL_CAST_FAILED` that ends a `SPELL_CAST_START`. |
| `amount`, `critical` | For damage and heal events. |
| `missType` | For miss events: `MISS`, `DODGE`, `PARRY`, `BLOCK`, `RESIST`, `ABSORB`, `IMMUNE` and more. |
| `offHand` | `true` for a miss event that the off hand made. The log does not record this for a hit. |

```lua
-- Print the deaths in the first minute of the replay.
for _, e in ipairs(C_CombatLogReplay.GetEvents(0, 60)) do
    if e.event == "UNIT_DIED" then
        print(e.time, C_CombatLogReplay.GetUnits()[e.destIndex].name)
    end
end
```

## `COMBAT_LOG_REPLAY_ENCOUNTERS_READY` / `COMBAT_LOG_REPLAY_LOADED` events

```
COMBAT_LOG_REPLAY_ENCOUNTERS_READY: logName
COMBAT_LOG_REPLAY_LOADED: logName, success
```

`COMBAT_LOG_REPLAY_ENCOUNTERS_READY` fires when `GetEncounters` has read a
log. `COMBAT_LOG_REPLAY_LOADED` fires when a `LoadReplay` is complete. When
`success` is `false`, the read failed, and there is no replay.
