# Creature

## `C_CreatureInfo.GetCreatureID(guid)`

Returns the creature template / NPC id for a unit GUID, or `nil`. The id is
the same one the game uses to look up the creature's name, and the same one
Wowhead and Turtle's database show in their NPC pages.

```lua
C_CreatureInfo.GetCreatureID(UnitGUID("target"))   -- 1842 for Hogger
C_CreatureInfo.GetCreatureID(UnitGUID("pet"))      -- pet's creature template ID
C_CreatureInfo.GetCreatureID(UnitGUID("player"))   -- nil (no entry on players)
```

While the unit is in view, the id is read live from the unit, so it always
matches the name you see. Some spawn points pick one of several templates,
and a respawn can pick a different one. When such a unit is out of view, the
id comes from the GUID instead, and that id is the spawn point's first
template, which can differ from the unit's current name.

Accepts creature GUIDs (`0xF130xxxx…`) and pet GUIDs
(`0xF140xxxx…`). Returns `nil` for:
- non-string input or malformed GUIDs
- player GUIDs — a player carries no template
- a pet that is out of view — a pet GUID does not carry its template
- game-object / dynamic-object / corpse / item GUIDs — `C_CreatureInfo`
  doesn't surface entry IDs for these even though the bits are in the
  same range; addons that need them can shift the raw GUID themselves
  (`(guid >> 24) & 0xFFFFFF`)
- entry IDs of 0 — the engine never assigns 0; treated as "no info"

The standard 16-digit (`"0xHHHHHHHHLLLLLLLL"`) and 8-digit
(`"0xLLLLLLLL"`) GUID-string forms are both accepted, the same forms
the `C_PlayerInfo.GUIDIs*` functions take.

