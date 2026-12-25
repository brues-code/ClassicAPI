# MerchantFrame

The `C_MerchantFrame.*` calls and `GetBuybackItemLink` give the items
and the buyback list of a vendor.

The vendor window must be open for `GetItemInfo`, `GetNumJunkItems`
and the sell functions. Without a vendor, `GetNumJunkItems` returns
`0`, the sell functions do nothing and `GetItemInfo` returns `nil`.
The buyback getters do not need an open window. After you close the
window, they still give the last buyback list.

## `C_MerchantFrame.GetItemInfo(slot)`

Returns a table describing the merchant's item at the given 1-based
slot, or `nil` if no merchant is open / the slot is out of range.

Table fields:

| Field             | Type    | Notes |
|-------------------|---------|-------|
| `name`            | string  | The item's name. `nil` until the client has the item's data. `MERCHANT_UPDATE` fires when the data arrives. |
| `texture`         | string  | The icon path. Give it to `texture:SetTexture`. |
| `isUsable`        | boolean | `false` when you do not meet the item's requirements, for example its level or class. `true` until the client has the item's data. |
| `isQuestStartItem` | boolean | `true` when the item begins a quest. |
| `itemID`          | number  | Item record key, suitable for `C_Item.GetItemInfoInstant` / cache lookups. |
| `price`           | number  | Copper cost per stack (multiply by `stackCount` for unit price). |
| `stackCount`      | number  | Units delivered per purchase (1 for most equipment, e.g. 5 for stacks of cloth). |
| `numAvailable`    | number  | Limited-supply count, or `-1` for unlimited stock. |
| `isPurchasable`   | boolean | Always `true` in this build — there is no "blocked from buying" flag. |
| `isThrottled`     | boolean | Always `false` — there's no anti-spam concept here. |
| `hasExtendedCost` | boolean | Always `false` — currency/honor-cost merchants don't exist here. |

```lua
local info = C_MerchantFrame.GetItemInfo(1)
if info then
    print(info.name, info.price, info.stackCount, info.isUsable)
end
```

Compared to the existing
[`GetMerchantItemID`](Item.md#getitemid--companions-to-the-engines-getitemlink-family),
this returns the wider struct shape in one call.

## `C_MerchantFrame.GetBuybackItemID(slot)`

Returns the item ID of the item in a buyback slot, 1 to 12. Returns
`nil` if the slot is empty.

```lua
for slot = 1, GetNumBuybackItems() do
    local id = C_MerchantFrame.GetBuybackItemID(slot)
    if id then
        print(slot, id)
    end
end
```

## `GetBuybackItemLink(slot)`

Returns the item link of the item in a buyback slot, 1 to 12. Returns
`nil` if the slot is empty. The link has the enchant and the random
suffix of the item that you sold.

```lua
for slot = 1, GetNumBuybackItems() do
    print(slot, GetBuybackItemLink(slot))
end
```

## `C_MerchantFrame.GetNumJunkItems()`

Returns the count of grey-quality (`LE_ITEM_QUALITY_POOR`) items in
the player's bags 0..4 that `SellAllJunkItems` would sell. Returns
`0` when no merchant frame is open — the count is gated on merchant
context, since it's meant as a "what would the sell-junk button do
right now" signal rather than a passive inventory query.

```lua
-- Inside a MERCHANT_SHOW handler:
local junk = C_MerchantFrame.GetNumJunkItems()
if junk > 0 then
    print("Selling " .. junk .. " junk item(s)")
    C_MerchantFrame.SellAllJunkItems()
end
```

Items that the client has no item data for yet (rare for items in
your own bags) are skipped. `SellAllJunkItems` skips them too.

## `C_MerchantFrame.SellAllJunkItems()`

Sells every quality-0 item in the player's bags to the open
merchant. No-op when no merchant frame is open.

Sells go out **one per frame**, not all at once inside the call. A
fast burst of sells loses some of them, so the pace matches
click-by-click selling. For
10 junk items, expect the queue to drain in ~10 frames (~150ms
at 60fps).

```lua
C_MerchantFrame.SellAllJunkItems()
```

If the player closes the merchant frame or opens a different
vendor mid-drain, the remaining queue is discarded rather than
mis-routed to the new merchant.

Each sell sells the whole stack. The sells do not go through
`UseContainerItem`, so addons that hook `UseContainerItem` do not see
them. If the merchant state changes during the queue, no item is used
instead of sold.

## `C_MerchantFrame.IsMerchantItemRefundable(slot)`

Always returns `false`. There is no refund mechanic here; the function
exists for API parity so addons that gate behavior on refundability
don't break.

```lua
if not C_MerchantFrame.IsMerchantItemRefundable(slot) then
    -- always taken in this build
end
```

## `C_MerchantFrame.IsSellAllJunkEnabled()`

Always returns `true`. There is no client setting to disable the
sell-all-junk button, so the feature is always on. The function exists
so addons that gate `SellAllJunkItems` on this don't no-op silently.
