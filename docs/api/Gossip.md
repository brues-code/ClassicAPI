# Gossip

`C_GossipInfo.*` reads the gossip window of an NPC: its text, options and
quests. The text and quest functions also read the quest greeting window.
That is the window of an NPC that has quests but no gossip menu
(`QUEST_GREETING`). A quest greeting window has no options.

The `icon` field of an option is the icon type that the server sends. The
default types show these textures, at
`Interface\GossipFrame\<Type>GossipIcon`:

| Value | Type | Value | Type |
|------:|:-----|------:|:-----|
| `0` | Gossip       | `6`  | Banker       |
| `1` | Vendor       | `7`  | Petition     |
| `2` | Taxi         | `8`  | Tabard       |
| `3` | Trainer      | `9`  | BattleMaster |
| `4` | Healer       | `10` | Auctioneer   |
| `5` | Binder (innkeeper) | | |

A server can send more types after `10`. The field gives them without
change.

## `C_GossipInfo.GetText()`

Returns the greeting text of the NPC. For a gossip window, it is the same
value that `GetGossipText()` returns. The text stays after the window
closes. While the text of the next NPC loads, the function returns the
previous text. For a quest greeting window, it is the same value that
`GetGreetingText()` returns.

```lua
print(C_GossipInfo.GetText())
```

## `C_GossipInfo.GetOptions()`

Returns an array of option tables in display order. The array is empty when
no gossip window is open. Each table contains:

| Field                        | Type    | Notes |
|------------------------------|---------|-------|
| `gossipOptionID`             | number  | The option ID that the server sends. `C_GossipInfo.SelectOption` takes this ID. |
| `name`                       | string  | The text of the option. |
| `icon`                       | number  | The icon type. See the table above. It is not a file ID. |
| `status`                     | number  | Always `Enum.GossipOptionStatus.Available`. |
| `flags`                      | number  | Always `0`. |
| `selectOptionWhenOnlyOption` | boolean | Always `false`. |
| `orderIndex`                 | number  | The 1-based position in the list. `C_GossipInfo.SelectOptionByIndex` and `SelectGossipOption` take this index. |

`spellID`, `overrideIconID` and `failureDescription` are always nil.

```lua
for _, opt in ipairs(C_GossipInfo.GetOptions()) do
    print(opt.gossipOptionID, opt.name, "icon", opt.icon)
end
```

## `C_GossipInfo.GetAvailableQuests()` / `C_GossipInfo.GetActiveQuests()`

`GetAvailableQuests` returns the quests that the NPC offers.
`GetActiveQuests` returns the quests that the NPC can take back, complete or
not. Each list is in display order. For a gossip window, it holds the same
quests as `GetGossipAvailableQuests()` or `GetGossipActiveQuests()`. For a
quest greeting window, it holds the quests of that window. The list is empty
when neither window is open. Each table contains:

| Field         | Type    | Notes |
|---------------|---------|-------|
| `questID`     | number  | The quest ID. |
| `title`       | string  | The quest title. |
| `questLevel`  | number  | The quest level. |
| `isTrivial`   | boolean | `true` when the quest is gray: the player level is more than `GetQuestGreenRange()` above the quest level. |
| `isComplete`  | boolean | Active quests only. `true` when the quest is ready to turn in. nil on an available quest. |
| `questInfoID` | number  | The quest type (Group, Dungeon, Raid and more), from the quest data. `0` when the quest data is not loaded. |
| `frequency`   | number  | Always `0` (`Enum.QuestFrequency.Default`). |
| `repeatable`  | boolean | Always `false`. |
| `isLegendary` | boolean | Always `false`. |
| `isIgnored`   | boolean | Always `false`. |
| `isImportant` | boolean | Always `false`. |
| `isMeta`      | boolean | Always `false`. |

## `C_GossipInfo.GetNumOptions()` / `GetNumAvailableQuests()` / `GetNumActiveQuests()`

Return the number of entries in the three lists above. Each is `0` when the
window of its list is not open.

## `C_GossipInfo.SelectOption(gossipOptionID[, text, confirmed])` / `SelectOptionByIndex(orderIndex[, text, confirmed])`

Select a gossip option. `SelectOption` finds the option by its
`gossipOptionID`. `SelectOptionByIndex` finds the option by its
`orderIndex`. Both send the same request to the server as
`SelectGossipOption`. They return nothing.

`text` is the code for an option that asks for one. It is the text that the
player types in the `GOSSIP_ENTER_CODE` dialog. `confirmed` has no effect.

When no gossip window is open, or no option has that ID or index, the
functions do nothing.

