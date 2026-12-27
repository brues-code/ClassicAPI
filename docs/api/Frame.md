# Frame

Region/Frame method backports. Addon ports routinely call these methods
unconditionally — they're the C-level frame surface addons take for
granted. This section is that surface. Methods on the Region base,
such as `SetSize` and `GetSize`, work on frames, buttons, textures, and
fontstrings alike. UI-scale conversion and type checks are the same as
in the stock methods.

## `region:SetPoint("point")` (one-argument form)

The stock `SetPoint` parser accepts every call shape —
`(point, region)`, `(point, region, relativePoint [, x, y])`,
`(point, x, y)`, even an explicit `nil` region — **except** the bare
one-argument form, which raises the usage error (a fully-omitted third
argument fails its type validation). ClassicAPI accepts
`region:SetPoint("RIGHT")` and treats it as `(point, 0, 0)` — the
parent-relative form (anchor to the parent's same
point, zero offsets).

## `region:SetSize(width, height)` / `region:GetSize([ignoreRect])`

The combined setter/getter for `SetWidth`+`SetHeight` /
`GetWidth`+`GetHeight`. Works on any region type — frames, buttons,
textures (including engine-created ones like
`button:GetNormalTexture()`), fontstrings. `ignoreRect` has the same
effect as on `GetWidth` and `GetHeight`.

## `region:GetWidth([ignoreRect])` / `region:GetHeight([ignoreRect])`

Returns the width or the height of the region. A region with no set size
returns the size that its anchors give it, multiplied by the effective
scale of the region. Thus the value changes with the UI scale. If
`ignoreRect` is true, the method returns only the set size, which is 0 for
a region with no set size.

`GetUnscaledWidth` and `GetUnscaledHeight` return the size in the same
units as `GetTop` and `GetBottom`.

```lua
-- f has an effective scale of 0.75
local f = CreateFrame("Frame", nil, UIParent)
f:SetPoint("TOPLEFT", UIParent, "TOPLEFT", 0, 0)
f:SetPoint("BOTTOMLEFT", UIParent, "TOPLEFT", 0, -160)
f:GetTop() - f:GetBottom()  -- 160
f:GetHeight()               -- 120
f:GetHeight(true)           -- 0
```

## `region:GetUnscaledWidth([ignoreRect])` / `region:GetUnscaledHeight([ignoreRect])` / `region:GetUnscaledSize([ignoreRect])`

These methods return the width, the height, or both, of the region. A region with no set
size returns the size that its anchors give it, in the same units as
`GetTop` and `GetBottom`. This value is the same at every UI scale. A
region with a set size returns that size, as `GetWidth` and `GetHeight`
do. `ignoreRect` has the same effect as on `GetWidth` and `GetHeight`.
Works on any region type. This is a ClassicAPI extension.

If you set the size or position of a region from the size of another
region, use these methods.

```lua
-- the same f as in the GetHeight example
f:GetUnscaledHeight()       -- 160
f:GetUnscaledSize()         -- <width>, 160
f:GetUnscaledHeight(true)   -- 0
```

## `region:GetScale()` / `region:GetEffectiveScale()`

Frames have these methods by default. Textures and font strings have them
too. A texture or a font string has no scale of its own, so `GetScale`
returns 1. `GetEffectiveScale` returns the effective scale of the frame
that owns the region.

## `region:IsMouseOver([topOffset, bottomOffset, leftOffset, rightOffset])`

`true` when the mouse cursor is within the region's rectangle, `false`
otherwise. The four optional offsets shift the corresponding edge before
the test (added to that edge: positive `topOffset` / `rightOffset` and
negative `bottomOffset` / `leftOffset` enlarge the hit area). Registered
on the Region base, so it works on any
region type — frames, buttons, textures, fontstrings.

The test uses the scale of the region. A cursor exactly on an edge is
outside the rectangle. A region with no position or no size returns
`false`.

```lua
ItemRefTooltip:IsMouseOver()                 -- true while hovering the tooltip
Minimap:IsMouseOver(20, -20, -20, 20)        -- true within a 20px halo around it
```

## `region:GetRect()`

Returns the region's `left, bottom, width, height` in one call (the
combined form of `GetLeft`+`GetBottom`+`GetUnscaledWidth`+`GetUnscaledHeight`).
Thus all four values use the same units. On the Region base — works on any
region type. Returns nothing for a region with no resolved rect
(unpositioned).

```lua
UIParent:GetRect()   -- 0, 0, <screenWidth>, <screenHeight>
Minimap:GetRect()    -- <left>, <bottom>, 140, 140
```

## `region:GetScaledRect()`

Returns the same four values as `GetRect`, multiplied by the effective
scale of the region. The values are in screen units, so you can compare
the rects of regions that have different scales. Returns nothing for a
region with no position.

## `region:IsRectValid()`

Returns true when the anchors and the size of the region give it a
position. Returns false otherwise, for example for a region with no
anchors. If this method returns true, `GetLeft` and `GetRect` return
numbers.

```lua
local f = CreateFrame("Frame")
f:SetSize(10, 10)
f:IsRectValid()          -- false
f:SetPoint("CENTER")
f:IsRectValid()          -- true
```

## `region:GetPoint([index])`

Returns the anchor at `index` (1 when omitted) as `point, relativeTo,
relativePoint, x, y`. The anchors are in point order, from `TOPLEFT` to
`BOTTOMRIGHT`. The method returns nothing when there is no such anchor.

```lua
local point, relativeTo, relativePoint, x, y = MyFrame:GetPoint(1)
```

`relativeTo` is nil when the anchor is relative to the screen. A frame with
no parent gets this anchor from `SetPoint` without a `relativeTo`, and from
XML anchors without one. An anchor that has no relative frame at all, not
even the screen, returns only `point, x, y`.

## `region:GetPointByName(point)`

Returns the anchor of the region at `point` (for example `"TOPLEFT"`), with
the same values as `GetPoint`. Returns nothing when the region has no
anchor at that point.

```lua
local point, relativeTo, relativePoint, x, y = MyFrame:GetPointByName("TOPLEFT")
```

## `region:AdjustPointsOffset(x, y)` / `region:ClearPointsOffset()`

`AdjustPointsOffset` adds `x` and `y` to the offset of each anchor of the
region. `ClearPointsOffset` sets the offset of each anchor to 0. Each
anchor keeps its point, its relative region and its relative point.

```lua
t:SetPoint("CENTER", 5, 7)
t:AdjustPointsOffset(1, -1)   -- the anchor is now ("CENTER", 6, 6)
t:ClearPointsOffset()         -- the anchor is now ("CENTER", 0, 0)
```

`ClearPointsOffset` does not undo `AdjustPointsOffset`. It removes all of
the offset, also the offset that `SetPoint` gave.

## `region:ClearPoint(point)`

Removes the anchor of the region at `point`. The other anchors stay. The
region does not move until its anchors or its size change again, the same
as after `ClearAllPoints`.

```lua
MyFrame:ClearPoint("BOTTOMRIGHT")
MyFrame:SetPoint("BOTTOMRIGHT", OtherFrame, "BOTTOMRIGHT")
```

## `region:IsDragging()`

`true` while the region is the frame currently being moved or resized by
the mouse — i.e. after `StartMoving`/`StartSizing` and before
`StopMovingOrSizing` — `false` otherwise. On the Region base; non-frame regions (textures,
fontstrings) always report `false`, since only frames can be dragged.

```lua
-- in a frame's OnUpdate while the user drags it:
if self:IsDragging() then ... end
```

## `region:GetDebugName([preferParentKey])`

Returns the name that the debug tools show for a region.

```lua
local f = CreateFrame("Frame", "SomeFrame", UIParent)
f.Icon = f:CreateTexture()
print(f:GetDebugName())                 -- "SomeFrame"
print(f.Icon:GetDebugName())            -- "SomeFrame.Icon"
print(f:CreateTexture():GetDebugName()) -- "SomeFrame.1a2b3c4d"
print(CreateFrame("Frame"):GetDebugName()) -- "5e6f7a8b"
```

- A region with a global name returns that name.
- A region with no name returns the debug name of its parent, a dot, and
  the key that holds the region in the parent's table.
- If more than one key holds the region, a key that starts with a capital
  letter (A to Z) is used before the other keys.
- If no key in the parent holds the region, the address of the region (in
  hex) replaces the key.
- A region with no name and no parent returns its address.
- If `preferParentKey` is `true`, the parent-key form comes before the
  global name, at each level of the chain. If no key holds a named region,
  the result is the debug name of its parent, a comma, and the global name
  (`"SomeFrame, OtherName"`).
- Animation groups, animations, control points and model scene actors also
  have this method. Their parent is the object that `:GetParent()` returns.

## `region:GetParentKey()` / `region:SetParentKey(parentKey[, clearOtherKeys])` / `region:ClearParentKey()`

Gets, sets or removes the key under which the parent of a region holds the
region in its table.

```lua
local f = CreateFrame("Frame", "SomeFrame", UIParent)
local t = f:CreateTexture()
t:SetParentKey("Icon")
print(f.Icon == t, t:GetParentKey()) -- true  Icon
t:SetParentKey("Glow", true)
print(f.Icon, t:GetParentKey())      -- nil  Glow
t:ClearParentKey()
print(f.Glow, t:GetParentKey())      -- nil  nil
```

- `GetParentKey` returns the key in the table of the parent that holds the
  region. If no key holds the region, or the region has no parent, it
  returns `nil`.
- If more than one key holds the region, `GetParentKey` returns a key that
  starts with a capital letter (A to Z) before the other keys.
- `SetParentKey` sets `parent[parentKey] = region`. A `__newindex`
  metamethod on the parent runs. A number for `parentKey` becomes a string.
- Old keys stay in the table of the parent. If `clearOtherKeys` is `true`,
  `SetParentKey` first removes all the keys that hold the region.
- If `parentKey` is an empty string, or the region has no parent,
  `SetParentKey` does not set a key.
- `ClearParentKey` removes all the string keys that hold the region. The
  entries that `parentArray` adds stay.
- `SetParent` does not move the key. After a region gets a new parent, the
  old parent still holds it, and `GetParentKey` looks only in the new parent.
- Animation groups, animations, control points and model scene actors also
  have these methods. Their parent is the object that `:GetParent()` returns.

## `region:SetToDefaults()`

Puts a frame, a texture or a font string back in the state it has when it
is first made with no template. Use it to reuse a frame from a pool.

The state that the template, `CreateFontString` or the frame type gave the
object is also removed:

- A frame loses its anchors, size, scripts, attributes, mouse input and
  pass-through buttons. Its alpha and scale become 1, its frame strata
  becomes `MEDIUM` and its frame level becomes one more than the level of its
  parent. The draw layers `BACKGROUND` to `OVERLAY` are on and `HIGHLIGHT` is
  off. A movable or resizable frame is no longer user-placed. The frame is
  shown.
- A button also loses its text, its font objects and its highlight lock. It
  is enabled and in the `NORMAL` state. It is registered for `LeftButtonUp`
  clicks and for `AnyUp` and `AnyDown` with `RegisterForMouse`. Its normal,
  pushed, disabled and highlight textures stay, but they show no image. It
  has no mouse input, but a new button has mouse input. A check button is
  not checked.
- A status bar becomes horizontal with the `STANDARD` fill style, a range of
  0 to 1, a value of 0 and a white bar. A scroll frame scrolls back to 0, 0.
  An edit box loses its text and its limits, takes the focus automatically
  again, and has no focus.
- A texture loses its file, texture coordinates, vertex color, rotation and
  tiling. Its blend mode becomes `BLEND` and its draw layer becomes
  `BACKGROUND`. It keeps its mask textures.
- A font string loses its text, its font and its rotation. `GetFont()`
  returns `nil`, so set a font or a font object before you set text again.
  The text color becomes white, the shadow becomes black with no offset, and
  the justify becomes `CENTER` and `MIDDLE`.

These do not change: the parent, keyboard and mouse wheel input, the
registered events, the child regions of a frame (for example, the textures
and the label of a button), and the fields on the Lua table of the object.

## `region:GetSourceLocation()`

Returns where the region was created, as a string.

```lua
local f = CreateFrame("Frame")
print(f:GetSourceLocation())            -- "Interface\AddOns\MyAddon\Core.lua:12"
print(PlayerFrame:GetSourceLocation())  -- "Interface\FrameXML\PlayerFrame.xml:4"
```

- A frame that `CreateFrame` made returns the script file and the line of
  that call, as `file:line`. The file name is the chunk name, as in error
  messages.
- Code from a `/run` line or a `loadstring` chunk has no file. The location
  is the script file that ran that code. For a `/run` line, that is the file
  of the slash command. When no script file ran the code, the location is
  `[string "..."]:line`. An XML script or a macro is an example of this.
- A frame that an XML file defines returns the path of that XML file and the
  line of the frame's opening tag, as `file:line`. A frame that inherits a
  template gives its own tag, not the tag of the template.
- A texture or font string that an XML file defines returns the line of its
  own tag. One that `CreateTexture` or `CreateFontString` made returns the
  line of that call, but when the call uses a template, it returns the line
  of the template's tag. Other textures and font strings return the location
  of their parent frame.
- The method returns nil when no script and no XML file made the frame.

If `CreateFrame` runs inside `pcall`, the location is the script that called
`pcall`. Child frames that a template adds to a `CreateFrame` frame return
the location of that `CreateFrame` call.

## `AddSourceLocationExclude(fileName)`

