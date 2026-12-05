# CombatLog

## `CombatLogGetCurrentEventInfo()`

Returns the same values as the
[`COMBAT_LOG_EVENT_UNFILTERED`](Events.md#combat_log_event_unfiltered--combat_log_event-events)
arguments, for
the event that is being sent. It returns values only while a
`COMBAT_LOG_EVENT_UNFILTERED` or `COMBAT_LOG_EVENT` handler runs. At other
times it returns nothing.

```lua
f:SetScript("OnEvent", function()
    local timestamp, subevent, _, sourceGUID = CombatLogGetCurrentEventInfo()
end)
```

## `CombatLogAddFilter([events [, source [, dest [, spell]]]])` / `CombatLogResetFilter()`

`CombatLogAddFilter` adds a filter. `CombatLogResetFilter` removes all
filters. An event matches when it matches one of the filters, or when there
is no filter. The filter controls `COMBAT_LOG_EVENT` and the kept-entry
functions. `COMBAT_LOG_EVENT_UNFILTERED` does not use it.

An event matches a filter only when each of its four parts matches:

| Argument | Value | Matches |
|---|---|---|
| `events` | string | The subevent names in the string, divided by spaces or commas. The case of the letters is not important. |
| `events` | nil | Each subevent. |
| `source` | number | A source whose flags match this `COMBATLOG_OBJECT_*` mask (see below). |
| `source` | string | The source with this GUID. |
| `source` | nil | Each source. |
| `dest` | number, string, nil | The target, in the same way as `source`. |
| `spell` | number | The spell with this spell ID. |
| `spell` | string | The spell with this name. The case of A to Z is not important. |
| `spell` | nil | Each spell, and events with no spell. |

A unit's flags match a mask when they have a `COMBATLOG_OBJECT_TARGET`,
`FOCUS`, `MAINTANK` or `MAINASSIST` bit of the mask. Otherwise, the flags
must have one affiliation bit, one reaction bit, one control bit and one
type bit of the mask. A mask that does not name all four groups and has none
of these special bits causes the error
`CombatLogAddFilter(): incomplete filter for srcMask` (or `dstMask`).

The `COMBATLOG_FILTER_*` constants are complete masks:

| Constant | Matches |
|---|---|
| `COMBATLOG_FILTER_ME` | You. |
| `COMBATLOG_FILTER_MINE` | You, and the objects that you control. |
| `COMBATLOG_FILTER_MY_PET` | Your pets and guardians. |
| `COMBATLOG_FILTER_FRIENDLY_UNITS` | Friendly units that are not yours. |
| `COMBATLOG_FILTER_HOSTILE_PLAYERS` | Hostile units that a player controls. |
| `COMBATLOG_FILTER_HOSTILE_UNITS` | Hostile units that an NPC controls. |
| `COMBATLOG_FILTER_NEUTRAL_UNITS` | Neutral units that are not yours. |
| `COMBATLOG_FILTER_UNKNOWN_UNITS` | No unit: the flags of an event with no source or no target. |
| `COMBATLOG_FILTER_EVERYTHING` | All units. |

```lua
-- Your own damage.
CombatLogResetFilter()
CombatLogAddFilter("SWING_DAMAGE,SPELL_DAMAGE,SPELL_PERIODIC_DAMAGE", COMBATLOG_FILTER_MINE)
```

The filters stay after `/reload`. They are removed when you log out.

## `CombatLog_Object_IsA(flags, mask)`

Returns `1` when `flags` match `mask` by the rule of
[`CombatLogAddFilter`](#combatlogaddfilterevents--source--dest--spell--combatlogresetfilter).
Otherwise, returns nil.

```lua
if CombatLog_Object_IsA(sourceFlags, COMBATLOG_FILTER_ME) then
    -- The source is you.
end
```

## Kept entries

The combat log keeps each event as an entry, oldest first. An entry older
than the retention time is removed when a new entry comes. The entries stay
after `/reload`. They are removed when you log out.

| Function | Description |
|---|---|
| `CombatLogGetRetentionTime()` | Returns the retention time, in seconds. The default is 300. |
| `CombatLogSetRetentionTime(seconds)` | Sets the retention time. The `combatLogRetentionTime` CVar keeps the value. |
| `CombatLogGetNumEntries([ignoreFilter])` | Returns the number of entries that match the filter. With `ignoreFilter`, returns the number of all entries. |
| `CombatLogSetCurrentEntry(index [, ignoreFilter])` | Selects an entry. Index 1 is the oldest entry that matches the filter. Index 0 is the newest, and -1 is the entry before it. Returns `1` when the entry exists, else nil. |
| `CombatLogAdvanceEntry(count [, ignoreFilter])` | Moves the selection by `count` entries that match the filter. A negative count moves to older entries. Returns `1` when an entry is selected, else nil. |
| `CombatLogGetCurrentEntry()` | Returns the values of the selected entry, in the same layout as `CombatLogGetCurrentEventInfo`. Returns nothing when no entry is selected. |
| `CombatLogClearEntries()` | Removes all entries. |

When the selected entry is removed, the selection moves to the next entry.

`CombatLogAdvanceEntry` counts the selected entry when it matches the
filter. Thus, after `CombatLogSetCurrentEntry(1)`, a count of 1 moves to the
second entry that matches.

```lua
-- Print the last 5 entries.
if CombatLogSetCurrentEntry(-4) then
    repeat
        local timestamp, subevent, _, _, sourceName = CombatLogGetCurrentEntry()
        print(subevent, sourceName)
    until not CombatLogAdvanceEntry(1)
end
```

## Combat log file (`advancedCombatLogging`)

When combat logging is on (`/combatlog` or `LoggingCombat(true)`), the
client writes two files in the `Logs` folder:

- `WoWCombatLog.txt` keeps the chat-text lines of the client, for the log
  readers that parse them.
- `WoWCombatLog-MMDDYY_HHMMSS.txt` is a new file each time that logging
  starts. The name has the local time of the start.

The `classicCombatLogging` setting controls the second file. It is `1` by
default. When you set it to `0`, combat logging writes only
`WoWCombatLog.txt`. When you set it while combat logging is on, the second
file stops, or a new one starts. This setting is a ClassicAPI extension.

In the Settings window, the Combat Log File menu in the Network category sets
`classicCombatLogging`, `advancedCombatLogging` and
`advancedCombatLoggingMovement` together:

| Choice | `classicCombatLogging` | `advancedCombatLogging` | `advancedCombatLoggingMovement` |
|---|---|---|---|
| Off | `0` | `0` | `0` |
| Standard | `1` | `0` | `0` |
| Advanced Combat Logging | `1` | `1` | `0` |
| Advanced, with Movement | `1` | `1` | `1` |

The second file has the layout of the Classic Era combat log
(`COMBAT_LOG_VERSION` 9), so tools that read Era logs can read it. Each line
has a time stamp and one event, with GUIDs, names, flags and the values of
the event. The file also has these lines:

| Line | When |
|---|---|
| `COMBAT_LOG_VERSION` | At the start, after each loading screen, and each time that you set `advancedCombatLogging`. |
| `ZONE_CHANGE` | After each `COMBAT_LOG_VERSION` line, and when you go into a new zone. |
| `MAP_CHANGE` | After each `ZONE_CHANGE` that follows a `COMBAT_LOG_VERSION` line, and when the world map that you are on changes. The line has the Classic Era map ID, the name and the world bounds of the map. In an instance with no map of its own, there is no line. |
| `ENCOUNTER_START`, `ENCOUNTER_END` | When the group starts and ends a fight with a boss: a world boss, or a creature on the [boss list](Instance.md#c_instanceencounteraddbosscreatureidcreatureid--c_instanceencounterremovebosscreatureidcreatureid--c_instanceencountergetbosscreatureids). The encounter ID is the creature ID of the boss. |
| `COMBATANT_INFO` | For each group member, after an `ENCOUNTER_START`. Stats are known only for you. On Turtle WoW, talents are also known for the group members that sent them. |
| `EMOTE` | When a boss sends a raid boss emote: the boss, its target, and the text as the chat frame shows it. The boss GUID is `0000000000000000` when no unit in view has its name, or more than one does. Monster emotes and yells are not logged. |

The `advancedCombatLogging` setting adds more data to most damage, heal,
power and cast lines: the health, the power, the position, the facing and the
level of a unit. The map ID in this data is the ID of the map that you are
on, as in the last `MAP_CHANGE` line. It is `0` in an instance with no map of
its own. It also adds a `SWING_DAMAGE_LANDED` line after each
`SWING_DAMAGE` line. The setting is `0` by default.

The health of a player is a percent of 100, and the health of a creature is
in hit points. The level of a player is the average item level of the
player.

## `COMBATANT_INFO` line

After each `ENCOUNTER_START`, the file has one `COMBATANT_INFO` line for you
and one for each group member in view. A group member that is out of view
gets no line. The line has the layout of the Classic Era line:

```
COMBATANT_INFO,playerGUID,faction,strength,agility,stamina,intellect,spirit,
  (15 zeros),armor,0,(talents),(),[gear],[auras],0,0,()
```

The values, in their order:

| Value | Contents |
|---|---|
| `playerGUID` | The player, for example `Player-0-0000ABCD`. |
| `faction` | `0` Horde, `1` Alliance. |
| `strength`, `agility`, `stamina`, `intellect`, `spirit` | The stats of the player. Known only for you. Other players get `0`. |
| 15 values | Always `0`. |
| `armor` | The armor of the player. Known only for you. Other players get `0`. |
| next value | Always `0`. |
| `(talents)` | The talent points in each of the three trees, for example `(31,20,0)`. On Turtle WoW, while combat logging is on, your client asks each group member for their talents. It asks again after each encounter. A player that did not send them gets `(0,0,0)`. On other servers, only your talents are known. |
| `()` | Always empty. |
| `[gear]` | 19 items, one for each equipment slot, from slot 1 (head) to slot 19 (tabard). |
| `[auras]` | The helpful auras on the player. |
| `0,0,()` | Always these values. |

Each gear item has this layout:

```
(itemID,itemLevel,(permanentEnchant,temporaryEnchant,0),(),())
```

- When the item has no enchant, the enchant group is `()`.
- An empty slot is `(0,0,(),(),())`.
- `itemLevel` is `0` when your client does not have the data of the item
  yet. The client then gets the data from the server, and the next
  `COMBATANT_INFO` line has the item level.
- The gear of other players is known, with both enchants.

The auras are a flat list of three values for each aura:
`casterGUID,spellID,1`. The caster is `0000000000000000` when it is not
known. The list has all the helpful auras on the player. A Classic Era log
lists only some auras, for example world buffs.

```
[(19019,80,(1900,0,0),(),()),(0,0,(),(),()), ...]
[Player-0-0000ABCD,10938,1,0000000000000000,25661,1]
```

## Movement file (`advancedCombatLoggingMovement`)

The `advancedCombatLoggingMovement` setting writes a second file,
`WoWMovementLog-MMDDYY_HHMMSS.txt`, next to the combat log file. The two
files have the same name time. The setting has an effect only while
`classicCombatLogging` and `advancedCombatLogging` are on. It is `0` by
default. In the Settings window, the Combat Log File menu sets it. This is a
ClassicAPI extension.

The file has each movement that the client gets from the server, and each
movement of your character:

| Line | Data |
|---|---|
| `GAME_TIME` | The time of day of the game, which lights the world, and how fast it goes. A line comes after each loading screen, and when the server changes the time. |
| `UNIT_MOVE` | A move of a player: start, stop, turn, jump, heartbeat and more, with the position and the movement flags. |
| `UNIT_SPEED` | A new speed of a unit. |
| `MONSTER_MOVE`, `MONSTER_STOP` | A path that the server moves a creature on, with its points and its time. |
| `UNIT_INFO` | What a unit looks like when it comes into view, and each time that this changes: its display, mount, scale, stand state, sheath state and held items. |
| `PLAYER_INFO` | The body of a player and what it wears: race, sex, appearance, the 19 visible items with their enchants, and the tabard emblem of its guild. It also has the guild of the player (the guild name, the rank name and the rank number) and the name of the player with its PvP rank title. Your client asks the server for a guild that it does not know, and the next line has the names. |
| `UNIT_CAST` | Each time that a unit starts or stops a cast or a channel: the spell that it casts and its cast time, and the spell that it channels. |
| `UNIT_STATE` | Each time that the target, the owner, the unit flags, the level, the faction, the melee victim, the dynamic flags or the reaction of a unit changes. The owner is the master of a pet, a guardian or a totem, or the controller of a charmed unit. The reaction and the selection color are as you saw them when you recorded the log. |
| `UNIT_POWER` | Each time that the health or the power of a unit changes. |
| `UNIT_AURAS` | The auras of a unit when it comes into view: the spell, harmful or helpful, and the stacks of each aura. After that, a new line comes only for a change that the combat log does not show, for example a mount aura or the auras that a unit loses when it dies. |
| `UNIT_NAME` | The name that your client has for a player, a pet, or a creature. With it, a log that is read on a different computer still has the names. |
| `UNIT_GONE` | A unit that went out of view. |
| `GAMEOBJECT_INFO` | A game object, such as a door, a chest, a trap or a portal, when it comes into view and each time that it changes: its owner, display, type, state, flags, position, rotation, scale and name. |
| `DYNAMICOBJECT_INFO` | The area that a spell such as Blizzard leaves on the ground, when it comes into view: its caster, spell, radius and position. |
| `OBJECT_GONE` | A game object or a ground area that went out of view. |

The replay functions read this file. A movement file from an earlier
ClassicAPI version does not load, because its lines have a different
layout.
