# System

Host/OS-level helpers that aren't tied to a game domain.

## `GetPhysicalScreenSize()`

Returns `(widthPixels, heightPixels)`: the size of the game window in
pixels. The values are always whole numbers. In a window, this is the size
of the window, and it changes when you resize the window. `PixelUtil` uses this function to convert pixels to
UI units (`768.0 / physicalHeight`). With this conversion, addons can put
frames on whole pixels, so borders stay sharp at all UI scales.

```lua
local w, h = GetPhysicalScreenSize()   -- for example 1920, 1080
```

`GetScreenWidth()` and `GetScreenHeight()` return UI units, not pixels.

The ClassicAPI addon supplies the `PixelUtil` table (`PixelUtil.SetPoint`,
`SetSize`, `SetStatusBarValue`, and more), which uses this function.

## `GetMonitorCount()` / `GetMonitorName(index)` / `GetMonitorAspectRatio([index])`

These functions give information about the monitors of the computer. Index
1 is always the primary monitor. Index 2 and up are the monitors, in the
order that Windows gives them. Thus the primary monitor also has a second
index.

- `GetMonitorCount()` returns the number of indexes: the number of
  monitors, plus 1.
- `GetMonitorName(index)` returns `name, isPrimary`. `name` is `nil` for
  index 1 and for a monitor that has the name "Generic PnP Monitor". When
  two monitors have the same name, the names get the suffixes ` [1]`,
  ` [2]`, and more. Without a number argument, the function returns no
  values.
- `GetMonitorAspectRatio([index])` returns the width of the monitor
  divided by its height. The size is the size of the monitor on the
  desktop. Without `index`, the function uses index 1. For an index that
  is not in the list, it returns `1`.

```lua
print(GetMonitorAspectRatio())   -- for example 1.7777777910233 (16:9)
for i = 2, GetMonitorCount() do
  print(i, GetMonitorName(i))    -- for example 2 DELL U2723QE true
end
```

## `CopyToClipboard(text [, removeMarkup])`

Copies `text` to the Windows clipboard and returns the number of bytes
copied. Available on both the in-game and login/character-select
screens.

- `text` — the string to copy (numbers are coerced, like Lua does).
- `removeMarkup` — optional; when truthy, strip WoW UI escape sequences
  before copying so the clipboard gets plain text. The result is the same
  as Ctrl+C in an edit box:
  - `|cAARRGGBB … |r` color codes → removed
  - `|H…|h text |h` hyperlinks → keeps only the visible text
  - `|T…|t` textures and `|A…|a` atlases → removed
  - `|n` → newline, `||` → literal `|`
  - unknown `|x` sequences are left verbatim, so real text that merely
    contains a pipe survives
- returns the byte length of the copied (possibly stripped) string —
  consistent with Lua's `#s`. `0` for an empty string, or when the
  clipboard could not be written.

```lua
CopyToClipboard("hello world")                              -- 11
local link = "\124cffff0000Red\124r"                        -- real single-pipe markup
CopyToClipboard(link, true)                                 -- 3   (clipboard gets "Red")
CopyToClipboard(link)                                       -- 15  (raw escapes copied)
```

> The string is treated as UTF-8 and written as `CF_UNICODETEXT`; Windows synthesizes `CF_TEXT` for legacy
> consumers.
>
> Note when testing from the chat box: the edit box escapes every typed `|`
> into `||`, so a literal `|cff…` you type is no longer a color code by the
> time it reaches Lua. Build real markup with `\124` (as above) to exercise
> `removeMarkup`.

## `FlashClientIcon([briefly])`

Flashes the client's taskbar button to get the player's attention.
Does nothing while WoW is the foreground window, and
returns nothing.

- `briefly` — optional, default `false`. When falsy, flashes until the
  client is focused (Windows stops it on its own). When truthy, flashes
  three times and stops.

```lua
FlashClientIcon()       -- flash until focused (e.g. a battleground queue pops while alt-tabbed)
FlashClientIcon(true)   -- brief flash
```

## Frame rate limits (`useMaxFPS`, `maxFPS`, `useMaxFPSBk`, `maxFPSBk`, `maxFPSLoading`)

These settings limit the frame rate. The game keeps them in
`WTF\Config.wtf`, so you do not need an addon. You can also change the
settings in the ClassicAPI options, on the Graphics page.

| Setting | Default | What it does |
|---|---|---|
| `useMaxFPS` | `0` | `1` limits the frame rate to `maxFPS` while WoW is the active window. |
| `maxFPS` | `120` | The frame rate limit while WoW is the active window. |
| `useMaxFPSBk` | `0` | `1` limits the frame rate to `maxFPSBk` while another window is active. |
| `maxFPSBk` | `30` | The frame rate limit while another window is active. |
| `maxFPSLoading` | `10` | The highest number of times each second that the loading screen is drawn again while the game loads. |

- By default, `useMaxFPS` and `useMaxFPSBk` are `0`, and the frame rate has
  no limit.
- The value of `maxFPS` and `maxFPSBk` must be 8 or more. The game does not
  accept a lower value.
- `maxFPS` does not apply while another window is active. If `useMaxFPSBk`
  is `0` at that time, the frame rate has no limit.
- The limits also apply on the login screen and the character screens.
- The value of `maxFPSLoading` must be from 10 to 100. Each time the
  loading screen is drawn, the game can wait for the monitor (vertical sync).
  Thus a lower value makes loading faster, mostly with many addons.
- The loading screen is always drawn when a part of the load is complete, so
  the bar is always full at the end.

```
/console useMaxFPS 1
/console maxFPS 60
```
