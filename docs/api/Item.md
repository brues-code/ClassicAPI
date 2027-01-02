# Item

> ## `itemLocation` argument shapes
>
> Every `C_Item.*` function on this page that takes `itemLocation` accepts
> any of three forms — the `ItemLocation` mixin shapes plus a
> GUID-string convenience form:
>
> ```lua
> { equipmentSlotIndex = N }     -- 1-based, character pane
> { bagID = B, slotIndex = S }   -- both required
> "0xHHHHHHHHLLLLLLLL"           -- a GUID string from C_Item.GetItemGUID
> ```
>
> Table forms name a slot. A GUID string names the item itself, wherever
> you have it: equipped, in the bags, on the keyring, on the buyback list,
> or in the bank while the bank window is open. An item that you sold,
> mailed, traded or destroyed is not found.

## `C_Item.DoesItemExist(itemLocation)` / `C_Item.DoesItemExistByID(item)`

Existence checks for an inventory location or an item ID.

- `C_Item.DoesItemExist(itemLocation)` — `true` iff the equipment-slot
  or `(bagID, slotIndex)` location resolves to a populated inventory
  slot on the active player. Empty slots, missing bags, or malformed
  tables return `false`.
- `C_Item.DoesItemExistByID(item)` — `true` for any positive item ID.
  The item does not have to be in the cache, and the call does not
  load it. The function does not check that the ID belongs to a real
  item.
  [`C_Item.IsItemDataCachedByID`](#c_itemisitemdatacachedbyiditem--c_itemisitemdatacacheditemlocation)
  tells you if the data is cached.
  [`C_Item.RequestLoadItemDataByID`](#c_itemrequestloaditemdatabyiditem--c_itemrequestloaditemdataitemlocation)
  loads it. Accepts a numeric `itemID`, a bare `"item:NNN..."` string,
  or a full chat link. Other input returns `false`.

```lua
if C_Item.DoesItemExist({equipmentSlotIndex = INVSLOT_HEAD}) then ... end
if C_Item.DoesItemExistByID(6948) then ... end
```

## `C_Item.DoesItemMatchTargetEnchantingSpell(itemLocation)`

Returns `true` when the enchant, oil, or stone that waits for you to choose
an item can go on the item at `itemLocation`. The class, subclass, and
inventory type of the item must agree with what the spell needs. A guild
charter never agrees.

Some permanent enchants, for example armor kits, also need a minimum item
level. The function returns `false` when the level of the item is less than
this minimum. If you click such an item, the server refuses the enchant.

The function returns `false` when no spell waits for a target. It also returns
`false` when the spell that waits does not need a type of item. The function
compares the item with any spell that waits, not only with an enchant. To
find if the spell is an enchant, use
[`C_Spell.TargetSpellIsEnchanting`](Spell.md#c_spelltargetspellisenchanting--c_spellgettargetspellid).

If no item is at the location, or the argument is not a location, the function
raises an error. The error contains
`Usage: local matchesTargetEnchantingSpell = C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)`.
If a slot can be empty, call `C_Item.DoesItemExist` first.

A `true` result does not promise that the enchant goes on the item. The
server makes its own checks, and it can refuse the enchant.

```lua
-- Dim each backpack slot that the oil cannot go on:
for slot = 1, C_Container.GetContainerNumSlots(0) do
    local loc = ItemLocation:CreateFromBagAndSlot(0, slot)
    if C_Item.DoesItemExist(loc) and not C_Item.DoesItemMatchTargetEnchantingSpell(loc) then
        -- dim this button
    end
end
```

## `C_Item.EquipItemByName(item [, dstSlot])`

Equips `item`. With `dstSlot` (a 1-based character-pane slot, 1..19),
equips to that specific slot; without, the game auto-picks based on
the item's inventory type.

`item` takes either of two forms:

- An item **reference**: an itemID number, bare `"item:N"` string, a full
  chat link, or a localized item name — the shapes
  [`C_Item.IsEquippedItem`](#c_itemisequippeditemitem) takes. The first
  matching item in your bags is equipped. Name matching is case-insensitive
  against each candidate's *decorated* name (random suffix included — a
  suffixed item matches its full name, not the base), the same shared
  predicate `C_Item.IsEquippedItem` uses.
- An item **location**: `{bagID = B, slotIndex = S}`,
  `{equipmentSlotIndex = N}`, or an item GUID string — the shapes
  [`C_Item.GetItemID`](#c_itemgetitemiditemlocation) takes. A location names
  one exact item, so use it when you hold two of the same item with
  different enchants or suffixes and which one you equip matters.

An `{equipmentSlotIndex = N}` location names an item you are already
wearing, so it needs a `dstSlot` to move to: that is how you swap rings
(11 ↔ 12), trinkets (13 ↔ 14) or weapons (16 ↔ 17). Without `dstSlot` there
is nothing for the game to pick, and the call does nothing.

Returns nothing. Silently no-ops when:

- the input is `nil`, an empty string, or otherwise unparseable
- you do not have the item; a reference searches your bags only, so an
  item you are already wearing is only reachable by location
- the game refuses the equip — combat, locked item, type mismatch
  with `dstSlot`, locked equipment slot, and more

Two paths based on `dstSlot`:

- **Explicit `dstSlot` (1..19): cursor-free direct swap.** The item
  moves straight to the slot. **The cursor is never read or
  written.** An item already on the cursor stays on the cursor.
- **No `dstSlot` (the game auto-picks the slot from the inventory
  type):** this path uses the cursor. It picks the item up, then
  equips it the same way as `AutoEquipCursorItem`.

Both paths first return anything on the cursor to the slot it came from, so
a held item is neither clobbered nor left visually locked. The item is
resolved after that, which means a location naming the slot a held item came
from still finds it — while held, that slot reads empty.

```lua
-- By itemID, auto-pick slot:
C_Item.EquipItemByName(2589)

-- By name, force into off-hand (slot 17):
C_Item.EquipItemByName("Linen Cloth", 17)

-- From a chat link:
C_Item.EquipItemByName(itemLink)

-- That exact bag slot, auto-pick where it goes:
C_Item.EquipItemByName({ bagID = 0, slotIndex = 1 })

-- Move the main-hand weapon to the off-hand:
C_Item.EquipItemByName({ equipmentSlotIndex = 16 }, 17)
```

## `C_Item.GetCurrentItemLevel(itemLocation)` / `C_Item.GetDetailedItemLevelInfo(item)`

Returns the item's base item level.
There is no per-instance scaling (no upgrades, no warforging), so
"current" and "base" item level are always identical — both APIs
return the same single value. `GetDetailedItemLevelInfo` is spec'd to
return `(current, isPreview, base)`. It returns only the current
level, so callers see `nil` for the other two values.

```lua
local ilvl = C_Item.GetCurrentItemLevel({equipmentSlotIndex = INVSLOT_HEAD})
```

## `C_Item.GetItemCount(itemInfo, [includeBank], [includeUses])`

Returns the number of `itemInfo` that the player carries.

```
count = C_Item.GetItemCount(itemInfo [, includeBank [, includeUses]])
```

- `itemInfo` — a numeric `itemID`, a string that contains `"item:NNN"`
  (full chat links work), or an item name. The name must match the
  full name of an item that you carry, with the suffix (`"Foo of the
  Owl"`). Case is not important. The count is for the item ID of the
  first match.
- `includeBank` *(optional, default false)* — also count the bank and
  the bank bags. The bank does not have to be open.
- `includeUses` *(optional, default false)* — for an item that does
  not stack and that has charges, return the total charges instead of
  the item count. If the item's use spell needs reagents, return the
  number of casts that the carried reagents allow. For all other
  items, this flag has no effect.

The count includes:

- equipped items
- equipped bags (the bag items themselves)
- the backpack, the contents of the equipped bags, and the keyring
- the bank and the bank bags, if `includeBank` is true

Broken items (durability 0) are not counted. `includeUses` does not
count bank items.

```lua
local n = C_Item.GetItemCount(2589)               -- Linen Cloth that you carry
local n = C_Item.GetItemCount(2589, true)         -- also the bank
local n = C_Item.GetItemCount("item:2589")        -- string form
local n = C_Item.GetItemCount("Linen Cloth")      -- by name

-- Equipped items count:
local trinketID = GetInventoryItemID("player", INVSLOT_TRINKET1)
C_Item.GetItemCount(trinketID)                    -- 1

-- includeUses returns the total charges of an item with charges:
C_Item.GetItemCount(chargedItemID, false, true)   -- the sum of the charges
C_Item.GetItemCount(linenID, false, true)         -- the stack count (no charges)
```

## `C_Item.GetItemData(itemLocation)` / `C_Item.GetItemDataByID(item)`

ClassicAPI-only kitchen-sink reader: returns a single table with every
field of the cached item data, so addons
that need more than a couple of fields don't have to chain a dozen
`C_Item.*` calls. Saves both stack churn and the cost of redoing the
cache lookup for every accessor.

```
data = C_Item.GetItemDataByID(item)        -- numeric id / "item:NNN" / chat link
data = C_Item.GetItemData(itemLocation)    -- {bagID,slotIndex} or {equipmentSlotIndex}
```

Returns `nil` if the input doesn't resolve to a valid itemID or the
item isn't cached yet. Does **not** warm the cache — same passive-
reader contract as
[`C_Item.GetItemInfoInstant`](#c_itemgetiteminfoinstantitem).
Callers that need to wait for cache fill should call
[`C_Item.RequestLoadItemDataByID`](#c_itemrequestloaditemdatabyiditem--c_itemrequestloaditemdataitemlocation)
and listen for `ITEM_DATA_LOAD_RESULT`.

Returned table:

| Key | Type | Source / notes |
|-----|------|---------------|
| `itemID` | number | Echoed from input. |
| `name` | string | Localized display name. |
| `description` | string \| nil | Item description text. Omitted when empty. |
| `icon` | string \| nil | `"Interface\\Icons\\<name>"`. Omitted when no icon. |
| `displayInfoID` | number | `ItemDisplayInfo.dbc` row. |
| `quality` | number | 0..5 — see `LE_ITEM_QUALITY_*` enum. |
| `classID` | number | `ItemClass.dbc` row. |
| `subclassID` | number | `ItemSubClass.dbc` row. |
| `className` | string | Localized class name (e.g. `"Weapon"`). |
| `subclassName` | string | Localized subclass name (e.g. `"One-Handed Swords"`). |
| `inventoryType` | number | `Enum.InventoryType` raw integer. |
| `equipLoc` | string | `"INVTYPE_*"` constant or `""` for non-equippable. |
| `bindType` | number | 0=none, 1=BoP, 2=BoE, 3=BoU, 4=Quest. |
| `flags` | number | Raw item flags (32-bit). |
| `isConjured` | bool | Flag bit `0x2`. |
| `isOpenable` | bool | Flag bit `0x4`. |
| `isLootable` | bool | Flag bit `0x10` — has loot generators (right-click loot). |
| `isWrapper` | bool | Flag bit `0x200` — gift-wrappable. |
| `maxStackSize` | number | Max stack size. |
| `maxCount` | number | 0=unlimited, 1=unique, otherwise per-character cap. |
| `containerSlots` | number | Bag slot count, 0 for non-bags. |
| `bagFamily` | number | The bag family bitmask. The same value as [`C_Item.GetItemFamily`](#c_itemgetitemfamilyitem), bags included. |
| `buyPrice` | number | Vendor buy price in copper. |
| `sellPrice` | number | Vendor sell price in copper. |
| `itemLevel` | number | Base item level. |
| `requiredLevel` | number | Minimum character level. |
| `requiredSkill` | number | `SkillLine.dbc` row, 0=none. |
| `requiredSkillRank` | number | Skill rank required. |
| `requiredSpell` | number | `Spell.dbc` row required to learn / use, 0=none. |
| `requiredHonorRank` | number | PvP honor rank required, 0=none. |
| `requiredCityRank` | number | Reserved; always 0 here. |
| `requiredFaction` | number | `Faction.dbc` row, 0=none. |
| `requiredFactionRank` | number | Reputation tier (Friendly/Honored/…). |
| `allowableClass` | number | Class bitmask, `-1` = all classes. |
| `allowableRace` | number | Race bitmask, `-1` = all races. |
| `armor` | number | Armor value. |
| `block` | number | Shield block value. |
| `maxDurability` | number | 0 for items without durability. |
| `stats` | table | Sparse `{ [statType] = statValue, … }`. Empty for items without stat allocations. |
| `resistanceHoly` | number | Holy resistance. |
| `resistanceFire` | number | Fire resistance. |
| `resistanceNature` | number | Nature resistance. |
| `resistanceFrost` | number | Frost resistance. |
| `resistanceShadow` | number | Shadow resistance. |
| `resistanceArcane` | number | Arcane resistance. |
| `damageMin` | table | 5-element float array — weapon min damage per damage slot. |
| `damageMax` | table | 5-element float array. |
| `damageType` | table | 5-element integer array — damage school per slot. |
| `delay` | number | Weapon swing time in ms. |
| `ammoType` | number | Ammo subclass for ranged weapons. |
| `rangedModRange` | number | Range modifier for bows/guns. |
| `spells` | table | Sparse array of `{id, trigger, charges, cooldown, category, categoryCooldown}` records — one per non-empty spell slot (up to 5). |
| `useSpellID` | number \| nil | Convenience — the spellID of the first slot with trigger=ON_USE (0). Omitted when the item has none. Same value [`C_Item.GetItemSpell`](#c_itemgetitemspellitem) returns. |
| `lockID` | number | `Lock.dbc` row for the item's lock, 0=none. |
| `itemSet` | number | `ItemSet.dbc` row, 0=not part of a set. |
| `pageText` | number | `PageText.dbc` row for readable items. |
| `pageMaterial` | number | Book page material. |
| `languageID` | number | Language for in-game-readable books. |
| `startQuest` | number | `Quest` row started by right-clicking this item. |
| `material` | number | Material type (cloth/leather/metal etc. for hit sounds). |
| `sheath` | number | Weapon sheath style. |
| `randomProperty` | number | Random property template id. |
| `area` | number | `AreaTable.dbc` — bound area for area-locked items, 0=none. |
| `map` | number | `Map.dbc` — bound map for map-locked items, 0=none. |

```lua
local data = C_Item.GetItemDataByID(6948)  -- Hearthstone
-- data.name == "Hearthstone"
-- data.quality == 1, data.classID == 15, data.subclassID == 0
-- data.bindType == 1   (BoP)
-- data.useSpellID == 8690   (the recall spell)
-- data.maxStackSize == 1, data.maxCount == 1

local sword = C_Item.GetItemDataByID(2092)  -- Worn Shortsword
-- sword.equipLoc == "INVTYPE_WEAPONMAINHAND"
-- sword.damageMin[1] == 1.0, sword.damageMax[1] == 2.0, sword.delay == 1900
-- sword.stats == {}   (no stat allocations on the starter sword)
```

**Cache state.** The function reads the same client-side item cache
as every other `C_Item.*` reader. Items in the player's inventory are
usually cached before `PLAYER_ENTERING_WORLD` fires. For other items
(quest rewards, AH items, link hovers, and more), the data arrives when
the server answers an item query. Use
`C_Item.RequestLoadItemDataByID` if you specifically need to trigger
the load.

**Stats encoding.** The `stats` table is keyed by the **ItemModType**
enum:

| Key | Meaning |
|-----|---------|
| 0 | Mana |
| 1 | Health |
| 3 | Agility |
| 4 | Strength |
| 5 | Intellect |
| 6 | Spirit |
| 7 | Stamina |

Higher-numbered slots (consumable per-second-regen, defense rating,
hit/crit/dodge/parry chance, weapon/spell-power) only appear on items
the server actually carries — items here mostly use 0..7. Empty
slots (both type and value zero) are omitted, so iterating `stats`
yields only the stats actually allocated.

A ClassicAPI-only reader — `GetItemInfo` returns its tuple piecemeal and
`C_Item.GetItemInfo` adds a few more. `GetItemData` is a single-call
superset useful for tooltip addons and item-data caches.

## `C_Item.GetItemFamily(item)`

Returns the BagFamily bitmask for an item — i.e., what kind of
specialty bag it belongs in. `0` means "general-purpose" (no specialty
bag preference). Returns `nil` if the item isn't in the cache.

```
familyBitmask = C_Item.GetItemFamily(item)
```

`item` accepts a numeric `itemID`, a string containing `"item:NNN"`
(the bare shorthand and full chat links both parse correctly), or the
name of an item that you carry, same as
[`C_Item.GetItemInfoInstant`](#c_itemgetiteminfoinstantitem).

```lua
C_Item.GetItemFamily(2512)   -- 1   (Wooden Arrow → quiver-family)
C_Item.GetItemFamily(2516)   -- 2   (Light Shot → ammo pouch-family)
C_Item.GetItemFamily(6265)   -- 4   (Soul Shard → soul bag-family)
C_Item.GetItemFamily(2447)   -- 32  (Peacebloom → herb bag-family)
C_Item.GetItemFamily(6948)   -- 0   (Hearthstone → general-purpose)
```

Bitmask values follow the `ItemBagFamily.dbc` IDs converted to
the bitmask form (`1 << (familyID - 1)`). The IDs 1–9 are the standard
families; **10–13 are Turtle WoW custom families** (the stock client
stops at Keys):

| Bit | Value  | Raw ID | Family                | Notes |
|-----|--------|--------|-----------------------|-------|
| 0   | 1      | 1      | Quiver (arrows)       | |
| 1   | 2      | 2      | Ammo Pouch (bullets)  | |
| 2   | 4      | 3      | Soul Bag              | |
| 5   | 32     | 6      | Herb Bag              | |
| 6   | 64     | 7      | Enchanting Bag        | |
| 7   | 128    | 8      | Engineering Bag       | |
| 8   | 256    | 9      | Keyring               | |
| 9   | 512    | 10     | **Meat Bag** (Turtle) | ⚠ collides with the standard Gem Bag bit (`0x200`) |
| 10  | 1024   | 11     | **Fish Bag** (Turtle) | ⚠ collides with the standard Mining Bag bit (`0x400`) |
| 11  | 2048   | 12     | **Leather Bag** (Turtle) | no standard equivalent bit |
| 12  | 4096   | 13     | **Mining Bag** (Turtle)  | ⚠ not the standard Mining Bag bit (`0x400`) |

> **Turtle custom families & the bit collision.** Turtle added four
> cooking/gathering bag families (Meat, Fish, Leather, Mining) as
> `ItemBagFamily.dbc` rows 10–13, rather than reusing the standard later
> IDs 4 (Leatherworking) / 5 (Inscription), which this client left unused.
> Because the bitmask is `1 << (rawID - 1)`,
> these land on bits 9–12 — the same numeric values assigned to
> **Gem Bag** (`0x200`) and **Mining Bag** (`0x400`) elsewhere. So an addon
> that hard-codes `family == 0x200` to mean "Gem
> Bag" will misread a Turtle Meat Bag. The values are self-consistent
> *within* Turtle (a Meat Bag and the meat items it holds both report
> `0x200`, which is all the "does this item fit this bag" test needs) —
> just don't assume the standard bit meanings for anything above `0x100`.

> **Bitmask encoding.** The function returns the bitmask form, not the
> raw 1-based family ID (`arrow=1, bullet=2, soul shard=3, herb=6, …`).
> Addons can `band(family, FAMILY_BAG_HERB_BAG)` directly.

> **Legacy Blizzard bags derive from `(class, subClass)`.** The stock
> bags have no family in their item data — the four
> profession bags (Soul Bag, Herb Bag, Enchanting Bag, Engineering Bag,
> all Container class) *and* quivers/ammo pouches (Quiver class). For
> these bags, the function gets the family from the class and subclass
> of the bag. This is the same data that gives the `"24 Slot Soul Bag"`
> tooltip line.
> A Felcloth Bag reports `0x4` (Soul Shards), a quiver `0x1` (arrows), an
> ammo pouch `0x2` (bullets) — each matching the items it holds. You do
> not need to read `subClass` yourself. (Turtle's own custom bags —
> Meat/Fish/Leather/Mining — also report their family.)

> **`nil` vs `0`.** The function returns `nil` (not `0`) for items the cache lookup
> fails on, so callers can distinguish "item not cached, retry after the
> event lands" from "item exists but has no family preference." Both are
> safe to treat as `0` for routing-logic purposes; the distinction helps
> debugging.

> **Auto-warmup on cache miss.** First call for an uncached item
> returns `nil` AND asks the server for the item in the
> background. Listen for `GET_ITEM_INFO_RECEIVED(itemID, success)` and
> retry once the matching `itemID` arrives — "nil first call, value
> second call." `GET_ITEM_INFO_RECEIVED` fires when the data arrives,
> the same as for `GetItemInfo` and `SetItemByID`. Addons that already
> listen for that event get the notification for free.

Equivalent to the global `GetItemFamily` and `C_Item.GetItemFamily`.

## `C_Item.GetItemGUID(itemLocation)`

Returns the per-instance 64-bit GUID of the item at the location,
formatted as `"0xHHHHHHHHLLLLLLLL"` (16 hex digits, hi dword first).
Same format `UnitGUID` uses — GUIDs are plain qwords with no
`"Item-Server-..."`-style prefix scheme. Returns `nil` for empty /
invalid locations.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = INVSLOT_HEAD})
-- "0x40000000000DEFCA"
```

The GUID is stable per-character-session and survives moves between
bags / character pane, so it's the right identifier for "this exact
item instance" — equipment-set tracking, soulbind matching, or any
addon code that needs to follow a single item across slot moves.

## `C_Item.GetItemID(itemLocation)`

Returns the itemID of the item at the given location, or `nil` if the slot
is empty or the location is malformed. Useful as the input to
`GetItemInfoInstant`/`GetItemInfo` when you only know which slot an item
came from (rather than its link or ID).

Accepts the same `itemLocation` shapes as `IsBound`:

```lua
local id = C_Item.GetItemID({equipmentSlotIndex = INVSLOT_HEAD})
if id then
    local _, type, subtype = C_Item.GetItemInfoInstant(id)
    -- ...
end
```

## `C_Item.GetItemIDForItemInfo(itemInfo)`

Returns the itemID for an itemID, an `"item:N"` string, an item link or
the name of an item that you carry. It does not need the item's data in
the cache. A name that no carried item has, or input that names no item,
returns nothing.

```lua
/dump C_Item.GetItemIDForItemInfo("item:6948")
-- 6948
```

## `C_Item.GetItemInfo(itemInfo)`

The full `GetItemInfo` tuple, from the client-side item cache. The namespaced
counterpart to the stock global `GetItemInfo` (which returns only a
short tuple); this returns the wide set.

Accepts a numeric `itemID`, an `"item:NNN"` string, a full chat link, or
the name of an item that you carry. A name gives the base item, without a
random suffix ("of the Owl").

Returns 18 values:

| # | Return | Notes |
|---|--------|-------|
| 1 | `itemName` | |
| 2 | `itemLink` | basic `item:ID` hyperlink (colored, bracketed name) |
| 3 | `itemQuality` | 0–5 |
| 4 | `itemLevel` | |
| 5 | `itemMinLevel` | required level |
| 6 | `itemType` | localized class name (e.g. "Weapon") |
| 7 | `itemSubType` | localized subclass name (e.g. "Sword") |
| 8 | `itemStackCount` | max stack size |
| 9 | `itemEquipLoc` | `INVTYPE_*` token, `""` for non-equippable |
| 10 | `itemTexture` | icon **path** (no fileID system here) |
| 11 | `sellPrice` | vendor sell price in copper |
| 12 | `classID` | |
| 13 | `subclassID` | |
| 14 | `bindType` | 0 none / 1 BoP / 2 BoE / 3 BoU / 4 quest |
| 15 | `expansionID` | always `0` (classic) |
| 16 | `setID` | item-set ID, `nil` if none |
| 17 | `isCraftingReagent` | always `false` (no such flag in the item data) |
| 18 | `itemDescription` | item flavor/description text (`""` if none) |

**Asynchronous on a cache miss:** if the item isn't cached yet it returns
nothing (nil) and asks the server for the item; the value lands on a retry after
`GET_ITEM_INFO_RECEIVED` fires — same contract as the stock `GetItemInfo`.
Fields 4–18 are the ones the stock global never returned.

```lua
local name, link, quality, ilvl, minLevel, itype, isub, stack, equipLoc,
      tex, sell, classID, subID, bind, expac, setID, reagent, desc
    = C_Item.GetItemInfo(6948)   -- Hearthstone
```

## `C_Item.GetItemInfoInstant(item)`

Accessor for the always-available subset of item info — the fields that
depend only on classification, not on player-specific state. Synchronous,
side-effect-free: peeks the client-side item cache and returns whatever
it has without warming or queueing.

Accepts a numeric `itemID`, a string containing `"item:NNN"` (matches both
the bare `"item:1234"` shorthand and full chat links like
`"|cff...|Hitem:1234:...|h[Name]|h|r"`), or the name of an item that you
carry (case does not matter).

Returns seven values:

```
itemID, itemType, itemSubType, itemEquipLoc, icon, classID, subClassID
```

The `itemID` return is always populated for any input that resolves to
a positive integer (so it's safe to use the function as an ID extractor
on a link without first warming the cache). The remaining six fields
come from the cache record when present — when the item isn't cached
yet they're all `nil`, but the call still returns a 7-tuple so the
positional shape is preserved.

- `itemType` / `itemSubType` are the localized class / subclass names
  (e.g. `"Weapon"` / `"One-Handed Swords"`).
- `itemEquipLoc` is the `"INVTYPE_*"` constant (e.g. `"INVTYPE_HEAD"`), or
  `""` for non-equippable items.
- `icon` is a path string (`"Interface\\Icons\\..."`), matching what the
  rest of the API returns. There is no fileID system here, so a path is
  the only meaningful value.
- `classID` / `subClassID` are the raw enum integers (e.g. `2`, `7` for
  one-handed swords).

```lua
local id, type, subtype, equipLoc, icon, classID, subClassID
    = C_Item.GetItemInfoInstant(6948)  -- Hearthstone, cached
-- type="Miscellaneous", subtype="Junk", equipLoc="",
-- icon="Interface\\Icons\\INV_Misc_Rune_01", classID=15, subClassID=0

local id = C_Item.GetItemInfoInstant("|cff...|Hitem:6948:0:0:0|h[Hearthstone]|h|r")
-- id == 6948 even when the cache is cold — the call parses the link
-- to extract the ID without consulting the cache.
```

The actual class/subclass values reflect this client's data. For example,
there is no Cloth subclass under Trade Goods — Silk Cloth lives at
`(7, 0)` in this client, not `(7, 5)`.

> **No auto-warmup.** Unlike `GetItemInfo` or `C_Item.GetItemNameByID`,
> `GetItemInfoInstant` does not trigger a network query on a cache
> miss. The "Instant" name is contractual — callers that need the
> cache populated should use
> [`C_Item.RequestLoadItemDataByID`](#c_itemrequestloaditemdatabyiditem--c_itemrequestloaditemdataitemlocation)
> explicitly, or just call `GetItemInfo` (which asks the server for
> the item).

## `C_Item.GetItemInventorySlotInfo(inventorySlot)`

Returns the localized display name for an `Enum.InventoryType` value — e.g.
`C_Item.GetItemInventorySlotInfo(1)` → `"Head"`. Returns `nil` for the
non-equip slot (`0`) or out-of-range values.

The display name is the global string named by the equipLoc key
(`INVTYPE_HEAD = "Head"`), so the result is correctly localized on
non-English clients.

## `C_Item.GetItemInventorySlotKey(inventorySlot)`

Returns the equipLoc key string for an `Enum.InventoryType` value — e.g.
`C_Item.GetItemInventorySlotKey(1)` → `"INVTYPE_HEAD"`. This is the same
`INVTYPE_*` token [`C_Item.GetItemInfoInstant`](#c_itemgetiteminfoinstantitem)
returns as its `itemEquipLoc`. Returns `nil` for the non-equip slot (`0`) or
out-of-range values. Pair it with `GetItemInventorySlotInfo` to turn the key
into a localized label.

## `C_Item.GetItemInventoryType(itemLocation)` / `C_Item.GetItemInventoryTypeByID(item)`

Returns the numeric `Enum.InventoryType` of the item — the integer sibling of
`GetItemInfoInstant`'s 4th return (which gives the `INVTYPE_*` string).

| Value | Constant              | Slot                        |
|------:|-----------------------|-----------------------------|
| 0     | `INVTYPE_NON_EQUIP_IGNORE` | non-equippable        |
| 1     | `INVTYPE_HEAD`        | head                         |
| 2     | `INVTYPE_NECK`        | neck                         |
| …     | …                     | …                            |
| 20    | `INVTYPE_ROBE`        | chest (full-body robes)      |
| 26    | `INVTYPE_RANGEDRIGHT` | ranged                       |
| 27    | `INVTYPE_QUIVER`      | quiver/ammo pouch            |

Items here only produce values `0..28`; the higher constants
(`INVTYPE_PROFESSION_*`, `INVTYPE_EQUIPABLESPELL_*`, etc.) are never
returned. Code that compares against the higher enum values still
resolves correctly because items here just don't carry those types.

```lua
local t = C_Item.GetItemInventoryTypeByID(19019)  -- Thunderfury: 17 = INVTYPE_2HWEAPON
if t == 1 then -- head
    ...
end
```

## `C_Item.GetItemLink(itemLocation)`

Returns the fully-decorated per-instance hyperlink for the item at
the location — same string `GetContainerItemLink(bag, slot)` or
`GetInventoryItemLink("player", slot)` would return for the same
slot. Enchant ID, random-suffix, and any other per-instance data
of that item copy are preserved.

```lua
local link = C_Item.GetItemLink({bagID = 0, slotIndex = 1})
-- "|cffa335ee|Hitem:16539:911:::::::70::::::::::|h[General's Silk Boots]|h|r"
--                          ^^^ — enchant ID (Speed +15%) preserved
```

## `C_Item.GetItemLocation(itemGUID)`

Reverse lookup from a GUID string (the format `C_Item.GetItemGUID`
returns) to an `ItemLocationMixin` that identifies the slot currently
holding that item. Returns `nil` if you do not have the item there.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = INVSLOT_HEAD})
-- player moves item to bag, drops it, etc. — guid stays valid across
-- bag/equipment rearrangements until the item leaves the session
local loc = C_Item.GetItemLocation(guid)
-- loc can now be in bag 1, slot 4: loc:GetBagAndSlot() gives 1, 4
```

The result is a new table with the `ItemLocationMixin` methods, for
example `IsBagAndSlot` and `GetEquipmentSlot`. It has the field
`equipmentSlotIndex`, or the fields `bagID` and `slotIndex`. You can give
it to each `C_Item` function that takes an item location, for example
`C_Item.GetItemLink(loc)`.

**Scope.** Equipped items and equipped bags (`equipmentSlotIndex`),
the backpack and bags 1..4, the keyring (bagID -2), and, while the bank
window is open, the main bank (bagID -1), the bank bags (5..10) and the
bank bag slots. An item on the buyback list returns `nil`, because no
location names it.

A stale GUID is safe. It returns `nil`.

## `C_Item.GetItemMaxStackSize(itemLocation)` / `C_Item.GetItemMaxStackSizeByID(item)`

Returns the item type's max stack size — what you'd find as the 7th
return of `GetItemInfo(item)`. `1` for non-stackable items; `5`, `20`,
`200`, etc. for stackables. Different from `C_Item.GetStackCount` /
the stock `GetContainerItemInfo`, which return the **current**
count in a specific slot.

```lua
local cap = C_Item.GetItemMaxStackSizeByID(2589)  -- Linen Cloth → 20
```

On a cache miss, the by-ID form returns nil and asks the server for
the item. Call it again after `GET_ITEM_INFO_RECEIVED`.

## `C_Item.GetItemName(itemLocation)` / `C_Item.GetItemNameByID(item)`

Returns the item's display name as a string, or `nil` for empty /
uncached / invalid inputs.

The **location** form points at a live item instance, so it returns the
*decorated* name — random suffix included (`"Iridium Chain of the Owl"`,
not the base `"Iridium Chain"`) — matching the bracketed name in
[`C_Item.GetItemLink`](#c_itemgetitemlinkitemlocation). (If the
decorated name is not available, it returns the base name.)

The **ByID** form returns the base name for an itemID. For an item link
with a random suffix, it returns the name with that suffix. Cache miss on the `ByID`
form returns `nil` and asks the server for the item so the next call (after
`GET_ITEM_INFO_RECEIVED`) succeeds.

```lua
-- location form → decorated name (random suffix included)
local name = C_Item.GetItemName({equipmentSlotIndex = 2})  -- "Iridium Chain of the Owl"
-- ByID form with an itemID → base name
local name = C_Item.GetItemNameByID(6948)                  -- "Hearthstone"
```

## `C_Item.GetItemQuality(itemLocation)` / `C_Item.GetItemQualityByID(item)`

Returns the item's quality as an integer (0=Poor, 1=Common, 2=Uncommon,
3=Rare, 4=Epic, 5=Legendary), matching the `LE_ITEM_QUALITY_*`
constants.

```lua
if C_Item.GetItemQualityByID(itemID) >= LE_ITEM_QUALITY_RARE then
    -- highlight rare-or-better drop
end
```

## `C_Item.GetItemSellPrice(itemLocation)` / `C_Item.GetItemSellPriceByID(item)`

Returns the vendor sell price in copper, **per unit** (multiply by
stack count for the per-stack value). Matches the 11th return of
`GetItemInfo`. Returns `nil` on cache miss / invalid input. Cache miss
fires a background fill so a follow-up call after
`GET_ITEM_INFO_RECEIVED` returns the value.

```lua
local unit = C_Item.GetItemSellPriceByID(2589)   -- Linen Cloth → 25 (copper)
local stack = unit * C_Item.GetItemMaxStackSizeByID(2589)
```

Item tooltips do not show this value.

## `C_Item.GetItemSetID(itemLocation)` / `C_Item.GetItemSetIDByID(item)`

Returns the `ItemSet.dbc` ID for the item if it's part of an
equipment set (e.g., `181` for any Magister's Regalia piece), or
`nil` if the item isn't part of any set / the item isn't cached /
the slot is empty.

```lua
local setID = C_Item.GetItemSetIDByID(16682)   -- Magister's Regalia: 181
local setID = C_Item.GetItemSetIDByID(6948)    -- Hearthstone: nil

-- by itemLocation (worn or in-bag)
local chestSet = C_Item.GetItemSetID({ equipmentSlotIndex = 5 })
```

This is the 16th return of `GetItemInfo` (the `setID`
field). Same cache-warm pattern as the other `*ByID` getters
— cache misses return `nil` and ask the server for the item; call
`C_Item.RequestLoadItemDataByID(itemID)` if you need synchronous-
after-event resolution.

## `C_Item.GetItemSetInfo(setID)`

Returns a table describing the item set, or `nil` if `setID`
doesn't resolve to an `ItemSet.dbc` row.

```lua
local info = C_Item.GetItemSetInfo(181)
-- {
--   setID = 181,
--   name = "Magister's Regalia",
--   requiredSkill = 0,
--   requiredSkillRank = 0,
--   items = { 16685, 16683, 16686, 16684, 16687, 16689, 16688, 16682 },
--   bonuses = {
--     { spellID = 29091, threshold = 2 },   -- 2-piece bonus
--     { spellID = 27867, threshold = 6 },   -- 6-piece bonus
--     { spellID = 18679, threshold = 8 },   -- 8-piece bonus
--     { spellID = 30777, threshold = 4 },   -- 4-piece bonus
--   },
-- }
```

| Field | Type | Notes |
|-------|------|-------|
| `setID` | number | Echo of the input. |
| `name` | string | Localized set name. |
| `requiredSkill` | number | Skill line ID required to use the set; `0` if none. |
| `requiredSkillRank` | number | Required rank in that skill line; `0` if none. |
| `items` | array | itemIDs in the set. Empty slots filtered, so `#info.items` is the real item count. Order is the set's order in `ItemSet.dbc` (not necessarily slot-sorted). |
| `bonuses` | array | `{ spellID, threshold }` tables for each non-empty set-bonus slot. `threshold` is the number of equipped set pieces required to grant `spellID`. Order is the DBC's; bonuses with the same threshold are not normalized. |

The set data is always available, so no cache load is needed.
Returns `nil` for `setID == 0`, out-of-range IDs, or rows
that don't exist.

## `C_Item.GetItemSpell(item)`

Returns `(spellName, spellID)` for the on-use spell attached to an
item (potions, trinkets, scrolls, hearthstone, food/drink, etc.),
or `nil` for items without one (vendor trash, regular gear, weapons
with passive procs).

`item` is a numeric itemID, a chat-link
`"|cffffffff|Hitem:6948:0:0:0|h[...]|h|r"` fragment, an `"item:NNN"`
short form, or the name of an item you carry (case does not matter).

```lua
C_Item.GetItemSpell(6948)
-- "Hearthstone", 8690

C_Item.GetItemSpell(13442)
-- "Mighty Rage Potion", 17528

C_Item.GetItemSpell(11288)  -- a soulstone (trigger=4, not ON_USE)
-- nil

C_Item.GetItemSpell(2589)   -- Linen Cloth, no spell
-- nil
```

Returns the **ON_USE** spell only. Items can carry up to 5
spell entries, each with its own trigger code:

| Trigger | Meaning | Surfaced by `GetItemSpell`? |
|---|---|---|
| 0 | `ON_USE` | **yes** |
| 1 | `ON_EQUIP` (passive aura on gear) | no |
| 2 | `CHANCE_ON_HIT` (weapon procs) | no |
| 4 | `SOULSTONE` (on-death) | no |
| 5 | `ON_USE_NO_DELAY` | no |
| 6 | `LEARN_SPELL` (recipes) | no |

`GetItemSpell` does not report the other trigger types (proc auras,
recipe targets).

**Auto-warmup on cache miss.** Items not yet in the local cache
return `nil` and silently ask the server for the item. A second call
after `GET_ITEM_INFO_RECEIVED` lands the data. Same warmup pattern as
`C_Item.GetItemFamily` and the other cache-backed accessors.

## `C_Item.GetItemStatDelta(itemLink1, itemLink2 [, statTable])`

Returns a table of the per-stat **difference** between two items,
computed as `item1 - item2`. A positive value means the first item has
more of that stat. Only stats whose delta is not zero appear.

```lua
-- Compare a ring in your bags against the equipped one:
local delta = C_Item.GetItemStatDelta(
    C_Item.GetItemLink({bagID = 0, slotIndex = 3}),
    C_Item.GetItemLink({equipmentSlotIndex = 11}))
-- delta = { ITEM_MOD_INTELLECT_SHORT = 6, ITEM_MOD_SPIRIT_SHORT = 2 }
-- (the bag ring has +6 Int / +2 Spirit more than the equipped one)
```

The key set, the input forms, random-suffix handling, `statTable`, and
the cache behavior are the same as for
[`C_Item.GetItemStats`](#c_itemgetitemstatsitemlink--stattable). Returns
nothing if **either** item is not cached.

## `C_Item.GetItemStats(itemLink [, statTable])`

Returns a table of an item's stats, keyed by the FrameXML global-string
names WoW's own `GetItemStats` uses (so `_G[key]` yields the display
label — `_G["ITEM_MOD_STRENGTH_SHORT"]` → `"Strength"`). Only stats the
item actually carries are present.

**`statTable`.** If you give a table, the function writes the stats into
that table and returns it, so it does not make a new table. The function
does not clear the table first. Clear it yourself before you use it
again, or keys from the last item stay in it.

```lua
C_Item.GetItemStats("item:2244")            -- Krol Blade
-- { ITEM_MOD_STRENGTH_SHORT = 7, ITEM_MOD_STAMINA_SHORT = 5,
--   ITEM_MOD_DAMAGE_PER_SECOND_SHORT = 40.89,
--   ITEM_MOD_CRIT_MELEE_RATING = 1, ITEM_MOD_CRIT_RANGED_RATING = 1 }

C_Item.GetItemStats("item:12022:0:769")     -- "of the Owl" random suffix
-- { ITEM_MOD_INTELLECT_SHORT = 6, ITEM_MOD_SPIRIT_SHORT = 6 }
```

**Sources.** The table is assembled from three places, so it reflects
what the item actually grants — not just its stored stat slots:

1. **Base record** — the stored attributes, armor, resistances, and (for
   weapons) DPS.
2. **On-equip spells** (`SpellTrigger == ON_EQUIP`) — the game stores the
   "special" bonuses (crit, attack power, spell power, hit, mp5, defense,
   …) as an equip spell whose aura effect carries the value, not as a
   stat slot. Their auras are decoded into the keys below.
3. **Random suffix** — the link's third `item:id:enchant:SUFFIX:unique`
   field (`ItemRandomProperties.dbc` → `SpellItemEnchantment.dbc`): stat
   suffixes ("of the Owl") are themselves equip spells, armor suffixes
   ("of Toughness") are direct resistance enchants. A bare itemID or a
   suffix-less link contributes nothing here.

**Keys.**

| Key | Stat | Source |
|-----|------|--------|
| `ITEM_MOD_STRENGTH_SHORT` / `_AGILITY_` / `_STAMINA_` / `_INTELLECT_` / `_SPIRIT_SHORT` | Base attributes | record / `MOD_STAT` |
| `ITEM_MOD_MANA_SHORT` / `ITEM_MOD_HEALTH_SHORT` | Mana / health on equip | record / `MOD_INCREASE_ENERGY` (35) / `MOD_INCREASE_HEALTH` (34) |
| `RESISTANCE0_NAME` | Armor | record / `MOD_RESISTANCE` bit 0 |
| `RESISTANCE1_NAME` … `RESISTANCE6_NAME` | Holy / Fire / Nature / Frost / Shadow / Arcane resistance | record / `MOD_RESISTANCE` / type-4 enchant |
| `ITEM_MOD_DAMAGE_PER_SECOND_SHORT` | Weapon DPS (float) | avg damage ÷ swing time |
| `ITEM_MOD_ATTACK_POWER_SHORT` | Attack power | `MOD_ATTACK_POWER` (99) |
| `ITEM_MOD_RANGED_ATTACK_POWER_SHORT` | Ranged attack power (ranged-only items) | `MOD_RANGED_ATTACK_POWER` (124) |
| `ITEM_MOD_CRIT_MELEE_RATING` + `ITEM_MOD_CRIT_RANGED_RATING` | Crit % | weapon-crit aura (52) |
| `ITEM_MOD_HIT_MELEE_RATING` + `ITEM_MOD_HIT_RANGED_RATING` | Hit % | hit aura (54) |
| `ITEM_MOD_HIT_SPELL_RATING` | Spell hit % | spell-hit aura (55) |
| `ITEM_MOD_CRIT_SPELL_RATING` | Spell crit % | spell-crit aura (57 / 71) |
| `ITEM_MOD_SPELL_DAMAGE_DONE_SHORT` | Spell damage, all schools | `MOD_DAMAGE_DONE` (13), all magic schools |
| `ITEM_MOD_HOLY_SPELL_DAMAGE_DONE_SHORT` / `_FIRE_` / `_NATURE_` / `_FROST_` / `_SHADOW_` / `_ARCANE_SPELL_DAMAGE_DONE_SHORT` | Spell damage for one school only (ClassicAPI extension) | `MOD_DAMAGE_DONE` (13), school mask |
| `ITEM_MOD_SPELL_HEALING_DONE_SHORT` | Healing | `MOD_HEALING_DONE` (135) |
| `ITEM_MOD_SPELL_PENETRATION` | Target spell resistance ignored | `MOD_TARGET_RESISTANCE` (123), magic schools |
| `ITEM_MOD_ARMOR_PENETRATION_RATING` | Target armor ignored (flat) | `MOD_TARGET_RESISTANCE` (123), armor |
| `ITEM_MOD_MANA_REGENERATION` | mp5 (mana) | `MOD_POWER_REGEN` (85) |
| `ITEM_MOD_HEALTH_REGEN` | hp5 | `MOD_HEALTH_REGEN_IN_COMBAT` (161) |
| `ITEM_MOD_DEFENSE_SKILL_RATING` | Defense skill | `MOD_SKILL` (30, misc 95) |
| `ITEM_MOD_DODGE_RATING` | Dodge % | `MOD_DODGE_PERCENT` (49) |
| `ITEM_MOD_PARRY_RATING` | Parry % | `MOD_PARRY_PERCENT` (47) |
| `ITEM_MOD_BLOCK_RATING` | Block chance % | `MOD_BLOCK_PERCENT` (51) |
| `ITEM_MOD_BLOCK_VALUE` | Shield block value | item block value / `MOD_SHIELD_BLOCKVALUE` (158) |

> **Spell damage and healing are separate.** An item with "+N damage and
> healing" reports `ITEM_MOD_SPELL_DAMAGE_DONE_SHORT = N` **and**
> `ITEM_MOD_SPELL_HEALING_DONE_SHORT = N`. An item with "+N Fire damage"
> reports only `ITEM_MOD_FIRE_SPELL_DAMAGE_DONE_SHORT = N`, because that
> bonus applies to Fire spells only. To get an item's total bonus for one
> school, add the all-schools key and that school's key.

> **Values are native percentages, not ratings.** There is no rating
> system here, so the percent-based stats (crit / hit / defense) report the
> raw **percentage** under the `*_RATING` key — e.g. Krol Blade's
> "+1% crit" is `ITEM_MOD_CRIT_MELEE_RATING = 1`. A native percent is
> level-independent. Flat stats (attack power, spell damage, healing, mp5)
> are the item's actual magnitudes.
>
> Rating stats that don't exist here (haste, mastery, versatility,
> expertise, resilience) never appear. A generic "+N attack power" item
> carries both a melee and a ranged AP aura; the generic
> `ITEM_MOD_ATTACK_POWER_SHORT` key subsumes it, so
> `ITEM_MOD_RANGED_ATTACK_POWER_SHORT` shows only for ranged-only items
> (scopes, ranged weapons). Rarer auras with no clean single key —
> percent attack power, per-weapon-line skill, damage-taken, on-hit /
> on-use procs — are skipped.

**Input.** Accepts a full chat hyperlink, an `item:N…` link string, or a
bare itemID. Returns nothing if the item is not cached yet. Call
`GetItemInfo` to load it, then try again.

## `GetItemClassInfo(classID)`

Returns `className` — the localized `ItemClass.dbc` name for an item
class ID (the `classID` from `Enum.ItemClass` / the 12th `GetItemInfo`
return). Also available as `C_Item.GetItemClassInfo(classID)`.

```lua
GetItemClassInfo(2)   -- "Weapon"
GetItemClassInfo(4)   -- "Armor"
GetItemClassInfo(1)   -- "Container"
```

Returns `nil` for an unknown class. Obsolete slots return the client's
literal string (`GetItemClassInfo(3)` → `"Jewelry(OBSOLETE)"`) — use
[`Enum.ItemClass`](Globals.md#enumitemclass) for the key names.

## `GetItemSubClassInfo(classID, subClassID)` / `C_Item.GetItemSubClassInfo(classID, subClassID)`

Returns `subClassName, subClassUsesInvType` for an item class/subclass pair
(the global form documents the second value as `isArmorType` — same value).

```lua
GetItemSubClassInfo(2, 7)   -- "One-Handed Swords", false
GetItemSubClassInfo(4, 1)   -- "Cloth", true
```

- `subClassName` (string) — the localized `ItemSubClass.dbc` name (verbose
  form, e.g. `"One-Handed Swords"`; falls back to the short form for
  subclasses that only populate it, e.g. `"Consumable"`).
- `subClassUsesInvType` (boolean) — true for subclasses whose items are
  labeled by inventory slot rather than by subclass name. Here that's
  exactly the armor material types (Miscellaneous, Cloth, Leather,
  Mail, Plate); false for weapons, shields, librams, idols, totems, and
  non-equipment. Read from the `ItemSubClass.dbc` flags bit `0x200`.

Returns `nil` if the `(classID, subClassID)` pair has no row.

## `C_Item.GetItemUniqueness(item)` / `C_Item.GetItemUniquenessByID(item)`

Both functions accept an itemID, an item GUID string, an `"item:NNN"`
string or item link, or the name of an item that you carry. They return
different values.

`C_Item.GetItemUniqueness(item)` returns
`(limitCategory, limitMax)`:

| Field | Source |
|-------|--------|
| `limitCategory` | Always `0` — there is no `LimitCategory.dbc`. |
| `limitMax` | `0` = unlimited, `1` = "Unique", higher = inventory cap. |

`C_Item.GetItemUniquenessByID(item)` returns
`(isUnique, limitCategoryName, limitCategoryCount, limitCategoryID)`:

| Field | Source |
|-------|--------|
| `isUnique` | True for any unique-tagged item (`limitMax > 0`). |
| `limitCategoryName` | Always `nil` — no categories here. |
| `limitCategoryCount` | The unique limit when `isUnique`, else `nil`. |
| `limitCategoryID` | Always `nil`. |

Both functions return nothing (zero Lua return values) if the item
record isn't cached. On a miss, they ask the server for the item; call
again after `GET_ITEM_INFO_RECEIVED`.

```lua
local _, max = C_Item.GetItemUniqueness(GetInventoryItemLink("player", 13))
-- max = 1 for typical trinkets (Unique)
local isUnique, _, count = C_Item.GetItemUniquenessByID(81013)
-- isUnique = true, count = 10  (Southern Sand Crawler Leg, "Unique (10)")
```

The category half is for items with a shared unique-equipped limit
("Unique-Equipped: Eye of Azshara"). There are no such items here, so
the category fields stay nil/0.

## `C_Item.GetStackCount(itemLocation)`

Returns the **current** stack count in a specific slot — distinct
from `C_Item.GetItemCount(item)`, which sums every stack of that
itemID across the player's inventory. Useful when an addon needs to
know "this specific stack has 13/20", not "I have 47 total".

```lua
local n = C_Item.GetStackCount({bagID = 0, slotIndex = 1})
-- 13 (the bag's first slot has 13 of whatever item)
```

Same value that `GetContainerItemInfo` returns as `itemCount`. Returns `0` for empty / unresolvable locations.

## `C_Item.GetWeaponEnchantInfo()`

Returns a 12-tuple, including the **temp-enchant IDs** that the stock
8-return global omits.

```
hasMain, mainExpire, mainCharges, mainEnchantID,
hasOff,  offExpire,  offCharges,  offEnchantID,
hasRanged, rangedExpire, rangedCharges, rangedEnchantID
   = C_Item.GetWeaponEnchantInfo()
```

```lua
-- Apply Brilliant Mana Oil to mainhand, then:
local has, expireMs, charges, enchantID = C_Item.GetWeaponEnchantInfo()
-- has = true, expireMs = 1799850, charges = 0, enchantID = 2629

-- Apply Instant Poison instead:
-- has = true, expireMs = 1799850, charges = 40, enchantID = 323
```

The expiration value is the time left in milliseconds. It counts down
continuously, the same value the stock `GetWeaponEnchantInfo` gives.
An enchant with no time limit reports `0`.

An oil runs on time alone and reports `charges = 0`. A poison reports a
charge count as well as a time.

These values come from the **temporary** enchant: oils, sharpening
stones, poisons, and shaman weapon imbues.

The permanent enchant (Crusader, Mongoose, etc.) is **not** reported
here — that's a separate field and `GetWeaponEnchantInfo` doesn't
expose it either. Get the
permanent enchant ID by parsing `GetInventoryItemLink("player",
slot)` (the link includes it as the 2nd numeric field).

The stock global `GetWeaponEnchantInfo` is unchanged — old
addons reading positions 4..8 by index still work.

Equivalent to the extended form of `GetWeaponEnchantInfo`.

## `C_Item.GetItemTempEnchantInfo(itemLocation)`

Returns the temporary enchant on any item you own — a poison, a weapon
oil, a sharpening stone, or a shaman imbue:

```
hasEnchant, expirationMs, charges, enchantID
   = C_Item.GetItemTempEnchantInfo(itemLocation)
```

```lua
-- The poison on a swap weapon that sits in a bag
local has, expireMs, charges, enchantID =
    C_Item.GetItemTempEnchantInfo({ bagID = 0, slotIndex = 3 })
if has then
    local info = C_Item.GetEnchantInfo(enchantID)
    print(info.name, charges .. " charges")
end
```

The location takes the same forms as the other `C_Item` location calls:
a table (`{equipmentSlotIndex=N}` or `{bagID=B, slotIndex=S}`), or the
GUID string from `C_Item.GetItemGUID`.

The four returns match one weapon slot of
[`C_Item.GetWeaponEnchantInfo`](#c_itemgetweaponenchantinfo), so the two
read the same way. `enchantID` goes straight into
[`C_Item.GetEnchantInfo`](#c_itemgetenchantinfoenchantid) for the name
and the effects.

A weapon keeps its poison while it rests in a bag. The equipped-slot
calls cannot see that weapon. This call can.

This call never returns the permanent enchant (Crusader, Mongoose).
That enchant is a separate field.

An empty slot returns `false, 0, 0, 0`. An item you do not own returns
the same, and so does a location that resolves to nothing.

For an equipped item,
[`C_PaperDollInfo.GetTemporaryEnchantmentInfo`](PaperDollInfo.md#c_paperdollinfogettemporaryenchantmentinfoslot)
gives the same enchant as a table.

This call is a ClassicAPI extension.

## `C_Item.GetEnchantInfo(enchantID)`

Resolves an item-enchantment ID — the `enchantID` returned by
[`C_Item.GetWeaponEnchantInfo`](#c_itemgetweaponenchantinfo) for a
weapon's temporary enchant, and the same IDs item permanent enchants
use — into a table:

```lua
local info = C_Item.GetEnchantInfo(enchantID)
-- info.enchantID = <id>
-- info.name      = "Crusader"        -- localized display name
-- info.effects   = { {type=1, amount=0, arg=20007} }
-- info.spellID   = 20007             -- spell-type enchants only
```

```lua
-- A proc/equip enchant → chain its spellID into C_Spell:
local info = C_Item.GetEnchantInfo(1900)          -- "Crusader"
if info.spellID then
    print(C_Spell.GetSpellDescription(info.spellID))  -- the proc's text
end
```

`effects` is an array of the record's non-empty effect slots, each
`{ type, amount, arg }` where `type` is the standard
`ITEM_ENCHANTMENT_TYPE`:

| type | meaning | carries |
|------|---------|---------|
| 1 | combat-proc spell | `arg` = spellID |
| 2 | weapon damage | `amount` = +damage |
| 3 | equip spell / aura | `arg` = spellID |
| 4 | resistance / armor | `amount` = +value |
| 5 | stat | `arg` = stat index, `amount` = value |
| 6 | totem | — |
| 7 | use spell | `arg` = spellID |

For spell types (1/3/7) `arg` is a spellID feedable into
[`C_Spell.GetSpellInfo`](Spell.md#getspellinfospellid--getspellinfoslot-booktype) /
`GetSpellDescription`; the first such id is also surfaced at top level
as `spellID` for convenience (absent for non-spell enchants like
sharpening stones).

Returns `nil` for a non-numeric / non-positive id, an out-of-range
id, or a record with no name.

The enchant ID is a `SpellItemEnchantment.dbc` ID. The function answers
for any enchant ID at once, with no cache and no server query.

Lives in `C_Item` (not `C_Spell`) because the id originates from
`C_Item.GetWeaponEnchantInfo` and the concept is an item enchantment —
`SpellItemEnchantment` is just the DBC's internal name (enchants are
*implemented* via spell effects).

> **Not derivable: the source item.** The enchant record holds no
> back-reference to the item that applied it, and there is no
> client-side reverse index (enchantID → item). Finding it would need
> an external scraped DB (pfQuest/Questie-style).

## `C_Item.IsBound(itemLocation)`

Returns `true` if the item at the given location is soulbound, `false` otherwise
(including when the slot is empty or the location is malformed). Without
this call, the only way to read it from Lua is a scan-tooltip hack
(`SetBagItem` + string-compare against the localized `ITEM_SOULBOUND`
constant) — slow, locale-fragile, and one of the hottest paths during bag
updates.

```lua
if C_Item.IsBound({equipmentSlotIndex = INVSLOT_HEAD}) then ... end
if C_Item.IsBound({bagID = 0, slotIndex = 1}) then ... end
if C_Item.IsBound(itemGUID) then ... end
```

## `IsConsumableItem(item)` / `C_Item.IsConsumableItem(item)`

Tells if the item is used up when you use it. An item is consumable in
these conditions:

- The item is ammo or a thrown weapon.
- The item has a use effect with charges that run out.
- The item has a use effect that costs reagents.

The item class has no effect on the result. For example, Rough Dynamite is
a trade good and it is consumable. An on-use trinket is not consumable.

`item` is an item ID, an item link, or the name of an item that you carry.
An item that is not in the item cache is not consumable. The function does
not start a load for that item.

The two forms return different types. `IsConsumableItem` returns `1` or
`nil`. `C_Item.IsConsumableItem` returns `true` or `false`.

```lua
IsConsumableItem(118)            -- Minor Healing Potion → 1
C_Item.IsConsumableItem(2512)    -- Rough Arrow → true (ammo)
C_Item.IsConsumableItem(4358)    -- Rough Dynamite → true
C_Item.IsConsumableItem(6948)    -- Hearthstone → false
C_Item.IsConsumableItem(18820)   -- Talisman of Ephemeral Power → false
```

## `IsEquippableItem(item)` / `C_Item.IsEquippableItem(item)`

Tells if the item goes in an equipment slot. Bags, ammo, thrown weapons,
and relics also count as equippable. The result does not tell if your
character can use the item.

`item` is an item ID, an item link, or the name of an item that you carry.
An item that is not in the item cache is not equippable. The function does
not start a load for that item.

The two forms return different types. `IsEquippableItem` returns `1` or
`nil`. `C_Item.IsEquippableItem` returns `true` or `false`.

```lua
IsEquippableItem(12640)          -- Lionheart Helm → 1
C_Item.IsEquippableItem(2512)    -- Rough Arrow → true (ammo)
C_Item.IsEquippableItem(6948)    -- Hearthstone → false
```

## `IsUsableItem(item)` / `C_Item.IsUsableItem(item)`

Returns `(usable, noMana)`: can the player use the item now? This is
the item version of
[`IsUsableSpell`](Spell.md#isusablespellspell--isusablespellslot-booktype). It
answers "can I click this item now", not "can I equip it". For equip
requirements, use [`C_PlayerInfo.CanUseItem`](PlayerInfo.md#c_playerinfocanuseitemitemid).

The global `IsUsableItem(item)` returns `1` or `nil` for each value, like
`IsUsableAction`. `C_Item.IsUsableItem(item)` returns booleans. `item`
is an itemID number, an `"item:N..."` link, or the name of an item that
you carry.

```lua
IsUsableItem(6948)                     -- Hearthstone in your bags → 1, nil
local usable, noMana = C_Item.IsUsableItem(13446)  -- Major Healing Potion
-- usable=true,  noMana=false → you can use it now
-- usable=false, noMana=true  → only the power cost is missing
-- usable=false, noMana=false → not carried, effect still active,
--                              dead, in a form that blocks it, and more
```

> **The function makes these checks, in this order:**
>
> 1. You carry the item: equipped or in bags 0 to 4. An item that you do
>    not have is not usable.
> 2. The on-use effect is not held. Some effects stay unusable while they
>    are active, and their cooldown starts only when the effect ends. A
>    cooldown that is running does not make the item unusable.
> 3. If the item has no on-use effect, it is usable while you control
>    your character.
> 4. Otherwise, the result is the same test that `IsUsableSpell` uses for
>    the on-use spell. `noMana` is `true` only when the power cost is the
>    one requirement that fails.
>
> The item's level, class and race requirements are not part of this
> test. If you use an item that you cannot use, the game shows its usual
> error.
>
> Like `C_Item.IsEquippableItem`, this function only reads the item
> cache. An item that is not cached returns `(nil/false, nil/false)`, and
> the function does not load it. To wait for the data, call
> `C_Item.RequestLoadItemDataByID` first, then check again on
> `ITEM_DATA_LOAD_RESULT`.

## `IsEquippedItemType(type)`

Tells if you have an item of the given type equipped. Returns `1` or
`nil`. A broken item does not count.

`type` is one of these, without regard to case:

- An equip location key, for example `"INVTYPE_SHIELD"`.
- The name of an equip location, for example `"Head"` or `"Off Hand"`.
- An item class name, for example `"Weapon"` or `"Armor"`.
- An item subclass name, for example `"Shields"`, `"Plate"`, or
  `"Sword"`. Both the long and the short subclass names match.

An empty or missing `type` causes an error. The `[equipped:type]` macro
condition uses this function.

```lua
IsEquippedItemType("INVTYPE_HEAD")   -- a helm is equipped → 1
IsEquippedItemType("Shields")        -- no shield equipped → nil
IsEquippedItemType("Weapon")         -- → 1
```

## `IsCurrentItem(item)`

Tells if you are using the item now. Returns `1` while the cast of the
item's use effect runs, else `nil`. The action button of the item shows
its checked state for the same time.

`item` is an item ID, an item link, or the name of an item that you carry.

```lua
-- During the Hearthstone cast:
IsCurrentItem(6948)            -- → 1
IsCurrentItem("Hearthstone")   -- → 1
```

## `IsDressableItem(item)`

Tells if you can try on the item in the dressing room. Returns `1` or
`nil`. These items are dressable:

- An item that goes in an equipment slot.
- A recipe that teaches you to make an item that goes in an equipment
  slot.

`item` is an item ID, an item link, or the name of an item that you
carry. If the item, or the item that the recipe makes, is not in the
item cache, the result is `nil`. The function does not start a load.

```lua
IsDressableItem(12640)                    -- Lionheart Helm → 1
IsDressableItem("Plans: Lionheart Helm")  -- → 1
IsDressableItem(6948)                     -- Hearthstone → nil
```

## `IsHelpfulItem(item)` / `IsHarmfulItem(item)`

Tell if the use effect of the item aims at a friend (`IsHelpfulItem`) or
at an enemy (`IsHarmfulItem`). Each returns `1` or `nil`. They give the
same result as
[`IsHelpfulSpell` / `IsHarmfulSpell`](Spell.md#isharmfulspellspell--ishelpfulspellspell)
for the use spell of the item. An item with no use effect returns `nil`
from both.

`item` is an item ID, an item link, or the name of an item that you
carry. If the item is not in the item cache, both return `nil`. The
functions do not start a load.

```lua
IsHelpfulItem(118)    -- Minor Healing Potion → 1
IsHarmfulItem(118)    -- → nil
IsHarmfulItem(4358)   -- Rough Dynamite → 1
```

## `C_Item.IsEquippedItem(item)`

Returns `true` if `item` is currently equipped in any of the 19
character-pane slots, `false` otherwise. Walks slots 1..19 in order and
short-circuits on the first match.

`item` accepts the same shapes as `GetItemInfo`:

| Form | Example | Match strategy |
|------|---------|----------------|
| itemID | `2589` | exact `itemID` equality |
| bare link | `"item:2589:0:0:0"` | parses the first numeric field |
| chat link | `\124cffffffff\124Hitem:2589:0:0:0\124h[Linen Cloth]\124h\124r` | extracts itemID after `\124Hitem:` |
| name | `"Linen Cloth"` | case-insensitive match against each equipped item's *decorated* name (random suffix included) |

Returns `false` (no Lua error) for invalid input — `nil`, empty string,
or a string that doesn't parse as any of the above.

Name matching is against the item's **decorated** name: a random-suffix
item matches only its full name (`"Krol Blade of the Bear"`), not the
base (`"Krol Blade"`). Unsuffixed items match their plain name. The candidate must be
in the client item cache; equipped items always are, so that's a non-issue
in practice. This match logic is shared with the by-name action APIs
(`C_Item.UseItemByName` / `EquipItemByName`) — one predicate, one set of
semantics.

```lua
if C_Item.IsEquippedItem(2589) then
    -- Linen Cloth is equipped (silly example — pick a wearable item)
end

-- From a chat link click:
if C_Item.IsEquippedItem(itemLink) then ...

-- By localized name:
if C_Item.IsEquippedItem("Thunderfury, Blessed Blade of the Windseeker") then ...
```

## `C_Item.IsItemDataCachedByID(item)` / `C_Item.IsItemDataCached(itemLocation)`

Returns `true` if the item's static data is currently in the client-side
item cache, `false` otherwise. The "ByID" variant takes an itemID or
"item:NNN"-style string; the location variant takes the
`{equipmentSlotIndex=}` / `{bagID=, slotIndex=}` table.

These read the cache without firing a server query — pair with
`RequestLoadItemData(ByID)` if you need to ensure the data is loaded
before checking. `IsItemDataCachedByID` raises a usage error when `item`
is missing or is not a number or a string. `IsItemDataCached` raises a
usage error when the location is not valid or holds no item.

```lua
if not C_Item.IsItemDataCachedByID(itemID) then
    C_Item.RequestLoadItemDataByID(itemID)
    -- (poll IsItemDataCachedByID on a timer until true)
end
```

## `C_Item.IsItemGUIDInInventory(itemGUID)`

Returns whether the item with the given `"0x…"` GUID is currently carried
by the player — the 19 equipment slots plus the bags (backpack + the four
equipped bags). Equipped items count; the bank
does not.

```lua
local g = C_Item.GetItemGUID({bagID = 0, slotIndex = 1})
C_Item.IsItemGUIDInInventory(g)   -- true
C_Item.IsItemGUIDInInventory(
    C_Item.GetItemGUID({equipmentSlotIndex = 1}))   -- true (equipped counts)
```

Accepts the GUID string [`C_Item.GetItemGUID`](#c_itemgetitemguiditemlocation)
/ `UnitGUID` return; returns `false` for a malformed or zero GUID. To also
cover the bank, use `C_Item.GetItemCount(itemID, true) > 0` instead.

## `C_Item.ItemHasRange(item)` / `ItemHasRange(item)`

Whether the item has a range restriction — i.e. its on-use spell
reports a nonzero min or max range.
Items with no on-use spell, or whose spell is rangeless (potions, food,
self-buff trinkets, hearthstone), have none.

`item` is an itemID, `"item:NNN"` string, item link, or the name of an
item that you carry, same as
[`C_Item.IsItemInRange`](#c_itemisiteminrangeitem-targetunit). Uncached
items read as having no range and fire no load.

The two forms return different types. `ItemHasRange` returns `1` or
`nil`. `C_Item.ItemHasRange` returns `true` or `false`.

```lua
ItemHasRange(1251)               -- Linen Bandage → 1 (has a range)
C_Item.ItemHasRange(118)         -- Minor Healing Potion → false
C_Item.ItemHasRange(6948)        -- Hearthstone → false
```

## `C_Item.IsItemInRange(item, targetUnit)`

Returns `true` if the item is in range of `targetUnit`, `false` if out
of range, and `nil` when the range check doesn't apply — the item has no
on-use spell, its on-use spell is rangeless, or the item / unit can't be
resolved. Returns `nil` for items with no range restriction.

`item` is an itemID, `"item:NNN"` string, item link, or the name of an
item that you carry. `targetUnit` is a unit token.

```lua
-- a targeted on-use item (net / bomb / thrown / targeted quest item):
C_Item.IsItemInRange(itemID, "target")   -- true / false
-- rangeless / self-use item:
C_Item.IsItemInRange(118, "target")       -- Minor Healing Potion → nil
```

An item's range comes from the spell it fires on use, so this resolves
the item to its on-use spell ([`C_Item.GetItemSpell`](#c_itemgetitemspellitem)'s
spell) and runs the exact same range test as
[`C_Spell.IsSpellInRange`](Spell.md#c_spellisspellinrangespellidentifier-targetunit)
— the two agree for the same underlying spell. Like the spell version,
it returns `nil` for a unit that the on-use spell cannot be cast on, and
it does not check line of sight. Passive reader — an item not yet in the client item cache
returns `nil` with no background fetch (items you'd range-check are
normally in bags / on the action bar and already cached). Absent tokens
(e.g. `"target"` with no target) return `nil`; a genuinely unrecognized
token string raises a Lua error, same contract as `C_Spell.IsSpellInRange`.

## `C_Item.IsItemOpenable(itemLocation)`

Returns two values: `(isOpenable, canOpen)`.

- **`isOpenable`** — `true` if the item is right-click-openable
  (sack, clam, simple chest, quest box, lockbox, wrapped gift —
  anything whose tooltip *could* show `<Right Click to Open>`).
  Unused wrapping paper is not openable.
- **`canOpen`** — `true` if the player can right-click *this specific
  instance* and trigger the open action right now. For unlocked-by-
  default items (clams, sacks) this matches `isOpenable`. For items
  with a lock (lockboxes), it's only true after the lock has been
  removed (rogue Pick Lock, key item, etc.) — so a priest looking at
  a fresh lockbox sees `(true, false)`, while a rogue who just
  picked it sees `(true, true)`. A wrapped gift is always
  `(true, true)`.

Both values are `nil` when the item data isn't cached yet (the client
then asks the server for it in the background) or when the location is empty /
invalid. Lets callers distinguish "data unknown" from "definitely
not openable".

There's no `ByID` variant — the `canOpen` check depends on the state of
one specific item copy, which you can only name via an itemLocation. If you only have an itemID, use
`C_Item.GetItemInfoInstant` to inspect the item type instead.

```lua
-- Loop a bag and gather every openable the player can act on now
for slot = 1, GetContainerNumSlots(0) do
    local _, canOpen = C_Container.IsContainerItemOpenable(0, slot)
    if canOpen then
        -- pickup + use; this slot is good to open
    end
end

-- Show a different hint depending on the lock state
local isOpenable, canOpen = C_Item.IsItemOpenable({bagID = 0, slotIndex = 1})
if isOpenable and not canOpen then
    print("This item is locked.")
end
```

## `C_Item.IsLocked(itemLocation)`

Returns `true` if the item is in the client-side "in-transaction"
lock state — picked up onto the cursor, mail-attached, trade-attached,
mid-swap, etc.

```lua
if C_Item.IsLocked({bagID = 0, slotIndex = 1}) then
    -- skip the action; slot is mid-transaction
end
```

The lock is **client-managed, server-confirmed**:

- The client sets the lock *optimistically* when you pick up, equip,
  or attach the item, before it sends the request to the server. UI
  greys immediately, no round-trip wait.
- The client clears the lock when the server confirms the
  transaction.

Listen for the `ITEM_LOCK_CHANGED` event (no payload — it fires on
every set and clear, and addons re-poll the items they care about) to
react without timed polling.

## `C_Item.LockItem(itemLocation)`

Set the client-side lock on a single item by location. This is the
same lock that the client sets before it sends a pickup or equip
request. Fires `ITEM_LOCK_CHANGED` the same way.

```lua
C_Item.LockItem({bagID = 0, slotIndex = 1})
```

> **Setting the lock doesn't make anything real happen on the server.**
> It's a pure client-side flag — the player's UI greys the item out
> until something clears it. No transaction packet is sent, no
> cancel-on-failure mechanism kicks in. Treat this as a UI hint for
> custom workflows (batch-equip preview, drag-target highlighting,
> etc.), not real transaction state.
>
> The lock stays until you call `UnlockItem` / `UnlockAllItems`, OR
> the server sends an update for the item, which clears it as a side
> effect.

## `C_Item.LockItemByGUID(itemGUID)`

Same as [`LockItem`](#c_itemlockitemitemlocation) but takes a GUID
string in the canonical `"0xHHHHHHHHLLLLLLLL"` format
[`C_Item.GetItemGUID`](#c_itemgetitemguiditemlocation) returns. This
can mark items the player doesn't currently have in bags/equipment —
trade window contents, mail attachments, freshly looted but not yet
bagged — as long as the client has the item loaded.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = INVSLOT_HEAD})
C_Item.LockItemByGUID(guid)
```

Same caveats as `LockItem` — purely client-side, doesn't affect any
real transaction state.

## `C_Item.PickupItem(itemInfo)`

Finds the item matching `itemInfo` and picks it up onto the cursor —
the equivalent of clicking it. From there the held item can be
dropped into a bag/equipment slot, deleted (`DeleteCursorItem`), sold
at a merchant, etc.

`itemInfo` accepts the same shapes as
[`C_Item.EquipItemByName`](#c_itemequipitembynameitem--dstslot) —
itemID number, bare `"item:N"` string, full chat link, or a localized
item name (matched case-insensitively against each candidate's
*decorated* name, random suffix included). Unlike the by-name equip/use
functions, the search covers **equipment (slots 1..19, checked first)
and then bags (0..4)**, so `PickupItem` picks up a worn item as readily
as a bagged one.

Returns nothing. Silently no-ops when:

- the input is `nil`, an empty string, or otherwise unparseable
- no matching item is found in equipment or bags
- the cursor is already holding something (`CursorHasItem()` is true)
- the matched item is locked (mid-transaction)

The function does not call the Lua `PickupInventoryItem` /
`PickupContainerItem` globals, so a hook on those globals does not run.
A picked-up bag item gets the client-side lock, the same as with a click.

```lua
-- Pick up a bagged item by name, then drop it into the off-hand slot:
C_Item.PickupItem("Linen Cloth")
PickupInventoryItem(17)  -- or EquipCursorItem(), etc.

-- Pick up a worn item by ID (unequips onto the cursor):
C_Item.PickupItem(2589)

-- From a chat link:
C_Item.PickupItem(itemLink)
```

## `C_Item.RequestLoadItemDataByID(item)` / `C_Item.RequestLoadItemData(itemLocation)`

Asks the server for the data of the item if the data is not cached.
Returns nothing.

`item` is an item ID or an item link. If `item` is missing, or is not a
number or a string, the function raises a usage error.
`RequestLoadItemData` raises a usage error when the location is not
valid or holds no item.

Each call fires `ITEM_DATA_LOAD_RESULT(itemID, success)` one time:
- If the data is cached, the event fires during the call, with `success`
  `true`.
- If the item ID is `0` or less, the event fires during the call, with
  `success` `false`.
- Otherwise the event fires when the server answers. When you call the
  function three times before the answer, the event fires three times.

`success` is `true` or `false`.

When `GetItemInfo` or another item function also waits on the same item,
`GET_ITEM_INFO_RECEIVED` fires too.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ITEM_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    -- event payload is in `arg1`, `arg2`, ... globals
    if event == "ITEM_DATA_LOAD_RESULT" and arg2 then
        local _, type = C_Item.GetItemInfoInstant(arg1)
        -- ...
    end
end)
C_Item.RequestLoadItemDataByID(2589)
```

> **Timing.** You can call `RequestLoadItemData` at addon load or at
> `PLAYER_ENTERING_WORLD`, also with an empty item cache. When the
> client loads the item by itself (for example an item in your
> inventory), the event fires when that data arrives. For other items
> (quest rewards, AH browse targets, and more), the request goes to the
> server after a short delay. If no data arrives in about 20–40 seconds,
> `ITEM_DATA_LOAD_RESULT(itemID, false)` fires.

## `C_Item.UnlockAllItems()`

Clears the lock on every item that the client has loaded. The client
does the same clear on `PLAYER_LEAVING_WORLD`. One
`ITEM_LOCK_CHANGED` fires at the end.

```lua
C_Item.UnlockAllItems()
```

Cheapest recovery if you don't know which item is stuck. Same caveat
as `UnlockItem`: this is purely client-side state — it won't cancel
any pending server-side transactions.

## `C_Item.UnlockItem(itemLocation)`

Force-clear the client-side lock on one item. Recovery primitive —
fires `ITEM_LOCK_CHANGED` so the UI refreshes.

```lua
C_Item.UnlockItem({bagID = 0, slotIndex = 1})
```

Useful when a transaction packet was sent but the server's
confirmation never arrived: the item stays visually greyed
indefinitely (the client clears all locks only at logout). This call gives you an in-session escape hatch.

> **Cursor / server state isn't touched.** Unlocking doesn't tell the
> server "cancel my transaction" — it only clears the local visual
> lock. If the item is genuinely mid-flight, the server's next
> update will set the lock right back. For cursor-cancel semantics,
> pair with the engine's `ClearCursor()`.

## `C_Item.UseAtCursor(item)`

Uses `item` at the world position under your cursor. This is the
ClassicAPI form of `[@cursor]` for on-use items with a ground target, for
example Iron Grenade or a demolition charge. You do not click the reticle.

`item` takes either of two forms:

- An item **reference**: an itemID, bare `"item:N"`, a full chat link, or a
  localized name — the shapes
  [`C_Item.UseItemByName`](#c_itemuseitembynameitem--unit) takes. The
  first matching item in your bags is used.
- An item **location**: `{bagID = B, slotIndex = S}`,
  `{equipmentSlotIndex = N}`, or an item GUID string — the shapes
  [`C_Item.GetItemID`](#c_itemgetitemiditemlocation) takes. A location names
  one exact item, so use it when you hold two stacks of the same thing and
  the one you mean matters.

```lua
C_Item.UseAtCursor(4068)            -- Iron Grenade at cursor
C_Item.UseAtCursor("Iron Grenade")
C_Item.UseAtCursor({ bagID = 0, slotIndex = 1 })
```

Returns `true` when the effect of the item lands at the cursor. Returns
`false` when:

- nothing is under the cursor, for example the sky
- the item has no ground target
- the item needs another target in addition to the ground position
- you do not carry the item, or the argument is not an item
- the game refuses the use, for example while you are shapeshifted

The position is the ground under the mouse, also behind a unit or a frame.
When nothing is under the cursor, the item is not used and you get the error
"You can't use that here", so such a call does not waste a grenade. An item
with no ground target is used normally, on your current target. Out-of-range
and too-near positions move as for
[`C_Spell.CastAtCursor`](Spell.md#c_spellcastatcursorspellidorname).

A reticle that is already up when you call this function is cancelled first.
The function only places the reticle that its own call opens.

## `C_Item.UseAtUnit(item, unit [, placeGroundSpell])`

Uses `item` at `unit`. This is the item form of
[`C_Spell.CastAtUnit`](Spell.md#c_spellcastatunitspellidorname-unit--placegroundspell),
and it covers both kinds of on-use item:

- An item with a ground target, for example Iron Grenade, lands at the feet
  of the unit. You do not click the reticle.
- An item with a unit target, for example a bandage, is used on the unit.
  Your current target does not change.

`item` accepts the same two forms as
[`C_Item.UseAtCursor`](#c_itemuseatcursoritem). `unit` is any unit token
(`"player"`, `"target"`, `"mouseover"`, `"party1"`, and more).

```lua
C_Item.UseAtUnit(4068, "target")            -- Iron Grenade at the target's feet
C_Item.UseAtUnit("Iron Grenade", "player")
C_Item.UseAtUnit({ bagID = 0, slotIndex = 1 }, "player")
C_Item.UseAtUnit("Linen Bandage", "party1") -- bandage party1
```

`placeGroundSpell` is `true` by default. If it is `false`, an item with a
ground target opens its reticle for you to click, and the function does not
place it.

Returns `true` when the item went out at the unit. With `placeGroundSpell`
set to `false`, a reticle left up for you also returns `true`. Returns
`false` when:

- you do not carry the item, or the argument is not an item
- the game refuses the use
- the unit is absent
- the unit is not a target that the item accepts

The function reads the unit before it uses the item. As a result, an absent
unit fails and the item is not used.

When `placeGroundSpell` is `true`, a reticle that is already up is cancelled
first. The function only places the reticle that its own call opens.

A unit token that names nothing at the moment, such as `"party3"` while you
are solo, returns `false`. A string that is not a unit token raises the
standard "Unknown unit" error, as `UnitHealth("garbage")` and
`C_Spell.CastAtUnit` do. That differs from
[`C_Item.UseItemByName`](#c_itemuseitembynameitem--unit), which does nothing
for an argument it cannot use.

## `C_Item.UseItemByName(item [, unit])`

Uses `item`. Returns nothing; silently no-ops when:

- the input is `nil`, an empty string, or otherwise unparseable
- the player does not have the item
- the game refuses the use — cooldown, locked item, level
  requirement, etc.

`item` takes either of two forms:

- An item **reference**: an itemID number, bare `"item:N"` string, a full
  chat link, or a localized item name — the shapes
  [`C_Item.EquipItemByName`](#c_itemequipitembynameitem--dstslot) takes.
  The first matching item in your bags is used. Name matching is
  case-insensitive against each candidate's *decorated* name (random suffix
  included), the same shared predicate `C_Item.IsEquippedItem` uses.
- An item **location**: `{bagID = B, slotIndex = S}`,
  `{equipmentSlotIndex = N}`, or an item GUID string — the shapes
  [`C_Item.GetItemID`](#c_itemgetitemiditemlocation) takes. A location names
  one exact item, so use it when you hold two stacks of the same thing and
  the one you mean matters.

The optional `unit` argument is a unit token (`"player"`, `"target"`,
`"focus"`, `"partyN"`, `"raidN"`, `"nameplateN"`, …) used as the cast
target for items that fire a spell (scrolls, traps, on-use targeted
effects). For self-use items (hearthstone, potions, food) the `unit`
argument has no effect, so passing one is harmless. Unrecognized
strings are treated as "no target" rather than raising, matching the
silently-no-op contract of `item`. An item with a ground effect is placed at
the position of `unit`, as with
[`C_Item.UseAtUnit`](#c_itemuseatunititem-unit--placegroundspell). `unit` can
also be `"cursor"`: an item with a ground effect then places it at the cursor,
as with [`C_Item.UseAtCursor`](#c_itemuseatcursoritem).

```lua
C_Item.UseItemByName("Hearthstone")                       -- hearth home
C_Item.UseItemByName(6948)                                -- same thing, by ID
C_Item.UseItemByName("Major Healing Potion")
C_Item.UseItemByName("Scroll of Stamina IV", "target")    -- buff your tank
C_Item.UseItemByName({ bagID = 0, slotIndex = 1 })        -- that exact slot
```

A single call covers every item category (food, potion, on-use spell,
scroll, quiver, and more). Unlike `UseContainerItem`, the call ignores
the merchant, repair, spell-targeting, and drop-on-bag cursor modes.
It always uses the item.

## `Get*ItemID` — companions to the engine's `Get*ItemLink` family

The stock API has ~14 `Get*ItemLink` functions covering every
frame that lets you mouse over an item (loot, merchant, quests,
auction, trade, mail, tradeskill, craft). To get the itemID, the
standard pattern is to call the `Link` function and scrape the
number out of the returned string with `gsub` / `match`.

These add the missing ID companions, so the whole `Get*ItemLink`
family has a 1-to-1 ID companion. Each returns the same itemID that
the link holds, with no string parsing required.

All return `nil` for an empty slot, an out-of-range index, or when
the relevant UI frame isn't open.

| Function | Companion to | Notes |
|----------|--------------|-------|
| `GetLootRollItemID(rollID)` | `GetLootRollItemLink` | Group-loot roll ID (from `START_LOOT_ROLL`). Covers the rolls in progress. |
| `GetLootSlotItemID(slot)` | `GetLootSlotLink` | 1-based slot. Returns `nil` for coin slots. |
| `GetMerchantItemID(index)` | `GetMerchantItemLink` | 1-based; the active merchant's inventory. |
| `GetQuestItemID(type, index)` | `GetQuestItemLink` | `type` is `"reward"` or `"choice"`; active quest-offer / completion UI. |
| `GetQuestLogItemID(type, index)` | `GetQuestLogItemLink` | Same args; reads the currently selected quest-log entry. |
| `GetTradePlayerItemID(slot)` | `GetTradePlayerItemLink` | 1..7; your side of the trade window. |
| `GetTradeTargetItemID(slot)` | `GetTradeTargetItemLink` | 1..7; the other player's side. |
| `GetAuctionItemID(type, index)` | `GetAuctionItemLink` | `type` is `"list"`, `"owner"`, or `"bidder"`. |
| `GetAuctionSellItemID()` | `GetAuctionSellItemInfo` | The item currently in the sell slot. No args. |
| `GetInboxItemID(mailID)` | `GetInboxItem` | 1-based mail index; nil for gold-only mail. |
| `GetTradeSkillItemID(index)` | `GetTradeSkillItemLink` | The recipe's *created item* itemID. |
| `GetTradeSkillReagentItemID(index, reagentIndex)` | `GetTradeSkillReagentItemLink` | reagentIndex is 1-based; reagents are densely packed (no skipping empty slots). |
| `GetCraftReagentItemID(craftIndex, reagentIndex)` | `GetCraftReagentItemLink` | Craft frame (enchanting / beast training) — same shape as tradeskill reagents. |
| `GetCraftSpellID(craftIndex)` | `GetCraftItemLink` | The craft frame's link is `Hspell:`, not `Hitem:` — so the companion is a **spellID**, not an itemID. Addons scraping for itemID get nil today; this returns the actual identifier. |

```lua
-- Drop-in for the typical scrape:
--   local id = tonumber((GetLootRollItemLink(rollID)):match("item:(%d+)"))
local id = GetLootRollItemID(rollID)

-- Plays nice with the existing data APIs:
if id then
    local _, _, _, _, _, classID = C_Item.GetItemInfoInstant(id)
    -- ...
end
```

> **Quest UI distinction.** `GetQuestItemID` reads the *active quest
> offer* (the QuestFrame you see when accepting/turning in a quest);
> `GetQuestLogItemID` reads the currently-selected entry in the
> *quest log*. The two cover different states intentionally — the same
> split as `GetQuestItemLink` / `GetQuestLogItemLink`.

> **`GetTradeSkillItemID` vs `GetCraftSpellID`.** Recipes are split
> across two UI frames: TradeSkill (smithing / alchemy /
> tailoring / etc., which always produce a finished item) and Craft
> (enchanting formulas / beast-training tomes, where the spell IS
> the deliverable). `GetTradeSkillItemID` returns the produced
> itemID; `GetCraftSpellID` returns the recipe spellID — because
> there's no produced item to point at.

## `GetAverageItemLevel()`

Returns `avgItemLevel, avgItemLevelEquipped, avgItemLevelPvp`.

- `avgItemLevel` is the average item level of the best gear that the
  player owns and can use. The function looks at equipped items, the
  bags, the bank and the bank bags. The bank window does not have to be
  open.
- `avgItemLevelEquipped` is the average item level of the items that
  the player wears.
- `avgItemLevelPvp` is always equal to `avgItemLevel`.

```lua
local overall, equipped, pvp = GetAverageItemLevel()
```

The function counts an item only if the player can use it. An item that
is red in its tooltip does not count. Shirts, tabards, bags, quivers and
ammo do not count.

The function keeps the best item for each kind of slot. For rings,
trinkets and one-hand weapons it also keeps the second best, because
the player can wear two of them. An item counts in one slot only.

The average uses the better of two weapon choices:

- One-hand: the main hand and the off hand, divided over 17 slots.
- Two-hand: the best two-hand weapon, divided over 16 slots.

The main hand and the off hand come from the weapons that the player
can hold together. If the player can dual wield, the off hand can be a
second one-hand weapon. If not, the off hand is a shield or an off-hand
item.

An empty slot counts as item level 0. When you remove an item, the
average goes down.

When a value changes, [`PLAYER_AVG_ITEM_LEVEL_UPDATE`](Events.md#player_avg_item_level_update-event)
fires.

**Item data that is not loaded.** If the data for an item is not
loaded, the function requests it. Until all requested data loads, the
function returns the last full result, or `0, 0, 0` before the first
one. When the data loads and the result changes,
`PLAYER_AVG_ITEM_LEVEL_UPDATE` fires.

## `GetInventoryItemDurability(invSlot)`

Returns `(current, maximum)` durability for the player's equipped item
at `invSlot` (1-based, character-pane slots 1..19), or nothing if the
slot is empty or the item has no durability concept (rings, trinkets,
necks, backs, shirts, tabards, etc.).

```
current, maximum = GetInventoryItemDurability(invSlot)
```

```lua
local cur, max = GetInventoryItemDurability(INVSLOT_CHEST)
if cur then
    -- cur, max are positive integers (e.g. 65, 65 for full chest)
end

-- Items without durability return nothing — both locals are nil:
local cur, max = GetInventoryItemDurability(INVSLOT_FINGER1)
-- cur == nil, max == nil
```

> **Player-only.** `GetInventoryItemDurability` takes only the slot, no
> unit token. The server does not send the equipment durability of
> inspect targets or party members, so no function can return it for
> other units.

> **`(0, max)` vs nothing.** Items that have a durability concept but
> are currently broken (`current == 0`, `max > 0`) still return
> `(0, max)`. The "nothing" return is reserved for items that have no
> durability fields populated at all — `max` is the discriminator,
> the same rule as `GetInventoryItemBroken`.

## `GetInventoryItemID(unit, slot)`

Returns the itemID of the item equipped at `slot` (1-based) on `unit`,
or `nil` if the slot is empty / the unit isn't valid / the unit doesn't
expose its equipment to the local client. Same arg shape as
`GetInventoryItemLink(unit, slot)` — drop-in for code that just needs
the ID and would otherwise have to parse the link string.

- For `"player"` (and any token resolving to the local player, e.g.
  `"target"` when self-targeted): supports the full slot range
  (equipment 1..19, bag slots 20..23, bank slots, and more).
- For other players (`"target"`, `"party1"..party4"`, inspect
  targets): uses the equipment that the server shows for the unit.
  Equipment slots 1..19 only.
- For NPCs, creatures, pets, and totems: returns `nil`. The client has
  no equipment data for units that are not players. `GetInventoryItemLink`
  can crash the client on the same input. This function does not.

```lua
local id = GetInventoryItemID("player", INVSLOT_HEAD)
if id then
    local _, type, subtype = C_Item.GetItemInfoInstant(id)
    -- ...
end

-- Inspect a party member without parsing a hyperlink:
local headID = GetInventoryItemID("party1", INVSLOT_HEAD)
```

## `GetInventoryItemRepairCost(invSlot)`

Returns the cost in copper to repair the player's equipped item at
`invSlot`. Same value `GameTooltip:SetInventoryItem` returns as its
third out-parameter.

```
copperCost = GetInventoryItemRepairCost(invSlot)
```

```lua
local cost = GetInventoryItemRepairCost(INVSLOT_CHEST)
if cost > 0 then
    -- e.g. cost == 12345
end
```

Returns `0` for slots that are empty, items without a durability
concept, fully-repaired items, or items whose stats aren't cached yet
(rare — happens briefly after login, before the server sends the data
for newly-seen items). A slot that is not a number raises a usage
error.

> **Player-only**, same constraint as
> [`GetInventoryItemDurability`](#getinventoryitemdurabilityinvslot)
> — other units' durability isn't broadcast.

> **Discount is vendor-context-dependent.** The faction-rep + PvP
> rank discount is only applied when the player has a merchant
> window open. Called from anywhere else, you get the raw,
> undiscounted base cost.
>
> For consistent "what will I pay" semantics inside addons, only
> trust this value when `MerchantFrame:IsShown()` is true — or call
> it once per merchant-visit and cache.

The raw cost depends on the item subclass, the slot type, and the
item quality. The discount — when applicable — stacks faction reputation with the merchant
(Friendly+ unlocks a base 5%) and PvP rank (Sergeant Major+ adds
another 5%, Knight-Lieutenant+ stacks one more).

This is a ClassicAPI addition — there is no standalone Lua function for
per-item repair cost otherwise; the only other way to read it is the
tooltip's third return value.

## `GetInventoryItemsForSlot(slot, returnTable [, transmogrify])`

Populates `returnTable` with every item in the player's equipment
and bags that's eligible to be equipped in `slot` (1..19). Returned
table is keyed by the packed [ItemLocation
bitfield](EquipmentSet.md) — same encoding
`C_EquipmentSet.GetItemLocations` uses — with the itemLink as the
value. Returns the same `returnTable` reference for chaining.

```lua
local t = {}
GetInventoryItemsForSlot(16, t)   -- mainhand
for loc, link in pairs(t) do
    -- loc is a number like 0x00300103; link is "|c…|Hitem:…|h[…]|h|r"
end
```

| slot | Eligible InventoryTypes |
|------|-------------------------|
| 1 HEAD, 2 NECK, …, 10 HANDS | The slot's matching InventoryType |
| 11, 12 FINGER | INVTYPE_FINGER (11) — items appear under both ring slots |
| 13, 14 TRINKET | INVTYPE_TRINKET (12) |
| 15 BACK | INVTYPE_CLOAK (16) |
| 16 MAINHAND | INVTYPE_WEAPON (13), INVTYPE_2HWEAPON (17), INVTYPE_WEAPONMAINHAND (21) |
| 17 OFFHAND | INVTYPE_WEAPON (13), INVTYPE_SHIELD (14), INVTYPE_WEAPONOFFHAND (22), INVTYPE_HOLDABLE (23) |
| 18 RANGED | INVTYPE_RANGED (15), INVTYPE_THROWN (25), INVTYPE_RANGEDRIGHT (26) |
| 5 CHEST | INVTYPE_CHEST (5), INVTYPE_ROBE (20) |
| 19 TABARD | INVTYPE_TABARD (19) |

The table has two adjustments:

- 2H weapons (`INVTYPE_2HWEAPON`) confined to the mainhand slot
  only. There is no titanic-grip mechanic, and the server would
  reject an offhand equip anyway.
- `INVTYPE_WEAPONMAINHAND` / `WEAPONOFFHAND` confined to their
  literal slot rather than "either hand".

The `transmogrify` arg is accepted and ignored. There is no
transmog system to query against, and the flag's effect
(broader cross-eligibility for visual swaps) reduces to the
regular equip check here. Private servers like Turtle WoW layer
their own transmog systems on top; this function doesn't
currently plumb the flag through to any of them.

> **Bank items aren't included.** Addons that want bank items need
> their own bank scan with the bank UI open.

## `SetInventoryPortraitTexture(texture, unit, slot)`

Sets a texture to the icon of the item in an inventory slot of a
player, cut to a round portrait.

```lua
SetInventoryPortraitTexture(myTexture, "player", 16)   -- main hand
```

- `unit` must be a player. For other units, the texture is cleared.
- `slot` is an inventory slot number, the same number that
  `GetInventoryItemTexture` takes. `0` is the ammo slot.
- If the slot is empty, the texture is cleared.
- A `slot` that is not an inventory slot causes an error. The error
  messages spell the name as `SetInventoryPortaitTexture`.

## `GetItemIcon(item)` / `C_Item.GetItemIcon(itemLocation)` / `C_Item.GetItemIconByID(item)`

Three accessors that all return the icon path for an item, differing only in
how you address the item:

| Function                             | Input                     |
|--------------------------------------|---------------------------|
| `GetItemIcon(item)`                  | itemID, `"item:NNN"` string, chat link, or the name of an item you carry (global) |
| `C_Item.GetItemIcon(itemLocation)`   | `{equipmentSlotIndex=N}` or `{bagID=B, slotIndex=S}` |
| `C_Item.GetItemIconByID(item)`       | itemID, `"item:NNN"` string, chat link, or the name of an item you carry |

All three return the icon path string (e.g. `"Interface\\Icons\\INV_Misc_Rune_01"`),
or `nil` if the item isn't in the client-side cache, the slot is empty, or
the display info record is missing. The path is suitable for direct use
with `texture:SetTexture(...)`.

```lua
local path = GetItemIcon(6948)                                -- "Interface\\Icons\\INV_Misc_Rune_01"
local path = C_Item.GetItemIcon({equipmentSlotIndex = INVSLOT_HEAD})
local path = C_Item.GetItemIconByID("|cff...|Hitem:6948:0:0:0|h[Hearthstone]|h|r")
```

> **`iconID`-vs-path deviation.** This value can be a `fileID:number`
> elsewhere. There is no fileID system here — same situation as
> [`C_Spell.GetSpellTexture`](Spell.md#c_spellgetspelltexturespellid) and
> [`C_Spell.GetSpellInfo`](Spell.md#c_spellgetspellinfospellid--buf)'s `iconID` field.
> These functions return the path string everywhere for consistency.

Equivalent to the global `GetItemIcon` and the `C_Item.GetItemIcon` /
`GetItemIconByID` family.

## `IsDualWielding()`

Returns `true` if the player can dual wield and has a weapon in the
off-hand slot. Otherwise it returns `false`.

```lua
if IsDualWielding() then ... end
```

A shield or a held item (tome, orb, libram) in the off hand does not
count. The result is also `false` until the client has the off-hand
item's data.

## `Item` objects

These functions make an item object (`ItemMixin`):

- `Item:CreateFromItemID(itemID)`
- `Item:CreateFromItemLink(itemLink)`
- `Item:CreateFromItemGUID(itemGUID)`
- `Item:CreateFromBagAndSlot(bagID, slotIndex)`
- `Item:CreateFromEquipmentSlot(equipmentSlotIndex)`
- `Item:CreateFromItemLocation(itemLocation)`

Its methods read the item through `C_Item`. Some of them are `GetItemID`,
`GetItemName`, `GetItemLink`, `GetItemIcon`, `GetItemQuality` and
`GetStackCount`. The methods that read the item's data return `nil` until
that data is in the cache.

When the load of the item's data ends, `item:ContinueOnItemLoad(callback)`
calls `callback(itemID, success)`. If the data is already in the cache, the
call occurs immediately. If the data loaded, `success` is `true`. If the load
fails (for example, the server has no item with this ID), the callback also
occurs, with `success` set to `false`. If the item is empty (for example, an
empty bag slot), `ContinueOnItemLoad` raises an error.

`item:ContinueWithCancelOnItemLoad(callback)` does the same, and returns a
function. A call to that function cancels the callback before it occurs.

```lua
local item = Item:CreateFromItemID(19019)
item:ContinueOnItemLoad(function(itemID, success)
    if success then
        print(item:GetItemLink())
    end
end)
```

`ItemEventListener` and `QuestEventListener` are the listeners behind these
callbacks. When the data of a quest loads,
`QuestEventListener:AddCallback(questID, callback)` calls
`callback(questID, success)`. If the load fails, the callback does not occur.
