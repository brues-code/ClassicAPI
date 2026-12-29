# Spell

> **All `C_Spell.*` functions in this section accept any spell
> identifier**, not just a numeric `spellID`. The first argument can be:
>
> - **number** — spellID, used directly.
> - **`|Hspell:N|h` hyperlink** — extracted by parsing for the
>   embedded `spell:N` payload, so
>   `C_Spell.X(GetSpellLink(id))` round-trips cleanly.
> - **spell name** — the same name rules as `CastSpellByName`, so the
>   lookup is not case-sensitive. Accepts `(Rank N)` suffixes. Bounded to spells in the **player's known
>   spellbook** — not arbitrary Spell.dbc rows.
>
> Unrecognized identifiers (garbage strings, nil, tables, etc.) return
> `nil` rather than raising a Lua usage error — the permissive `C_Spell.*`
> convention. Function entries below write
> `(spellID)` in the signature for brevity but the broader shape is
> accepted everywhere.
>
> The legacy globals in this section (`GetSpellInfo`, `IsPassiveSpell`,
> `IsHarmfulSpell`, `IsUsableSpell`, etc.) keep their existing
> `(slot, bookType)` overload — only the `C_Spell.*` namespace is
> broadened.

## `C_Spell.DoesSpellExist(spellID)`

Returns `true` if `spellID` resolves to a populated `Spell.dbc`
record, `false` otherwise. Cheap pre-flight check for any of the
spellID-keyed `C_Spell.*` calls — if this returns `false`, the rest
of the family will return nil/empty.

```lua
if C_Spell.DoesSpellExist(133) then
    local info = C_Spell.GetSpellInfo(133)  -- safe
end
```

## `C_Spell.IsSpellDataCached(spellIdentifier)`

Returns `true` if the data of the spell is loaded. `spellIdentifier` is a
spell ID, a spell link, or the name of a spell in your spellbook. The data
of every spell that exists is always loaded. Thus the result is `true` for
each spell that exists, and `false` for all other values.

```lua
C_Spell.IsSpellDataCached(133)     -- true
C_Spell.IsSpellDataCached(999999)  -- false
```

## `C_Spell.RequestLoadSpellData(spellIdentifier)`

Asks for the data of a spell. `spellIdentifier` is a spell ID, a spell
link, or the name of a spell in your spellbook. The function returns no
values.

The function sends `SPELL_DATA_LOAD_RESULT(spellID, success)` before it
returns. If the spell exists, `success` is `true`. If no spell has this ID,
`success` is `false`. If `spellIdentifier` does not give a spell ID, the event
does not occur.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("SPELL_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    if arg2 then
        print(C_Spell.GetSpellName(arg1))
    end
end)
C_Spell.RequestLoadSpellData(133)  -- prints "Fireball"
```

## `C_Spell.GetSchoolString(schoolMask)`

Returns the localized name for a damage-school bitmask. Resolves
single-bit masks to the `SPELL_SCHOOL<n>_CAP` global
strings (`SPELL_SCHOOL0_CAP` = "Physical", `SPELL_SCHOOL2_CAP` =
"Fire", etc.).

```lua
C_Spell.GetSchoolString(4)    -- "Fire"
C_Spell.GetSchoolString(32)   -- "Shadow"
```

Spells here are single-school — there are no multi-school combos
("Frostfire", "Shadowflame", "Spellstorm", etc.). Any multi-bit mask
returns `"Unknown"`, the documented fallback for unnamed combinations.

> Lua 5.0 doesn't support hex literals (`0x04` is a syntax error);
> pass mask values as decimals, or via `tonumber("0x04", 16)` if you
> want to keep hex notation in source.

| Decimal | Hex | School |
|--------:|-----|--------|
| `1` | `0x01` | Physical |
| `2` | `0x02` | Holy |
| `4` | `0x04` | Fire |
| `8` | `0x08` | Nature |
| `16` | `0x10` | Frost |
| `32` | `0x20` | Shadow |
| `64` | `0x40` | Arcane |

## `GetSpellInfo(spellID)` / `GetSpellInfo(slot, bookType)`

Returns nine values, **plus a 10th value: `spellID`**, for **any** spell
ID — including spells the player has not learned.

Returns `name, rank, icon, cost, isFunnel, powerType, castTime,
minRange, maxRange, spellID`. Returns `nil` if the spell ID is out of
range.

- `cost` is the cost you pay, with your talents and gear. Rage is in
  whole points (Heroic Strike reports `15`).
- `isFunnel` is `true` when the spell costs power every second, such as
  Health Funnel or Drain Soul. Then `cost` is the cost per second.
- `castTime` is your cast time in milliseconds, with your talents and
  cast speed. It is `0` for an instant or passive spell.
- `minRange` and `maxRange` are your range in yards, with your talents.
  Both are `0` for a melee spell.

For a `"pet"` book slot, `cost`, `castTime` and the ranges are your pet's
values.

Four input forms are accepted:

- **`GetSpellInfo(spellID)`** — direct DBC lookup by ID.
- **`GetSpellInfo(slot, bookType)`** — same shape as the stock
  `GetSpellName(slot, bookType)`. `slot` is 1-based, `bookType` is
  `"spell"` (player) or `"pet"`. The function gives the values of the
  spell in that slot. Returns
  `nil` for empty / out-of-range slots.
- **`GetSpellInfo("name")`** — looks the name up in the player's, then
  the pet's, spellbook and returns the highest rank you know. The match
  is the one `CastSpellByName` makes, and it is not case-sensitive. The
  name must be a spell you have. A name
  you do not know returns `nil` (it does not
  raise an error). It is not a database-wide search — a name shared by
  many ranks or by NPC spells has no single answer, so only your own
  spellbook is used.
- **`GetSpellInfo("name(Rank N)")`** — a rank in parentheses pins that
  exact rank instead of the highest, the same `SpellName(Rank N)` form
  `CastSpellByName` accepts. Put no space before the parenthesis:
  `"Mind Blast (Rank 8)"` does not match. A rank you do not know returns
  `nil`.
- **`GetSpellInfo("|Hspell:ID|h[Name]|h")`** — a spell hyperlink. The
  `spellID` inside the link is used directly, so this works for any
  spell, learned or not.

```lua
local name, rank, icon, _, _, _, _, _, _, spellID = GetSpellInfo(133)
-- name="Fireball", rank="Rank 1", icon="Spell\\Fire\\...", spellID=133

-- spellbook overload
local _, _, _, _, _, _, _, _, _, id = GetSpellInfo(1, "spell")
-- id is the spellID at player spellbook slot 1

-- by name (highest rank you know), a specific rank, and a link
local name = GetSpellInfo("Fireball")
local _, rank = GetSpellInfo("Mind Blast(Rank 8)")  -- rank="Rank 8"
local _, _, _, _, _, _, _, _, _, id = GetSpellInfo(GetSpellLink(133))
```

The same name and link forms work for `GetSpellLink`, `IsPassiveSpell`,
`IsHarmfulSpell`, and `IsHelpfulSpell`, which share this resolver.

> **Note on the 10th return.** We kept the existing 9
> returns (so addons that worked against the previous signature still
> work) and just appended `spellID` at position 10.

## `C_Spell.GetSpellInfo(spellID [, buf])`

Table-style accessor for the same data. Returns a Lua table of
the spell's metadata, or `nil` if the spell ID is out of range.

Table fields:

| Field        | Type    | Notes |
|--------------|---------|-------|
| `name`       | string  | Localized name |
| `iconID`     | string  | Icon **path** (e.g. `"Interface\\Icons\\Spell_Fire_FlameBolt"`). See note below. For Attack and Auto Shot, the weapon icon. For a recipe with the placeholder icon, the icon of the item it makes. See [`C_Spell.GetSpellTexture`](#c_spellgetspelltexturespellid). |
| `originalIconID` | string | The spell's own icon **path**. |
| `castTime`   | number  | Your cast time in milliseconds, with talents and cast speed; 0 for an instant or passive spell |
| `minRange`   | number  | Your minimum range in yards, with talents; 0 for a melee spell |
| `maxRange`   | number  | Your maximum range in yards, with talents; 0 for a melee spell |
| `spellID`    | number  | Echo of the input |
| `rank`       | string  | Localized rank (e.g. `"Rank 1"`) — an extra field |
| `cost`       | number  | The cost you pay, with talents and gear; rage in whole points; per second when `isFunnel` — an extra field |
| `isFunnel`   | boolean | True when the spell costs power every second — an extra field |
| `powerType`  | number  | 0=mana, 1=rage, 2=focus, 3=energy, 4=happiness — an extra field |

If you give `buf` (ClassicAPI extension), the function writes the info into
`buf` and returns `buf`. It makes no new table. Use this form in code that
runs for each button on each update. A new table for each call makes the
garbage collector run more often. On this client, each collection stops the
game for a moment. The next call with the same `buf` writes over it.

```lua
local info = C_Spell.GetSpellInfo(133)
-- info.name = "Fireball"
-- info.iconID = "Interface\\Icons\\Spell_Fire_FlameBolt"
-- info.castTime = 1500
-- info.spellID = 133
-- info.rank = "Rank 1"
-- ... etc.
```

> **`iconID` is a path string.** This value can be a `fileID:number`
> elsewhere. There is no fileID system here — assets are referenced by
> path strings. We surface the icon path so it's directly usable with
> `texture:SetTexture(info.iconID)`. If you're backporting code that
> expects a number, this is the field to adjust.

> **Extra fields.** The four fields beyond the base spec
> (`rank`/`cost`/`isFunnel`/`powerType`) are present because they're in
> `Spell.dbc`. Including them costs nothing.

## `C_Spell.GetSpellName(spellID)`

Returns the localized name of `spellID`, or `nil` if the spell ID is out
of range or has no name in the current locale. Convenience accessor for
the `name` field of [`C_Spell.GetSpellInfo`](#c_spellgetspellinfospellid--buf)
when that's all you need — single field read, no DBC indirection beyond
the locale lookup.

```lua
local name = C_Spell.GetSpellName(133)  -- "Fireball"
```

## `C_Spell.GetSpellTexture(spellID)`

Returns `iconID, originalIconID`: the icon path the game shows for
`spellID`, then the spell's own icon path. Returns `nil` if the spell ID is
out of range or the icon record is empty.

The two values are different only for these spells:

- Attack shows the icon of the main-hand weapon. In a shapeshift form, it
  shows the icon of the form. Disarmed or without a weapon, it shows
  `Interface\Buttons\Spell-Reset`.
- Auto Shot and the wand's Shoot show the icon of the ranged weapon, if one
  is equipped.
- Many recipes have the placeholder icon `Interface\Icons\Temp`. A spell
  with that icon that makes an item shows the icon of the item. If the item
  is not in the item cache yet, the first call returns the placeholder icon
  and requests the item. Later calls return the icon of the item.

`GetSpellInfo` and `C_Spell.GetSpellInfo` (`iconID`, `originalIconID`)
follow the same rule.

> **Path string, not fileID.** This value can be a `fileID:number`
> elsewhere. There is no fileID system here — see the same
> note on [`C_Spell.GetSpellInfo`](#c_spellgetspellinfospellid--buf)'s
> `iconID` field. Pass directly to `texture:SetTexture(...)`.

```lua
local path = C_Spell.GetSpellTexture(133)
-- path = "Interface\\Icons\\Spell_Fire_FlameBolt"
```

## `GetSpellLink(spellID)` / `GetSpellLink(slot, bookType)`

Returns the chat-style spell hyperlink and the spellID:

```
link, spellID = GetSpellLink(spellID)
              = GetSpellLink(slot, bookType)
