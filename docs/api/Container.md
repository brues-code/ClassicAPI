# Container

## `C_Container.GetContainerItemID(bagIndex, slotIndex)`

Returns the itemID at the given bag/slot, or `nil` if the slot is empty
or the indices are out of range. Positional-arg form of the same
lookup `C_Item.GetItemID({bagID=B, slotIndex=S})` performs.

- `bagIndex = 0` — the player's main backpack.
- `bagIndex = 1..4` — the player's equipped bag slots.
- `slotIndex` — 1-based, capped at the bag's actual slot count. An
  out-of-range slot returns nil.

```lua
for slot = 1, 16 do
    local id = C_Container.GetContainerItemID(0, slot)
    if id then
        local _, type, subtype = C_Item.GetItemInfoInstant(id)
        -- ...
    end
end
```

## `C_Container.GetContainerItemInfo(containerIndex, slotIndex [, buf])`

Returns a `ContainerItemInfo` table for the item in the given bag slot, or
`nil` if the slot is empty / the indices are out of range. The
structured-table form of the flat global `GetContainerItemInfo`, which
only returned `texture, itemCount, locked, quality, readable`.

- `containerIndex = 0` — main backpack; `1..4` — equipped bag slots.
- `slotIndex` — 1-based.
- `buf` — optional table (ClassicAPI extension). When you give a table,
  the function writes the fields into it and returns it, instead of a new
  table. It clears the fields that the item does not have. For an empty
  slot, it returns `nil` and does not change the table.

A bag addon that reads every slot on each `BAG_UPDATE` can give the same
`buf` to each call. Then the calls do not make a new table each time.

Table fields:

