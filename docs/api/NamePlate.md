# NamePlate

`C_NamePlate.*` returns nameplate `Frame` objects keyed off unit data.
The functions cover every visible unit that has a nameplate.

The `"nameplateN"` unit-token family is also supported — see
[Unit tokens](#unit-tokens-nameplaten) below. `NAME_PLATE_UNIT_ADDED`
/ `_REMOVED` / `_CREATED` events fire on the frame where the set of
visible plates changes (see [the events section](Events.md#name_plate_created--name_plate_unit_added--name_plate_unit_removed-events)).

## `nameplateNotSelectedAlpha`

When you have a target, the alpha of the default nameplates of all other
units. At the default `0.5`, a non-target plate draws half-faded. At `1`,
every plate draws at full alpha. Addons that draw their own plates keep
their own settings.

If the value is negative, a target does not change the other nameplates.
They look the same as with no target, and
[`nameplateOccludedAlphaMult`](#nameplateoccludedalphamult) applies to them.

```lua
/dump SetCVar("nameplateNotSelectedAlpha", "-1")
```

## `nameplateSelectedAlpha`

The alpha of a default nameplate whose unit is the current target. At
the default `1`, the target plate draws at full alpha. At `0.5`, it
draws half-faded like the rest. Addons that draw their own plates keep
their own settings. Each character has its own value.

```lua
/console nameplateSelectedAlpha 0.5
```

## `nameplateOccludedAlphaMult`

This cvar makes the nameplates of units that are not in your line of sight
more transparent. The alpha of such a nameplate is multiplied by the value.
The default is `1`, which changes nothing. At `0.4`, these nameplates are
faint. At `0`, they are not visible. The game uses values from `0` to `1`,
and saves the value with your settings.

By default, the cvar has an effect only while you have no target. When you
select a target, the other nameplates use
[`nameplateNotSelectedAlpha`](#nameplatenotselectedalpha), in line of sight
or not. To use this cvar with a target too, set `nameplateNotSelectedAlpha`
to `-1`. A target that
[soft targeting](Targeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend)
set, and that you did not select, counts as no target here.

- A unit is not in line of sight when terrain, a building or another object
  is between your character and the unit. The position of the camera has no
  effect.
- A unit in melee range is always in line of sight.
- The nameplates of your target and of the soft targets do not change.
- The change to the new alpha and back is smooth. It takes approximately
  0.3 seconds.

Addons that draw their own plates keep their own settings. UnitXP_SP3's
`UXP_ModernNameplateDistance` removes the nameplates of units that the
camera cannot see. Set it to `0` to see these nameplates faint instead.

```lua
/dump SetCVar("nameplateOccludedAlphaMult", "0.4")
/dump SetCVar("nameplateNotSelectedAlpha", "-1")  -- also with a target
```

## Nameplates by kind of unit

These cvars select which kinds of units get a nameplate. They work
together with the enemy and friendly nameplate switches
(`ShowNameplates()`, `ShowFriendNameplates()`). A unit that a cvar
turns off gets no plate, and no `NAME_PLATE_UNIT_ADDED` fires for it.

| cvar | default | the units it covers |
|---|---|---|
| `nameplateShowFriendlyPlayers` | `1` | Friendly players, and the pets, guardians and totems of players. |
| `nameplateShowFriendlyNpcs` | `1` | All other friendly units. |
| `nameplateShowEnemyPets` | `1` | Enemy pets of players. |
| `nameplateShowEnemyGuardians` | `1` | Enemy guardians of players. |
| `nameplateShowEnemyTotems` | `1` | Enemy totems of players. |
| `nameplateShowEnemyMinions` | `1` | Sets the three enemy cvars above when it changes. |
| `nameplateShowFriendlyPlayerPets` | `1` | Friendly pets of players. |
| `nameplateShowFriendlyPlayerGuardians` | `1` | Friendly guardians of players. |
| `nameplateShowFriendlyPlayerTotems` | `0` | Friendly totems of players. |
| `nameplateShowFriendlyPlayerMinions` | `1` | Sets the three friendly player cvars above when it changes. |
| `SoftTargetNameplateFriend` | `0` | `1` keeps the plate of `"softfriend"` when its friendly cvar is off. |
| `SoftTargetNameplateInteract` | `0` | `1` keeps the plate of `"softinteract"` when its friendly cvar is off. |
| `SoftTargetNameplateEnemy` | `0` | `1` shows the plate of `"softenemy"` when enemy nameplates are off. |

A unit that a player owns is a totem, a pet or a guardian:

- A totem is a unit of creature type Totem.
- A pet is a unit that a player charmed or summoned.
- A guardian is a unit that a player created, and did not charm or
  summon.

The pet, guardian and totem cvars apply only to the units of players.
The units of NPCs follow `nameplateShowFriendlyNpcs`, or the enemy
switch. A friendly totem of an NPC never gets a plate.

```lua
/dump SetCVar("nameplateShowEnemyTotems", "0")
```

## `nameplateUnattackablePlayersFriendly`

When this cvar is `1`, a player of the other faction that you cannot attack
looks like a friendly unit. Usually, this is a player without a PvP flag.
At the default `0`, such a player has an enemy nameplate.

- The player gets a friendly nameplate. This nameplate follows the friendly
  nameplate switch and the cvars for friendly players.
- The pets, guardians, totems and other creatures of the player get friendly
  nameplates too. Their names and selection circles have the color of the
  player's name.
- When you can attack the player, the player and the creatures look like
  enemies again at once.

The game must know the owner of a creature. If the owner is not in view, the
creature looks like an enemy. Some spells summon a creature without an owner.
The cvar does not change these creatures.

`UnitSelectionColor` and `UnitSelectionType` return the color that the game
shows. The cvar does not change targeting, attacks, `UnitIsFriend` or
`UnitCanAttack`.

```lua
/dump SetCVar("nameplateUnattackablePlayersFriendly", "1")
```

## `nameplateUseClassColorForFriendlyPlayerUnitNames`

When this cvar is `1`, the nameplate of a friendly player shows the name
in the class color of that player. At the default `0`, the names are
white.

The class color comes from `RAID_CLASS_COLORS`. If the table has no
entry for the class, the name is white. When an addon writes a new entry
or a new table, the plates use the new colors the next time that they
set a name color. A change to one field of an entry
(`RAID_CLASS_COLORS.MAGE.r = 1`) has no effect until the next write of
an entry or a table.

The hover and hit colors stay above the class color. While the mouse is
on the plate, the name is yellow. For 5 seconds after the unit is hit,
the name is red. Then the name changes back to the class color.

If a player stops being friendly (for example, in a duel), the name
changes to white. This change occurs when the mouse leaves the plate or
when a hit flash ends. When the cvar changes, all shown plates change
color at once. Addons that draw their own plates keep their own colors.

```lua
/dump SetCVar("nameplateUseClassColorForFriendlyPlayerUnitNames", "1")
```

## `nameplateMaxDistance`

The farthest distance, in yards, at which a unit shows a nameplate. The
default is `41`. The game uses values from `0` to `1000`. A value less
than `0` counts as `0`, and a value more than `1000` counts as `1000`. A
change takes effect immediately. The game saves the value with your
settings.

The game measures the distance from the unit that the camera follows.
Usually, this unit is your character. Only a unit that the game loaded
gets a nameplate. A larger value does not add units that the game did
not load.

nampower's `NP_NameplateDistance` cvar sets the same distance. The cvar
that you set last applies. Two more rules apply:

- When the game starts, `nameplateMaxDistance` applies. A `/reload` does
  not apply it again.
- If you set a distance in `NP_NameplateDistance`,
  `nameplateMaxDistance` copies that distance one time. This occurs when
  the game starts and `nameplateMaxDistance` has its default value.

```lua
/dump SetCVar("nameplateMaxDistance", "60")
```

## `nameplateStackingTypes`

This cvar selects which nameplates stack. When a nameplate that stacks
overlaps another nameplate that stacks, the nameplate moves up and sits on
top of the other nameplate. Each bit of the value is one
`Enum.NamePlateStackType`. Use `C_CVar.GetCVarBitfield` and
`C_CVar.SetCVarBitfield` to read and set the bits.

| Bit | `Enum.NamePlateStackType` | Nameplates that stack |
|---|---|---|
| 1 | `Enemy` | nameplates of units that do not get a friendly nameplate |
| 2 | `Friendly` | nameplates of friendly units |

`Enum.NamePlateStackType.None` is `0`. By default, no bit is set. Then
the game keeps nameplates apart as usual. It moves each nameplate up,
down, left, or right until the nameplate does not touch the others. The
game saves the value with your settings.

- The game places the nameplates one after the other. Players come first,
  then bosses, then elites, then all other units. In each group, the
  nameplate with the lower `nameplateN` number comes first. Here, a boss is
  a unit with the `"worldboss"` classification, or a unit that the game data
  marks as a boss.
- A nameplate moves up onto each nameplate that came before it and that it
  overlaps. As a result, the nameplate of a boss does not move up because of
  the nameplates of its adds.
- Two nameplates overlap when their boxes touch. The box of a nameplate holds
  all that the nameplate draws: its shown text and textures, and those of its
  child frames. Empty space on the nameplate does not count.
- The width of the box is multiplied by `nameplateOverlapH` (default `0.8`),
  and its height by `nameplateOverlapV` (default `1.1`). The center of the box
  stays in the same place.
- An addon can make the box from only some parts of the nameplate with
  [`nameplate:SetStackingBoundsFrame`](#nameplatesetstackingboundsframeframe).
- If `nameplateOverlapH` is smaller, nameplates that are side by side can
  come closer before one moves. If `nameplateOverlapV` is larger, stacked
  nameplates have more space between them.
- In a stack of 6 or more nameplates, the space between two nameplates is
  0.7 of the usual space.
- A nameplate moves smoothly to its new position. When it no longer
  overlaps, it moves back down smoothly.
- While a nameplate is above its usual position, its bottom stays below
  92% of the screen height. For the nameplate of your target or of a soft
  target, the bottom also stays above 10% of the screen height.
- Nameplates that do not stack stay apart from the stacked nameplates and
  from each other. This is the same as when no bit is set.
- When nameplates cover each other, the nameplate of your target is on top.
  Then come the nameplates of the soft enemy, the soft friend, and the soft
  interact unit. For all other units, the nearer unit is on top. The
  nameplate on top also gets the mouse clicks. Chat bubbles stay above all
  nameplates.
- While a nameplate is on top of another, `GetFrameLevel()` still returns the
  frame level that the nameplate or the addon set.

```lua
/dump C_CVar.SetCVarBitfield("nameplateStackingTypes", Enum.NamePlateStackType.Enemy, true)
/dump SetCVar("nameplateOverlapV", "0.8")  -- stacked nameplates sit closer together
```

## `nameplate:SetStackingBoundsFrame(frame)`

Selects the frame that makes a nameplate's box when nameplates stack (see
[`nameplateStackingTypes`](#nameplatestackingtypes)). Usually, the box holds
all that the nameplate draws. Use this function to ignore some parts, for
example a glow around the nameplate of your target. The function does not
change the nameplate itself or the area that takes clicks.

- The box holds the text and the textures of `frame` and of its child frames.
  The size of `frame` itself does not count. A frame without text or textures
  gives no box, and then the nameplate does not stack.
- `frame` must be a child of the nameplate: its parent is the nameplate. If the
  parent is a different frame, the box holds all that the nameplate draws.
- `frame` can be hidden, and its textures can be fully transparent. But a hidden
  texture does not count.
- The box follows the contents of `frame`. You do not have to call the function
  again when they change.
- The nameplate keeps `frame` when it shows a different unit. Thus one call for
  each nameplate is sufficient. A `/reload` clears it.
- To use all that the nameplate draws again, call the function with the
  nameplate as `frame`.
- The function causes an error if you call it on a frame that is not a
  nameplate, or without a frame.

```lua
-- Only the health bar and the 14 units below it count.
local plate = C_NamePlate.GetNamePlateForUnit("target")
local bounds = CreateFrame("Frame", nil, plate)
bounds:SetPoint("TOPLEFT", myHealthBar, "TOPLEFT", 0, 0)
bounds:SetPoint("BOTTOMRIGHT", myHealthBar, "BOTTOMRIGHT", 0, -14)
local texture = bounds:CreateTexture()
texture:SetAllPoints(bounds)
texture:SetTexture(0, 0, 0, 0)  -- you cannot see it, but it counts
plate:SetStackingBoundsFrame(bounds)
```

## `C_NamePlate.GetNamePlates([includeForbidden [, buf]])`

Returns a 1-based table of nameplate `Frame` objects — one per
unit that currently has an allocated **Lua-registered** nameplate.
The frames are real Lua tables with methods (`:GetName()`,
`:GetWidth()`, `:SetAlpha()`, etc.) and any addon-added decorations
on them.

```lua
local plates = C_NamePlate.GetNamePlates()
for i, plate in ipairs(plates) do
    print(i, plate:GetName(), plate:GetWidth())
end
```

`includeForbidden` has no effect.

If you give `buf` (ClassicAPI extension), the function writes the list into
`buf`, sets the entries after the last one to `nil`, and returns `buf`. It
makes no new table. Use this form in code that reads the list on each frame.

Two kinds of plates can show up. Both give you the same frame object
that every other path gives you for that plate:

- **Addon-created plates** (pfUI, TidyPlates, NamePlateMod, and
  others): built with `CreateFrame`. The addon puts its own fields
  and methods on that frame, and you see them here.

- **Default engine plates**: built by the engine without
  `CreateFrame`. The first call registers the frame with Lua. Every
  later call gives you that same object.

Identity is stable across calls for both kinds. Two calls give you the
same table for one plate, so you can compare frames with `==`. Fields
that you set on a frame stay on it.

A plate frame comes from a pool. When the unit goes out of range, the
engine can give that frame to a different unit. Do not store a frame
across that point. When you need plates, call `GetNamePlates()` again.

## Reading region content from a default nameplate

Default plates have six child regions in stable positions. Walk them
with `:GetRegions()`:

```lua
local plates = C_NamePlate.GetNamePlates()
for _, plate in ipairs(plates) do
    local regions = {plate:GetRegions()}
    local name  = regions[3]:GetText()              -- e.g. "Joseph Dalton"
    local level = tonumber(regions[4]:GetText())    -- e.g. 60
    -- regions[1], [2], [5], [6] are textures (border, healthbar,
    -- glow, raid-icon — order depends on the engine's draw order)
end
```

Lua 5.0 has no `select()`, so collect into a table via
`{plate:GetRegions()}` and index. Addon-created plates have
different region layouts — those frames inherit whatever shape the
addon built, not this one.

## `C_NamePlate.GetNamePlateForUnit(unitToken)`

Returns the nameplate Frame for a single unit, or `nil` if the unit
has no allocated nameplate. Any unit token works, including group
tokens such as `party1` and `raid5`.

```lua
local plate = C_NamePlate.GetNamePlateForUnit("target")
if plate then
    local regions = {plate:GetRegions()}
    print("targeting:", regions[3]:GetText())   -- e.g. "Santora"
end
```

The frame object is the same one that `GetNamePlates()` gives you for
that plate. Do not store the result across the unit going out of
range. The engine can give that frame to a different unit.

## `C_NamePlate.GetNamePlateForGUID(guidString)`

A ClassicAPI extension. Same as `GetNamePlateForUnit` but takes the `"0xHHHHHHHHHHHHHHHH"`
GUID-string form. Useful when you've stored a unit GUID across
events (e.g., converted the positional `"nameplateN"` token to a
GUID via `UnitGUID(arg1)` at `NAME_PLATE_UNIT_ADDED` time) and need
the frame later.

```lua
local platesByGuid = {}

local f = CreateFrame("Frame")
f:RegisterEvent("NAME_PLATE_UNIT_ADDED")
f:SetScript("OnEvent", function()
    -- arg1 = "nameplateN" token; convert to stable GUID for storage
    local guid = UnitGUID(arg1)
    platesByGuid[guid] = C_NamePlate.GetNamePlateForGUID(guid)
end)
```

Returns `nil` if the GUID doesn't parse, doesn't resolve to a
visible unit, or the unit has no allocated nameplate.

## `C_NamePlate.GetNamePlateGUIDs([buf])`

A ClassicAPI extension. Returns a 1-based table of GUID strings
(`"0xHHHHHHHHHHHHHHHH"` format) — one per unit with an allocated
nameplate, **regardless** of whether the frame has been registered
with Lua. Catches default engine nameplates that
[`GetNamePlates`](#c_nameplategetnameplatesincludeforbidden--buf) can't surface as
frames.

```lua
/dump C_NamePlate.GetNamePlateGUIDs()
-- { "0xF13000C36C26FD02", "0xF130000009276912", ... }
```

The list includes a plate no matter which nameplate system draws it.
The order is not stable across calls.

If you give `buf` (ClassicAPI extension), the function writes the list into
`buf`, sets the entries after the last one to `nil`, and returns `buf`. It
makes no new table. Use this form in code that reads the list on each frame.

## `C_NamePlate.SetNamePlateSize(width, height)`

Sets the size of all nameplates, in UI units (the units of
`Frame:SetSize`). The size is also the area that takes clicks. The
health bar and the level text of a default plate scale with it. The
plates that show now change at once.

The size stays until the game closes. A `/reload` does not reset it.

```lua
/run C_NamePlate.SetNamePlateSize(160, 40)
```

## `C_NamePlate.GetNamePlateSize()`

Returns `width, height`, the size of all nameplates in UI units. Before
a call to `SetNamePlateSize`, it returns the default size for your
screen.

```lua
/dump C_NamePlate.GetNamePlateSize()
```

## `C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top, bottom)`

Sets how far in from each edge the nameplates of a type stop taking
clicks. `type` is `0` for the plates of friendly units and `1` for
the plates of units that you can attack. The insets are UI units. A
positive inset makes the area that takes clicks smaller. A negative
inset cannot make it larger than the plate. A `/reload` sets all
insets back to `0`.

```lua
/run C_NamePlateManager.SetNamePlateHitTestInsets(1, 10, 10, 5, 5)
```

## `C_NamePlateManager.GetNamePlateHitTestInsets(type)`

Returns `left, right, top, bottom`, the insets of a nameplate type.
A `type` other than `0` or `1` gives the insets of type `0`.

```lua
/dump C_NamePlateManager.GetNamePlateHitTestInsets(1)
```

## Unit events and tokens

A unit event fires one time for each token of the unit. For example, a unit
that is your target and your focus fires each event one time with `"target"`
and one time with `"focus"`.

The unit events that ClassicAPI adds use these tokens, in this order:
`player`, `pet`, `partyN` or `partypetN`, `raidN` or `raidpetN`,
`nameplateN`, `bossN`, `target`, `targettarget`, `focus`, `focustarget`,
`npc`, `softenemy`, `softfriend`, `softinteract`, `pettarget`, `markN`, and
`totemN`. Examples of these events are `UNIT_POWER_UPDATE`,
`UNIT_TARGETABLE_CHANGED`, and `UNIT_CONNECTION`. They do not fire for
`mouseover`.

The other unit events, for example `UNIT_HEALTH`, `UNIT_AURA`, and
`UNIT_COMBAT`, fire first for `player`, `pet`, `target`, `partyN`,
`partypetN`, `raidN`, `raidpetN`, `npc`, and `mouseover`. Then they fire for
`nameplateN`, `bossN`, `targettarget`, `focus`, `focustarget`, `softenemy`,
`softfriend`, `softinteract`, `pettarget`, `markN`, and `totemN`.

Some tokens have special rules:
- In a raid, you are also `raidN`.
- `targettarget` is the target of your target. When you are your own
  target, it is you.
- `focustarget` is the target of your focus. When you are your own focus, it
  is your target.
- `pettarget` is the target of your pet.
- A `targettarget`, `focustarget`, or `pettarget` unit that is not
  selectable gets no events, except a player.

## Unit tokens (`nameplateN`)

`"nameplate1"`, `"nameplate2"`, … work as unit tokens against every
`UnitX` function: `UnitName`, `UnitGUID`, `UnitClass`, `UnitHealth`,
`UnitHealthMax`, `UnitLevel`, `UnitFaction`, `UnitReaction`,
`UnitExists`, `UnitIsPlayer`, `UnitIsEnemy`, `UnitIsDead`, etc. —
~30 functions for free.

```lua
-- A slot can be vacant, so skip gaps. Do not stop at the first one.
for i = 1, 40 do
    local token = "nameplate" .. i
    if UnitExists(token) then
        print(i, UnitName(token), UnitClass(token))
    end
end
```

Indices are **assigned slots**: a plate keeps its slot for its entire
lifetime, so surviving plates are **never renumbered** when another plate
is removed. A removed plate frees its slot,
and the next new plate reuses the lowest free slot. So a middle plate
vanishing leaves the others' `nameplateN` tokens unchanged (that slot simply
becomes vacant until a new plate reuses it) — `UnitExists("nameplateN")`
returns `false` for a currently-free slot. Stable for the lifetime of a
single plate; no reordering, ever.

Token chains work too — `"nameplate1target"`, `"nameplate1targettarget"`,
etc. — the same way as `targettarget`. Other suffixes (`pet`,
`master`) do not chain. They do not chain after the stock tokens
either.

Out-of-range indices return `nil` cleanly without raising "Unknown
unit name" — `UnitExists("nameplate99")` just returns `false`.

**Unit events fire for `"nameplateN"`.** Every unit event fires with
`arg1 == "nameplateN"` for a unit that has a nameplate, as it does for a
party token. This includes `UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, and
`UNIT_NAME_UPDATE`. The events start after `NAME_PLATE_UNIT_ADDED` and stop
after `NAME_PLATE_UNIT_REMOVED`.

## Unit tokens (`markN`)

`"mark1"` … `"mark8"` work as unit tokens against every `UnitX`
function, resolving to whichever unit currently wears that raid-target
marker (`mark1` = star, `mark2` = circle, … `mark8` = skull — the same
1–8 order as `SetRaidTarget` / `GetRaidTargetIndex`):

```lua
if UnitExists("mark8") then                       -- something is skull-marked
    print(UnitName("mark8"), UnitHealth("mark8"))
end
```

`UnitExists("markN")` returns `false` when that marker is unset, when the
marked unit is out of range / not synced, or when the marker is on a
non-unit (a marked corpse, gameobject, or loot). Token chains compose —
`"mark1target"`, `"mark1targettarget"` — the same as for the other token
families.

**Unit events fire for `"markN"`.** Every unit event fires with
`arg1 == "markN"` for the marked unit, as it does for `"target"`. This
includes `UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, and `UNIT_NAME_UPDATE`:

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UNIT_HEALTH")
f:SetScript("OnEvent", function()
    if arg1 == "mark8" then
        -- skull's health changed; UnitHealth("mark8") is fresh here
    end
end)
```

A unit that you mark while it is out of range fires its events when it
comes into range. A marker on something that is not a unit fires no
events.

## `GetNextAvailableRaidTargetMarkerIndex(startIndex [, reverseSearch [, wrapSearch [, treatDeadNonFriendlyAsAvailable]]])`

Returns the first raid target marker, from `startIndex` on, that no unit
has. The markers are `1` (star) to `8` (skull). If no marker is available,
it returns `0`.

- `reverseSearch` `true` searches down, to `1`. Otherwise it searches up,
  to `8`.
- `wrapSearch` `true` continues at the other end, one time around all
  eight markers.
- `treatDeadNonFriendlyAsAvailable` `true` also counts a marker as
  available when its unit is dead and not friendly.
- A marker on a unit that is not loaded is not available.

```lua
local mark = GetNextAvailableRaidTargetMarkerIndex(1, false, true)
if mark > 0 then
    SetRaidTarget("target", mark)
end
```

## `Constants.RaidMarkerConsts`

| Field | Value |
|---|---|
| `MAX_RAID_TARGETS_USER` | 8 |
| `MAX_RAID_TARGETS_RESTRICTED` | 8 |
| `MAX_VALID_RAID_TARGETS` | 0 |
| `MAX_RAID_MARKERS` | 8 |

## Unit tokens (`totemN`)

`"totem1"` … `"totem4"` are unit tokens for every `UnitX` function. Each
token is your totem creature in one totem slot. The slots are the same as
for [`GetTotemInfo`](Totem.md#gettoteminfoslot): `1` Fire, `2` Earth, `3` Water,
`4` Air. This is a ClassicAPI extension.

```lua
local guid = UnitGUID("totem1")                     -- your Fire totem
if UnitExists("totem2") then
    print(UnitName("totem2"), UnitHealth("totem2"))  -- your Earth totem
end
```

`UnitExists("totemN")` returns `false` when the slot has no totem. It also
returns `false` until the client sees the totem creature. At that time,
`GetTotemInfo` also gets the name. Token chains also work, for example
`"totem1target"`, the same as for the other token families.
`TargetUnit("totem1")` does the same thing as `TargetTotem(1)`.

**Unit events fire for `"totemN"`.** Every unit event fires with
`arg1 == "totemN"` for your totem, as it does for `"target"`. This
includes `UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, and `UNIT_NAME_UPDATE`.
The events start when the client sees the totem creature. They stop when
the slot becomes empty.

## Unit tokens (`bossN`)

`"boss1"` … `"boss5"` are unit tokens for every `UnitX` function. Each
token is a boss of the encounter that your group fights now. This is the
encounter that writes `ENCOUNTER_START` to the combat log file: a fight
between your group and a boss.

```lua
for i = 1, 5 do
    local unit = "boss" .. i
    if UnitExists(unit) then
        print(i, UnitName(unit), UnitHealth(unit))
    end
end
```

The tokens obey these rules:
- `boss1` is the boss that started the fight. A boss that joins the fight
  later gets the next number. For example, in the Twin Emperors fight, the
  second emperor becomes `boss2`.
- A boss keeps its token until the encounter ends, also after the boss dies.
  The encounter ends at a kill, at a wipe, or at a loading screen. Then all
  the tokens become empty at the same time.
- Only bosses get a token. A boss is a world boss (`UnitClassification`
  returns `"worldboss"`), or a creature that an addon adds with
  [`C_InstanceEncounter.AddBossCreatureID`](Instance.md#c_instanceencounteraddbosscreatureidcreatureid--c_instanceencounterremovebosscreatureidcreatureid--c_instanceencountergetbosscreatureids).
  Most dungeon bosses are only elite, so they get no token until an addon
  adds them. Adds get no token.
- `UnitExists("bossN")` returns `false` when the token has no boss. It also
  returns `false` when the boss is out of range, but `UnitGUID("bossN")`
  still returns its GUID.
- Token chains work, for example `"boss1target"`, the same as for the
  other token families.

[`INSTANCE_ENCOUNTER_ENGAGE_UNIT`](Events.md#instance_encounter_engage_unit-event)
fires when a boss gets its token and when it loses its token.

**Unit events fire for `"bossN"`.** Every unit event fires with
`arg1 == "bossN"` for the boss, as it does for `"target"`. This includes
`UNIT_HEALTH`, `UNIT_AURA`, `UNIT_COMBAT`, and `UNIT_NAME_UPDATE`.

## Unit tokens (GUID literals)

A raw 64-bit GUID literal — `"0x"` followed by up to 16 hex digits
(e.g. `"0xF130000000000A5"`) — works as a unit token against the same
`UnitX` surface, so a GUID can be passed anywhere a token is expected:

```lua
local guid = UnitGUID("target")        -- e.g. "0xF13000..."
print(UnitName(guid), UnitHealth(guid), UnitClass(guid))
```

Hex parsing is case-insensitive; the parsed GUID is handed to the engine's
own object-manager lookup (the identical path `"player"` takes), so a GUID
for a unit that isn't currently loaded (out of range, not synced) resolves
to `nil` exactly like any absent unit — no error. Suffix chains compose:
`"0x…target"` walks to the referenced unit's target.

This is the **input** direction only — to obtain a token's GUID use
[`UnitGUID`](Unit.md#unitguidunit).

**Compatible with SuperWoW.** SuperWoW provides the same GUID-input support,
so when it's loaded we detect it and defer to its resolver (no double
handling); when it isn't, this fills the gap. Either way GUID-token input
behaves identically, so addons needn't care whether SuperWoW is present.

## Unit tokens (names)

The unit functions also accept a name in place of a token. The name can be
yours, the name of a party or raid member, or the name of a pet that belongs
to you or to a group member.

```lua
print(UnitHealth("Feral"), UnitClass("Feral"))
TargetUnit("Feral-pet")
```

```
/cast [@Feral] Rejuvenation
```

The rules for a name:

- The name must match the full name of the unit. Uppercase and lowercase
  letters are equal.
- A group member matches also when the member is out of range. A pet
  matches only when the client can see it.
- In a raid, the raid members are compared. In a party, the party members
  are compared. Your own name comes first, then the members, then the pets.
  The first match is the unit.
- A token comes before a name. If a member has the name `Target`,
  `"Target"` gives your target. If the token has no unit at that time, the
  member is the unit.
- After the name, `-target` moves to the target of the unit, and `-pet`
  moves to its pet. You can use more than one: `"Feral-pet-target"`. The
  `-pet` part works for you and for group members.

Other names are not accepted. This includes players outside your group and
NPCs. To get a token for one of these units, use
[`UnitTokenFromName`](Unit.md#unittokenfromnamename--exactmatch).

A text that is not a token and not one of these names names no unit. The
unit functions then give the same result as for a unit that is not there,
and they do not raise an error. For example, `UnitName("Nobody")` returns
`nil`.

## `IsUnitToken(value)`

Returns `true` when `value` is a unit token, and `false` when it is anything
else. The name of you, a group member, or one of your pets counts as a
token, because the unit functions accept it (see
[Unit tokens (names)](#unit-tokens-names)). Other character names are
`false`.

Several functions come in pairs, one that takes a token and one that searches
by name. The token function does nothing for a name that it does not know.
Use this to pick between them:

```lua
if IsUnitToken(x) then TargetUnit(x) else TargetByName(x) end
if IsUnitToken(x) then FollowUnit(x) else FollowByName(x) end
```

That is the common case for conditional slash commands, because
`SecureCmdOptionParse` returns either kind from the same expression.
`/target [@focus]` gives the token `focus`, and `/target Bob` gives the name
`Bob`.

The answer covers every token family the client accepts, including
`nameplateN`, `markN`, `totemN`, `bossN`, `focus`, GUID literals, and suffix chains such as
`focustarget`.

The question is whether the text names a token, not whether a unit is there.
So `"target"` with nothing targeted, and `"party3"` while solo, are both
`true`. A missing or non-string argument is `false`.

A name that reads like a token is treated as the token. Call the by-name
function directly to reach a player named `Target`.

*ClassicAPI extension.*
