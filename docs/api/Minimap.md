# Minimap

## `C_Minimap.GetViewRadius()`

Returns the distance in yards from the center of the minimap to its edge at
the current zoom level. When the minimap shows its indoor view, the value
comes from the indoor zoom (`minimapInsideZoom`). At other times, it comes
from the outdoor zoom (`minimapZoom`).

| Zoom | Outdoors | Indoors |
|---|---|---|
| 0 | 233.3 | 150 |
| 1 | 200 | 120 |
| 2 | 166.7 | 90 |
| 3 | 133.3 | 60 |
| 4 | 100 | 40 |
| 5 | 66.7 | 25 |

The minimap sends `MINIMAP_UPDATE_ZOOM` when it changes between its indoor
and outdoor views. The indoor view does not always agree with
[`IsIndoors()`](State.md#isindoors), so use this function for the minimap.

```lua
-- pixels per yard on the minimap, to put a pin at the correct distance
local pixelsPerYard = (Minimap:GetWidth() / 2) / C_Minimap.GetViewRadius()
```
