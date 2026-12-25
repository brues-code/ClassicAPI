# Input

The stock API has `IsShiftKeyDown` / `IsControlKeyDown` / `IsAltKeyDown`
but they only report "any shift/ctrl/alt" — there's no built-in way to
tell left from right. These seven functions add the missing distinction
plus an `IsModifierKeyDown()` rollup.

## `securecall(func, ...)` / `securecallfunction(func, ...)` / `securecallmethod(object, method, ...)` / `secureexecuterange(tbl, func, ...)`

Call a function so that an error in it does not stop the code that called
it. The error goes to the error handler (`geterrorhandler()`).

- `securecall(func, ...)` calls `func(...)` and returns its results.
  `func` can also be the name of a global function. After an error,
  `securecall` returns nothing.
- `securecallfunction(func, ...)` is the same, but `func` must be a
  function.
- `securecallmethod(object, method, ...)` calls
  `object[method](object, ...)` and returns its results. The lookup of
  `method` ignores the metatable of `object`. If `object` is not a table,
  or `method` is not a function, the error goes to the error handler.
- `secureexecuterange(tbl, func, ...)` calls `func(key, value, ...)` for
  each entry of `tbl`. After an error in one call, the other entries still
  run. It returns nothing.

```lua
print(securecall(math.max, 1, 9))   -- 9
secureexecuterange({10, 20}, function(key, value, extra)
    print(key, value, extra)
end, "x")
```

## `IsLeftShiftKeyDown()` / `IsRightShiftKeyDown()`
## `IsLeftControlKeyDown()` / `IsRightControlKeyDown()`
## `IsLeftAltKeyDown()` / `IsRightAltKeyDown()`

Each returns `1` when the corresponding key is physically down, `nil`
otherwise — matching the convention the stock `IsShiftKeyDown` etc.
use.

```lua
if IsLeftShiftKeyDown() and not IsRightShiftKeyDown() then
    -- left-shift-only binding
end
```

## `IsModifierKeyDown()`

Returns `1` if **any** of the six modifier keys is down, `nil`
otherwise. Equivalent to
`IsShiftKeyDown() or IsControlKeyDown() or IsAltKeyDown()` but in one
call.

## `IsMouseButtonDown([button])`

Returns `true` if the given mouse button is currently held, `false`
otherwise. With no argument (or `nil`), returns `true` if **any**
mouse button is held.

`button` is either a 1-based ID or a name string:

| ID  | Name |
|-----|------|
| `1` | `"LeftButton"` |
| `2` | `"RightButton"` |
| `3` | `"MiddleButton"` |
| `4` | `"Button4"` (XBUTTON1 / first side button) |
| `5` | `"Button5"` (XBUTTON2 / second side button) |

