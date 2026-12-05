# GameTooltip

## `GameTooltip:SetItemByID(itemID)`

Renders an item tooltip from just an itemID. The
alternative is constructing an item hyperlink and calling
`SetHyperlink` — `tooltip:SetHyperlink("item:" .. id .. ":0:0:0:0:0:0:0")`
— which works but forces every caller to know the hyperlink format.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetItemByID(6948)  -- Hearthstone
GameTooltip:Show()
```

> **Item cache caveat.** The client loads item data into its item
> cache only when the player encounters an item. For an itemID the
> player has never seen, the tooltip renders only the name. Full data
> appears when the cache has the item.
>
> Make sure that the item is cached before you open the tooltip:
>
> ```lua
> if C_Item.IsItemDataCachedByID(itemID) then
>     GameTooltip:SetItemByID(itemID)
> else
>     C_Item.RequestLoadItemDataByID(itemID)
>     -- register for ITEM_DATA_LOAD_RESULT(loadedItemID, success)
>     -- and call SetItemByID once the matching itemID arrives
> end
> ```
>
> This caching behavior matches what `C_Item.GetItemInfoInstant`
> documents — same underlying cache. The same
> caveat applies with `C_Item.RequestLoadItemData(itemLocation)` /
> `Item:OnItemLoad`-style continuation.

## `GameTooltip:SetItemByGUID(itemGUID)`

Renders the tooltip for a specific item *instance* identified by
GUID — same string `C_Item.GetItemGUID` returns
(`"0xHHHHHHHHLLLLLLLL"`). Distinct from `SetItemByID`: this shows
that specific item copy, so the tooltip includes enchant
lines, random-suffix-decorated name + bonuses, and locked/broken
state — the same depth `SetBagItem` / `SetInventoryItem` would
produce for that specific copy.

```lua
local guid = C_Item.GetItemGUID({ equipmentSlotIndex = 10 }) -- legs
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetItemByGUID(guid)
GameTooltip:Show()
```

After this call, `GameTooltip:GetItem()` returns the full
`item:N:enchant:gem:gem:gem:gem:suffix:unique`-style link. It has the
same shape that `GetInventoryItemLink` / `GetContainerItemLink` give
for the same slot.

Silent no-op when the GUID is malformed, the item isn't currently
loaded in the client (e.g. items only the server knows about), or
the GUID belongs to an object that is not an item (a creature or
gameobject GUID does not match).

## `GameTooltip:SetUnitAura(unit, index, [filter])`

Unified-aura method. `index` counts the auras that `filter` selects, in the
same order as `C_UnitAuras.GetAuraDataByIndex`. Thus an index that you got
from `GetAuraDataByIndex` opens the tooltip of the same aura when you give the
same filter. `filter` takes all the `C_UnitAuras` tokens, for example
`"HARMFUL|PLAYER"`. Without a filter, the index counts buffs. If no aura has
that index, the tooltip does not change.

The tooltip is the same as the one from `SetUnitBuff` or `SetUnitDebuff`. When
the aura has a known end time, the tooltip also has a last line with the time
left. That end time is the `expirationTime` that `UnitAura` gives. The line
does not update by itself. To make it count down, call `SetUnitAura` again
while the tooltip is open.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetUnitAura("player", 1, "HELPFUL")         -- first buff
GameTooltip:SetUnitAura("target", 1, "HARMFUL|PLAYER")  -- your first debuff
GameTooltip:SetUnitAura("player", 1)                    -- defaults to HELPFUL
GameTooltip:Show()
```

`SetUnitBuff` and `SetUnitDebuff` index their own slot ranges. These ranges
differ from the `C_UnitAuras` order, for example when a debuff sits in a buff
slot. This method translates between the two.

For a group member that is out of range, only the `HELPFUL` or `HARMFUL` part
of `filter` applies.

## `GameTooltip:SetUnitAuraByAuraInstanceID(unit, auraInstanceID, [filter])` / `SetUnitBuffByAuraInstanceID` / `SetUnitDebuffByAuraInstanceID`

Shows the tooltip of the aura that has the instance ID `auraInstanceID` on
`unit`. The tooltip is the same as the one from `SetUnitAura`. If the aura
does not pass `filter`, or no aura on the unit has the ID, the tooltip does
not change.

- `SetUnitAuraByAuraInstanceID` accepts buffs and debuffs when `filter` has no
  `HELPFUL` or `HARMFUL` token.
