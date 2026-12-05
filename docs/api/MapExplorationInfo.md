# MapExplorationInfo

`C_MapExplorationInfo.GetExploredMapTextures` and
`GetUnexploredMapTextures` (ClassicAPI extension) are the
exploration-filtered views of a zone's `WorldMapOverlay.dbc` overlays.
Together with [`C_Map.GetMapOverlays`](Map.md#c_mapgetmapoverlaysareaid) (which
returns **all** overlays) they form the three-way split:

| function | returns |
|---|---|
| `C_MapExplorationInfo.GetExploredMapTextures(areaID)` | only overlays the player has **discovered** |
| `C_MapExplorationInfo.GetUnexploredMapTextures(areaID)` | only overlays **not** yet discovered |
| `C_Map.GetMapOverlays(areaID)` | **all** overlays, explored or not |

All three return the same per-overlay table shape (see
`GetMapOverlays`). These two only filter it. An overlay counts as
explored when the player has explored one of its areas. This is the same
rule that `GetNumMapOverlays` and `GetMapOverlayInfo` use. The `areaID`
argument works for any zone, not only the zone on the world map. With no
argument, both functions use the current map view.

## `C_MapExplorationInfo.GetExploredMapTextures([areaID])`

Returns an array of
the overlay tables for overlays the local player **has discovered** in the
zone — same shape as [`C_Map.GetMapOverlays`](Map.md#c_mapgetmapoverlaysareaid),
including `fileDataIDs` (here it
holds `SetTexture`-ready texture *paths*, since there are no numeric
fileDataIDs). Empty before the player is resident (character select).

```lua
for _, tex in ipairs(C_MapExplorationInfo.GetExploredMapTextures(12)) do
    -- tex.fileDataIDs[i] -> SetTexture path; tex.offsetX/offsetY placement
end
```

## `C_MapExplorationInfo.GetUnexploredMapTextures([areaID])`

ClassicAPI extension — the complement: overlays the player has **not**
discovered, the pieces a map-reveal addon draws over the fogged base map.
The related [`C_Map.GetMapOverlays`](Map.md#c_mapgetmapoverlaysareaid) returns
*everything*. Same table shape and
`areaID` semantics as the explored getter.

## `C_MapExplorationInfo.GetExploredAreaIDsAtPosition(uiMapID, normalizedPosition)`

Returns the explored areas at a point on a map, as an array of AreaTable
IDs. Returns nil when there are none.

- `uiMapID` — the map to look on.
- `normalizedPosition` — a `CreateVector2D(x, y)` value (or a `{x = …, y
  = …}` table). Both values go from 0 to 1 across the map.

An area is at the point when its revealed map art covers the point. The
match follows the exact shape of the art, not a rectangle around it. A
point on bare base map gives nil, even inside the bounds of an area's art.
When art overlaps, the most visible area comes first. Unexplored areas are
never in the result.

Use the first ID that has a name to label the map under the cursor:

```lua
local ids = C_MapExplorationInfo.GetExploredAreaIDsAtPosition(mapID, CreateVector2D(x, y))
local name = ids and C_Map.GetAreaInfo(ids[1])
```
