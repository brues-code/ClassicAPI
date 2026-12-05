# AuraUtil

Helper library over [`C_UnitAuras`](UnitAuras.md). Its main purpose is
the allocation-free aura scan: the non-packed path builds no
table per aura, which matters under Lua's garbage collector when you scan many
units each frame.

## AuraUtil.ForEachAura

`AuraUtil.ForEachAura(unit, filter, batchSize, func [, usePackedAura])` calls
`func` for each aura on `unit` matching `filter`, in order, until `func` returns a
truthy value or the auras run out.

- Non-packed (default): `func` receives the 15 positional values of
  [`C_UnitAuras.UnitAuraBySlot`](UnitAuras.md#c_unitaurasgetauradatabyslotunit-slot--buf--unitaurabyslotunit-slot).
  No table is built per aura.
- `usePackedAura` true: `func` receives the `AuraData` table from
  `GetAuraDataBySlot`.

The scan fetches slot ids in batches through
[`C_UnitAuras.GetAuraSlots`](UnitAuras.md#c_unitaurasgetauraslotsunit--filter--maxslots--continuationtoken),
then reads each aura by slot id. So the cost grows with the aura count, not
with its square. `batchSize` sets how many slot ids one batch fetches. With
`nil`, one batch fetches all of them. The value never caps how many auras
`func` visits. A `batchSize` of `0` or less does nothing.

```lua
AuraUtil.ForEachAura("target", "HARMFUL", nil, function(name, icon, count)
    print(name, count)
end)
```

## AuraUtil.FindAura

`AuraUtil.FindAura(predicate, unit, filter [, arg1, arg2, arg3])` returns the
positional values of the first aura for which `predicate` returns truthy, or
`nil`. `predicate` receives the (up to three) caller arguments, then the aura's
positional values:

```lua
local function castByMe(_, _, _, name, icon, count, dispelType, duration, exp, source)
    return source == "player"
end
local name = AuraUtil.FindAura(castByMe, "target", "HARMFUL")
```

## AuraUtil.FindAuraByName

`AuraUtil.FindAuraByName(auraName, unit, filter)` returns the positional values of
the first aura whose name matches `auraName`, or `nil`. Names are localized and
not unique, so this returns the first match.

## AuraUtil.UnpackAuraData

`AuraUtil.UnpackAuraData(auraData)` returns an `AuraData` table's fields as 15
positional values in the classic `UnitAura` order, or `nil` when `auraData` is
`nil`. (Position 13 is the table's `isFromPlayerOrPlayerPet`.)
