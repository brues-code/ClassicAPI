# Faction

## `GetFactionIDByIndex(factionIndex)`

Returns the factionID (Faction.dbc row ID) for the entry at the given 1-based
displayed-faction index. The engine uses this internally to look up
`Faction.dbc`, but does not expose it from Lua.

- Returns the factionID for real factions.
- Returns `0` for header / category rows (`"Other"`, `"Inactive"`, etc.).
- Returns `nil` if the index is out of range.

The engine actually returns `0` for some header types (`"Other"`) and `-1`
for others (`"Inactive"`-style pseudo-rows); we collapse both to `0` so the
user-facing convention is consistent.

```lua
for i = 1, GetNumFactions() do
    local name, _, _, _, _, _, _, _, isHeader = GetFactionInfo(i)
    if not isHeader then
        local factionID = GetFactionIDByIndex(i)
        -- ...
    end
end
```

## `GetFactionInfoByID(factionID)`

Returns the same eleven values as `GetFactionInfo(factionIndex)`, keyed by
factionID instead of displayed index:

```
name, description, standingID, barMin, barMax, barValue,
atWarWith, canToggleAtWar, isHeader, isCollapsed, hasRep
```

Works for any factionID present in `Faction.dbc`, not just factions the
player has rep with:

- **In the player's reputation list** — full data, identical to
  `GetFactionInfo(displayedIndex)`.
- **Not in the reputation list** — name and description from `Faction.dbc`,
  Neutral defaults for the rep fields: `standingID = 4`, `barMin = 0`,
  `barMax = 3000`, `barValue = 0`, all flags `nil`.
- **Invalid factionID** (out of range or empty DBC slot) — `nil`.

```lua
local name, _, standing = GetFactionInfoByID(69)  -- Darnassus
-- name = "Darnassus", standing = 5 (Friendly), etc. (encountered)

local name = GetFactionInfoByID(574)  -- Caer Darrow (faction that can't be encountered in standard Vanilla)
-- name = "Caer Darrow" — works even if you never had rep with it
```

## `GetFactionParentID(factionID)`

Returns the parent factionID for a faction in a hierarchy (e.g.
Stormwind's parent is Alliance Forces; The Defilers's parent is
Horde Forces). Returns `0` for top-level factions with no parent,
or `nil` for invalid factionIDs.

```lua
GetFactionParentID(72)     -- 469 (Stormwind → Alliance)
GetFactionParentID(469)    -- 0   (Alliance is top-level)
GetFactionParentID(99999)  -- nil
```

We expose this as its own getter, since `GetFactionInfo` doesn't
have the slot.

It works for any faction in `Faction.dbc`, also when the player has no
reputation with it. It does not use the displayed list.

## `C_Reputation.GetFactionStandings()`

Returns a flat `{ [factionID] = currentStanding }` table covering
every faction in the player's reputation list. `currentStanding` is
the same value `GetFactionInfo` puts in its `barValue` slot — `base
+ delta` from the rep slot, signed.

Always returns a table (possibly empty); never nil.

```lua
local standings = C_Reputation.GetFactionStandings()
for factionID, standing in pairs(standings) do
    print(GetFactionInfoByID(factionID), standing)
end
```

Unlike a `GetNumFactions` + `GetFactionInfo` walk, this skips header
rows entirely and doesn't depend on the player having opened the
reputation pane recently. It includes every faction that the player
has reputation with.

If you need names instead of IDs, layer `GetFactionInfoByID` on top:

```lua
local byName = {}
for factionID, standing in pairs(C_Reputation.GetFactionStandings()) do
    byName[GetFactionInfoByID(factionID)] = standing
end
```

This is a ClassicAPI-only call. It returns a flat `{ [factionID] =
standing }` map rather than an array of struct tables.

## `C_Reputation.GetWatchedFactionData()`

Returns a table describing the faction shown above the XP bar, or
`nil` if no faction is being watched. The stock
`GetWatchedFactionInfo()` returns the same data as a 5-tuple without
the factionID; this struct accessor includes it.

