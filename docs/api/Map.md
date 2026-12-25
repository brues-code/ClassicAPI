# Map

## The closed world map follows the player's zone

While the world map is closed, it stays on the zone that you are in. The
map goes back to your zone at these times:

- when you close the map
- when you enter the world
- when you go into a new zone

`GetPlayerMapPosition("player")` reads the zone that the map is set to. As a
result, code can read your position without setting the map first:

```lua
-- world map closed, after you go into a new zone
local x, y = GetPlayerMapPosition("player")   -- your position in this zone
```

While the map is open, a zone change does not move it. The map stays on the
zone that you look at.

## `C_Map.GetAreaInfo(areaID)`

Returns the localized
`AreaTable.dbc` name for an area id — zones and subzones alike — or `nil`
for non-numeric / non-positive input or an id with no row. `AreaTable.dbc`
is a client DBC (always loaded, synchronous, localized), so the name is
available for any id with no async/cache step — unlike creature/item names.

```lua
C_Map.GetAreaInfo(12)   -- "Elwynn Forest"
C_Map.GetAreaInfo(9)    -- "Northshire Valley"
```

The name is in the client's active locale — the same source as
`GetRealZoneText` and the paperdoll zone name — so it matches what the
game displays everywhere.

## `C_Map.GetAreas()`

