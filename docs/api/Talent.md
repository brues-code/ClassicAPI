# Talent

## `GetTalentSpellID(tabIndex, talentIndex, [rank[, classID]])`

Returns the spellID for the talent at the given `(tabIndex, talentIndex)`
and rank, or `nil` if the talent index is out of range or the rank slot
is empty. `GetTalentInfo` returns `(name, icon, tier, column,
currentRank, maxRank, ...)` with no spellID. This function gives the
spellID, so addons can chain into the spell APIs without maintaining their own
`(class, tab, idx) → spellID` lookup tables.

```lua
GetTalentSpellID(1, 9)           -- 14751  (Inner Focus, single rank)
GetTalentSpellID(1, 1)           -- 14525  (Wand Specialization, current rank)
GetTalentSpellID(1, 1, 1)        -- 14524  (Wand Specialization rank 1)
GetTalentSpellID(1, 1, 2)        -- 14525  (Wand Specialization rank 2)
GetTalentSpellID(1, 1, 1, 8)     -- 11210  (Arcane Subtlety r1 — Mage, classID 8)

-- chains into the spell APIs cleanly
GameTooltip:SetSpellByID(GetTalentSpellID(1, 9))
print(C_Spell.GetSpellName(GetTalentSpellID(1, 9)))  -- "Inner Focus"
```

`rank` is optional. When omitted, defaults to the player's currentRank
— the 5th return of `GetTalentInfo`, the same rank the talent UI
shows. If currentRank is 0 (no points spent), falls
back to rank 1 so the function still produces the talent's canonical
spellID for unallocated talents.

When provided explicitly, returns the spellID at that rank regardless
of how many points the player has invested. Useful for tooltip-on-hover
scenarios where you want to preview "what rank 5 would do" without
respec'ing.