Returns the same `FactionData` table shape as
[`GetFactionDataByIndex`](#c_reputationgetfactiondatabyindexfactionsortindex)
— see that section for the full field list. `isWatched` is forced
`true` (this faction IS the watched one by definition).

```lua
local data = C_Reputation.GetWatchedFactionData()
if data then
    print(string.format("%s (%d): %d / %d",
        data.name, data.factionID,
        data.currentStanding - data.currentReactionThreshold,
        data.nextReactionThreshold - data.currentReactionThreshold))
end
```

## `C_Reputation.GetFactionDataByID(factionID)`

Returns a `FactionData` table for a faction by ID, or `nil` when the ID
has no `Faction.dbc` record.

The table has the same shape as
[`C_Reputation.GetFactionDataByIndex`](#c_reputationgetfactiondatabyindexfactionsortindex)
— see that section for the full field list.

The faction does not have to be in the player's reputation list. One the
character has never encountered fills cleanly, with `currentStanding` `0`
and `atWarWith` `false`, so you can read any faction's name, description,
and standing thresholds without walking the displayed list.

```lua
local d = C_Reputation.GetFactionDataByID(69)   -- Darnassus
if d then
    print(d.name, d.currentStanding, d.nextReactionThreshold)
end
```

## `C_Reputation.GetFactionDataByIndex(factionSortIndex)`

Returns a `FactionData` table for the faction at the given 1-based
displayed-list index, or `nil` for an out-of-range index or a
pseudo-row ("Other" / "Inactive" placeholders that don't have a
`Faction.dbc` record). The index range matches what `GetNumFactions`
covers — real factions plus category headers.

Fields:

| Field                      | Type    | Notes |
|----------------------------|---------|-------|
| `factionID`                | number  | `Faction.dbc` record ID. |
| `name`                     | string  | Locale-applied. |
| `description`              | string  | Locale-applied (may be `""`). |
| `reaction`                 | number  | `1`=Hated .. `8`=Exalted. |
| `currentReactionThreshold` | number  | Band min standing value. |
| `nextReactionThreshold`    | number  | Band max standing value. |
| `currentStanding`          | number  | Current standing (`base + delta`). |
| `atWarWith`                | boolean | The player is at war with the faction. |
| `canToggleAtWar`           | boolean | `currentStanding ≥ -3000` AND the faction is not peace-forced. |
| `isHeader`                 | boolean | Faction is a category header in the displayed list. |
| `isHeaderWithRep`          | boolean | Always `false` — parent factions don't aggregate rep. |
| `isCollapsed`              | boolean | UI state: user has collapsed this header. |
| `isWatched`                | boolean | This faction is shown above the XP bar. |
| `canSetInactive`           | boolean | True when the faction is not a header and has a reputation slot. `SetFactionInactive` / `SetFactionActive` accept this faction. |
| `isChild`                  | boolean | Always `false` — no parent-child rep here. |
| `hasBonusRepGain`          | boolean | Always `false`. |
| `isAccountWide`            | boolean | Always `false`. |

```lua
for i = 1, GetNumFactions() do
    local d = C_Reputation.GetFactionDataByIndex(i)
    if d and not d.isHeader and d.currentStanding < d.nextReactionThreshold then
        -- still grindable rep
    end
end
```

## `C_Reputation.SetSelectedFaction(factionSortIndex)`

Selects the faction at a 1-based position in the reputation list.

```lua
C_Reputation.SetSelectedFaction(3)
print(GetFactionInfo(GetSelectedFaction()))
```

## `C_Reputation.SetSelectedFactionByID(factionID)`

ClassicAPI extension. Selects a faction in the reputation pane by ID —
the same convenience
[`C_Reputation.SetWatchedFactionByID`](#c_reputationsetwatchedfactionbyidfactionid)
gives over the stock index-based call.

The selection is held as a faction ID, so this sets it directly and the
faction does not have to be in the displayed list at the time.
`GetSelectedFaction()` maps the selection back to a 1-based displayed-list
index, and reports `0` while the faction is not listed.

Passing `0` clears the selection. Negative IDs are ignored.

```lua
C_Reputation.SetSelectedFactionByID(69)      -- Darnassus
print(GetFactionInfo(GetSelectedFaction()))  -- "Darnassus"
```

## `C_Reputation.SetWatchedFactionByID(factionID)`

Sets the faction shown above the XP bar by ID. The stock
`SetWatchedFactionIndex(displayedIndex)` accepts only a 1-based
displayed-list index, which forces addons to walk the index list
themselves. This wrapper takes a `factionID` directly.

- `factionID > 0` — sets the watched faction. Works even for
  factions the player hasn't yet encountered (the rep bar will
  show nothing until the player gains rep, then displays
  normally).
- `factionID == 0` — clears the watched faction.
- `factionID < 0` — silent no-op.

Returns nothing. The engine's UI / event machinery refreshes
automatically — `GetWatchedFactionInfo()` reflects the new state
on the next call.

```lua
C_Reputation.SetWatchedFactionByID(72)  -- Stormwind
print(GetWatchedFactionInfo())          -- "Stormwind", ...

C_Reputation.SetWatchedFactionByID(0)   -- clear
print(GetWatchedFactionInfo())          -- (empty)
```

## `C_Reputation.ToggleFactionAtWar(factionSortIndex)`

Changes the at-war state of the faction at a 1-based position in the
reputation list. The game refuses the change for some factions. See
[`C_Reputation.ToggleFactionAtWarByID`](#c_reputationtogglefactionatwarbyidfactionid)
for the rules.

```lua
C_Reputation.ToggleFactionAtWar(5)
```

## `C_Reputation.ToggleFactionAtWarByID(factionID)`

ClassicAPI extension. Flips a faction's at-war state by ID rather than by
displayed-list position.

Every rule the stock index-based call applies still applies here. The
toggle is refused when the faction is peace-forced (your own capitals,
some quest factions), and peace can't be declared while standing is below
`-3000`. Read
[`C_Reputation.GetFactionDataByID`](#c_reputationgetfactiondatabyidfactionid)
first to see whether a faction will accept the change:

```lua
local d = C_Reputation.GetFactionDataByID(87)   -- Bloodsail Buccaneers
if d.canToggleAtWar then
    C_Reputation.ToggleFactionAtWarByID(87)
end
```

Non-positive IDs are ignored. The change is sent to the server, so it
sticks the same way the reputation pane's checkbox does, and
`UNIT_FACTION` fires for `"player"` when the state actually changes — a
refused toggle stays silent.

## `C_Reputation.IsFactionActive(factionSortIndex)` / `C_Reputation.IsFactionActiveByID(factionID)`

Returns whether a faction is **not** filed under the "Inactive" heading
in the reputation pane. `IsFactionActive` takes a 1-based displayed-list
position; the `ByID` form (a ClassicAPI extension) takes a faction ID.

Both report `false` for anything that isn't a real faction with a
reputation slot — an out-of-range position, a category header, or an ID
the character has no slot for.

```lua
C_Reputation.IsFactionActiveByID(87)        -- true until you park it
C_Reputation.SetFactionInactiveByID(87)
C_Reputation.IsFactionActiveByID(87)        -- now false
```

## `C_Reputation.IsFactionInactive(factionSortIndex)`

Returns `1` if the faction at a 1-based position in the reputation list is in
the "Inactive" category, else `nil`.

```lua
if C_Reputation.IsFactionInactive(5) then
    -- the player put this faction in the Inactive category
end
```

## `C_Reputation.SetFactionActive(factionSortIndex, setActive)`

Moves the faction at a position in the reputation list out of the "Inactive"
category, or into it when `setActive` is `false`. Both arguments are
necessary.

```lua
C_Reputation.SetFactionActive(5, false)   -- file faction 5 under "Inactive"
```

The displayed list changes, so the positions of the other factions can change.
Read them again after the call. A position with no faction does nothing.

`C_Reputation.SetFactionInactive(factionSortIndex)` does the same as
`SetFactionActive(factionSortIndex, false)`.

## `C_Reputation.SetFactionInactiveByID(factionID)` / `C_Reputation.SetFactionActiveByID(factionID)`

ClassicAPI extension. Moves a faction into or out of the "Inactive"
category by ID rather than by displayed-list position.

Marking a faction inactive files it under the collapsible "Inactive"
heading in the reputation pane, which is how players park factions they
have finished with. The displayed list is rebuilt, so positions of the
other factions shift — read them again afterwards rather than reusing an
index from before the call.

```lua
C_Reputation.SetFactionInactiveByID(87)   -- park Bloodsail Buccaneers
C_Reputation.SetFactionActiveByID(87)     -- and bring it back
```

Non-positive IDs are ignored. A faction with no reputation slot is left
alone. The change is sent to the server, and `UNIT_FACTION` fires for
`"player"` when the state actually changes.

`canSetInactive` on
[`C_Reputation.GetFactionDataByID`](#c_reputationgetfactiondatabyidfactionid)
tells you whether a faction can take the change.

## `C_Reputation.GetLastStandingChange()`

Returns `factionID, newStanding, repGained` for the rep change
currently being fired, or `nil` if called outside that window.

Companion to [`FACTION_STANDING_CHANGED`](Events.md#faction_standing_changed-event).
The triple is the same payload as the event's `arg1, arg2, arg3`, but
the getter is also live during the
`CHAT_MSG_COMBAT_FACTION_CHANGE` event for the same change — useful
for addons that want to enrich the chat line with the factionID
(which the chat-event payload doesn't carry) without
double-registering for `FACTION_STANDING_CHANGED`:

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_COMBAT_FACTION_CHANGE")
f:SetScript("OnEvent", function()
    local factionID, newStanding, repGained = C_Reputation.GetLastStandingChange()
    if factionID then
        -- factionID is the real ID, not a parsed-out name string
        print(factionID, newStanding, repGained)
    end
end)
```

Outside a `CHAT_MSG_COMBAT_FACTION_CHANGE` or `FACTION_STANDING_CHANGED`
handler, it returns nothing. There is no "last change" memory — the
state is cleared as soon as the dispatch returns.

This is a ClassicAPI-only call. Addons can otherwise get the factionID
from `FACTION_STANDING_CHANGED` directly.

## `ExpandAllFactionHeaders()` / `CollapseAllFactionHeaders()`

Expands or collapses every header of the reputation list. Takes no
arguments and returns nothing.

The list is sorted again and `UPDATE_FACTION` fires, as with
`ExpandFactionHeader(index)` and `CollapseFactionHeader(index)`. Nothing
goes to the server, and the state is not saved.

```lua
ExpandAllFactionHeaders()
for i = 1, GetNumFactions() do
    print(GetFactionInfo(i))
end
```
