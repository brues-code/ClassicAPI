# ClassColor

## `C_ClassColor.GetClassColor(className)`

Returns the color of a class as a `ColorMixin`. Returns `nil` if
`className` is not a class.

`className` is the class file name, not the localized name. It is the
uppercase token that `UnitClass` returns as its second value.

```lua
local _, classFile = UnitClass("target")     -- "WARRIOR"
local color = C_ClassColor.GetClassColor(classFile)
if color then
    print(color:WrapTextInColorCode(UnitName("target")))
end
```

The color is the one the whole interface uses for that class, and every
caller gets the same object. Do not write to its fields — the change
applies everywhere. Use `CreateColor(color:GetRGBA())` for a copy you
can edit.

An addon that recolors a class changes what this function returns.
