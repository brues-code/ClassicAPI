# TaxiMap

Backports of the taxi-map node enumerators, reading
`TaxiNodes.dbc` (static) and the open flight master's live session. Both
also register the `Enum.FlightPathFaction` (`Neutral=0`, `Horde=1`,
`Alliance=2`) and `Enum.FlightPathState` (`Current=0`, `Reachable=1`,
`Unreachable=2`) tables, so code comparing against those enums
ports unchanged.

Ship both because they answer different questions:

| function | source | use |
|---|---|---|
| `C_TaxiMap.GetTaxiNodesForMap([mapID])` | `TaxiNodes.dbc` (static) | every flight point (one continent, or all with no arg), faction-tagged, discovered or not — for a database / map overlay |
| `C_TaxiMap.GetAllTaxiNodes([uiMapID])` | live taxi session | the nodes reachable from the **open** flight master, with per-node state + the slot index to fly — for a flight-map UI |

## `C_TaxiMap.GetTaxiNodesForMap([mapID])`

Returns an array of flight masters. A numeric `mapID` (a `Map.dbc` id —
`0` Eastern Kingdoms, `1` Kalimdor, `30` Alterac Valley, … — the same
identity `C_Map.GetAreaTriggers([mapID])` uses) filters to that continent.
**Omitted / non-number returns
every flight master on every continent** — a one-call flight database
(each entry carries its own `mapID`). This is a ClassicAPI extension to
the required-argument signature.

Only real flight masters are returned. `TaxiNodes.dbc` also contains
non-flight rows — transports/boats/zeppelins (no flight mount) and
non-selectable markers like Northshire Abbey or standalone instance
entries (no connecting flight path) — which are filtered out: a node is
included only if it has a flight mount **and** is a `TaxiPath.dbc`
endpoint (some flight path connects to it).

Each entry:

| field | meaning |
|---|---|
| `nodeID` | `TaxiNodes.dbc` row id |
| `name` | localized node name (`"Stormwind, Elwynn Forest"`) |
| `faction` | `Enum.FlightPathFaction` — Alliance-mount-only → `Alliance`, Horde-only → `Horde`, both → `Neutral` |
| `reachable` | *(ext)* a flight path leads *to* this node (in-degree > 0). `false` = departure-only, reachable only by other means (druid Teleport → "Nighthaven, Moonglade"; a boat dock → "Stormwind Harbor") |
| `position` | vector (`position.x`, `position.y`, `position:GetXY()`), 0–1 on the continent map |
| `mapID` | *(ext)* continent `Map.dbc` id |
| `x` / `y` / `z` | *(ext)* raw continent world coords |
| `areaID` | *(ext)* the `AreaTable` zone, from the node's own name — its **location** if that's a mapped city ("Orgrimmar" → Orgrimmar city), else the **zone** suffix ("…, Western Plaguelands" → WPL). Authoritative; absent if unresolved |
| `mapX` / `mapY` | *(ext)* 0–100 position within that zone (`mapX` horizontal, `mapY` vertical) |