The creatureID this returns is exactly what
[`C_CreatureInfo.GetCreatureInfoByID`](#c_creatureinfogetcreatureinfobyidcreatureid)
takes — `GetCreatureInfoByID(GetCreatureID(UnitGUID("target")))` gives
the target's cached name/type/family/rank.

## `C_CreatureInfo.GetCreatureInfoByID(creatureID)`

Reads the client-side **creature cache** (`creaturecache.wdb`) for an
NPC/creature by ID and returns a
table — or `nil` if it isn't cached:

```lua
local info = C_CreatureInfo.GetCreatureInfoByID(61332)
-- {
--   creatureID = 61332,
--   name       = "Misthoof Stag",
--   subName    = "",     -- title/subtitle ("" if none)
--   type       = 1,      -- CreatureType: 1=Beast, 7=Humanoid, …
--   family     = 0,      -- CreatureFamily
--   rank       = 0,      -- 0=normal, 1=elite, 2=rareelite, 3=worldboss, 4=rare
--   displayID  = 10957,  -- model display ID
-- }
```

This is a synchronous **peek** — it returns data only for creatures
already cached (seen this session, or loaded from `creaturecache.wdb`
at login), and `nil` otherwise. Unlike `UnitCreatureType`/
`UnitClassification`, which only work on a *live unit token*, this
answers for any creatureID you have cached — even one not currently in
the world. The function never sends a query to the server.

For a creature that isn't cached yet, call
[`RequestLoadCreatureByID`](#c_creatureinforequestloadcreaturebyidcreatureid)
first and read it once `CREATURE_DATA_LOAD_RESULT` fires.

## `C_CreatureInfo.RequestLoadCreatureByID(creatureID)`

Asynchronously fetches a creature that isn't in the cache yet — asks
the server and fires **`CREATURE_DATA_LOAD_RESULT(creatureID,
success)`** when the server answers, at which point
[`GetCreatureInfoByID`](#c_creatureinfogetcreatureinfobyidcreatureid)
returns its data. The same shape as
[`C_Item.RequestLoadItemData`](Item.md#c_itemrequestloaditemdatabyiditem--c_itemrequestloaditemdataitemlocation).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CREATURE_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()
    -- event args arrive as globals: arg1 = creatureID, arg2 = success
    if arg2 then
        local info = C_CreatureInfo.GetCreatureInfoByID(arg1)
        -- info.name, info.type, info.rank, …
    end
end)

C_CreatureInfo.RequestLoadCreatureByID(10184)   -- Onyxia → fires the event,
                                                --  then GetCreatureInfoByID works
```

Returns `true` if the request was accepted (`false` only on bad input).
If the creature is **already** cached, the
event fires synchronously with `success = true`. On a query that never
resolves it fires once with `success = false` after a timeout.

## `C_CreatureInfo.GetRaceInfo(raceID)`

Localized race name + non-localized token for a race id, read from
`ChrRaces.dbc` (always loaded, so this works for any id at any time —
no unit token required, unlike `UnitRace`). Returns a `RaceInfo` table,
or `nil` for a non-numeric / non-positive id or one with no row.

```lua
local info = C_CreatureInfo.GetRaceInfo(4)
-- { raceName = "Night Elf", clientFileString = "NightElf", raceID = 4 }
```

| Field | Type | Notes |
|-------|------|-------|
| `raceName` | string | Localized display name (client's active locale). |
| `clientFileString` | string | Non-localized token (`"Human"`, `"NightElf"`, `"Scourge"`) — the same string `UnitRace` returns as its 2nd value, used for texture paths. |
| `raceID` | number | Echo of the input id. |

## `C_CreatureInfo.GetClassInfo(classID)`

Localized class name + locale-independent token for a class id, read
from `ChrClasses.dbc`. Returns a `ClassInfo` table, or `nil` for a
non-numeric / non-positive id or one with no row.

```lua
local info = C_CreatureInfo.GetClassInfo(1)
-- { className = "Warrior", classFile = "WARRIOR", classID = 1 }
```

| Field | Type | Notes |
|-------|------|-------|
| `className` | string | Localized display name (client's active locale). |
| `classFile` | string | Locale-independent token (`"WARRIOR"`, `"MAGE"`) — the same string `UnitClass` returns as its 2nd value, and the key used for class colors / icon coords. |
| `classID` | number | Echo of the input id. |

## `C_CreatureInfo.GetCreatureFamilyInfo(creatureFamilyID)`

Info for a pet/beast family (`CreatureFamily.dbc` row), read from the
always-loaded client DBC. Returns a `CreatureFamilyInfo` table, or `nil`
for a non-numeric / non-positive / unused id.

```lua
local info = C_CreatureInfo.GetCreatureFamilyInfo(27)
-- { id = 27, name = "Wind Serpent",
--   iconFile = "Interface\\Icons\\Ability_Hunter_Pet_WindSerpent" }
```

| Field | Type | Notes |
|-------|------|-------|
| `id` | number | Echo of the input id. |
| `name` | string | Localized family name (client's active locale). |
| `iconFile` | string | Icon **texture path**. The DBC stores the path, so this is a string usable directly with `texture:SetTexture(...)`. `""` for families with no icon (warlock pets: Imp, Voidwalker, Succubus, Felhunter, …). |

## `C_CreatureInfo.GetCreatureFamilyIDs()`

Array of every populated `CreatureFamily.dbc` id, in ascending order.
The id space is sparse (unused rows like 10, 13, 14, 22 are skipped), so
this is the load-bearing piece for iterating families — each element
round-trips with
[`GetCreatureFamilyInfo`](#c_creatureinfogetcreaturefamilyinfocreaturefamilyid).

```lua
local ids = C_CreatureInfo.GetCreatureFamilyIDs()
-- { 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 15, 16, ... }
for _, id in ipairs(ids) do
    local fam = C_CreatureInfo.GetCreatureFamilyInfo(id)
    -- fam.name, fam.iconFile
end
```

## `C_CreatureInfo.GetFactionInfo(raceID)`

Faction-group info for a **race** (Alliance or Horde), read from the
client DBCs. Returns a `FactionInfo` table, or `nil` for a non-numeric /
non-positive / unknown race, or a race with no named group.

```lua
local info = C_CreatureInfo.GetFactionInfo(1)   -- Human
-- { name = "Alliance", groupTag = "Alliance" }
C_CreatureInfo.GetFactionInfo(2)   -- Orc  → { name = "Horde", groupTag = "Horde" }
```

| Field | Type | Notes |
|-------|------|-------|
| `name` | string | Localized faction-group name (`"Alliance"`, `"Horde"`, or the locale's translation). |
| `groupTag` | string | Locale-independent tag: `"Alliance"` or `"Horde"`. |

This is the by-`raceID` form of the stock `UnitFactionGroup(unit)`
(which returns `groupTag, name` for a live unit) — same resolution, no unit
required. It always gives the same answer as `UnitFactionGroup` for a
unit of that race.

## `C_CreatureInfo.GetCreatureTypeInfo(creatureTypeID)`

Info for a creature type (`CreatureType.dbc` row), read from the
always-loaded client DBC. Returns a `CreatureTypeInfo` table, or `nil`
for a non-numeric / non-positive / unused id.

```lua
local info = C_CreatureInfo.GetCreatureTypeInfo(7)
-- { id = 7, name = "Humanoid" }
```

| Field | Type | Notes |
|-------|------|-------|
| `id` | number | Echo of the input id. |
| `name` | string | Localized type name (client's active locale). |

The type ids: `1` Beast, `2` Dragonkin, `3` Demon, `4` Elemental, `5`
Giant, `6` Undead, `7` Humanoid, `8` Critter, `9` Mechanical, `10` Not
specified, `11` Totem. Pairs with
[`UnitCreatureTypeID`](Unit.md#unitcreaturetypeidunit) (id → name) and
[`GetCreatureTypeIDs`](#c_creatureinfogetcreaturetypeids).

## `C_CreatureInfo.GetCreatureTypeIDs()`

Array of every `CreatureType.dbc` id (contiguous `1`..`11`),
each round-tripping with
[`GetCreatureTypeInfo`](#c_creatureinfogetcreaturetypeinfocreaturetypeid).

```lua
local ids = C_CreatureInfo.GetCreatureTypeIDs()
-- { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }
```