`classID` is optional (4th arg; pass `rank` as nil to keep the default)
and queries any class's talent tree, with the same `(tab, idx)`
ordering as
[`GetTalentIDByIndex`](#gettalentidbyindextabindex-talentindex-classid). Because there's no "currentRank"
for a class you aren't, a cross-class query with no explicit `rank`
defaults to **rank 1** (rather than the player-currentRank default of
the same-class path).

Returns `nil` for:

- non-numeric or non-positive `tabIndex` / `talentIndex`
- `tabIndex` or `talentIndex` out of range for the class
- explicit `rank` exceeding the talent's allocated max — e.g. asking
  for rank 5 on a 1-rank talent like Inner Focus
- a `classID` that matches no class

Equivalent to one of `GetTalentInfo`'s extended returns — the talent's
spellID.

## `GetTalentIDByIndex(tabIndex, talentIndex[, classID])`

Returns the hidden talentID — the primary key of the
`Talent.dbc` row — for the talent at the given (tab, idx). Returns
`nil` for out-of-range indices.

```lua
GetTalentIDByIndex(1, 9)      -- 174  (Inner Focus, Discipline tier 3)
GetTalentIDByIndex(1, 1)      -- 166  (first Discipline talent)
GetTalentIDByIndex(1, 1, 8)   -- 37   (first Arcane talent — Mage, classID 8)
```

The stock `GetTalentInfo(tab, idx)` returns
`(name, icon, tier, column, currentRank, maxRank, ...)` but NOT the
talentID. We add this getter so addons that key on talentIDs (used for
`GetTalentInfoByID`, talent build sharing strings, etc.) work unmodified.

The optional `classID` (1-based: Warrior 1, Paladin 2, Hunter 3,
Rogue 4, Priest 5, Shaman 7, Mage 8, Warlock 9, Druid 11) queries any
class's talent tree, not just the local player's — useful for
talent-build tooling and previewing other specs. When omitted or nil,
it falls back to the player's own class.

With or without `classID`, the order is the order of the talent UI:
the tabs of the class in DBC row order, then the talents in DBC row
order in each tab. Thus `GetTalentIDByIndex(t, i)` and
`GetTalentIDByIndex(t, i, <player's class>)` return identical values.

## Talent previews

A talent preview is a plan of talent points. You add points to the plan
and remove them, and then you learn all of the plan with one call. The plan
spends no points until you learn it.

The plan obeys the talent rules:

- You can add a point only when you have a free point that the plan does
  not use.
- A talent can get points only when its tab has 5 points for each tier
  before the talent. Learned points and planned points both count.
- A talent can get points only when each talent that it needs has the
  necessary rank in the plan.
- The planned rank stays between the learned rank and the maximum rank.
- You cannot remove a point that a planned talent needs. You cannot remove
  a point that a higher tier with points needs.

The client clears the plan when your free talent points change. This occurs
when you learn a talent, gain a level or reset your talents, and at login.
When `CHARACTER_POINTS_CHANGED` fires, the plan is already clear.

The functions accept the `isPet` and `groupIndex` arguments. Only your own
talents in group 1 have a plan. For a pet or for another group, the
functions change nothing and return 0.

The default talent frame does not show the plan. An addon shows the plan
with these functions.

## `AddPreviewTalentPoints(tabIndex, talentIndex, points[, isPet[, groupIndex]])`

Adds points to the planned rank of a talent. A negative `points` removes
planned points.

```lua
AddPreviewTalentPoints(1, 1, 1)    -- plan one point in the first talent of tab 1
AddPreviewTalentPoints(1, 1, -1)   -- remove the planned point
```

The planned rank stops at the maximum rank of the talent. When you remove
points, the planned rank stops at the learned rank. If a talent rule
refuses the change, the plan does not change.

The function makes sure that one free point is available. It does not
make sure that all of `points` are free. Add one point for each click to
keep the plan in your free points.

When the planned points change, the function fires
[`PREVIEW_TALENT_POINTS_CHANGED`](#preview_talent_points_changed-event).
If `tabIndex`, `talentIndex` or `points` is not a number, the function
raises the error `Usage: AddPreviewTalentPoints(tabIndex, talentIndex,
points[, isPet[, groupIndex]])`. The function returns no value.

## `ResetPreviewTalentPoints(tabIndex[, isPet[, groupIndex]])`

Removes all planned points from one talent tab.

```lua
ResetPreviewTalentPoints(2)
```

When planned points are removed, the function fires
[`PREVIEW_TALENT_POINTS_CHANGED`](#preview_talent_points_changed-event)
with `talentIndex` 0. If `tabIndex` is not a number, the function raises the
error `Usage: ResetPreviewTalentPoints(tabIndex[, isPet[, groupIndex]])`.
The function returns no value.

## `ResetGroupPreviewTalentPoints([isPet[, groupIndex]])`

Removes all planned points from all talent tabs.

```lua
ResetGroupPreviewTalentPoints()
```

When planned points are removed, the function fires
[`PREVIEW_TALENT_POINTS_CHANGED`](#preview_talent_points_changed-event)
with `talentIndex` 0 and `tabIndex` 0. The function returns no value.

## `GetPreviewTalentPointsSpent(tabIndex[, isPet[, groupIndex]])`

Returns the number of planned points in one talent tab. Learned points are
not included.

```lua
local planned = GetPreviewTalentPointsSpent(1)   -- 3
```

Returns 0 for a tab that does not exist. If `tabIndex` is not a number,
the function raises the error `Usage: GetPreviewTalentPointsSpent(tabIndex[,
isPet[, groupIndex]])`.

## `GetGroupPreviewTalentPointsSpent([isPet[, groupIndex]])`

Returns the number of planned points in all talent tabs. Learned points are
not included.

```lua
local free = UnitCharacterPoints("player") - GetGroupPreviewTalentPointsSpent()
```

## `LearnPreviewTalents([isPet])`

Asks the server to learn the plan.

```lua
LearnPreviewTalents()
```

The function sends one request for each talent in the plan. The requests
go in the order of the tabs and the tiers. A talent that another talent
needs goes first.

The server learns each request that obeys its talent rules. It does not
report a refused request. When your free talent points change, the client
clears the plan. Thus a refused talent is not in the plan after the learn.

The function does nothing when the plan is empty or when `isPet` is true.
The function returns no value.

## `C_SpecializationInfo.GetTalentInfo(query)`

Returns a table with the learned rank and the planned rank of a talent.

```lua
local info = C_SpecializationInfo.GetTalentInfo({specializationIndex = 1, talentIndex = 1})
print(info.name, info.rank, info.previewRank, info.maxRank)   -- "Improved Wrath" 3 5 5
```

`query` is a table with these fields:

| Field | Type | Description |
|---|---|---|
| `specializationIndex` | number | The talent tab. |
| `talentIndex` | number | The talent in the tab, as in `GetTalentInfo`. |
| `tier` | number | With `column`, gives the talent when `talentIndex` is not set. |
| `column` | number | The column of the talent. |
| `isInspect` | boolean | `true` returns `nil`. |
| `isPet` | boolean | `true` returns `nil`. |
| `groupIndex` | number | A value other than 1 returns `nil`. |

The result has these fields:

| Field | Type | Description |
|---|---|---|
| `talentID` | number | The talent ID. |
| `name` | string | The name of the talent. |
| `icon` | string | The texture path of the icon. Not set when the spell has no icon. |
| `tier` | number | The tier, from 1. |
| `column` | number | The column, from 1. |
| `rank` | number | The learned rank. 0 when the talent has no points. |
| `maxRank` | number | The maximum rank. |
| `meetsPrereq` | boolean | `true` when you know the spell that the talent needs, or when it needs no spell. |
| `previewRank` | number | The planned rank. The learned rank when the talent has no planned points. |
| `meetsPreviewPrereq` | boolean | The same value as `meetsPrereq`. |
| `isExceptional` | boolean | `true` when the talent teaches an ability. |

Returns `nil` when no talent matches the query. If `query` is not a table,
the function raises the error `Usage: local result =
C_SpecializationInfo.GetTalentInfo(query)`.

`meetsPrereq` does not include the talents that this talent needs. Use
[`C_SpecializationInfo.GetTalentPrereqs`](#c_specializationinfogettalentprereqstabindex-talentindex-isinspect-ispet-groupindex)
for those talents.

## `C_SpecializationInfo.GetTalentPrereqs(tabIndex, talentIndex[, isInspect[, isPet[, groupIndex]]])`

Returns four values for each talent that a talent needs:

| Value | Type | Description |
|---|---|---|
| `tier` | number | The tier of the talent that is needed, from 1. |
| `column` | number | The column of the talent that is needed, from 1. |
| `isLearnable` | number | 1 when the learned rank of that talent is sufficient, else `nil`. |
| `isPreviewLearnable` | number | 1 when the planned rank of that talent is sufficient, else `nil`. |

```lua
local tier, column, isLearnable, isPreviewLearnable =
    C_SpecializationInfo.GetTalentPrereqs(1, 3)
```

`GetTalentPrereqs` returns the first three values of each group. A talent
that needs no talent returns no value. For `isInspect`, `isPet` or a group
other than 1, the third and fourth values are `nil`. If `tabIndex` or
`talentIndex` is not a number, the function raises the error `Usage:
C_SpecializationInfo.GetTalentPrereqs(tabIndex, talentIndex[, isInspect[,
isPet[, groupIndex]]])`.

## `GameTooltip:SetTalent(tabIndex, talentIndex[, isInspect[, isPet[, groupIndex[, isPreview]]]])`

`isPreview` shows the talent with the rank in the plan. Without `isPreview`,
the tooltip shows the learned rank, as before.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:SetTalent(1, 1, nil, nil, nil, true)
```

With `isPreview`, the tooltip changes in these ways:

- The rank line, the description and the next rank use the planned rank.
- The red lines for necessary talents and tier points use the plan. Planned
  points count for the tier.
- The green "click to learn" line is not shown. A green
  `TALENT_TOOLTIP_ADDPREVIEWPOINT` line is shown when
  `AddPreviewTalentPoints` can add one point to the talent.

`isPreview` has an effect only for your own talents in group 1. When
`isInspect` or `isPet` is true, or `groupIndex` is not 1, the tooltip shows
the learned rank.

### `PREVIEW_TALENT_POINTS_CHANGED` event

Fires when the number of planned talent points changes.

| Argument | Type | Description |
|---|---|---|
| `arg1` | number | The talent index. 0 when a tab or all of the plan was cleared. |
| `arg2` | number | The tab index. 0 when all of the plan was cleared. |
| `arg3` | number | The talent group, always 1. |
| `arg4` | number | The change in planned points. Negative for removed points. |

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PREVIEW_TALENT_POINTS_CHANGED")
f:SetScript("OnEvent", function()
    print(arg1, arg2, arg3, arg4)
end)
```

The event does not fire when the client clears the plan after your free
talent points change. Use `CHARACTER_POINTS_CHANGED` for that change.