`nodeID` / `name` / `faction` / `position` are the standard fields; the
rest are ClassicAPI extensions (marked *(ext)*). `position` is
continent 0–1, while `areaID` + `mapX`/`mapY` let a zone-map
addon pin directly. `areaID` comes from the node's **name**, matched
against `AreaTable` — the location part when it's a mapped city
("Orgrimmar, Durotar" → Orgrimmar city, so a capital's master pins on
the city map), otherwise the zone suffix ("Chillwind Camp, Western
Plaguelands" → WPL). Each candidate is accepted only if its map rect
contains the node, so this is right at borders a purely geometric guess
gets wrong (Chillwind → WPL, not the Alterac box it sits in). Nodes
whose name resolves to no containing zone fall back to a geometric
guess. `isUndiscovered` is not set — every node is returned regardless
of discovery.

```lua
for _, n in ipairs(C_TaxiMap.GetTaxiNodesForMap(0)) do
    if n.faction == Enum.FlightPathFaction.Alliance and n.areaID then
        Pin(n.areaID, n.mapX, n.mapY, n.name)   -- zone-map pin
    end
end
```

Replaces hand-scraped flight tables (pfQuest's `pfDB.meta.flight`):
draw a node per entry (filtered by faction, using `areaID`+`mapX`/`mapY`)
exactly like `SearchAreaTriggerID`. Auto-covers custom-server flight
points — no NPC-id curation.

## `C_TaxiMap.GetAllTaxiNodes([uiMapID])`

Returns the live flight-master destination list — the nodes reachable
from the **currently open** taxi map, with reachability state and the
slot index needed to take the flight. **Only meaningful while the taxi
map is open** (between `TAXIMAP_OPENED` and `TAXIMAP_CLOSED`); returns an
empty table otherwise. `uiMapID` is accepted for signature parity
but ignored (there is a single active taxi map).

Each entry:

| field | meaning |
|---|---|
| `slotIndex` | the legacy `1..NumTaxiNodes()` index — pass to `TakeTaxiNode(slotIndex)` to fly |
| `name` | node name |
| `position` | vector (`position.x`, `position.y`, `position:GetXY()`), 0–1 on the flight-map image |
| `state` | `Enum.FlightPathState` — `CURRENT`→`Current`, `REACHABLE`→`Reachable`, `DISTANT`/none→`Unreachable` |
| `nodeID` | `TaxiNodes.dbc` id (resolved from the slot's node record; `0` if absent) |

No `faction` / `isUndiscovered` here — `GetAllTaxiNodes` doesn't
carry them (reachability implies faction); that data lives on
`GetTaxiNodesForMap`. The `textureKit` / `useSpecialIcon` cosmetic
fields have no equivalent here and are omitted.

```lua
-- Fly to the first reachable destination:
for _, n in ipairs(C_TaxiMap.GetAllTaxiNodes()) do
    if n.state == Enum.FlightPathState.Reachable then
        TakeTaxiNode(n.slotIndex)
        break
    end
end
```

This is the interactive counterpart to `GetTaxiNodesForMap`: session-gated
and player-relative (its whole point is the open master's reachable set),
which is why a static database like pfQuest uses `GetTaxiNodesForMap`
instead.

## `C_TaxiMap.GetTaxiPaths()`

Returns every flight path (directed edge) in `TaxiPath.dbc` as an array of
tables — the taxi routing graph. No flight master needed; reads the DBC
directly.

```lua
local paths = C_TaxiMap.GetTaxiPaths()
-- paths[i] = { pathID = 94, fromNodeID = 8, toNodeID = 16, cost = 110 }
```

| Field | Type | Meaning |
|-------|------|---------|
| `pathID` | number | `TaxiPath.dbc` id — pass to `GetTaxiPathWaypoints` |
| `fromNodeID` | number | source `TaxiNodes.dbc` id |
| `toNodeID` | number | destination `TaxiNodes.dbc` id |
| `cost` | number | flight cost in copper (the routing weight) |

Directed — `A→B` and `B→A` are two separate entries with their own path IDs
and geometry. Combine with `GetTaxiNodesForMap` (the node table) to build a
weighted graph, and with `GetTaxiPathWaypoints` to measure real distances.

## `C_TaxiMap.GetTaxiPathWaypoints(pathID)`

Returns the waypoint polyline of one flight path as an array of world
coordinates, ordered by node index (flight order).

```lua
local wp = C_TaxiMap.GetTaxiPathWaypoints(94)
-- wp[i] = { x = -8851.66, y = 498.55, z = 111.26, mapID = 0 }
```

| Field | Type | Meaning |
|-------|------|---------|
| `x`, `y`, `z` | number | world position (yards) |
| `mapID` | number | continent (`Map.dbc` id) |

Returns nothing for an unknown `pathID` or an empty path. Sum the 3D distances
between consecutive waypoints for the path's length; taxi flight
speed is 32 yd/s, so `length / 32 ≈ flight seconds` for a single hop.
(Multi-hop trips are shorter than the sum of their segments — the server cuts
the corner at each intermediate flight master via data not present in any
client file, so a client-side estimate of a chained route is an upper bound.)

## `C_TaxiMap.GetTaxiRoute(slotIndex)`

Returns the node chain the client would actually fly to a taxi-map slot, as an
array of `TaxiNodes.dbc` IDs in flight order (`{ currentNodeID, …, destNodeID }`).
`slotIndex` is the legacy `1..NumTaxiNodes()` index (the same one
`TaxiNodeName`/`TakeTaxiNode` take). **Only meaningful while the taxi map is
open.**

```lua
local route = C_TaxiMap.GetTaxiRoute(slotIndex)
-- route = { 8, 16, 43, 66 }  (Thelsamar -> Refuge Pointe -> Aerie Peak -> Chillwind)
```

This is the exact chain `TakeTaxiNode(slotIndex)` would send to the server —
the same route the client chooses: a single direct hop when a direct flight
path exists (`{ current, dest }`), otherwise the client's precomputed multi-hop
route (which, per character, may detour around flight points you haven't
discovered). Returns nothing when the map is closed, the slot is out of range,
it's the current node, or no route exists.

Pairs with `GetTaxiPaths` (each consecutive `(from, to)` names a `pathID`) and
`GetTaxiPathWaypoints` (that path's geometry) to measure a chained trip without
matching flight-map pixel coordinates back to nodes.
