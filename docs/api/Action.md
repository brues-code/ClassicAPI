# Action

## `GetActionInfo(slot)`

Returns the action descriptor for a 1-based action-bar slot, in the
shape `actionType, id, subType`. Returns nothing when the slot is empty.

```lua
local actionType, id, subType = GetActionInfo(1)
```

| Slot contents             | Returns                            |
|---------------------------|------------------------------------|
| empty                     | nothing                            |
| spell                     | `"spell", spellID, "spell"`        |
| macro                     | `"macro", macroSlot`               |
| item                      | `"item", itemID`                   |
| equipment set             | `"equipmentset", setName`          |

A button whose macro no longer exists also returns nothing.

The third return is always `"spell"` for a spell. Pet-bar actions are
not in this table. Use `PetHasActionBar` and the pet-action functions for
pet slots.

## `IsItemAction(slot)`

Returns 1 if the 1-based action-bar slot holds an item. Otherwise it
returns nil. A slot that is not in the range 1 to 120 also returns nil.

```lua
if IsItemAction(1) then
    print("Slot 1 holds an item.")
end
```

## `HasBonusActionBar()`

Returns 1 while a bonus action bar is active. Otherwise it returns nil.
A stance, a form or stealth can give a bonus bar. `GetBonusBarOffset()`
gives the number of the bar.

```lua
if HasBonusActionBar() then
    print("Bonus bar", GetBonusBarOffset())
end
```

## `C_ActionBar.ShouldShowKeyring()`

Returns `true`. The client always has a keyring. When this value is true,
bag code includes the keyring (`KEYRING_CONTAINER`).

```lua
if C_ActionBar.ShouldShowKeyring() then
    ItemUtil.IterateBagSlots(KEYRING_CONTAINER, callback)
end
```

## `C_ActionBar.EnableActionRangeCheck(slot, enable)`

