# SpellBook

Functions keyed on the player or pet **spellbook** (slot indices,
learn requirements, skill-tab membership). The underlying `Spell.dbc`
data is exposed through the [Spell](Spell.md) section; what lives here
is the spellbook-as-a-collection layer.

## `FindSpellBookSlotByID(spellID)`

Inverse of `GetSpellName(slot, bookType)`. Given a spellID,
returns the 1-based slot it occupies in the player or pet spellbook,
along with the matching bookType so the result feeds directly into
slot-and-bookType APIs (`GetSpellName`, `GetSpellTexture`,
`GameTooltip:SetSpell`, etc.).

```
slot, bookType = FindSpellBookSlotByID(spellID)
```

- Returns `(slot, "spell")` if the spell is in the player spellbook.
- Returns `(slot, "pet")` if it's only in the pet spellbook.
- Returns `nil` if the spellID isn't currently in either book.

Player book is searched first, so if a spell somehow appeared in both
(unusual but possible for special pet-shared abilities), the player
slot wins.

```lua
local slot, book = FindSpellBookSlotByID(133)
if slot then
    GameTooltip:SetSpell(slot, book)  -- shows full caster-scaled tooltip
end
```

Equivalent to the function of the same name (also known as
`FindSpellBookSlotBySpellID`).

## `C_SpellBook.GetSpellBookItemInfo(slotIndex, spellBank)`