```

Format is `|cff71d5ff|Hspell:ID:0|h[Name]|h|r` — the standard
spell-link wrapper. The trailing `:0` after the spellID matches the
extended hyperlink shape. The game ignores it when it reads a link.
Addon patterns such as `|Hspell:(%d+):` match it correctly.

Two input forms, mirroring [`GetSpellInfo`](#getspellinfospellid--getspellinfoslot-booktype):

- `GetSpellLink(spellID)` — direct DBC lookup.
- `GetSpellLink(slot, bookType)` — resolves the spellbook slot to a
  spellID first. Useful when iterating the player's known spells:
  caller gets back both the link AND the underlying ID without a
  separate lookup.

Returns `nil` if the spellID/slot doesn't resolve to a real spell.

```lua
local link = GetSpellLink(133)
DEFAULT_CHAT_FRAME:AddMessage("Cast " .. link .. "!")

-- Walking the spellbook to print every learned spell:
for slot = 1, 1000 do
    local link, id = GetSpellLink(slot, "spell")
    if not link then break end
    -- ...
end
```

## `C_Spell.GetSpellLink(spellID)`

Table-namespace variant. Same link string as
[`GetSpellLink(spellID)`](#getspelllinkspellid--getspelllinkslot-booktype),
but returns only the link — no spellID echo since the caller already
had it on hand to make the call.

```lua
local link = C_Spell.GetSpellLink(133)  -- "|cff71d5ff|Hspell:133:0|h[Fireball]|h|r"
```

## `C_Spell.GetSpellDescription(spellID)`

Returns the formatted spell description for any `spellID` — including
spells the player has not learned. `$s1`/`$s2`/`$o1`/`$d`-style
placeholders are resolved to base-rank values; ranges and durations
appear as actual numbers (e.g. `"14 to 22 Fire damage"`, not
`"$s1 to $s2 Fire damage"`). Returns `nil` if the spell ID is out of
range or has no description in the current locale.

The text is the same as the in-game tooltip shows. The function has no
UI side effects, and it does not use a scan tooltip.

```lua
local desc = C_Spell.GetSpellDescription(133)  -- Fireball Rank 1
-- "Hurls a fiery ball that causes 14 to 22 Fire damage and an additional
--  2 Fire damage over 4 sec."
```

> **No caster scaling.** Values reflect the spell's base rank — caster
> level / spell power / talents are not applied, the same as calling it
> outside a unit context. If you need the
> "currently displayed" tooltip text with caster scaling, use
> `GameTooltip:SetSpellByID` and read line strings from there.

## `C_Spell.GetSpellDescriptionForItemLocation(spellIdentifier, itemLocation)`

Returns the description of a spell as the tooltip of an item shows it.
`itemLocation` is an `ItemLocation` object or table. An item tooltip shows
the same spell text as `C_Spell.GetSpellDescription`. Thus the result is
equal to `C_Spell.GetSpellDescription(spellIdentifier)`. If `itemLocation`
is not a table or a string, the function raises an error.

```lua
local loc = ItemLocation:CreateFromEquipmentSlot(13)
local desc = C_Spell.GetSpellDescriptionForItemLocation(spellID, loc)
```

## `C_Spell.GetSpellMechanicByID(spellID)`

Returns the spell's mechanic as `(mechanicID, name)` — the standard WoW
`SpellMechanic` ID and its English name. Works for **any** `spellID`, not
just spells the player has learned.

Returns:
- nothing (`nil`) if the spell ID is invalid / out of range
- `(0, nil)` for a known spell that carries no mechanic
- `(mechanicID, name)` otherwise

The `name` is always the **enUS** string (locale-independent), because the
mechanic name is a stable token consumers string-match against
(`"rooted"`, `"stunned"`, `"polymorphed"`, …) — returning a localized
value would break that matching across clients. It is `nil` only when the
mechanic has no `SpellMechanic.dbc` record or no English name; the numeric
ID is still returned in that case.

```lua
C_Spell.GetSpellMechanicByID(118)  -- Polymorph        → 17, "polymorphed"
C_Spell.GetSpellMechanicByID(339)  -- Entangling Roots  → 7,  "rooted"
C_Spell.GetSpellMechanicByID(133)  -- Fireball          → 0,  nil
```

The call is synchronous. Unlike item data, it does not wait for the
server. It replaces hand-maintained `spellID → mechanic` lookup tables
in addons — e.g. crowd-control macro conditionals (`[cc:stun]`,
`[cc:fear]`) that need to know which mechanic a debuff applies.

The complete `SpellMechanic.dbc` set — all 27 rows (the `name`
column is exactly what this function returns):

| ID | name | ID | name | ID | name |
|----|------|----|------|----|------|
| 1 | `charmed` | 10 | `asleep` | 19 | `shielded` |
| 2 | `disoriented` | 11 | `ensnared` | 20 | `shackled` |
| 3 | `disarmed` | 12 | `stunned` | 21 | `mounted` |
| 4 | `distracted` | 13 | `frozen` | 22 | `seduced` |
| 5 | `fleeing` | 14 | `incapacitated` | 23 | `turned` |
| 6 | `clumsy` | 15 | `bleeding` | 24 | `horrified` |
| 7 | `rooted` | 16 | `healing` | 25 | `invulnerable` |
| 8 | `pacified` | 17 | `polymorphed` | 26 | `interrupted` |
| 9 | `silenced` | 18 | `banished` | 27 | `dazed` |

> **No mechanic `30`.** The table tops out at `27`. Sap and Gouge report
> `14` (incapacitated) — the `30` ("sapped") value used by some
> addon tables has no row here.

## `C_Spell.GetSpellEffectInfo(spellID)`

Returns one table per spell effect, holding that effect's raw
`Spell.dbc` fields, as a 1-based array of three. `nil` for an invalid or
out-of-range spell ID.

```
effects = C_Spell.GetSpellEffectInfo(spellID)
```

Each entry holds:

| Field | Meaning |
|-------|---------|
| `effect` | The `SPELL_EFFECT_*` code. `0` when the slot is unused. |
| `auraName` | Which aura the effect applies. `0` when it applies none. |
| `basePoints` | The effect's stored magnitude. |
| `baseDice` | Added to `basePoints` for the fixed magnitude. |
| `dieSides` | Size of the magnitude's random range. |
| `pointsPerLevel` | Magnitude gained per level. Fractional. |
| `dicePerLevel` | Random range gained per level. Fractional. |
| `miscValue` | The effect's parameter, such as which stat a stat-modifying aura applies to. |

All three entries are always present. An unused effect slot has every
field `0`.

```lua
local fx = C_Spell.GetSpellEffectInfo(1243)  -- Power Word: Fortitude
-- fx[1].auraName == 29, fx[1].basePoints == 2, fx[1].baseDice == 1
-- so the effect grants 3 -- the +3 Stamina the tooltip shows
```

**Working out an effect's magnitude.** For most auras `dieSides` is `1`
or `0` and `pointsPerLevel` is `0`, and then the magnitude is simply
`basePoints + baseDice`. The general form also scales with the caster's
level, which needs the spell's level fields from
[`GetSpellLevelInfo`](#c_spellgetspelllevelinfospellid):

```lua
local spellLevel, _, maxLevel = C_Spell.GetSpellLevelInfo(spellID)
local cap = maxLevel > 0 and maxLevel or UnitLevel("player")
local level = math.max(spellLevel, math.min(UnitLevel("player"), cap)) - spellLevel

local points = fx.basePoints + level * fx.pointsPerLevel
local random = fx.dieSides + level * fx.dicePerLevel
local value = points + fx.baseDice   -- only valid while random <= 1
```

> **A `dieSides` above `1` means the magnitude is rolled.** The value is
> picked when the spell is cast and is not available here, so treat such
> an effect as having no single magnitude rather than reporting the low
> end of its range.

The fields are the stored ones, so a magnitude worked out from them also
leaves out what the caster brings to a cast: combo points, talent and
gear modifiers, and the extra level scaling some spells are flagged for.
Expect it to match a tooltip for a plain aura and to fall short for a
damage or healing figure.

It covers every spell the client knows, not just the player's
spellbook, with no caching or waiting on the server.

## `C_Spell.GetSpellEffectMechanics(spellID)`

Returns the spell's three per-effect `SpellMechanic` ids as a 1-based
array table, or `nil` for an invalid /
out-of-range spell ID. Each entry uses the same numbering as
[`GetSpellMechanicByID`](#c_spellgetspellmechanicbyidspellid) (`0` = that
effect carries no mechanic).

```lua
C_Spell.GetSpellEffectMechanics(1822)  -- Rake  → { 0, 15, 0 }
C_Spell.GetSpellEffectMechanics(703)   -- Garrote → { 0, 0, 0 }
C_Spell.GetSpellEffectMechanics(133)   -- Fireball → { 0, 0, 0 }
```

Complements [`GetSpellMechanicByID`](#c_spellgetspellmechanicbyidspellid),
which returns only the **spell-level** mechanic. A spell's
mechanic is frequently stored on an **effect** instead — periodic
damage such as bleeds is the common case. Garrote/Rupture/Rend/Rip tag
`bleeding` (15) at the spell level, but **Rake** has spell-level `0` and
`15` on its second effect, so effect-mechanic-aware callers (e.g. bleed
classification for immunity tracking) need this array:

```lua
local function IsBleed(spellID)
    if C_Spell.GetSpellMechanicByID(spellID) == 15 then return true end
    local em = C_Spell.GetSpellEffectMechanics(spellID)
    if em then for i = 1, 3 do if em[i] == 15 then return true end end end
    return false
