# Cursor

## `GetCursorInfo()`

Returns a tuple describing whatever the player has picked up on the
cursor (item, money, spell, macro, merchant slot, pet), or nothing when
the cursor is empty. The answer always matches `CursorHasItem` /
`CursorHasSpell` / `GetCursorMoney`.

Return shape per cursor state:

| Cursor holds | Returns |
|---|---|
| nothing | *nil* |
| a bag item (PickupContainerItem, mail/trade detach with GUID) | `"item"`, `itemID`, `itemLink` |
| a drag-source item (action bar, auction slot) | `"item"`, `itemID`, `itemLink` |
| money (gold-split UI, `PickupPlayerMoney`) | `"money"`, `copperAmount` |
| a spell from the spellbook | `"spell"`, `spellbookSlot`, `bookType`, `spellID` |
| a macro | `"macro"`, `macroIndex` |
| a merchant slot | `"merchant"`, `merchantIndex` |
| a pet action | `"petaction"` |
| a pet dragged in the stable | `"pet"`, `stableIndex` |
| an equipment set | `"equipmentset"`, `setName` |

`bookType` is `"spell"` for player spells, `"pet"` for pet spells.
`spellbookSlot` is the 1-based slot the spell lives at in the
spellbook arrays, found by walking the player/pet books. `0` if the
spellID isn't in either book (rare — passive talent-granted spells).

```lua
local kind, a, b, c = GetCursorInfo()
if kind == "item" then
    print(("cursor item: %d"):format(a))
elseif kind == "money" then
    print(("cursor money: %d copper"):format(a))
elseif kind == "spell" then
    print(("cursor spell: id=%d slot=%d (%s book)"):format(c, a, b))
elseif kind == "macro" then
    print(("cursor macro index: %d"):format(a))
end
```

### `itemLink`

The link always matches the item on the cursor.

- **A bag item** keeps its identity on the cursor, so the link is the full
  form for that exact item, with its enchant and random suffix:

```
|cff1eff00|Hitem:16791:255:0:0|h[Silkstream Cuffs]|h|r
|cff1eff00|Hitem:9877:0:767:0|h[Sorcerer Cloak of the Owl]|h|r
```

- **A drag-source item** (action bar, auction slot) keeps only its item
  ID on the cursor. The link is the plain link for that ID, without an
  enchant or a suffix. The client does not know which copy you mean, and
  the call does not guess.

If the item is not in the item cache, no name is available. In that case
a drag-source item returns only `"item"` and `itemID`.

### `stableIndex`

The 1-based slot of the pet in the stable, as `ClickStablePet` takes it.

### Types we do not return

Some engine cursor types return nothing, for example a trade slot or mail
attachment. These carry no object that `GetCursorInfo` can describe.
Consumers can use `CursorHasItem`, `CursorHasSpell` and `CursorHasMoney`.

Changes to what the cursor holds are reported by the
[`CURSOR_CHANGED` event](Events.md#cursor_changed-event).

## `CursorHasMacro()`

Returns `true` if the cursor holds a macro, and `false` if it does not.

## Expanded cursors (`expandedCursors`)

When the `expandedCursors` setting is `1` and you point at an NPC or an
object, the cursor shows what you can do with it. The default is `0`. You can
also change the setting in the ClassicAPI options, on the Interface page.

These NPC services get new images:

| The NPC has | The cursor |
|---|---|
| A quest that you can accept, or a quest that you did not complete | A yellow `!` |
| A quest that you can turn in | A yellow `?` |
| A repeatable quest that you can turn in | A blue `?` |
| Repairs | An anvil |
| An inn | A hearthstone |
| A stable | A horseshoe |

When an NPC has more than one service, the cursor shows the first service
in this list:

1. A quest
2. Repairs
3. An inn
4. Flights
5. Training
6. Resurrection at a spirit healer
7. A bank
8. Guild charters, tabards and battlegrounds
9. An auction house
10. A stable
11. Goods for sale
12. Gossip

The other services keep their usual images. For example, a vendor that also
has gossip shows the vendor image, not the speech bubble.

Your fishing bobber shows a fish hook, not the gear.

When you cannot use the NPC or the object, the cursor shows the gray form of
the image. For example, this occurs when you are too far away.

The soft-interact icon and
[`SetUnitCursorTexture`](Unit.md#setunitcursortexturetexture-unit--style--includelowpriority--prefergamepadicon)
show the same images as the cursor. For a quest, they show no image.

```
/console expandedCursors 1
```

*ClassicAPI extension.*

## `C_Cursor.GetCursorItem()`

Returns an `ItemLocation` for the item on the cursor, when you picked the
item up from your bags or your equipment. For anything else on the cursor,
for example an item from a merchant or a spell, it returns nothing.

```lua
local location = C_Cursor.GetCursorItem()
if location and location:IsBagAndSlot() then
    print("From bag and slot", location:GetBagAndSlot())
end
```
