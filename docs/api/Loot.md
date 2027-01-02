# Loot

Programmatic loot operations that the stock Lua surface doesn't
expose: enumerate nearby lootable corpses, open a loot session against
one by GUID, take a specific item out of one without going through the
visible `LootFrame`, and pre-scan every reachable corpse to build a
picker table before any cursor work. Foundation for AoE-loot,
auto-loot-by-filter, and similar addons that the stock
`LootSlot` / `LootSlotInfo` flow can't drive.

All `guid` args are hex-string GUIDs in the same form `UnitGUID`
returns (`"0xF130..."`). All `itemID` args are integers.

## `C_Loot.GetNearbyLootableUnits()`

Returns a 1-indexed array of `{ guid = "0x..." }` subtables, one per
visible unit that the server has flagged lootable AND that's within
the engine's right-click-loot interact range. Empty table pre-login,
when no lootable units are in range, or when the local player has no
loot rights on visible corpses (the server only sets the lootable
flag for clients with rights).

```lua
for _, unit in ipairs(C_Loot.GetNearbyLootableUnits()) do
    C_Loot.LootUnit(unit.guid)
end
```

The interact-range check matches what the engine uses for the
hover-to-loot cursor — slightly tighter than melee range, looser than
"on top of." The server still checks the real range. If the corpse is
out of range, the server does not answer and nothing happens.

## `C_Loot.LootUnit(guid)`

Opens a loot session against the given corpse. The loot window
appears later, through the normal `LOOT_OPENED` event, when the server
answers. The result is the same as a right-click on the corpse.

No return value. Silent no-op when:
- You are not in the world (glue screens, character select).
- The GUID doesn't resolve to a visible unit (out of render range,
  despawned, or not a unit).
- Your character is not loaded.
- You are mounted. A right-click on a corpse also does nothing while
  you are mounted.

Errors only on bad Lua usage (missing arg, unparseable GUID).

```lua
-- Loot everything in range, one corpse at a time. With autoloot on,
-- the engine drains each window automatically; without it, you
-- still get the visible loot frame per corpse.
for _, unit in ipairs(C_Loot.GetNearbyLootableUnits()) do
    C_Loot.LootUnit(unit.guid)
end
```

The function does not move your character toward a corpse that is just
out of range.

## `C_Loot.LootUnitItem(guid, itemID)`

Takes a specific item from a specific corpse without using the
visible loot frame's slot list.

Two paths, picked automatically:

1. **Fast path** — the corpse's loot window is already open for the
   requested target. Synchronously finds the slot, sends the take
   request, returns `true` if the slot was found / `false` if not.
2. **Async path** — opens the corpse's window first (like
   `C_Loot.LootUnit`), waits for the server to answer, then sends the
   take request automatically. Returns `true` once the request is queued.
   No "did it succeed" event; observe `BAG_UPDATE` / `ITEM_PUSH` to
   confirm.

`false` immediately when:
- Args missing or wrong types (raises an error, not returns false).
- Another `LootUnitItem` is mid-flight (one at a time).
- The world isn't loaded.
- The target GUID doesn't resolve to a visible unit.
- You are mounted, or you cannot loot now (for example, another loot
  window is open).
- (sync path only) No slot in the open window holds the itemID.

The send bypasses the BoP-confirmation dialog. Server still
enforces all real permissions (loot rights, distance, master-loot
rules); the BoP prompt is purely a client-side courtesy that callers
of a programmatic API have already opted out of.

```lua
-- Scan, then take just one specific item out of one specific corpse.
C_Loot.ScanNearbyLoot()  -- LOOT_SCAN_COMPLETED → results below
local results = C_Loot.GetLastScanResults()
local guid = results[1].guid
local itemID = results[1].items[1].itemID
C_Loot.LootUnitItem(guid, itemID)
```

## `C_Loot.LootSlot(slot)`

Loots a slot of the open loot window. The result is the same as a click
on its loot button. `slot` counts as `GetLootSlotInfo` counts: when the
window has coin, the coin is slot 1.

In 1.12, the Lua `LootSlot` does not do this. It only accepts the
bind-on-pickup popup (`LOOT_BIND_CONFIRM`), and for all other slots,
the coin included, it does nothing. So without this function, only the
mouse can take the coin or start a normal pickup.

The engine applies the same rules as for a click:

- Coin: the money is taken, `LOOT_SLOT_CLEARED` fires, and the window
  closes when it is empty.
- A bind-on-pickup item of quality Uncommon or higher fires
  `LOOT_BIND_CONFIRM`, and the stock popup asks first. Its **Okay**
  calls the Lua `LootSlot`.
- A master-loot slot fires `OPEN_MASTER_LOOT_LIST`. The stock
  `LootFrame` opens its menu at `LootFrame.selectedLootButton` and gives
  `LootFrame.selectedSlot`. A loot button click sets these fields in its
  `OnClick` script, but this function does not. Set them first.
- A locked slot (a roll in progress) shows the error of a click.
- Other items are picked up.

The loot button does nothing while Shift, Ctrl or Alt is down. This
function does not test them.

No return value. Does nothing when no loot window is open, the slot is
empty or out of range, or the coin was taken. Errors only when `slot` is
not a number.

