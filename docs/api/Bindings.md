# Bindings

Key bindings that cast a spell, use an item, run a macro or click a button;
temporary override bindings; and modified clicks.

## Direct-action bindings

| Function | Command it binds |
|----------|------------------|
| `ok = SetBindingSpell(key, spell)` | `"SPELL " .. spell` |
| `ok = SetBindingItem(key, item)` | `"ITEM " .. item` |
| `ok = SetBindingMacro(key, macro)` | `"MACRO " .. macro` |
| `ok = SetBindingClick(key, buttonName [, mouseButton])` | `"CLICK " .. buttonName .. ":" .. (mouseButton or "LeftButton")` |

Each function binds `key` in the current binding set, as `SetBinding` does.
It returns `1` when the binding changed, else `nil`, and fires
`UPDATE_BINDINGS`. Call `SaveBindings` to keep the change.

A key bound to one of these commands does this:

| Command | When | What |
|---------|------|------|
| `SPELL name` | Key release | Casts the spell from your spellbook. |
| `ITEM name` | Key release | Uses the item with that name that you carry. |
| `MACRO macro` | Key release | Runs the macro. A number is a macro index; other text is a macro name. |
| `CLICK name:button` | Key press and key release | Sends the frame a mouse down on press and a mouse up on release. |

`SPELL` and `ITEM` cast at you when the `SELFCAST` modified click is held,
and at your focus when `FOCUSCAST` is held. Otherwise they use your target.

For `CLICK`, a button acts as if it was clicked with the mouse. It clicks
on press when it is registered for any `...Down` click, and on release when
it is registered for any `...Up` click. Its pushed look, `OnMouseDown`,
`OnMouseUp`, `PreClick`, `OnClick`, `PostClick` and `OnDoubleClick` all run.
The cursor does not have to be over the button.

`RunBinding` does not run these four commands.

## Modifier keys during a binding

While a `SPELL`, `ITEM`, `MACRO` or `CLICK` binding runs, the modifier keys
that are part of its key do not count as held. For a binding on `ALT-1`:

- `IsAltKeyDown()`, `IsLeftAltKeyDown()` and the other modifier functions
  return `nil` for ALT.
- `IsModifiedClick("SELFCAST")` is false when SELFCAST is ALT, so the binding
  does not cast at you.
- `[mod:alt]` does not pass.

A binding that runs Lua sees the modifier keys that are held. A handler
for `SHIFT-E` gets `1` from `IsShiftKeyDown()`.

## Override bindings

```lua
SetOverrideBinding(owner, isPriority, key [, command])
SetOverrideBindingSpell(owner, isPriority, key, spell)
SetOverrideBindingItem(owner, isPriority, key, item)
SetOverrideBindingMacro(owner, isPriority, key, macro)
SetOverrideBindingClick(owner, isPriority, key, buttonName [, mouseButton])
ClearOverrideBindings(owner)
```

An override binding replaces the saved binding of `key` until it is
removed. It is never saved.

- `owner` must be a frame.
- `isPriority` is any value. A true value makes a priority override.
- `key` is matched without regard to case. Write the modifiers in the order
  the game uses: `ALT-CTRL-SHIFT-X`.
- A `command` of `nil` or `""` removes the owner's override for `key`.
- `ClearOverrideBindings(owner)` removes all of the owner's overrides.

For each key, the newest priority override wins. With no priority override,
the newest normal override wins. With no override, the saved binding is
used. When you remove an override, the next one is used again.

