# Texture

An atlas is a name for one piece of art. The name points to a texture file and to
a rectangle inside that file. `texture:SetAtlas(name)` applies both in one step,
so you never write the coordinates at the call site.

ClassicAPI ships a small set of built-in atlas names. Call
`C_Texture.GetAtlasElements()` to list them. To use your own art, describe it once
with `C_Texture.RegisterAtlas` and then set it by name like any other atlas.

Atlas names are not case sensitive.

The eight raid target markers are published as atlases, named
`UI-RaidTargetingIcon_1` through `UI-RaidTargetingIcon_8`. All eight markers share
one sheet here, so an atlas is the only way to name a single marker.

```lua
markerTexture:SetAtlas("UI-RaidTargetingIcon_8", true)   -- the skull
```

## `C_Texture.GetAtlasInfo(atlasName)`

Returns a table that describes the atlas, or `nil` when the name is not known.

Table fields:

| Field | Type | Notes |
|-------|------|-------|
| `elementName` | string | The name in its canonical spelling. |
| `width` | number | Width of the art in pixels. |
| `height` | number | Height of the art in pixels. |
| `leftTexCoord` | number | Left edge of the rectangle, from 0 to 1. |
| `rightTexCoord` | number | Right edge of the rectangle, from 0 to 1. |
| `topTexCoord` | number | Top edge of the rectangle, from 0 to 1. |
| `bottomTexCoord` | number | Bottom edge of the rectangle, from 0 to 1. |
| `tilesHorizontally` | boolean | True when the art repeats across its width. |
| `tilesVertically` | boolean | True when the art repeats down its height. |
| `sliceData` | table | Set only for an atlas that draws as a nine-slice. The fields are `marginLeft`, `marginTop`, `marginRight`, `marginBottom` (in pixels of the art) and `sliceMode` (`Enum.UITextureSliceMode`). |
| `filename` | string | Path of the texture that holds the art. |

Textures are named by path, so `filename` carries the texture and the `file` field
is not set.

```lua
local info = C_Texture.GetAtlasInfo("Repair")
print(info.filename, info.width, info.height)
```

## `C_Texture.GetAtlasExists(atlasName)`

Returns `true` when the name is known and `false` when it is not. This agrees with
`GetAtlasInfo` at all times. A name that exists always returns a table.

## `C_Texture.GetAtlasID(atlasName)`

Returns the id of the sheet that holds the atlas, or `nil` when the name is not
known. A built-in atlas has a positive id. An atlas you add with
`C_Texture.RegisterAtlas` gets a negative id, so the two kinds never collide.

## `C_Texture.GetAtlasElementID(atlasName)`

Returns the id of this one piece of art, or `nil` when the name is not known. The
same positive and negative rule applies.

## `C_Texture.GetAtlasElements()`

Returns an array of every atlas name that is currently known, in alphabetical
order. The list includes the names you registered yourself.

```lua
for _, name in ipairs(C_Texture.GetAtlasElements()) do
    print(name)
end
```

## `C_Texture.RegisterAtlas(name, file, width, height, left, right, top, bottom [, tilesHorizontally, tilesVertically])`

A ClassicAPI extension. Adds an atlas name that points at your own art, so
`SetAtlas` and atlas markup work with a sprite sheet you ship yourself.

- `name` — the atlas name callers will use.
- `file` — texture path, without the file extension.
- `width`, `height` — size of the art in pixels, used by `useAtlasSize`.
- `left`, `right`, `top`, `bottom` — the rectangle inside the file, from 0 to 1.
  Each one is optional; together they default to the whole file (0, 1, 0, 1).

Registering a name a second time replaces its definition and keeps its ids, so a
caller that stored an id keeps a valid one. Returns `true`.

```lua
-- One 32x32 cell from the top-left of a 128x128 sheet.
C_Texture.RegisterAtlas("myaddon-gem", "Interface\\AddOns\\MyAddon\\sheet",
                        32, 32, 0, 0.25, 0, 0.25)

myTexture:SetAtlas("myaddon-gem", true)
```

## Atlas markup

`|A:atlasName:height:width|a` draws an atlas inside any text, next to the
`|T…|t` form that draws a texture path. Use it in chat messages, tooltip lines,
and font strings.

- A `height` of `0` uses the atlas's own pixel height.
- A `width` of `0` keeps the atlas's own shape at the height you asked for.
- Sizes are relative to a 14-point font, as in `|T…|t` markup: the art grows
  and shrinks with the text. Below a UI scale of 1, the art is drawn smaller
  than the text by the UI scale.
- Two more fields shift the art from the text, as `|A:name:h:w:offsetX:offsetY|a`.
  The values are screen pixels. A positive `offsetY` moves the art up.

```lua
print("Repair cost: |A:Repair:0:0|a")
print("Small marker |A:MinimapArrow:12:12|a here")
```

An unknown name draws nothing and leaves the rest of the line intact. Art that
repeats is drawn once, so `tilesHorizontally` and `tilesVertically` have no effect
in text.

Text typed by other players never draws atlas art. This matches how a typed
texture path behaves.

## `SetPortraitTextureFromCreatureDisplayID(textureObject, creatureDisplayID)`

Shows the round portrait of a creature on a texture, by its display ID (a
`CreatureDisplayInfo` ID). A unit is not necessary. The function returns
nothing.

The texture changes at once. The portrait is transparent until the creature
model loads, and then it shows, a short time after the call.

A character-based display gets the same appearance as a spawned NPC of that
display. Like the portrait of a unit, the portrait does not show helms,
shoulders, or weapons.

A display ID that is not in `CreatureDisplayInfo` does not change the
texture. Some models have no portrait view. For these models, the portrait
stays transparent.

Each display ID is drawn one time. Later calls for the same display ID show
the finished portrait at once. The portraits stay until you log out.

```lua
local frame = CreateFrame("Frame", nil, UIParent)
frame:SetWidth(64)
frame:SetHeight(64)
frame:SetPoint("CENTER", 0, 0)
local portrait = frame:CreateTexture(nil, "ARTWORK")
portrait:SetAllPoints(frame)
SetPortraitTextureFromCreatureDisplayID(portrait, 3254)
```
