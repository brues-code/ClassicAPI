# Mail

Mail-attachment link getters. Both accept the optional `attachmentIndex`
arg, even though only one attachment per message is supported here —
pass-through compatibility. Any `attachmentIndex` other than `1` is
treated as no-op.

Both functions return `(link, itemID)`. The `itemID` saves callers a
`string.match` on the link.

## `GetSendMailItemLink([attachmentIndex])`

Returns the **fully-decorated per-instance** hyperlink for the item
currently attached to the outgoing-mail slot, plus that item's
`itemID`. Same enchant / random-suffix / unique-ID decoration as
`GetContainerItemLink` would return for the same item back in the
player's bag.

Returns nothing when:
- No item is attached.
- `attachmentIndex` is anything other than `nil` or `1`.
- The game cannot find the attached item. This does not normally occur.

```lua
local link, itemID = GetSendMailItemLink()
if link then
    ChatFrame1:AddMessage("Attached: " .. link .. " (id " .. itemID .. ")")
end
```

## `GetInboxItemLink(messageIndex[, attachmentIndex])`

Returns the **basic itemID-only** hyperlink (`|cff…|Hitem:N:0:0:0|h[Name]|h|r`)
for the item attached to inbox message `messageIndex` (1-based),
plus the `itemID`.

**Why basic-link instead of per-instance:** the tooltip from
`GameTooltip:SetInboxItem` shows the enchant and the random suffix, but
the link does not include them. The full item data exists only after the
player takes the item out of the mail.

Errors on missing or non-numeric `messageIndex`. Returns nothing when:
- `messageIndex` is out of range (`< 1` or `> GetInboxNumItems()`).
- The message slot is empty / has no attached item.
- `attachmentIndex` is anything other than `nil` or `1`.

```lua
for i = 1, GetInboxNumItems() do
    local link, itemID = GetInboxItemLink(i)
    if link then
        ChatFrame1:AddMessage(i .. ": " .. link .. " (id " .. itemID .. ")")
    end
end
```