end
```

It covers every spell the client knows — not just the player's spellbook — with no
caching or network round-trip.

## `C_Spell.GetSpellDispelType(spellID)`

Returns the spell's dispel type from `Spell.dbc`: `1` = Magic,
`2` = Curse, `3` = Disease, `4` = Poison. Returns `0` for a spell
that nothing can dispel, and for an unknown spell.

```lua
C_Spell.GetSpellDispelType(118)   -- Polymorph → 1 (Magic)
C_Spell.GetSpellDispelType(980)   -- Curse of Agony → 2 (Curse)
C_Spell.GetSpellDispelType(133)   -- Fireball → 0 (none)
```

Use the number to show what removes an effect, or to filter auras by
dispel type. The values match the `DISPEL_*` set the server uses.

## `C_Spell.GetSpellRadius(spellID)` / `GetSpellRadius(slot, bookType)`

Returns `(baseRadius, modifiedRadius)` — the spell's AOE radius in yards,
or `nil` for a non-AOE spell (no effect carries a radius). Works for any
spell, not just ones the player has learned.

- **`baseRadius`** — the unmodified radius; caster-independent,
  what an AOE tracker watching other units wants.
- **`modifiedRadius`** — `baseRadius` with the **local player's** talent /
  item modifiers applied (e.g. a Mage's Arctic Reach). Equal to
  `baseRadius` when the player has no matching modifier.

```lua
C_Spell.GetSpellRadius(122)    -- Frost Nova → 10, 10  (no Arctic Reach)
C_Spell.GetSpellRadius(122)    -- Frost Nova → 10, 12  (with Arctic Reach r2)
C_Spell.GetSpellRadius(133)    -- Fireball   → nil      (single-target)
GetSpellRadius(10, "spell")    -- 10th player-book slot, by spellbook position
```

Two signatures matching the dual-signature shape used elsewhere in this
backport (`GetSpellInfo`, `SpellHasRange`, …): the namespaced form takes
a spell *identifier* (numeric ID or name); the bare global takes
the `(slot, bookType)` spellbook position, where `bookType`
follows the `GetSpellName` convention — `"pet"` → pet book, `"spell"`
(or any non-pet / omitted value) → player book.

Each effect of a spell can have its own radius. `baseRadius` is the
**largest** base radius of the three effects.

> **No caster-level scaling.** Some radii also increase with the level
> of the caster. This function reports the base value without that
> increase. Talent/item modifiers (the `modifiedRadius` return) **are**
> applied, but only the **local player's**. The client has no data on
> the talents of other casters. The call is synchronous with no caching.

## `C_Spell.GetSpellPowerCost(spellIdentifier)`

Returns an array of `SpellPowerCostInfo` tables, or `nil` if the spell
isn't found or has no resource cost. Spells have exactly one
power cost, so the array holds at most one entry.

```lua
C_Spell.GetSpellPowerCost(10187)   -- Blizzard, Mage with 3/3 Frost Channeling
-- { [1] = { type = 0, name = "MANA", cost = 1190, minCost = 1190,
--           costPercent = 0, costPerSec = 0, requiredAuraID = 0,
--           hasRequiredAura = false } }
-- base cost 1400, 15% reduction applied -> 1190
```

| Field | Meaning |
|-------|---------|
| `type` | `Enum.PowerType` — `0` mana, `1` rage, `2` focus, `3` energy, `27` happiness (the spell's power) |
| `name` | power token (`"MANA"`, `"RAGE"`, …) |
| `cost` | **effective** cost for the local player |
| `minCost` | `== cost` (no optional-cost component) |
| `costPercent` | the spell's `%`-of-base-resource cost, or `0` for a flat cost |
| `costPerSec` | `0` (no per-second channel cost in these terms) |
| `requiredAuraID` | `0` (no form/aura-conditional costs) |
| `hasRequiredAura` | `false` |

`cost` is the amount that a cast of the spell takes from the player. It
includes level scaling, the percent-of-resource cost, and the cost
modifiers of the player, such as talents like Frost Channeling.

> **Effective cost.** This returns the player-modified cost, the same
> value as the `cost` field of
> [`C_Spell.GetSpellInfo`](#c_spellgetspellinfospellid--buf).

## `C_Spell.GetSpellReagents(spellID)`

Returns the spell's reagent list as an array of
`{ itemID = N, count = M }` tables, one entry per non-empty reagent
slot. Returns an empty array `{}` for spells that consume no
reagents, or `nil` for invalid spell IDs.

```lua
local list = C_Spell.GetSpellReagents(23028)  -- Arcane Brilliance
-- list = { { itemID = 17020, count = 1 } }   -- 1× Arcane Powder

-- Crafting recipe:
local list = C_Spell.GetSpellReagents(2538)
-- Cooking-style: { { itemID = ..., count = ... }, ... }
```

The list stops at the first empty reagent slot, as the game's own
spell tooltip does.

## `C_Spell.GetSpellCastCount(spellIdentifier)`

Returns how many times the player can cast the spell with the reagents
they carry. Returns `0` for a spell without reagents, and for an unknown
spell.

```lua
C_Spell.GetSpellCastCount(23028)  -- Arcane Brilliance: your Arcane Powder count
C_Spell.GetSpellCastCount(133)    -- Fireball: 0 (no reagents)
```

The count is the smallest `floor(carried / required)` over the spell's
reagents. "Carried" means equipped items and bags 0 to 4. Reagents in the
bank do not count, because a cast cannot use them.

`spellIdentifier` accepts a spellID, a spell name, or a spell link, like
[`C_Spell.GetSpellCooldown`](#c_spellgetspellcooldownspellidentifier--buf).

## `C_Spell.GetSpellDisplayCount(spellIdentifier [, maxDisplayCount, replacementString])`

Returns the count text for a spell button, as a string. The count is
the number of casts that your reagents allow, as in
[`C_Spell.GetSpellCastCount`](#c_spellgetspellcastcountspellidentifier).

```lua
C_Spell.GetSpellDisplayCount(23028)          -- "12" with 12 Arcane Powder
C_Spell.GetSpellDisplayCount(23028, 9, "9+") -- "9+"
C_Spell.GetSpellDisplayCount(133)            -- "" (Fireball has no reagents)
```

- `maxDisplayCount` is the largest count to show. It is 9999 by default.
- `replacementString` is the text for a larger count. It is `"*"` by default.

A spell that has reagents, but that you cannot cast, gives `"0"`.

## `C_Spell.GetSpellSubtext(spellIdentifier)`

Returns the localized "Rank N" / "Passive" / "Racial Passive" /
similar string that appears below the spell's name in the
spellbook.

Accepts the full `SpellIdentifier` shape — `spellID`, name, name
with rank (`"Fireball(Rank 3)"`), or `|Hspell:N|h` hyperlink. Returns
`nil` for unrecognized input or spells with no rank text.

```lua
C_Spell.GetSpellSubtext(133)        -- "Rank 1"   (lowest-rank Fireball)
C_Spell.GetSpellSubtext(25306)      -- "Rank 12"  (max-rank Fireball)
C_Spell.GetSpellSubtext("Frost Armor")  -- "Rank 1"
```

## `IsPassiveSpell(spellID)` / `IsPassiveSpell(slot, bookType)`

Returns `true` if the spell is passive (no cast bar — applies its effect
as soon as it's learned/equipped), `false` otherwise. Returns `nil` for
invalid spell IDs / out-of-range slots.

Aura libraries and talent code use it to decide whether a spell needs
cast-bar tracking.

```lua
IsPassiveSpell(6603)   -- true  (Auto Attack)
IsPassiveSpell(133)    -- false (Fireball)

-- spellbook overload mirrors GetSpellInfo's
IsPassiveSpell(1, "spell")   -- true/false depending on slot 1
```

## `C_Spell.IsSpellPassive(spellID)`

Table-namespace form of [`IsPassiveSpell`](#ispassivespellspellid--ispassivespellslot-booktype).
Same return semantics; doesn't accept the legacy
`(slot, bookType)` shape.

```lua
C_Spell.IsSpellPassive(6603)   -- true (Auto Attack)
```

## `IsPlayerSpell(spellID)`

Returns `true` if the player currently knows the given spellID, `false`
otherwise. Covers every spell that the server teaches the player:

- Trained class abilities (the obvious case)
- Racial abilities
- Talent passives the player has invested in
- **Profession recipes** — including ones from vendors / discovered
  via tradeskill — without needing to have the trade skill window open
- Anything else the game considers "known"

```lua
IsPlayerSpell(133)     -- true if you have Fireball
IsPlayerSpell(2963)    -- true for a tailor who knows Bolt of Linen
                       --   (works without opening the Tailoring window)