Unrecognized IDs / names return `false` (the named button just isn't
held — bad input doesn't fall through to the any-button check).

The state is the same state that the game uses for mouse input. When
the game window loses focus, no button stays held.

```lua
if IsMouseButtonDown("RightButton") then
    -- right-button-held bindings
end
```

## `GetMouseButtonName(button)`

Returns the name of a mouse button from its ID. The IDs are the same as
the IDs of [`IsMouseButtonDown`](#ismousebuttondownbutton): `1` gives
`"LeftButton"`, `2` gives `"RightButton"`, and `5` gives `"Button5"`.

The name is the same name that `OnClick` gets in `arg1` for that button.
An ID that is not a button gives `"UNKNOWN"`.

If `button` is a string that is not a number, the function returns this
string. If `button` is `nil` or another type, the function returns `nil`.

```lua
local name = GetMouseButtonName(3) -- "MiddleButton"
```

## `GetMouseButtonClicked()`

Returns the name of the mouse button that started the handler that is
now running. It works inside these handlers, on any frame:
`OnMouseDown`, `OnMouseUp`, `PreClick`, `OnClick`, `PostClick`, and
`OnDoubleClick`. At any other time it returns `nil`.

A helper function that the handler calls can also read the name.
`arg1` is not in scope there.

The name is one of `"LeftButton"`, `"MiddleButton"`, `"RightButton"`,
`"Button4"`, or `"Button5"`. A `Button:Click()` call with no argument
gives `"LeftButton"`. A `Button:Click(name)` call with any other name
gives `"UNKNOWN"`.

`OnDragStart` is not in the list above. In `OnDragStart` this function
returns `nil`, and `arg1` holds the button.

The name is valid only while the handler runs. A held mouse button does
not keep it set. If a handler clicks a
second button, the name of that inner click applies until the inner
handler ends. Then the outer name comes back.

```lua
button:SetScript("OnClick", function()
    if GetMouseButtonClicked() == "RightButton" then
        -- right-click behavior
    end
end)
```

## `GetCursorDelta()`

Returns how far the cursor moved since the last frame: `deltaX, deltaY`.
Both are `0` when the cursor did not move. The values are in the units of
`GetCursorPosition`, so the UI scale does not change them. To get a frame's
units, divide by `frame:GetEffectiveScale()`. All `OnUpdate` scripts in one
frame get the same values. The function also works at the login and
character-select screens.

```lua
f:SetScript("OnUpdate", function(self)
    local dx = GetCursorDelta()
    self.yaw = self.yaw + dx / self:GetEffectiveScale() * 0.01
end)
```

## `IsKeyDown(keyOrMouseName [, excludeBindingState])`

Returns `true` while the key or button is held, and `false` while it is
not. If the name is not a key or a button, it returns nil.

| Name | Key |
|------|-----|
| One character, for example `"A"`, `"1"` or `";"` | That key. Letters are upper case, so `"a"` is never held. |
| `"SPACE"`, `"ESCAPE"`, `"ENTER"`, `"BACKSPACE"`, `"TAB"`, `"LEFT"`, `"UP"`, `"RIGHT"`, `"DOWN"`, `"INSERT"`, `"DELETE"`, `"HOME"`, `"END"`, `"PAGEUP"`, `"PAGEDOWN"`, `"CAPSLOCK"`, `"NUMLOCK"`, `"PRINTSCREEN"` | That key. |
| `"NUMPAD0"` to `"NUMPAD9"`, `"NUMPADPLUS"`, `"NUMPADMINUS"`, `"NUMPADMULTIPLY"`, `"NUMPADDIVIDE"`, `"NUMPADDECIMAL"`, `"NUMPADEQUALS"` | The numpad key. |
| `"F1"` to `"F19"` | The function key. |
| `"LSHIFT"`, `"RSHIFT"`, `"LCTRL"`, `"RCTRL"`, `"LALT"`, `"RALT"` | One side of a modifier key. |
| `"LMETA"`, `"RMETA"`, `"OEMCOMMA"`, `"OEMPERIOD"`, `"OEM1"` to `"OEM8"` | Always `false`. |
| `"LeftButton"`, `"RightButton"`, `"MiddleButton"`, `"Button4"`, `"Button5"` | The mouse button. |
| `"PAD1"`, `"PADLSHOULDER"` and the other gamepad button keys | The button on the active gamepad. |

- The names ignore case, but not a one-character name or the `F` of a
  function key.
- `"SHIFT"`, `"CTRL"` and `"ALT"` return nil. Use the names with a side.
- A key with modifiers, for example `"SHIFT-A"`, returns nil.
- While a key binding runs, the modifiers that the binding was pressed
  with read as up (see
  [Modifier keys during a binding](Bindings.md#modifier-keys-during-a-binding)). With
  `excludeBindingState` `true`, they read as held.
- An argument that is not a string gives the error
  `Usage: IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`.

```lua
if IsKeyDown("PADLSHOULDER") then
    flyout:Show()
end
print(IsKeyDown("LSHIFT"), IsKeyDown("LeftButton"))
```

## `ToggleSit()`

Sits down or stands up, the same as `SitOrStand()`.

## `JumpOrAscendStart()` / `AscendStop()` / `SitStandOrDescendStart()` / `DescendStop()`

Swim up or down while a key is held.

- `JumpOrAscendStart()` jumps. Under water, it swims up until
  `AscendStop()`. At the surface, you jump out of the water.
- `SitStandOrDescendStart()` sits down or stands up. Under water, it swims
  down until `DescendStop()`.
- If you hold both, you do not move up or down.
- With no movement key, you move straight up or down. With the forward
  key, you move forward and up or down at 45 degrees. With the backward
  key, you move back and up or down at 45 degrees.
- When you release the key, or leave the water, your swimming pitch comes
  back.

The movement key bindings `JUMPORASCEND` and `SITSTANDORDESCEND` call the
functions. The binding calls the start function when the key goes down,
and the stop function when the key goes up. The `JUMP` and `SITORSTAND`
bindings do not change.

```lua
-- Bind a gamepad button to swim up
SetBinding("PAD1", "JUMPORASCEND")
```

## Interface style (`InputDeviceInterfaceStyle`, `C_InputInterfaceStyle.GetCurrentStyle()`)

The interface style is keyboard and mouse, or gamepad. A gamepad interface
addon reads the style to know which interface to build.

- The cvar `InputDeviceInterfaceStyle` holds the style as a value of
  `Enum.InputDeviceInterfaceType`: `0` (`Mkb`, keyboard and mouse) or `1`
  (`Gamepad`). The default is `0`. Other values are refused.
- `C_InputInterfaceStyle.GetCurrentStyle()` returns the style that the
  interface loaded with.
- In the world, a change of the cvar reloads the interface. `SetCVar`
  returns first, and the code after it runs. Then the interface reloads
  with the new style. A set to the current value does not reload.
- On the login screens, a change does not reload. The interface in the
  world loads with the new style.
- You can register the event `INPUT_DEVICE_INTERFACE_TRANSITION`
  (`newMode`, `oldMode`), but it never fires.

The "Enable Gamepad UI" checkbox on the Gamepad page of the ClassicAPI
options sets the cvar. `C_InputInterfaceStyle.GetCurrentStyle()` is
available on the login screen as well as in-game.

```lua
SetCVar("InputDeviceInterfaceStyle", Enum.InputDeviceInterfaceType.Gamepad)
-- the interface reloads, then:
C_InputInterfaceStyle.GetCurrentStyle()   -- 1
```