- `SetUnitBuffByAuraInstanceID` accepts only buffs, and
  `SetUnitDebuffByAuraInstanceID` accepts only debuffs. The other tokens of
  `filter` still apply, for example `PLAYER`.

Only an aura in the unit's aura list has an instance ID. Thus these methods
show nothing for a group member that is out of range.

```lua
local d = C_UnitAuras.GetAuraDataByIndex("target", 1, "HARMFUL")
if d and d.auraInstanceID then
    GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
    GameTooltip:SetUnitAuraByAuraInstanceID("target", d.auraInstanceID)
end
```

## `GameTooltip:AddTexture(texture)`

Puts a texture at the start of the tooltip's last line and moves the text of
that line to the right of the texture. Returns `true` when the texture was
added, `false` when it was not.

```lua
GameTooltip:AddLine("Hearthstone")
GameTooltip:AddLine("Use: Returns you to your home inn.")
GameTooltip:AddTexture("Interface\\Icons\\INV_Misc_Rune_01")
GameTooltip:Show()
```

The call adds no texture and returns `false` in these cases:

- The tooltip has fewer than two lines. The first line cannot have a texture.
- The tooltip already has three textures.
- The last line already has a texture.
- The line above the last line has a texture. Put at least one line without
  a texture between two textured lines.

`ClearLines` and every `Set*` call remove the textures. Each texture is
12x12. Do not resize or move a texture after you add it: the text of the
line does not move with it.

## `GameTooltip:SetSpellByID(spellID [, isPet [, showSubtext]])`

Shows the tooltip of a spell. The spell can be any spell ID, also a spell
that the player did not learn.

| Argument | Type | Description |
|---|---|---|
| `spellID` | number | The ID of the spell. |
| `isPet` | boolean | If `true`, the cost, range, and cooldown are those of the pet. The default is `false`. |
| `showSubtext` | boolean | If `true`, the rank shows to the right of the spell name. The default is `false`. |

Returns `1` when the tooltip shows a cooldown that counts down. Otherwise,
returns `nil`. The tooltip shows the remaining cooldown only for a spell
with a cooldown of 1 minute or more.

If `spellID` is not a number, or is less than 0, the function raises an
error. If no spell has this ID, the tooltip clears and hides.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetSpellByID(133)              -- Fireball
GameTooltip:SetSpellByID(133, false, true) -- Fireball, with its rank
GameTooltip:Show()
```

## `GameTooltip:AddSpellByID(spellID [, isPet [, showSubtext]])`

Adds the tooltip of a spell below the lines that the tooltip already shows.
The tooltip does not clear first. The arguments and the return value are the
same as for [`SetSpellByID`](#gametooltipsetspellbyidspellid--ispet--showsubtext).

Use this function to make one tooltip from more parts, for example a header
line and a spell.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:AddLine("Rank 3 grants:")
GameTooltip:AddSpellByID(133)  -- Fireball, below the header
GameTooltip:Show()
```