Returns a table describing the spell in a spellbook slot. `slotIndex` is
1-based across the whole book. `spellBank` picks the book —
[`Enum.SpellBookSpellBank.Player`](Globals.md#enumspellbookspellbank) (`0`) or
`Enum.SpellBookSpellBank.Pet` (`1`).

```lua
local info = C_SpellBook.GetSpellBookItemInfo(1, Enum.SpellBookSpellBank.Player)
-- info.name, info.spellID, info.itemType, info.isPassive, info.iconID, ...
```

Table fields:

| Field | Type | Notes |
|-------|------|-------|
| `itemType` | [`Enum.SpellBookItemType`](Globals.md#enumspellbookitemtype) | `Spell` (1) for the player book, `PetAction` (3) for the pet book. |
| `actionID` | number | The spellID. Equals `spellID` — there is no spell-override system. |
| `spellID` | number | The spellID in the slot. |
| `name` | string | The localized spell name. |
| `subName` | string | The rank text (e.g. `"Rank 3"`), or `""` when the spell has no rank. |
| `iconID` | string | The icon **path** — feed it straight to `texture:SetTexture(...)`. |
| `isPassive` | boolean | `true` for a passive spell. |
| `isOffSpec` | boolean | Always `false`. |
| `skillLineIndex` | number | The spellbook tab that holds the slot, as in [`C_SpellBook.GetSpellBookItemSkillLineIndex`](#c_spellbookgetspellbookitemskilllineindexslotindex-spellbank). `nil` in the pet book. |

Returns `nil` for an empty or out-of-range slot.

> **Deviations forced by the data.** `iconID` is a
> texture path, not a `fileID` (there is no fileID system) — the same
> deviation as [`C_Spell.GetSpellInfo`](Spell.md#c_spellgetspellinfospellid--buf).
> `isOffSpec` is always `false` — there are no specializations.

## `C_SpellBook.GetNumSpellBookSkillLines()`

Returns the number of tabs in the player spellbook: General, then one tab
per skill line such as Fire or Fury.

## `C_SpellBook.GetSpellBookSkillLineInfo(skillLineIndex)`

Returns a table describing spellbook tab `skillLineIndex` (1-based), or
`nil` for an index outside `1 .. GetNumSpellBookSkillLines()`.

```lua
for i = 1, C_SpellBook.GetNumSpellBookSkillLines() do
    local tab = C_SpellBook.GetSpellBookSkillLineInfo(i)
    for slot = tab.itemIndexOffset + 1, tab.itemIndexOffset + tab.numSpellBookItems do
        local item = C_SpellBook.GetSpellBookItemInfo(slot, Enum.SpellBookSpellBank.Player)
        print(tab.name, item.name)
    end
end
```

| Field | Type | Notes |
|---|---|---|
| `name` | string | The tab name (`"General"`, `"Fire"`, `"Fury"`, ...). |
| `iconID` | string | The tab icon **path** — feed it to `texture:SetTexture(...)`. |
| `itemIndexOffset` | number | This value + 1 is the first `slotIndex` of the tab. |
| `numSpellBookItems` | number | The number of spells in the tab. |
| `isGuild` | boolean | Always `false`. |
| `shouldHide` | boolean | Always `false`. |
| `specID`, `offSpecID` | nil | Always `nil`. |

The name, icon, offset, and count are the same values
`GetSpellTabInfo(skillLineIndex)` returns.

## `C_SpellBook.GetSpellBookItemSkillLineIndex(slotIndex, spellBank)`

Returns the 1-based tab index that holds player-book slot `slotIndex`.
Returns `nil` for a slot past the last spell, and for every pet-book slot
(the pet book has no tabs).

```lua
C_SpellBook.GetSpellBookItemSkillLineIndex(1, Enum.SpellBookSpellBank.Player)  -- 1 (General)
```

## `C_SpellBook.GetSkillLineIndexByID(skillLineID)`

Returns the 1-based tab index for a `SkillLine.dbc` ID, or `nil` when the
player has no tab for that skill line. The General tab has no skill line
ID.

```lua
local _, skillLineID = C_SpellBook.GetSpellSkillLine(133)   -- Fireball: "Fire", 8
local tab = C_SpellBook.GetSkillLineIndexByID(skillLineID)  -- the Fire tab, or nil on a non-mage
```

Paired with
[`C_SpellBook.GetSpellSkillLine`](#c_spellbookgetspellskilllinespellid) it
answers "which of my tabs holds this spellID" without walking the book.

## `C_SpellBook.IsSpellKnown(spellID [, spellBank])`

Returns `true` if you know the spell. This is the same test as
[`IsPlayerSpell`](Spell.md#isplayerspellspellid), which includes talents,
racial spells and recipes.

With `spellBank` = `Enum.SpellBookSpellBank.Pet`, the function tests the
spellbook of your pet.

```lua
C_SpellBook.IsSpellKnown(133)                                -- you know Fireball
C_SpellBook.IsSpellKnown(17253, Enum.SpellBookSpellBank.Pet) -- your pet knows Bite
```

If `spellID` is not a number, the function raises an error.

## `C_SpellBook.PickupSpellBookItem(slotIndex, spellBank)`

Puts the spell in a spellbook slot on the cursor. `spellBank` is
`Enum.SpellBookSpellBank.Player` or `Enum.SpellBookSpellBank.Pet`.

```lua
C_SpellBook.PickupSpellBookItem(5, Enum.SpellBookSpellBank.Player)
```

If the cursor already holds a spell, the function only empties the
cursor. The function does nothing for a passive spell and for an empty slot.

## `C_SpellBook.GetSpellBookItemCastCount(slotIndex, spellBank)`

Spellbook-slot variant of
[`C_Spell.GetSpellCastCount`](Spell.md#c_spellgetspellcastcountspellidentifier).
Returns `0` for an empty slot.

## `C_SpellBook.GetSpellBookItemLossOfControlCooldownInfo(slotIndex, spellBank [, buf])`

Spellbook-slot variant of
[`C_Spell.GetSpellLossOfControlCooldown`](Spell.md#c_spellgetspelllossofcontrolcooldownspellidentifier),
returned as a table. Returns `nil` for an empty slot.

| Field | Type | Notes |
|---|---|---|
| `startTime` | number | Start of the blocking effect, in `GetTime()` seconds. `0` when nothing blocks the spell. |
| `duration` | number | Length of the blocking effect in seconds. `0` when nothing blocks the spell. |
| `modRate` | number | Always `1`. |
| `isActive` | boolean | `true` while an effect with a timer blocks the spell. |
| `shouldReplaceNormalCooldown` | boolean | `true` when the effect outlasts the spell's own cooldown. A button then draws the loss-of-control swipe instead of the normal one. |

If you give `buf` (ClassicAPI extension), the function writes the info into
`buf` and returns `buf`. It makes no new table. Use this form in code that
runs for each button on each update. A new table for each call makes the
garbage collector run more often. On this client, each collection stops the
game for a moment. The next call with the same `buf` writes over it.

## `C_SpellBook.GetSpellBookItemLossOfControlCooldownDuration(slotIndex, spellBank)`

The `duration` field above on its own. Returns `nil` for an empty slot.

## `C_SpellBook.IsClassTalentSpellBookItem(slotIndex, spellBank)`

Returns `true` when the spell in the slot comes from a talent: the
talent's own spell (Mortal Strike rank 1), or a higher rank of that
ability that you trained (Mortal Strike rank 2). Returns `false` for every
pet-book slot and for an empty slot.

```lua
local bank = Enum.SpellBookSpellBank.Player
local info = C_SpellBook.GetSpellBookItemInfo(slot, bank)
if C_SpellBook.IsClassTalentSpellBookItem(slot, bank) then
    print(info.name, "is a talent ability")
end
```

Higher ranks are found in two ways: through the next-rank links in the
client data, and through the spell name. A spellbook spell with the same
name as a talent's spell counts as a rank of that talent. Mind Flay is one
chain that needs the second way.

## `C_SpellBook.ContainsAnyDisenchantSpell()`

Returns `true` when the player knows a spell that disenchants items
(Disenchant, from Enchanting).

## `C_SpellBook.GetSpellLevelLearned(spellID)`

Returns the level at which a spell becomes available. There is no
class/race filtering.

```lua
C_SpellBook.GetSpellLevelLearned(133)    -- Fireball rank 1 → 4
C_SpellBook.GetSpellLevelLearned(25306)  -- Fireball rank 12 → 60
C_SpellBook.GetSpellLevelLearned(2061)   -- Flash Heal rank 1 → 20
```

Returns `0` for invalid spellIDs, spells with no level requirement
(most non-class utility spells), or records the game hasn't
cached. Unknown / utility spells return 0 rather than nil.

## `C_SpellBook.GetCurrentLevelSpells([level])`

Returns a 1-based table of spellIDs the player's class/race can
learn at the given level. Without arguments, defaults to the
player's current level.

```lua
C_SpellBook.GetCurrentLevelSpells()    -- spells trainable at your level
C_SpellBook.GetCurrentLevelSpells(20)  -- preview what's available at 20
C_SpellBook.GetCurrentLevelSpells(60)  -- preview at 60
```

The table holds each spell that the player's class and race can learn
and whose level is the queried level. Spells for all classes or all
races are included. Spells that exclude the class or race are not.

> **Spell learning is trainer-driven.** Elsewhere `GetCurrentLevelSpells`
> returns *auto-learned* spells. Here you must visit a trainer to
> actually learn most class spells. We return the closest available
> analog: **what's *trainable* at this level**. Useful for "what's new
> this level" UI panels and level-preview tooling.

Class/race come from the local player — there's no
`(class, race, level)` form because there's no
clean class-string→classID lookup. Returns an empty table at
character select / pre-login and for levels
where no class/race spells match.

## `C_SpellBook.GetPlayerSpellsByAura(auraName)`

Returns every spell the player currently knows that has an effect
applying the given aura, as a 1-based array of spell IDs in ascending
order. Empty when none does.

```
spellIDs = C_SpellBook.GetPlayerSpellsByAura(auraName)
```

`auraName` is an aura code — the same number
[`C_Spell.GetSpellEffectInfo`](Spell.md#c_spellgetspelleffectinfospellid)
reports in its `auraName` field. `0` means "applies no aura" and returns
an empty array.

This is `IsPlayerSpell` asked the other way round. Instead of testing one
spell, it reads the same set of known spells and reports the ones whose
effects carry the aura. A talent is present at its current rank only, so
summing the amounts of the result never counts two ranks of one talent.

```lua
-- everything the player knows that shortens the energy tick
for _, spellID in ipairs(C_SpellBook.GetPlayerSpellsByAura(217)) do
    local fx = C_Spell.GetSpellEffectInfo(spellID)
    -- read the amount from the effect whose auraName is 217
end
```

Known is not the same as active. For a passive — a talent, a racial —
it is: known means in effect, and a passive never appears in the buff
list. A castable buff in the result is only learned; whether it is up is
a question for the buff list. And a buff another player puts on you is
not a spell you know, so it is not here at all. Split the result on
[`C_Spell.IsSpellPassive`](Spell.md#c_spellisspellpassivespellid) and check
active buffs separately:

```lua
local mod = 0
for _, spellID in ipairs(C_SpellBook.GetPlayerSpellsByAura(217)) do
    if C_Spell.IsSpellPassive(spellID) then
        mod = mod + AmountOf(spellID)      -- in effect while known
    end
end
for i = 1, 32 do
    local spellID = select(10, C_UnitAuras.UnitAura("player", i, "HELPFUL"))
    if not spellID then break end
    mod = mod + AmountOf(spellID)          -- in effect while up
end
```

A list built this way follows the data: a retuned value, a new rank, or
an added source shows up without a code change.

## `C_SpellBook.GetSkillLineName(skillLineID)`

Returns the localized `SkillLine.dbc` name for a skill-line id — the
id → name half of the bridge addons build by hand. It answers for any
valid skill line (`182` = Herbalism, `186` = Mining, the
weapon/defense lines, profession lines) whether or not the player has
learned it. `nil` for non-numeric / non-positive input or an id with no
`SkillLine.dbc` row.

Pairs with [`GetSkillLineRank`](#c_spellbookgetskilllinerankskilllineid) —
name from the DBC, rank from the player's live skills.

```lua
C_SpellBook.GetSkillLineName(182)   -- "Herbalism"
C_SpellBook.GetSkillLineName(186)   -- "Mining"
```

## `C_SpellBook.GetSkillLineRank(skillLineID)`

Returns `(curRank, maxRank, modifier)` — the local player's rank in a
skill line by `SkillLine.dbc` id — or `nil` if the player hasn't learned
it.

- `curRank` — current skill value (base, no temp bonus)
- `maxRank` — the line's cap at the player's level
- `modifier` — temporary bonus (weapon oils, buffs; `0` if none)

```lua
local cur, max = C_SpellBook.GetSkillLineRank(182)  -- Herbalism: 285, 300 (nil if unlearned)
if C_SpellBook.GetSkillLineRank(186) then           -- has Mining at all?
    -- ...
end
```

The stock `GetSkillLineInfo(index)` only walks the skill window by
position and returns skills by *name*, so an addon starting from a
SkillLine.dbc id (a quest's `requiredSkill`) has to map id → localized
name and then string-match every skill line to recover the rank. This
function looks up the player's skill by id directly — the returned
ranks are the same values `GetSkillLineInfo` reports. `nil` when the
line isn't learned, for bad input, or at character select.

## `C_SpellBook.GetSpellSkillLine(spellID)`

Returns `(name, skillID)` — the SkillLine.dbc row that the given spell
belongs to. The name is the user-facing skill/tab string in the client's
current locale: spellbook tab names for class spells (`"Protection"`,
`"Fire"`, `"Holy"`), profession headers (`"Tailoring"`, `"Engineering"`),
weapon-skill rows (`"Swords"`, `"Bows"`), etc.

```lua
C_SpellBook.GetSpellSkillLine(1671)   -- "Protection", 26 (Shield Bash)
C_SpellBook.GetSpellSkillLine(133)    -- "Fire", 8        (Fireball)
C_SpellBook.GetSpellSkillLine(2050)   -- "Holy", 56       (Lesser Heal)
C_SpellBook.GetSpellSkillLine(2480)   -- "Bows", 45       (Shoot Bow)
C_SpellBook.GetSpellSkillLine(3273)   -- "First Aid", 129 (Anesthetic)
```

Some spells have more than one `SkillLineAbility.dbc` row (race-locked
variants, Turtle WoW's faction-specific entries). For these, the
function prefers a row for the class and race of the local player —
so the result reflects "what tab is this spell in *for me*" when one
exists. Falls back to the first matching row otherwise, so the
function still answers for spells the local player can't actually use
(inspecting other classes, parsing combat-log entries from unfamiliar
specs).

Returns `(nil, nil)` for:
- non-numeric or non-positive input
- spellIDs with no `SkillLineAbility.dbc` row (most temporary auras,
  proc-only spells, item-on-use effects, GM-debug spells)
- rows whose `skillID` doesn't resolve in `SkillLine.dbc`

The stock `GetSpellTabInfo(tabIndex)` enumerates spellbook tabs by
1-based index — it can't answer "what tab is *this spellID* in".
Addons that need a spellID→tab mapping have historically had to walk
every tab's slot range and string-match against `GetSpellName`. This
function answers directly for any spellID, including
spells the player hasn't learned.

## `C_SpellBook.IsAutoAttackSpellBookItem(slot, bookType)`

Spellbook-slot variant of
[`C_Spell.IsAutoAttackSpell`](Spell.md#c_spellisautoattackspellspellid). Resolves
the spellbook slot to its spellID first, then tests `== 6603` (melee
auto-attack).

```lua
C_SpellBook.IsAutoAttackSpellBookItem(1, "spell")
```

## `C_SpellBook.IsRangedAutoAttackSpellBookItem(slot, bookType)`

Spellbook-slot variant of
[`C_Spell.IsRangedAutoAttackSpell`](Spell.md#c_spellisrangedautoattackspellspellid).
Resolves the slot to a spellID, returns `true` if it's `75` (Auto
Shot) or `5019` (Shoot wand).

```lua
C_SpellBook.IsRangedAutoAttackSpellBookItem(10, "spell")
-- true if slot 10 is your wand Shoot
```
