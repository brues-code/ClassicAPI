# LootHistory

The `C_LootHistory` namespace gives the history of group-loot rolls. Each item
in the history has the vote and roll of each player, and the winner.

The history records rolls only while you are in a party or a raid. When a roll
starts, its item goes to the front of the history. The item has a player list
with each member of your group at that time. When the same loot slot starts a
new roll, the new item replaces the old item.

The history keeps 10 items. When a roll starts, items after the first 10 are
removed if they are older than 600 seconds.
[`C_LootHistory.SetExpiration`](#c_loothistorysetexpirationnumitemstosave-secondstosave)
changes these two values. The history stays through `/reload` and is empty
after a logout. `C_LootHistory.Clear()` makes it empty at any time.

The `LOOT_HISTORY_ROLL_CHANGED`, `LOOT_HISTORY_ROLL_COMPLETE`,
`LOOT_HISTORY_FULL_UPDATE`, and `LOOT_HISTORY_AUTO_SHOW` events tell you when
the history changes. Refer to
the
[Events](Events.md#loot_history_roll_changed--loot_history_roll_complete--loot_history_full_update--loot_history_auto_show-events)
section.

## `C_LootHistory.GetNumItems()`

Returns the number of items in the history.

## `C_LootHistory.GetItem(itemIdx)`

`itemIdx` starts at `1`. The newest item is `1`. Returns
`rollID, itemLink, numPlayers, isDone, winnerIdx, isMasterLoot, isCurrency`:
- `rollID` — the ID of the roll. It is the same `rollID` that
  `START_LOOT_ROLL` gives. The `itemIdx` of an item changes when items are
  added or removed. The `rollID` does not change. Use it as the key for data
  about a row, for example "this row is expanded".
- `itemLink` — the item link, with the random suffix of the item. `nil` while
  the data of the item is not loaded. `LOOT_HISTORY_FULL_UPDATE` fires when
  the data arrives.
- `numPlayers` — the number of players in the list for this item.
- `isDone` — `true` when the item has a winner, or when all players passed.
- `winnerIdx` — the player index of the winner, for
  `C_LootHistory.GetPlayerInfo(itemIdx, winnerIdx)`. `nil` while the roll is
  open, and when all players passed.
- `isMasterLoot` — always `false`.
- `isCurrency` — always `false`.

Returns nothing when `itemIdx` is out of range.

## `C_LootHistory.GetPlayerInfo(itemIdx, playerIdx)`

Both indexes start at `1`. While the roll is open, the players are in group
order. When the roll is complete, the order is: the winner, then need, greed,
and pass, then the highest roll. Returns
`name, class, rollType, roll, isWinner, isMe`:
- `name` — the name of the player, as `Name-Realm` for a player from a
  different realm. `nil` when the name is not known.
- `class` — the class token (`"WARRIOR"`, `"MAGE"`, and more) for
  `RAID_CLASS_COLORS`. `nil` when the name is not known.
- `rollType` — `0` = pass, `1` = need, `2` = greed. `nil` while the roll is
  open and the player did not vote. When the roll is complete, a player who
  did not vote has `0`.
- `roll` — the dice roll, `1` to `100`. `nil` while the roll is open. Also
  `nil` when the player has no roll. For example, a player who passed has no
  roll.
- `isWinner` — `true` when this player won the item.
- `isMe` — `true` when this player is you.

Returns nothing when `itemIdx` or `playerIdx` is out of range.

## `C_LootHistory.SetExpiration(numItemsToSave, secondsToSave)`

Sets how many items the history keeps, and for how long. When a roll starts,
items after the first `numItemsToSave` are removed if they are older than
`secondsToSave`. This function also removes those items immediately. The
defaults are `10` and `600`.

## `C_LootHistory.GetExpiration()`

Returns `numItemsToSave, secondsToSave`, the values that
`C_LootHistory.SetExpiration` set.

## `C_LootHistory.CanMasterLoot(itemIdx, playerIdx)` / `C_LootHistory.GiveMasterLoot(itemIdx, playerIdx)`

No item in the history comes from master loot. `CanMasterLoot` always returns
nothing, and `GiveMasterLoot` does nothing.

## `C_LootHistory.Clear()`

Clears the history. Returns nothing. A ClassicAPI extension, for a "clear
history" button. Fires `LOOT_HISTORY_FULL_UPDATE`, so an open display shows
the empty history.