This function does not change the value of
[`GetSpell`](#gametooltipgetspell). `GetSpell` continues to give the spell
of the tooltip before the added lines. If no spell has this ID, the function
adds no lines.

## `GameTooltip:GetItem()`

Returns `(name, link, itemID)` for whichever item the tooltip is
currently displaying, or nothing if it isn't showing an item. The
standard call returns only `(name, link)`; we extend with `itemID` as a third
return so callers don't have to gsub-extract it from the link.

The tooltip forgets the item when it hides, and before the next `Set*`
call.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")

-- SetItemByID — no per-instance data, basic link returned
GameTooltip:SetItemByID(6948)
local name, link, id = GameTooltip:GetItem()
-- name = "Hearthstone"
-- link = "|cffffffff|Hitem:6948:0:0:0:0:0:0:0|h[Hearthstone]|h|r"
-- id   = 6948

-- SetInventoryItem — full dressed link with enchant + random suffix
GameTooltip:SetInventoryItem("player", INVSLOT_BACK)
local name, link, id = GameTooltip:GetItem()
-- name = "Superior Cloak of the Eagle"   -- decorated name, agrees with the link
-- link = "|cff1eff00|Hitem:9805:247:843:0|h[Superior Cloak of the Eagle]|h|r"
-- id   = 9805
```

Two link paths:

| Set* path | Link form | Dressing |
|---|---|---|
| `SetBagItem`, `SetInventoryItem`, `SetLootItem`, `SetMerchantItem`, … | Full dressed link | Enchant ID, random-suffix factor, unique ID, suffix-decorated name |
| `SetItemByID`, `SetHyperlink` (item:N with no instance data) | Basic colored link | itemID + cached quality + cached name only |

The dressed-link path works for items not in player inventory
(merchant, loot, mailbox, trade window, and more). It works for any
item copy that the client has loaded.

Returns nothing for: non-item tooltip, an uncached itemID on the
basic-link path (the client then asks the server for the item in the
background), or empty name.

## `GameTooltip:GetSpell()`

Returns `(name, rank, spellID)` for whichever spell the tooltip is
currently displaying, or nothing if it isn't showing a spell. It works
after every `SetX` call that shows a spell (`SetSpell`, `SetSpellByID`,
`SetUnitBuff`/`SetUnitDebuff`, `SetTalent`, and more). The tooltip
forgets the spell on the next `Clear` / `Hide`.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetSpellByID(25306)
local name, rank, spellID = GameTooltip:GetSpell()
-- name = "Fireball"
-- rank = "Rank 12"
-- spellID = 25306
```

`rank` is the empty string (not nil) for spells that have no rank
text — most racials, talent passives, and proc-triggered
spells. The rank position is always populated.

## `GameTooltip:HasItem()` / `GameTooltip:HasSpell()`

Boolean companions to `GetItem` / `GetSpell`. Return `true` if the
tooltip is currently displaying an item / spell, `false` otherwise.
Cheaper than `GetItem` / `GetSpell` when all you need is the
predicate. They do no lookup and build no link.

```lua
if GameTooltip:HasItem() then
    local _, link = GameTooltip:GetItem()
    -- only do the GetItem work when we actually need it
end
```

## `GameTooltip:GetUnit()` / `GameTooltip:GetUnitGUID()` / `GameTooltip:HasUnit()`

`GetUnit()` returns `(name, unitToken)` for the unit that the tooltip
shows. It returns nothing if the tooltip does not show a unit.

- `name` is the unit's display name. This is the same string that is
  in the tooltip header. For a remote unit that is not in the cache
  yet, it is `"UNKNOWNOBJECT"` or `"Unknown Being"`.
- `unitToken` is the string that was given to `SetUnit`, as it was
  given (for example `"target"`, `"party2"`, `"focus"`). For the
  tooltip that shows when the cursor is on a unit in the world, it is
  `"mouseover"`. For the tooltip that shows when the cursor is on a
  unit frame with a `unit` attribute, it is the frame's unit (for
  example `"party1"`). This token also works for a group member who
  is offline or far away, but `"mouseover"` does not.

