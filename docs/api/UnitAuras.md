# UnitAuras

Backport of the `C_UnitAuras` namespace. Returns
`AuraData`-shaped tables instead of the `UnitBuff` /
`UnitDebuff` multi-return tuples, so addon code that does
`local d = C_UnitAuras.GetAuraDataByIndex(unit, 1); if d.dispelName ==
"Magic" then ...` works unchanged.

The data is the same that `UnitBuff` / `UnitDebuff` use. A unit has 48
aura slots. Buffs sit in slots 0 to 31 and debuffs in slots 32 to 47.

Some servers, Turtle among them, put extra debuffs into free buff slots
once the 16 debuff slots are full. `HELPFUL` and `HARMFUL` still select on
the aura's real polarity there, so a debuff in a buff slot is still a
debuff. The native `UnitBuff` and `UnitDebuff` split by slot range and
report that debuff as a buff.

**Aura order.** The functions that count auras by index, or list them,
put your own auras first. The order has three groups:

1. Auras that you cast, or that a unit you control cast (your pet, a
   guardian, a totem, or a charmed creature).
2. Auras that you could apply yourself (`canApplyAura` is true).
3. All other auras.

In each group, the auras are in slot order. A `HARMFUL` walk visits
slots 32 to 47 first, then any spilled debuffs in 0 to 31. Because of
this order, an index is not the same index that the native `UnitBuff` or
`UnitDebuff` uses. Pass a `C_UnitAuras` index only to the `C_UnitAuras`
functions and to `GameTooltip:SetUnitAura`. For a party or raid member
with no live unit object, the auras stay in slot order.

The order changes only when the auras on the unit change, and then
`UNIT_AURA` fires. Thus an index or a slot list that you got after the last
`UNIT_AURA` stays correct until the next one. If the caster of an aura
becomes known after the aura appears, the aura moves to its group at the
next change.