```

> **Only the current rank counts.** For ranked spells (passives,
> trained ranks), only the spellID of the **player's current rank**
> returns `true` — lower-rank IDs return `false` even though the player
> conceptually "has" them: a player with 5/5 Unbreakable Will sees
> `IsPlayerSpell(14791)` (rank 5) as true but rank 4 / rank 3 / etc. as
> false.
>
> This is by design. When you train a new rank, the game marks only
> the new rank's spellID as known. To check "do I have at least rank N",
> use the rank-N spellID specifically.

The lookup is fast. It does not need the profession window.

## `CanDualWield()`

Returns `true` if the player can equip a weapon in the off hand.

```lua
if CanDualWield() then ... end
```

The value is `true` after the player learns Dual Wield. It is `false`
again if the player unlearns it.

## `IsSpellKnown(spellID, [isPet])`

Returns `true` if the given spellID is currently in the player's (or
pet's) spellbook arrays — the same source the in-game spellbook UI
displays. **Strict semantics**: only counts spells that have a
spellbook button. `isPet` defaults to `false`.

```lua
IsSpellKnown(2050)         -- true if Lesser Heal is trained
IsSpellKnown(2649, true)   -- true if your hunter pet has Growl
IsSpellKnown(133)          -- false on a Priest (Fireball is a Mage spell)
```

> **Not the same as `IsPlayerSpell`.** These two are deliberately split:
> `IsSpellKnown` is the strict "in the spellbook UI" check,
> `IsPlayerSpell` is the broad "any kind of known" query. The split
> matters because:
>
> | Spell type | `IsPlayerSpell` | `IsSpellKnown` |
> |---|---|---|
> | Trained class ability (Fireball) | `true` | `true` |
> | Active talent grant (Mortal Strike) | `true` | `true` |
> | Passive talent (Wand Spec, Imp Fireball) | `true` | **`false`** |
> | Profession recipe (Bolt of Linen) | `true` | **`false`** |
>
> Use `IsPlayerSpell` for "do I have access to this effect at all";
> use `IsSpellKnown` for "is this in my spellbook so I can put it on
> an action bar".

## `GetSpellBonusDamage(school)`

Returns the local player's flat spell-damage bonus (spell power) for a
given magic school, as a number. `school` is **1-based**: `1` Physical,
`2` Holy, `3` Fire, `4` Nature, `5` Frost, `6` Shadow, `7` Arcane. Raises
a usage error for a missing / out-of-range school; returns `0` before
you're in the world.

```lua
GetSpellBonusDamage(3)   -- your +Fire spell damage
GetSpellBonusDamage(6)   -- your +Shadow spell damage
```

## `GetSpellBonusHealing()`

Returns the local player's flat healing bonus, as a number.

```lua
GetSpellBonusHealing()   -- your +Healing
```

> **Damage is an exact field read; healing is derived.**
>
> `GetSpellBonusDamage` returns the value that the client calculates
> itself, with gear, enchants, buffs, talents, and set bonuses included.
> Thus the value is exact and complete. It is the same value that
> nampower's `GetSpellPower` returns.
>
> The client keeps no healing-bonus value. Thus `GetSpellBonusHealing`
> **derives** the value in two parts:
>
> 1. Flat healing: the sum of the healing-bonus effects on gear, item
>    enchants (permanent + weapon oils), random suffixes, and active buffs.
> 2. Spirit conversion: the Spirit-to-healing percent (aura 175) of your
>    passive talents (Priest *Spiritual Guidance*) and active buffs, times
>    your total Spirit / 100. This part works for each talent or buff with
>    aura 175, including Turtle customs, and is exact — e.g. Spiritual
>    Guidance 5/5 with 182 Spirit adds `int(182 × 25 / 100) = 45`.
>
> Set bonuses count: a bonus whose piece count your equipped gear meets
> (for example Lawbringer's 3-piece +31 Healing) is included.
>
> Limits: the calculation counts only the learned rank of a talent. It
> ignores the profession-skill requirement of a set bonus.

## `GetCritChance()` / `GetRangedCritChance()`

`GetCritChance` returns your chance to get a critical strike with melee
attacks. `GetRangedCritChance` returns the same chance for ranged attacks.
Each value is a percent, for example `21.2`. Each function returns `0`
before you are in the world.

The value includes gear, buffs, talents and forms. It changes when you
change form, for example when a druid goes into Cat Form.

```lua
GetCritChance()         -- melee crit, for example 21.2
GetRangedCritChance()   -- ranged crit, for example 9.2
```

## `IsUsableSpell(spell)` / `IsUsableSpell(slot, bookType)`

Returns `(usable, noMana)` for a spell. The result is the same verdict
that `IsUsableAction` gives for an action slot that holds this spell,
read live. Returns `(1, nil)` when you can cast the spell now,
`(nil, 1)` when only power stops you, and `(nil, nil)` for any other
block. The `1`/`nil` pairs match `IsUsableAction`.

Two argument shapes:

- **`IsUsableSpell(spellID)`** — a spellID. A spell that you do not
  know returns `(nil, nil)`. A pet spell given by ID (Growl, Cower) is
  tested for the pet.
- **`IsUsableSpell(slot, bookType)`** — a spellbook slot. `bookType`
  is `"spell"` for the player book or `"pet"` for the pet book.

```lua
IsUsableSpell(133)           -- Fireball: 1, nil with mana; nil, 1 without
IsUsableSpell(1, "spell")    -- player spellbook slot 1
IsUsableSpell(1, "pet")      -- pet spellbook slot 1
```

> **What the result includes.** Every condition that greys an action
> button:
>
> - The player is alive, unless the spell is castable while dead.
> - The player has control. When control is lost (fear, charm), only
>   spells that work in that state pass.
> - The required stance or form. Whirlwind in Battle Stance is not
>   usable.
> - Reagents and totems in the bags.
> - An equipped weapon of the required type, and ammo for ranged
>   spells.
> - Combo points for finishers.
> - Stealth-only and out-of-combat-only spells.
> - Aura states on the player and on the current target.
> - A toggle spell that is already active (Stealth while stealthed) is
>   not usable.
> - Power. The cost of the spell, with your talents applied, against
>   your current power. This is the only test that sets `noMana`.
>
> **What the result does not include.** Cooldown, silence, and school
> lockouts. An action button greys for usability and swipes for
> cooldown as two separate states. This function keeps that split.
> Read cooldown with
> [`C_Spell.GetSpellCooldown`](#c_spellgetspellcooldownspellidentifier--buf)
> and lockouts with
> [`C_LossOfControl.GetActiveLossOfControlData`](LossOfControl.md#c_lossofcontrolgetactivelossofcontroldataindex--c_lossofcontrolgetactivelossofcontroldatabyunitunittoken-index).
>
> For a pet spell, the test is the current power of the pet against
> the spell cost, after the pet can act (not stunned, feared, or
> confused).

## `C_Spell.IsSpellUsable(spellID)`

Table-namespace form. Same result as
[`IsUsableSpell(spellID)`](#isusablespellspell--isusablespellslot-booktype),
but returns booleans (`isUsable`, `insufficientPower`) per the
`C_Spell.*` convention. Accepts a spellID, a spell link, or a spell
name.

```lua
local usable, noMana = C_Spell.IsSpellUsable(133)
-- usable=true, noMana=false  → cast it
-- usable=false, noMana=true  → drink up
-- usable=false, noMana=false → unknown spell, wrong stance, dead, or another block
```

## `C_Spell.IsSpellReactiveReady(spell)`

A ClassicAPI extension. Returns `isReady, comboTargetGUID`. `isReady`
is `true` when the proc condition of a reactive spell is met now.
Accepts a spellID, a spell link, or a spell name.

The result tests only the requirements that the spell record gives:

- Combo points. Overpower needs the hidden combo point that a dodge
  gives. The combo target is not compared with your target.
- An aura state on you. Revenge and Riposte need the state that a
  dodge, a parry, or a block gives.
- An aura state on your target. Execute and Hammer of Wrath need a
  target below 20% health. The target must also be a valid target for
  the spell: hostile for a harmful spell, friendly for a helpful spell.

Stance, form, power, reagents, and cooldown are not part of the result.
Thus a warrior in Defensive Stance can see that Overpower is ready
before the change to Battle Stance. A spell with none of these
requirements returns `true`. An unknown spell returns `false`.

`comboTargetGUID` is the GUID of the unit that holds the combo points,
in the `UnitGUID` format. It is set when the spell needs combo points
and the count is more than 0. Otherwise it is `nil`. The points stay on
the unit that gave them. If you dodge on mob A and then target mob B,
`isReady` is `true`, but Overpower on mob B fails. Compare
`comboTargetGUID` with `UnitGUID("target")` to find this case.

`SPELL_UPDATE_USABLE` fires when an input of the result changes: your
combo points, the aura state of you or your target, or your target.
Read the result again in a handler for that event.

```lua
local ready, comboTarget = C_Spell.IsSpellReactiveReady("Overpower")
if ready and (comboTarget == nil or comboTarget == UnitGUID("target")) then
    -- the dodge window is open on this target, in any stance
end
```

## `C_Spell.GetSpellCooldown(spellIdentifier [, buf])`

Returns a `SpellCooldownInfo` table for the given spell, or `nil` if
the identifier doesn't resolve to a `Spell.dbc` row. Table-shape
variant of the stock `GetSpellCooldown(slot, bookType)` —
accepts a spellID directly without forcing the caller to resolve a
spellbook slot first.

```lua
local info = C_Spell.GetSpellCooldown(1953)   -- Blink
-- on cooldown:   { startTime=728565.79, duration=15,  isEnabled=true, modRate=1, isOnGCD=false, timeUntilEndOfStartRecovery=12.4 }
-- on the GCD:    { startTime=728580.12, duration=1.5, isEnabled=true, modRate=1, isOnGCD=true, activeCategory=133, timeUntilEndOfStartRecovery=1.1 }
-- off cooldown:  { startTime=0,         duration=0,   isEnabled=true, modRate=1, isOnGCD=false }
```

| Field | Type | Notes |
|-------|------|-------|
| `startTime` | number | Engine tick count (seconds) when the cooldown began. Same epoch as `GetTime()`, so `info.startTime + info.duration` is the absolute time the cooldown ends. `0` when no cooldown active. |
| `duration` | number | Cooldown length in seconds; `0` when no cooldown active. |
| `isEnabled` | boolean | `false` when the cooldown is "on hold" (e.g. some channeled abilities). `true` for normal cooldowns. |
| `modRate` | number | Always `1.0` — there is no haste-on-cooldown mechanic. |
| `isOnGCD` | boolean | `true` when `startTime` and `duration` are the global cooldown. `false` when they are the spell's own cooldown, or when no cooldown is active. |
| `activeCategory` | number | The spell category that the cooldown comes from: a cooldown that a group of spells shares, or the global cooldown. `nil` when it is the spell's own cooldown, or when no cooldown is active. |
| `timeUntilEndOfStartRecovery` | number | The seconds until the cooldown in `startTime` and `duration` ends. `nil` when no cooldown is active. |

If you give `buf` (ClassicAPI extension), the function writes the cooldown into
`buf` and returns `buf`. It makes no new table. Use this form in code that
runs for each button on each update. A new table for each call makes the
garbage collector run more often. On this client, each collection stops the
game for a moment. The next call with the same `buf` writes over it.

A spell in your pet's spellbook, and not in yours, reports your pet's
cooldown.

Returns `nil` if the resolved spellID is `0` or doesn't have a
`Spell.dbc` row.

## `GetSpellBaseCooldown(spellID)`

Returns the base cooldown of a spell in milliseconds. Talents and items
do not change this value. The value is the larger of the spell's own
cooldown and its category cooldown.

```lua
/dump GetSpellBaseCooldown(12051)   -- Evocation: 480000
/dump GetSpellBaseCooldown(133)     -- Fireball: 0
/dump GetSpellBaseCooldown(6603)    -- Attack: nil
```

Returns `0` for a spell that has only the global cooldown. Returns `nil`
if the spell does not exist, or if the spell has no cooldown and no
global cooldown.

## `IsAttackSpell(slot, bookType)`

Returns `true` if the spellbook slot holds the melee Attack spell.
`bookType` is `"spell"` or `"pet"`.

```lua
/dump IsAttackSpell(1, "spell")
/dump IsAttackSpell("Attack")
```

## `IsAutoRepeatSpell(slot, bookType)`

Returns `true` if the spellbook slot holds the spell that repeats now,
such as Auto Shot or Shoot. Pet spells always return `false`.

```lua
/dump IsAutoRepeatSpell("Auto Shot")
```

## `IsConsumableSpell(spellID)` / `IsConsumableSpell(slot, bookType)`

Returns `true` if the spell uses up reagents. A single number is a
spell ID. A number and a `bookType` is a spellbook slot.

```lua
/dump IsConsumableSpell(20484)   -- Rebirth: true
/dump IsConsumableSpell(133)     -- Fireball: false
```

These three functions accept a spell name in place of the slot. The
name can end in a rank, such as `"Fireball(Rank 1)"`. You can also give
the rank as the second argument: `IsAttackSpell("Fireball", "Rank 1")`.
If the name is not in your spellbook, the function returns nothing. A
slot outside 1 to 1024 also returns nothing. A first argument that is
not a number or a string raises an error.

## `C_Spell.IsAutoRepeatSpell(spellIdentifier)` / `C_Spell.IsConsumableSpell(spellIdentifier)`

The same two tests for a spell ID, a spell name or a spell link. The
spell does not have to be in your spellbook.

```lua
C_Spell.IsAutoRepeatSpell(75)       -- true while Auto Shot repeats
C_Spell.IsConsumableSpell(20484)    -- true: Rebirth uses a reagent
```

An unknown spell gives `false`.

## `C_Spell.CancelAutoRepeatSpell()`

Stops your auto repeat spell, such as Auto Shot or Shoot. Returns
`true`, also when no spell repeats.

```lua
if C_Spell.IsAutoRepeatSpell(75) then
    C_Spell.CancelAutoRepeatSpell()