`GetUnitGUID()` returns `(name, guidString)`. `guidString` has the
`"0xHHHHHHHHLLLLLLLL"` format of [`UnitGUID(unit)`](Unit.md#unitguidunit).
Use it when you must identify the unit after its token changes. For
example, `"mouseover"` does not point to the unit after the cursor
moves away, but the GUID stays the same.

`HasUnit()` returns `true` if the tooltip shows a unit.

`IsUnit(unit)` returns `1` if `unit` names the unit that the tooltip
shows, and `nil` if not. It compares units, not token strings. For
example, if the tooltip shows your target and your target is you, then
`IsUnit("target")` and `IsUnit("player")` both return `1`. A string that
is not a unit token gives `nil`.

```lua
GameTooltip:SetUnit("target")
local name, unit = GameTooltip:GetUnit()
-- name = "Hogger", unit = "target"

local _, guid = GameTooltip:GetUnitGUID()
-- guid = "0xF130001234..." (Creature) or "0x000000...ABC123" (Player)

if GameTooltip:HasUnit() then
    -- fast check, no name lookup
end

if GameTooltip:IsUnit("mouseover") then
    -- the tooltip shows the unit under the cursor
end
```

> **Note:** If a tooltip continues to show a unit from `SetUnit`, and
> the cursor then moves onto the same unit in the world, `GetUnit()`
> continues to return the `SetUnit` token, not `"mouseover"`.

## `GameTooltip:GetGameObject()` / `GameTooltip:HasGameObject()`

`GetGameObject()` returns `(name, id, guid)` for whichever gameobject
the tooltip is currently displaying, or nothing if it isn't showing
one. `name` is the cached display name (or `""` until the gameobject
cache has loaded the record). `id` is the gameobject's template /
entry — same key `gameobjectcache.wdb` uses, and what the server
sent in the spawn packet. `guid` is the canonical
`"0xHHHHHHHHLLLLLLLL"` format.

`HasGameObject()` is the boolean companion — returns `true` if the
tooltip is currently displaying a gameobject (cheap, no lookup).

```lua
-- Mouse over a chest, vein, signpost, etc. then:
local name, id, guid = GameTooltip:GetGameObject()
-- name = "Iron Deposit"
-- id   = 1731
-- guid = "0xF110000006C30000..."

if GameTooltip:HasGameObject() then
    -- cheap predicate
end
```

There is **no Lua-callable `SetGameObject` method**
— gameobjects only populate the tooltip via in-world mouseover. Every
later `SetX` call clears the gameobject, the same as for `HasUnit` /
`HasSpell` / `HasItem`.

Returns nothing for: tooltip not showing a gameobject, or the
gameobject is no longer visible to the client. `HasGameObject()` stays
true in the latter case — the tooltip still holds the GUID after the
object is gone.

## `GameTooltip:GetOwner()`

Returns the frame that called `tooltip:SetOwner(frame, anchor)`, or
`nil` if the tooltip hasn't been owned by anyone since its last
`Clear` / `Hide`. The stock API has `SetOwner` and `IsOwned`, but
no matching reader. This method adds it.

```lua
GameTooltip:SetOwner(SomeFrame, "ANCHOR_TOPLEFT")
local owner = GameTooltip:GetOwner()
-- owner == SomeFrame
```

Returns only the owner frame, not `(owner, anchorPoint)`. The anchor
string is reachable via the stock
[`GameTooltip:GetAnchorType()`](https://wowwiki-archive.fandom.com/wiki/API_GameTooltip_GetAnchorType).

## `GameTooltip:SetAnchorType(anchorType [, xOffset [, yOffset]])`

Changes how the tooltip is anchored to its owner, and moves the tooltip
there. It takes the same anchor names as `SetOwner`. The offsets are in
pixels, and both default to `0`.

```lua
GameTooltip:SetAnchorType("ANCHOR_RIGHT", 10, 0)
```

A tooltip that has no owner keeps its anchor type. An anchor name that
is not known means `ANCHOR_LEFT`.

## `ANCHOR_TOP` and `ANCHOR_BOTTOM`

`SetOwner` and `SetAnchorType` accept these two anchor names, and
`GetAnchorType` returns them.

- `ANCHOR_TOP` puts the bottom edge of the tooltip on the top edge of
  the owner.
- `ANCHOR_BOTTOM` puts the top edge of the tooltip on the bottom edge
  of the owner.

## `GameTooltip:GetMinimumWidth()` / `GameTooltip:GetPadding()`

`GetMinimumWidth()` returns the width that `SetMinimumWidth` set. It
returns a second value, which is always `nil`.

`GetPadding()` returns the padding of the tooltip in layout units, not
in the pixels that `SetPadding` takes.

## `GameTooltip:SetTalentByID(talentID)`

Renders a tooltip for the talent identified by `Talent.dbc` primary
key — the natural pair to
[`GetTalentIDByIndex`](Talent.md#gettalentidbyindextabindex-talentindex-classid).
Works for any class's talents, not just the player's.

Two-tier resolution:

| Tier | When it applies | Tooltip rendered |
|------|-----------------|------------------|
| Player class (rich) | `talentID` belongs to one of the player's loaded tabs | Full talent tooltip — name, "Rank N/M", description, prereqs, "click to learn" prompts |
| Cross-class (fallback) | `talentID` is from another class | Spell tooltip for the talent's rank-1 spellID — name, cast time, range, mana cost, description |

The fallback exists because the client has full talent data only for
the player's own class. For other classes, the method shows the rank-1
spell tooltip of the talent — functionally "what does this talent do?"
without the rank counter. A cross-class tooltip does not show the
talent name or the "Rank 0/N" line.

Silent no-op (no tooltip change) when `talentID` doesn't match any
record in `Talent.dbc`, or is not positive. A `talentID` that is nil or
not a number raises a usage error.

```lua
-- Player's own class — rich tooltip
local talentID = GetTalentIDByIndex(1, 9)        -- player's tab 1, talent 9
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetTalentByID(talentID)
GameTooltip:Show()

-- Other class — spell tooltip for the talent's primary ability
GameTooltip:SetTalentByID(2065)                   -- works regardless of player class
GameTooltip:Show()
```

## `GameTooltip:SetInventoryItemByID(itemID)`

Renders the tooltip for the **equipped instance** of `itemID` —
walks character-pane slots 1..19, finds the matching item, and
shows it with its actual enchants, random-suffix stats, and
broken/locked state. Distinct from
[`SetItemByID`](#gametooltipsetitembyiditemid), which shows the
clean ItemSparse data with no instance-specific decorations.

For example, on a pair of boots with a run-speed enchant equipped:

| Method | Renders |
|--------|---------|
| `SetItemByID(<bootsID>)` | Base boots tooltip — name, armor, durability, level req. **No enchant.** |
| `SetInventoryItemByID(<bootsID>)` | Same plus `Enchanted: Minor Speed` and any random-suffix lines. |

Silent no-op if the item isn't currently equipped — fall back to
`SetItemByID` for unworn items, or check via
[`C_Item.IsEquippedItem`](Item.md#c_itemisequippeditemitem) first.

When the player has duplicates of the same itemID equipped
(matched MH/OH weapons, identical rings, identical trinkets), the
**lower-numbered slot wins** — MAINHAND before OFFHAND, FINGER1
before FINGER2, TRINKET1 before TRINKET2.

```lua
local _, _, _, _, _, _, _, _, _, _, _, _, _, link = GetItemInfo(itemID)
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
if C_Item.IsEquippedItem(itemID) then
    GameTooltip:SetInventoryItemByID(itemID)  -- shows enchants/suffix
else
    GameTooltip:SetItemByID(itemID)            -- shows base stats
end
GameTooltip:Show()
```

## `GameTooltip:SetHyperlink(link)`

Shows the tooltip for a link. The link can be a full chat link or only its
payload (the text between `|H` and `|h`). The method also shows `spell:`
and `quest:` links.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetHyperlink("|cff9d9d9d|Hitem:7073:0:0:0|h[Broken Fang]|h|r")
GameTooltip:SetHyperlink(C_Spell.GetSpellLink(133))   -- "spell:133:0" inside
GameTooltip:SetHyperlink("quest:783")
```

| Link | Shows |
| --- | --- |
| `\|H<payload>\|h[text]\|h` | The tooltip for the payload, as in the rows below |
| `item:` | The item tooltip |
| `enchant:<spellID>` | The spell tooltip, for an Enchanting formula or a trade-skill recipe (such as a [`GetTradeSkillRecipeLink`](TradeSkillUI.md#gettradeskillrecipelinkindex) link) |
| `spell:<spellID>` | The spell tooltip of [`SetSpellByID`](#gametooltipsetspellbyidspellid--ispet--showsubtext), with the rank and without the cooldown |
| `quest:<questID>[:level]` | The quest title, then the objectives text. Tokens such as `$N` are expanded, as in the quest log. |

Other link types (for example `achievement:` and `talent:`) raise the error
"Unknown link type".

If the spell ID or quest ID is not valid, the tooltip is empty.

A quest link reads the quest cache. If the quest is not in the cache, the
tooltip is empty (a scanning tooltip gets `NumLines() == 0`). The client
then asks the server for the quest, with the same query the quest log
sends. Call `SetHyperlink` again after the data arrives. To know when the
data arrives, call
[`C_QuestLog.RequestLoadQuestByID`](Quest.md#c_questlogrequestloadquestbyidquestid)
and wait for `QUEST_DATA_LOAD_RESULT`.

## `GameTooltip:SetHyperlinkCompareItem("itemLink" [, offset, shiftButton, comparisonTooltip])`

Fills the tooltip with an item that the player has **equipped** in the
slot of the given item. The tooltip shows a grey `Currently Equipped`
header, then the tooltip of the equipped item. If you give
`comparisonTooltip`, a green and red list of stat changes comes after it.
This is the method behind item-comparison ("shopping") tooltips.
`FrameXML`'s `GameTooltip_ShowCompareItem` uses it.

Call it on the tooltip that shows the comparison. This is usually
`ShoppingTooltip1` or `ShoppingTooltip2`, but any `GameTooltipTemplate`
frame works.

| Arg | Meaning |
|-----|---------|
| `itemLink` | Required. The item to compare (chat link, `item:` string, or itemID). Its slot selects the equipped item. |
| `offset` | Optional, 1-based, default 1. Selects which equipped item to show when the slot holds more than one. See the list below. |
| `shiftButton` | Accepted, with no effect. |
| `comparisonTooltip` | Optional. A tooltip that shows the compared item, usually the tooltip that the player hovers. If it shows an item, the stat changes of that item against the equipped item come after the equipped item. If you do not give it, no stat changes show. |

How `offset` selects the equipped item:

- Rings and trinkets: `offset` counts only the filled slots. If only the second ring slot has a ring, `offset` 1 shows that ring.
- One-hand weapons and two-hand weapons: if both hands hold an item, `offset` 1 shows the off hand and `offset` 2 shows the main hand. If only one hand holds an item, `offset` 1 shows it.
- Main-hand-only weapons: `offset` 1 shows the main hand.
- Shields, off-hand weapons, and held items: `offset` 1 shows the off hand. If the off hand is empty and the main hand holds a two-hand weapon, `offset` 1 shows that weapon.
- All other items: `offset` 1 shows the item in the one slot.

**Returns** `1` when the method filled the tooltip. It returns `nil` when
the link is not valid, the item is not cached, the item does not go in an
equipment slot, or no equipped item matches `offset`. When it returns
`nil`, the tooltip does not change.

The stat changes cover the same keys as
[`C_Item.GetItemStats`](Item.md#c_itemgetitemstatsitemlink--stattable) (base stats,
resistances, weapon DPS, and on-equip-spell bonuses like crit, attack
power, and spell power). The compared item includes its random suffix.
The colors are the `INCREASE_STAT_COLOR` and `DECREASE_STAT_COLOR` of the
client. The method only fills the tooltip. The caller anchors and shows it.

```lua
-- Compare the hovered item against what's equipped:
local _, link = GameTooltip:GetItem()
ShoppingTooltip1:SetOwner(GameTooltip, "ANCHOR_NONE")
if ShoppingTooltip1:SetHyperlinkCompareItem(link, 1, nil, GameTooltip) then
    ShoppingTooltip1:Show()
end
ShoppingTooltip2:SetOwner(GameTooltip, "ANCHOR_NONE")
if ShoppingTooltip2:SetHyperlinkCompareItem(link, 2, nil, GameTooltip) then
    ShoppingTooltip2:Show()  -- second ring, trinket, or hand
end
```

## `GameTooltip:IsEquippedItem()`

Returns `true` when the item the tooltip is **currently displaying** is
equipped in one of the player's character-pane slots (1..19).

Works regardless of how the tooltip was populated — link paths
(`SetItemByID`, `SetHyperlink`) and item-copy paths (`SetInventoryItem`,
`SetBagItem`, `SetItemByGUID`, …) both resolve to the displayed item.
Returns `false` for a tooltip that isn't showing an item (e.g. a spell
tooltip) with no false positives.

```lua
GameTooltip:SetInventoryItem("player", INVSLOT_HAND)
if GameTooltip:IsEquippedItem() then ... end  -- true

GameTooltip:SetBagItem(0, 1)
if GameTooltip:IsEquippedItem() then ... end  -- false unless that item is also worn
```

## `GameTooltip:SetFrameStack([showHidden, showRegions, highlightIndexChanged])`

Fills the tooltip with the frames under the cursor and returns the
highlighted entry. This is the method that `/fstack` uses. The method also
shows the tooltip, so set an owner first.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_NONE")
GameTooltip:SetPoint("BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", -20, 20)
local highlight = GameTooltip:SetFrameStack()  -- shown frames only
GameTooltip:SetFrameStack(true)                -- also hidden frames
GameTooltip:SetFrameStack(false, true)         -- also textures and font strings
GameTooltip:SetFrameStack(false, false, 1)     -- move the highlight down one entry
```

The first line shows the text `DEBUG_FRAMESTACK` and the cursor position, in
the same units as `GetCursorPosition()`. Below it, the frames are in groups by
strata, from the top strata down. Each group starts with the strata name. In a
group, frames go from the highest frame level down. Each frame line shows
`   <level> name`:

- A frame with a name shows that name.
- A frame with no name shows its Lua table, for example `table: 1A2B3C4D`.
- When the global variable with the frame's name is not that frame, the line
  shows the table and the name, for example `table: 1A2B3C4D (MyFrame)`.

With `showRegions`, the textures and font strings of a listed frame come
after that frame, when the cursor is in their rectangle. A region line is
indented three more spaces and shows the level of its frame.

The color of a line tells you the state of the entry:

| Color | Entry |
|---|---|
| Orange | A shown frame, and the mouse is enabled |
| Blue | A shown frame, and the mouse is not enabled |
| Cyan | A shown region (only with `showRegions`) |
| Grey | Hidden (only with `showHidden`) |

The frame colors have two shades. The shade changes when the frame level
changes.

A frame is in the list when the cursor is in its rectangle. Hit-rect insets
and clipping by a parent frame have no effect on the list. The list also
includes frames that do not get mouse input.

**The highlight.** One entry is the highlighted entry. Its line starts with
`-->` in place of the indent, and the method returns its frame or region.
After the list, the tooltip shows:

- `ANCHORS`, then one line per anchor point: `<index> point relativeTo
  relativePoint x y`, the values that `GetPoint(index)` returns. If the
  anchor is relative to the screen, the line is `<index> point x y`.
- `SOURCE`, then the location that
  [`GetSourceLocation()`](Frame.md#regiongetsourcelocation) returns. These two lines
  are absent when the location is not known.

The highlight starts at the first entry. `highlightIndexChanged` moves it
that many entries down the list, or up for a negative number, and wraps at
both ends. The index stays between calls, so the highlight does not move
while the cursor rests. Pass `0`, or nothing, to keep it.

The method runs the `OnTooltipSetFrameStack` script before it shows the
tooltip. The script gets the highlighted entry, or nil, as `arg1`.

## `OnTooltipSet*` scripts

`OnTooltipSetItem` / `OnTooltipSetSpell` / `OnTooltipSetUnit` /
`OnTooltipSetGameObject` — real frame scripts, settable with the standard
`SetScript` / `GetScript` /
`HookScript` — that fire whenever a tooltip's **item**, **spell**, **unit**, or
**gameobject** is set. These tooltip scripts let addons annotate
tooltips by hooking one script per object type instead of wrapping every
`Set*` method. Available on all GameTooltip-type frames (`GameTooltip`,
`ItemRefTooltip`, `ShoppingTooltip1/2`, `AtlasLootTooltip`, …).

| Script | Fires after any of |
|---|---|
| `OnTooltipSetItem` | `SetBagItem`, `SetInventoryItem`, `SetHyperlink` (`item:`), `SetMerchantItem`, `SetAuctionItem`, `SetItemByID`, … |
| `OnTooltipSetSpell` | `SetSpell`, `SetSpellByID`, `SetTalent`, `SetShapeshift` |
| `OnTooltipSetUnit` | `SetUnit` and unit mouseover |
| `OnTooltipSetGameObject` | gameobject mouseover (herb/ore nodes, chests, mailboxes, signs) |
| `OnTooltipSetFrameStack` | [`SetFrameStack`](#gametooltipsetframestackshowhidden-showregions-highlightindexchanged) |
| `OnTooltipSetEquipmentSet` | `SetEquipmentSet`, after the lines of the set and before the tooltip shows. It gets no arguments. |

The engine ships only `OnTooltipAddMoney` / `OnTooltipCleared` /
`OnTooltipSetDefaultAnchor`; these six are added.

The handler receives the tooltip as the **global `this`**, the
frame-script convention — *not* a `self` argument (like every built-in
script: `OnShow`, `OnEvent`, `OnTooltipCleared`, …). A
`function(self) self:… end` handler will see `self == nil`; use `this`.

`OnTooltipSetItem` gets one argument, `arg1`: the GUID of the item that
the tooltip shows (ClassicAPI extension). The GUID is nil when no item
object is behind the tooltip. This is true for loot, loot rolls, merchant
items, auctions, mail in the inbox, the trade partner's items, links and
item IDs. Bag, bank, equipped, buyback, trade and send-mail items have a
GUID. Give it to `Item:CreateFromItemGUID` or to the `C_Item` functions
that take an item location.

```lua
GameTooltip:HookScript("OnTooltipSetItem", function()
    local name, link, id = this:GetItem()   -- the tooltip is the global `this`
    if id then this:AddLine("ID: " .. id, 0.6, 0.6, 0.6) end
end)

GameTooltip:HookScript("OnTooltipSetItem", function()
    local itemGUID = arg1
    if itemGUID then
        this:AddLine("Stack: " .. C_Item.GetStackCount(itemGUID), 0.6, 0.6, 0.6)
    end
end)

GameTooltip:HookScript("OnTooltipSetUnit", function()
    local name, unit = this:GetUnit()
    if unit then this:AddLine(UnitClassBase(unit), 0.6, 0.6, 0.6) end
end)
```

**Auras don't fire `OnTooltipSetSpell`** — `SetUnitBuff` / `SetUnitDebuff` /
`SetPlayerBuff` / `SetUnitAura` build an aura tooltip, not a spell tooltip, so hovering
a buff/debuff does not trigger the spell script. Unit auras are a distinct
tooltip data type rather than a spell.

**Caveat — the event fires from inside the tooltip build.** Lightweight handler
work is fine: reading `this:GetItem()` / `this:GetUnit()`, `this:AddLine(...)`,
printing, etc. But avoid *re-entrant* tooltip rebuilds from the handler — e.g.
`GameTooltip_ShowCompareItem()`, or a `Set*` call on another tooltip. Because the
handler runs mid-build, re-entering the tooltip code can
collide with other DLLs that hook the same Lua paths (nampower, SuperWoW,
weirdutils, …) and crash the client. If you need heavy work like that, defer it
to the next frame:

```lua
GameTooltip:HookScript("OnTooltipSetItem", function()
    C_Timer.After(0, function() GameTooltip_ShowCompareItem() end)
end)
```

## `GameTooltip:SetEquipmentSet(name)`

Fills the tooltip with a summary of the named equipment set: header,
total item count, and per-bucket counts (equipped / in inventory /
ignored / missing). Each missing item is listed on its own line by
name.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetEquipmentSet("MyTank")
GameTooltip:Show()
```

```
MyTank                     (header, white)
14 items
12 equipped                (green)
1 in inventory
1 slots ignored            (gray)
Missing: Crown of the Endless Conqueror   (red)
```

Silent no-op if no set with that name exists. The owner anchor must
be set before the call — `SetEquipmentSet` only fills the lines, it
doesn't re-anchor the tooltip frame.

The counts are the same as in
[`C_EquipmentSet.GetEquipmentSetInfo`](EquipmentSet.md#c_equipmentsetgetequipmentsetinfosetid).
An item in the bank counts as "in inventory" only while the bank window
is open.

**Localization.** The lines use Blizzard's `ITEMS_VARIABLE_QUANTITY`,
`ITEMS_EQUIPPED`, `ITEMS_IN_INVENTORY`, `ITEM_SLOTS_IGNORED`, and
`ITEM_MISSING` global strings, with English fallbacks for servers
stripped of the standard GlobalStrings. The
companion `!!!ClassicAPI` addon ships English defaults for these keys
so the tooltip works on bare-bones builds where FrameXML hasn't
populated them.

**Missing-item names.** The on-disk equipment-set format
(`WTF\Account\<acct>\<realm>\<char>\ClassicAPI_EquipmentSets.txt`)
persists each slot as both a 64-bit GUID and the itemID at save
time:

```
set 1
  name=MyTank
  icon=INV_Helmet_03
  slot 1 guid=0xC00000000A1B2C3D item=51220
  slot 5 ignored
```

The GUID identifies an item copy that is in the inventory now. The
itemID identifies the item type. It gives the name of an item that
the client cannot find (sold, mailed, on another character, and more).
A saved set without itemIDs loads, but shows its missing slots with
the count summary `%d missing` instead of named lines. Save the set
again to add the itemIDs.

## Equipment sets on item tooltips

An item tooltip shows the line `Equipment Sets: <names>` when the item
belongs to one or more sets. The line uses `EQUIPMENT_SETS` and
`PLAYER_LIST_DELIMITER`, and is added before `OnTooltipSetItem` runs.

Set the cvar `dontShowEquipmentSetsOnItems` to `1` to hide the line:

```lua
SetCVar("dontShowEquipmentSetsOnItems", "1")
```

## `GameTooltip:SetTotem(slot)`

Fills the tooltip with the active shaman totem in `slot` (`1` Fire,
`2` Earth, `3` Water, `4` Air).

```lua
GameTooltip:SetOwner(TotemButton, "ANCHOR_BOTTOMRIGHT")
GameTooltip:SetTotem(1)   -- Fire slot; shows itself, no :Show() needed
```

```
Searing Totem              (name, yellow)
45 Sec                     (time remaining, white)
```

The tooltip has two lines. The first line is the name of the totem in
`NORMAL_FONT_COLOR`. The second line is the time remaining, in white.
The method **shows the tooltip itself**, so a `:Show()` after it is not
necessary. Set the owner and the anchor before the call.

If the slot has no active totem, or the slot is not 1 to 4, the method
does nothing. Thus a totem button can call it from `OnEnter` without a
test.

**Time line.** Under one minute, the line shows whole seconds, rounded
down. From one minute, it shows minutes, rounded up. When the time is
over, the line shows `0 Sec` until the totem goes away. The text comes
from the GlobalStrings `SPELL_TIME_REMAINING_SEC` and
`SPELL_TIME_REMAINING_MIN`. If a client does not have these keys, the
English `%d Sec` and `%d Min` are used. The data comes from the same
source as [`GetTotemInfo`](Totem.md#gettoteminfoslot).