When a party/raid member has **no live unit object at all** (a
different map, far out of range), there is no unit to read — but
the server still sends that member's current aura spell IDs, and
these functions surface them, exactly as the built-in `UnitBuff` /
`UnitDebuff` do. See [Out-of-range group members](#out-of-range-group-members).

## `AuraData` table shape

| Field | Type | Source / value |
|---|---|---|
| `name` | string | localized spell name from `Spell.dbc` |
| `icon` | string | icon path from `SpellIcon.dbc` |
| `applications` | number | stack count, from 1 |
| `spellId` | number | spell ID of the aura |
| `dispelName` | string | `"Magic"` / `"Curse"` / `"Disease"` / `"Poison"` (from `SpellDispelType.dbc`), or `""` if non-dispellable |
| `isHelpful` | boolean | true when the aura is a buff |
| `isHarmful` | boolean | true when the aura is a debuff. This is the aura's real polarity, so a debuff parked in a buff slot still reads harmful |
| `duration` | number | applied duration in seconds. For `unit == "player"`, this is the duration the server applied, with diminishing returns and the caster's talents included. For other units, when the aura's cast was observed, this is the caster-modified duration — talent/glyph extensions like Improved Shadow Word: Pain included — so it stays consistent with `expirationTime` (`remaining ≤ duration`). When no expiration time is known, `duration` is 0 too, so the two values are always given together. Returns 0 for spells flagged "no duration" (passives, paladin auras, infinite buffs) |
| `expirationTime` | number | for `unit == "player"`, the same data `GetPlayerBuffTimeLeft` returns. For any other unit, the cast time + duration of an observed cast (see below). `0` when neither source has it, and `0` for one of your auras that lasts until you cancel it. `expirationTime - GetTime()` gives the true remaining time |
| `sourceUnit` | string | unit token of the caster (`"player"`, `"raid7"`, `"nameplate1"`, …), from the observed cast. `nil` if the cast wasn't observed or the caster maps to no current token |
| `sourceGUID` | string | caster's `"0x…"` GUID string from the same observed cast. **A ClassicAPI extension — not a standard `AuraData` field.** Set whenever a caster is known, including when `sourceUnit` is `nil` (caster left token range). Stable for the session, unlike the volatile nameplate token; doubles as a unit token under SuperWoW. `nil` when the cast was not observed |
| `timeMod` | number | always `1` — there are no haste-affected auras |
| `isFromPlayerOrPlayerPet` | boolean | true when a player — any player, not only you — or a player's pet applied the aura. Read from the cached caster GUID, so it is `false` when the cast was not seen this session. Totem buffs read `false`: a totem is a creature, not a pet |
| `canApplyAura` | boolean | true when you or your pet know the aura's spell, and the spell applies an aura |
| `isRaid` | boolean | true when the aura passes the `RAID` filter: a buff that you can cast on other players, or a debuff that you can dispel |
| `canActivePlayerDispel` | boolean | true when the aura is a debuff that you can dispel. Always false for a buff |
| `isStealable` | boolean | true when you can remove the buff from an enemy: you can attack the unit, the aura is a buff that is not passive, not an area aura and not channeled, and you or your pet know a spell that removes its dispel type from an enemy (for example Purge, Dispel Magic, Tranquilizing Shot, Devour Magic) |
| `isBossAura`, `isNameplateOnly`, `nameplateShowAll`, `nameplateShowPersonal` | boolean | always `false` — the spell data has no value for them |
| `auraInstanceID` | number | a number that identifies this aura on this unit. It stays the same while the aura stays on the unit. An aura that goes off and comes back gets a new number. `nil` for an aura that is not in the unit's aura list (a group member out of range, or an aura that only the cast cache knows) |
| `points` | (absent) | omitted from the table — Lua read yields nil for "field doesn't apply" |

## Filter parsing

The optional `filter` string is a pipe-separated set of tokens
(`"HELPFUL"`, `"HARMFUL"`, `"HELPFUL|PLAYER"`, and more). Case is not
important. The full list of tokens is in
[`GetAuraDataByIndex`](#c_unitaurasgetauradatabyindexunit-index--filter--buf).
The range tokens work as follows:

- **`HELPFUL`** (default) / **`HARMFUL`** — pick buffs or debuffs by each
  aura's polarity flag. In `GetUnitAuras`, supplying neither returns both.

## Caster & timing

`sourceUnit`, `sourceGUID`, and non-player `expirationTime` come from
casts that the client observes. The unit's aura list stores only spell
IDs. It has no caster, and no timing for any unit but the local player.
ClassicAPI records each aura cast and application that the client sees,
by target and spell ID:

- A direct cast gives the aura's **caster** and its duration. This fills
  `sourceUnit`/`sourceGUID` and the timing. For your own casts and the casts
  of your pet, the duration includes your talents. The talents of other
  players are not known, so their casts give the base duration.
- An aura that appears without a cast (proc and triggered auras such as
  Shadow Weaving) gets an expiration of now + base duration, with no
  caster.
- Some of your talents cast an aura on each unit that your spell hits.
  Improved Scorch gives Fire Vulnerability, and Shadow Weaving gives Shadow
  Vulnerability. When such an aura appears after your spell, you are its
  caster. Thus `sourceUnit` is `"player"`, and the aura matches the `PLAYER`
  filter. When the copy of another player replaces your copy, the caster
  becomes unknown again. The talents of other players are not visible, so
  their copies have no caster.
- When the stack count of an aura changes, its expiration restarts, so a
  climbing stacking debuff (e.g. Shadow Weaving 1→5) refreshes.
- A target can have only one copy of many auras, whoever casts them.
  Examples are Sunder Armor, Faerie Fire, Curse of the Elements, and most
  buffs. When another player casts such an aura on the target, that player
  becomes the caster. The expiration restarts from that cast, also at max
  stacks. Damage-over-time and heal-over-time auras, such as Corruption and
  Renew, can have one copy from each caster. Each copy keeps its own caster
  and timing.

An application never replaces the data of a direct cast, so a
directly-cast aura keeps its talented timing and its caster.

**Totem auras.** The caster of an aura from a totem is the shaman who
owns the totem, not the totem. This is a ClassicAPI extension. Thus
`sourceUnit` is `"player"` for the auras of your own totems. This is true
for an aura that a totem casts on a unit, such as Earthbind. It is also
true for a buff that a totem gives to a group, such as Strength of Earth.
For that buff, the caster comes from a visible totem that has the same
buff. If the unit has its own totem with the buff, that totem is used.
Otherwise, the totem nearest to the unit is used. If two groups put the
same totem near each other, the result can be the wrong shaman.

Implications:

- **Best-effort.** Only auras observed *after* login carry data; auras
  already up when you logged in leave the defaults (`sourceUnit`/`sourceGUID`
  nil, non-player `expirationTime` 0).
- **Max-stack refresh is a blind spot.** When a stacking debuff is refreshed
  at *max* stacks (e.g. Shadow Weaving 5→5), nothing that the client can
  see changes, and the server sends nothing. The countdown therefore runs
  to 0 and the entry is removed. After that, `expirationTime` falls back
  to 0 (unknown) while the aura is still shown. Climbing stacks and
  refreshes from a new cast are unaffected, whoever casts it.
  Your own talents that cast an aura at a 100% chance are an exception
  (Improved Scorch 3/3, Shadow Weaving 5/5). Each hit of your affected
  spell refreshes the aura, so its countdown stays correct at max stacks.
- **No nampower dependency.** This works with or without nampower loaded.
- Entries are removed once their timed aura elapses, so the cache stays
  bounded; infinite-duration auras persist until overwritten under load.

## Out-of-range group members

The aura list and the cast data both need the member to be visible to
the client. When a party/raid member is on a **different map** (or
otherwise far enough out of range that the client drops the unit
entirely), neither is available. The server still sends the current
auras of every group member. Every `C_UnitAuras.*` function falls back to
that data when the unit is not visible — the same source the built-in
`UnitBuff` / `UnitDebuff` read out of range — so a cross-map
`GetUnitAuras("raid7")` returns the member's real buffs/debuffs instead
of an empty table.

This path is **spell-ID only**, because that is all the server sends:

- `applications` is always `1` — stack counts aren't transmitted.
- `expirationTime` / `sourceUnit` / `sourceGUID` are present only if *you*
  cast the aura; otherwise the usual defaults.
- `duration` is 0 unless the expiration time is known too.
- Spell IDs arrive truncated to 16 bits, so a custom aura with a spell ID
  above 65535 comes through wrong. `UnitBuff` has the same limit.

This is different from in-range cases where an aura drops from the unit's
list (rogue stealth, nearby range changes). There the unit still exists
and the observed cast data is the fallback — see
[Caster & timing](#caster--timing).

## `C_UnitAuras.GetAuraDataByIndex(unit, index [, filter [, buf]])`

Returns the `AuraData` table for the `index`-th aura (1-based)
matching `filter`, or `nil` if the unit has fewer than `index`
matching auras. Empty / non-visible aura slots are skipped
during iteration, so consecutive indices return consecutive *active*
auras. The order puts your own auras first. See
[Aura order](#).

```lua
local d = C_UnitAuras.GetAuraDataByIndex("player", 1, "HELPFUL")
if d then
    print(d.name, d.spellId, d.dispelName, d.applications)
end
```

**Fill a table instead (ClassicAPI extension).** If you give `buf`, the
function writes the aura into `buf` and returns `buf`. It makes no new
table. When the aura has no `sourceUnit`, `sourceGUID` or
`auraInstanceID`, the function sets that field of `buf` to `nil`. The
other keys of `buf` do not change. When no aura matches, the function
returns `nil` and does not change `buf`.

Use this form in code that runs on each `UNIT_AURA` or each frame. A new
table for each aura makes the garbage collector run more often. On this
client, each collection stops the game for a moment. Do not keep `buf` as a
record of the aura. The next call with the same `buf` writes over it. The
other `AuraData` getters that take `buf` work the same way.

```lua
local buf = {}
local i = 1
while C_UnitAuras.GetAuraDataByIndex("target", i, "HARMFUL", buf) do
    print(buf.name, buf.applications)
    i = i + 1
end
```

**Filter tokens.** `filter` uses the AuraFilters format: tokens
separated by `|` or spaces, each token optionally negated with a
leading `!`. Case is not important: `"harmful"` is the same as
`"HARMFUL"`. This build honors:

- `HELPFUL` / `HARMFUL` — buffs / debuffs, by each aura's polarity flag
  rather than its slot number. With neither token the query returns both
  (the indexed getter defaults to helpful).
- `PLAYER` / `!PLAYER` — only auras that you cast, or that a unit you
  control cast (your pet, a guardian, a totem, or a charmed creature). With
  `!`, only the other auras. Caster data comes from casts this session, so
  an aura present before you saw it cast has no caster and counts as
  not-player. A totem or guardian aura counts only while that unit is in
  sight.
- `RAID` — for buffs, only buffs that you can cast on other players. For
  debuffs, only debuffs that you can dispel. This is the same test that
  the third argument of `UnitBuff` and `UnitDebuff` makes.
- `CANCELABLE` / `NOT_CANCELABLE` — only auras that the player can cancel,
  or only auras that the player cannot cancel. Debuffs are never
  cancelable.
- `DISPELLABLE` / `!DISPELLABLE` — only auras that can be dispelled,
  purged, or stolen (dispel type Magic, Curse, Disease, or Poison), or
  only auras that cannot. This is "can it be removed at all", not "can
  you remove it".
- `CROWD_CONTROL` / `!CROWD_CONTROL` — only auras that are a crowd-
  control effect (stun, fear, silence, root, charm, confuse, disarm, and
  movement slows), or only auras that are not. Shares the loss-of-control
  classifier with `C_LossOfControl`, plus snares (which are crowd
  control but not loss of control).

All other AuraFilters tokens (`INCLUDE_NAME_PLATE_ONLY`, `MAW`, and the
rest) are accepted and ignored — there is no data for them. Token
matching is whole-token, so `RAID_PLAYER_DISPELLABLE` is not read as
`PLAYER`.

## `C_UnitAuras.GetBuffDataByIndex(unit, index [, filter [, buf]])` / `GetDebuffDataByIndex(unit, index [, filter [, buf]])`

`GetAuraDataByIndex` with the range locked to `HELPFUL` or `HARMFUL`. The
`filter` still honors all the other tokens, for example `PLAYER` and
`RAID`. A range token in `filter` has no effect.

```lua
-- Your second debuff on the target:
local d = C_UnitAuras.GetDebuffDataByIndex("target", 2, "PLAYER")
```

`buf` works as in `GetAuraDataByIndex`.

## `C_UnitAuras.UnitAura(unit, index [, filter])`

Returns the same aura as `GetAuraDataByIndex`, but as 16 positional values
instead of a table — so it allocates nothing. Use it in an `OnUpdate` loop that
scans many auras, where one table per aura strains Lua's garbage collector.
Prefer [`AuraUtil.ForEachAura`](AuraUtil.md#aurautilforeachaura) for iteration.

The values, in order:

```
name, icon, count, dispelType, duration, expirationTime, source, isStealable,
nameplateShowPersonal, spellId, canApplyAura, isBossDebuff, castByPlayer,
nameplateShowAll, timeMod, auraInstanceID
```

The first 15 values are the classic `UnitAura` values. Position 16,
`auraInstanceID`, is a ClassicAPI extension. It is the `auraInstanceID` field
of the [`AuraData`](#auradata-table-shape) table, and it is `nil` in the same
cases: a group member out of range, or an aura that only the cast cache knows.
Code that reads 15 values gets the same result as before. Pass the ID to
[`GameTooltip:SetUnitAuraByAuraInstanceID`](GameTooltip.md#gametooltipsetunitaurabyaurainstanceidunit-aurainstanceid-filter--setunitbuffbyaurainstanceid--setunitdebuffbyaurainstanceid)
to show the aura's tooltip without a table.

Returns a single `nil` when the unit has fewer than `index` matching auras.
`dispelType` is the dispel-type string (`"Magic"`, `"Curse"`, `"Disease"`,
`"Poison"`, or `nil`). `source` is the caster's unit token, or `nil` when the cast
was not seen this session. `castByPlayer` is true when a player (any player,
not only you) applied the aura. It is false for an aura from a pet, and false
when the cast was not seen this session. `filter` takes the same tokens as
`GetAuraDataByIndex`.

The values are the `GetAuraDataByIndex` fields in the classic `UnitAura` order,
with two differences from the table. Position 12 is `isBossDebuff` (the table
field is `isBossAura`), and it is always false. Position 13 is `castByPlayer`.
The table has `isFromPlayerOrPlayerPet` in its place, which is also true for an
aura from a pet.

## `C_UnitAuras.UnitBuff(unit, index [, filter])` / `UnitDebuff(unit, index [, filter])`

The `UnitAura` positional form with the range locked to `HELPFUL` or `HARMFUL`.
The `filter` still honors all the other tokens, for example `PLAYER` and
`RAID`. Namespaced under `C_UnitAuras` so they never clash with the native
global `UnitBuff` / `UnitDebuff` (which keep their texture-first return).

## `C_UnitAuras.GetAuraSlots(unit [, filter [, maxSlots [, continuationToken]]])`

Returns a continuation token, then the slot ids of the auras on `unit` that
match `filter`. A slot id is an opaque number. Pass it to `GetAuraDataBySlot`
or `UnitAuraBySlot` to read that aura.

```lua
local token, slot1, slot2 = C_UnitAuras.GetAuraSlots("target", "HARMFUL", 2)
```

The slot ids come in the order that the by-index getters visit the auras.
`maxSlots` limits how many ids one call returns. With `nil` or `0`, one call
returns all of them. When more auras remain, the first return value is a
token. Pass this token back as `continuationToken` to get the next batch. When
the batch reaches the last aura, the first return value is `nil`.

Use this function instead of a loop over `GetAuraDataByIndex`. The by-index
getters walk the aura array from the start on every call, so a loop over them
repeats that walk for each index. One `GetAuraSlots` call plus one by-slot
fetch per aura walks the array once.
[`AuraUtil.ForEachAura`](AuraUtil.md#aurautilforeachaura) uses this path.

A slot id is valid in the frame that returned it. Do not store slot ids
across frames. `filter` takes the same tokens as `GetAuraDataByIndex`. The
range is `HELPFUL` unless the filter has `HARMFUL`.

**Fill a table instead (ClassicAPI extension).** Pass a table as the fifth
argument. The function writes the slot ids into it as `t[1]` to `t[n]`,
clears old entries after `n`, sets `t.n`, and returns `continuationToken, n`.
Use this form in code that runs every frame. On this client's Lua, a call to
a function with `...` in its parameter list allocates a table. So a Lua helper
that receives the normal return list allocates once per call, and the fill
form does not.

```lua
local slots = {}
local token, n = C_UnitAuras.GetAuraSlots("target", "HARMFUL", nil, nil, slots)
for i = 1, n do
    local name = C_UnitAuras.UnitAuraBySlot("target", slots[i])
end
```

## `C_UnitAuras.GetAuraDataBySlot(unit, slot [, buf])` / `UnitAuraBySlot(unit, slot)`

`GetAuraDataBySlot` returns the `AuraData` table for the aura that slot id
`slot` names on `unit`. It returns `nil` when the slot id no longer names an
aura. `UnitAuraBySlot` returns the same aura as the 16 positional values of
[`C_UnitAuras.UnitAura`](#c_unitaurasunitauraunit-index--filter), so it
allocates nothing. Get slot ids from `GetAuraSlots`. `buf` works as in
`GetAuraDataByIndex`.

```lua
local token, slot = C_UnitAuras.GetAuraSlots("player", "HELPFUL", 1)
if slot then
    local d = C_UnitAuras.GetAuraDataBySlot("player", slot)
    print(d.name, d.applications)
end
```

## `C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID [, buf])`

Returns the `AuraData` table for the aura on `unit` that has the instance
ID `auraInstanceID`. Returns `nil` when no aura on the unit has this ID.
An ID stops working when its aura goes off the unit.

If you give `buf`, the function writes the aura into `buf` and returns
`buf`. This form makes no new table. It is the correct form for a
[`UNIT_AURA_DELTA`](Events.md#unit_aura_delta-event) handler that reads each
changed ID. When the aura has no `sourceUnit` or `sourceGUID`, the
function sets that field of `buf` to `nil`. The other keys of `buf` do
not change.

```lua
local buf = {}
local d = C_UnitAuras.GetAuraDataByAuraInstanceID("target", id, buf)
if d then
    print(d.name, d.applications)
end
```

## `C_UnitAuras.GetUnitAuraBySpellID(unit, spellID [, buf])`

Searches `unit`'s auras for one whose `spellId` matches and returns
its `AuraData`, or `nil` if not found. The search includes buffs and
debuffs. If more than one aura matches, the function returns the aura in
the lowest slot. That aura is not necessarily your own.

```lua
-- Is the player blessed with Wisdom right now?
local d = C_UnitAuras.GetUnitAuraBySpellID("player", 25290)
if d then print("yes, with", d.applications, "stacks") end
```

`buf` works as in `GetAuraDataByIndex`.

## `C_UnitAuras.GetPlayerAuraBySpellID(spellID [, buf])`

Shorthand for `GetUnitAuraBySpellID("player", spellID)` — the most
common consumer pattern (WeakAuras-style aura tracking). `buf` works as in
`GetAuraDataByIndex`.

## `C_UnitAuras.GetAuraDataBySpellName(unit, spellName [, filter [, buf]])`

Searches `unit`'s auras for one whose locale-resolved `name` is
`spellName`. The name must match exactly, case included: `"inner fire"`
does not find Inner Fire. If more than one aura matches, your own aura
comes first. Returns the `AuraData` for that aura, or `nil` if no aura
matches.
Without a range token in the filter, the function searches buffs, then
debuffs.

```lua
local d = C_UnitAuras.GetAuraDataBySpellName("player", "Inner Fire")
if d then print(d.applications, "stacks of Inner Fire") end

-- restrict to debuffs:
local poison = C_UnitAuras.GetAuraDataBySpellName(
    "target", "Mind-numbing Poison", "HARMFUL")
```

Uses the same `name` field the other `C_UnitAuras.*` functions
populate (locale-applied `Spell.dbc` name). If the player is on
a non-English client, pass the localized name — addons that
hard-code English names should use `GetUnitAuraBySpellID`
instead for portability. `buf` works as in `GetAuraDataByIndex`.

## `C_UnitAuras.RegisterComboDuration(spellID, baseSeconds, maxSeconds)`

ClassicAPI extension — **you normally never call this**. Overrides the
combo-point duration data for one spellID, for servers whose values
differ from (or are missing in) the client's `SpellDuration.dbc`.
Returns `true` on success; re-registering a spellID replaces its entry.

Background: combo-point finishers (Rupture, Kidney Shot, Slice and
Dice, …) get their real duration computed **server-side** at cast time
as `base + (max − base) × comboPoints / 5`, and the server never sends
the result for debuffs the player puts on other units. ClassicAPI
therefore does the same computation automatically: it takes your combo
points at the moment of the cast and applies the same formula with the
spell's own `SpellDuration.dbc` values, so `duration`/
`expirationTime` in every `AuraData` are combo-accurate out of the box
— Rupture at 4 CP reads 14s, not the 6s base. Your duration talents
apply on top, in the server's order. No registration involved.

The override exists only for spells whose client DBC data is missing
or wrong on a specific server. The known case — Turtle's reworked Rip
(8s + 2s per combo point), whose SpellDuration row exists on the
server only — is built into ClassicAPI and gated on the client-data
bug itself: the fallback applies only while the client data has no
duration row for the spell (a condition unique to Rip on Turtle's
client; on a stock client Rip's duration resolves normally, and if Turtle ever ships the missing row, the DBC
takes over automatically). No realm detection involved. This function
is the escape hatch for *other* custom servers with the same class of
gap — call it from your own config or addon; a registered override
beats both the DBC and the built-in values.

## `C_UnitAuras.RegisterAuraDurationModifierByTrigger(triggerFamily, triggerSchool, affectedFamily, affectedFamilyFlags, affectedIcon, op [, valueSeconds [, requiredSpellID]])`

ClassicAPI extension for **server-side DoT-duration changes on another
unit that the client is never told about**. Returns `true` on success.

`expirationTime` for a debuff on another unit is computed when the client
sees the cast. When the server later changes that debuff's remaining
duration — a refresh, or a partial consume — the server tells **no**
observing caster. So the cached `expirationTime` would go stale.

The client *does* always see the **triggering** cast, though. Register a
rule and ClassicAPI applies the server's change to the cached aura when
that trigger lands:

| Arg | Meaning |
|-----|---------|
| `triggerFamily` | `SpellFamilyName` of the triggering cast (e.g. `6` priest). |
| `triggerSchool` | School index the trigger must be (`0` physical … `2` fire, `5` shadow, `6` arcane), or `< 0` for any. Matching by family + school covers a whole class of spells at once — every rank, plus server-added ones — rather than a named ability. |
| `affectedFamily` | `SpellFamilyName` of the affected aura (e.g. `5` warlock, `11` shaman, `6` priest). |
| `affectedFamilyFlags` | A `SpellFamilyFlags` bitmask; the affected aura matches if it overlaps. Family plus flag is rank-proof, so it covers every rank at once. Pass `0` to select on the icon alone. |
| `affectedIcon` | `SpellIconID` the affected aura must have, or `0` to match any. Give this when the aura has no `SpellFamilyFlags`, which is common for a server's custom spells. An icon is shared by a spell's whole rank ladder, so it stays rank-proof. |
| `op` | `"refresh"` (reset to full duration), `"reduce"` (subtract `valueSeconds`, removing the aura if it would go non-positive), `"set"` (to `valueSeconds`), `"remove"`. |
| `valueSeconds` | Amount for `reduce`/`set`; ignored otherwise. |
| `requiredSpellID` | A spell that the player must know, for example a talent rank. If the player does not know this spell when the trigger lands, the rule does nothing. The rule follows a talent change at once, with no new registration and no `/reload`. Omit it to apply the rule always. |

Give at least one of `affectedFamilyFlags` and `affectedIcon`. A rule with
neither would match every aura of the class, so it is rejected.

The rule only fires for the aura **cast by the same unit** as the trigger
(these mechanics act on the caster's own DoT), and a missed trigger does
not count.

Rules keyed to an **exact trigger spellID** (rather than a family + school
category) are built in. The built-in Turtle mods are Conflagrate shaving
3s off the caster's Immolate, Molten Blast refreshing the caster's Flame
Shock, Bestial Wrath stretching the pet's Scent of Blood to its own
length, and Carnage's roll-gated Rip/Rake refresh.

Your own talents that cast an aura at a 100% chance, such as Shadow
Weaving 5/5, do not need a rule. Each hit of an affected spell refreshes
the aura automatically. Refer to [Caster & timing](#caster--timing).

## `C_UnitAuras.GetUnitAuras(unit [, filter [, maxCount [, sortRule [, sortDirection [, buf]]]]])`

Returns an array of `AuraData` tables for the auras on `unit` that match
`filter`. Returns an empty array (`{}`) if the unit has no auras or does
not resolve.

- `filter` takes the same tokens as `GetAuraDataByIndex`. `HELPFUL` and
  `HARMFUL` select those ranges. A filter with neither token selects buffs
  and debuffs, so `"PLAYER"` gives all the auras that you cast.
- `sortRule` is an `Enum.UnitAuraSortRule` value. The default is
  `Unsorted`.
- `sortDirection` is an `Enum.UnitAuraSortDirection` value: `Normal` (the
  default) or `Reverse`. `Reverse` reverses the whole sorted list.
- `maxCount` limits the number of auras. The function applies it after it
  sorts the list.
- `buf` (ClassicAPI extension) is a table to fill and return instead of a
  new array. When an entry of `buf` is already a table, the function writes
  the aura into that table, as the `buf` of `GetAuraDataByIndex` does. It
  sets the entries after the last aura to `nil`. Thus a scan that gives the
  same `buf` each time makes no new tables while the number of auras stays
  the same.

| `Enum.UnitAuraSortRule` | Order |
|---|---|
| `Unsorted` (0) | Buffs, then debuffs, each in [aura order](#) |
| `Default` (1) | Your own auras, then auras you can apply, then the others |
| `BigDefensive` (2) | Auras that other casters cast, then your own auras. In each group, auras with no end come first, then the aura that ends last |
| `Expiration` (3) | Your own auras, then auras you can apply, then the others. In each group, the aura that ends first comes first, and auras with no end come last |
| `ExpirationOnly` (4) | The aura that ends first comes first. Auras with no end come last |
| `Name` (5) | Your own auras, then auras you can apply, then the others. In each group, by name |
| `NameOnly` (6) | By name |

"Your own auras" are the auras that you cast. The auras of your pet are not
included. Names compare without regard to case. If two names are equal in
that compare, their case decides the order. When two auras are equal under a
rule, the lower `auraInstanceID` comes first. A wrong `sortRule` or
`sortDirection` value causes an error.

```lua
for _, aura in ipairs(C_UnitAuras.GetUnitAuras("target", "HARMFUL|PLAYER", 5,
        Enum.UnitAuraSortRule.Expiration)) do
    print(aura.spellId, aura.expirationTime)
end
```

## `C_UnitAuras.GetUnitAuraInstanceIDs(unit [, filter [, maxCount [, sortRule [, sortDirection [, buf]]]]])`

Returns an array of the `auraInstanceID` values of the auras that
`GetUnitAuras` returns with the same arguments, in the same order. Only an
aura in the unit's aura list has an instance ID. Thus the array is empty
for a group member that is out of range. With `buf` (ClassicAPI extension),
the function writes the IDs into `buf`, sets the entries after the last ID
to `nil`, and returns `buf`.

## `C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, auraInstanceID, filter)`

Returns `true` when `filter` does not select the aura with the instance ID
`auraInstanceID` on `unit`. Also returns `true` when no aura on the unit
has this ID. The function reads `filter` as `GetUnitAuras` does: a filter
with no range token selects buffs and debuffs.

```lua
if not C_UnitAuras.IsAuraFilteredOutByInstanceID("target", id, "HARMFUL|PLAYER") then
    -- the aura is one of your debuffs
end
```

## `C_UnitAuras.GetAuraDispelTypeColor(dispelName)`

Returns a `{r, g, b, a}` table for the given dispel-type name,
matching FrameXML's `DebuffTypeColor` values:

| dispelName | r | g | b |
|---|---|---|---|
| `"Magic"` | 0.20 | 0.60 | 1.00 |
| `"Curse"` | 0.60 | 0.00 | 1.00 |
| `"Disease"` | 0.60 | 0.40 | 0.00 |
| `"Poison"` | 0.00 | 0.60 | 0.00 |
| `"Enrage"` | 1.00 | 0.55 | 0.00 |
| (anything else, including `""`) | 0.80 | 0 | 0 |

Returns a `ColorMixin` instance — the C
function `pcall`s Lua's `CreateColor(r, g, b, a)` (defined in
`!!!ClassicAPI/Util/Color.lua`) and returns whatever table it
builds. So the returned value carries the mixin methods
(`GetRGB`, `GenerateHexColorMarkup`, etc.) in addition to the
`.r/.g/.b/.a` fields. Falls back to a plain `{r,g,b,a}` table if
`CreateColor` isn't loaded yet (shouldn't happen — `!!!ClassicAPI`
loads first thanks to the triple-`!` prefix).