Makes [`GetSourceLocation`](#regiongetsourcelocation) skip a script file.
A frame that code in that file creates returns the location of the code
that called into the file. Use it in a file that creates frames for other
code, such as a pool or a factory:

```lua
AddSourceLocationExclude("MyFramePool.lua")
```

`fileName` is the name of the file without its folder. Case is ignored.

## `GetMouseFoci()`

Returns a table of the frames, textures and font strings that get mouse
motion at the cursor, from top to bottom.

Usually the table holds one object: the top object under the cursor that
takes mouse motion. It holds more objects when objects pass mouse motion on
with
[`frame:SetPropagateMouseMotion(true)`](#framesetpropagatemousemotionpropagate--framecanpropagatemousemotion).
The table is empty when no object gets mouse motion.

`GetMouseFocus()` returns the first frame in the table. It never returns a
texture or a font string
([mouse input on textures and font strings](#mouse-input-on-textures-and-font-strings)).
When no texture or font string gets mouse motion,
`GetMouseFocus() == GetMouseFoci()[1]`.

```lua
local foci = GetMouseFoci()
for i = 1, table.getn(foci) do
    print(foci[i]:GetObjectType(), foci[i]:GetName() or "<anonymous>")
end
```

## `CreateFrame(frameType [, name, parent, template, id])`

`template` can be a list of templates. Commas or spaces divide the names.
The templates apply from left to right, so a later template overrides an
earlier one. All of the templates apply before the frame's `OnLoad` runs.

```lua
local b = CreateFrame("Button", nil, UIParent,
                      "UIPanelButtonTemplate, MyButtonTemplate", 3)
b:GetID()   -- 3
```

Each name in the list must be a template. If one name is not a template,
`CreateFrame` gives the error
`CreateFrame(): Couldn't find inherited node "<name>"`.

`id` is a number or a string. It sets the frame ID before `OnLoad` runs.
As a result, `self:GetID()` in `OnLoad` returns this value. The frame
ignores a negative `id`.

## `CreateFrame("Cooldown" [, name, parent, template])`

Creates a cooldown frame. The frame shows a dark sweep that moves clockwise
over its area, then a short flash, then hides itself.

```lua
local cd = CreateFrame("Cooldown", nil, button, "CooldownFrameTemplate")
cd:GetObjectType()              -- "Cooldown"
cd:IsObjectType("Cooldown")     -- true
cd:SetCooldown(GetTime(), 10)   -- start, duration in seconds
cd:SetReverse(false)
cd:GetReverse()                 -- false
cd:SetDrawEdge(true)
cd:GetDrawEdge()                -- true
```

| Method | Notes |
| --- | --- |
| `cooldown:SetCooldown(start, duration [, modRate])` | Starts the sweep and shows the frame. `start` and `duration` are numbers in seconds. `start` is a time value, for example the value that `GetTime()` returns. When `duration` is over, the frame shows the flash for one second and then hides. If `start` is `0`, the call does nothing. If `duration` is `0` while a sweep runs, the sweep stops and the flash plays, but `OnCooldownDone` does not run. `modRate` is `1` by default, and a value that is not more than `0` is `1`. It does not change when the sweep ends. The countdown numbers and `GetCooldownDisplayDuration` divide by `modRate`, and the flash lasts `modRate` seconds. For example, a 4-second cooldown with `modRate` `0.5` counts down from `8` and ends after 4 seconds. |
| `cooldown:SetCooldownDuration(duration [, modRate])` | Starts a cooldown of `duration` seconds at the current time. |
| `cooldown:SetCooldownFromExpirationTime(expirationTime, duration [, modRate])` | Starts a cooldown of `duration` seconds that ends at `expirationTime`. |
| `cooldown:Clear()` | Stops the cooldown and hides the frame. There is no flash, and `OnCooldownDone` does not run. |
| `cooldown:GetCooldownTimes()` | Returns `start, duration` in milliseconds. While the sweep runs, these are the values of the cooldown. When the sweep ends, they change to the values of the flash: `start` is the end time, and `duration` is `1000` × `modRate`. After `Clear()`, both values are `0`. |
| `cooldown:GetCooldownDuration()` | Returns the `duration` that `GetCooldownTimes()` returns. |
| `cooldown:GetCooldownDisplayDuration()` | Returns the `duration` that `GetCooldownTimes()` returns, divided by `modRate`. |
| `cooldown:Pause()` / `cooldown:Resume()` | Stops the sweep at its current position, then starts it again from that position. The flash also stops when you pause it. |
| `cooldown:SetPaused(paused)` / `cooldown:IsPaused()` | Sets and returns the paused state. A paused frame stays paused when you call `SetCooldown`. The sweep then stays at the position of that start time. |
| `cooldown:SetReverse(reverse)` / `cooldown:GetReverse()` | Sets and returns the reverse flag. With the flag set, the sweep starts empty and becomes full. At the end, the sweep stays full while the flash plays, so an icon under it stays covered. Then the frame hides. The flag is `false` when the frame is created. |
| `cooldown:SetDrawEdge(drawEdge)` / `cooldown:GetDrawEdge()` | Sets and returns the draw-edge flag. With the flag set, a bright line moves along the edge of the sweep. The flag is `false` when the frame is created. |
| `cooldown:SetDrawSwipe(drawSwipe)` / `cooldown:GetDrawSwipe()` | Sets and returns the draw-swipe flag. With the flag cleared, the dark sweep is not drawn. The flag is `true` when the frame is created. |
| `cooldown:SetDrawBling(drawBling)` / `cooldown:GetDrawBling()` | Sets and returns the draw-bling flag. With the flag cleared, the frame hides at the end without the flash. The flag is `true` when the frame is created. |
| `cooldown:SetSwipeColor(r, g, b [, a])` | Sets the color of the sweep. The default color is black with alpha `0.63`. If you do not give `a`, the alpha is `1`. |
| `cooldown:SetEdgeColor(r, g, b [, a])` | Sets the color of the edge line. The default color is white. If you do not give `a`, the alpha is `1`. |
| `cooldown:SetSwipeTexture(texture [, r, g, b, a])` | Sets the texture and the color of the sweep. The texture covers the full area of the frame, and the sweep shows the part that it covers. The default texture is `Interface\Cooldown\star4`. |
| `cooldown:SetEdgeTexture(texture [, r, g, b, a])` | Sets the texture and the color of the edge line. The texture turns about its center with the sweep. Draw the line from the center to the top edge, as in `Interface\Cooldown\edge`, the default texture. |
| `cooldown:SetBlingTexture(texture [, r, g, b, a])` | Sets the texture and the color of the flash at the end. The default flash is `Interface\Cooldown\star4` in light blue. |
| `cooldown:SetRotation(radians)` / `cooldown:GetRotation()` | Sets and returns the angle where the sweep starts, in radians, clockwise from the top. For example, `math.pi / 2` starts the sweep at the right side. The angle is `0` when the frame is created. |
| `cooldown:SetEdgeScale(scale)` / `cooldown:GetEdgeScale()` | Sets and returns the size of the edge texture, relative to the frame. A larger value zooms the texture in. A value less than `0.001` is `0.001`. Until you set it, the size follows the effective scale of the frame. |
| `cooldown:SetUseCircularEdge([useCircularEdge])` | Sets the edge scale. `true` sets it to `1`. `false` or `nil` sets it to the square root of 2. There is no getter; use `GetEdgeScale()`. |
| `cooldown:SetHideCountdownNumbers(hide)` / `cooldown:GetHideCountdownNumbers()` | Sets and returns whether the countdown numbers are hidden. The flag is `false` when the frame is created. |
| `cooldown:GetCountdownFontString()` | Returns the font string that shows the countdown numbers. It uses `Fonts\FRIZQT__.TTF`, size 16, with an outline, at the center of the frame. You can change its font, color, and position. |
| `cooldown:SetCountdownAbbrevThreshold(seconds)` / `cooldown:GetCountdownAbbrevThreshold()` | Sets and returns the time left in seconds below which the numbers show as `m:ss`, for example `1:56`. Above it, they show whole minutes, for example `3m`. The threshold applies from one minute to one hour. The default is `120`. |
| `cooldown:SetCountdownMillisecondsThreshold(seconds)` / `cooldown:GetCountdownMillisecondsThreshold()` | Sets and returns the time left in seconds below which the numbers show tenths of a second, for example `3.3`. The default is `0`, so the numbers show whole seconds. |
| `cooldown:SetMinimumCountdownDuration(milliseconds)` / `cooldown:GetMinimumCountdownDuration()` | Sets and returns the duration that a cooldown must be longer than to show numbers. The value applies to the full duration divided by `modRate`, not to the time left. The default is `2000`. |
| `cooldown:SetCountdownFormatter([formatter])` / `cooldown:GetCountdownFormatter()` | Sets and returns the formatter that makes the countdown text. Give a formatter from [`C_StringUtil.CreateNumericRuleFormatter`](Localization.md#c_stringutilcreatenumericruleformatter), or `nil` to use the default numbers again. `GetCountdownFormatter` returns `nil` if there is no formatter. It returns a `NumericFormatter` object for the formatter, which has only `FormatNumber`. |

For the three texture methods, `texture` is a file path. An empty string
gives a solid color. If you do not give `r`, `g`, and `b`, the color does
not change. If you do not give `a`, the alpha is `1`. A texture that does
not load is not drawn. `Interface\Cooldown\edge` is always available. If
you do not set a texture, the first `SetCooldown` call loads its default.

If a required number is missing, the method gives a usage error, for
example `Usage: <name>:SetCooldown(start, duration[, modRate])`.

The draw-edge flag applies from the next `SetCooldown` call.

Only cooldown frames have these methods.

A cooldown frame shows countdown numbers by default. To hide them, call
`SetHideCountdownNumbers(true)` or set `hideCountdownNumbers="true"` in XML:

```lua
cooldown:SetHideCountdownNumbers(true)
```

The `countdownForCooldowns` CVar does not change cooldown frames. It is
the player's setting for numbers on action buttons. An action bar addon
can read it and call `SetHideCountdownNumbers` on its own buttons.

The numbers show the time left, rounded up: tenths below the
milliseconds threshold (`3.3`), seconds below one minute (`57`), then
`m:ss` or whole minutes, then whole hours (`2h`) and days (`2d`). They do not show during the flash.

A countdown formatter replaces these rules and the two thresholds. The
formatter gets the time left in seconds, not rounded, for example `28.118`.
The other conditions for the numbers stay the same. The frame keeps the
formatter itself, not a copy. Thus a later change to its breakpoints changes
the text. `GetCountdownFormatter` returns a new object for the same
formatter each time. If the format gives an error, the frame shows no
numbers.

To color the numbers by unit, give each breakpoint its own color code:

```lua
local Up = Enum.NumericRuleFormatRounding.Up
local formatter = C_StringUtil.CreateNumericRuleFormatter()
formatter:SetBreakpoints({
    { threshold = 0, step = 0.1, rounding = Up, format = "|cffff3333%.1f|r" },
    { threshold = 5, step = 1, rounding = Up, format = "|cffffffff%d|r" },
    { threshold = 60, format = "|cff33ffff%dm|r",
      components = { { div = 60, step = 1, rounding = Up } } },
    { threshold = 3600, format = "|cff3380ff%dh|r",
      components = { { div = 3600, step = 1, rounding = Up } } },
    { threshold = 86400, format = "|cff3333ff%dd|r",
      components = { { div = 86400, step = 1, rounding = Up } } },
})
cd:SetCountdownFormatter(formatter)
```

The `OnCooldownDone` script runs one time when the sweep of a cooldown
ends. It runs before the flash. You can set it with `SetScript`,
`HookScript`, or a `<OnCooldownDone>` element in `<Scripts>`:

```lua
cd:SetScript("OnCooldownDone", function()
    print(this:GetName() .. " is ready")
end)
```

The script does not run for `Clear()` or for a cooldown with a `duration`
of `0`.

You can also use these functions:

- `CooldownFrame_Set(cd, start, duration, enable [, forceShowDrawEdge, modRate])`
  starts the cooldown and sets the draw-edge flag. If `enable` is `nil`
  or `0`, or `start` or `duration` is not more than 0, it calls
  `CooldownFrame_Clear`.
- `CooldownFrame_Clear(cd)` calls `Clear()`.
- `CooldownFrame_SetDisplayAsPercentage(cd, percentage)` pauses the frame
  and shows the sweep at `percentage` (0 to 1).
- `CooldownFrame_SetTimer(cd, start, duration, enable)` calls
  `SetCooldown`. If `start`, `duration`, or `enable` is not more than 0,
  it hides the frame.

`CooldownFrame_Set`, `CooldownFrame_Clear`, and `CooldownFrame_SetTimer`
also accept the indicator models of the stock buttons. For these
models, they use the stock timer.

A new cooldown frame has a sweep that is already over. If the frame is
shown before the first `SetCooldown` call, it hides itself after one
second.

XML files can also create a cooldown frame with a `<Cooldown>` element.
The `reverse`, `drawEdge`, `drawSwipe`, and `drawBling` attributes set
the four flags. The `rotation` attribute sets the start angle in degrees,
for example `rotation="180"`. The `hideCountdownNumbers` and
`minimumCountdownDuration` attributes set the matching countdown values.

The `<SwipeTexture>`, `<EdgeTexture>`, and `<BlingTexture>` child elements
set the three textures. Each element takes a `file` attribute and a
`<Color>` child. Both are optional. Without `file`, the texture is a solid
color. Without `<Color>`, the color does not change.

```xml
<Frames>
    <Cooldown name="$parentCooldown" inherits="CooldownFrameTemplate" drawEdge="true">
        <SwipeTexture>
            <Color r="0" g="0" b="0" a="0.8"/>
        </SwipeTexture>
        <EdgeTexture file="Interface\Cooldown\edge"/>
    </Cooldown>
</Frames>
```

A cooldown frame needs no template. A cooldown frame starts without
anchors. Give it a position with `SetPoint`, `SetAllPoints`, or
`<Anchors>`. `CooldownFrameTemplate` sets the frame to the full size of
its parent, and the frame starts hidden.

## `frame:SetShown(shown)`

`Show()` if `shown` is truthy, `Hide()` otherwise. Registered for
frames, textures and fontstrings (each branch has its own engine
Show/Hide implementation).

## A frame moved to a new parent takes its children along

`frame:SetParent(parent)` moves the frames under `frame` along with it.
`frame` lands at the parent's level + 1 (level 0 with no parent), and each
child frame of the same strata moves up or down by the same number of
levels, recursively, so the subtree keeps its own layering and sits above
its new parent.

```lua
local host = CreateFrame("Frame", nil, UIParent)
host:SetFrameLevel(20)
local panel = CreateFrame("Frame")               -- level 0
local child = CreateFrame("Frame", nil, panel)   -- level 1
panel:SetParent(host)
panel:GetFrameLevel()   -- 21
child:GetFrameLevel()   -- 22
```

`frame:SetFrameLevel(level)` moves only `frame`. The frames under it keep
the levels they have.

## A shown frame moved under a visible parent becomes visible

`frame:SetParent(parent)` makes `frame` visible when `frame` is shown and
`parent` is visible, or when `parent` is `nil`. A frame is shown when its
own `Show()` is in effect, even while a hidden parent keeps it from being
visible.

```lua
local holder = CreateFrame("Frame", nil, UIParent)
holder:Hide()
local button = CreateFrame("Button", nil, holder)   -- shown, not visible
button:SetParent(UIParent)
button:IsVisible()   -- true
```

`OnShow` runs when the frame becomes visible.

## `OnShow` and `OnHide` can move frames

When a frame is shown or hidden, its children are shown or hidden one at a
time, and each child runs its `OnShow` or `OnHide` before the next child.
These scripts can call `SetParent` on any frame, also on the child itself.
A child that is no longer under the frame when its turn comes is skipped.

## A ScrollFrame keeps clipping its content when it moves

A ScrollFrame's scroll child, and all the frames in it, stay clipped to the
ScrollFrame. This is also true when the ScrollFrame, or a frame above it,
gets a new parent. As a result, a ScrollFrame that an addon builds in one
place and then moves into a window still clips its content to its edges.
AceGUI-3.0 widgets work this way.

```lua
local holder = CreateFrame("Frame", nil, UIParent)
local scroll = CreateFrame("ScrollFrame", nil, holder)
local content = CreateFrame("Frame", nil, scroll)
scroll:SetScrollChild(content)
holder:SetParent(SomeWindow)   -- content stays clipped to scroll
```

## `fontstring:GetStringHeight()`

This is the companion to `GetStringWidth`. It returns the height of the
rendered text, in UI pixels. The result includes word wrap: wrapped text
measures
`lines × fontHeight + (lines − 1) × spacing` (the `SetSpacing`
value). Empty or unset text returns `0`.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetWidth(100)
f:SetText("a long line that wraps a few times")
frame:SetHeight(f:GetStringHeight() + 16)  -- size the box to the text
```

Related: the stock `fontstring:GetStringWidth()` **includes inline
`|T…|t` icon widths**, so the measured width matches the rendered width.
This includes edit boxes: icons in edit-box text show as icons.

## `fontstring:GetUnboundedStringWidth()`

Returns the width of the text on one line, in UI pixels, with no wrap
or size limit applied. Note: `GetStringWidth` ALSO ignores word wrap —
that is a classic API trap. Here the two methods always agree. The width
of the text AS RENDERED (the widest wrapped line) is `GetWrappedWidth`,
below. Inline `|T…|t` icon widths are included. Empty or unset text
returns `0`.

## `fontstring:SetTextToFit([text])`

Sets the text of the font string, and then sets the width of the font
string to the width of the text on one line (`GetUnboundedStringWidth`).

- The width changes each time, also when the font string was wider than
  the text.
- The height does not change.
- With no text, or empty text, the font string has no width of its own
  again.

## `fontstring:GetWrappedWidth()`

Returns the width of the text as it renders, in UI pixels: the width
of the widest wrapped line. This is the method to use for the visible
size of wrapping text — `GetStringWidth` and `GetUnboundedStringWidth`
both measure the string on one line and ignore wrapping. Text that does
not wrap returns the same value as `GetStringWidth`. Inline `|T…|t`
icons are counted. Empty or unset text returns `0`.

The wrapped width can carry a ≤1px difference from a direct measure of
the same line text — the same rounding noise `GetStringWidth` itself
carries.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetWidth(100)
f:SetText("a long line that wraps a few times")
-- f:GetStringWidth()   -> ~165 (one line, ignores wrap)
-- f:GetWrappedWidth()  -> ~94  (the widest rendered line)
```

## `fontstring:GetNumLines()`

Returns the number of wrapped lines the text renders as. It works
whether or not the text has rendered yet. Empty or unset text returns
`0`.

## `fontstring:GetLineHeight()`

Returns the height of one text line in UI pixels — the font height,
without the `SetSpacing` value. Use it with `GetNumLines` and
`GetSpacing` to reconstruct `GetStringHeight` per line.

## `fontstring:GetFontHeight([calculated])` / `fontstring:SetFontHeight(height)`

`GetFontHeight` returns the height of the font, in the same units as the
second return value of `GetFont`.

- `calculated` is `true` when you omit it. A string that draws at the pixel
  size of its font then returns that pixel size.
- When `calculated` is `false`, the result is always equal to the second
  return value of `GetFont`.

`SetFontHeight` changes only the height. The font file and the flags
(`OUTLINE`, `THICKOUTLINE`, `MONOCHROME`) stay the same, as in a `SetFont`
call with the current file and flags. A height of `0` or less has no effect.
If the string has no font, `SetFontHeight` raises an error.

Font objects have the same pair. On a Font object, `GetFontHeight` takes no
argument. The font strings that use the font change with it.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetFontHeight(18)               -- same file and flags, new height
print(f:GetFontHeight(false) == select(2, f:GetFont()))   -- true
GameFontNormal:SetFontHeight(14)  -- strings that use GameFontNormal change too
```

## `fontstring:IsTruncated()`

Returns `true` when the engine cut the text off with an ellipsis
(`...`). The engine truncates only when the text does not fit a bounded
box. The fontstring needs a width and a height, and the text must
overflow that box. Fontstrings always wrap at spaces. So a box that is
only one line tall truncates, but a taller box wraps the text and fits
it.

The result reflects what is on screen, so the fontstring must have
drawn at least once. `GetText` still returns the full text, not the
cut-off line.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetWidth(60)
f:SetHeight(14)             -- one line tall
f:SetText("a name too long to fit")
-- after it draws: f:IsTruncated() -> true  (draws "a name too...")
```

## `fontstring:SetMaxLines(maxLines)` / `fontstring:GetMaxLines()`

Caps the fontstring to `maxLines` wrapped lines. Text past the cap
is cut off with an ellipsis (`...`). Pass `0` (or nothing) for no
cap.

`SetMaxLines(1)` gives a single-line label that ends in `...` when the
text is too wide, even inside a tall box. `SetWordWrap(false)` does the
same and also drops the lines after a line break.

The cap needs a width to take effect: the text must have an edge to
overflow. `GetMaxLines` returns the current cap (`0` when unset). Use
`IsTruncated` to check whether the cap actually cut the text.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetWidth(120)
f:SetMaxLines(1)                 -- one line, then "..."
f:SetText("a really long guild or player name that will not fit")
-- draws "a really long gu..."   ; f:IsTruncated() -> true
```

## `fontstring:SetAlphaGradient(start, length)` / `fontstring:GetAlphaGradient()` / `fontstring:ClearAlphaGradient()`

Fades the text out from one glyph on. The quest frame uses this to show
quest text a few letters at a time.

- `start` is the first glyph that fades, counted from `0`. Only the glyphs
  that draw count: color codes, link markers, inline textures and line breaks
  do not. The count continues across lines.
- `length` sets the length of the fade. Each glyph after `start` is less
  opaque than the one before it, and the text is fully transparent about
  `length / 2` glyphs after `start`. A `length` larger than the text's alpha
  (0 to 255) gives no fade.

`SetAlphaGradient` returns `true` while `start` is inside the text and `false`
when `start` is past the last glyph. Both arguments are required and must be
whole numbers in the 32-bit range (a fraction rounds toward `0`). A `length`
below `1` raises `<name>:SetAlphaGradient(): length must be greater than 0`.

`GetAlphaGradient` returns `start, length`. `start` is `-1` when no gradient is
set. `ClearAlphaGradient` removes the gradient, and `GetAlphaGradient` then
returns `-1, 0`.

The gradient stays when the text changes.

```lua
local reveal = 0
text:SetAlphaGradient(0, 30)
f:SetScript("OnUpdate", function()
    reveal = reveal + arg1 * 40          -- 40 glyphs a second
    if not text:SetAlphaGradient(reveal, 30) then
        text:ClearAlphaGradient()        -- all of the text shows
        f:SetScript("OnUpdate", nil)
    end
end)
```

## `fontstring:SetIndentedWordWrap([indent])` / `fontstring:GetIndentedWordWrap()`

When `indent` is true, every line of the text after the first starts 15
screen pixels in. This applies to wrapped lines and to lines after a line
break. The text also wraps 15 pixels earlier on those lines, and the
string height counts the narrower lines.

- `indent` is `true` when you omit it.
- `GetIndentedWordWrap` returns `1` or `nil`.
- A right-justified line moves 15 pixels to the left. A centered line does
  not move.
- Font objects, edit boxes, message frames, scrolling message frames and
  SimpleHTML frames have the same pair. On those, the setting goes to the
  font, and every font string that uses the font follows it. A font string
  that has its own setting keeps it. SimpleHTML takes an optional element
  first: `html:SetIndentedWordWrap("h1", true)`.

```lua
ChatFrame1:SetIndentedWordWrap(true)   -- wrapped chat lines start 15 px in
```

You can also set the value in XML with the `indented` attribute on a
`FontString`:

```xml
<FontString parentKey="Text" inherits="GameFontHighlight" indented="true"/>
```

## `fontstring:SetWordWrap([wrap])` / `fontstring:CanWordWrap()`

When `wrap` is false, the text does not wrap. The string shows only its
first line. When the line is wider than the string, it ends in `...`.
Lines after a line break (`
`) do not show.

- `wrap` is `true` when you omit it.
- `CanWordWrap` returns `1` when the text wraps, else `nil`.
- The string needs a width for the `...` cut. Without a width, the line
  shows in full.

```lua
local f = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal")
f:SetWidth(100)
f:SetWordWrap(false)
f:SetText("one two three four five six")   -- draws "one two three four fi..."
```

You can also set the value in XML with the `wordwrap` attribute on a
`FontString`. The default is `true`.

```xml
<FontString parentKey="Label" inherits="GameFontHighlightSmall" wordwrap="false" justifyH="LEFT"/>
```

## `fontstring:GetFieldSize()`

Returns the number of bytes of text that the string can hold. A string
with no size limit returns infinity (`1.#INF`). A string from XML with
`bytes="n"` holds `n - 1` bytes, and `SetText` cuts longer text.

## `fontstring:SetFormattedText(format [, ...])` / `button:SetFormattedText(format [, ...])`

Sets the text to `string.format(format, ...)`. The result is the same as
`SetText(string.format(format, ...))`, and the text gets the same escape
handling as `SetText`. A bad format string raises a Lua error. On a font
string with no font, the method raises `Font not set`, as `SetText` does.

```lua
bar.text:SetFormattedText("%d/%d (%.1f%%)", cur, max, cur / max * 100)
button:SetFormattedText("Buy (%d)", count)
```

## The `|4` plural code

Text can pick a singular or a plural word with `|4singular:plural;`. The
choice uses the last number before the code in the same text. The code works
in the same places as the `|1` and `|2` grammar codes: `SetText`,
`SetFormattedText`, button text, tooltip lines, chat lines, chat bubbles and
name plates.

```lua
label:SetFormattedText("%d |4item:items; left", n) -- "1 item left", "3 items left"
```

The rule for the choice depends on the client language:

- English, German and Spanish use the singular for 1 and the plural for all
  other numbers.
- French, Korean and Chinese use the singular for 0 and 1 and the plural for
  all other numbers.

## `texture:SetRotation(angle [, cx, cy])`

Rotates a texture by `angle` radians. A positive angle turns the texture
counter-clockwise.

The optional `cx, cy` set the pivot point, as a normalized position inside the
texture from `0` to `1`. The default pivot is the center, `(0.5, 0.5)`. An
angle of `0` clears the rotation and returns the texture to upright.

The method turns the four corners of the drawn quad, so the whole texture stays
visible and no corner is clipped. It works on any texture, including
engine-created ones. The rotation holds across moves and resizes, and costs
nothing per frame while it stays still. `GetRotation()` returns the current
angle in radians.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetAllPoints(frame)
t:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
t:SetRotation(math.rad(45))      -- 45 degrees counter-clockwise
t:SetRotation(math.pi, 0, 1)     -- half turn around the top-left corner
```

A `<Texture>` element takes a `rotation` attribute, in degrees. It turns the
texture around the center:

```xml
<Texture parentKey="Arrow" file="Interface\Buttons\UI-SpellbookIcon-NextPage-Up" rotation="90"/>
```

## `texture:SetVertexOffset(vertexIndex, offsetX, offsetY)`

Moves one corner of a texture by `offsetX, offsetY` pixels. `vertexIndex` picks
the corner: `UPPER_LEFT_VERTEX`, `LOWER_LEFT_VERTEX`, `UPPER_RIGHT_VERTEX`, or
`LOWER_RIGHT_VERTEX` (values 1 to 4). `+x` is right and `+y` is up.

Moving the corners warps the whole quad, so the texture and its background move
together. It suits skew, trapezoid, and fake-perspective effects, and waving
animations. It composes with `SetRotation`: the texture rotates first, then the
offsets apply. The offset holds across moves, resizes, and `SetTexture`, and
costs nothing per frame while it stays still.

`GetVertexOffset(vertexIndex)` returns the current `offsetX, offsetY` for a
corner (`0, 0` if unset).

Note: an offset that turns the quad inside-out — mirroring it past its opposite
edge — is not drawn. The engine skips a back-facing quad, so keep the warp
within a non-mirrored shape.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetAllPoints(frame)
t:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
-- pull the top two corners inward: a trapezoid (fake perspective)
t:SetVertexOffset(UPPER_LEFT_VERTEX, 20, 0)
t:SetVertexOffset(UPPER_RIGHT_VERTEX, -20, 0)
```

## `texture:SetColorTexture(colorR, colorG, colorB [, a])`

Fills the texture with a solid color. Each channel is `0` to `1`. The alpha `a`
is optional and defaults to `1` (opaque). This is a second name for a fill the
engine already does — `SetTexture(r, g, b [, a])` with numbers instead of a
path. It is the same engine call under a second name, so the clamping and the
opaque default match the engine.

```lua
local t = frame:CreateTexture(nil, "BACKGROUND")
t:SetAllPoints(frame)
t:SetColorTexture(0.1, 0.6, 1.0, 0.8)  -- semi-transparent blue fill
```

## `texture:SetMask(path)`

Clips a texture to the shape of a mask — for round portraits, round minimap
buttons, and other shaped art.

`path` is a mask texture. The mask's ALPHA channel is the shape: where the mask
is opaque the texture shows, where the mask is transparent the texture is
hidden. The mask's alpha replaces the alpha of the texture, and the mask's
color is not used. The mask stretches across the texture's full display area,
so it always lines up with the texture. A number is read as a path.

Pass `""` to remove the mask; the texture returns to its full rectangle. A file
that does not load also removes the mask. `nil` raises
`Usage: self:SetMask(file)`.

A mask file must be one the client can load and must hold its shape in the alpha
channel:

- A BLP, or an UNCOMPRESSED 32-bit TGA. The client cannot decode an
  RLE-compressed TGA.
- The shape must be in the alpha channel, with white color. A mask that is fully
  opaque does nothing; a mask whose shape is only in its color does not clip.
- Bottom-origin. A top-origin TGA loads upside down.

Two masks ship in the client and need no file of your own: `Textures\MinimapMask`
(round) and `Interface\CharacterFrame\TempPortraitAlphaMask` (round portrait).
For any other shape, put your own mask texture in your addon folder and pass its
path, the same way you ship any custom texture.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
t:SetMask("Textures\\MinimapMask")               -- clip the icon to a circle
t:SetMask("Interface\\AddOns\\MyAddon\\round")   -- or your own mask texture
t:SetMask("")                                     -- remove the mask
```

> The mask ignores `SetTexCoord`. If you crop the
> texture to one sprite of a sprite sheet, the full mask shape still clips that
> sprite. The mask follows
> [`texture:SetRotation`](#texturesetrotationangle--cx-cy) and
> `texture:SetVertexOffset`. It also combines
> with masks from [`texture:AddMaskTexture`](#textureaddmasktexturemask): the
> texture shows only where every mask is opaque.

## `frame:CreateMaskTexture([name, drawLayer, templateName, subLevel])`

Creates a MaskTexture and returns it. A MaskTexture is a texture that never draws
itself. Instead it clips other textures to its shape.

Give the mask a shape with `SetTexture`, place and size it like any texture
(`SetPoint`, `SetSize`, `SetAllPoints`), then attach it with
`texture:AddMaskTexture`. Because the mask has its own position and size, it can
cover only part of the target, sit to one side, or move each frame.

The first three arguments match `frame:CreateTexture`. `subLevel` must be from
`-8` to `7`, or the call raises `Sublevel must be between -8 and 7`. The mask
shape lives in the texture's alpha channel and must load from a BLP or an
uncompressed 32-bit TGA — the same rule as
[`texture:SetMask`](#texturesetmaskpath).

```lua
local mask = frame:CreateMaskTexture()
mask:SetTexture("Interface\\AddOns\\MyAddon\\circle")
mask:SetAllPoints(icon)      -- cover the whole icon → a round icon
icon:AddMaskTexture(mask)
```

Behavior notes:

- `mask:GetObjectType()` returns `"MaskTexture"`. `mask:IsObjectType("MaskTexture")`
  and `mask:IsObjectType("Texture")` both return `true`.
- A mask is shown when it is created, and it never draws. A hidden mask still
  clips.
- A MaskTexture has no `AddMaskTexture`, `RemoveMaskTexture`,
  `GetNumMaskTextures` or `GetMaskTexture` methods.

## `texture:AddMaskTexture(mask)`

Clips this texture to `mask`'s shape and position. Where the mask is opaque the
texture shows; where the mask is transparent the texture is hidden. `mask` must
be a MaskTexture, or the call raises `Usage: self:AddMaskTexture(mask)`.

Call it again with a different mask to add another. A texture with several masks
shows only where ALL of them are opaque — the masks intersect. So two circles
show their overlapping lens, and a square plus a circle show a square with
rounded corners. Masks cannot subtract, so you cannot cut a hole with this.

A texture takes up to 3 masks. A fourth call raises
`<name>:AddMaskTexture(): Texture already has the maximum number of mask textures (3)`,
also when the mask is already attached. Adding the same mask again below the
limit does nothing. A mask set with [`texture:SetMask`](#texturesetmaskpath)
does not count.

A mask follows its own [`texture:SetRotation`](#texturesetrotationangle--cx-cy)
and `texture:SetVertexOffset`: the clip shape turns and warps with it. The
mask can also move or resize each frame (drive it from an `OnUpdate`), so the
clip animates.

> Outside its own rectangle, a mask repeats the alpha of its nearest edge
> pixel. A mask whose outer edge is transparent, like a circle, hides the
> texture outside the mask. A mask with an opaque edge does not clip the
> texture past its rectangle. To clip only part of a texture, use a mask with
> a transparent border.

## `texture:RemoveMaskTexture(mask)`

Removes `mask` from this texture. `mask` must be a MaskTexture, or the call
raises `Usage: self:RemoveMaskTexture(mask)`. A mask that is not attached is
not an error.

## `texture:GetNumMaskTextures()`

Returns the number of masks attached to this texture.

## `texture:GetMaskTexture(index)`

Returns the mask at `index` (1 is the first one added), or `nil` when there is
no mask at that index. `index` is required. A value that is not a number from
`0` to `4294967295` raises an error. A fraction rounds down, and `0` returns
`nil`.

## `frame:CreateLine([name, drawLayer, templateName, subLevel])`

Creates a Line and returns it. A Line is a texture that draws a straight band
from one point to another. Each end follows the region that it is anchored to,
so the line moves when that region moves.

The first three arguments match `frame:CreateTexture`. `drawLayer` must be a
layer name, and the default is `"ARTWORK"`. `subLevel` must be from `-8` to
`7`, or the call raises `Sublevel must be between -8 and 7`. An argument of the
wrong type raises
`Usage: local line = self:CreateLine([name, drawLayer, templateName, subLevel])`.

A new line has no ends, so it draws nothing. Set both ends with
`line:SetStartPoint` and `line:SetEndPoint`. With `templateName`, each end that
the template does not set goes to a corner of the frame. The start goes to
`TOPLEFT` and the end goes to `BOTTOMRIGHT`.

```lua
local line = frame:CreateLine(nil, "ARTWORK")
line:SetColorTexture(1, 0.8, 0, 1)
line:SetThickness(2)
line:SetStartPoint("RIGHT", iconA)
line:SetEndPoint("LEFT", iconB)
```

Behavior notes:

- `line:GetObjectType()` returns `"Line"`. `line:IsObjectType("Line")` and
  `line:IsObjectType("Texture")` both return `true`.
- A Line has the methods of a texture: color, file, atlas, texture
  coordinates, tiling, vertex color and blend mode. It has no
  `AddMaskTexture`, `RemoveMaskTexture`, `GetNumMaskTextures` or
  `GetMaskTexture` methods.
- The image runs along the line. Its left edge is at the start and its right
  edge is at the end.
- `SetHorizTile` repeats the image along the length of the line.
  `SetVertTile` repeats it across the width.
- `SetRotation` has no effect on a line.
- `SetVertexOffset` moves a corner along the line and across it. `offsetX`
  moves it along the line. A positive `offsetY` moves it to the right of the
  direction from the start to the end.
- `GetLeft`, `GetTop`, `GetRect` and the other edge methods give the
  rectangle from the start to the end. This rectangle does not include the
  width of the line.
- On a line, `IsMouseOver` ignores its offset arguments. Refer to
  `line:SetHitRectThickness`.

CAUTION: Do not use `SetPoint`, `SetAllPoints` or `ClearPoint` on a line. Use
`SetStartPoint` and `SetEndPoint`. These methods disconnect the line from its
ends, and the line then stops following them.

## `line:SetStartPoint(relativePoint [, relativeTo] [, offsetX, offsetY])` / `line:SetEndPoint(...)`

Anchors one end of the line to a point of a region. `relativePoint` is a point
name, for example `"TOPLEFT"` or `"CENTER"`. `relativeTo` is one of these:

- a region, or the name of a region. A name can start with `$parent`.
- `nil`. The end is then anchored to the screen.
- left out. The end is then anchored to the parent of the line, and `offsetX`
  and `offsetY` can be the second and third arguments.

The offsets apply only when both are numbers. Otherwise, both are 0.

```lua
line:SetStartPoint("TOPLEFT", 10, -10)  -- 10, -10 from the top-left of the parent
line:SetEndPoint("CENTER", UIParent)
```

These causes give an error with the form
`<name>:SetStartPoint()(): <message>`:

- `relativePoint` is not a string:
  `Arguments: ("relativePoint" [, region or nil] [, offsetX, offsetY])`.
- `relativePoint` is not a point name: `Unknown region point`.
- No region has the name: `Couldn't find region named '<name>'`.
- `relativeTo` is the line: `Trying to anchor to itself`.
- `relativeTo` is anchored to the line: `<name> is dependent on this`.

## `line:GetStartPoint()` / `line:GetEndPoint()`

Returns the anchor of one end: `relativePoint, relativeTo, offsetX, offsetY`.
`relativeTo` is `nil` when the end is anchored to the screen. When the end has
no anchor, the method returns nothing.

## `line:ClearAllPoints()`

Removes the anchors of both ends. The line then draws nothing until you set
both ends again.

## `line:SetThickness(thickness)` / `line:GetThickness()`

Sets or returns the width of the line. The default is 4. The width follows
the scale of the frame, the same as a width from `SetWidth`. The method
accepts 0 and negative values. `SetThickness` without a number raises
`Usage: self:SetThickness(thickness)`.

## `line:SetHitRectThickness(thickness)` / `line:GetHitRectThickness()`

Sets or returns how far the mouse area extends past the width of the line. The
default is 0.

`line:IsMouseOver()` is `true` when the cursor is in a rectangle around the
line. The width of this rectangle is the width of the line plus this value. The
rectangle also extends past each end by half of its width. This value does not
follow the scale of the frame.

`SetHitRectThickness` without a number raises
`Usage: self:SetHitRectThickness(thickness)`.

## XML `<Line>`

A `<Line>` goes in a `<Layer>`, the same as a `<Texture>`. It takes the
attributes and children of `<Texture>`, and also these:

- `thickness`: the width of the line.
- `<StartAnchor>` and `<EndAnchor>`: the two ends.

`<StartAnchor>` and `<EndAnchor>` take the attributes and children of
`<Anchor>`: `point`, `relativePoint`, `relativeTo`, `relativeKey`, `x`, `y` and
`<Offset>`. The end goes on `relativePoint` of the region. When `relativePoint`
is not there, `point` gives it. With no `relativeTo` and no `relativeKey`, the
end is anchored to the parent. Only the first `<StartAnchor>` and the first
`<EndAnchor>` apply.

```xml
<Layer level="ARTWORK">
  <Line name="$parentLink" thickness="2">
    <Color r="1" g="0.8" b="0"/>
    <StartAnchor relativePoint="RIGHT" relativeTo="$parentIconA"/>
    <EndAnchor relativePoint="LEFT" relativeTo="$parentIconB" x="-4" y="0"/>
  </Line>
</Layer>
```

An end that the element and its templates do not set goes to a corner of the
parent. The start goes to `TOPLEFT` and the end goes to `BOTTOMRIGHT`. A
`<Line virtual="true">` is a template for `<Line inherits="...">` and for
`frame:CreateLine`.

A `relativeKey` must name an object that exists when the line loads. A frame
loads its layers before its child frames, so a key cannot name a child frame.

## `texture:SetAtlas(atlas [, useAtlasSize, filterMode, resetTexCoords])`

Points the texture at a named piece of art. This sets the texture file and the
coordinates of the rectangle inside it, so one call replaces a `SetTexture` and a
`SetTexCoord`. See [Texture](Texture.md) for the atlas names and for
`C_Texture.RegisterAtlas`.

- `useAtlasSize` — `true` also resizes the texture to the art's own pixel size.
- `filterMode` — accepted and ignored.
- `resetTexCoords` — `true` shows the whole of the art. When it is `false` or
  `nil`, the texture keeps its texture coordinates, and they select part of
  the new art.

Further arguments are accepted and ignored.

After `SetAtlas`, texture coordinates address the art and not the file it sits
in, so `0` to `1` covers the whole of the art. `SetTexCoord(0, 0.5, 0, 0.5)`
shows the top-left quarter of the art, and `GetTexCoord` reads back what you
asked for. `SetTexture` points the texture at a file again and clears the atlas.

Because the coordinates stay, you can set a mirror before the art. A frame
border uses this to draw four corners from one corner piece:

```lua
corner:SetTexCoord(1, 0, 0, 1)   -- mirror left to right
corner:SetAtlas("MinimapArrow", true)
```

`SetAtlas` sets both wrap modes to `"CLAMP"`, and sets tiling to the
atlas's own `tilesHorizontally` and `tilesVertically`. An atlas tiles only
when its art fills its file in the direction it tiles. Otherwise tiling stays
off for that direction.

Some atlases draw as a nine-slice: the corners keep their size when the
texture is larger than the art. For these atlases, `SetAtlas` sets the slice
margins and the slice mode of the atlas. Any other atlas clears the margins. See
[`texture:SetTextureSliceMargins`](#texturesettextureslicemarginsleft-top-right-bottom--texturegettextureslicemargins).

When the name is not known, the texture keeps whatever it was showing. Call
`_classicapi_DumpAtlasMisses()` to list the names that were asked for and not
found.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetAtlas("MinimapArrow", true)   -- draws the art at its own 32x32 size
```

## `texture:GetAtlas()`

Returns the atlas name last set on this texture, or `nil` when it is showing
something else. Pointing the texture at a file with `SetTexture` clears the name.

## `texture:ResetTexCoord()`

Drops a crop made with `SetTexCoord` or `SetSpriteSheetCell` and shows the whole
of what the texture points at.

For a texture set with `SetAtlas`, the whole of what it points at is the atlas's
own rectangle, so the art comes back and the atlas name stays set. For any other
texture it is the whole file, the same as `SetTexCoord(0, 1, 0, 1)`.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetAtlas("MinimapArrow")
t:SetTexCoord(0, 0.5, 0, 0.5)   -- shows the top-left quarter of the art
t:ResetTexCoord()               -- shows the art again
```

## `texture:SetSpriteSheetCell(cell, numRows, numColumns)`

Crops the texture to one cell of an evenly divided grid. A sprite sheet holds
several images in one file, and this works out the share of the file that one
image occupies, so you do not write the coordinates yourself.

- `cell` — which image to show. The first cell is `1`. Cells count left to right,
  then top to bottom.
- `numRows`, `numColumns` — the shape of the grid.

Two further arguments, `cellWidth` and `cellHeight`, are accepted and ignored.

The texture keeps what it was showing when `cell` falls outside the grid.

```lua
-- The eight raid markers share one 4x4 sheet. Cell 8 is the skull.
t:SetTexture("Interface\\TargetingFrame\\UI-RaidTargetingIcons")
t:SetSpriteSheetCell(8, 4, 4)
```

## `texture:SetTexture(file [, wrapModeHorizontal, wrapModeVertical])`

Points the texture at an image file. The two optional arguments set the wrap
mode of the horizontal and the vertical axis. The wrap mode decides what the
texture shows where its coordinates go past `0` or `1`:

- `"REPEAT"` or `true` repeats the image.
- `"CLAMP"`, `false` or `nil` stretches the pixels at the edge of the image.
  This is the default.

`"CLAMPTOBLACKADDITIVE"`, `"CLAMPTOBLACK"`, `"CLAMPTOWHITE"` and `"MIRROR"`
work the same as `"CLAMP"`.

Each call with a file sets both modes again, so `SetTexture(file)` sets them
back to `"CLAMP"`. A color fill, `SetTexture(r, g, b)`, keeps the modes. An axis
with tiling on always repeats (see
[`texture:SetHorizTile`](#texturesethoriztiletiling--texturesetverttiletiling)).

```lua
bg:SetTexture("Interface\\AddOns\\MyAddon\\stripes", "REPEAT", "REPEAT")
bg:SetTexCoord(0, 4, 0, 2)   -- four copies across, two copies down
```

A `<Texture>` element takes the same modes in its `hWrapMode` and `vWrapMode`
attributes:

```xml
<Texture parentKey="Fill" file="Interface\AddOns\MyAddon\stripes" hWrapMode="REPEAT"/>
```

## `texture:SetHorizTile(tiling)` / `texture:SetVertTile(tiling)`

Turns tiling on or off for one axis. A tiled axis repeats the image at its own
size: one pixel of the image covers one unit of the texture's width or height. For example,
an image 32 pixels wide on a texture 100 units wide shows the image a little
more than three times across. The count changes when the texture changes size.
`GetHorizTile()` and `GetVertTile()` return `true` or `false`.

Tiling sets each coordinate on that axis that is not `0` to the repeat count,
so `GetTexCoord` returns the count. The count needs the size of the image, so
for a new image it is set when the texture is first drawn. Tiling stays on when
`SetTexture` sets a new file. A texture with `SetTexCoordModifiesRect` on does
not tile.

A texture that shows an atlas repeats the art at the atlas's own size, not
the size of the file. It tiles only in a direction where the art fills its
file. In any other direction it shows the art once.

A tiled status bar texture keeps the image at its own size as the bar fills.
The bar shows more or fewer copies and does not squeeze the image.

```lua
local edge = frame:CreateTexture(nil, "BORDER")
edge:SetTexture("Interface\\AddOns\\MyAddon\\border-top")
edge:SetPoint("TOPLEFT")
edge:SetPoint("TOPRIGHT")
edge:SetHeight(16)
edge:SetHorizTile(true)
```

A `<Texture>` element takes `horizTile` and `vertTile` attributes. A
`<TexCoords>` child must keep a tiled axis at `0` and `1`, for example
`left="0" right="1"` with `horizTile`. Other values are an error in the XML log,
and the texture then shows the whole image. The other axis can take any values,
so one strip of a file can tile:

```xml
<Texture parentKey="Rail" file="Interface\AddOns\MyAddon\rails" horizTile="true">
  <TexCoords left="0" right="1" top="0.25" bottom="0.5"/>
</Texture>
```

## `texture:SetSnapToPixelGrid(snap)` / `texture:SetTexelSnappingBias(bias)`

Both are accepted and ignored. This client does not move texture edges or
texels onto whole screen pixels, so there is no snapping to turn off. There
are no matching getters.

## `texture:SetTextureSliceMargins(left, top, right, bottom)` / `texture:GetTextureSliceMargins()`

Draws the texture as a nine-slice. The margins cut the image into nine pieces:
four corners, four edges and the center. The corners keep their size. The top
and bottom edges stretch across, and the left and right edges stretch down. The
center stretches in both directions. Thus a panel background keeps its corners
and its border at the same size when the panel changes size.

The margins are whole numbers of image pixels, from `0` to `4294967295`. A
fraction is cut to a whole number. A negative value is an error. One pixel of
a corner covers one unit of the width or the height of the texture.

- In a direction where the texture is not larger than the image, the image is
  not sliced. It shrinks as a whole in that direction.
- When one direction has no margins, the corners and edges of the other
  direction scale with it. For example, a bar with only left and right margins
  that is drawn twice as tall as its image gets caps twice as wide.
- If the texture is smaller than the two margins of one direction, the two
  margins shrink by the same ratio. Each corner and edge still shows its full
  margin of the image. When the two margins of one direction are wider than
  the image, both pieces show their full margin, and the rows or columns where
  they overlap show in both pieces.

`GetTextureSliceMargins()` returns the four margins. It returns nothing when
the texture has no margins and no mode. After only `SetTextureSliceMode`, it
returns `0, 0, 0, 0`. Margins of `0` draw the image whole.

`SetTexture` keeps the margins. `SetAtlas` replaces them with the slice data of
the atlas, and an atlas without slice data clears them. `SetToDefaults` clears
them.

```lua
local bg = frame:CreateTexture(nil, "BACKGROUND")
bg:SetAllPoints()
bg:SetTexture("Interface\\AddOns\\MyAddon\\panel")   -- a 64x64 image
bg:SetTextureSliceMargins(16, 16, 16, 16)
```

Notes on a sliced texture:

- `SetTexCoord` selects the part of the image that is sliced. The margins
  start at the edges of this part. Thus a status bar with a sliced fill shows
  its end cap at the end of the fill.
- Coordinates that turn the image by a quarter turn draw the image whole.
- A texture with `SetHorizTile` or `SetVertTile` on draws the image whole.
- `SetRotation`, `SetVertexOffset` and animations move all the pieces together.
  The corners keep their size.
- A gradient from `SetGradient` or `SetGradientAlpha` goes once across the
  whole texture.

## `texture:SetTextureSliceMode(sliceMode)` / `texture:GetTextureSliceMode()`

Sets whether the edges and the center of a sliced texture stretch or tile.
`sliceMode` is a value of [`Enum.UITextureSliceMode`](#enumuitextureslicemode).
A value that is not in this enum is an error. A fraction is cut to a whole
number.

In the `Tiled` mode, the edges and the center repeat the part of the image
between the margins at its own size. One pixel of the image covers one unit of
the texture, the same as in the corners. The top and bottom edges repeat
across, the left and right edges repeat down, and the center repeats in both
directions. The repeats start next to the top-left corner. The last repeat in
each direction is cut off at the far margin, so no repeat is squeezed. A
direction without margins does not repeat. A very large texture with a very
small repeat draws stretched instead.

`GetTextureSliceMode()` returns the mode. It returns nothing when the texture
has no margins and no mode. The default mode is `Stretched`.

## `texture:ClearTextureSlice()`

Clears the slice margins and the slice mode. The texture then draws the image
whole. To draw a sliced atlas without slices, call `ClearTextureSlice()` after
`SetAtlas`.

## `Enum.UITextureSliceMode`

How the edges and the center of a sliced texture fill their space.

| Field | Value |
|---|---|
| `Stretched` | 0 |
| `Tiled` | 1 |

## Radial progress bars

A radial progress bar shows only a wedge of the texture. The wedge starts
at a ray from the center and turns around the center until it covers part
of the texture. Use it for a ring that fills, such as a hold timer.

| Method | What it does |
|---|---|
| `SetRadialProgressBarPercent(percent)` / `GetRadialProgressBarPercent()` | How much of the wedge is filled, from 0 to 1. The default is 1. |
| `SetRadialProgressBarStartOffset(offset)` / `GetRadialProgressBarStartOffset()` | Where the wedge starts, as a part of a turn from 0 to 1. 0 is the bottom. The default is 0. |
| `SetRadialProgressBarEndOffset(offset)` / `GetRadialProgressBarEndOffset()` | How much of the turn a full wedge leaves out, from 0 to 1. The default is 0. |
| `SetRadialProgressBarReverse(reverse)` / `GetRadialProgressBarReverse()` | `true` fills counterclockwise. The default is `false`, which fills clockwise. |
| `SetRadialProgressBarFeather(feather)` / `GetRadialProgressBarFeather()` | How much of the filled wedge fades out at its leading edge, from 0 to 1. The default is 0. |
| `ClearRadialProgressBar()` | Turns the radial progress bar off and puts back the default values. |

- Each setter turns the radial progress bar on. Then the texture shows only
  the wedge.
- The wedge covers `percent × (1 - endOffset)` of a turn. For example, a
  percent of 0.5 with an end offset of 0.5 covers a quarter turn.
- The start offset turns the start clockwise from the bottom, also when
  `reverse` is `true`.
- The wedge is cut from the texture's rectangle, not from a circle. It turns
  with the texture when `SetRotation` turns it. A cropped `SetTexCoord` does
  not move it.
- A value below 0 becomes 0, and a value above 1 becomes 1. The getters
  return the default values when no setter has run.
- A texture with a radial progress bar is not sliced.

In XML, `<RadialProgressBar>` inside a `<Texture>` turns the radial progress
bar on. Its attributes are `barFillPercent`, `startOffset`, `endOffset`,
`reverse` and `feather`:

```xml
<Texture parentKey="LoadBar" atlas="my-ring" setAllPoints="true">
    <RadialProgressBar startOffset="0.5"/>
</Texture>
```

```lua
-- A ring that fills clockwise from the top.
ring:SetRadialProgressBarStartOffset(0.5)
ring:SetRadialProgressBarPercent(0.25)
```

## `texture:SetDesaturation(amount)`

Removes some or all of the color from a texture. `amount` is a number from `0`
(full color) to `1` (grayscale). The method clamps values outside this range.
At every amount, the texture keeps the tint that `SetVertexColor` gives it.

`amount` must be a number; a string such as `"0.5"` raises
`Usage: self:SetDesaturation(desaturation)`.

`SetDesaturated(true)` is the same as `SetDesaturation(1)`, and
`SetDesaturated(false)` is the same as `SetDesaturation(0)`. `SetDesaturated()`
with no argument is the same as `SetDesaturated(false)`. All these methods
change the same setting, so `SetDesaturated(false)` also clears a partial
amount. `texture:IsDesaturated()` returns `true` for any amount above `0`.

```lua
icon:SetDesaturation(0.5)          -- half of the color is gone
icon:SetVertexColor(1, 0.5, 0.5)   -- the gray keeps a red tint
icon:SetDesaturated(false)         -- full color again
```

A `<Texture>` element also takes a `desaturated` attribute.
`desaturated="true"` is the same as `SetDesaturated(true)`:

```xml
<Texture parentKey="Icon" file="Interface\Icons\INV_Misc_QuestionMark" desaturated="true"/>
```

## `texture:GetDesaturation()`

Returns the current desaturation amount as a number from `0` to `1`. A texture
that `SetDesaturated(true)` made gray returns `1`.

The texture stores the amount in 255 steps, so the value that you read back can
differ a little from the value that you set. For example, `0.5` reads back as
`0.50196`. An amount above `0` stores at least the first step, so it never reads
back as `0`.

## `IsDesaturateSupported()`

Returns `1` when the graphics card can draw desaturated textures. Returns
nothing (`nil`) when it cannot.

```lua
if not IsDesaturateSupported() then
  icon:SetVertexColor(0.5, 0.5, 0.5)   -- gray it by hand
end
```

## Texture size and shape

A texture can have any width and any height. The two sides do not need to be
powers of two, and they do not need to be equal. A 397x385 photo, a 1919x1079
screenshot, and a 32x1024 strip all load and draw correctly.

There is no fixed upper limit on texture size. The only limit is the maximum
texture size of your graphics card, which is 16384 on most modern cards. A
texture larger than this limit does not load.

This applies to every path that loads a texture: `SetTexture`, `SetTexCoord`
sprite sheets, inline texture markup, tooltips, and masks. The client allocates
memory for a large texture only when an addon loads one. An addon that uses
small textures costs nothing extra.

Two limits remain. Both are about the BLP format, not the image size:

- A very large uncompressed BLP file does not load. The limit is the file size,
  about 2 MB, or 32 MB with VanillaHelpers. The texture stays blank. This
  affects only uncompressed BLP. A DXT-compressed BLP is about eight times
  smaller and stays under the limit. A TGA file has no size limit.
- A non-power-of-two BLP with DXT compression or a mip chain is untested.

For a large or non-power-of-two image, use an uncompressed 32-bit TGA, or a
DXT-compressed BLP for a smaller file.

```lua
local t = frame:CreateTexture(nil, "ARTWORK")
t:SetSize(397, 385)
t:SetTexture("Interface\\AddOns\\MyAddon\\photo")   -- a 397x385 uncompressed TGA
```

## `fontstring:SetRotation(angle [, cx, cy])`

Rotates a FontString's text by `angle` radians. A positive angle turns the text
counter-clockwise.

The optional `cx, cy` set the pivot point, as a normalized position inside the
text from `0` to `1`. The default pivot is the center, `(0.5, 0.5)`. An angle of
`0` clears the rotation and returns the text to upright.

The rotation is visual only. `GetStringWidth`, `GetStringHeight`, `GetRect`, and
`SetPoint` all stay axis-aligned, so a rotated label measures and anchors as if
it were upright. `GetRotation()` returns the current angle
in radians.

The method turns the glyph vertices, so the whole text stays visible. It works on
any FontString, and the rotation holds across text changes, moves, and resizes.
It costs nothing per frame while the text stays still.

Inline `|T…|t` icons inside a rotated FontString do not turn with the text. They
draw as separate anchored regions. Plain text rotates correctly.

```lua
local fs = frame:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
fs:SetPoint("CENTER")
fs:SetText("Rotate me")
fs:SetRotation(math.rad(45))     -- 45 degrees counter-clockwise
fs:SetRotation(0)                -- back to upright
```

A `<FontString>` element takes a `degrees` or a `radians` attribute. It turns
the text around the center. If the element has both, `radians` is used:

```xml
<FontString parentKey="SideLabel" inherits="GameFontNormal" text="Side" degrees="90"/>
```

## `editBox:SetCursorPosition(position)`

Moves the text cursor to `position` in the edit box, and clears any selected
text. `position` is a 0-based offset in bytes. For plain ASCII text a byte
offset is the same as a character index. The engine limits an out-of-range
value to the text length, so `editBox:SetCursorPosition(string.len(text))`
always lands at the end.

## `editBox:GetCursorPosition()`

Returns the cursor's current offset in the edit box, in bytes.

```lua
local box = ChatFrameEditBox
box:SetText("hello world")
box:SetCursorPosition(5)          -- cursor after "hello"
print(box:GetCursorPosition())    -- 5
```

## `editBox:GetUTF8CursorPosition()`

Returns the cursor position as a character count, not a byte count. For text
with only ASCII characters this equals `GetCursorPosition`. For text with
multibyte characters it counts characters, so the two values differ.

## `editBox:ClearHighlightText()`

Clears the selected text, leaving the cursor where it is.

## `editBox:HasFocus()`

Returns `true` if this edit box has keyboard focus.

## `GetCurrentKeyBoardFocus()`

Returns the edit box that has keyboard focus. If no edit box has focus, it
returns `nil`.

```lua
local box = GetCurrentKeyBoardFocus()
if box then print(box:GetName()) end
```

## `editBox:HasText()`

Returns `true` if the edit box holds any text.

## `editBox:SetHighlightColor(r, g, b [, a])`

Sets the color of the text-selection highlight. Each value is `0` to `1`.
Alpha is optional and defaults to `1`. The new color shows the next time the
box paints a selection.

```lua
ChatFrameEditBox:SetHighlightColor(1, 0, 0)   -- red selection
```

## `editBox:GetHighlightColor()`

Returns the selection-highlight color as four numbers: `r, g, b, a`, each `0`
to `1`.

## `editBox:SetCountInvisibleLetters(count)` / `editBox:IsCountInvisibleLetters()`

Whether the edit box's `SetMaxLetters` limit counts the characters of color
codes and a hyperlink's hidden part. Off by default: only the letters you
see count. Turn it on for text whose real limit is in bytes, such as a
macro body.

```lua
box:SetMaxLetters(12)
box:SetText("|cffff0000abcdefg|r")   -- kept whole: 7 letters
box:SetCountInvisibleLetters(true)
box:SetText("|cffff0000abcdefg|r")   -- "|cffff0000ab": the code counts as 10
```

XML sets it with the EditBox attribute `countInvisibleLetters="true"`.
Only the limit changes. `GetNumLetters` still counts only the letters you
see, and the cursor moves over letters as before.

## `editBox:SetReadOnly(readOnly)` / `editBox:IsReadOnly()`

Sets or returns whether the edit box is read-only. The default is `false`.

In a read-only box, the user cannot type, cut, paste, or delete text. The
user can still select text and copy it. These keys also do not change the
text:

- Up and Down, and Ctrl+P and Ctrl+N, do not show history lines.
- Enter in a multi-line box does not add a line break.
- A cut (Ctrl+X or Shift+Delete) copies the selection. The text stays in the
  box.

Code can still change the text. `SetText`, `SetNumber`, and `Insert` work as
usual. Key scripts such as `OnEnterPressed`, `OnTabPressed`,
`OnEscapePressed`, and `OnKeyDown` still run. The input method (IME) stays
off in a read-only box, as it does in a password box.

```lua
box:SetText(link)
box:SetReadOnly(true)
box:SetFocus()
box:HighlightText()   -- the user can copy the link but not change it
```

XML sets it with the EditBox attribute `readOnly="true"`.

## `editBox:ClearHistory()`

Removes every line from the up/down input history. The history line limit
(`SetHistoryLines`) stays, so the box keeps recording new lines afterward.
Does nothing when the box has no history.

## `editBox:Enable()` / `editBox:Disable()` / `editBox:IsEnabled()`

`editBox:Disable()` removes the keyboard focus from the box and runs its
`OnDisable` script. `editBox:Enable()` runs its `OnEnable` script.
`editBox:IsEnabled()` returns `true` or `false`.

- A disabled box still gets the focus when the user clicks it, or when you
  call `editBox:SetFocus()`.
- Each call runs the script, also when the box is already in that state.

## `slider:Enable()` / `slider:Disable()` / `slider:SetEnabled(enabled)` / `slider:IsEnabled()`

`slider:Disable()` stops the mouse from moving the slider and runs its
`OnDisable` script. `slider:Enable()` lets the mouse move it again and runs
its `OnEnable` script. `slider:SetEnabled(enabled)` calls `Enable()` when
`enabled` is true, and `Disable()` when it is false or nil.
`slider:IsEnabled()` returns `true` or `false`.

- A disabled slider still runs its `OnMouseDown` and `OnMouseUp` scripts,
  and `slider:SetValue()` still changes its value.
- Each call runs the script, also when the slider is already in that state.

## `slider:SetValue(value [, treatAsMouseEvent])` and `OnValueChanged(self, value, userInput)`

`slider:SetValue(value)` rounds `value` to the nearest value step above the
minimum, then clamps it to the range. A value at or above the maximum is
not rounded, so the slider can always reach its maximum.

`OnValueChanged` gets a second argument, `userInput`. It is `true` when the
mouse moved the slider, and `false` when code set the value.

- If the new value is within `0.0000002` of the current value, nothing
  changes and `OnValueChanged` does not run.
- A value from the mouse always runs `OnValueChanged`, also when the value
  does not change. The slider rounds it only when
  `slider:GetObeyStepOnDrag()` is `true`.
- If `treatAsMouseEvent` is `true`, `SetValue` handles `value` as a value
  from the mouse, and `userInput` is `true`.

```lua
slider:SetScript("OnValueChanged", function(self, value, userInput)
    if userInput then SetCVar("myVolume", value) end
end)
```

## `slider:SetObeyStepOnDrag(obeyStepOnDrag)` / `slider:GetObeyStepOnDrag()`

Sets and returns whether the slider rounds a dragged value to the value
step. The value is `true` when the slider is created. Set it to `false` to
let the thumb move freely between steps. In XML, use the `obeyStepOnDrag`
attribute of `<Slider>`. If `obeyStepOnDrag` is `nil` or missing, the method
gives a usage error.

## `slider:SetStepsPerPage(stepsPerPage)` / `slider:GetStepsPerPage()`

Sets and returns how many value steps a click outside the thumb moves the
value. The value moves toward the click, and no drag starts. A click on the
thumb starts a drag. The value is `0` when the slider is created: then a
click anywhere moves the thumb to the cursor and starts a drag. In XML, use
the `stepsPerPage` attribute of `<Slider>`.

- The slider keeps the value as a whole number from `-128` to `127`. A
  larger value wraps around: for example, `200` becomes `-56`. A value less
  than `1` does not move the value.

## `slider:IsDraggingThumb()`

Returns `true` while the mouse drags the slider, and `false` at other times.

## `OnEnable` and `OnDisable` (scripts)

Every frame can have an `OnEnable` and an `OnDisable` script. Set them with
`SetScript`, `HookScript`, or in XML. A button runs `OnEnable` when
`button:Enable()` enables it, and `OnDisable` when `button:Disable()`
disables it. A button does not run them when its state does not change. An
edit box or a slider runs them from its `Enable()` and `Disable()`.

```lua
button:SetScript("OnDisable", function(self) self:SetAlpha(0.5) end)
button:SetScript("OnEnable", function(self) self:SetAlpha(1) end)
```

## `OnMinMaxChanged(self, min, max)` (script)

A slider or a status bar runs this script when `SetMinMaxValues` changes
its range. `min` and `max` are the new range. Set it with `SetScript`,
`HookScript`, or in XML.

- A call that does not change the range does not run the script.
- The script runs before the frame applies its value to the new range, so
  `OnValueChanged` runs after it.
- A status bar whose `min` is more than its `max` gets `max` for both.
- The range in the frame's XML also runs the script when the frame loads.

```lua
bar:SetScript("OnMinMaxChanged", function(self, min, max)
    self.text:SetText(min .. " - " .. max)
end)
```

## `statusBar:SetReverseFill(isReverseFill)` / `statusBar:GetReverseFill()`

`statusBar:SetReverseFill(true)` makes the bar fill from the right edge. A
vertical bar fills from the top edge. `statusBar:GetReverseFill()` returns
`true` or `false`.

- The bar texture shows the same part of its image as in a normal fill. Only
  the side that the fill grows from changes.
- The fill style `Enum.StatusBarFillStyle.Reverse` has the same result.

## `statusBar:SetRotatesTexture(rotatesTexture)` / `statusBar:GetRotatesTexture()`

`statusBar:SetRotatesTexture(true)` turns the image of the bar texture by a
quarter turn. Use it to put a horizontal bar image on a vertical bar.
`statusBar:GetRotatesTexture()` returns `true` or `false`.

## `statusBar:SetFillStyle(fillStyle)` / `statusBar:GetFillStyle()`

Sets how the bar fills as its value increases. `fillStyle` is a value of
`Enum.StatusBarFillStyle`, or its name as a string:

| Value | String | Fill |
|---|---|---|
| `Enum.StatusBarFillStyle.Standard` (0) | `"STANDARD"` | From the left edge, or from the bottom edge of a vertical bar. This is the default. |
| `Enum.StatusBarFillStyle.StandardNoRangeFill` (1) | `"STANDARD_NO_RANGE_FILL"` | As `Standard`. A bar whose `min` and `max` are equal shows full, but a bar whose `min` and `max` are both 0 shows empty. |
| `Enum.StatusBarFillStyle.Center` (2) | `"CENTER"` | From the center to the two edges. |
| `Enum.StatusBarFillStyle.Reverse` (3) | `"REVERSE"` | From the right edge, or from the top edge of a vertical bar. |

`statusBar:GetFillStyle()` returns the number.

- A string is not case-sensitive. Any other value is an error.
- The `Center` style ignores `statusBar:SetReverseFill()`.
- The bar texture covers only the filled part of the bar. A region that is
  anchored to `statusBar:GetStatusBarTexture()` moves with the edge of the
  fill. When the bar is empty, the texture has a size of 0 along the fill,
  at the start edge.

```lua
bar:SetFillStyle(Enum.StatusBarFillStyle.Center)
```

You can also set the three values in XML. A `StatusBar` takes the
`reverseFill`, `rotatesTexture` and `fillStyle` attributes. `fillStyle`
takes the string names in the table. A name that is not in the table
changes nothing.

```xml
<StatusBar name="MyBar" reverseFill="true" fillStyle="CENTER">
    <BarTexture file="Interface\TargetingFrame\UI-StatusBar"/>
</StatusBar>
```

## `statusBar:SetTimerDuration(duration [, interpolation [, direction]])` / `statusBar:GetTimerDuration()`

`statusBar:SetTimerDuration(duration)` gives the bar a timer. The bar then
fills by itself on each frame from the time span of `duration`, a
[duration object](DurationUtil.md#c_durationutilcreateduration). Your code does not call
`SetValue` on each frame. `statusBar:GetTimerDuration()` returns the
duration object of the timer, or `nil` when the bar has no timer.

`direction` is a value of `Enum.StatusBarTimerDirection`:

| Value | Fill |
|---|---|
| `Enum.StatusBarTimerDirection.ElapsedTime` (0) | The bar fills as the time goes. This is the default. |
| `Enum.StatusBarTimerDirection.RemainingTime` (1) | The bar empties as the time goes. |

```lua
local duration = UnitCastingDuration("target")
if duration then
    bar:SetTimerDuration(duration, Enum.StatusBarInterpolation.Immediate,
        Enum.StatusBarTimerDirection.ElapsedTime)
end
```

- The bar keeps the duration object, not a copy. If you change the time
  span of the object later, the bar shows the change on the next frame.
- After the end time, the bar stays full (`ElapsedTime`) or empty
  (`RemainingTime`). The timer stays on the bar.
- A zero time span shows an empty bar. With the `StandardNoRangeFill` fill
  style, it shows a full bar.
- While the bar has a timer, `GetValue()` returns 0 and `GetMinMaxValues()`
  returns 0, 0. The timer does not run the `OnValueChanged` script.
- `SetValue` does nothing on a bar with a timer. `SetMinMaxValues` removes
  the timer and runs `OnMinMaxChanged`. The bar then has no value:
  `GetValue()` returns the minimum, and the fill does not change until the
  next `SetValue`.
- A hidden bar does not move. When it shows again, its fill is correct on
  its first frame.
- The bar keeps its fill style, from `SetFillStyle`, `SetReverseFill` and
  `SetRotatesTexture`. The bar texture moves with the fill, as it does
  for `SetValue`.
- `interpolation` is a value of `Enum.StatusBarInterpolation`. The default
  is `Immediate`. With `ExponentialEaseOut`, the fill eases from the fill
  that the bar showed before, and then follows the timer with the same ease
  (see [`statusBar:SetValue`](#statusbarsetvaluevalue--interpolation--statusbarsetminmaxvaluesmin-max--interpolation)).
  A jump in the time span then eases too.
- A `duration` that is not a duration object, or an enum argument that is
  not one of its values, is an error.

## `statusBar:SetValue(value [, interpolation])` / `statusBar:SetMinMaxValues(min, max [, interpolation])`

These are the usual `SetValue` and `SetMinMaxValues`, with an optional
`interpolation` argument. `interpolation` is a value of
`Enum.StatusBarInterpolation`:

| Value | Fill |
|---|---|
| `Enum.StatusBarInterpolation.Immediate` (0) | The fill shows the new value at once. This is the default. |
| `Enum.StatusBarInterpolation.ExponentialEaseOut` (1) | The fill eases from the fill that it showed before to the new value. |

```lua
healthBar:SetValue(UnitHealth("target"), Enum.StatusBarInterpolation.ExponentialEaseOut)
```

- On each frame, the remaining gap is multiplied by `exp(-18 * elapsed)`,
  with `elapsed` in seconds. The speed does not change with the frame rate.
- The ease works on the fill as a part of the bar. Thus, a full-bar jump
  takes the same time on each range: approximately 0.4 seconds.
- When the gap is less than 0.1% of the bar at the start of a frame, that
  frame shows the new value and the ease stops.
- `GetValue()` returns the new value at once. `OnValueChanged` runs one
  time, at the call, with the new value.
- A new eased value continues from the fill that the bar shows. An
  `Immediate` value stops the ease. This is also true when the value does
  not change.
- `SetMinMaxValues` uses `interpolation` only when the range changes and the
  bar has a value. Then the fill keeps its part of the bar and eases to the
  part that the value has in the new range.
- A hidden bar does not ease. It continues when it shows again.
- Any `interpolation` value other than `ExponentialEaseOut` works as
  `Immediate`. It does not cause an error.

## `statusBar:GetInterpolatedValue()` / `statusBar:IsInterpolating()` / `statusBar:SetToTargetValue()`

`statusBar:GetInterpolatedValue()` returns the value that the fill shows
now. While the bar eases, it is between the old value and the new value.
Else it is the same as `GetValue()`. `statusBar:IsInterpolating()` returns
`true` while the bar eases. `statusBar:SetToTargetValue()` stops the ease
and shows the value at once. When the bar does not ease, it does nothing.

## `statusBar:SetColorFill(colorR, colorG, colorB [, a])`

Fills the bar texture with one color. The values go from 0 to 1, and `a` is
1 when you do not give it. If the bar has no bar texture, the method makes
one in the `ARTWORK` layer.

```lua
bar:SetColorFill(0, 0.8, 0)
```

## `statusBar:SetStatusBarDesaturation(desaturation)` / `statusBar:GetStatusBarDesaturation()`

Sets how much color the bar texture loses, from 0 (full color) to 1 (gray).
This is `texture:SetDesaturation()` on the bar texture.
`statusBar:GetStatusBarDesaturation()` returns the value.

`statusBar:SetStatusBarDesaturated(desaturated)` sets the value to 1 when
`desaturated` is `true`, and to 0 when it is `false`.
`statusBar:IsStatusBarDesaturated()` returns `true` when the value is more
than 0.

- The value belongs to the bar texture. A new bar texture starts with full
  color.
- A bar with no bar texture ignores the setters and returns 0 or `false`.

## `editBox:IsInIMECompositionMode()`

Returns `1` while an input method (for example, one for Chinese, Japanese,
or Korean) composes text in the box. Returns `nil` at other times.

## `OnCharComposition(self, text)` (script)

An edit box runs this script each time an input method changes the text
that it composes. `text` is the composed text at that time.

## `OnTextChanged(self, userInput)` (script)

The `OnTextChanged` script gets one argument. `userInput` is `true` when the
user changed the text: by typing, deleting, pasting, with an input method,
or with `editBox:Insert`. It is `false` when `SetText` or `SetNumber`
changed the text. Handlers that read globals find the same value in `arg1`.

```lua
searchBox:SetScript("OnTextChanged", function(self, userInput)
    if userInput then
        RunSearch(self:GetText())
    end
end)
```

## `OnArrowPressed(self, key)` (script)

An edit box that has the focus runs this script when the user presses an
arrow key. `key` is `"LEFT"`, `"RIGHT"`, `"UP"`, or `"DOWN"`. Set it with
`SetScript`, `HookScript`, or in XML. Handlers that read globals find `key`
in `arg1`.

- Left and Right run the script after the box moves the cursor.
- Up and Down run the script only in a single-line box, and only when Alt
  is not down. In a box with history lines, the script runs after the box
  shows the history line.
- A box with `SetAltArrowKeyMode(true)` takes the arrow keys only when Alt
  is down. So it runs the script only for Left and Right with Alt down.

The return value of the handler has no effect.

```lua
searchBox:SetScript("OnArrowPressed", function(self, key)
    if key == "UP" then
        SelectPreviousResult()
    elseif key == "DOWN" then
        SelectNextResult()
    end
end)
```

## Edit box caret fixes

- A text that ends with a color code (`|cffffffff`), or that has a link with
  no end, does not freeze the client when the user presses Right or Delete.
  `SetText` can give a box such a text.
- In a single-line box, the caret moves over `|n` as two characters, as the
  box shows them.
- In a right-justified box, a click puts the caret on the correct character
  when the line has color codes, links, or characters that are not ASCII.

## `frame:SetResizeBounds(minWidth, minHeight [, maxWidth, maxHeight])`

A rename of the `SetMinResize` / `SetMaxResize` pair.
The max pair is applied only when both values are given.

## `frame:SetClampRectInsets(left, right, top, bottom)` / `frame:GetClampRectInsets()`

For a frame clamped to the screen (`SetClampedToScreen`), the rectangle kept
on screen is the frame's own rect with each edge moved by its inset, in the
frame's units and screen directions. A negative `left` or `bottom`, or a
positive `right` or `top`, grows that side: the frame stays that much further
from the screen edge. The opposite sign lets that much of the frame go off
screen. The clamp applies while the frame is moved, dragged or re-laid out.
`GetClampRectInsets` returns the four values, `0, 0, 0, 0` when none are set.

```lua
frame:SetClampedToScreen(true)
frame:SetClampRectInsets(0, 0, 0, -60)   -- keep 60 above the bottom
frame:SetClampRectInsets(0, 0, -25, 0)   -- the top 25 may leave the screen
```

When the grown rect is larger than the screen, it ends up flush with the
top right.

## `button:SetNormalFontObject(font)` / `button:GetNormalFontObject()`

Sets or gets the font of the button's text in its normal state. These
methods are the same as `button:SetTextFontObject(font)` and
`button:GetTextFontObject()`. The highlight and disabled font methods keep
their names.

```lua
button:SetNormalFontObject(GameFontHighlight)   -- same as SetTextFontObject
button:GetNormalFontObject()                    -- same as GetTextFontObject
```

## `button:SetMotionScriptsWhileDisabled(enabled)` / `button:GetMotionScriptsWhileDisabled()`

A disabled button does not run its `OnEnter` and `OnLeave` scripts, so it
cannot show a tooltip. When `enabled` is true, the disabled button runs
these two scripts when the mouse enters and leaves it. The button does not
show its highlight and does not change its text font. With no argument,
`SetMotionScriptsWhileDisabled` sets the value to false.
`GetMotionScriptsWhileDisabled()` returns `true` or `false`. The default
is `false`.

You can also set the value in XML with the `motionScriptsWhileDisabled`
attribute on a `Button` or `CheckButton`.

```lua
button:Disable()
button:SetMotionScriptsWhileDisabled(true)
button:SetScript("OnEnter", function()
    GameTooltip:SetOwner(this, "ANCHOR_RIGHT")
    GameTooltip:SetText("Not available yet")
end)
button:SetScript("OnLeave", function() GameTooltip:Hide() end)
```

```xml
<Button name="MyButton" motionScriptsWhileDisabled="true"/>
```

## `button:SetEnabled(enabled)`

If `enabled` is true, the button is enabled, the same as `button:Enable()`.
If `enabled` is false or `nil`, the button is disabled, the same as
`button:Disable()`. You can call this method on buttons and check buttons.

```lua
button:SetEnabled(GetMoney() >= cost)
```

## `region:IsProtected()` / `region:CanChangeProtectedState()`

No frame is protected. `region:IsProtected()` returns `isProtected,
isProtectedExplicitly`, and both values are always `nil`.
`region:CanChangeProtectedState()` always returns `1`. Libraries such as
AceHook-3.0 call these methods before they hook the scripts of a frame.
You can call both methods on frames, textures, and font strings.

## `frame:CanChangeAttribute()` / `frame:AllowAttributeChanges()`

Code can always change the attributes of a frame.
`frame:CanChangeAttribute()` always returns `1`.
`frame:AllowAttributeChanges()` does nothing.

## `frame:SetPropagateKeyboardInput([propagate])` / `frame:GetPropagateKeyboardInput()`

Sets or gets whether the frame passes keys on to the frames below it.

A frame with an `OnKeyDown` or `OnKeyUp` script takes each key that it
gets. The frames below it and the key bindings do not get that key. When
`propagate` is true, the `OnKeyDown` and `OnChar` scripts of the frame
run, and then the key goes on to the frames below and to the key bindings.

- `propagate` is `false` when you omit it.
- `GetPropagateKeyboardInput` returns `true` or `false`.
- A frame that passes a key on does not get the `OnKeyUp` script for that
  key. The frame that takes the key gets it.

```lua
-- Print each key without blocking movement or key bindings.
local f = CreateFrame("Frame", nil, UIParent)
f:EnableKeyboard(true)
f:SetPropagateKeyboardInput(true)
f:SetScript("OnKeyDown", function() print(arg1) end)
```

You can also set the value in XML with the `propagateKeyboardInput`
attribute:

```xml
<Frame name="MyKeyWatcher" enableKeyboard="true" propagateKeyboardInput="true"/>
```

## `frame:SetPropagateMouseMotion(propagate)` / `frame:CanPropagateMouseMotion()`

Sets or gets whether the frame passes mouse motion on to the next frame
under the cursor.

Usually only the top mouse-enabled frame under the cursor gets mouse
motion. When that frame passes motion on, the next mouse-enabled frame
under the cursor also gets it, and that frame can pass it on too. The next
frame is the frame below in the draw order. It is not always the parent.

Each frame that gets motion gets `OnEnter` when the cursor comes to it, and
`OnLeave` when the cursor goes away from it. When the cursor moves from a
frame onto a child that passes motion on, the frame does not get `OnLeave`.

- `CanPropagateMouseMotion` returns `true` or `false`. The default is
  `false`.
- `propagate` is necessary. A change takes effect when the cursor moves.
- Clicks do not pass on with motion. For clicks, use
  [`frame:SetPropagateMouseClicks`](#framesetpropagatemouseclickspropagate--framecanpropagatemouseclicks).
- In XML, `propagateMouseInput="Motion"` or `propagateMouseInput="Both"` on
  a frame sets the value to `true`. `propagateMouseInputMask="Motion"` or
  `"Both"` keeps the frame from passing motion on, also after a call to
  `SetPropagateMouseMotion(true)`.

```lua
local row = CreateFrame("Button", nil, UIParent)
row:SetWidth(200)
row:SetHeight(20)
row:SetPoint("CENTER")
row:SetScript("OnEnter", function(self) self:LockHighlight() end)
row:SetScript("OnLeave", function(self) self:UnlockHighlight() end)

local close = CreateFrame("Button", nil, row)
close:SetWidth(16)
close:SetHeight(16)
close:SetPoint("RIGHT")
close:SetPropagateMouseMotion(true)
-- The row keeps its highlight while the cursor is on the close button.
```

## `frame:IsMouseMotionFocus()`

Returns `true` when the frame gets mouse motion at the cursor, and `false`
when it does not. It returns `true` for each frame in
[`GetMouseFoci()`](#getmousefoci).

## `frame:SetMouseClickEnabled(enabled)` / `frame:SetMouseMotionEnabled(enabled)`

Sets whether the frame takes mouse clicks and whether it takes mouse
motion. `frame:EnableMouseMotion(enable)` is the same as
`frame:SetMouseMotionEnabled(enable)`. With no argument, these methods turn
the input off. `frame:IsMouseClickEnabled()` and
`frame:IsMouseMotionEnabled()` return `true` or `false`.

Mouse motion is `OnEnter` and `OnLeave`. Mouse clicks are `OnMouseDown`,
`OnMouseUp` and the clicks of a button. The two are separate:

- A frame that takes only motion gets `OnEnter` and `OnLeave`. A click on it
  goes to the next frame under the cursor that takes clicks.
- A frame that takes only clicks never gets `OnEnter` or `OnLeave`. The
  frame under it keeps the mouse motion. A click on the frame goes to the
  frame.

When you turn off the clicks of a frame while you hold a mouse button on
it, the frame does not get the `OnMouseUp` of that press. When you turn off
the motion of a frame that is under the cursor, the frame gets `OnLeave`
immediately.

`frame:EnableMouse(enable)` sets both values. `frame:IsMouseEnabled()`
returns `1` when the frame takes both clicks and motion, and `nil` when it
does not.

In XML, `enableMouseClicks="true"` and `enableMouseMotion="true"` on a frame
turn on one value each. `enableMouse="true"` turns on both.

```lua
local overlay = CreateFrame("Frame", nil, UIParent)
overlay:SetAllPoints(UIParent)
overlay:SetMouseMotionEnabled(true)
overlay:SetScript("OnEnter", function() print("over the overlay") end)
-- Clicks go through the overlay to the frames under it.
```

## `frame:SetPropagateMouseClicks(propagate)` / `frame:CanPropagateMouseClicks()`

Sets or gets whether a click on the frame also goes to the next frame under
the cursor that takes clicks.

Each frame gets `OnMouseDown`, and then `OnMouseUp`, from top to bottom. The
next frame can pass the click on too.

- `CanPropagateMouseClicks` returns `true` or `false`. The default is
  `false`.
- `propagate` is necessary.
- `OnMouseUp` gets a second argument, `upInside`: `true` when the cursor is
  on the frame when you release the button.
- In XML, `propagateMouseInput="Clicks"` or `propagateMouseInput="Both"` on
  a frame sets the value to `true`. `propagateMouseInputMask="Clicks"` or
  `"Both"` keeps the frame from passing clicks on, also after a call to
  `SetPropagateMouseClicks(true)`.
- Each frame that a click goes to can start its own drag, if it is
  registered for drags with that button.

## `frame:SetPassThroughButtons(...)`

Sets the mouse buttons that go through the frame.

A click with one of these buttons does not go to the frame. The frame gets
no `OnMouseDown`, `OnMouseUp` or `OnClick` for it. The click goes to the
next frame under the cursor that takes clicks. If there is no such frame,
the click goes to the game world. The frame still gets clicks with all
other buttons, and it still gets `OnEnter` and `OnLeave`.

- The arguments are button names: `LeftButton` (or `Button1`),
  `RightButton` (or `Button2`), `MiddleButton` (or `Button3`), and `Button4`
  to `Button31`. Case is not important. The function ignores other names.
  An argument that is not a string is an error.
- Each call replaces the list. Call it with no arguments to clear the
  list.
- If you press a button while you hold a different button, the click goes
  to the frame that got the first click.
- In XML, use the `passThroughButtons` attribute with a list of names:

```xml
<Frame name="MyPin" enableMouse="true" passThroughButtons="RightButton"/>
```

```lua
-- A map pin that shows a tooltip and takes left-clicks.
-- A right-click goes to the map under the pin.
pin:SetPassThroughButtons("RightButton")
```

## Scripts on textures and font strings

Textures and font strings take scripts, as frames do. `SetScript`,
`GetScript`, `HookScript` and `HasScript` work on them as on a frame. A
texture or a font string takes these scripts:

- `OnLoad(self)` runs once, after the object loads from XML.
- `OnShow(self)` and `OnHide(self)` run when the object becomes visible and
  when it stops being visible. Showing or hiding its parent frame counts.
- `OnEnter(self, motion)` and `OnLeave(self, motion)`.
- `OnMouseDown(self, button)` and `OnMouseUp(self, button, upInside)`.
  `upInside` is `true` when the cursor is still over the object.
- `OnMouseWheel(self, delta)`. `delta` is `1` or `-1`.

A different script name gives the error `doesn't have a "name" script`.

`SetScript` does not turn on the mouse input of the object. The mouse
scripts run only after you turn the input on
([mouse input on textures and font strings](#mouse-input-on-textures-and-font-strings)).

In XML, put a `<Scripts>` element inside the `<Texture>` or the
`<FontString>`. `function=` and `method=` work as on frames. An `OnEnter`,
`OnLeave`, `OnMouseDown` or `OnMouseUp` handler turns on clicks and motion.
An `OnMouseWheel` handler turns on the wheel. To keep the input off, add
`autoEnableInput="false"` to the handler.

```xml
<FontString parentKey="Label" inherits="GameFontNormal" text="Hover me">
    <Scripts>
        <OnEnter>
            GameTooltip:SetOwner(self, "ANCHOR_TOP")
            GameTooltip:SetText("A tooltip on a font string")
        </OnEnter>
        <OnLeave function="GameTooltip_Hide"/>
    </Scripts>
</FontString>
```

## Mouse input on textures and font strings

A texture or a font string can take mouse clicks, mouse motion and the
mouse wheel, as a frame does. These methods work on textures and font
strings:

- `EnableMouse(enable)`, `IsMouseEnabled()`
- `EnableMouseMotion(enable)`, `SetMouseMotionEnabled(enabled)`,
  `IsMouseMotionEnabled()`
- `SetMouseClickEnabled(enabled)`, `IsMouseClickEnabled()`
- `EnableMouseWheel(enable)`, `IsMouseWheelEnabled()`
- `SetPropagateMouseMotion(propagate)`, `CanPropagateMouseMotion()`
- `SetPropagateMouseClicks(propagate)`, `CanPropagateMouseClicks()`
- `SetPassThroughButtons(...)`
- `IsMouseMotionFocus()`

Each method works as the frame method of the same name. With no argument,
the enable methods turn the input off. `IsMouseEnabled()` returns `true`
when the object takes both clicks and motion, and `false` when it does not.

The object takes input only while it is visible. Frames, textures and font
strings under the cursor compete by draw order. The object drawn on top gets
the input:

- A higher strata, then a higher frame level, is on top.
- At the same strata and level, a texture or a font string is on top of
  every frame.
- In one frame level, a higher draw layer is on top, and a font string is
  on top of a texture in the same layer.

When an object is hidden or its motion is turned off while it is under the
cursor, it gets `OnLeave` with `motion` set to `false`. When it is hidden
or its clicks are turned off while you hold a button on it, it does not get
the `OnMouseUp` of that press.

```lua
local icon = frame:CreateTexture(nil, "OVERLAY")
icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
icon:SetWidth(24)
icon:SetHeight(24)
icon:SetPoint("CENTER")
icon:EnableMouse(true)
icon:SetScript("OnMouseUp", function(self, button, upInside)
    if upInside then
        print("clicked with " .. button)
    end
end)
```

## `frame:SetDontSavePosition([dontSave])` / `frame:GetDontSavePosition()`

Sets or gets whether the client saves the position of the frame.

The client saves the position and size of each named frame that the user
moved or sized to `layout-cache.txt`. At the next login, the client puts
the frame back there. When `dontSave` is true, the client does not save the
frame. Use this for a frame whose position your addon saves itself.

- `dontSave` is `true` when you omit it.
- `GetDontSavePosition` returns `1` or `nil`.

You can also set the value in XML with the `dontSavePosition` attribute:

```xml
<Frame name="MyAddonFrame" movable="true" dontSavePosition="true"/>
```

## `frame:SetUsingParentLevel(usingParentLevel)` / `frame:IsUsingParentLevel()`

Sets or gets whether the frame uses the frame level of its parent.

A child frame usually has a frame level one more than its parent. When
`usingParentLevel` is true, the frame has the same level as its parent. The
frame stays at that level when you call `SetFrameLevel`, when you give it a
new parent, and when its parent's level changes with its children.

- `IsUsingParentLevel` returns `true` or `false`. The default is `false`.
- When you set the value to `false`, the frame keeps its current level.

You can also set the value in XML with the `useParentLevel` attribute:

```xml
<Frame name="MyFrame">
    <Frames>
        <Frame parentKey="Background" useParentLevel="true" setAllPoints="true"/>
    </Frames>
</Frame>
```

## `frame:SetClipsChildren(clipsChildren)` / `frame:DoesClipChildren()`

Sets or gets whether the frame clips its child frames.

When `clipsChildren` is true, the textures and font strings of the frame, and
each frame under the frame, draw only inside the rectangle of the frame. The
parts outside the rectangle are not shown, and the mouse does not touch the
frames under it there. A point on the edge of the rectangle is inside.

The clipped frames keep their frame strata and frame levels. A frame under
two clipping frames draws only where both rectangles overlap.

- `clipsChildren` is required: no argument or `nil` raises
  `Usage: self:SetClipsChildren(clipsChildren)`. Any other value is true
  except `false`, so `0` turns clipping on.
- `DoesClipChildren` returns `true` or `false`. The default is `false`.
- The rectangle is the area of the frame less its hit rect insets.

You can also set the value in XML with the `clipChildren` attribute:

```xml
<Frame name="MyList" clipChildren="true">
    <Size x="200" y="100"/>
</Frame>
```

## `frame:SetAlphaGradient(index, gradient)` / `frame:ClearAlphaGradient()` / `frame:HasAlphaGradient()`

Fades what the frame draws near its edges.

- `index` is `0` or `1`. Index `0` is the left and top edges. Index `1` is
  the right and bottom edges. Any other whole number is accepted and does
  nothing, and a fraction rounds toward `0`. A value outside the 32-bit
  integer range raises an error.
- `gradient` is a vector from `CreateVector2D(x, y)`. `x` is the length of
  the fade in from the left or right edge. `y` is the length of the fade in
  from the top or bottom edge. The lengths use the scale of the frame. A
  length of `0` gives no fade at that edge. `x` and `y` must be finite
  numbers, or the call raises `Usage: self:SetAlphaGradient(index, gradient)`.

At the edge, the alpha is `0`. The alpha increases in a straight line to full
alpha at the end of the length. The fade applies to the textures and font
strings of the frame and to all frames under it.

The fade shows only when the frame clips its children
(`frame:SetClipsChildren(true)`), or when the frame is the scroll child of a
ScrollFrame. A frame inside it that also clips, or that is a scroll child,
uses only its own gradient: the outer fade does not reach the content of that
frame. `HasAlphaGradient` returns `true` after you set a gradient, also when
the frame does not clip and when the index did nothing. `ClearAlphaGradient`
removes the gradient of both indexes.

```lua
list:SetClipsChildren(true)
list:SetAlphaGradient(0, CreateVector2D(0, 40)) -- fade 40 in from the top
list:SetAlphaGradient(1, CreateVector2D(0, 40)) -- fade 40 in from the bottom
```

`scrollBox:SetEdgeFadeLength(length)` uses this method.

Limits:

- A texture that is desaturated (`SetDesaturation` above `0`) or that has a
  mask does not fade.
- With the OpenGL renderer (`gxApi` set to `opengl`), nothing fades.

## `frame:DesaturateHierarchy(desaturation [, excludeRoot])`

Sets the desaturation of each texture of the frame and of all frames under it.
`desaturation` is a number from `0` (full color) to `1` (grayscale), as for
`texture:SetDesaturation(amount)`. When `excludeRoot` is true, the textures
of the frame itself do not change; any value except `false` and `nil` is true.
A value of `desaturation` that is not a finite number raises an error.

The method sets the value on each texture, so `texture:GetDesaturation()`
returns the new value after the call. A texture that you add later keeps its
own value. Font strings and models do not change.

```lua
button:DesaturateHierarchy(1) -- gray
button:DesaturateHierarchy(0) -- full color again
```

## `frame:GetBoundsRect()`

Returns `left, bottom, width, height` of the smallest rectangle that holds
the frame, its shown textures and font strings, and its shown child frames
with their contents. The values use the scale of the frame, as
`region:GetRect()` does. A scroll frame does not include its scroll child.
If the rectangle is empty, the method returns nothing.

## `frame:HookScript(scriptType, handler)`

Adds `HookScript` to every frame. The previously-set handler runs first,
then `handler`. Both get the same arguments: `(self, event, ...)` for
`OnEvent` and `(self, ...)` for every other script, with every argument
the script has. Handlers that read the `this` / `event` / `argN` globals
keep working too.

- When the script has no handler yet, `handler` becomes the handler, and
  `GetScript` returns it.
- An error in `handler` is shown like any other script error, through the
  error handler (`geterrorhandler()`). The previous handler still runs.
- `HookScript` returns `true` when it adds `handler`.
- Errors: `<name>:HookScript(): Usage: ("frameScriptTypeName",
  function[, bindingType])` for bad arguments, and `<name>:HookScript():
  Doesn't have a "<type>" script` for an unknown script type. `<name>` is
  `<unnamed>` for a frame with no name.
- Textures, FontStrings, animations and animation groups have the same
  `HookScript`. They have no intrinsic scripts, so a `bindingType` other
  than `LE_SCRIPT_BINDING_TYPE_EXTRINSIC` adds nothing and returns `false`.

```lua
button:HookScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
    GameTooltip:SetText("hello")
    GameTooltip:Show()
end)
```

`HookScript` takes an optional third argument, `bindingType`. With
`LE_SCRIPT_BINDING_TYPE_INTRINSIC_PRECALL` or
`LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL`, the hook goes on that
[intrinsic script](#script-binding-types) instead of the handler. The
intrinsic script must exist. If it does not exist, `HookScript` adds
nothing and returns `false`. A number that is not a binding type also
returns `false`.

## Script binding types

Each script of a frame has three parts. They run in this order:

| Constant | Value | Part |
|---|---|---|
| `LE_SCRIPT_BINDING_TYPE_INTRINSIC_PRECALL` | 0 | The intrinsic script that runs first |
| `LE_SCRIPT_BINDING_TYPE_EXTRINSIC` | 1 | The handler |
| `LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL` | 2 | The intrinsic script that runs last |

The intrinsic scripts come from an
[`intrinsic` frame type](XMLUtil.md#intrinsic-frame-types-in-xml). `HookScript` with
a `bindingType` adds a hook to an intrinsic script that exists.

- `SetScript(scriptType, handler)` sets the handler only.
  `SetScript(scriptType, nil)` removes the handler, and the intrinsic
  scripts still run.
- `GetScript(scriptType)` returns the handler. It returns `nil` when the
  script has only intrinsic scripts.
- `GetScript(scriptType, bindingType)` returns one part. It returns `nil`
  when the part is empty, or when `bindingType` is a number that is not a
  binding type.
- `HookScript(scriptType, hook)` hooks the handler, so the hook runs before
  the postcall script.
- An error in one part is shown through the error handler. The other parts
  still run.

```lua
local f = CreateFrame("EventFrame")
f:SetScript("OnShow", nil)
print(f:GetScript("OnShow", LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL))
```

## `smf:SetHyperlinksEnabled(enabled)` / `smf:GetHyperlinksEnabled()`

On ScrollingMessageFrame and SimpleHTML frames. With hyperlinks off, the
frame's `OnHyperlinkEnter` and `OnHyperlinkClick` scripts don't run. The
links still show in the text. `OnHyperlinkLeave` still runs, so a tooltip
that was open when you turned hyperlinks off still closes. Hyperlinks are on
by default. If you call `SetHyperlinksEnabled()` with no argument, it turns
them on.

```lua
ChatFrame1:SetHyperlinksEnabled(false)   -- links in this chat window stop reacting
ChatFrame1:GetHyperlinksEnabled()        -- false
```

## `smf:GetMessageInfo(index)`

On ScrollingMessageFrame. Returns one message of the frame: its text, its
color, and the extra values that `AddMessage` got for the message. Index 1 is
the oldest message, and `smf:GetNumMessages()` is the index of the newest
message. If no message has the index, the function returns nothing. If
`index` is not a number, the function gives an error.

- `text` is the text that the frame keeps, with its color codes.
- `r`, `g` and `b` are the color that the frame shows for the message. After
  `UpdateColorByID` changes the color, these values also change. The frame
  keeps each color value in steps of 1/255, so `0.5` returns as `0.50196…`.
- `smf:AddMessage(text, r, g, b, ...)` keeps all the values after `b`.
  `GetMessageInfo` returns these values in the same order, nil values
  included.

An addon that replaces `AddMessage` and gives only `text, r, g, b` to the
original function removes the extra values.

```lua
ChatFrame1:AddMessage("hello", 1, 0.5, 0, 7, "extra")
ChatFrame1:GetMessageInfo(ChatFrame1:GetNumMessages())
-- "hello", 1, 0.50196078431373, 0, 7, "extra"

for i = 1, ChatFrame1:GetNumMessages() do
    local text, r, g, b = ChatFrame1:GetMessageInfo(i)   -- oldest message first
end
```

## `smf:BackFillMessage(text, r, g, b, ...)`

On ScrollingMessageFrame. Adds a message as the oldest message of the frame.
`AddMessage` adds the newest message. `BackFillMessage` adds history behind
the messages that the frame already has. An addon that rebuilds a frame from
a history walks the history from the newest entry to the oldest and adds each
entry with this function. The messages that the frame already has do not
move.

- `text`, `r`, `g`, `b` and the extra values work as in `AddMessage`.
  Without `r`, `g` and `b`, the message takes the color of the frame's font.
  `GetMessageInfo` returns the extra values after the color.
- If the frame is at its line limit (`SetMaxLines`), the function drops the
  message, because the message is older than each message that the frame
  keeps.
- If the frame is scrolled to the bottom, the frame shows the message when
  there is room above its other lines. If the frame is scrolled up, the frame
  keeps its view.

```lua
ChatFrame1:BackFillMessage("older", 1, 1, 1)
ChatFrame1:GetMessageInfo(1)   -- "older", 1, 1, 1
```

## `smf:RemoveMessagesByPredicate(predicate)`

On ScrollingMessageFrame. Removes the messages that `predicate` selects. The
function calls `predicate(text, r, g, b, ...)` for each message, from the
oldest to the newest, with the values that `GetMessageInfo` returns for the
message. If `predicate` returns true, the function removes the message. The
other messages keep their order. If `predicate` is not a function, the
function gives an error.

- The function calls `predicate` for all messages before it removes any
  message. If `predicate` gives an error for a message, the frame keeps that
  message.
- If `predicate` adds, removes or clears messages, or calls `SetMaxLines`,
  the function stops and removes no message.
- The frame keeps its scroll offset (`GetScrollOffset`). If fewer messages
  remain than the offset, the offset becomes the oldest message.
- The frame shows the lines that remain at once. If no message remains, the
  result is the same as `smf:Clear()`.

```lua
-- remove the messages that were added with the extra value 7
ChatFrame1:RemoveMessagesByPredicate(function(text, r, g, b, id)
    return id == 7
end)
```

## `smf:TransformMessages(predicate, transformFunction)`

On ScrollingMessageFrame. Changes the messages that `predicate` selects. The
function calls `predicate(text, r, g, b, ...)` for each message, from the
oldest to the newest, with the values that `GetMessageInfo` returns for the
message. If `predicate` returns true, the function calls `transformFunction`
with the same values. The message then gets the values that
`transformFunction` returns. If `predicate` or `transformFunction` is not a
function, the function gives an error.

- `transformFunction` returns `text, r, g, b, ...` in the order of the
  `AddMessage` arguments. Without `r`, `g` and `b`, the message takes the
  color of the frame's font. `GetMessageInfo` returns the extra values after
  the color.
- If the text is not a string or a number, the message shows as an empty
  line. `GetMessageInfo` then returns nil as the text.
- `UpdateColorByID` finds a changed message by its new values, as for a
  message that `AddMessage` adds.
- A changed message shows at full alpha. It fades again from the start, as a
  new message does.
- If `predicate` or `transformFunction` gives an error for a message, the
  frame keeps that message as it was.
- If one of the two functions adds, removes or clears messages, or calls
  `SetMaxLines`, the function stops at that message.
- The frame keeps its scroll offset and shows the changed lines at once.

```lua
-- show the messages that were added with the extra value 7 in red
ChatFrame1:TransformMessages(function(text, r, g, b, id)
    return id == 7
end, function(text, r, g, b, ...)
    return text, 1, 0, 0, ...
end)
```

## `smf:SetScrollOffset(offset)` / `smf:GetScrollOffset()` / `smf:GetMaxScrollRange()` / `smf:ScrollByAmount(amount)`

On ScrollingMessageFrame. The scroll offset is the number of lines that the
frame is scrolled away from the newest message. When the frame is not
scrolled, the offset is 0. The largest offset is `GetMaxScrollRange()`, that
is `GetNumMessages() - 1`, or 0 for an empty frame. At that offset, the oldest
message is the bottom line, or the top line in TOP insert mode.

- `SetScrollOffset(offset)` scrolls to `offset`. An offset less than 0 or
  more than `GetMaxScrollRange()` changes to the nearest limit.
- `ScrollByAmount(amount)` adds `amount` to the offset. A positive amount
  scrolls to older messages. After the oldest message shows on the frame,
  the offset does not increase. `ScrollUp()` stops at the same position.
  As a result, the offset can stay less than `GetMaxScrollRange()`. The
  function also shows the faded lines again, also when the offset does not
  change.
- If `offset` or `amount` is not a number, the function gives an error.

```lua
ChatFrame1:ScrollByAmount(3)     -- 3 lines up
ChatFrame1:GetScrollOffset()     -- 3
ChatFrame1:SetScrollOffset(ChatFrame1:GetMaxScrollRange())   -- the oldest message
ChatFrame1:SetScrollOffset(0)    -- the newest message again
```

## `smf:SetInsertMode(mode)` / `smf:GetInsertMode()`

On ScrollingMessageFrame. The insert mode tells where the newest message
shows.

- `SCROLLING_MESSAGE_FRAME_INSERT_MODE_BOTTOM` (2) shows the newest message
  at the bottom, with older messages above it. This is the default.
- `SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP` (1) shows the newest message at
  the top, with older messages below it.

In both modes, the scroll offset counts lines from the newest message. A
change of mode moves the lines that show and runs the display-refreshed
callbacks. If `mode` is the current mode, `SetInsertMode` does nothing. If
`mode` is not one of the two values, the function gives an error.

```lua
local f = CreateFrame("ScrollingMessageFrame", nil, UIParent)
f:SetInsertMode(SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP)
f:AddMessage("first")
f:AddMessage("second")   -- shows above "first"
f:GetInsertMode()        -- 1
```

## `smf:AddOnDisplayRefreshedCallback(callback)`

On ScrollingMessageFrame. Adds a function that the frame calls as
`callback(frame)` after it refreshes the messages that it shows. The frame
refreshes after a new message, a scroll, a resize, a font change, or
`Clear()`.

- The callbacks run one time, in the next update of the frame, in the order
  that you added them.
- A hidden frame runs its callbacks when it shows again.
- An error in one callback goes to the error handler, and the other callbacks
  still run.
- A change that a callback makes to the frame does not run the callbacks
  again.
- If `callback` is not a function, the method gives an error. You cannot
  remove a callback.

```lua
ChatFrame1:AddOnDisplayRefreshedCallback(function(frame)
    MyScrollLabel:SetText(frame:GetScrollOffset() .. " / " .. frame:GetMaxScrollRange())
end)
```

## `frame:IsEventRegistered(event)`

Returns `true` if the frame is registered for `event`, else `false` (also
`false` for an unknown event name). The second return is `nil` if the
registration has no units. If the registration came from
`frame:RegisterUnitEvent`, the unit tokens follow the boolean, in the order
they were given. Tokens come back in lowercase. Works on any frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_LOGIN")
f:IsEventRegistered("PLAYER_LOGIN")   -- true, nil
f:IsEventRegistered("PLAYER_LOGOUT")  -- false, nil

f:RegisterUnitEvent("UNIT_HEALTH", "Player", "target")
f:IsEventRegistered("UNIT_HEALTH")    -- true, "player", "target"
```

## `frame:RegisterUnitEvent(event, ...units)`

Registers the frame for `event`, but the frame's `OnEvent` runs only when the
event's first argument (the unit token) is one of `units`. Use it in place of
`RegisterEvent` for `UNIT_*` events, so a handler for one unit does not receive
every other unit's events.

Returns `true` if the call registered the frame or changed its units. Returns
`false` if the frame was already registered with the same units.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_HEALTH", "player")
f:SetScript("OnEvent", function(self, event, unit)
    -- unit is always "player" here
end)
```

Unit tokens compare without regard to case. The units are these tokens:

- `player`, `pet`, `target`, `targettarget`, `focus`, `focustarget`,
  `mouseover`, `npc`, `softenemy`, `softfriend`, `softinteract`, and the
  other tokens of the same client table.
- `partyN`, `partypetN`, `raidN`, `raidpetN`, `nameplateN` (1 to 150),
  `bossN`, `arenaN`, and `arenapetN`.
- `pettarget`, `markN`, and `totemN` (ClassicAPI extension).

The call ignores a token that is not in this list, for example
`party1target`. A unit that is several tokens at once (your target who is
also `party1`) fires the event once for each token that matches.

Pass as many units as you need. Other clients take at most four, so keep to
four for code you also run elsewhere. Accepting more is a ClassicAPI
extension.

```lua
f:RegisterUnitEvent("UNIT_HEALTH", "player", "party1", "party2", "party3")
```

Behavior notes:

- Each register replaces the units of the registration. `RegisterEvent` on a
  unit-filtered registration removes the filter. `RegisterUnitEvent` on a
  plain registration adds the filter.
- The call reads units up to the first argument that is not a string or a
  number.
- If no unit is valid, the call is the same as `RegisterEvent`.
- You can give units only for unit events (for example `UNIT_HEALTH`,
  `UNIT_AURA`, `PLAYER_FLAGS_CHANGED`). With units, other events raise
  `Attempt to register unknown event "<event>"`. An unknown event name raises
  the same error.
- The filter applies only when the event's first argument is a string. For an
  event whose first argument is a number, or that has no arguments, the frame
  receives the event as with `RegisterEvent`.
- `UnregisterEvent` and `UnregisterAllEvents` remove the filter with the
  registration.

`FrameUtil.RegisterFrameForUnitEvents(frame, events, ...units)` calls
`RegisterUnitEvent` for each event in the `events` table.

## `frame:RegisterGUIDEvent(event, ...guids)`

Registers the frame for a unit event of the units with these GUIDs. A token
does not have to name the unit. Use it for a unit that has no token, for
example the target of `party1`. This is a ClassicAPI extension.

The frame's `OnEvent` runs one time for each event of such a unit. The first
argument is the GUID as `UnitGUID` returns it, also when a token names the
unit. `UnitHealth(guid)` and the other unit functions accept this GUID.

Returns `true` if the call registered the frame or changed its GUIDs. Returns
`false` if the frame was already registered with the same GUIDs.

```lua
local f = CreateFrame("Frame")
f:RegisterGUIDEvent("UNIT_HEALTH", UnitGUID("party1target"))
f:SetScript("OnEvent", function(self, event, guid)
    print(UnitName(guid), UnitHealth(guid))
end)
```

Behavior notes:

- Each call replaces the GUIDs of the frame for the event.
- The call reads GUIDs up to the first argument that is not a string. It
  ignores a string that is not a GUID. If no GUID is valid, the call raises a
  usage error.
- You can give GUIDs only for unit events, the same events that
  `RegisterUnitEvent` takes units for. Other events raise
  `Attempt to register unknown event "<event>"`.
- A GUID registration is separate from `RegisterEvent` and
  `RegisterUnitEvent`. A frame can have both for one event. Then the frame
  receives the event for each token that matches, and one more time for the
  GUID.
- `IsEventRegistered` and `UnregisterEvent` do not include GUID
  registrations. `UnregisterAllEvents` removes them.
- A unit event that other code fires with a GUID as its first argument does
  not reach a GUID registration.
- A unit fires most of its events only while it is in view. Group members
  also fire their health and power events out of view.

## `frame:UnregisterGUIDEvent(event)`

Removes the GUID registration of the frame for `event`. If the frame has no
GUID registration for `event`, the call does nothing.

## `frame:IsGUIDEventRegistered(event)`

Returns `true` if the frame has a GUID registration for `event`, else
`false`. The GUIDs follow the boolean, in the order that they were given. If
there is no registration, the second return is `nil`.

```lua
f:RegisterGUIDEvent("UNIT_AURA", UnitGUID("target"))
f:IsGUIDEventRegistered("UNIT_AURA")    -- true, "0xF130..."
f:UnregisterGUIDEvent("UNIT_AURA")
f:IsGUIDEventRegistered("UNIT_AURA")    -- false, nil
```

## `frame:GetEffectiveAlpha()`

Returns the frame's **effective** alpha: the alpha that the frame is drawn
with. This is its own `GetAlpha()` multiplied by the effective alpha of its
parent, so a fade on `UIParent` fades all of its children. Alpha is stored
in steps of 1/255: `SetAlpha(0.5)` stores `127/255 ≈ 0.498`, and each
multiplication rounds down to a step.

```lua
UIParent:GetEffectiveAlpha()   -- 1
-- with UIParent at 0.5 and Minimap's own alpha 1:
Minimap:GetEffectiveAlpha()    -- ~0.498 (0.5 truncates to 127/255)
```

## `OnSizeChanged` sizes are in frame units

An `OnSizeChanged` handler receives the frame's new width and height in the
units that `GetUnscaledWidth()` and `GetUnscaledHeight()` return. A frame of size 20 x 10
gets `(20, 10)`. `arg1` and `arg2` hold the same values.

```lua
frame:SetScript("OnSizeChanged", function(self, w, h)
    label:SetWidth(w - 8)
end)
```

## Frame alpha multiplies into child frames

A frame is drawn at its own alpha multiplied by the drawn alpha of its
parent. Thus a child frame is never more visible than its parent.

- Each frame keeps its own alpha. When the alpha of a parent changes, the
  alpha of its children does not change.
- A frame that you create or move into a transparent frame is also
  transparent.
- A `<Frame alpha="0">` hides the frames in its `<Frames>` element.
- `GetAlpha()` returns the frame's own alpha. `GetEffectiveAlpha()`
  returns the drawn alpha.
- The 3D model of a Model frame uses the drawn alpha of the frame.

```lua
local parent = CreateFrame("Frame", nil, UIParent)
local child = CreateFrame("Frame", nil, parent)
child:SetAlpha(0.5)
parent:SetAlpha(0.2)
child:GetAlpha()            -- ~0.498
child:GetEffectiveAlpha()   -- ~0.098
parent:SetAlpha(1)
child:GetAlpha()            -- ~0.498
```

A child that is under a transparent parent stays hidden, even if you set
the alpha of the child to 1. To show the child, set the alpha of the
parent.

Alpha does not multiply in the frames under a default nameplate:

- A frame that has no alpha of its own is drawn at the alpha of its parent.
  This includes a frame that you create or move there later.
- After you call `SetAlpha` on a frame, the frame is drawn at that alpha.
  The nameplate does not change it.
- When `SetAlpha` changes the alpha of a frame, all the frames under it get
  the same alpha. They lose the alpha that they had, and follow their parent.
- `GetAlpha()` returns the drawn alpha.

If your frame must fade with the nameplate, do not call `SetAlpha` on it.

## `frame:SetAttribute(name, value)` / `frame:SetAttributeNoHandler(name, value)` / `frame:ClearAttribute(name)` / `frame:GetAttribute(...)`

Adds the frame **attribute** system — a per-frame, case-insensitive
key→value store — as native methods on every frame. `value`
can be any Lua type and round-trips exactly.

`cleared = frame:ClearAttribute(name)` removes an attribute and
returns whether it was set. Unlike `SetAttribute`, it does **not** fire
`OnAttributeChanged`.

```lua
f:SetAttribute("unit", "party1")
f:GetAttribute("unit")            -- "party1"
f:ClearAttribute("unit")          -- true  (was set; now removed)
f:ClearAttribute("unit")          -- false (nothing to clear)
f:SetAttribute("count", 3)
f:GetAttribute("count")           -- 3
f:GetAttribute("missing")         -- nil
```

`GetAttribute` also has the modifier form `GetAttribute(prefix, name, suffix)`,
which tries, in order, and returns the first match (the precedence used for
`type1`/`*type1`-style resolution):

1. `prefix..name..suffix`
2. `"*"..name..suffix`
3. `prefix..name.."*"`
4. `"*"..name.."*"`
5. `name`

The modifier form is used only when exactly these three arguments are
passed. A `nil` prefix or suffix counts as an empty string.

`SetAttributeNoHandler` sets the value **without** firing `OnAttributeChanged`;
`SetAttribute` fires it (see below). `SetAttribute(name, nil)` clears an
attribute; leaving the value out (`SetAttribute(name)`) is an error.

Attributes can also be set in XML, with an `<Attributes>` element inside a
frame:

```xml
<Button name="MyUnitButton" inherits="SecureUnitButtonTemplate">
    <Attributes>
        <Attribute name="unit" value="player"/>
        <Attribute name="count" type="number" value="3"/>
        <Attribute name="enabled" type="boolean" value="true"/>
    </Attributes>
</Button>
```

- `type` is `string` (the default), `number`, `boolean` or `nil`. Every type
  except `nil` needs a `value`.
- The attributes are set before the frame's `OnLoad` runs, and they do not
  fire `OnAttributeChanged`.
- Attributes in an inherited template are set first, so the frame's own
  values replace them.
- A malformed entry is skipped with a warning in `Logs\FrameXML.log`.

**Unit-frame mouseover — the headline use.** While the cursor is over a frame
that has attributes, the `mouseover` unit token resolves to the frame's unit,
as `SecureButton_GetModifiedUnit(frame)` returns it: the `unit` attribute,
or a modifier-qualified one such as `shift-unit` while Shift is held, with
`unitsuffix` added. This is the piece of
SecureUnitButton behavior unit-frame addons rely on — and there is no combat
lockdown or taint here, so no secure machinery is needed to provide it.

```lua
local f = CreateFrame("Button", "MyUnitFrame", UIParent)
f:SetWidth(120); f:SetHeight(40)
f:SetPoint("CENTER")
f:SetAttribute("unit", "party1")
-- Hover it → the `mouseover` token resolves to party1:
--   UnitName("mouseover"), UnitHealth("mouseover"), GameTooltip:SetUnit("mouseover"),
--   mouseover-cast, and UPDATE_MOUSEOVER_UNIT all work.
```

The frame's own scripts are not touched, so an addon that sets its own
`OnEnter` / `OnLeave` cannot break it. Hovering the frame is the same as
hovering the unit's 3D model: the model highlights, the mouseover tooltip
shows, and `UPDATE_MOUSEOVER_UNIT` fires. The unit is read again every frame,
so a `unit="target"` frame follows your current target while hovered, and
pressing a modifier switches to the matching `unit` attribute. Setting a
string `unit` also `EnableMouse`s the frame so a bare
frame becomes hoverable at all (real unit frames already are). The `unit` value
may be any token the resolver understands — `"party1"`, `"target"`, `"focus"`,
`"nameplateN"`, or a raw GUID literal. Set `unit` to a non-string (e.g. `nil`)
to stop the binding.

**Click actions (`type1` / `type2` / …).** A `type` attribute makes clicking the
frame perform one action on its `unit` — the secure-button model: exactly
**one verb per click**, resolved from the attributes.

```lua
f:SetAttribute("type1", "target")        -- left-click targets the unit
f:SetAttribute("type2", "focus")         -- right-click sets ClassicAPI focus to it
-- click-casting, expressed purely as attributes:
f:SetAttribute("shift-type1", "spell")
f:SetAttribute("shift-spell1", "Flash Heal")   -- shift-left-click heals the unit
```

**Resolution.** The verb is read from `[prefix]type[suffix]`, where the prefix is
the held modifiers (`alt-`, `ctrl-`, `shift-`, in that order) and the suffix is
the button number (`1`=Left, `2`=Right, `3`=Middle, `4`/`5`=side). Precedence is
`prefix..type..suffix` → `type..suffix` → `type`, so `type1` applies under any
modifier unless a modifier-specific attribute (`shift-type1`) overrides it — and
`type` (no suffix) is the catch-all.

**Verbs.** The resolved verb reads its own extra attributes (also
modifier/button-qualified, same precedence as `type`):

| Verb | Extra attributes | Action |
|------|------------------|--------|
| `target` | — | Targets the `unit` (or clears the target if `unit` is `"none"`). Respects the engine's default-interaction precedence: with a spell on the cursor it casts on the unit, with an item on the cursor it drops it on the unit, instead of switching target. |
| `assist` | — | Targets the `unit`'s target. |
| `focus` | — | Sets the ClassicAPI focus to the `unit`. |
| `spell` | `spell` | Casts the `spell`. With a `unit`, it casts on that unit via [`C_Spell.CastAtUnit`](Spell.md#c_spellcastatunitspellidorname-unit--placegroundspell) — the unit's GUID goes straight to the cast dispatcher (no target juggling), and a ground-target spell lands at the unit's feet. With no `unit`, it casts on the current target through `CastSpellByName`, like a plain `/cast`. |
| `item` | `item`, or `bag`+`slot` | Uses an item on the `unit`. `item` may be a name / itemID / link (used via `C_Item.UseItemByName`, unit as the target) or a `"bag slot"` string like `"0 1"` (used via `UseContainerItem`). The deprecated `bag`+`slot` attributes are used when `item` is unset. |
| `macro` | `macrotext` or `macro` | Runs the `macrotext` text as [`RunMacroText`](Macros.md#runmacrotexttext--button) does. If `macrotext` is not set, it runs the saved macro that `macro` names, by name or index. The clicked button is the macro's button. To give the macro a unit, the handler selects the clicked `unit`, runs the macro, then restores the target from before the click. |
| `stopcasting` | — | Stops the current cast. |
| `menu` / `togglemenu` | — | Pops the standard unit dropdown at the cursor (whisper / inspect / trade / invite / …, the same menu `PlayerFrame` / `TargetFrame` / `PartyMemberFrame` show). |

Every verb that acts on a unit uses the frame's `unit` attribute (resolved with
the same modifier/button precedence). For the `spell` and `item` verbs, a
ground-target spell or item is placed at the position of the `unit`, and the
`unit` attribute `"cursor"` places it at the cursor, as
[`C_Spell.CastAtCursor`](Spell.md#c_spellcastatcursorspellidorname) and
[`C_Item.UseAtCursor`](Item.md#c_itemuseatcursoritem) do.

**One verb per click.** Setting a `type*` attribute installs a **chained
`OnClick` on that frame only** (nothing global). When a verb resolves, our
handler *owns* the click and does **not** run the frame's previous `OnClick` —
so a configured `type1` never fires alongside the addon's own click handler.
Unconfigured clicks (no matching `type`, or an unrecognized verb) fall through
to the frame's own `OnClick`, so an addon can keep custom behavior there. The
frame must be a **Button** registered for the click
(left is the Button default; right needs `RegisterForClicks("RightButtonUp")`).

**Clobbering.** The handler self-heals: addons that re-`SetScript("OnClick", …)`
(pfUI on every raid relayout) replace our closure, so re-set a `type*` attribute
afterward to reinstall — re-wiring detects and skips its own closure, so it never
double-chains.

**`OnAttributeChanged`** is a real `SetScript` / `GetScript` / `HookScript`-able
frame script, on **every** frame — `SetAttribute` fires it after setting the
value, `SetAttributeNoHandler` doesn't. The handler gets
`(self, name, value)`, where `name` is the lowercased attribute name. The
`this` / `arg1` / `arg2` globals are set to the same values.

```lua
f:SetScript("OnAttributeChanged", function(self, name, value)
    if name == "unit" then
        MyFrame_Update(self, value)   -- react to unit changes
    end
end)
f:SetAttribute("unit", "party1")     -- fires the handler (name="unit", value="party1")
f:SetAttributeNoHandler("unit", "party2")  -- sets it silently, no handler
```

A handler can set attributes itself, on its own frame or another one. Those
changes fire their `OnAttributeChanged` handlers too.

## `SetModernScriptArgs(enable)` / `GetModernScriptArgs()`

A ClassicAPI extension. Global toggle (not a frame method) for **positional script arguments**.
The engine always invokes a frame-script handler with **zero** Lua arguments —
the handler reads `this` / `arg1..argN` / `event` as globals. With this enabled,
every handler additionally receives its values as real positional arguments, so
handlers written as `function(self, delta) … end` work unmodified:

- most scripts: `(self, arg1..argN)` — e.g. `OnMouseWheel(self, delta)`,
  `OnClick(self, button, down)`, `OnValueChanged(self, value)`, `OnUpdate(self, elapsed)`.
- `OnEvent`: `(self, event, arg1..argN)`.
- `OnClick`, `PreClick` and `PostClick`: `down` is true for a click on a mouse
  press and false for a click on a release. For `button:Click(name, down)`, it
  is the value of `down`.
- `OnEnter` and `OnLeave`: `(self, motion)`. `motion` is true when a mouse
  move caused the enter or leave. It is false when the frame moved, showed or
  hid under a cursor that did not move.

The `this` / `arg1` / `event` globals stay set, so a handler that reads them still
works. A handler that declares no parameters is unaffected — it cannot see the
positional arguments. A frame method or other C function that you give directly
to `SetScript` also gets the positional arguments. For example,
`f:SetScript("OnDragStart", f.StartMoving)` calls `f:StartMoving()`.
`SetModernScriptArgs(enable)` sets the state and returns it.
`GetModernScriptArgs()` returns the current state.

**Caveat — a parameter that was always nil now gets a value.** With zero
arguments passed, any parameter a handler declared was always nil. When this
feature is on, a declared parameter gets its real value. A
`function(self, delta)` handler needs this behavior. But it also changes a
handler that declared a parameter and expected it to be nil. One example is a
function used both as a direct call (with a real argument) and as a script
handler. If such a handler misbehaves, disable the feature with
`SetModernScriptArgs(false)`.

**Default ON.** Positional handler signatures are a core Lua 5.1 feature, so
ports that use them work with no setup. It changes how every script handler is
called, including every `OnUpdate` on every frame. If you need the exact stock
behavior, `SetModernScriptArgs(false)` turns it off.

```lua
-- On by default; SetModernScriptArgs(false) would turn it off.
local f = CreateFrame("Frame")
f:EnableMouseWheel(true)
f:SetScript("OnMouseWheel", function(self, delta)
    -- `self` and `delta` are bound; `this` / `arg1` still work too
end)

GetModernScriptArgs()       -- true (default)
```

## XML script bodies see `self` and their arguments

An XML script body can use `self` and its script's arguments by name:

```xml
<Scripts>
    <OnLoad>self:RegisterEvent("PLAYER_LOGIN")</OnLoad>
    <OnUpdate>self.timer = (self.timer or 0) + elapsed</OnUpdate>
    <OnClick>MyButton_OnClick(self, button, down)</OnClick>
    <OnEvent>MyAddon_OnEvent(self, event, ...)</OnEvent>
</Scripts>
```

| Script | Names after `self` |
| --- | --- |
| `OnUpdate` | `elapsed` |
| `OnEvent` | `event`, then `...` for the event's arguments |
| `OnClick`, `PreClick`, `PostClick` | `button`, `down` |
| `OnDoubleClick`, `OnMouseDown`, `OnMouseUp`, `OnDragStart` | `button` |
| `OnMouseWheel` | `delta` |
| `OnEnter`, `OnLeave` | `motion` |
| `OnSizeChanged` | `w`, `h` |
| `OnValueChanged` | `value` |
| `OnMinMaxChanged` | `min`, `max` |
| `OnTextChanged` | `userInput` |
| `OnChar` | `text` |
| `OnKeyDown`, `OnKeyUp` | `key` |
| `OnHyperlinkClick` | `link`, `text`, `button` |
| `OnHyperlinkEnter`, `OnHyperlinkLeave` | `link`, `text` |
| `OnVerticalScroll`, `OnHorizontalScroll` | `offset` |
| `OnScrollRangeChanged` | `xrange`, `yrange` |
| `OnCursorChanged` | `x`, `y`, `w`, `h` |
| `OnAttributeChanged` | `name`, `value` |
| `OnColorSelect` | `r`, `g`, `b` |
| `OnInputLanguageChanged` | `language` |

Other scripts, such as `OnLoad` and `OnShow`, get `self` only.

A body gets these names when it does one of these things:

- It reads `self`.
- It uses `...`.
- It reads one of its script's names, and none of `this` / `arg1`..`argN`.

Other bodies keep reading the `this` / `arg1`..`argN` and `event` globals,
and nothing they read changes. `event` alone does not count.

The values come from the positional script arguments, so they need
[`SetModernScriptArgs`](#setmodernscriptargsenable--getmodernscriptargs) to
be on (the default). `_classicapi_SetTranspileOption("XmlHandlerArgs", false)`
turns this off.

## `SecureCmdOptionParse(options [, quiet])`

Parses a macro conditional string. Returns the value of the first clause that
matches. This is the parser behind `/cast [combat] Spell`-style options.

The `options` string is a list of clauses, separated by `;`. A clause is zero
or more `[...]` condition groups, then a value:

```lua
SecureCmdOptionParse("[combat] Attack; [nostealth] Prowl; Rest")
```

Rules:
- A clause with no group always matches.
- Groups in one clause are OR'd. The first group that passes wins.
- Conditions in a group are separated by `,` and are AND'd.
- A `no` prefix negates a condition. A `:a/b/c` suffix adds arguments, which
  are OR'd.
- A `@unit` or `target=unit` piece sets the group's target. Conditions that
  need a unit use it, and default to `"target"`.
- The unit can also be the name of you, a group member, or one of your
  pets. Thus `[target=Feral] Rejuvenation` heals the group member called
  Feral. A group with any other name does not match. See
  [Unit tokens (names)](NamePlate.md#unit-tokens-names).
- A group whose only piece is a `@unit` matches only while that unit exists.
  So `[@mouseover][] Spell` uses the mouseover unit when there is one, and
  falls through to `[]` (your target) when there is not. A bare `[]` always
  matches. A group with conditions leaves the existence test to them, so
  `[@focus,noexists]` works as written.
- `@none` and `@cursor` name no unit, so they always match. `@none` asks for
  no unit: `/target` clears your target, and the other commands act with no
  unit named. `@cursor` names the position under your mouse, which `/cast`
  and `/use` use to place a ground-target spell or item.

Returns the matched value, plus the passing group's target token as a second
value (nil when the group set no target). Returns nil when no clause matches.

A condition this parser does not know cannot pass, so its group fails. The
name of the first such condition comes back as a third value, and the parser
also prints it once. Pass `quiet` to get the third value without the message.

Use `quiet` when you read options that somebody else wrote. Another macro
addon has its own conditions, and a macro that works under that addon names
conditions this parser never heard of. The third value tells you those
options belong to that addon, so you can leave them to it. The
`#showtooltip` reader does exactly this: a macro whose conditions it cannot
evaluate stays as the engine left it.

```lua
SecureCmdOptionParse("hello")                -- "hello"
SecureCmdOptionParse("[combat] a; b")        -- "a" in combat, else "b"
SecureCmdOptionParse("[@focus,harm] a; b")   -- "a", "focus" when focus is hostile
SecureCmdOptionParse("[nocombat] rest")      -- "rest" out of combat, else nil
```

**Supported conditions.** Each maps to real game state:

| Condition | Meaning |
|---|---|
| `combat` | the player is in combat |
| `exists` / `dead` | the target exists / is dead or a ghost |
| `help` / `harm` | the target is friendly / hostile |
| `party` / `raid` | the target is in your party / raid |
| `group` / `group:party` / `group:raid` | you are in a group / party or raid / raid |
| `stance` / `stance:N` | you are shapeshifted / in bar form N (`form` is the same) |
| `stealth` / `mounted` / `swimming` / `indoors` / `outdoors` | player state |
| `mod` / `mod:shift` / `mod:ctrl` / `mod:alt` | a modifier key is held (`modifier` is the same) |
| `button:N` | the click running now used button N — 1 left, 2 right, 3 middle, 4, 5 (`btn` is the same) |
| `bar:N` / `actionbar:N` | the current action bar page is N |
| `bonusbar` / `bonusbar:N` | a bonus bar is active / bonus bar N is active |
| `pet` / `pet:name` | you have a pet / a pet with that name or family |
| `channeling` / `channeling:spell` | you are channeling / channeling that spell |
| `equipped:type` | an item of that type is equipped, as [`IsEquippedItemType`](Item.md#isequippeditemtypetype) tells (`worn` is the same) |
| `cursor` / `cursor:kind` | the cursor holds an item, money, a spell, a merchant item, a macro or an equipment set / the cursor holds that kind: `item`, `money`, `spell`, `merchant`, `macro` or `equipmentset` |
| `spec` / `spec:1` | always true (there is one spec) |
| `known:spellID` / `known:name` | you know that spell |

**Always false.** `flying`, `flyable`, `vehicleui`, and `unithasvehicleui`
describe state that does not exist here, so they never match.

**Unknown condition.** An unrecognized keyword never matches, and prints a
warning once. Keywords are case-sensitive: `[Combat]` is unknown, `[combat]` is
not.

The `[stance:N]` number is the shapeshift bar slot, not the form ID that
[`GetShapeshiftFormID()`](State.md#getshapeshiftformid) returns. On a druid, bar slot 1
is Bear and slot 3 is Cat. The condition tests the value of
[`GetShapeshiftForm(true)`](State.md#getshapeshiftformrequireform). A paladin aura is on
the stance bar, but it is not a form, so `[stance]` is false for a paladin.

`[button:N]` matches two buttons. The first is the button of the click the
macro is running inside, the same value
[`GetMouseButtonClicked()`](Input.md#getmousebuttonclicked) returns. The second is the
button the macro was started with, the same value
[`GetRunningMacroButton()`](Macros.md#getrunningmacrobutton) returns. You can give a
button name in place of the number: `[button:rightbutton]` and `[button:2]` are
the same test, and names are not case-sensitive.

When neither button is set, `[button:N]` answers as if the left button were
used. That is the case for a state driver poll and for the re-evaluation behind
a macro's `#showtooltip` icon, neither of which comes from a click.

`known` is a ClassicAPI extension, not a Blizzard conditional. A numeric
argument uses [`IsPlayerSpell`](Spell.md#isplayerspellspellid), so it matches any known
spell — a spellbook spell, a talent, a profession recipe, or a racial. A name
argument matches only a spellbook spell, because there is no name-to-ID
resolver. Use the spell ID for a talent or a recipe.

## `RegisterStateDriver` / `UnregisterStateDriver`

`RegisterStateDriver(frame, state, values)` drives a frame's state from a macro
conditional string. The driver re-runs `SecureCmdOptionParse(values)` on a
0.2 second poll and applies the result.

For the state `"visibility"`, the value `"show"` or `"hide"` shows or hides the
frame:

```lua
RegisterStateDriver(myFrame, "visibility", "[combat] hide; show")
```

For any other state, the driver sets the attribute `"state-"..state` to the
value. An `OnAttributeChanged` handler then reacts to it.

`UnregisterStateDriver(frame, state)` removes one driver.
`UnregisterStateDriver(frame)` with no state removes every driver on the frame.

The driver also rescans at once on combat, target, focus, form, pet, group,
action-bar, and modifier-key changes, so state that a poll would lag catches up
without delay.

## `RegisterAttributeDriver` / `UnregisterAttributeDriver`

`RegisterAttributeDriver(frame, attribute, values)` is the same as the
state-driver pair, but it sets `attribute` directly instead of adding the
`"state-"` prefix. An attribute name that starts with `_` is ignored.

The driver coerces a numeric value to a number, and the literal string `"nil"`
to nil, before it sets the attribute.

`UnregisterAttributeDriver(frame, attribute)` removes one driver.
`UnregisterAttributeDriver(frame)` with no attribute removes every driver on the
frame.

## `RegisterUnitWatch` / `UnregisterUnitWatch` / `UnitWatchRegistered`

`RegisterUnitWatch(frame [, asState])` shows or hides a frame as its `unit`
attribute comes into and out of existence. Set the `unit` attribute first:

```lua
myUnitFrame:SetAttribute("unit", "target")
RegisterUnitWatch(myUnitFrame)     -- shown only while you have a target
```

With `asState` true, the watch sets the boolean attribute `"state-unitexists"`
instead of calling Show/Hide, so an `OnAttributeChanged` handler drives the
visibility.

The Show/Hide form also sets a `"statehidden"` attribute (true when hidden), so
unit-frame code can tell a driver-hidden frame from one the user hid.

`UnregisterUnitWatch(frame)` stops the watch. The frame stays in its last shown
or hidden state. `UnitWatchRegistered(frame)` returns whether a watch is active.

## `SecureButton_GetAttribute` / `SecureButton_GetUnit`

`SecureButton_GetAttribute(frame, name)` reads an attribute. When the frame opts
in with a `"useparent-"..name` or `"useparent*"` attribute, it walks up to the
parent frame to find the value.

`SecureButton_GetUnit(frame)` returns the frame's `unit` attribute, with an
optional `unitsuffix` attribute appended. The unit-watch and click systems use
it to find a frame's unit.

**No taint.** These are functional copies of the secure templates. There
is no combat lockdown or taint here, so nothing is protected — the names exist
for addon compatibility.

## `PreClick` / `PostClick` button scripts

Two button scripts that run immediately before and after a click. They are
real scripts: set them with `SetScript`, read them with `GetScript`, and hook
them with `HookScript`.

One click runs the handlers in this order:

```
PreClick  ->  OnClick  ->  PostClick
```

`PreClick` and `PostClick` fire on every click. The button does not need an
`OnClick` handler.

Each handler gets `arg1` — the mouse button name (`"LeftButton"`,
`"RightButton"`, …) — the same value `OnClick` gets. With positional
arguments on (the default), the handler signature is `function(self, button)`.

A `CheckButton` changes its checked state before `PreClick` runs, so
`GetChecked()` inside `PreClick` already returns the new state.

A double-click runs `OnDoubleClick` only. It does not run `PreClick` or
`PostClick`.

```lua
local btn = CreateFrame("Button", "MyButton", UIParent)
btn:SetScript("PreClick",  function() print("before the click:", arg1) end)
btn:SetScript("OnClick",   function() print("the click") end)
btn:SetScript("PostClick", function(self, button) print("after the click:", button) end)
```

## `Button:RegisterForClicks("AnyUp" | "AnyDown" | ...)`

`RegisterForClicks` accepts two collective names:

- `"AnyUp"` — the button responds to the release of every mouse button.
- `"AnyDown"` — the button responds to the press of every mouse button.

`"AnyUp"` stands for the five `*Up` names and `"AnyDown"` for the five
`*Down` names. You can mix them with the explicit names.

```lua
btn:RegisterForClicks("AnyUp")
btn:RegisterForClicks("AnyDown", "LeftButtonUp")
```

The explicit names are `LeftButtonUp`, `LeftButtonDown`, `RightButtonUp`,
`RightButtonDown`, `MiddleButtonUp`, `MiddleButtonDown`, `Button4Up`,
`Button4Down`, `Button5Up`, and `Button5Down`. Names are not case-sensitive.

A name that is not in this list counts as no click type. A call with only
unknown names makes the button respond to no click at all. `Button:Click()`
ignores the click types, so a button in that state still responds to
`Click()`.

You can also set the click types in XML with the `registerForClicks`
attribute on a `Button` or `CheckButton`. Put spaces or commas between the
names. The attribute replaces the click types of an inherited template, and
a `RegisterForClicks` call in `OnLoad` replaces the attribute.

```xml
<Button name="MyButton" registerForClicks="AnyUp"/>
<Button name="MyRowButton" registerForClicks="LeftButtonUp, RightButtonUp"/>
```

## Atlas names in the button texture setters

These methods accept the name of an atlas in place of a file path:

- `Button:SetNormalTexture(asset)`
- `Button:SetPushedTexture(asset)`
- `Button:SetDisabledTexture(asset)`
- `Button:SetHighlightTexture(asset [, blendMode])`
- `CheckButton:SetCheckedTexture(asset)`
- `CheckButton:SetDisabledCheckedTexture(asset)`

If `asset` is a known atlas name, the state texture shows that atlas. The
texture fills the button, as it does for a file path. `GetAtlas()` on the
state texture returns the atlas name.

A texture object, a file path, or an unknown name works as before.

```lua
toggle:SetNormalTexture("common-button-dropdown-open")
toggle:SetPushedTexture("common-button-dropdown-openpressed")
print(toggle:GetNormalTexture():GetAtlas()) -- common-button-dropdown-open
```

## `Button:SetNormalAtlas(atlas)` / `SetPushedAtlas` / `SetDisabledAtlas` / `SetHighlightAtlas(atlas [, blendMode])`

These methods show an atlas as one of the state textures of the button. If
the button has no texture for the state, the method makes one. The
highlight texture uses `blendMode`, or `"ADD"` if you do not give it.

- `atlas` must be a string. Other values raise an error.
- An unknown atlas name changes nothing.

```lua
button:SetHighlightAtlas("128-RedButton-Highlight")
```

## `button:RegisterForMouse(...)`

Sets which mouse buttons the button takes. Each argument is a mouse button and an action, for example
`LeftButtonDown` or `RightButtonUp`. The buttons are `LeftButton` (or
`Button1`), `RightButton` (or `Button2`), `MiddleButton` (or `Button3`), and
`Button4` to `Button31`, and the actions are `Down` and `Up`. `AnyDown` and
`AnyUp` stand for all buttons. Names are not case-sensitive. An argument that
is not one of these names is an error.

- A new button responds to `AnyDown` and `AnyUp`.
- Each call replaces the previous one. A call with no argument removes all
  buttons.
- A press of a button whose down action is not registered does nothing: no
  `OnMouseDown`, no click, no pushed state and no drag. A release whose up
  action is not registered does nothing: no `OnMouseUp`, no click, and the
  button does not go back to its normal state.
- `OnMouseUp` runs only when the down action of the same button is also
  registered.
- For the registered buttons, clicks still follow `RegisterForClicks`, and
  drags still follow `RegisterForDrag`.

```lua
btn:RegisterForMouse("RightButtonDown", "RightButtonUp")
btn:SetScript("OnMouseDown", function() print("down", arg1) end)  -- right button only
btn:SetScript("OnMouseUp",   function() print("up", arg1) end)    -- right button only
```

## `GetClickFrame(name)`

Returns the frame with the given global name. The `/click` command uses it to
change a frame name into the frame.

The function returns the frame only when `_G[name]` holds a real frame, and the
`GetName()` of that frame is equal to `name`. If the global holds a different
value, a plain table, or a frame with a different name, the function returns
nil. This name test makes sure that a changed global does not return the wrong
frame.

```lua
GetClickFrame("MyButton")     -- the frame named "MyButton", or nil
```

## `region:FocusEnter([fromMouseMotion])` / `region:FocusExit([fromMouseMotion])`

Do what the cursor does when it enters or leaves the object. The methods
work on frames, textures and font strings.

- For a frame, `FocusEnter` runs `OnEnter`. A button also shows its
  highlight and its highlight font.
- For a frame, `FocusExit` runs `OnLeave`. A button also hides its
  highlight, unless the highlight is locked.
- A disabled button does nothing, unless you set
  `button:SetMotionScriptsWhileDisabled(true)`.
- For a texture or a font string, the methods run its `OnEnter` or
  `OnLeave` script.

`fromMouseMotion` is the `motion` argument that `OnEnter` and `OnLeave`
get. The default is `true`. The methods do not change `GetMouseFoci()`.

```lua
button:SetHighlightLocked(true)
button:FocusEnter()   -- OnEnter shows the tooltip
-- later
button:SetHighlightLocked(false)
button:FocusExit()
```

## `region:MouseDown([button])` / `region:MouseUp([button])`

Press or release a mouse button on the object, as a click at its center
does. The methods work on frames, textures and font strings. `button` is a
mouse button name, for example `"RightButton"`. The default is
`"LeftButton"`.

- A frame runs `OnMouseDown(self, button)` or `OnMouseUp(self, button)`.
  A button that gets `MouseDown` and then `MouseUp` also clicks, for the
  clicks that `RegisterForClicks` allows.
- A texture or a font string runs `OnMouseDown(self, button)`, or
  `OnMouseUp(self, button, true)`.
- The methods do not change which frame holds a mouse press.
  `GLOBAL_MOUSE_DOWN` and `GLOBAL_REGION_MOUSE_DOWN` do not fire.

```lua
-- A tab that opens from OnMouseDown
tab:MouseDown()
tab:MouseUp()
```

## `frame:SetHighlightLocked(locked)` / `frame:IsHighlightLocked()` / `frame:LockHighlight()` / `frame:UnlockHighlight()`

A locked highlight keeps the `HIGHLIGHT` layer of the frame shown, also
when the cursor is not over the frame. The methods work on all frames. On a
button, the lock also shows the highlight font.

- `SetHighlightLocked(locked)` locks (`true`) or unlocks (`false`) the
  highlight. The argument is necessary.
- `LockHighlight()` and `UnlockHighlight()` are the same as
  `SetHighlightLocked(true)` and `SetHighlightLocked(false)`.
- `IsHighlightLocked()` returns `true` or `false`.
- After an unlock, the highlight stays shown while the cursor is over the
  frame.
- `frame:SetToDefaults()` unlocks the highlight.

```lua
local f = CreateFrame("Frame", nil, UIParent)
local glow = f:CreateTexture(nil, "HIGHLIGHT")
glow:SetAllPoints()
glow:SetTexture(1, 1, 1, 0.3)
f:SetHighlightLocked(true)
print(f:IsHighlightLocked())   -- true
```

## `region:SetIgnoreParentAlpha(ignore)` / `region:IsIgnoringParentAlpha()`

When `ignore` is `true`, the object shows at its own alpha. Its own alpha
is not multiplied by the alpha of its parent frame. The methods work on
frames, textures and font strings.

- The child frames of an ignoring frame multiply their alpha by the alpha
  of the ignoring frame, as usual.
- `IsIgnoringParentAlpha()` returns `true` or `false`.
- The XML attribute `ignoreParentAlpha="true"` does the same on a frame, a
  texture or a font string.
- `SetToDefaults()` sets the value back to `false`.
- Default nameplates, and the frames under them, do not use the value.

```lua
PlayerFrame:SetAlpha(0.3)
PlayerName:SetIgnoreParentAlpha(true)   -- the name stays opaque
```

```xml
<FontString name="$parentLabel" inherits="GameFontNormal" ignoreParentAlpha="true"/>
```
