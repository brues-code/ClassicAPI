# Mail

Use these functions to attach items to a mail, send the mail, and read the
inbox. A mail that you write has 12 attachment slots. A mail in the inbox
holds one item.

## Send more than one item

The server accepts one item in each mail. When you attach more than one item,
`SendMail` sends one mail for each item, in slot order. It sends the next mail
only after the server accepts the last one and the item is gone from the bags.

- Each mail has the body that you give to `SendMail`.
- Each mail has the subject that you give to `SendMail`, with one exception. If
  the subject is the title of the first attached item, each mail gets the title
  of its own item.
- The last mail contains the money.
- Each mail costs 30 copper to send.
- `SendMail` refuses cash on delivery with more than one item, unless you set a
  price for each item. See
  [`SetSendMailCOD`](#setsendmailcodamount-peritem).
- `SendMail` also refuses when you cannot pay for all the mails and the money.
- You cannot change the attachments until the last mail is sent.

`MAIL_SEND_INFO_UPDATE` fires each time an item is sent, and its slot is then
empty. `MAIL_SEND_SUCCESS` fires one time, after the last mail.

If a mail fails, `MAIL_FAILED` fires and `SendMail` stops. The items that were
not sent stay attached, and the money is not sent. Call `SendMail` again to
send them.

If you close the mailbox, the mails that are not sent yet are canceled.

The title of an item is its name from `GetSendMailItem`. For a stack, the count
comes after the name, as in `Linen Cloth (20)`. The mail window puts this title
in an empty subject box. The server accepts a maximum of 64 bytes in a subject,
so a mail gets a shorter name if its title is too long.

```lua
-- Attach the first 3 items in the backpack and send them
for slot = 1, 3 do
    PickupContainerItem(0, slot)
    ClickSendMailItemButton(slot)
end
SendMail("Bob", "Your items", "")
```

## `ClickSendMailItemButton([sendMailIndex[, clear]])`

Puts the item on the cursor into attachment slot `sendMailIndex` (1 to 12). If
the slot holds an item, that item goes to the cursor. If the cursor is empty,
this function picks up the item in the slot.

If `clear` is `true`, this function takes the item off the mail and does not
change the cursor.

Without `sendMailIndex`, this function uses slot 1.

## `HasSendMailItem(sendMailIndex)`

Returns `true` if attachment slot `sendMailIndex` holds an item. Otherwise it
returns `false`. A `sendMailIndex` that is not a number is an error.

## `GetSendMailItem([sendMailIndex])`

Returns `itemName, itemTexture, stackCount, quality` for the item in slot
`sendMailIndex`. For an empty slot it returns `nil, nil, 0, 0`. Without
`sendMailIndex`, this function uses slot 1.

`GameTooltip:SetSendMailItem([sendMailIndex])` shows the same item.

## `GetSendMailItemLink([sendMailIndex])`

Returns `link, itemID` for the item in slot `sendMailIndex`. The link includes
the enchant and the random suffix, as the link from `GetContainerItemLink`
does. For an empty slot it returns nothing. Without `sendMailIndex`, this
function uses slot 1.

```lua
for i = 1, 12 do
    local link, itemID = GetSendMailItemLink(i)
    if link then
        print(i .. ": " .. link .. " (id " .. itemID .. ")")
    end
end
```

## `GetSendMailPrice()`

Returns the cost to send the mail: the postage for each attached item, plus
the money in the mail.

## `SetSendMailCOD(amount[, perItem])`

Sets the cash on delivery to `amount`, in copper. If no item is attached, this
function does nothing.

If `perItem` is `true`, `SendMail` sends each attached item with a cash on
delivery of `amount`. The recipient pays `amount` for each mail. Without
`perItem`, `SendMail` refuses cash on delivery with more than one item.

If a mail fails, the price stays set for the items that were not sent. A new
mail starts without a price. `SendMail` sends nothing if you set both money and
cash on delivery.

```lua
-- Sell the first 3 stacks in the backpack for 50 silver each
for slot = 1, 3 do
    PickupContainerItem(0, slot)
    ClickSendMailItemButton(slot)
end
SetSendMailCOD(5000, true)
SendMail("Bob", "Your order", "")
```

## `SetSendMailShowing(showing)`

If `showing` is `true` and a mailbox is open, `UseContainerItem` attaches the
item to the first empty slot. It does not use or equip the item. If an item
cannot be mailed, or if all 12 slots are full, an error message shows.

Call this function with `true` when your window to write a mail opens, and with
`false` when it closes. `showing` must be a boolean.

## `AutoLootMailItem(index)`

Takes the money and then the item from inbox message `index`. If the message
has cash on delivery, this function pays it.

## `HasInboxItem(messageIndex)`

Returns `true` if inbox message `messageIndex` holds an item. Otherwise it
returns `false`.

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

## `C_Mail.HasInboxMoney(inboxIndex)`

Returns `true` if inbox message `inboxIndex` holds money. Otherwise it returns
`false`.

## `C_Mail.IsCommandPending()`

Returns `true` while a mail request waits for the reply from the server. Other
mail requests do nothing until the reply comes or the mailbox closes.

## `C_Mail.CanCheckInbox()`

Returns `canCheckInbox, secondsUntilAllowed`.

`CheckInbox` asks the server for the inbox a maximum of one time each minute.
`canCheckInbox` is `true` when `CheckInbox` can ask now. `secondsUntilAllowed`
is the time until the minute ends, and 0 when the minute is over. When
`canCheckInbox` is `false` and `secondsUntilAllowed` is 0, no mailbox is open
or a mail request waits for its reply.

## `MAIL_SUCCESS`

Fires when the server accepts a mail request, for example when a mail is sent,
or when you take an item. The event has no arguments.

`MAIL_FAILED` fires after each mail request, also after a request that the
server accepts.
