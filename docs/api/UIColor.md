# UIColor

## `C_UIColor.GetColors()`

Returns an array of rows, each shaped
`{ baseTag = "FOO_COLOR", color = ColorMixin }`, mirroring the
function of the same name. Each `color` is a new table with the
`ColorMixin` methods, for example `GetRGB` and
`GenerateHexColorMarkup`, and the fields `r`, `g`, `b` and `a`. Each
field is a float in steps of 1/255, so `0.3` comes back as
`0.3019607961177826`.

The companion addon `!!!ClassicAPI/Util/Color.lua` loops the result the
same way `Blizzard_SharedXMLBase/Color.lua` does —
assigning each row as a global under its `baseTag` plus a `_CODE`
variant holding the `|c`-prefixed hex markup:

```lua
for _, dbColor in ipairs(C_UIColor.GetColors()) do
    local color = CreateColor(dbColor.color.r, dbColor.color.g, dbColor.color.b, dbColor.color.a)
    _G[dbColor.baseTag] = color
    _G[dbColor.baseTag.."_CODE"] = color:GenerateHexColorMarkup()
end
```

After that runs, addons can use the standard color globals
directly:

```lua
/dump ACHIEVEMENT_COLOR:GetRGB()       -- 1, 1, 0
/dump ITEM_EPIC_COLOR:GenerateHexColor()
ITEM_EPIC_COLOR_CODE .. "Legendary" .. "|r"
```

The data comes from a fixed snapshot. When the source data has
duplicate `baseTag`s (`PURE_RED_COLOR`, `INVASION_*`, etc.), the entry
with the higher ID wins, as `ipairs(DBColors)` assigns them. Colors for
Death Knight runes, Mythic+ medals, healing
absorbs, glyphs, and the objective tracker aren't in the snapshot and so
aren't surfaced — none have a use case here anyway.
