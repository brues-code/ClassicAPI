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