Starts or stops the range check of a 1-based action-bar slot for
[`ACTION_RANGE_CHECK_UPDATE`](Events.md#action_range_check_update-event). A slot
that is not in the range 1 to 120 is ignored.

The client counts the calls for each slot. Each call with `enable` set to
`true` adds one. Each call with `enable` set to `false` removes one. The
client checks the slot while its count is more than zero. Thus, if two
buttons show the same slot, each button can enable and disable the slot
for itself.

After each call with `enable` set to `true`, the next check of the slot
fires the event, also if the state did not change. This gives a new
button the current state of its slot. You do not have to call
`IsActionInRange` when you show a button.

A `/reload` sets the count of all slots to zero.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ACTION_RANGE_CHECK_UPDATE")
f:SetScript("OnEvent", function()
    print("Slot", arg1, arg3 and (arg2 and "in range" or "out of range") or "no range check")
end)
C_ActionBar.EnableActionRangeCheck(1, true)
```

## `C_ActionBar.GetSpell(actionID)`

Returns the ID of the spell that a 1-based action-bar slot casts. The
answer depends on what the slot holds:

- A spell gives its own spell ID.
- A macro gives the spell that its button shows. The button uses this
  spell for its cooldown, usable state and range.
- An item gives the spell that the item casts when you use it.

If the slot is empty, has no spell, or is not in the range 1 to 120, the
function returns `0`. If the client does not have the data of an item yet,
the function also returns `0` for that item.

```lua
local actionType, id = GetActionInfo(1)
if actionType == "item" then
    id = C_ActionBar.GetSpell(1)
end
```

## `C_ActionBar.GetActionLossOfControlCooldownInfo(actionID)` / `C_ActionBar.GetActionLossOfControlCooldownDuration(actionID)`

The loss-of-control block of the spell in an action slot, in the same forms as
[`C_Spell.GetSpellLossOfControlCooldownInfo`](Spell.md#c_spellgetspelllossofcontrolcooldowninfospellidentifier--c_spellgetspelllossofcontrolcooldowndurationspellidentifier--getspelllossofcontrolcooldownspell)
and `C_Spell.GetSpellLossOfControlCooldownDuration`. The spell of the slot is
the one that [`C_ActionBar.GetSpell`](#c_actionbargetspellactionid) returns.
For a slot outside 1 to 120, the functions return nothing. A slot with no
spell gives a table with no block. `GetActionLossOfControlCooldownInfo` takes
the same `buf` second argument as the spell form (ClassicAPI extension).

## `C_ActionBar.GetItemActionOnEquipSpellID(actionID)`

Returns the ID of the spell that the item of a 1-based action-bar slot
gives while you wear it. The item is the item in the slot, or the item that
a macro in the slot shows.

If the slot has no item, or the item has no such spell, the function
returns nil. If the client does not have the data of the item yet, the
function also returns nil.

```lua
local spellID = C_ActionBar.GetItemActionOnEquipSpellID(1)
if spellID then
    print("Equip effect", GetSpellInfo(spellID))
end
```

## `IsStackableAction(slot)` / `C_ActionBar.IsStackableAction(actionID)`

Tells if the item of a 1-based action-bar slot stacks. The item is the item
in the slot, or the item that a macro in the slot shows. A potion stacks.
A sword does not stack.

`IsStackableAction` returns 1 or nil. `C_ActionBar.IsStackableAction`
returns `true` or `false`. A slot without an item gives nil or `false`.

```lua
if C_ActionBar.IsStackableAction(1) then
    print("Count", GetActionCount(1))
end
```

## `C_ActionBar.IsMacroActionWithShowTooltip(actionID)`

Returns `true` if a 1-based action-bar slot holds a macro with a
`#showtooltip` line. A macro with only `#show` gives `false`. Any other
slot gives `false`.

```lua
if C_ActionBar.IsMacroActionWithShowTooltip(1) then
    print("The button shows the tooltip of the macro spell or item")
end
```

## `C_ActionBar.FindSpellActionButtons(spell [, setToSearch])`

Returns a table of the 1-based action-bar slots that hold a spell. If no
slot holds the spell, the function returns nothing.

`spell` is a spell ID, a spell link, or the name of a spell in your
spellbook. A name gives the highest rank that you know.

A slot counts only when it holds the spell itself. A macro or an item that
casts the spell does not count. Each rank is a different spell. Thus, a
slot with Fireball rank 11 does not count for Fireball rank 10.

`setToSearch` is a value of [`Enum.ActionBarSet`](#enumactionbarset). The default is
`Enum.ActionBarSet.All`. The client has only the `Mkb` set of slots. Thus,
`Enum.ActionBarSet.Gamepad` finds no slot.

```lua
local slots = C_ActionBar.FindSpellActionButtons(133)
if slots then
    for _, slot in ipairs(slots) do
        print("Fireball on slot", slot)
    end
end
```

## `C_ActionBar.HasSpellActionButtons(spell [, setToSearch])`

Returns `true` if one or more action-bar slots hold a spell. The function
uses the same rules as
[`FindSpellActionButtons`](#c_actionbarfindspellactionbuttonsspell--settosearch).

```lua
print(C_ActionBar.HasSpellActionButtons("Fireball"))
```

## `C_ActionBar.IsOnBarOrSpecialBar(spell [, setToSearch])`

Returns `true` if a spell is on an action-bar slot, on the shapeshift bar,
or on the pet bar. The action-bar slots use the same rules as
[`FindSpellActionButtons`](#c_actionbarfindspellactionbuttonsspell--settosearch).
`setToSearch` has an effect only on the action-bar slots.

The shapeshift bar holds stances, forms, auras and stealth. The pet bar
counts only while you have a pet bar.

```lua
-- Bear Form is on the shapeshift bar.
print(C_ActionBar.IsOnBarOrSpecialBar(5487))
```

## `Enum.ActionBarSet`

The sets of action-bar slots, for `setToSearch`.

| Field | Value |
|---|---|
| `None` | 0 |
| `Mkb` | 1 |
| `Gamepad` | 2 |
| `All` | 3 |

All 120 action-bar slots are in the `Mkb` set. No slot is in the `Gamepad`
set.
