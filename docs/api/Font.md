# Font

## `GetFonts()`

Returns an array with the names of all named font objects, in the order of
their creation. The array includes the fonts from XML `<Font name="...">`
and the fonts from `CreateFont(name)`. If no named font exists, the result
is `nil`.

```lua
local names = GetFonts()
print(table.getn(names), names[1])
```

## `GetFontInfo(font or name)`

Returns a table that describes a font object. The argument is a Font object
or the name of one. The name is not case-sensitive. If no font has that
name, the result is `nil`. Any other argument type raises an error.

The table has these fields:

- `height`: the font height in the units of `GetFont`, cut down to an
  integer.
- `outline`: the font flags (`OUTLINE`, `THICKOUTLINE`, `MONOCHROME`),
  divided by `", "`. If the font has no flags, the value is `""`.
- `color`: the text color, as a plain table `{r, g, b, a}`.
- `shadow`: a table `{x, y, color}` with the shadow offset and the shadow
  color. If the two offset values are both `0`, the field is `nil`. A shadow
  color without an offset gives no `shadow` field.

```lua
local info = GetFontInfo("GameFontNormal")
print(info.height, info.outline, info.color.r)
local same = GetFontInfo(GameFontNormal)  -- the Font object gives the same table
```