end
```

## `C_Spell.GetSpellLossOfControlCooldown(spellIdentifier)`

Returns `startTime, duration` for the loss-of-control effect that stops
the player from casting this spell right now. Both values are seconds on
the `GetTime()` clock, like
[`C_Spell.GetSpellCooldown`](#c_spellgetspellcooldownspellidentifier--buf).
Both are `0` when nothing blocks the spell. Returns `nil` for an unknown
spell.

```lua
local start, duration = C_Spell.GetSpellLossOfControlCooldown(133)  -- Fireball
if duration > 0 then
    cooldownFrame:SetCooldown(start, duration)  -- the loss-of-control swipe
end
```

Which effects block which spells:

| Effect | Blocks |
|---|---|
| School lockout (Counterspell, Kick, ...) | Spells of the locked school. |
| Stun, fear, confuse, charm, possess | Every spell. |
| Silence | Spells that a silence prevents (most casts). |
| Pacify | Abilities that a pacify prevents (most melee and ranged abilities). |
| Root, disarm | Nothing. |

An effect does not block a spell that makes you immune to that effect.
For example, Polymorph does not block a druid's shapeshift forms.

When several effects block the spell, the function reports the one that ends
last. An effect with no timer is reported as `startTime` = now and
`duration` = `0`. When only the end time of an effect is known, `startTime`
is the current time and `duration` is the remaining time.

## `C_Spell.GetSpellLossOfControlCooldownInfo(spellIdentifier)` / `C_Spell.GetSpellLossOfControlCooldownDuration(spellIdentifier)` / `GetSpellLossOfControlCooldown(spell)`

The same block as
[`C_Spell.GetSpellLossOfControlCooldown`](#c_spellgetspelllossofcontrolcooldownspellidentifier),
in other forms:

- `GetSpellLossOfControlCooldownInfo` returns a table, or `nil` for an unknown
  spell:

  | Field | Type | Notes |
  |---|---|---|
  | `startTime` | number | In `GetTime()` seconds. `0` when nothing blocks the spell. |
  | `duration` | number | In seconds. `0` when nothing blocks the spell. |
  | `modRate` | number | Always `1`. |
  | `isActive` | boolean | `true` while an effect with a timer blocks the spell. |
  | `shouldReplaceNormalCooldown` | boolean | `true` when the effect ends after the spell's own cooldown. A button then shows the loss-of-control swipe instead of the normal one. |

  A second argument `buf` (ClassicAPI extension) is a table that the
  function writes the info into and returns, instead of a new table. Use it
  in code that runs for each button on each update.

- `GetSpellLossOfControlCooldownDuration` returns a duration object (see
  [`C_DurationUtil.CreateDuration`](DurationUtil.md#c_durationutilcreateduration)), or `nil` for an unknown spell. The
  object is zero when `isActive` is `false`.
- The global `GetSpellLossOfControlCooldown` returns `start, duration`. Both
  are `0` when nothing blocks the spell. `spell` is one of:
  - a spell ID;
  - a spellbook slot and its `bookType` (`"spell"` or `"pet"`);
  - a spell name, with an optional rank as a second argument.

  When the arguments name no spell, the function returns nothing. A pet
  spell gives `0, 0`.

## `C_Spell.IsCurrentSpell(spellIdentifier)`

Returns `true` if the spell is currently being cast, queued mid-GCD,
or channeled by the player; `false` otherwise (including for
unresolvable identifiers).

```lua
C_Spell.IsCurrentSpell(11366)              -- true while casting Pyroblast
C_Spell.IsCurrentSpell("Pyroblast")        -- same, via name
C_Spell.IsCurrentSpell(GetSpellLink(7620)) -- true while channeling Fishing
```

Useful for action-bar addons that want to highlight the active /
queued button — action bars gate the "currently casting" glow
on this. The function returns `true` in each of these cases:

- The player is casting the spell (the spell on the cast bar).
- The spell was active when a new cast replaced it mid-GCD. The spell
  becomes current again when the new cast ends. This covers the
  "queued to cast next" half of the documented semantics.
- The player is channeling the spell (Fishing, Drain Soul, Ritual of
  Summoning, etc.).

## `C_Spell.IsActiveSpell(spellIdentifier [, targetUnit])`

Returns `true` while a toggle spell is on. Toggle spells are spells that
you turn on and off, such as stances, forms, auras, aspects, stealth and
mounts.

```lua
C_Spell.IsActiveSpell("Stealth")           -- true while you are stealthed
C_Spell.IsActiveSpell(465, "party1")       -- true while party1 has Devotion Aura (Rank 1)
```

- Without `targetUnit`, the function tests your pet for a spell from the
  pet spellbook. For any other spell it tests you.
- The function compares the exact spell ID. Another rank of the spell
  does not count.
- A spell that is not a toggle gives `false`, also when its buff is on
  the unit. To find any buff, use
  [`C_UnitAuras`](UnitAuras.md).

To turn the spell off, use
[`C_Spell.CancelSpellByID`](#c_spellcancelspellbyidspellid--cancelspellbynamename).

## `C_Spell.IsSelfBuff(spellID)`

Returns `true` if every active effect on the spell targets only the
caster — every effect's implicit target (A and B) must be either
`TARGET_NONE` (0) or `TARGET_SELF` (1).

```lua
C_Spell.IsSelfBuff(1006)   -- Inner Fire        → true
C_Spell.IsSelfBuff(7302)   -- Frost Armor       → true
C_Spell.IsSelfBuff(1459)   -- Arcane Intellect  → false (targets friendly)
C_Spell.IsSelfBuff(133)    -- Fireball          → false (targets enemy)
```

Spells with no active effects (a
degenerate case for normal content) return `false`.

## `C_Spell.SpellHasRange(spellIdentifier)` / `SpellHasRange(slot, bookType)`

Returns `true` if the spell has a non-zero min or max range — i.e.
it's a targeted ability you cast at a unit / location rather than a
self-cast (which has range `0`).

```lua
C_Spell.SpellHasRange(133)    -- Fireball       → true (35yd)
C_Spell.SpellHasRange(1006)   -- Inner Fire     → false (self buff)
SpellHasRange(10, "spell")    -- 10th spellbook slot in player book
```

It tells you whether a spell has a usable range. It uses the same
range that the game uses when it checks distance, so bonuses that
change range also change this answer. Spells that you cast on
yourself return false. We expose both the namespaced form (any
`SpellIdentifier`) and a positional `SpellHasRange(slot, bookType)`
matching the dual-signature shape used elsewhere in this backport
(`GetSpellInfo`, `GetSpellLink`, etc.). The `bookType` argument
follows the same convention as `GetSpellName(slot, bookType)`:
`"spell"` (or any non-pet value) → player book, `"pet"` → pet book.

## `C_Spell.IsSpellInRange(spellIdentifier, targetUnit)`

Returns `true` if the spell is in range of `targetUnit`, `false` if
out of range, and `nil` when the range check doesn't apply — a
rangeless spell (self buff), an unresolvable spell / unit, or a unit
that the spell cannot be cast on.

`spellIdentifier` is a spellID, spell link, or the name of a spell in
the player's spellbook. `targetUnit` is a unit token.

```lua
C_Spell.IsSpellInRange(133, "target")      -- Fireball → true / false
C_Spell.IsSpellInRange("Fireball", "target")
C_Spell.IsSpellInRange(1006, "target")     -- Inner Fire (self) → nil
```

The range check is the same one that `IsActionInRange` uses for the
range color of action buttons. It adds the combat reach of both units
(see [`UnitCombatReach`](Unit.md#unitcombatreachunit)) to the spell's min/max
range and measures the 3D distance between the two centers.
Thus the boundary matches the client exactly, melee and min-range ("too close") spells included.

The target must be one that the spell can be cast on. If it is not,
the result is `nil`. For example, a heal on an enemy, a damage spell on
a friend, a creature-type spell on the wrong creature type, or a
non-resurrect spell on a dead unit all return `nil`. Line of sight is
not part of the check.

Some spells do not measure to `targetUnit`:

- A spell that acts on your pet (for example Mend Pet) measures to your
  pet.
- A resurrect on a released ghost measures to the ghost's corpse.
- A spell from the pet spellbook that you do not know yourself measures
  from your pet, not from you.

Absent tokens (e.g. `"target"` with no target) return `nil`; a
genuinely unrecognized token string raises a Lua error, same contract
as `UnitHealth("garbage")`.

## `C_Spell.IsAutoAttackSpell(spellID)`

Returns `true` if the spell is the melee auto-attack — spell ID
`6603` ("Auto Attack"), used by every class.

```lua
C_Spell.IsAutoAttackSpell(6603)              -- true
C_Spell.IsAutoAttackSpell(133)               -- false
```

See [`C_SpellBook.IsAutoAttackSpellBookItem`](SpellBook.md#c_spellbookisautoattackspellbookitemslot-booktype)
for the spellbook-slot variant.

## `C_Spell.IsRangedAutoAttackSpell(spellID)`

Returns `true` if the spell is one of the two ranged auto-attacks —
spell `75` (Hunter "Auto Shot") or spell `5019` ("Shoot" wand).

```lua
C_Spell.IsRangedAutoAttackSpell(75)          -- true (Auto Shot)
C_Spell.IsRangedAutoAttackSpell(5019)        -- true (Shoot wand)
C_Spell.IsRangedAutoAttackSpell(6603)        -- false (melee)
```

The function tests the auto-repeat flag of the spell. Only Auto Shot
and Shoot carry it. The on-cast ranged abilities — Aimed Shot and
Multi-Shot — are ranged but not auto-repeat, so they return `false`.
The flag also covers any future auto-repeating spell a private server
adds.

See [`C_SpellBook.IsRangedAutoAttackSpellBookItem`](SpellBook.md#c_spellbookisrangedautoattackspellbookitemslot-booktype)
for the spellbook-slot variant.

## `C_Spell.IsNextMeleeSpell(spellID)`

Returns `true` if the spell is an "on next swing" melee ability.
These abilities queue and land on your next weapon swing instead of
an instant cast (Heroic Strike, Cleave, Maul, Raptor Strike).

```lua
C_Spell.IsNextMeleeSpell(78)     -- Heroic Strike → true
C_Spell.IsNextMeleeSpell(6807)   -- Maul → true
C_Spell.IsNextMeleeSpell(116)    -- Frostbolt → false
```

## `C_Spell.ResetsMeleeSwing(spellID)`

Returns `true` if casting the spell resets your melee swing timer.
Cast-time spells reset it when you cast them (Fireball, Frostbolt,
Polymorph, wand Shoot). Instant abilities like Sinister Strike do not,
so a rogue can weave them between swings.

```lua
C_Spell.ResetsMeleeSwing(133)    -- Fireball → true
C_Spell.ResetsMeleeSwing(1752)   -- Sinister Strike → false
C_Spell.ResetsMeleeSwing(1464)   -- Slam → false (flagged "no reset")
```

The result follows the server's rule. A spell resets the swing when an
auto-attack interrupts its cast, unless the spell has the "no reset"
flag. Slam has that flag, so it keeps its swing.

## `IsHarmfulSpell(spell)` / `IsHelpfulSpell(spell)`

Classify a spell as offensive (`IsHarmfulSpell`) or non-offensive
(`IsHelpfulSpell`) without parsing its tooltip. Accept either form
the spellbook-aware globals use:

```lua
IsHarmfulSpell(spellID)             -- by ID
IsHarmfulSpell(slot, "spell")       -- player spellbook slot
IsHarmfulSpell(slot, "pet")         -- pet spellbook slot
-- same calling shapes for IsHelpfulSpell
```

Examples:

```lua
IsHarmfulSpell(133)     -- true  (Fireball)
IsHarmfulSpell(118)     -- true  (Polymorph)
IsHelpfulSpell(2061)    -- true  (Flash Heal)
IsHelpfulSpell(1243)    -- true  (Power Word: Fortitude)
IsHarmfulSpell(2061)    -- false
```

`IsHarmfulSpell` is true when the spell has the "negative" flag that
the server uses to mark debuffs. `IsHelpfulSpell` is true when the
spell exists and does NOT have that flag. Both return `false` for
invalid spellIDs.

> There is no dedicated "positive" flag, so the helpful side is the
> rough complement of harmful. For utility spells with no clear
> orientation (Aspect of the Cheetah, Stealth, ground-targeted AOEs),
> both can read false elsewhere; we return `true` for helpful as a safer
> default for addons gating on "is this castable on me?" logic. Compute
> more precise semantics by also inspecting effect implicit
> targets if you need them.

## `C_Spell.IsSpellHarmful(spellID)` / `C_Spell.IsSpellHelpful(spellID)`

Same classification logic as the globals above, exposed in the
`C_Spell` namespace. Don't accept the legacy `(slot, bookType)`
shape.

```lua
C_Spell.IsSpellHarmful(133)     -- true (Fireball)
C_Spell.IsSpellHelpful(2061)    -- true (Flash Heal)
```

Equivalent to `C_Spell.IsSpellHarmful` / `C_Spell.IsSpellHelpful`.

## `GetSpellSchool(spellID)`

Returns `(schoolID, schoolName)` for any spell — known to the player
or not. `schoolID` is 1-based; `schoolName` is the locale-independent
English name.

| schoolID | schoolName |
|---------:|------------|
| 1 | `"Physical"` |
| 2 | `"Holy"` |
| 3 | `"Fire"` |
| 4 | `"Nature"` |
| 5 | `"Frost"` |
| 6 | `"Shadow"` |
| 7 | `"Arcane"` |

Each spell belongs to exactly one school. There are no multi-school
combinations.

Returns `nil` for invalid spellIDs (out of range or unpopulated
`Spell.dbc` slot).

```lua
local id, name = GetSpellSchool(133)   -- 3, "Fire"   (Fireball)
local id, name = GetSpellSchool(116)   -- 5, "Frost"  (Frostbolt)
local id, name = GetSpellSchool(635)   -- 2, "Holy"   (Holy Light)
```

Useful for combat-log breakdown addons, dispel-eligibility checks,
resistance-aware aura libraries, and damage-meter school tagging.
Previously addons either maintained hardcoded `spellID → school`
tables or scanned tooltips for the first-line color tag.

## `CastSpellByID(spellID [, target])`

Casts the spell that has this spell ID. Each rank has its own spell
ID, so `CastSpellByID(133)` casts Fireball Rank 1, not the highest
rank that you know.

```lua
CastSpellByID(133)              -- Fireball Rank 1, at your current target
CastSpellByID(2050, "player")   -- Lesser Heal Rank 1, on yourself
CastSpellByID(2050, "party1")   -- on party1; your target does not change
```

The spell must be in your spellbook or in the spellbook of your pet.

- `target` is a unit token. The spell goes to that unit, and your
  current target does not change.
- Without `target`, the spell goes to your current target, as with
  `CastSpellByName`.
- `target` can also be `"cursor"`. A ground-target spell then lands at the
  cursor, as with [`C_Spell.CastAtCursor`](#c_spellcastatcursorspellidorname).
  Another spell is cast as without `target`.
- With a unit `target`, a ground-target spell is placed at the position of
  that unit, as with
  [`C_Spell.CastAtUnit`](#c_spellcastatunitspellidorname-unit--placegroundspell).
  Without `target`, it shows the targeting circle for you to click.
- A string that is not a unit token causes an "Unknown unit" error.

| Case | Return |
|------|--------|
| The cast attempt started | `true` |
| You and your pet do not know the spell | nothing |
| `target` names no unit (for example, `"target"` with no target) | nothing |

A `true` return does not prove that the spell cast. The game can
still refuse it. For example, the target is out of range, or the
spell is on cooldown.

A macro that calls `CastSpellByID(<spellID>)` shows that spell on its
action button, as a `/cast` line does.

## `CastSpellNoToggle(name | spellID [, unit [, placeGroundSpell]])`

Spam-safe variant of `CastSpellByName` that won't toggle off an
already-active spell. This is what a
[`/cast !Name`](Macros.md#cast-and-use) line calls. Covers both kinds of toggle
abilities:

- **Auto-repeat** — Shoot, Auto-Shot, Wand.
- **Self-aura toggles** — shapeshift (Cat/Bear/Travel/Moonkin/
  Shadowform), stance (Battle/Defensive/Berserker), aspect (Hunter),
  seal (Paladin), blessing-on-self, etc.

If either toggle is already on for the requested spell, the call is
a no-op — exactly what `/cast !SpellName` does, but expressed as a
Lua call.

| State                         | Behavior            | Return  |
|-------------------------------|---------------------|---------|
| Nothing toggled               | Starts the cast     | `true` if the spell is now active, else `false` |
| This spell already auto-repeating | No-op           | `true`  |
| This spell's aura already on (form / stance / aspect) | No-op | `true`  |
| A *different* auto-repeat is active | No-op         | `false` (don't disrupt the other auto-repeat) |

Replaces both the action-bar scan-and-skip pattern and the
form-already-active check:

```lua
-- Before (auto-repeat case)
for i = 1, 120 do
    if IsAutoRepeatAction(i) then return end
