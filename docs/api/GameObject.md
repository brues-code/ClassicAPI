# GameObject

The gameobject analog of [`C_CreatureInfo`](Creature.md) — reads the
client-side gameobject cache (`gameobjectcache.wdb`) by GO entry ID.
The cache fills when the server answers a gameobject query.

## `C_GameObjectInfo.GetGameObjectInfoByID(gameObjectID)`

Synchronous **peek** — returns a table for a cached gameobject, `nil`
otherwise:

```lua
local info = C_GameObjectInfo.GetGameObjectInfoByID(47297)
-- { gameObjectID = 47297, name = "Mesa Elevator", type = 11, displayID = 360 }
```

`type` is the `GameObjectType` (0=door, 1=button, 3=chest, 5=generic,
6=trap, 10=goober, …). For example, Mesa Elevator (47297) is type 11,
and Windrunner (176250) is type 15 with displayID 7087.

## `C_GameObjectInfo.RequestLoadGameObjectByID(gameObjectID)`

Asynchronously fetches an uncached gameobject — asks the server for
it and fires **`GAMEOBJECT_DATA_LOAD_RESULT(
gameObjectID, success)`** when it lands, after which
`GetGameObjectInfoByID` returns its data. Returns `true` if accepted;
fires synchronously on a cache hit. Same shape as
[`C_CreatureInfo.RequestLoadCreatureByID`](Creature.md#c_creatureinforequestloadcreaturebyidcreatureid).

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GAMEOBJECT_DATA_LOAD_RESULT")
f:SetScript("OnEvent", function()  -- arg1 = gameObjectID, arg2 = success
    if arg2 then local info = C_GameObjectInfo.GetGameObjectInfoByID(arg1) end
end)
C_GameObjectInfo.RequestLoadGameObjectByID(7000032)
```

## `ClosestGameObjectPosition(gameObjectID)`

Returns `xPos, yPos, distance` — the world position of the nearest game
object with the given GO-template ID, and its distance from the player in
yards. Returns nothing (nil) when no matching object is in range.

```lua
local x, y, dist = ClosestGameObjectPosition(1617)   -- nearest Herb Bush, etc.
if x then
    -- x, y = world coords; dist = yards from the player
end
```

The game-object counterpart of
[`ClosestUnitPosition`](Unit.md#closestunitpositioncreatureid). It searches
the objects that the client currently sees, but only game objects.
Same caveat: this finds the nearest **currently-visible**
object of that entry rather than reading a static starting-zone
database (there is no such database here).
