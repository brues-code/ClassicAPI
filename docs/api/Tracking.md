# Tracking

The game stores only the tracking spell that is active now. It does
not keep a list of the tracking spells you know. These globals add that
list. A minimap addon can then build a tracking menu without a hardcoded
spell table.

A tracking spell is a spell in your spellbook that finds creatures,
resources, or hidden units. This is the same test the game uses to find
the active tracker. The list covers Find Herbs, Find Minerals, Find
Treasure, the Hunter Track spells, Sense Undead, Sense Demons, and Track
Humanoids. It also covers server-added trackers, such as Turtle's Find
Trees. You do not have to maintain a spell list.

## `GetNumTrackingTypes()`

Returns the number of tracking spells in your spellbook.

```lua
GetNumTrackingTypes()   -- for example, 8 for a Hunter
```

## `GetTrackingInfo(index)`

`index` starts at 1 and follows spellbook order. The function returns
these five values, or `nil` if `index` is out of range:

| # | Value | Type | Notes |
|---|-------|------|-------|
| 1 | `name` | string | Localized spell name. |
| 2 | `texture` | string | Icon path. Give it to `texture:SetTexture(...)`. The active tracker shows its "active" icon if the spell has one. `nil` if the icon is missing. |
| 3 | `active` | number | `1` when this tracker is the one now in effect, otherwise `nil`. |
| 4 | `category` | string | Always `"spell"`. There are no non-spell trackers here. |
| 5 | `spellID` | number | The tracking spell's ID. This is a ClassicAPI extra. |

```lua
local name, texture, active, category, spellID = GetTrackingInfo(1)
```

## `SetTracking([index])`

Turns on the tracking spell at `index`. You select a tracker
when you cast its spell. This function casts it. For an out-of-range
index, it does nothing.

If you do not give a number, the function turns off the active tracker.
This is the same as `CancelTrackingBuff()`. When the tracker turns off,
`PLAYER_AURAS_CHANGED` fires.

```lua
for i = 1, GetNumTrackingTypes() do
    local name = GetTrackingInfo(i)
    if name == "Find Herbs" then
        SetTracking(i)
        break
    end
end
```