end
CastSpellByName("Shoot")

-- Before (shapeshift case)
if not (UnitBuff("player", "Cat Form") or GetShapeshiftFormID() == CAT_FORM) then
    CastSpellByName("Cat Form")
end

-- After (both cases)
CastSpellNoToggle("Shoot")
CastSpellNoToggle("Cat Form")
```

Accepts either a name string or a spellID number:

```lua
CastSpellNoToggle("Shoot")         -- by name (matches what CastSpellByName accepts)
CastSpellNoToggle(75)              -- by spellID (Auto Shot rank 1)
CastSpellNoToggle("Aspect of the Hawk")
CastSpellNoToggle("Battle Stance")
```

### Optional unit target

A second argument casts the spell at a unit, without changing your
current target:

```lua
CastSpellNoToggle("Auto Shot", "focus")       -- Auto Shot on your focus
CastSpellNoToggle("Shoot", "targettarget")    -- wand your target's target
```

The unit is any standard token — `"focus"`, `"targettarget"`,
`"party1"`, `"mouseover"`, a player name, and so on. A unit-target or
auto-repeat spell fires straight at that unit. A ground-target spell
lands at the unit's feet. This is the same cast-at-unit path as
[`C_Spell.CastAtUnit`](#c_spellcastatunitspellidorname-unit--placegroundspell).

A third argument of `false` holds a ground-target spell back. The spell is
cast on the unit, and the reticle comes up for you to click, exactly as the
third argument of `C_Spell.CastAtUnit` works. Leave it out to place the
spell at the unit.

```lua
CastSpellNoToggle("Auto Shot", "focus", false)
```

The toggle gates run first, so the unit only matters when the spell
actually casts. If the spell is already toggled on, the call stays a
no-op and ignores the unit. An unknown unit token raises the
standard "Unknown unit" error, the same as `UnitHealth`.

String input matches case-insensitively and tolerates a trailing
`(Rank N)` suffix the same way `CastSpellByName` itself does —
`"Shoot"` and `"Shoot(Rank 1)"` both compare equal to a Shoot that's
already auto-repeating. A leading `!` is accepted and dropped, so the
macro form and the Lua form read the same.

Without a unit argument, the cast works as `CastSpellByName`: the same
rank picking, target rules, and more. With a unit argument, the cast
works as `C_Spell.CastAtUnit`.

Using this from inside a macro action slot? See
[`CastSpellNoToggle` as a macro cast line](Macros.md#castspellnotoggle-as-a-macro-cast-line) below for the additional
parser support that makes the slot tag correctly for action-bar UIs.

## `C_Spell.CastAtCursor(spellIDOrName)`

Casts a ground-target spell at the world position under your cursor. This
is the ClassicAPI form of `/cast [@cursor] Blizzard`. You do not click the
reticle.

Accepts a **spellID** or a **spell name**:

```lua
C_Spell.CastAtCursor(10)                  -- Blizzard Rank 1 (exact spellID)
C_Spell.CastAtCursor(2120)                -- Flamestrike Rank 1
C_Spell.CastAtCursor("Blizzard")          -- highest known rank
C_Spell.CastAtCursor("Blizzard(Rank 6)")  -- that specific rank
```

A **numeric** spellID casts that *exact* spell. Every rank has its own
spellID, so `10` casts Blizzard Rank 1, not the highest rank you know. A
**name** can end in `(Rank N)`. A name with no rank casts the highest rank
you know.

Returns `true` when the spell lands at the cursor. Returns `false` when:

- nothing is under the cursor, for example the sky
- the spell has no ground target
- the spell needs another target in addition to the ground position
- the spell is not in your spellbook

The position is the ground under the mouse. A unit or a frame under the mouse
does not stop it: the spell lands on the ground behind them. When nothing is
under the cursor, the spell is not cast and you get the error "You can't use
that here". A spell with no ground target is cast normally, on your current
target.

When the position is out of range, the spell lands at the farthest ground in
range on the line from you toward the cursor. When the position is nearer
than the spell's minimum range, the spell lands at that minimum range. The
cvar `spellClampingEnable` (default `1`) turns this off with `0`. The cvar
`spellClampingMinRange` (default `0`, which means 1.75 yards) sets the
distance under which a position is not pushed out.

A reticle that is already up when you call this function is cancelled first.
The function only places the reticle that its own call opens.

In a macro, `C_Spell.CastAtCursor(10)` or `C_Spell.CastAtCursor("Blizzard")`
tags the action button with the spell, the same as `/cast Blizzard`.

The companion item version is
[`C_Item.UseAtCursor`](Item.md#c_itemuseatcursoritem).

## `C_Spell.CastAtUnit(spellIDOrName, unit [, placeGroundSpell])`

Casts a spell **at `unit`, whatever its target type** — ClassicAPI's
analog of `/cast [@unit] Spell`:

- **Ground-target spells** (Flamestrike, Blizzard, Rain of Fire, …) are
  placed at the unit's feet, bypassing the AoE reticle click.
- **Unit-target / normal spells** (Frostbolt, Renew, a buff, …) fire
  directly on the unit — regardless of your current selection, so you can
  buff `"party1"` or heal `"player"` while an enemy stays targeted.

Works with any unit token (`"target"`, `"player"`, `"mouseover"`,
`"party1"`, `"raid7"`, …). Returns `true` when the spell was cast at the
unit (fired or placed); `false` for a spell not in your spellbook, a unit
with no resolvable position, or a unit the game won't accept as a target
for that spell (wrong faction, out of range).

The first argument takes a spellID or a spell name, with the same
exact-rank / `(Rank N)` semantics as `CastAtCursor`.

`placeGroundSpell` defaults to true, which is the behavior above. Pass
`false` to cast a normal spell on the unit as usual but leave a ground-target
spell's reticle for the player to click, instead of dropping it on the unit.
That is what `/cast [@unit] Spell` does for every unit but yourself.

```lua
-- ground-target: dropped at the unit's feet
C_Spell.CastAtUnit(2120, "target")            -- Flamestrike at the target's feet
C_Spell.CastAtUnit("Blizzard(Rank 6)", "target")

