# ItemUtil

Helper functions for items, bags and equipment slots, backported from
FrameXML. Each `itemLocation` is an `ItemLocation` object (see
[`itemLocation` argument shapes](Item.md#itemlocation-argument-shapes)).

## `ItemUtil.GetItemDetails(itemLink, quantity)` / `ItemUtil.GetItemHyperlink(itemID)`

`ItemUtil.GetItemDetails` returns `itemName, itemTexture, quantity,
itemRarity, itemLink` from [`C_Item.GetItemInfo`](Item.md#c_itemgetiteminfoiteminfo).
It returns `quantity` as you gave it. `ItemUtil.GetItemHyperlink` returns
only the item link. Both return `nil` for an item that is not in the cache.

## `ItemUtil.PickupBagItem(itemLocation)`

Picks up the item at a bag location, with
[`C_Container.PickupContainerItem`](Container.md#c_containergetcontainernumslotscontainerindex--c_containerpickupcontaineritemcontainerindex-slotindex).
An equipment location does nothing.

## `ItemUtil.IterateBagSlots(bag, callback)` / `ItemUtil.IterateInventorySlots(firstSlot, lastSlot, callback)`

These functions call `callback(itemLocation)` for each slot that holds an
item, in slot order. When `callback` returns a true value, the walk stops.

- `ItemUtil.IterateBagSlots` walks one bag. If `callback` stopped the walk,
  it returns `true`. Otherwise it returns `false`.
- `ItemUtil.IterateInventorySlots` walks the equipment slots from `firstSlot`
  to `lastSlot`. It returns nothing.

## `ItemUtil.IteratePlayerInventory(callback)` / `ItemUtil.IteratePlayerInventoryAndEquipment(callback)`

`ItemUtil.IteratePlayerInventory` walks the backpack, the equipped bags and
then the keyring, with the same `callback` rule as
`ItemUtil.IterateBagSlots`. If `callback` stopped the walk, it returns `true`.

`ItemUtil.IteratePlayerInventoryAndEquipment` walks the same bags. If
`callback` does not stop the walk, it then walks the equipped slots
(`INVSLOT_FIRST_EQUIPPED` to `INVSLOT_LAST_EQUIPPED`). It returns nothing.

```lua
ItemUtil.IteratePlayerInventory(function(itemLocation)
    print(C_Item.GetItemLink(itemLocation))
end)
```

## `ItemUtil.FilterOwnedItems(itemIDs)`

Returns a new array with the IDs from `itemIDs` that are in the player's
bags or keyring. Equipped items do not count.

```lua
/dump ItemUtil.FilterOwnedItems({6948, 19019})
-- {6948} with a Hearthstone in the bags
```

## `ItemUtil.TransformItemIDsToItems(itemIDs)` and related functions

These functions return a new array of [`Item` objects](Item.md#item-objects), one
for each entry of the input array:

- `ItemUtil.TransformItemIDsToItems(itemIDs)`
- `ItemUtil.TransformItemGUIDsToItems(itemGUIDs)`
- `ItemUtil.TransformItemLocationsToItems(itemLocations)`
- `ItemUtil.TransformItemLocationItemsToGUIDItems(itemLocations)`, which
  gives the same result as `ItemUtil.TransformItemLocationsToItems`

## `ItemUtil.GetValidatedItemLocation(equipSlot)` / `ItemUtil.GetEquipSlotTexture(equipSlot)`

If the equipment slot holds an item, `ItemUtil.GetValidatedItemLocation`
returns an `ItemLocation` for that slot. Otherwise it returns `nil`.

`ItemUtil.GetEquipSlotTexture` returns the icon of the item in the
equipment slot. If the slot is empty, it returns the texture of the empty
slot from
[`C_PaperDollInfo.GetInventorySlotInfoForInvSlot`](PaperDollInfo.md#c_paperdollinfogetinventoryslotinfoforinvslotinvslot).

## `ItemUtil.GetEmptyEquipSlotTooltip(equipSlot)` / `ItemUtil.GetEmptyEquipSlotTooltipForSlotName(slotName)`

Both functions return the display name of an equipment slot, for example
`"Head"`. `ItemUtil.GetEmptyEquipSlotTooltipForSlotName` takes a slot name,
for example `"HeadSlot"`, and returns the global string with that name in
upper case (`HEADSLOT`). `ItemUtil.GetEmptyEquipSlotTooltip` takes a slot
number.

```lua
/dump ItemUtil.GetEmptyEquipSlotTooltip(1)
-- "Head"
```

## `ItemUtil.DisplayEquipSlotTooltip(frame, tooltip, equipSlot, suppressComparison, checkRelic)`

Shows the item in an equipment slot of the player on `tooltip`. If the slot
is empty, the tooltip shows the name of the slot at the right of `frame`.
If `checkRelic` is true and the player has a relic slot, the name is
`RELICSLOT` ("Relic").

If `suppressComparison` is true, the function calls
`GameTooltip_SuppressAutomaticCompareItem(tooltip)`. That function sets
`tooltip.suppressAutomaticCompareItem`. No ClassicAPI code compares items
automatically, so the flag has no effect.