ClassicAPI extension. Returns `{ [areaID] = name, … }` — every
`AreaTable.dbc` row with a non-empty localized name, as an id→name map.
Same "surface the hidden DBC" pattern as
[`C_Map.GetAreaTriggers`](#c_mapgetareatriggerinfotriggerid--c_mapgetareatriggersmapid).

The enumeration — not the per-id `GetAreaInfo` — is what name databases
need: name→id resolution, reverse search, and iterating the full id set.
Every key round-trips with `GetAreaInfo`; empty-name rows are omitted. The
map includes *every* named area (technical/internal ones too), so
consumers wanting only "real" zones should filter.

```lua
local areas = C_Map.GetAreas()
print(areas[12])                 -- "Elwynn Forest"

-- build a name -> id index
local byName = {}
for id, name in pairs(areas) do byName[name] = id end
```

Lets a name-DB addon drop its shipped zone-name tables (pfQuest's
`db/<locale>/zones.lua`): repoint `pfDB["zones"]["loc"] = C_Map.GetAreas()`
(merging so the fork's overrides still apply). Live client data in the
active locale — no locale/rename drift vs a scraped table.

## `C_Map.GetBestMapForUnit(unitToken)`

Returns the `AreaTable.dbc` area ID the given unit is currently in,
or `nil` if the unit isn't trackable. The ID is the zone-level
AreaTable ID. For the player, it is the zone that `GetRealZoneText`
shows. For party and raid members, it is the zone that the server sends
for them.

Coverage:

- `"player"` — always works.
- `"party1".."party4"` — works even for members in other zones / on
  other continents, because the member does not have to be near you.
- `"raid1".."raid40"` — same; covers the full raid roster.
- `"target"`, `"mouseover"`, `"focus"` and any other token that
  resolves to the player or a group member — works.
- NPCs, other players not in your group — `nil`.

```lua
/dump C_Map.GetBestMapForUnit("player")
-- 1519                                            (Stormwind City)
/dump C_Map.GetBestMapForUnit("party3")
-- 876                                             (party member on GM Island)
/dump C_Map.GetBestMapForUnit("target")
-- nil                                             (target is an NPC)
```

**The returned ID is an `AreaTable.dbc` area ID, not a UI map ID.**
Stormwind City here is `1519`. Addons that hardcode UI map IDs need a
translation table (or, simpler: compare against IDs this same function
produces).

## `C_Map.GetMapAreaIDs()`

ClassicAPI extension. Returns `{ [mapName] = areaID, … }` — each
`WorldMapArea.dbc` map's name (the dir the engine uses for its map
textures) mapped to its `AreaTable` areaID.

`GetMapZones()` enumerates
only a continent's *outdoor* zones — so a browsed **city or instance map**
(Orgrimmar, Undercity, Alterac Valley) can't be resolved to a zone id, which
means addons can't match zone-keyed content (a flight master, a POI) to it.
This maps those names to their zone ids:

```lua
-- resolve a browsed map to an areaID, cities included
local areaID = C_Map.GetMapAreaIDs()[GetMapInfo()]
```

> The key is the `WorldMapArea` name, which matches `GetMapInfo()`'s returned
> dir for the vast majority of maps — but a few Blizzard map folders are
> spelled differently from the area name (the Orgrimmar map's folder is
> `"Ogrimmar"`), so `GetMapAreaIDs()[GetMapInfo()]` can miss for those. For
> those, resolve by zone name instead (`GetMapZones` → name → areaID).

Continent-spanning rows (areaID 0) and unnamed rows are omitted. Pairs with
[`C_Map.GetAreas`](#c_mapgetareas) (areaID → name) and
[`C_Map.GetMapWorldSize`](#c_mapgetmapworldsizeareaid) (areaID → yards).

## `C_Map.GetMapOverlays([areaID])`

ClassicAPI extension. Returns every `WorldMapOverlay.dbc` entry for a
zone — **explored or not** — with the tile grid fully resolved. The
engine's own `GetNumMapOverlays` / `GetMapOverlayInfo` only expose
overlays the character has discovered (the exploration gate is a
server-fed list), which is why map-reveal addons traditionally ship
hand-measured overlay tables; this replaces those with a live DBC
read that works for every zone on any client.

With no argument, returns the overlays of the world map's currently
**viewed** zone (the same continent/zone selection `GetMapInfo`
resolves — so it drops straight into a `WorldMapFrame_Update` hook).
With a numeric `areaID` (`AreaTable.dbc` id, the same identity
`C_Map.GetBestMapForUnit` returns), returns that zone's overlays from
anywhere.

Each overlay table:

| field | meaning |
|---|---|
| `textureName` | bare DBC name (`"GOLDSHIRE"`) |
| `texturePath` | `Interface\WorldMap\<dir>\GOLDSHIRE` (engine format) |
| `areaID` | primary `AreaTable` id the overlay reveals (first nonzero) |
| `areaIDs` | array of all `AreaTable` ids it reveals (usually one; 52 of 707 overlays span 2–3 subzones) |
| `textureWidth` / `textureHeight` | the DBC placement rect |
| `offsetX` / `offsetY` | placement on the zone canvas |
| `mapPointX` / `mapPointY` | DBC map-point fields |
| `hitRectTop` / `hitRectLeft` / `hitRectBottom` / `hitRectRight` | hit rectangle in world-map canvas px (≈1002×668); the tight clickable bounds of the landmass |
| `tileCols` / `tileRows` / `upscaled` | the **resolved** tile grid |
| `tiles` | ready-to-draw tile array (below) |
| `fileDataIDs` | ordered tile texture paths (redundant with `tiles[].file`) |

The `hitRect*` fields are the source addons use to place a **subzone
center** (the texture rect includes transparent padding, so its center is
off; the hit rect is the tight landmass bounds). Normalize against the
≈1002×668 world-map canvas:

```lua
local cx = (ov.hitRectLeft + ov.hitRectRight) / 2 / 1002 * 100  -- center X %
local cy = (ov.hitRectTop  + ov.hitRectBottom) / 2 /  668 * 100  -- center Y %
local w  = (ov.hitRectRight  - ov.hitRectLeft) / 1002 * 100      -- width  %
local h  = (ov.hitRectBottom - ov.hitRectTop)  /  668 * 100      -- height %
```

Overlays with `areaID > 0` cover the [subzone → parent-zone + center/size]
mapping that map addons hand-scrape (pfQuest's `pfDB["zones"]["data"]`).
Reading it live matches *this* client's maps — on a modified client
(Turtle) those differ from the scraped numbers, which is the point.

A row may be **texture-less** — a clickable subzone region with no distinct
art. It still appears, with `textureName == ""`, zero `textureWidth`/
`textureHeight`, and an empty `tiles` table (so `ipairs(ov.tiles)` iterates
zero times), carrying its `areaID`/`areaIDs` + `hitRect*`. Filter art
consumers on `ov.textureName ~= ""`. (The stock and Turtle WoW data give
every overlay a texture, but the schema permits texture-less rows.)

Each `tiles` entry: `file` (texture path including the tile number,
`SetTexture`-ready), `width` / `height` (draw size in map pixels),
`texCoordX` / `texCoordY` (right/bottom texcoords), `offsetX` /
`offsetY` (absolute canvas position). Drawing an overlay is a dumb
loop:

```lua
for _, ov in ipairs(C_Map.GetMapOverlays()) do
    for _, t in ipairs(ov.tiles) do
        local tex = pool:Acquire()
        tex:SetTexture(t.file)
        tex:SetWidth(t.width)  tex:SetHeight(t.height)
        tex:SetTexCoord(0, t.texCoordX, 0, t.texCoordY)
        tex:SetPoint("TOPLEFT", WorldMapDetailFrame, "TOPLEFT", t.offsetX, -t.offsetY)
        tex:Show()
    end
end
```

> **Why `tiles` exists (don't derive the grid yourself).** The
> canonical layout is `ceil(w/256) × ceil(h/256)` tiles numbered
> row-major, and on the stock data that's always right — but Turtle WoW's
> shipped data breaks it in three distinct ways: DBC rects that round
> away a narrow sliver column (Icepoint's Kaneq'nuun has a real 8px
> third column; trusting `ceil` shears the whole overlay into
> misplaced strips), unrelated foreign tiles appended to an overlay's
> number sequence (drawing by file count scatters duplicate landmass),
> and same-rect re-exports at higher resolution (Stonetalon's
> Windshear Crag: 4 real tiles for a 1-tile rect, all of which must be
> kept and scaled). ClassicAPI disambiguates per overlay from the
> actual BLP header dimensions via the engine's own VFS (a sweep of
> all 707 overlays found 108 with such art/DBC mismatches), caches the
> result for the session, and hands back tiles that are simply
> correct. `textureWidth`/`textureHeight` remain the raw DBC rect —
> reliable for placement; it's only the tile count they imply that
> lies.

## `C_Map.GetMapWorldSize([areaID])`

Returns a zone's world size in yards as `width, height` — the physical extent the
map represents, read straight from the `WorldMapArea.dbc` placement rect.
Addons use it to turn map-relative percents into yard distances (range
rings, "N yards away" readouts, proximity checks).

Takes an `areaID` (`AreaTable.dbc` id — the
same identity
[`C_Map.GetBestMapForUnit`](#c_mapgetbestmapforunitunittoken) returns and
[`C_Map.GetMapOverlays`](#c_mapgetmapoverlaysareaid) accepts), returns that
zone's size; with no argument, the world map's currently **viewed** zone
(same resolution `GetMapOverlays()` uses with no arg). Returns `nil, nil`
when the zone can't be resolved.

`width` is the east-west span (world Y), `height` the north-south span
(world X) — the same denominators behind the
[`C_Map.GetAreaTriggerInfo`](#c_mapgetareatriggerinfotriggerid--c_mapgetareatriggersmapid)
map-percent transform, so `mapX/100 * width` and `mapY/100 * height` give a
point's offset in yards within the zone.

```lua
local w, h = C_Map.GetMapWorldSize(85)   -- Tirisfal: ~4518.7, 3012.5
```

## `C_Map.GetMapInfo(uiMapID)`

Returns a map's details table, or `nil` for an id that names no map:

| field | meaning |
|---|---|
| `mapID` | the id you passed |
| `name` | localized map name |
| `mapType` | [`Enum.UIMapType`](Globals.md#enumuimaptype): `1` world, `2` continent, `3` zone, `4` dungeon |
| `parentMapID` | the map one level up. `0` for the world map and for dungeon maps |
| `flags` | always `0` |

**What a `uiMapID` is.** Maps form a three-level tree:

```
World
 +-- Continent (Kalimdor, Eastern Kingdoms)
      +-- Zone (Durotar, Elwynn Forest, ...)
```

A **zone** is named by its positive `AreaTable.dbc` area id — the same
identity [`C_Map.GetBestMapForUnit`](#c_mapgetbestmapforunitunittoken)
returns. The **continent** level has no area id, so it uses **negative**
ids: Kalimdor is `-13`, and Eastern Kingdoms is `-14`. Instance maps
(dungeons, raids, battlegrounds) use negative ids in the same way. The
**world** map is `947`, the same id as on retail. No zone has this id. The
ranges never overlap, so every function in this section accepts each kind.

Read the ids from `GetMapChildrenInfo`, `GetFallbackWorldMapID`, or
`GetBestMapForUnit` rather than writing them in by hand.

```lua
/dump C_Map.GetMapInfo(14)
-- mapID=14, name="Durotar", mapType=3, parentMapID=-13
/dump C_Map.GetMapInfo(-13)
-- mapID=-13, name="Kalimdor", mapType=2, parentMapID=947
```

The world map names the whole world but carries no coordinate rect, so the
coordinate functions return `nil` for it.

## `C_Map.GetMapChildrenInfo(uiMapID [, mapType, allDescendants])`

Returns an array of [`C_Map.GetMapInfo`](#c_mapgetmapinfouimapid) tables for
the maps below `uiMapID`: the continents of the world map, or the zones of a
continent. A zone has no children, so it gives an empty table. Always returns
a table.

| Argument | Meaning |
|---|---|
| `mapType` | An [`Enum.UIMapType`](Globals.md#enumuimaptype) value. The array then holds only maps of this type. |
| `allDescendants` | Pass `true` to get every level below `uiMapID`. Without it, the array holds only the next level. |

```lua
local continents = C_Map.GetMapChildrenInfo(C_Map.GetFallbackWorldMapID())
-- 2 entries: Kalimdor (-13), Eastern Kingdoms (-14)

local zones = C_Map.GetMapChildrenInfo(-13)
-- 35 entries: Durotar (14), Mulgore (215), ...

-- the zones of all continents
local allZones = C_Map.GetMapChildrenInfo(C_Map.GetFallbackWorldMapID(), Enum.UIMapType.Zone, true)
```

With `allDescendants`, the zones of a continent come directly after the
continent.

The zone list covers every map a continent has a world map for, city maps
included.

## `C_Map.GetMapInfoAtPosition(uiMapID, x, y)`

Returns the [`C_Map.GetMapInfo`](#c_mapgetmapinfouimapid) table for the zone
at a position on `uiMapID`, or `nil` when the point is on no zone. `x` and
`y` are map-relative, each `0..1`.

Pass a continent id to answer "which zone sits under this point on the
continent map" — the hit test behind clicking a continent.

```lua
/dump C_Map.GetMapInfoAtPosition(-13, 0.589, 0.52)
-- Durotar
```

## `C_Map.GetFallbackWorldMapID()`

Returns the uiMapID of the whole-world map — the safe default to show when
no specific map is known. This is always `947`.

```lua
local worldID = C_Map.GetFallbackWorldMapID()   -- 947
```

## `C_Map.MapHasArt(uiMapID)`

Returns whether the map has a drawable background — that is, whether the
client ships the map's tile art.

This is independent of whether a map has coordinates. The whole-world map
has art but no coordinate rect, while an instance map can have a rect and
no art.

```lua
C_Map.MapHasArt(14)     -- true   (Durotar)
C_Map.MapHasArt(-13)    -- true   (Kalimdor)
C_Map.MapHasArt(-600)   -- false  (an instance map with no art)
```

## `C_Map.GetMapArtLayers(uiMapID)`

Returns the map's art layers, as an array of layer descriptions. Always
returns a table; a map with no art gives an empty one.

This client draws a map's background as one fixed layer, so there is at
most a single entry, and it reads the same for every map that has art:

| Field | Value |
|---|---|
| `layerWidth` / `layerHeight` | `1002`, `668` — the map canvas in pixels |
| `tileWidth` / `tileHeight` | `256`, `256` |
| `minScale` / `maxScale` | `1`, `1` |
| `additionalZoomSteps` | `0` |

Dividing the canvas by the tile size gives the grid the background is cut
into — four tiles wide by three tall, the twelve
[`GetMapArtLayerTextures`](#c_mapgetmapartlayertexturesuimapid-layerindex)
returns:

```lua
local layer = C_Map.GetMapArtLayers(14)[1]
local cols = math.ceil(layer.layerWidth / layer.tileWidth)    -- 4
local rows = math.ceil(layer.layerHeight / layer.tileHeight)  -- 3
```

The scale range is `1` to `1` with no extra zoom steps because a map does
not zoom here — changing zoom switches between the continent and zone
maps instead of scaling one.

## `C_Map.GetMapArtLayerTextures(uiMapID, layerIndex)`

Returns the background tile textures for one of a map's art layers, in
draw order — left to right, then top to bottom. Always returns a table.

A map here has a single art layer, so `layerIndex` `1` gives the
background and any other index gives an empty table. A map with no art
gives an empty table too.

```lua
local tiles = C_Map.GetMapArtLayerTextures(14, 1)
-- 12 entries, "Interface\WorldMap\Durotar\Durotar1" through "...Durotar12"

for i, path in ipairs(tiles) do
    _G["MyMapTile" .. i]:SetTexture(path)
end
```

The tiles form a grid four wide and three tall of 256-pixel squares —
the layout the world map itself draws.

Entries are texture paths, ready to pass to `SetTexture`, in place of the
numeric file ids: a texture is named by its path here. The same
substitution appears in
[`C_Map.GetMapOverlays`](#c_mapgetmapoverlaysareaid) for its
`fileDataIDs`.

## `C_Map.GetPlayerMapPosition(uiMapID, unitToken [, buf])`

Returns a unit's position inside a zone as a `Vector2DMixin`. Call
`:GetXY()` for the two map-relative coordinates (each `0..1`), or read
`.x` / `.y`. Returns `nil` when the unit's world position is outside that
zone — a different zone, or a map with no world rect.

`uiMapID` is a zone or continent id (see
[`C_Map.GetMapInfo`](#c_mapgetmapinfouimapid)) — pass a continent to get the
unit's position on the continent map. The result comes from the unit's live
world coordinates, so it is current the moment you call it and does not
depend on which map the world map frame shows.

```lua
local uiMapID = C_Map.GetBestMapForUnit("player")
local pos = C_Map.GetPlayerMapPosition(uiMapID, "player")
local x, y = pos:GetXY()   -- e.g. 0.595, 0.600
```

Works for the player and any unit whose object is loaded (in range or
targeted). Other units return `nil`. An unknown unit token raises an
error, the same as `UnitHealth` and the other unit functions.

If you give `buf` (ClassicAPI extension), a vector from an earlier call,
the function writes the new `x` and `y` into it and returns it. It makes
no new table. Use this form for coordinate text that updates on each
frame. When the unit is not on the map, the function returns `nil` and
does not change `buf`.

## `C_Map.GetWorldPosFromMapPos(uiMapID, mapPosition)`

Converts a map-relative position on a zone to absolute world coordinates.
Returns `continentID, worldPosition`:

- `continentID` — the `Map.dbc` map the zone sits on (`0` Eastern
  Kingdoms, `1` Kalimdor, or an instance map).
- `worldPosition` — a `Vector2DMixin` of the world coordinates (`.x`
  north, `.y` west).

`uiMapID` is a zone or continent id (see
[`C_Map.GetMapInfo`](#c_mapgetmapinfouimapid)). `mapPosition` is any table
with `.x` / `.y` in `0..1` (a `Vector2DMixin`, or the result of
[`C_Map.GetPlayerMapPosition`](#c_mapgetplayermappositionuimapid-unittoken--buf)).
Returns `nil` when the zone has no world rect. This is the inverse of
[`C_Map.GetMapPosFromWorldPos`](#c_mapgetmapposfromworldposcontinentid-worldposition-overrideuimapid).

```lua
local uiMapID = C_Map.GetBestMapForUnit("player")
local pos = C_Map.GetPlayerMapPosition(uiMapID, "player")
local continentID, world = C_Map.GetWorldPosFromMapPos(uiMapID, pos)
```

## `C_Map.GetMapPosFromWorldPos(continentID, worldPosition[, overrideUiMapID])`

Converts absolute world coordinates to a map-relative position. Returns
`uiMapID, mapPosition`:

- `uiMapID` — the `AreaTable.dbc` zone the point falls in.
- `mapPosition` — a `Vector2DMixin` with `.x` / `.y` in `0..1`.

`continentID` is a `Map.dbc` map id. `worldPosition` is a table with `.x` /
`.y` world coordinates. Without `overrideUiMapID`, the result is the zone
the point falls in. Pass `overrideUiMapID` (a zone or continent id) to force
the result into that specific map. The call then returns `nil` when the
point lies outside it. This is the inverse of
[`C_Map.GetWorldPosFromMapPos`](#c_mapgetworldposfrommapposuimapid-mapposition).

```lua
local uiMapID, pos = C_Map.GetMapPosFromWorldPos(continentID, world)
```

## `C_Map.GetMapRectOnMap(uiMapID, topUiMapID)`

Returns where a zone sits on its continent map, as four numbers:
`minX, maxX, minY, maxY` — the zone's bounding rectangle in `0..1`
continent coordinates. Returns nothing (`nil`) when the zone has no world
rect.

`uiMapID` is the zone. `topUiMapID` is the map to measure against, normally
the zone's continent (see [`C_Map.GetMapInfo`](#c_mapgetmapinfouimapid)).
When `topUiMapID` is `0` or names no map, the call uses the continent of
the zone. When `topUiMapID` names a map that has no world rect, the call
returns `nil`.

```lua
local minX, maxX, minY, maxY = C_Map.GetMapRectOnMap(14, -13)  -- Durotar on Kalimdor
```

A zone placed off the edge of the standard continent map can return values
outside `0..1`.

## `C_Map.SetUserWaypoint(uiMapPoint)`

Places the user waypoint — the single player-set map pin — and returns whether
it was set. Fires `USER_WAYPOINT_UPDATED`.

`uiMapPoint` is a table with these fields:

| field | meaning |
|---|---|
| `uiMapID` | the map the pin sits on |
| `position` | a `vector2` with `.x` / `.y` in `0..1` |
| `z` | optional height |

Build one with `UiMapPoint.CreateFromCoordinates(uiMapID, x, y[, z])` or
`UiMapPoint.CreateFromVector2D(uiMapID, position[, z])`.

```lua
C_Map.SetUserWaypoint(UiMapPoint.CreateFromCoordinates(14, 0.5, 0.6))
```

Returns `false` for a malformed point, or for a map that cannot hold a pin
(see [`C_Map.CanSetUserWaypointOnMap`](#c_mapcansetuserwaypointonmapuimapid)).
The pin lasts for the session and survives a UI reload.

## `C_Map.GetUserWaypoint()` / `C_Map.HasUserWaypoint()` / `C_Map.ClearUserWaypoint()`

`GetUserWaypoint` returns the pin as a UiMapPoint table, or `nil` when none is
set. `HasUserWaypoint` returns whether one is set. `ClearUserWaypoint` removes
it and fires `USER_WAYPOINT_UPDATED`.

```lua
local point = C_Map.GetUserWaypoint()
if point then
    local x, y = point.position:GetXY()
end
```

## `C_Map.GetUserWaypointPositionForMap(uiMapID)`

Returns the pin's position on `uiMapID` as a `vector2`, or `nil` when the pin
does not fall on that map.

The pin is stored against one map, so this converts it to whichever map you
are drawing. A pin dropped on a zone resolves on that zone's continent, and
the reverse.

```lua
-- pin at (0.5, 0.6) on Durotar (14)
local pos = C_Map.GetUserWaypointPositionForMap(-13)   -- on Kalimdor
-- 0.589, 0.534
```

## `C_Map.GetUserWaypointHyperlink()` / `C_Map.GetUserWaypointFromHyperlink(hyperlink)`

`GetUserWaypointHyperlink` returns a link describing the pin, or `nil` when
none is set. `GetUserWaypointFromHyperlink` reads such a link back into a
UiMapPoint, or `nil` when the string is not one.

The payload is `worldmap:uiMapID:x:y`, with both coordinates multiplied by
10000.

```lua
/dump C_Map.GetUserWaypointHyperlink()
-- "|cffffff00|Hworldmap:14:5000:6000|h[Map Pin Location]|h|r"
```

`GetUserWaypointFromHyperlink` takes either a whole link or the bare
`worldmap:` payload, so it can read a link out of chat text.

## `C_Map.CanSetUserWaypointOnMap(uiMapID)`

Returns whether a pin can be placed on the given map. A map needs a coordinate
rect to hold one, so zones, continents, and instance maps accept a pin while
the whole-world map does not.

```lua
C_Map.CanSetUserWaypointOnMap(14)    -- true  (Durotar)
C_Map.CanSetUserWaypointOnMap(947)   -- false (the world map)
```

## `C_Map.GetAreaTriggerInfo(triggerID)` / `C_Map.GetAreaTriggers([mapID])`

ClassicAPI extension. Exposes `AreaTrigger.dbc` — the client's 517
static trigger volumes (subzone-entry, exploration, and teleport
triggers). The engine loads the DBC but exposes **none** of its geometry
to Lua, which is why map addons (pfQuest et al.) ship hand-scraped
trigger tables; this is a live DBC read, same "surface the hidden data"
pattern as [`C_Map.GetMapOverlays`](#c_mapgetmapoverlaysareaid).

- `GetAreaTriggerInfo(triggerID)` — one trigger's info table, or `nil`
  for a missing / out-of-range id.
- `GetAreaTriggers([mapID])` — an array of every trigger's info table,
  optionally filtered to a single `Map.dbc` id (`0` Eastern Kingdoms,
  `1` Kalimdor, `30` Alterac Valley, `489` Warsong Gulch, …).

Each info table carries both the **authoritative raw geometry** and a
**derived, ready-to-draw form**:

| field | meaning |
|---|---|
| `id` | `AreaTrigger.dbc` row id |
| `mapID` | `Map.dbc` id (continent, or an instance map) |
| `x` / `y` / `z` | continent-space **world** coordinates of the center |
| `radius` | sphere-trigger radius (`0` for a box trigger) |
| `isBox` | `true` when the trigger is an oriented box |
| `boxLength` / `boxWidth` / `boxHeight` / `boxYaw` | box dims + yaw (all `0` for a sphere) |
| `areaID` | `AreaTable` zone the point falls in — **absent** if unresolved |
| `mapX` / `mapY` | position as a `0..100` zone-relative percent — **absent** alongside `areaID` |

The raw `x`/`y`/`z` come straight from the DBC. `areaID`/`mapX`/`mapY`
are derived from the `WorldMapArea.dbc` zone rect (WoW's world axes:
`+X` north, `+Y` west). `mapX` is the **horizontal** map axis (off
world Y), `mapY` the **vertical** (off world X) — the standard WoW /
pfQuest / Astrolabe convention:

```
mapX% = (locLeft - y) / (locLeft - locRight)  * 100   -- horizontal
mapY% = (locTop  - x) / (locTop  - locBottom) * 100   -- vertical
```

The zone is chosen by which one's **drawn landmass** the point sits on:
`WorldMapArea` rects are loose overlapping boxes, so a point near a
border falls in several; the `WorldMapOverlay` hit rects trace the real
landmass, and the zone the point is deepest inside an overlay of wins
(the runtime stand-in for an ADT area lookup). When the point is on no
zone's overlay it falls back to the most-interior containing rect; when
no rect contains it at all (open sea, an instance with no `WorldMapArea`
row, a degenerate rect), the three derived fields are simply omitted —
the raw world coords are
always present.

```lua
-- One trigger, its position as a world-map percent point:
local t = C_Map.GetAreaTriggerInfo(2)
if t.areaID then
    print(t.areaID, t.mapX, t.mapY)  -- 85  21.89  67.87  (Tirisfal)
end

-- Every trigger in Warsong Gulch:
for _, t in ipairs(C_Map.GetAreaTriggers(489)) do
    -- t.x/y/z world coords, t.radius or t.isBox geometry, t.mapX/mapY
end
```

> **Matches the pfQuest-turtle trigger table 1:1.** Keyed by trigger
> id, the resolved `areaID` + `mapX`/`mapY` line up with
> `pfQuest-turtle`'s scraped `areatrigger-turtle.lua` (id 2 →
> `{21.89, 67.87, 85}` Tirisfal; id 45 → `{68, 17, 796}`). One
> difference in kind: a scraped table may list a trigger under several
> maps at once (a subzone *and* its parent continent); this resolves to
> the single zone whose **drawn landmass** the point sits on (via the
> WorldMapOverlay hit rects — the runtime stand-in for an ADT area
> lookup). An addon can drop `GetAreaTriggers()` straight in place of a
> shipped table.