| Field | Type | Notes |
|-------|------|-------|
| `iconFileID` | string | Icon **path** (no fileID system here, same as `GetItemIcon`). Absent if the item's static data isn't cached yet. |
| `stackCount` | number | Current stack size. |
| `isLocked` | boolean | Item is in a pending transaction (pickup/trade/mail in flight). |
| `quality` | number\|nil | `Enum.ItemQuality` (0=Poor … 5=Legendary); `nil` until the item is cached. |
| `isReadable` | boolean | Has readable page text (books/letters). |
| `hasLoot` | boolean | Static LOOTABLE flag (best-effort — post-loot emptiness can't be tracked client-side). |
| `hyperlink` | string | Fully-decorated per-instance item link (enchant + random suffix), same as `GetContainerItemLink`. |
| `isFiltered` | boolean | `true` when a bag search is active and the item does not match it. See [`C_Container.SetItemSearch`](#c_containersetitemsearchsearchstring). |
| `hasNoValue` | boolean | `true` when the item's vendor sell price is 0. |
| `itemID` | number | Item ID. |
| `isBound` | boolean | Soulbound. |
| `itemName` | string | Per-instance decorated display name (falls back to the base name). |

Live per-instance fields (`stackCount`, `isLocked`, `isBound`, `itemID`,
`hyperlink`) are always present; cache-derived fields (`iconFileID`,
`quality`, `hasLoot`, `hasNoValue`, `itemName`) are omitted/`nil` until the
item's static data arrives (listen for `GET_ITEM_INFO_RECEIVED`). Passive —
does not warm the item cache.

```lua
local info = C_Container.GetContainerItemInfo(0, 1)
if info then
    print(info.itemName, info.stackCount, info.quality, info.hyperlink)
end

-- One table for the whole backpack:
local buf = {}
for slot = 1, GetContainerNumSlots(0) do
    if C_Container.GetContainerItemInfo(0, slot, buf) then
        -- buf holds this slot's item until the next call
    end
end
```

## `C_Container.SetItemSearch(searchString)`

Sets the text of the bag search. The bags, the bank, and the keyring all
use the same search. An empty string clears the search.

When the search changes, the `INVENTORY_SEARCH_UPDATE` event fires. If
the new text gives the same search, the event does not fire. For example,
"Potion" after "potion" does not fire it.

An item matches the search when the search text is part of one of these:

- the name of an equipment set that holds the item
- the full name of the item, with its random suffix ("of the Owl")
- the subclass name of the item, for example "Bow" or "Cloth"
- the name of its equip slot, for example "Head" or "Two-Hand"

An item that does not match has `isFiltered = true` in
[`C_Container.GetContainerItemInfo`](#c_containergetcontaineriteminfocontainerindex-slotindex--buf).

Rules of the match:

- The search ignores case. On French, German, Spanish, and Russian
  clients, it also ignores accents: "epee" matches "Épée".
- Cloaks do not match their subclass name ("Cloth").
- Axes, maces, polearms, swords, staves, fist weapons, daggers, and spears
  do not match their subclass name. A search for "sword" finds a sword
  only when its name contains "sword". The equip slot name ("One-Hand",
  "Two-Hand") still matches.
- The equipment set match uses the item that was saved in the set.
  Another copy of the same item does not match.
- If the data of an item is not in the cache yet, the item matches.
- When the data of an item arrives later, no event fires. Read
  `isFiltered` again on `BAG_UPDATE` and on `INVENTORY_SEARCH_UPDATE`.
- The search stays after `/reload`. A logout clears it.

```lua
-- In the OnTextChanged script of a search box:
C_Container.SetItemSearch(this:GetText())
```

## `C_Container.IsContainerFiltered(containerIndex)`

Returns `true` when a bag search is active and no item in the container
matches it. Returns `false` when no search is active. A bag addon can use
this to dim a bag button.

- `containerIndex` — `0` backpack, `1..4` bags, `-1` bank, `5..10` bank
  bags, `-2` keyring.

When a search is active, these also return `true`:

- an empty bag
- an index that is not a container
- the bank and the bank bags while the bank is closed

```lua
for bag = 0, 4 do
    print(bag, C_Container.IsContainerFiltered(bag))
end
```

## `C_Container.HasContainerItem(bagIndex, slotIndex)`

Returns `true` if the given bag slot currently holds an item, `false`
otherwise (empty slot or out-of-range indices). The occupancy sibling of
`GetContainerItemID` — same slot resolution, but a plain presence check.

- `bagIndex = 0` — the player's main backpack; `1..4` — equipped bag slots.
- `slotIndex` — 1-based.

Presence only: it does **not** require the item's static data to be cached,
so it returns `true` for a just-looted item even before `GetContainerItemID`
/ `GetItemInfo` resolve for it.

```lua
if C_Container.HasContainerItem(0, 1) then
    -- backpack slot 1 is occupied
end
```

## `GetItemCooldown(itemInfo)` / `C_Container.GetItemCooldown(itemID)`

Returns `(startTime, duration, enable)` for the cooldown of the
spell triggered by the item's ON_USE effect. Direct-by-ID variant of
the stock `GetContainerItemCooldown(bag, slot)` — no slot reference
required.

```lua
-- Hearthstone (6948), right after using it:
/dump GetItemCooldown(6948)
-- 732120.014, 3600, 1  (startTime in GetTime() seconds, 60 min duration, ready)

-- Item with no ON_USE effect (or invalid itemID) returns all zeros.
/dump GetItemCooldown(2589)   -- Linen Cloth → 0, 0, 0
```

| Field | Notes |
|-------|-------|
| `startTime` | `GetTime()`-compatible seconds when the cooldown started. `0` if no cooldown. |
| `duration` | Cooldown length in seconds. `0` if no cooldown. |
| `enable` | `1` for "ready or counting down" (normal state); `0` for "used but cooldown hasn't started yet" (the potion-in-combat case). |

**Input shapes**:

Both forms accept an itemID, an `item:N` string or chat link, or a
numeric string. `GetItemCooldown` also accepts the name of an item that
you carry (case does not matter). `C_Container.GetItemCooldown` does not
accept a name: it returns `0, 0, 0`. The retail documentation of
`C_Container.GetItemCooldown` says that it does not accept an item link,
but this version accepts one.

The cooldown is the cooldown of the item's ON_USE spell.

## `C_Container.GetContainerItemDurability(containerIndex, slotIndex)`

Bag/bank variant of [`GetInventoryItemDurability`](Item.md#getinventoryitemdurabilityinvslot).
Same `(current, maximum)` return shape and the same "nothing for items
without durability" rule.

```
current, maximum = C_Container.GetContainerItemDurability(containerIndex, slotIndex)
```

- `containerIndex = 0` — the player's main backpack.
- `containerIndex = 1..4` — the player's equipped bag slots.
- `containerIndex = -1, 5..11` — bank-frame slots, only addressable
  while the bank window is open.
- `slotIndex` — 1-based, capped at the bag's actual slot count.

```lua
for slot = 1, GetContainerNumSlots(0) do
    local cur, max = C_Container.GetContainerItemDurability(0, slot)
    if cur then
        -- item at backpack slot has durability
    end
end
```

The bag and slot arguments work the same as in
[`C_Container.GetContainerItemID`](#c_containergetcontaineritemidbagindex-slotindex).

## `C_Container.GetContainerItemRepairCost(containerIndex, slotIndex)`

Bag/bank variant of
[`GetInventoryItemRepairCost`](Item.md#getinventoryitemrepaircostinvslot).
Same `copperCost` single-int return and the same "0 for nothing to
repair" semantics.

```
copperCost = C_Container.GetContainerItemRepairCost(containerIndex, slotIndex)
```

`containerIndex` accepts the same values as
[`C_Container.GetContainerItemDurability`](#c_containergetcontaineritemdurabilitycontainerindex-slotindex)
(`0` = backpack, `1..4` = equipped bags, `-1`/`5..11` = bank, etc.).

```lua
for slot = 1, GetContainerNumSlots(0) do
    local cost = C_Container.GetContainerItemRepairCost(0, slot)
    if cost > 0 then
        -- broken/damaged item sitting in the backpack
    end
end
```

Useful for "repair only items above N copper" smart-repair logic
without scanning tooltips. A ClassicAPI extension.

## `C_Container.GetContainerItemCharges(containerIndex, slotIndex)`

Per-slot counterpart of
[`C_Item.GetItemCount`](Item.md#c_itemgetitemcountiteminfo-includebank-includeuses)'s
`includeCharges=true` mode — returns the total uses available in
*this single slot*, where `GetItemCount` totals the same value
across every matching slot.

```
uses = C_Container.GetContainerItemCharges(containerIndex, slotIndex)
```

`containerIndex` accepts the same values as
[`C_Container.GetContainerItemDurability`](#c_containergetcontaineritemdurabilitycontainerindex-slotindex)
(`0` = backpack, `1..4` = equipped bags, `-1`/`5..11` = bank, etc.).
`slotIndex` is 1-based.

Math is `stack * usesPerItem`, where `usesPerItem` is
`abs(SPELL_CHARGES[0])` for items with a negative charges field
(consume-on-use: wands, healthstones, mana gems, sapper charges)
and `1` for everything else. Worked examples:

| Slot contents | Stack | Raw charges | Returns |
|---|---:|---:|---:|
| Wand of Decay at 50 charges | 1 | -50 | **50** |
| Wand at 1 charge | 1 | -1 | **1** |
| Healthstone | 1 | -1 | **1** |
| Stack of 20 water | 20 | -1 | **20** |
| Stack of 5 mana potions | 5 | -1 | **5** |
| Hearthstone (cooldown-only) | 1 | 0 | **1** |
| Any other item in the slot | 1 | 0 | **1** |

Returns `nil` only when the slot is empty.

```lua
-- "how many charges does my wand have left?"
local charges = C_Container.GetContainerItemCharges(0, 1)
print("Wand charges remaining: " .. charges)

-- "how many drinks across the bags?"
local total = 0
for bag = 0, 4 do
    for slot = 1, GetContainerNumSlots(bag) do
        if C_Container.GetContainerItemID(bag, slot) == waterID then
            total = total + C_Container.GetContainerItemCharges(bag, slot)
        end
    end
end
```

A ClassicAPI extension (addons otherwise read charges off tooltip
text). Useful when you need a per-slot number rather than
`GetItemCount`'s rollup — e.g. to display "X charges" on the slot UI
for a wand without re-walking every other matching item.

## `C_Container.GetContainerNumFreeSlots(bagID)`

Returns the number of empty slots in a bag, and the bag family of that
bag. The bag family is a bitmask that shows which items the bag accepts.

```
numFreeSlots, bagFamily = C_Container.GetContainerNumFreeSlots(bagID)
```

- `bagID = 0`: the backpack. `bagFamily` is always `0`, because the
  backpack accepts all items.
- `bagID = 1..4`: the equipped bags.
- `bagID = -1`: the main bank. `bagFamily` is always `0`.
- `bagID = 5..10`: the bank bags.

The main bank and the bank bags are available only while the bank window
is open. If the bag is not there, the function returns only `0`, and
`bagFamily` is `nil`. This includes the keyring, an empty bag slot, and
the bank while the bank window is closed.

```lua
local free, bagFamily = C_Container.GetContainerNumFreeSlots(1)
if bagFamily == 0 then
    -- a general-purpose bag
end
```

> **Specialty bags report their family.** A Soul Bag reports `0x4`, a
> quiver reports `0x1`, and an ammo pouch reports `0x2`. These are the same
> values that [`C_Item.GetItemFamily`](Item.md#c_itemgetitemfamilyitem) gives for
> the bag and for the items that go in it. The Turtle bags (Meat, Fish,
> Leather, Mining) use `0x200` to `0x1000`. These bits have a different
> meaning in other clients. See the `GetItemFamily` family table.

> **The encoding.** `bagFamily` is a bitmask (`1 << (familyID - 1)`), so
> you can use `bit.band` to compare it with a value from
> [`C_Item.GetItemFamily`](Item.md#c_itemgetitemfamilyitem).

## `C_Container.GetContainerFreeSlots(bagID)`

Returns which slots in a bag are empty, as a table of slot numbers in
ascending order.

```
freeSlots = C_Container.GetContainerFreeSlots(bagID)
```

- `bagID` takes the same values as
  [`C_Container.GetContainerNumFreeSlots`](#c_containergetcontainernumfreeslotsbagid).
  The main bank and the bank bags are available only while the bank
  window is open.
- If the bag is not there, the call returns nothing.

A full bag returns an empty table. A bag that is not there returns
nothing at all, so an empty table and a missing bag stay easy to tell
apart:

```lua
local freeSlots = C_Container.GetContainerFreeSlots(bagID)
if freeSlots then
    for _, slot in ipairs(freeSlots) do
        -- slot is empty
    end
end
```

Use [`C_Container.GetContainerNumFreeSlots`](#c_containergetcontainernumfreeslotsbagid)
when you only need how many there are.

## `C_Container.GetContainerItemQuestInfo(containerIndex, slotIndex)`

Returns the quest state of one bag slot, as a single table.

```
questInfo = C_Container.GetContainerItemQuestInfo(containerIndex, slotIndex)
```

The table holds three fields:

- `isQuestItem` — `true` when the item is a quest item.
- `questID` — the quest the item begins, or `nil` when it begins no
  quest.
- `isActive` — `true` when the quest in `questID` is already in the
  player's quest log.

`questID` is the quest the item *starts*, not a quest the item counts
towards. Together the three fields say which marker a bag button should
show: a `questID` the player has not accepted yet takes the exclamation
mark, and either an accepted `questID` or a plain quest item takes the
question-mark border.

```lua
local questInfo = C_Container.GetContainerItemQuestInfo(bag, slot)
if questInfo.questID and not questInfo.isActive then
    -- this item starts a quest the player has not picked up
elseif questInfo.questID or questInfo.isQuestItem then
    -- quest-related item
end
```

The table always comes back, so the fields are safe to read directly. An
empty slot reports `isQuestItem = false`, no `questID`, and
`isActive = false`.

> **The first read of an item can be blank.** An item whose data has not
> arrived from the server yet reports the empty answer above, and asks
> for that data. Read it again after `GET_ITEM_INFO_RECEIVED` or the next
> `BAG_UPDATE` and it will be right.

## `C_Container.GetContainerItemEquipmentSetInfo(containerIndex, slotIndex)`

Returns whether the item in a bag slot belongs to an equipment set, and
the names of the sets it belongs to.

```
inSet, setList = C_Container.GetContainerItemEquipmentSetInfo(containerIndex, slotIndex)
```

- `inSet` — `true` when the item is part of at least one equipment set.
- `setList` — the set names, in the order the sets are stored, joined
  with `PLAYER_LIST_DELIMITER` (`", "` in English). `nil` when the item
  is in no set.

```lua
local inSet, setList = C_Container.GetContainerItemEquipmentSetInfo(bag, slot)
if inSet then
    GameTooltip:AddLine("Equipment Sets: " .. setList)
end
```

The match is on the exact item, not on the kind of item. An equipment
set remembers the individual item that was saved into it, so a second
copy of the same item in another slot reports `false` while the saved
one reports `true`. Reorganising your bags does not change the answer:
the item keeps its identity wherever it is stored.

An empty slot, and a slot in a bag you do not have, both report
`false`.

## `C_Container.CalculateTotalNumberOfFreeBagSlots()`

Returns the total number of free slots across the player's
**general-purpose** bags: the backpack, plus each equipped bag (1..4)
whose bag family is 0. Specialty bags (quivers, soul bags, herb bags, …) are
excluded, matching FrameXML's implementation:

```lua
local total = 0
for bag = 0, 4 do
    local free, family = C_Container.GetContainerNumFreeSlots(bag)
    if family == 0 then total = total + free end
end
-- total == C_Container.CalculateTotalNumberOfFreeBagSlots()
```

Takes no arguments.

> The result is the sum of the per-bag
> [`GetContainerNumFreeSlots`](#c_containergetcontainernumfreeslotsbagid)
> values for the bags whose bag family is 0.

## `C_Container.IsContainerItemOpenable(containerIndex, slotIndex)`

Positional-arg wrapper for [`C_Item.IsItemOpenable`](Item.md#c_itemisitemopenableitemlocation)
against a bag/slot pair. Same `(isOpenable, canOpen)` tuple — see
the linked section for full semantics. Both returns are `nil` for
empty slots or items whose data hasn't been cached yet.

```lua
-- Sweep main backpack for openables
for slot = 1, GetContainerNumSlots(0) do
    if C_Container.IsContainerItemOpenable(0, slot) then
        -- ...
    end
end
```

Same cache-warming caveat as the underlying `C_Item.IsItemOpenable` —
a freshly-seen item may report `false` for one call while the client
waits for the server to send the item data. Bag-resident items are almost
always already cached.

## `C_Container.PlayerHasHearthstone()`

Returns the itemID of the hearthstone if one is in the player's bags,
or `nil` otherwise.

```
itemID = C_Container.PlayerHasHearthstone()
```

```lua
if C_Container.PlayerHasHearthstone() then
    -- player can hearth
end
```

**Match logic.** An item counts as a hearthstone if **either**:
1. Its itemID is `6948` (the standard Hearthstone — fast path, no
   cache lookup needed), **or**
2. Its on-use spell is spell `8690` (the "Hearthstone" cast itself).

Rule 2 lets custom servers (Turtle WoW, etc.) ship reskinned
hearthstone items with different itemIDs and still have them
recognized — as long as their on-use is the Hearthstone spell.
The return is the **actual matched itemID**, not a hardcoded
constant, so code that wants to do something with the found id
(`SetItemRef` for chat-linking, `GetItemInfo` for the item's
name, etc.) gets the right value for any variant.

> **Cache dependency for rule 2.** The on-use-spell check needs the
> item's data in the local item cache. Items in the player's bags are
> always cached, so the check is reliable here. Rule 1 (itemID
> equality) covers the short time at login before the cache is full.

The function searches bags 0..4 and returns the first match.

## `C_Container.UseHearthstone()`

Locates the hearthstone in bags and uses it. Returns `true` if the
hearthstone was found and the use call dispatched, `false` if no
hearthstone is in bags.

```
used = C_Container.UseHearthstone()
```

```lua
if not C_Container.UseHearthstone() then
    print("No hearthstone in bags!")
end
```

> **`true` doesn't guarantee the cast started.** The return means
> "a hearthstone was found and the function used it." Whether the cast actually starts depends
> on cooldown, combat, movement, etc. — same downstream rules as
> calling `UseContainerItem(bag, slot)` manually. If you need to
> know whether the hearth completed, listen for the appropriate cast
> events (`SPELLCAST_START` / `SPELLCAST_STOP`).

The function finds the hearthstone the same way as
`PlayerHasHearthstone`. It uses the item directly. The cursor mode
(repair, spell targeting, an item on the cursor) has no effect on it.

## `C_Container.SwapItems(srcBag, srcSlot, dstBag, dstSlot)`

Atomically swaps two bag slots on the server, no cursor involved.
Returns `true` on send, `false` for bad args (missing bag, out-of-range
slot, empty source).

```lua
-- Move slot 3 of bag 1 to slot 7 of the backpack
C_Container.SwapItems(1, 3, 0, 7)

-- Swap two backpack slots
C_Container.SwapItems(0, 1, 0, 2)
```

Bag IDs match the rest of `C_Container.*`:

- `0` — backpack
- `1..4` — equipped bags
- `-1` — main bank (24 slots; **requires the bank window to be open**)
- `5..10` — equipped bank bags (**requires the bank window to be open**)

Slots are 1-based. Both kinds of swap work:

- Same container (e.g. backpack ↔ backpack, bag1 ↔ bag1, bank ↔ bank).
- Cross-container (e.g. backpack ↔ bag1, bag2 ↔ bank, bank ↔ bank bag).

Destination empty becomes a move; destination occupied becomes an
atomic swap.

> **Bank slots require the bank window to be open.** The client does
> not know the bank contents before the first bank interaction. Until
> then, the function returns `false` for bank slots. Same constraint as
> `C_Container.GetContainerItemInfo` on bank IDs.

> **ClassicAPI-only.** There is no other direct swap-two-slots
> call — addons otherwise drive the cursor with two `PickupContainerItem`
> calls in sequence. This single-call form does not use the cursor
> (the same as the swaps of
> [`C_EquipmentSet.UseEquipmentSet`](EquipmentSet.md#c_equipmentsetuseequipmentsetsetid)).

Send is fire-and-forget. The server confirms with the normal
`BAG_UPDATE` event, or reports an inventory error. This call does not
wait for that round-trip.

## `C_Container.MoveItem(srcBag, srcSlot, dstBag, dstSlot, count)`

Atomic split-and-place: move exactly `count` items from src to dst,
no cursor involvement. Returns `true` on send, `false` on bad args
(missing bag, out-of-range slot, empty source, `count < 1`, or
`count > 255`).

```lua
-- Split 5 items off backpack slot 1 into backpack slot 2
C_Container.MoveItem(0, 1, 0, 2, 5)

-- Top up a partial stack by moving 3 items from another stack
C_Container.MoveItem(1, 4, 0, 7, 3)
```

Server semantics are all-or-nothing — there is no partial-move
form:

- `dst` empty → places `count` there (clean split).
- `dst` holds the same item & `dstCount + count ≤ maxStack` → merges
  `count` into dst.
- `dst` holds a different item, or the merge would overflow → server
  rejects entirely (source untouched, the server reports an inventory
  error).

Use this instead of `C_Container.SwapItems` when you want to
consolidate partial stacks — `SwapItems` swaps the whole slots, which
isn't what you want when both slots hold the same item but one has a
partial stack.

Bank IDs (`-1`, `5..10`) work here too with the same bank-window
constraint as `SwapItems`.

> **vs. the cursor approach.** There is no other direct one-call move —
> addons otherwise string `SplitContainerItem(bag, slot, count)` +
> `PickupContainerItem(dstBag, dstSlot)` together to drive the cursor.
> This function does the same two steps in one request to the server. It
> does not use the cursor.

Send is fire-and-forget (same as `SwapItems`).

## `C_Container.AutoStoreItem(srcBag, srcSlot [, dstBag])`

Moves an item and lets the server pick the destination slot. Returns
`true` on send, `false` for bad args (missing bag, out-of-range slot,
empty source, or a source and destination the call cannot serve).

The server does not just look for an empty slot. It first merges the
item into existing stacks of the same item, and splits it across
several of them when that is what fits. It places a remainder in a
free slot only if some is left over. So one call consolidates a
partial stack:

```lua
-- Two partial stacks of item 12662: slot 1 holds 5, slot 2 holds 3.
C_Container.AutoStoreItem(0, 2)
-- Slot 1 now holds 8, and slot 2 is empty.

-- Confine the item to bag 2
C_Container.AutoStoreItem(0, 5, 2)
```

`dstBag` says where you want the item, and defaults to `0`:

- `0` — anywhere in the main inventory that it fits. This means the
  whole inventory, not the backpack. The backpack cannot be named
  separately as a destination.
- `1..4` — that equipped bag only.
- `-1` — anywhere in the bank that it fits.

Deposits and withdrawals both work, and both merge on arrival:

```lua
-- Deposit, merging into stacks already in the bank
C_Container.AutoStoreItem(0, 3, -1)

-- Withdraw bank slot 5 back into the bags
C_Container.AutoStoreItem(-1, 5, 0)
```

A bank item always travels back to your bags, so you cannot ask for a
new slot inside the bank. These three combinations are accepted, and
every other pair returns `false`:

| Source | `dstBag` | Result |
|---|---|---|
| inventory | `0..4` | stays in the inventory |
| inventory | `-1` | goes to the bank |
| bank | `0` | comes back to the inventory |

To consolidate stacks inside the bank, use `C_Container.MoveItem` for
each pair. Individual bank bags (`5..10`) are not valid destinations.

Bank slots need the bank window open, the same as `SwapItems` and
`MoveItem`.

> **Prefer this over merging stacks yourself.** This call needs no
> stack-size lookup, because the server decides what fits. A merge you
> compute in Lua has to size each stack first with
> `C_Item.GetItemMaxStackSizeByID`, which returns `nil` until that
> item's data has arrived. A merge written that way silently skips any
> stack it cannot size.

There is no way to name the destination slot, which is the point of the
call. Use `C_Container.SwapItems` or `C_Container.MoveItem` when you
need to choose it.

Send is fire-and-forget (same as `SwapItems` and `MoveItem`).

## `C_Container.SortBags()`

Arranges the items in your bags. Takes no arguments and returns nothing.

The work spans several frames, because every item move is a request to
the server. A call made while a sort is still running is ignored, so a
held keybind cannot stack them up.

Partial stacks are combined first. Then items are placed in this order,
starting from the first slot:

1. Hearthstone
2. Weapons and armor
3. Consumables
4. Reagents
5. Trade goods
6. Quest items
7. Everything else, best quality first
8. Junk (gray items)

Junk fills from the last slot backward, so it collects away from
everything else. Within each group, items sort by type, then subtype,
then name. Fuller stacks come first, and then items with more charges
left, so a mana oil with 3 of 5 charges comes after the full ones.

Weapons and armor also sort by the slot that they go into. Weapons come
first: one-hand and two-hand, then ranged. Armor follows. Shields and
off-hand items come first, then head to feet, then neck, rings and
trinkets. For example, all helms sit together, and then all
shoulders. In one slot, items sort by subtype (cloth, leather, mail,
plate), then best quality first, then name.

A specialty bag keeps only what it accepts, so a quiver holds ammunition
and nothing else. Items that do not fit a specialty bag go to your
general bags.

```lua
C_Container.SortBags()
```

> **An item that is still loading stays put.** Until an item's data
> arrives from the server, it has no type, quality or name to group it
> by, and no max stack size. The sort does not move such an item or
> combine its stacks, and keeps other items out of its slot. Call
> `C_Container.SortBags()` again once the data arrives. This is most
> likely just after you log in.
>
> **A locked item stays put.** An item on the cursor, in the trade
> window, or in a move that the server has not answered yet is locked.
> The sort does not move it, and keeps other items out of its slot.
> While the sort runs, the items that it moves are locked, the same as
> an item that you drag by hand.

This order is ClassicAPI's own. To sort a different way, build it from
`C_Container.SwapItems`, `C_Container.MoveItem` and
`C_Container.AutoStoreItem`.

## `C_Container.SortBankBags()`

Arranges the items in your bank. Uses the same order as
`C_Container.SortBags()`. Takes no arguments and returns nothing.

Open the bank first. The server refuses bank moves while the bank is
closed, so a call made with the bank closed does nothing at all.

Only one sort runs at a time. A call made while a bag sort or another
bank sort is still running is ignored.

```lua
C_Container.SortBankBags()
```

Items that are still loading or locked stay put, as in
`C_Container.SortBags()`.

## `C_Container.GetSortBagsRightToLeft()` / `C_Container.SetSortBagsRightToLeft(enable)`

Sets which end of your bags a sort fills from. `Get` returns
`isEnabled`. `Set` returns nothing, and applies to the next sort rather
than re-sorting straight away.

When it is on, the sorted items start at the last slot of the last bag,
and junk collects at the first slot of the first bag. Both ends move
together, so junk stays at the opposite end from everything else.

```lua
C_Container.SetSortBagsRightToLeft(true)
C_Container.SortBags()
```

The setting is saved, so it survives logging out. It is stored as the
`sortBagsRightToLeft` console variable, which `GetCVar` also reads.

## `C_Container.GetBackpackAutosortDisabled()` / `C_Container.SetBackpackAutosortDisabled(disable)`

Keeps the backpack out of `C_Container.SortBags()`. `Get` returns
whether it is disabled. `Set` returns nothing, and applies to the next
sort rather than re-sorting straight away.

While it is on, a sort leaves every item in the backpack where it is and
arranges only the equipped bags.

```lua
C_Container.SetBackpackAutosortDisabled(true)
C_Container.SortBags() -- bags 1..4 only
```

The setting is saved for each character. It is stored as the
`backpackAutosortDisabled` console variable, which `GetCVar` also reads.

## `C_Container.GetBankAutosortDisabled()` / `C_Container.SetBankAutosortDisabled(disable)`

The same setting for the bank: it keeps the main bank container out of
`C_Container.SortBankBags()`, leaving only the bank bags to be arranged.

```lua
C_Container.SetBankAutosortDisabled(true)
C_Container.SortBankBags() -- bank bags only
```

The setting is saved for each character, as the `bankAutosortDisabled`
console variable.

## `C_Container.GetBagSlotFlag(bagIndex, flag)` / `C_Container.SetBagSlotFlag(bagIndex, flag, isSet)`

Reads and sets the flags of a bag slot. `flag` is a value of
`Enum.BagSlotFlags`, or the sum of two or more values.

- `Get` returns `isSet`. It is true when one or more of the flags in
  `flag` is set on the slot.
- `Set` sets all the flags in `flag` when `isSet` is true, and clears
  them when `isSet` is false. It returns nothing.

| `bagIndex` | Result |
|------------|--------|
| `1` to `4` | The slot of the equipped bag. |
| `5` to `10` | The slot of the bank bag. The bank can be closed. |
| Other numbers | `Get` returns false. `Set` does nothing. |

The flags belong to the slot, not to the bag in it. When you put a
different bag in the slot, the flags stay. The flags are saved for each
character.

Each slot keeps its flags in a per-character cvar, as the sum of the
`Enum.BagSlotFlags` values that are set:

| `bagIndex` | CVar |
|------------|------|
| `1` | `bagSlotFlags1` |
| `2` | `bagSlotFlags2` |
| `3` | `bagSlotFlags3` |
| `4` | `bagSlotFlags4` |
| `5` | `bankBagSlotFlags1` |
| `6` | `bankBagSlotFlags2` |
| `7` | `bankBagSlotFlags3` |
| `8` | `bankBagSlotFlags4` |
| `9` | `bankBagSlotFlags5` |
| `10` | `bankBagSlotFlags6` |

A change of one of these cvars changes the flags of its slot, but no event
fires. To change the flags, use `SetBagSlotFlag`.

`Enum.BagSlotFlags.DisableAutoSort` keeps the bag out of
`C_Container.SortBags()` and `C_Container.SortBankBags()`. The other
flags are saved and returned, but nothing in the game acts on them. For
the backpack and the main bank container, use
`C_Container.SetBackpackAutosortDisabled` and
`C_Container.SetBankAutosortDisabled`.

```lua
C_Container.SetBagSlotFlag(2, Enum.BagSlotFlags.DisableAutoSort, true)
C_Container.SortBags() -- bag 2 stays as it is
```

When a `Set` changes the flags of a slot, an event fires with
`bagIndex` as its argument: `BAG_SLOT_FLAGS_UPDATED` for an equipped
bag, `BANK_BAG_SLOT_FLAGS_UPDATED` for a bank bag. A `Set` that changes
nothing fires no event.

These calls give an error:

- `bagIndex` is not a number.
- `flag` is not `0`, a value of `Enum.BagSlotFlags`, or a sum of these
  values.
- `isSet` is missing or nil.

The `LE_BAG_FILTER_FLAG_*` globals (`IGNORE_CLEANUP`, `EQUIPMENT`,
`CONSUMABLES`, `TRADE_GOODS`, `JUNK`) and `NUM_LE_BAG_FILTER_FLAGS` are
an older numbering of the flags, from `1` to `5`. They are not
`Enum.BagSlotFlags` values. For example, `LE_BAG_FILTER_FLAG_JUNK` is
`5`, but `Enum.BagSlotFlags.ClassJunk` is `16`.

## `C_Container.IsBagSlotFlagEnabledOnOtherBankBags(bagIndex, flagIndex)`

Returns `isSet`: true when a bank bag slot has a flag. `flagIndex` is
the position of the flag in `Enum.BagSlotFlags`, counted from `1`. For
example, `1` is `DisableAutoSort` and `2` is `ClassEquipment`.

The function skips one bank bag: the bank bag at position `bagIndex`,
where `1` is the first bank bag. Thus a bank container index does not
skip its own bag. For example, `bagIndex` `5` skips the fifth bank bag
(bank container `9`), not bank container `5`.

```lua
-- Is DisableAutoSort set on one or more bank bags?
local isSet = C_Container.IsBagSlotFlagEnabledOnOtherBankBags(0, 1)
```

## `SetBagPortraitTexture(texture, bagIndex)` / `C_Container.SetBagPortraitTexture(texture, bagIndex)`

Sets a texture to the icon of an equipped bag, cut to a round
portrait. The two names are the same function.

```lua
SetBagPortraitTexture(ContainerFrame1Portrait, 1)   -- the first bag
C_Container.SetBagPortraitTexture(myTexture, 5)     -- the first bank bag
```

| `bagIndex` | Result |
|------------|--------|
| `1` to `4` | The icon of the equipped bag. |
| `5` to `10` | The icon of the bank bag. The bank must be open. |
| `0` or less (backpack, bank, keyring) | The texture does not change. |
| `11` or more | An error. |

If the bag slot is empty, the texture is cleared. The error messages
spell the name as `SetBagPortaitTexture`.

## `C_Container.GetContainerNumSlots(containerIndex)` / `C_Container.PickupContainerItem(containerIndex, slotIndex)`

These are the stock `GetContainerNumSlots` and `PickupContainerItem` with
their `C_Container` names. Each pair is the same function.

```lua
local numSlots = C_Container.GetContainerNumSlots(Enum.BagIndex.Backpack)  -- 16
C_Container.PickupContainerItem(Enum.BagIndex.Backpack, 1)
```

## `ContainerFrame_GetContainerNumSlots(bagID)` / `NUM_TOTAL_BAG_FRAMES`

`ContainerFrame_GetContainerNumSlots(bagID)` returns two values:
`maxNumSlots, currentNumSlots`. For the keyring, both values are
`GetKeyRingSize()`. For other bags, both values are
`C_Container.GetContainerNumSlots(bagID)`.

`NUM_TOTAL_BAG_FRAMES` is the number of equipped bags (`4`). The bag
indices from `Enum.BagIndex.Backpack` to `NUM_TOTAL_BAG_FRAMES` are the
backpack and the equipped bags.
