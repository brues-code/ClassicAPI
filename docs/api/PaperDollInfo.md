# PaperDollInfo

## `C_PaperDollInfo.GetInventorySlotInfoForInvSlot(invSlot)`

Returns the paper doll slot for an inventory slot number. It is the reverse
of `GetInventorySlotInfo(slotName)`, which starts from the slot name. It
returns four values:

| Return | Value |
|--------|-------|
| `invSlot` | The slot number. |
| `slotTexture` | The texture path of the empty slot. |
| `checkRelic` | `true` for the ranged slot (`18`), which can also hold a relic. Otherwise `false`. |
| `slotName` | The slot name, for example `"HeadSlot"`. |

If no paper doll slot has this number, it returns nothing. An argument that
is not a number raises an error.

```lua
/dump C_PaperDollInfo.GetInventorySlotInfoForInvSlot(18)
-- 18, "interface\\paperdoll\\UI-PaperDoll-Slot-Ranged.blp", true, "RangedSlot"
```

## `C_PaperDollInfo.GetTemporaryEnchantmentInfo(slot)`

Returns the temporary enchant on an equipped item as a table. `slot` is an
`INVSLOT_` constant, for example `INVSLOT_MAINHAND`. If the slot has no
temporary enchant, the call returns nothing.

| Field | Value |
|-------|-------|
| `enchantID` | The enchant. [`C_Item.GetEnchantInfo`](Item.md#c_itemgetenchantinfoenchantid) gives its name and effects. |
| `remainingTimeMs` | The time left in milliseconds. If the enchant has no time limit, the value is `0`. |
| `chargesRemaining` | The charges left. An oil has `0`. |
| `hasExpirationTime` | `true` if the enchant has a time limit. |

```lua
local info = C_PaperDollInfo.GetTemporaryEnchantmentInfo(INVSLOT_MAINHAND)
if info then
    print(info.enchantID, info.remainingTimeMs, info.chargesRemaining)
end
```

[`C_Item.GetItemTempEnchantInfo`](Item.md#c_itemgetitemtempenchantinfoitemlocation)
reads the same enchant on a weapon in a bag.