```lua
-- Take the coin, as a click on the coin button does.
for slot = 1, GetNumLootItems() do
    if LootSlotIsCoin(slot) then
        C_Loot.LootSlot(slot)
    end
end
```

## `C_Loot.ScanNearbyLoot()`

Initiates a pre-scan: opens each lootable corpse in range one at a
time, scrapes its slot contents (itemID, count, item link), closes
the window, advances. The `LOOT_OPENED` / `LOOT_CLOSED` events are
suppressed for the duration of the scan so `LootFrame` and other
listeners don't react — the scan is invisible to addons that aren't
opted in.

Returns `true` if the scan was queued, `false` if another scan is
already in progress, the world isn't loaded, or you are mounted. Completion is signaled
via the [`LOOT_SCAN_COMPLETED`](Events.md#loot_scan_completed-event) event;
results are read via [`C_Loot.GetLastScanResults()`](#c_lootgetlastscanresults).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("LOOT_SCAN_COMPLETED")
f:SetScript("OnEvent", function()
    for _, corpse in ipairs(C_Loot.GetLastScanResults()) do
        for _, item in ipairs(corpse.items) do
            ChatFrame1:AddMessage(item.link or ("item:"..item.itemID))
        end
    end
end)
C_Loot.ScanNearbyLoot()
```

Per-corpse step timeout is ~3-6 seconds (180 frames) so a
single dropped server response doesn't hang the whole scan. Failed
corpses simply don't appear in the results. A corpse that gets no
response does not block looting after the scan.

## `C_Loot.LootAllCorpses([max])`

Loots **every** nearby lootable corpse in sequence — the same corpse
walk as [`ScanNearbyLoot`](#c_lootscannearbyloot), but it actually takes
the loot: the coin plus every item slot
from each window before releasing and advancing to the next corpse. The
optional `max` caps how many corpses are visited (default: all in range).

Returns `true` if the loot walk was queued, `false` if a walk (this or
`ScanNearbyLoot`) is already in progress, the world isn't loaded, or you
are mounted. Only one of the two runs at a time, and
[`IsScanInProgress`](#c_lootisscaninprogress) reports either.

Like the scan, the walk is **silent**: `LOOT_OPENED` / `LOOT_CLOSED` are
suppressed so `LootFrame` never flickers open per corpse. The normal
item-received and money events still fire (`CHAT_MSG_LOOT`,
`CHAT_MSG_MONEY`, inventory updates), so the player sees what they got.

Later walks skip a corpse that opened with nothing for you but stays
lootable. This occurs when the remaining loot is for other players, for
example a quest item for a different group member. The walk opens a
skipped corpse again when one of these occurs:

- The corpse leaves view and comes back.
- The creature respawns and dies again.
- Your quest log changes.

Later walks try again a corpse that still shows loot, for example when
your bags are full, or when a roll or a master-loot assignment is in
progress. Skipped corpses are not in
[`GetLastScanResults()`](#c_lootgetlastscanresults).

```lua
-- Loot everything within interact range
C_Loot.LootAllCorpses()

-- Loot at most 5 corpses
C_Loot.LootAllCorpses(5)
```

Completion is signaled by [`LOOT_SCAN_COMPLETED`](Events.md#loot_scan_completed-event);
afterward [`GetLastScanResults()`](#c_lootgetlastscanresults) reports what
each corpse held — i.e. what was looted.

> **Range and permissions.** Only corpses inside the engine's own
> right-click-loot range are queued (same distance test as
> `GetNearbyLootableUnits`), and only those the server flagged lootable
> for you. The item sends bypass the client-side BoP/unique **confirm
> dialog** (appropriate for a programmatic loot-all), but the server still
> enforces every real rule — loot rights, distance, master-loot. Unlike a
> right-click, this does **not** change your target or auto-walk you toward
> out-of-range corpses.

## `C_Loot.IsScanInProgress()`

Returns `true` while a `ScanNearbyLoot` call is mid-flight, `false`
otherwise. Use to gate re-scan attempts so addons don't spam-call
during the engine's per-corpse round-trip.

## `C_Loot.GetLastScanResults()`

Returns the most-recent completed-scan results as a 1-indexed array:

```lua
{
    [1] = {
        guid = "0x...",    -- corpse GUID
        coin = 1234,       -- copper amount; 0 if no coin
        items = {
            [1] = {
                itemID = 2589,
                count  = 4,
                link   = "|cff...|Hitem:2589:0:0:0|h[Linen Cloth]|h|r",
                                   -- omitted if cache entry wasn't loaded
            },
            ...
        },
    },
    ...
}
```

Empty table before the first scan. A new scan clears the results when it
starts. Then it adds each corpse when it reads that corpse. As a result,
during a scan the array holds only the corpses that the scan has read.
Read the table again after `LOOT_SCAN_COMPLETED`. Do not keep the old table.

The `link` field is the engine's full hyperlink (color + payload +
display name + reset). Random-suffix items like "Stringy Wolf Meat
of the Bear" survive round-trip — the link encodes the per-instance
enchant / suffix / unique fields, not just the base itemID. For
tooltip display, pass it to
[`GameTooltip:SetHyperlink`](GameTooltip.md#gametooltipsethyperlinklink) as is — it takes
the full link as well as the `item:...` payload.