Overrides also apply to keys with fewer modifiers. See
[Keys with modifiers](#keys-with-modifiers).

All overrides are removed on `/reload` and logout.

## `GetBindingAction(key [, checkOverride [, context]])`

Returns the command bound to `key`. With `checkOverride` true, an override
binding is returned first when one is active.

With a `context` other than `None`, the function returns the command that
`key` has in that context, or `""`. See [Binding contexts](#binding-contexts).

## Keys with modifiers

If a key with modifiers has no binding, the game tries the same key with
fewer modifiers. The game uses the first key in the list that has a binding.

| Key pressed | Keys that the game tries, in this order |
|-------------|------------------------------------------|
| `SHIFT-1` | `SHIFT-1`, `1` |
| `ALT-SHIFT-1` | `ALT-SHIFT-1`, `SHIFT-1`, `ALT-1`, `1` |
| `ALT-CTRL-SHIFT-1` | `ALT-CTRL-SHIFT-1`, `CTRL-SHIFT-1`, `ALT-SHIFT-1`, `ALT-CTRL-1`, `SHIFT-1`, `CTRL-1`, `ALT-1`, `1` |

For each key, the game uses an override before the saved binding. The game
ignores a binding to a command that does not exist, and tries the next key.

A modifier that is not part of the matched key counts as held. For example,
`ALT-SHIFT-1` runs the binding on `ALT-1`. In that binding, `IsShiftKeyDown()`
returns `1` and `[mod:shift]` passes.

## `GetBindingByKey(key)`

Returns the command that a press of `key` runs, or `nil`. It uses the order
in [Keys with modifiers](#keys-with-modifiers), and includes overrides.

## Function keys F13 to F24

The keys F13 to F24 work like F1 to F12. You can bind them with
`SetBinding`, in the key binding window, or as override bindings. A binding
can use modifiers, for example `CTRL-F13`. `OnKeyDown` and `OnKeyUp` scripts
get the key name, for example `"F15"`.

Most keyboards do not have these keys. Macro tools and some gaming keyboards
can send them.

## Modified clicks

A modified click is an action that is active while a set of modifier keys,
and optionally a mouse button, is held.

```lua
IsModifiedClick([action])            -- 1 or nil
GetModifiedClick(action)             -- "ALT", "SHIFT-BUTTON1", "NONE", ...
SetModifiedClick(action, binding)
GetNumModifiedClickActions()
GetModifiedClickAction(index)
```

- `IsModifiedClick(action)` returns `1` when the action's keys are held. It
  also takes modifier names: `IsModifiedClick("SHIFT")`,
  `IsModifiedClick("LCTRL")`. With no argument, it returns `1` when any
  modifier key is held.
- `SetModifiedClick` changes the current binding set. Call `SaveBindings` to
  keep the change. `binding` is modifier names joined with `-`, optionally
  followed by `BUTTON1` to `BUTTON5`, or `"NONE"`. An unknown action or
  binding raises an error.
- A `<ModifiedClick action="NAME" default="BINDING"/>` line in an addon's
  `Bindings.xml` adds an action.

The actions and their defaults:

| Action | Default |
|--------|---------|
| `SELFCAST` | `ALT` |
| `FOCUSCAST` | `NONE` |
| `MOUSEOVERCAST` | `NONE` |
| `AUTOLOOTTOGGLE` | `SHIFT` |
| `MAILAUTOLOOTTOGGLE` | `SHIFT` |
| `STICKYCAMERA` | `CTRL` |
| `CHATLINK` | `SHIFT-BUTTON1` |
| `DRESSUP` | `CTRL-BUTTON1` |
| `SOCKETITEM` | `SHIFT-BUTTON2` |
| `SPLITSTACK` | `SHIFT` |
| `PICKUPACTION` | `SHIFT` |
| `PICKUPITEM` | `SHIFT` |
| `COMPAREITEMS` | `SHIFT` |
| `OPENALLBAGS` | `SHIFT` |
| `QUESTWATCHTOGGLE` | `SHIFT` |
| `TOKENWATCHTOGGLE` | `SHIFT` |
| `SHOWITEMFLYOUT` | `ALT` |
| `SHOWMULTICASTFLYOUT` | `ALT` |
| `TRADESEARCHADD` | `SHIFT` |

The `[mod:...]` macro condition takes the same values as `IsModifiedClick`:
`[mod:shift]`, `[mod:lctrl]`, `[mod:SELFCAST]`.

## `ActionButtonUseKeyDown`

A setting for the action-bar key bindings (main bar, side bars, pet bar).
`1` uses the action when the key is pressed. `0` (the default) uses it when
the key is released.

```
/console ActionButtonUseKeyDown 1
```

## Predefined focus bindings (`FOCUSTARGET` / `TARGETFOCUS`)

Two key bindings appear in the keybind UI (`Esc` → Key Bindings)
under the **Targeting Functions** group, between `PETATTACK` and the
Interface section:

| Binding | Lua action | Use |
|---------|------------|-----|
| `FOCUSTARGET` | `FocusUnit("target")` | Pin current target as focus |
| `TARGETFOCUS` | `TargetUnit("focus")` | Switch target to the focus |

No default key — assign one in the keybind UI like any other binding.
The two together give you a quick "set focus → swap to focus" loop
common in PvP / heal-tank-while-killing-add scenarios.

The two bindings show in the TARGETING block of the keybind list, not at
the bottom.


## `Enum.BindingSet`

The sets of key bindings, for `LoadBindings`, `SaveBindings` and
`GetCurrentBindingSet`.

| Field | Value |
|---|---|
| `Default` | 0 |
| `Account` | 1 |
| `Character` | 2 |
| `Current` | 3 |

`GetCurrentBindingSet()` returns `Account` or `Character`.

## `C_KeyBindings.GetBindingIndex(action)`

Returns the index of the binding for `action`, the index that
`GetBinding(index)` takes. Returns `nil` when no binding has that action.

```lua
local index = C_KeyBindings.GetBindingIndex("INTERACTTARGET")
local action, key1, key2 = GetBinding(index)
```

## Binding contexts

A binding context is a group of key bindings for one game mode. A key can
have one command in each context. When a context is active, its bindings
come before the bindings that have no context.

An addon gives a command a context with the `bindingContext` attribute in
`Bindings.xml`:

```xml
<Binding name="MYADDON_ACTION" bindingContext="GamepadModeInGameCore">
	MyAddon_Action();
</Binding>
```

The value is a name from `Enum.BindingContext`, in any case. A command
without the attribute, or with an unknown name, has the context `None`.

| `Enum.BindingContext` field | Value |
|---|---|
| `None` | 0 |
| `HousingEditor` | 1 |
| `HousingEditorBasicDecorMode` | 2 |
| `HousingEditorExpertDecorMode` | 3 |
| `HousingEditorCustomizeMode` | 4 |
| `HousingEditorCleanupMode` | 5 |
| `HousingEditorLayoutMode` | 6 |
| `HousingEditorBasicAndExpertDecorMode` | 7 |
| `HousingEditorExteriorCustomizationMode` | 8 |
| `GamepadModeInGameCore` | 9 |

```lua
C_KeyBindings.ActivateBindingContext(context)
C_KeyBindings.DeactivateBindingContext(context)
local isActive = C_KeyBindings.IsBindingContextActive(context)
local context = C_KeyBindings.GetBindingContextForAction(action)
```

- After each login and `/reload`, only `None` is active. Activating or
  deactivating a context sends no event.
- A context number that is not in `Enum.BindingContext` raises an error.
- `GetBindingContextForAction` returns the context of the command. It
  returns `0` (`None`) for a command without a context and for an unknown
  command.

When you press a key, the game examines the active contexts in this order:
8, 6, 5, 4, 3, 2, 7, 1, 9. The first context that has a command on the key
runs that command. If no active context has a command on the key, the
binding without a context runs. If the command found does not exist, the key
has no binding.

The binding functions work with contexts:

- `SetBinding(key, command)` puts the binding in the context of the command.
  The binding does not replace the bindings of the key in other contexts.
- `SetBinding(key, command, context)` sets the binding only if `context` is
  the context of the command.
- `SetBinding(key, nil, context)` removes the binding of the key in that
  context. `SetBinding(key)` removes only the binding without a context.
- `GetBindingKey(command)` and `GetBinding(index)` return the keys of the
  command in its own context.
- `SaveBindings` and `LoadBindings` save and load the bindings of all
  contexts.

## `C_KeyBindings.GetCustomBindingType(bindingIndex)`

Returns `nil`. The client has no custom binding types.