-- unit-target / normal: cast straight on the unit, ignoring current target
C_Spell.CastAtUnit("Frostbolt", "target")
C_Spell.CastAtUnit("Renew", "player")         -- heal yourself mid-fight
C_Spell.CastAtUnit("Power Word: Fortitude", "party1")
```

If the unit is not a target that the spell accepts, the reticle is
cancelled and the function returns `false`.

When `placeGroundSpell` is `true`, a reticle that is already up is cancelled
first, so the function only places the reticle that its own call opens. When
it is `false`, nothing is cancelled first. A second call while the reticle is
up then closes it, as a second key press does.

A string that is not a unit token raises the standard "Unknown unit" error,
as `UnitHealth("garbage")` does.

In a macro, `C_Spell.CastAtUnit(...)` tags the action button with its spell,
for a spellID or a quoted name.

The companion item version is
[`C_Item.UseAtUnit`](Item.md#c_itemuseatunititem-unit--placegroundspell).

## `SpellCanTargetItem()` / `SpellTargetItem(item)`

`SpellCanTargetItem()` returns `true` when the spell that waits for a
target can be cast on an item. Examples are an enchant, Disenchant, or Pick
Lock on a lockbox. It returns `false` when no spell waits for a target, or
when the spell does not take an item.

`SpellTargetItem(item)` casts the spell that waits for a target on an item
that you carry. `item` is an item ID, an item name, or an item link. The
function uses the first match in your equipment, bags, and keyring. The
result is the same as a click on that item. For example, an enchant shows
the confirmation to replace an enchant that is already on the item.

A name must be the full name of the item, with its suffix (for example
"of the Owl"). Upper and lower case are the same.

`SpellTargetItem` returns nothing. It does nothing when no spell that takes
an item waits for a target, or when you do not carry the item. When such a
spell waits, an argument that is not a number or a string raises the error
`Usage: SpellTargetItem(itemID|"name"|"itemlink")`.

```lua
-- After you start an enchant:
SpellCanTargetItem()                                  -- true
SpellTargetItem(GetInventoryItemLink("player", 16))   -- enchant the main-hand weapon
```

## `C_Spell.TargetSpellIsEnchanting()` / `C_Spell.GetTargetSpellID()`

`C_Spell.TargetSpellIsEnchanting()` returns `true` while an enchant, a weapon
oil, or a sharpening stone waits for you to choose the item. It returns
`false` when no spell waits for a target. It also returns `false` when the
spell that waits is not an enchant, for example Disenchant or Pick Lock.

`C_Spell.GetTargetSpellID()` returns the spell ID of the spell that waits for
you to choose a target. The target can be of any kind. When no spell waits,
the function returns `0`.

Use these functions with
[`C_Item.DoesItemMatchTargetEnchantingSpell`](Item.md#c_itemdoesitemmatchtargetenchantingspellitemlocation)
and the
[`ENCHANT_SPELL_SELECTED` / `UPDATE_SPELL_TARGET_ITEM_CONTEXT` events](Events.md#enchant_spell_selected--update_spell_target_item_context-events).
Together, they show which items an enchant can go on.

```lua
-- After you use a Brilliant Mana Oil:
C_Spell.TargetSpellIsEnchanting()   -- true
C_Spell.GetTargetSpellID()          -- 25123
```

## `C_Spell.CancelSpellByID(spellID)` / `CancelSpellByName(name)`

Cancel a buff on the player by spellID or by spell name. Both are
player-only (the server cancels only the local player's own auras).

```lua
C_Spell.CancelSpellByID(2378)      -- Cancel "Find Herbs"
CancelSpellByName("Cat Form")       -- Drop shapeshift
```

| Function | Arg | Behavior |
|----------|-----|----------|
| `C_Spell.CancelSpellByID(spellID)` | spellID (number) | Sends a cancel request for `spellID` to the server. No client-side check that the buff is actually present — server validates and silently no-ops if not. |
| `CancelSpellByName(name)` | name (string, case-insensitive) | Finds the first aura on the player whose localized name matches, then cancels by its spellID. The search includes buffs and debuffs. The text from the first `(` is not read, so `"Name(Rank 3)"` matches the aura at any rank. |

Neither function tests on the client whether the aura can be
cancelled, as `CancelPlayerBuff` does. The server decides. The server
still rejects non-cancelable auras (proc-buffs, certain world buffs).

For invalid input (non-positive spellID, out of range, or an ID with no
spell), both functions silently no-op. No Lua error, no event fired.

Spell name matching is case-insensitive. Rank-suffixed
input (e.g. `"Power Word: Fortitude(Rank 4)"`) is **not** parsed —
pass the plain name. Multi-rank buffs match on first-found; if you
have multiple ranks of the same buff active (unusual but possible with
e.g. paladin blessings before talent merge), the first slot wins.

## `CancelUnitBuff(unit, index [, filter])`

Cancels one of your own auras by its index. The function returns nothing.

```lua
CancelUnitBuff("player", 1)            -- Cancel your first buff
CancelUnitBuff("player", 2, "PLAYER")  -- Cancel the second buff that you cast
```

| Arg | Type | Description |
|-----|------|-------------|
| `unit` | string | A unit token for you, such as `"player"`. For any other unit, the function does nothing. |
| `index` | number | Which aura to cancel, from 1. The index counts only the auras that `filter` selects. |
| `filter` | string, optional | Aura filter tokens. The default is `"HELPFUL"`. The tokens are the same as for [`C_UnitAuras.GetAuraDataByIndex`](UnitAuras.md#c_unitaurasgetauradatabyindexunit-index--filter--buf). |

The index counts in the same order as `C_UnitAuras.GetAuraDataByIndex`
and `C_UnitAuras.UnitBuff` with the same filter. The built-in `UnitBuff`
can count in a different order. Do not use its index here.

The function cancels only an aura that you can cancel by a right-click
on its icon. For other auras, it does nothing. To send the cancel
request without this test, use
[`C_Spell.CancelSpellByID`](#c_spellcancelspellbyidspellid--cancelspellbynamename).

If `unit` is not a string or `index` is not a number, the function
raises the error `Usage: CancelUnitBuff("unit", index[, "filter"])`.

## `C_Spell.UnitCastingInfo(unit)` / `C_Spell.CastingInfo()`

Returns the unit's in-progress **regular cast** (not a channel), or
`nil` if it isn't casting. `C_Spell.CastingInfo()` is
`C_Spell.UnitCastingInfo("player")` without the unit-token lookup.

> **Under `C_Spell` only.** ClassicAPI does not define the globals
> `UnitCastingInfo`, `CastingInfo`, `UnitChannelInfo`, or `ChannelInfo`.
> Addons that test `_G.UnitCastingInfo` and supply their own version
> (for example, ShaguTweaks' `libcast`) keep working as before.

```
name, displayName, textureID, startTimeMs, endTimeMs, isTradeskill,
  castID, notInterruptible, castingSpellID, castBarID, delayTimeMs
    = C_Spell.UnitCastingInfo(unit)
```

```lua
-- mid-cast:
C_Spell.UnitCastingInfo("player")
-- "Conjure Food", "Conjure Food", "Interface\\Icons\\INV_Misc_Food_...",
--  907928268, 907931268, false, nil, false, 28612, nil, 0
```

`startTimeMs`/`endTimeMs` share `GetTime()`'s epoch (`GetTime()*1000`),
so progress is `(GetTime()*1000 - startTimeMs) / (endTimeMs - startTimeMs)`.

> **Works for any unit.** `C_Spell.UnitCastingInfo("target")` can back
> enemy/target/focus/nameplate cast bars. Instant casts return `nil` (no
> cast bar). A remote cast that stops (interrupt, death, movement,
> cancel) clears at once. This also works on Turtle WoW, where interrupts
> of other units reach you through SuperWoW. Kick, Earth Shock and
> Counterspell each clear the bar of the victim. Damage that does not
> interrupt does not clear it.
>
> Remote units are best-effort, in three ways:
>
> - Only casts that began while the unit was in range are seen.
> - The remote `startTimeMs`/`endTimeMs` are later than the real times by
>   about your latency. The server sends only the cast time, so this
>   error cannot be removed.
> - Remote **pushback is invisible**. The server sends pushback only to
>   the caster, so the bar of another unit does not stretch when that
>   unit takes damage.
>
> The **local player is unaffected** by these limits. Its cast is found
> at the moment of cast, and its pushback is tracked.
>
> `isTradeskill` is `true` for profession recipe casts (smelting,
> cooking/enchanting recipes, …) and `false` for regular spells.
> Many recipes and item spells have the placeholder icon
> `Interface\Icons\Temp`. For a spell with that icon, `textureID` is one of
> these icons, in this order:
>
> 1. The icon of the item that the cast comes from, for example an armor
>    kit or a sharpening stone. You get this icon only for the casts of the
>    player.
> 2. The icon of the item that the spell makes.
> 3. The placeholder icon.
>
> If the item is not in the item cache yet, the first call returns the next
> icon in the list and requests the item. Later calls return the icon of
> the item.
> `endTimeMs` reflects the **effective** cast time (with level scaling,
> cast-time talents like Improved Frostbolt, and the haste/cast-speed
> multiplier), so it matches the in-game cast bar — e.g.
> a Mage's talented Frostbolt reads 2.5s, not the 3.0s base. `castID` is
> the cast's **castGUID** — the exact string the
> [`UNIT_SPELLCAST_*`](Events.md#unit_spellcast_-events) events carry for this cast,
> so you can correlate the polled info with the events (works for the player
> and other units). `delayTimeMs` is the pushback the cast has taken so far,
> in milliseconds. `castBarID` is always `nil`.
>
> `notInterruptible` is `true` when no interrupt or silence that **you**
> know can stop the cast. The value is relative to your own abilities, so a
> rogue and a mage can read different values for the same cast. It is `true`
> in two cases: the spell can never be interrupted, or the caster has an aura
> that blocks every interrupt and silence you know (for example Divine Shield,
> Ice Block, or Banish). If you know no interrupt and no silence, the value is
> always `false`. Limits: a creature's built-in interrupt immunity is
> server-side data that the client never receives, so a boss with that
> immunity reads `false` while your interrupt still fails on it. When the
> value changes during the cast of your target or focus,
> [`UNIT_SPELLCAST_INTERRUPTIBLE` or `UNIT_SPELLCAST_NOT_INTERRUPTIBLE`](Events.md#unit_spellcast_-events)
> fires.

## `C_Spell.UnitChannelInfo(unit)` / `C_Spell.ChannelInfo()`

Returns the unit's in-progress **channel**, or `nil` if it isn't
channeling. `C_Spell.ChannelInfo()` is `C_Spell.UnitChannelInfo("player")`
without the token lookup. (Under `C_Spell` rather than the global name
for the same reason as
[`C_Spell.UnitCastingInfo`](#c_spellunitcastinginfounit--c_spellcastinginfo).)

```
name, displayName, textureID, startTimeMs, endTimeMs, isTradeskill,
  notInterruptible, spellID = C_Spell.UnitChannelInfo(unit)
```

```lua
C_Spell.ChannelInfo()
-- "Blizzard", "Blizzard", "Interface\\Icons\\Spell_Frost_IceStorm",
--  907894314, 907902314, false, false, 10187
```

`C_Spell.UnitChannelInfo("target")` works on other units. If you saw
the channel begin, the remote unit returns full **start/end times**.
Otherwise it returns `name`/`displayName`/`textureID`/`spellID` with
**`nil` times**. The times never come from a different or ended
channel. The player always gets full timing.

Some spells have a cast time and then a channel, for example Mind Control and
Seduction. During the cast, `C_Spell.UnitCastingInfo` returns the spell. When
the cast ends, `C_Spell.UnitChannelInfo` returns it with the times of the
channel.

For the player and the pet of the player, `endTimeMs` includes the talents of
the player that change the duration. The talents of other players are not known.
For their channels, `endTimeMs` uses the base duration of the spell.

`notInterruptible` follows the same rules as in `C_Spell.UnitCastingInfo`.

## `UnitCastingDuration(unit)` / `UnitChannelDuration(unit)`

`UnitCastingDuration(unit)` returns a
[duration object](DurationUtil.md#c_durationutilcreateduration) for the regular cast of the
unit. `UnitChannelDuration(unit)` returns one for the channel of the unit.
Each function returns nothing when the unit has no cast or channel.

```lua
local duration = UnitCastingDuration("player")
if duration then
    print(duration:GetRemainingDuration())  -- 1.92
end
```

- `unit` takes the same unit tokens as
  [`C_Spell.UnitCastingInfo`](#c_spellunitcastinginfounit--c_spellcastinginfo).
- The time span is the same as the `startTimeMs` and `endTimeMs` of
  `C_Spell.UnitCastingInfo` or `C_Spell.UnitChannelInfo`, in seconds. The
  same limits apply.
- `UnitChannelDuration` returns nothing for a unit whose channel you did not
  see begin. `C_Spell.UnitChannelInfo` gives `nil` times for this channel.
- Each call returns a new duration object. The object keeps the time span
  that it got at the call. It does not change when the cast gets pushback or
  when the cast ends. To get the new end time, call the function again on
  `UNIT_SPELLCAST_DELAYED` or `UNIT_SPELLCAST_CHANNEL_UPDATE`.

## `C_Spell.GetSpellLevelInfo(spellID)`

Returns the raw `Spell.dbc` level fields for a spell:

```
spellLevel, baseLevel, maxLevel = C_Spell.GetSpellLevelInfo(spellID)
```

- `spellLevel` — the rank's effective level (drives the target-level rule
  below and per-level scaling).
- `baseLevel` — the spell's base level.
- `maxLevel` — the level at which per-level scaling caps (`0` = no cap).

Returns `nil` for an invalid / unpopulated spellID.

```lua
C_Spell.GetSpellLevelInfo(14752)   -- 30, 30, 40  (Divine Spirit Rank 1)
C_Spell.GetSpellLevelInfo(14818)   -- 40, 40, 50  (Divine Spirit Rank 2)
```

## `GetSpellRequiredTargetLevel(spellID)`

Also `C_Spell.GetSpellRequiredTargetLevel(spellID)`. Returns the minimum
level a **target** must be for this exact spell (rank) to apply — e.g.
Divine Spirit Rank 1 can only be cast on a target level **20 or higher**.
Returns `0` when the spell has no such restriction, or `nil` for an
invalid spellID.

```lua
GetSpellRequiredTargetLevel(14752)   -- 20   (Divine Spirit Rank 1)
GetSpellRequiredTargetLevel(14818)   -- 30   (Divine Spirit Rank 2)
GetSpellRequiredTargetLevel(1243)    -- 0    (Fortitude Rank 1)
GetSpellRequiredTargetLevel(10060)   -- 0    (Power Infusion — single rank)
GetSpellRequiredTargetLevel(133)     -- 0    (Fireball — damage, not a buff)
```

The rule is the same as on the server: a **ranked beneficial
aura** is castable when `targetLevel + 10 >= spellLevel`, so the minimum
target level is `spellLevel - 10`. The restriction is applied only when the
spell is a ranked positive aura — `spellLevel > 10`, not passive, part of a
rank chain, and applying an aura to a friendly/party/raid target (or a
party-wide aura effect). Below the minimum, the lowest rank fails
with `SPELL_FAILED_LOWLEVEL`; higher ranks auto-downrank.

> The server also enforces explicit minimum and maximum target levels.
> The client does not get these values. Thus the `spellLevel` rule is
> the only target-level rule that the client can read.

## `C_Spell.PickupSpell(spellIdentifier)`

Puts a spell from your spellbook on the cursor. `spellIdentifier` is a
spell ID, a spell name or a spell link.

```lua
C_Spell.PickupSpell("Fireball")
PlaceAction(1)
```

If the cursor already holds a spell, the function only empties the
cursor. The function does nothing for a passive spell, for a pet spell and
for a spell that is not in your spellbook. For a pet spell, use
[`C_SpellBook.PickupSpellBookItem`](SpellBook.md#c_spellbookpickupspellbookitemslotindex-spellbank).

## Stand, dismount and form settings (`autoStand`, `autoDismount`, `autoUnshift`)

Three settings change what occurs when your state blocks a cast or another
action. Each one is `0` (the default) or `1`. At `0`, the action fails with
the usual error.

| Setting | At `1`, before the cast |
|---|---|
| `autoStand` | If you sit, you stand up. |
| `autoDismount` | If you are mounted, you dismount. |
| `autoUnshift` | If the spell fails with "You are in shapeshift form", you leave the form. |

Each action occurs only when nothing else blocks the cast. For example, if the
spell needs a target and you have none, you stay mounted. If the spell shows
the targeting cursor, the action occurs when you select the target. `autoDismount`
and `autoUnshift` do nothing on a flight path. `autoUnshift` never removes
Spirit of Redemption.

When `autoUnshift` is `1`, an action button stays usable in a form that the
cast can leave. For example, Healing Touch in Bear Form and Renew in
Shadowform. A spell that needs a different form or stance ("Must be in ...")
still fails, and you stay in your form.

The settings also apply to these actions:

| Action | `autoStand` | `autoDismount` | `autoUnshift` |
|---|---|---|---|
| Talk to an NPC | — | — | You stay in the form. |
| Use an object | — | You dismount. You stay mounted at a mailbox. | You stay in the form. |
| Loot a creature | You stand up. | You dismount. | — |
| Loot a corpse | You stand up. | — | — |
| Use an item | — | — | You leave the form. |
| Attack | — | You dismount. | — |
| Open the flight map | You stand up. | You dismount. | You leave the form. |

While `autoUnshift` is `1`, you can talk to NPCs and use objects in Cat Form,
Bear Form, Dire Bear Form, Travel Form, Swift Travel Form, Aquatic Form and
Ghost Wolf. The cursor over an NPC or an object shows its usual icon in these
forms. In a form that cannot talk to NPCs or use objects, you leave the form.
Shadowform can always talk to NPCs and use objects. While
`autoDismount` is `1`, the cursor shows the attack icon over an enemy while
you are mounted.

You dismount to attack only when the target is in melee range. Farther away,
the attack does not start and "Out of range." shows. With click-to-move on,
no error shows and you walk to the target; click the target again when you
arrive.

To open a locked object, such as a chest, you cast a spell. Thus the cast
rules above apply.

```
/console autoDismount 1
```