## `C_GossipInfo.SelectAvailableQuest(questID)` / `C_GossipInfo.SelectActiveQuest(questID)`

Select a quest by its `questID`. `SelectAvailableQuest` looks in the
`GetAvailableQuests` list. `SelectActiveQuest` looks in the
`GetActiveQuests` list. For a gossip window, they send the same request as
`SelectGossipAvailableQuest` or `SelectGossipActiveQuest`. For a quest
greeting window, they send the same request as `SelectAvailableQuest` or
`SelectActiveQuest`. They return nothing.

When neither window is open, or the list has no quest with that ID, the
functions do nothing.

## `C_GossipInfo.CloseGossip()`

Closes the gossip window. Same as `CloseGossip`. Returns nothing.

## `C_GossipInfo.ForceGossip()` / `GetCompletedOptionDescriptionString()` / `GetCustomGossipDescriptionString()`

`ForceGossip` always returns `false`. The two description functions always
return nil.

## `C_GossipInfo.GetFriendshipReputation(friendshipFactionID)` / `GetFriendshipReputationRanks(friendshipFactionID)`

The client has no friendship factions.

`GetFriendshipReputation` returns nothing when `friendshipFactionID` is `0`
or less. For other IDs, it returns this table:

| Field                 | Value |
|-----------------------|-------|
| `friendshipFactionID` | `0` |
| `standing`            | `0` |
| `maxRep`              | `0` |
| `text`                | `""` |
| `texture`             | `0` |
| `reaction`            | `""` |
| `reactionThreshold`   | `0` |

`name` and `nextThreshold` are nil.

`GetFriendshipReputationRanks` returns `{ currentLevel = 0, maxLevel = 0 }`.

```lua
local info = C_GossipInfo.GetFriendshipReputation(factionID)
if info and info.friendshipFactionID > 0 then
    -- a friendship faction
end
```

## `C_GossipInfo.GetPoiForUiMapID(uiMapID)`

Returns the ID of the gossip point of interest, or nil. Some gossip options
add this marker to the map, for example the directions that a city guard
gives. There is only one marker at a time, and its ID is always `1`.

The function returns the ID when the map `uiMapID` is on the same continent
or instance as the marker. The marker does not have to be inside that map.
The function returns nil when there is no marker.

The marker goes away when the player comes within 10 yards of it, or 8
minutes after it was added.

## `C_GossipInfo.GetPoiInfo(uiMapID, gossipPoiID)`

Returns a table that describes the gossip point of interest on the map
`uiMapID`, or nil. It returns nil when `GetPoiForUiMapID` returns nil, when
`gossipPoiID` is not the ID of the marker, and when the marker is outside
the map.

| Field          | Type    | Description |
|----------------|---------|-------------|
| `name`         | string  | The name of the location, for example `"Stormwind Bank"`. |
| `textureIndex` | number  | The icon index. It is the same index that `GetMapLandmarkInfo` returns for this marker. |
| `position`     | vector2 | The position on the map, from 0 to 1 on each axis. |
| `inBattleMap`  | boolean | A flag that the server sends with the marker. |

```lua
local mapID = C_Map.GetBestMapForUnit("player")
local poiID = C_GossipInfo.GetPoiForUiMapID(mapID)
local info = poiID and C_GossipInfo.GetPoiInfo(mapID, poiID)
if info then
    print(info.name, info.position:GetXY())
end
```

## `Enum.GossipOptionStatus`

The values of the `status` field of an option.

| Field | Value |
|---|---|
| `Available` | 0 |
| `Unavailable` | 1 |
| `Locked` | 2 |
| `AlreadyComplete` | 3 |

Every option is `Available`.

## `GetNumGossipAvailableQuests()` / `GetNumGossipActiveQuests()`

Returns the number of quests that `GetGossipAvailableQuests()` /
`GetGossipActiveQuests()` return. Each quest is one (title, level) pair, so
the count always agrees with the list. These functions count quests in
gossip menus only. For a questgiver that has no gossip menu, use
`GetNumAvailableQuests()` / `GetNumActiveQuests()`.

```lua
local quests = { GetGossipAvailableQuests() }
for i = 1, GetNumGossipAvailableQuests() do
    local title, level = quests[i * 2 - 1], quests[i * 2]
end
```

## `GetNumGossipOptions()`

Returns the number of options that `GetGossipOptions()` returns. Each
option is one (text, type) pair, so the count always agrees with the list.

```lua
local options = { GetGossipOptions() }
for i = 1, GetNumGossipOptions() do
    local text, gossipType = options[i * 2 - 1], options[i * 2]
end
```
