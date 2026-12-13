# AutoLoot

Auto-loot takes the money and all items when the loot window opens. The
`autoLootDefault` setting and the `AUTOLOOTTOGGLE` modified click (Shift by
default) control it. When the modifier is held, you get the opposite of the
setting.

These actions use auto-loot:

- A right-click on a corpse, an object, or a gathering node.
- `InteractUnit` and `C_PlayerInteractionManager.InteractUnit`.
- An item that you open from a bag.

These spells also use auto-loot when you cast them:

- Pick Pocket and Skinning. The setting alone controls them. The modifier
  has no effect.
- Disenchant. It takes the loot automatically only when the setting is on
  and you do not hold the modifier.

When you right-click a corpse to skin it, the right-click rules above apply.

## `autoLootDefault`

A setting. At `1`, the loot is taken automatically, and the modifier opens
the loot window. At `0`, the loot window opens, and the modifier takes the
loot automatically. The default is the behavior of your client before you
change the setting: `1` on a client that loots automatically without
Shift, else `0`.

```
/console autoLootDefault 1
```

You can also change it in the Settings window, under Bags and Items.

## SuperWoW's `SetAutoloot`

An addon can control auto-loot with the `SetAutoloot` function of SuperWoW.
After an addon calls `SetAutoloot` with a value, that value controls all of
the actions and spells above. The addon does its own test for Shift.
`autoLootDefault`, the `AUTOLOOTTOGGLE` modifier, and
`C_AutoLoot.SetUseAutoLootToggle` then have no effect. `SetAutoloot()` with
no value only reads the value, and does not change who controls auto-loot.

Until an addon calls `SetAutoloot` with a value, the rules above apply.
After a reload, the rules above apply until the addon calls `SetAutoloot`
again.

On a client that loots automatically without Shift, the value has the
opposite meaning. `1` opens the loot window, and `0` takes the loot
automatically. On such a client, when the value is `1`, Pick Pocket,
Skinning, Disenchant, lock loot, and insignia loot still take the loot
automatically.

## `C_AutoLoot.SetUseAutoLootToggle(useAutoLootToggle)`

Sets whether the actions above take the loot automatically. This value
replaces `autoLootDefault` until the next call. `true` takes the loot
automatically. `false` opens the loot window. The `AUTOLOOTTOGGLE` modifier
still gives the opposite. A reload removes the value, and `autoLootDefault`
decides again.

```lua
-- A tap follows autoLootDefault. A hold does the opposite.
local function InteractTapOrHold(unit, isHold)
    local onTap = GetCVar("autoLootDefault") == "1"
    C_AutoLoot.SetUseAutoLootToggle(onTap ~= isHold)
    C_PlayerInteractionManager.InteractUnit(unit)
    C_AutoLoot.SetUseAutoLootToggle(onTap)
end
```
