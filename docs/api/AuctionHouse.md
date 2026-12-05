# AuctionHouse

## `C_AuctionHouse.PostItem(itemLocation, duration, quantity, numStacks, bid, buyout)`

Posts `numStacks` auctions of `quantity` each, from a single source stack,
in one call. Retail's `C_AuctionHouse.PostItem` has no `numStacks`
argument; this version adds it.
The stock `StartAuction` posts only one whole stack. This function does
the splitting and the sequence of posts for you.

- `itemLocation` — a `{ bagID = B, slotIndex = S }` table identifying the
  source stack (0 = backpack, 1–4 = equipped bags; `slotIndex` 1-based).
- `duration` — `1`/`2`/`3` for 2h/8h/24h (the three durations); the raw
  minute values `120`/`480`/`1440` are also accepted.
- `quantity` — items per auction (1–255).
- `numStacks` — number of auctions to post.
- `bid` — minimum bid **per stack**, in copper (≥ 1).
- `buyout` — buyout **per stack**, in copper (`0` / omitted = no buyout).

Returns `true` when the job is accepted and posting has started, or
`false, reason` on immediate rejection (AH not open, source empty, not enough
items for `numStacks × quantity`, no free general bag slot to split into, a
job already in progress, or bad arguments).

**It's asynchronous.** The server always posts a whole stack. To post a
partial `quantity`, the function first splits that amount into a bag slot
(a server round-trip). Then it posts the new stack (another round-trip). It
does this for each stack. Events report the progress, not the return value:

| Event | Payload | When |
|-------|---------|------|
| `AUCTION_MULTISELL_START` | `totalCount` | job accepted, posting begins |
| `AUCTION_MULTISELL_UPDATE` | `postedCount, totalCount` | after each stack lands (final one has `postedCount == totalCount`) |
| `AUCTION_MULTISELL_FAILURE` | — | aborted (source changed under it, no free slot, AH closed, or a step timed out ~10s) |

Splitting reuses **one** general-purpose bag slot (each post empties it for
the next split); the final stack posts the source object directly with no
split. Posting a whole existing stack (`quantity` == the source count,
`numStacks` 1) needs no free slot at all. Each post gets the same checks as
`StartAuction` (damaged-item reject, buyout normalization, duration check).

```lua
-- Watch progress
local f = CreateFrame("Frame")
for _, e in ipairs({"AUCTION_MULTISELL_START", "AUCTION_MULTISELL_UPDATE",
                    "AUCTION_MULTISELL_FAILURE"}) do f:RegisterEvent(e) end
f:SetScript("OnEvent", function() print(event, arg1, arg2) end)

-- At an open auction house: post 3 stacks of 5, 2h, 100 bid / 200 buyout each
C_AuctionHouse.PostItem({ bagID = 0, slotIndex = 1 }, 1, 5, 3, 100, 200)
```

Limitations (v1): the source is the single stack at `itemLocation` (stacks
aren't aggregated across bags — `quantity × numStacks` must fit in that one
stack); temp splits use general-purpose bags only, so family-restricted items
(arrows/shards that live in specialty bags) aren't supported; one job runs at
a time.

## `CanCancelAuction(index)`

Returns `1` when row `index` of the `"owner"` auction list is an auction
that `CancelAuction(index)` can cancel. Returns `nil` for an index with no
row. When the auction house is closed, it returns no value.

`CancelAuction` also needs money for the cancel fee when the auction has a
bid. `CanCancelAuction` does not examine the money.

```lua
for i = 1, GetNumAuctionItems("owner") do
    if CanCancelAuction(i) then
        print(GetAuctionItemLink("owner", i))
    end
end
```
