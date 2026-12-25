// This file is part of ClassicAPI.
//
// ClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// ClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// ClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// `C_Map` map hierarchy — the tree the coordinate layer hangs off:
//
//   GetMapInfo(uiMapID)               -> UiMapDetails table
//   GetMapChildrenInfo(uiMapID [, mapType, allDescendants])
//                                     -> array of UiMapDetails
//   GetMapInfoAtPosition(uiMapID,x,y) -> UiMapDetails at a point
//   GetFallbackWorldMapID()           -> the world map's uiMapID
//
// ## The tree
//
// Three levels, read from `WorldMapArea.dbc` + `Map.dbc`:
//
//   World (Map::Area::kWorldUiMapID — the engine's "continent -1" view)
//     +- Continent (Kalimdor, Eastern Kingdoms)
//          +- Zone (Durotar, Elwynn Forest, ...)
//
// A zone is named by its positive `AreaTable.dbc` area id. The continent
// level carries no AreaTable id (its `WorldMapArea` rows have areaID 0), so
// it uses the negative `-(WorldMapArea row)` half of the uiMapID space — see
// the uiMapID section in `Map::Area`. Instance maps (dungeons, raids,
// battlegrounds) are the same shape as continents: an areaID-0 row,
// addressed negatively. The world has no row on stock data, so it has its
// own id and no geometry — the coordinate functions report nothing for it.
//
// A zone's parent is the continent-spanning row of the `Map.dbc` map it sits
// on. Each continent's parent is the world map.
//
// ## mapType
//
// `Enum.UIMapType`: Cosmic 0, World 1, Continent 2, Zone 3, Dungeon 4. A
// positive id is a Zone, except the world map. A negative id takes its type
// from the `Map.dbc` instance type of the map it names (0 = world map →
// Continent, anything else → Dungeon).

#include "Game.h"
#include "Offsets.h"
#include "dbc/Lookup.h"
#include "dbc/Names.h"
#include "lua/Arg.h"
#include "map/Area.h"
#include "map/Instance.h"
#include "storm/File.h"

#include <cstdint>
#include <cstdio>

namespace Map::MapInfo {

namespace {

// Enum.UIMapType. 1.12 has no maps of the types 0, 5 and 6.
constexpr int kMapTypeWorld = 1;
constexpr int kMapTypeContinent = 2;
constexpr int kMapTypeZone = 3;
constexpr int kMapTypeDungeon = 4;
constexpr int kMapTypeOrphan = 6;
const Game::Lua::EnumIntegerEntry kUIMapTypeEntries[] = {
    {"Cosmic", 0},
    {"World", kMapTypeWorld},
    {"Continent", kMapTypeContinent},
    {"Zone", kMapTypeZone},
    {"Dungeon", kMapTypeDungeon},
    {"Micro", 5},
    {"Orphan", kMapTypeOrphan},
};

const uint8_t *MapRecord(int mapID) {
    return DBC::Record(Offsets::VAR_MAP_RECORDS, Offsets::VAR_MAP_COUNT, static_cast<uint32_t>(mapID));
}

// Localized `Map.dbc` display name ("Eastern Kingdoms", "Deadmines"), or null.
const char *MapName(int mapID) {
    return DBC::LocalizedString(MapRecord(mapID), Offsets::OFF_MAP_NAME);
}

// The WorldMapArea directory name of a row ("Kalimdor", "World", ""), or null.
const char *RowName(int row) {
    if (row <= 0)
        return nullptr;
    const uint8_t *rec = DBC::Record(Offsets::VAR_WORLDMAP_AREA_RECORDS,
                                     Offsets::VAR_WORLDMAP_AREA_COUNT,
                                     static_cast<uint32_t>(row));
    if (rec == nullptr)
        return nullptr;
    return Game::Read<const char *>(rec, Offsets::OFF_WMA_NAME);
}

// The world view's map directory, `Interface\WorldMap\World\World1..12` —
// the tiles the engine draws for it (benilla-re loadingscreen/route: the
// route map at 0x00406F20 draws the same 12). Also the world map's name.
constexpr const char *kWorldMapDir = "World";

// The map directory of `uiMapID` ("Kalimdor", "World", ""), or null.
const char *MapDir(int uiMapID) {
    if (uiMapID == Map::Area::kWorldUiMapID)
        return kWorldMapDir;
    return RowName(Map::Area::RowForUiMapID(uiMapID));
}

// True for an areaID-0 row of a world map that is not that map's continent
// row — a zero-rect duplicate such as Turtle's "World" row. It names no map.
bool IsStrayRow(int row, int mapID) {
    return Map::Instance::Type(mapID) == 0 && Map::Area::ContinentRowForMapID(mapID) != row;
}

struct Details {
    const char *name = nullptr;
    int mapType = kMapTypeZone;
    int parentMapID = 0;
};

// The details of `uiMapID`, or false when the id names no map.
bool ReadDetails(int uiMapID, Details &out) {
    const int row = Map::Area::RowForUiMapID(uiMapID);
    if (uiMapID == Map::Area::kWorldUiMapID) {
        // The whole-world map: no row, no parent.
        out.name = kWorldMapDir;
        out.mapType = kMapTypeWorld;
    } else if (row <= 0) {
        return false;
    } else if (uiMapID > 0) {
        // A zone: AreaTable name, parented to its continent.
        out.name = DBC::AreaName(static_cast<uint32_t>(uiMapID),
                                 /*resolveToParent=*/false);
        out.mapType = kMapTypeZone;
        int continentID = 0;
        if (Map::Area::RowRect(row, nullptr, &continentID)) {
            const int contRow = Map::Area::ContinentRowForMapID(continentID);
            if (contRow > 0)
                out.parentMapID = -contRow;
        }
    } else {
        // A continent or instance map: Map.dbc supplies the display name and
        // the type; continents hang off the world map.
        int mapID = 0;
        Map::Area::RowRect(row, nullptr, &mapID);
        if (IsStrayRow(row, mapID))
            return false;
        const int instanceType = Map::Instance::Type(mapID);
        out.name = MapName(mapID);
        if (out.name == nullptr)
            out.name = RowName(row); // custom map with no Map.dbc row
        if (instanceType == 0) {
            out.mapType = kMapTypeContinent;
            out.parentMapID = Map::Area::kWorldUiMapID;
        } else {
            out.mapType = kMapTypeDungeon;
        }
    }
    return true;
}

void PushDetails(void *L, int uiMapID, const Details &details) {
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "mapID", static_cast<double>(uiMapID));
    Game::Lua::SetFieldString(L, "name", details.name);
    Game::Lua::SetFieldNumber(L, "mapType", static_cast<double>(details.mapType));
    Game::Lua::SetFieldNumber(L, "parentMapID", static_cast<double>(details.parentMapID));
    Game::Lua::SetFieldNumber(L, "flags", 0.0);
}

// Builds the UiMapDetails table for `uiMapID` and leaves it on the stack top.
// Returns false (pushing nothing) when the id names no map.
bool PushMapInfo(void *L, int uiMapID) {
    Details details;
    if (!ReadDetails(uiMapID, details))
        return false;
    PushDetails(L, uiMapID, details);
    return true;
}

// `C_Map.GetMapInfo(uiMapID)` — the map's details table, or nil.
int __fastcall Script_GetMapInfo(void *L) {
    const bool ok = Game::Lua::IsNumber(L, 1);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;
    Game::Lua::SetTop(L, 0);
    if (!ok || !PushMapInfo(L, uiMapID))
        Game::Lua::PushNil(L);
    return 1;
}

// What GetMapChildrenInfo gathers into the table on the stack top.
struct ChildQuery {
    bool anyType = true;
    int mapType = 0;
    bool allDescendants = false;
    int count = 0;
};

// Appends the maps one level below `uiMapID`: the continents of the world map,
// or the zones of a continent / instance map; a zone has none. 1.60.1's walk
// (0x1426BB3F0): each child that has the asked type, then what is below it,
// whether or not the child itself was of that type.
void AppendChildren(void *L, int uiMapID, ChildQuery &query) {
    const int row = Map::Area::RowForUiMapID(uiMapID);

    // A zone (positive id) has no children; anything else enumerates below.
    const bool wantContinents = uiMapID == Map::Area::kWorldUiMapID;
    int parentMapDbcID = 0;
    const bool wantZones = (row > 0) && uiMapID < 0 &&
                           Map::Area::RowRect(row, nullptr, &parentMapDbcID) &&
                           !IsStrayRow(row, parentMapDbcID);
    if (!wantContinents && !wantZones)
        return;

    const int count = Game::Read<int>(Offsets::VAR_WORLDMAP_AREA_COUNT);
    for (int id = 1; id <= count; ++id) {
        const uint8_t *rec = DBC::Record(Offsets::VAR_WORLDMAP_AREA_RECORDS,
                                         Offsets::VAR_WORLDMAP_AREA_COUNT,
                                         static_cast<uint32_t>(id));
        if (rec == nullptr)
            continue;
        const int areaID = Game::Read<int>(rec, Offsets::OFF_WMA_AREA_ID);
        const int mapID = Game::Read<int>(rec, Offsets::OFF_WMA_MAP_ID);

        int childID = 0;
        if (wantContinents) {
            // The continent-spanning row of each world map.
            if (areaID != 0 || Map::Instance::Type(mapID) != 0)
                continue;
            if (Map::Area::ContinentRowForMapID(mapID) != id)
                continue; // a stray zero-rect duplicate (Turtle's "World" row)
            childID = -id;
        } else {
            // Zone rows of this map.
            if (areaID == 0 || mapID != parentMapDbcID)
                continue;
            childID = areaID;
        }

        Details details;
        if (ReadDetails(childID, details) && (query.anyType || details.mapType == query.mapType)) {
            Game::Lua::PushNumber(L, static_cast<double>(++query.count));
            PushDetails(L, childID, details);
            Game::Lua::SetTable(L, -3);
        }
        if (query.allDescendants)
            AppendChildren(L, childID, query);
    }
}

// `C_Map.GetMapChildrenInfo(uiMapID [, mapType, allDescendants])` — the maps
// below `uiMapID`, one level or all, of one type or any. Always returns a table.
int __fastcall Script_GetMapChildrenInfo(void *L) {
    constexpr const char *kUsage =
        "Usage: local info = C_Map.GetMapChildrenInfo(uiMapID [, mapType, allDescendants])";
    const bool ok = Game::Lua::IsNumber(L, 1);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;
    ChildQuery query;
    query.anyType = Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL;
    uint32_t mapType = 0;
    if (!Game::Lua::Arg::Enum(L, 2, kUsage, kMapTypeOrphan, mapType, true) ||
        !Game::Lua::Arg::Bool(L, 3, kUsage, query.allDescendants, true))
        return 0;
    query.mapType = static_cast<int>(mapType);

    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    if (ok)
        AppendChildren(L, uiMapID, query);
    return 1;
}

// `C_Map.GetMapInfoAtPosition(uiMapID, x, y)` — the zone at a normalized
// (0..1) point on `uiMapID`, or nil when the point is on no zone.
int __fastcall Script_GetMapInfoAtPosition(void *L) {
    const bool ok = Game::Lua::IsNumber(L, 1) && Game::Lua::IsNumber(L, 2) &&
                    Game::Lua::IsNumber(L, 3);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;
    const double px = ok ? Game::Lua::ToNumber(L, 2) : 0.0;
    const double py = ok ? Game::Lua::ToNumber(L, 3) : 0.0;

    const int row = ok ? Map::Area::RowForUiMapID(uiMapID) : -1;
    double worldX = 0.0, worldY = 0.0;
    int mapID = 0;
    int areaID = 0;
    double mapX = 0.0, mapY = 0.0;
    const bool have =
        row > 0 &&
        Map::Area::RowRect(row, nullptr, &mapID) &&
        Map::Area::WorldFromRow(row, px, py, &worldX, &worldY) &&
        Map::Area::ZonePercent(mapID, static_cast<float>(worldX),
                               static_cast<float>(worldY), &areaID, &mapX, &mapY);

    Game::Lua::SetTop(L, 0);
    if (!have || !PushMapInfo(L, areaID))
        Game::Lua::PushNil(L);
    return 1;
}

// A map's background is this many tiles (`NUM_WORLDMAP_DETAIL_TILES`).
constexpr int kWorldMapDetailTiles = 12;

bool FileExists(const char *path) {
    return Storm::File::Exists(path);
}

// Builds tile `n`'s texture path (1-based) for map directory `dir`, without
// the file extension — the form `SetTexture` takes.
void BuildTilePath(char *out, size_t size, const char *dir, int n) {
    std::snprintf(out, size, "Interface\\WorldMap\\%s\\%s%d", dir, dir, n);
}

// True when the client ships the map directory's first background tile —
// the test for "this map has art".
bool DirHasArt(const char *dir) {
    if (dir == nullptr || dir[0] == '\0')
        return false;
    char path[0x120];
    BuildTilePath(path, sizeof(path), dir, 1);
    char probe[0x140];
    std::snprintf(probe, sizeof(probe), "%s.blp", path);
    return FileExists(probe);
}

// `C_Map.MapHasArt(uiMapID)` — whether the map has a drawable background.
//
// A map's art is the tile set `Interface\WorldMap\<dir>\<dir>1..12`, where
// `<dir>` is the WorldMapArea row's own name — the same directory the world
// map frame builds its tile paths from. So the question is answered by
// probing for the first tile: a row with no name, or one whose art the
// client doesn't ship, has none.
//
// Note this is independent of whether a map has a coordinate rect. The
// whole-world map has art but no rect, and an instance row can have a rect
// but ship no art.
int __fastcall Script_MapHasArt(void *L) {
    const bool ok = Game::Lua::IsNumber(L, 1);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;

    const bool hasArt = ok && DirHasArt(MapDir(uiMapID));

    Game::Lua::SetTop(L, 0);
    Game::Lua::PushBool(L, hasArt);
    return 1;
}

// `C_Map.GetMapArtLayers(uiMapID)` — the map's art layers, as an array of
// layer descriptions. Always returns a table; a map with no art gives an
// empty one.
//
// This client draws a map's background as one fixed layer, so there is at
// most a single entry, and it is the same for every map that has art: a
// 1002x668 canvas tiled in 256-pixel squares (a 4x3 grid — the twelve tiles
// the world map frame draws). There is no zoom within a map, so the scale
// range is 1 to 1 with no extra zoom steps.
int __fastcall Script_GetMapArtLayers(void *L) {
    const bool ok = Game::Lua::IsNumber(L, 1);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;
    const bool hasArt = ok && DirHasArt(MapDir(uiMapID));

    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    if (!hasArt)
        return 1;

    Game::Lua::PushNumber(L, 1.0);
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "layerWidth", Map::Area::kMapCanvasWidth);
    Game::Lua::SetFieldNumber(L, "layerHeight", Map::Area::kMapCanvasHeight);
    Game::Lua::SetFieldNumber(L, "tileWidth",
                              static_cast<double>(Map::Area::kMapTileSize));
    Game::Lua::SetFieldNumber(L, "tileHeight",
                              static_cast<double>(Map::Area::kMapTileSize));
    Game::Lua::SetFieldNumber(L, "minScale", 1.0);
    Game::Lua::SetFieldNumber(L, "maxScale", 1.0);
    Game::Lua::SetFieldNumber(L, "additionalZoomSteps", 0.0);
    Game::Lua::SetTable(L, -3);
    return 1;
}

// `C_Map.GetMapArtLayerTextures(uiMapID, layerIndex)` — the background tile
// textures for one of a map's art layers, in draw order (left to right, top
// to bottom).
//
// A map here has exactly one art layer, the 12-tile background the world map
// frame draws, so `layerIndex` 1 returns it and any other index returns an
// empty table. Always returns a table.
//
// Entries are texture PATHS, ready to hand to `SetTexture`, rather than the
// numeric file ids the modern call returns — this client identifies a texture
// by its path, which is the same substitution `C_Map.GetMapOverlays` makes
// for its `fileDataIDs`. Tiles the client doesn't ship are skipped, so a map
// with no art gives an empty table.
int __fastcall Script_GetMapArtLayerTextures(void *L) {
    const bool ok = Game::Lua::IsNumber(L, 1) && Game::Lua::IsNumber(L, 2);
    const int uiMapID = ok ? static_cast<int>(Game::Lua::ToNumber(L, 1)) : 0;
    const int layerIndex = ok ? static_cast<int>(Game::Lua::ToNumber(L, 2)) : 0;
    const char *dir = (ok && layerIndex == 1) ? MapDir(uiMapID) : nullptr;

    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    if (dir == nullptr || dir[0] == '\0')
        return 1;

    int outIdx = 0;
    for (int n = 1; n <= kWorldMapDetailTiles; ++n) {
        char path[0x120];
        BuildTilePath(path, sizeof(path), dir, n);
        char probe[0x140];
        std::snprintf(probe, sizeof(probe), "%s.blp", path);
        if (!FileExists(probe))
            continue;
        outIdx += 1;
        Game::Lua::PushNumber(L, static_cast<double>(outIdx));
        Game::Lua::PushString(L, path);
        Game::Lua::SetTable(L, -3);
    }
    return 1;
}

// `C_Map.GetFallbackWorldMapID()` — the uiMapID of the whole-world map, the
// safe default when no better map is known.
int __fastcall Script_GetFallbackWorldMapID(void *L) {
    Game::Lua::SetTop(L, 0);
    Game::Lua::PushNumber(L, static_cast<double>(Map::Area::kWorldUiMapID));
    return 1;
}

const Game::Doc::Field kUiMapDetailsFields[] = {
    Game::Doc::Req("mapID", "number"),
    Game::Doc::Req("name", "cstring"),
    Game::Doc::Req("mapType", "number",
                   "1 for the world map, 2 for a continent, 3 for a zone, 4 for a dungeon."),
    Game::Doc::Req("parentMapID", "number",
                   "The map one level up; 0 for the world map and for dungeon maps."),
    Game::Doc::Req("flags", "number", "Always 0."),
};
const Game::Doc::Structure kUiMapDetails{"UiMapDetails", "Map", kUiMapDetailsFields,
                                         "A map's name, type, and place in the map tree."};

const Game::Doc::Field kUiMapLayerInfoFields[] = {
    Game::Doc::Req("layerWidth", "number"),
    Game::Doc::Req("layerHeight", "number"),
    Game::Doc::Req("tileWidth", "number"),
    Game::Doc::Req("tileHeight", "number"),
    Game::Doc::Req("minScale", "number"),
    Game::Doc::Req("maxScale", "number"),
    Game::Doc::Req("additionalZoomSteps", "number"),
};
const Game::Doc::Structure kUiMapLayerInfo{"UiMapLayerInfo", "Map", kUiMapLayerInfoFields,
                                           "The size and tiling of a map's background art."};

const Game::Doc::Field kUiMapIDArgs[] = {
    Game::Doc::Req("uiMapID", "number"),
};

const Game::Doc::Field kMapInfoRets[] = {
    Game::Doc::Opt("info", "UiMapDetails", nullptr, "Nil when no map has the ID."),
};
const Game::Doc::Function kGetMapInfo{"Returns the details of a map.", kUiMapIDArgs,
                                      kMapInfoRets};

const Game::Doc::Field kMapChildrenInfoArgs[] = {
    Game::Doc::Req("uiMapID", "number"),
    Game::Doc::Opt("mapType", "UIMapType", nullptr, "Only maps of this type; any type when nil."),
    Game::Doc::Opt("allDescendants", "bool", nullptr, "True for every level below the map, not only the next."),
};
const Game::Doc::Field kMapChildrenInfoRets[] = {
    Game::Doc::Req("info", "table", "An array of UiMapDetails; empty for a zone."),
};
const Game::Doc::Function kGetMapChildrenInfo{
    "Returns the details of the maps below a map.", kMapChildrenInfoArgs, kMapChildrenInfoRets};

const Game::Doc::Field kMapInfoAtPositionArgs[] = {
    Game::Doc::Req("uiMapID", "number"),
    Game::Doc::Req("x", "number", "From 0 to 1 across the map."),
    Game::Doc::Req("y", "number", "From 0 to 1 down the map."),
};
const Game::Doc::Field kMapInfoAtPositionRets[] = {
    Game::Doc::Opt("info", "UiMapDetails", nullptr, "Nil when no zone is at the point."),
};
const Game::Doc::Function kGetMapInfoAtPosition{
    "Returns the details of the zone at a point on a map.", kMapInfoAtPositionArgs,
    kMapInfoAtPositionRets};

const Game::Doc::Field kFallbackWorldMapIDRets[] = {
    Game::Doc::Req("uiMapID", "number"),
};
const Game::Doc::Function kGetFallbackWorldMapID{
    "Returns the ID of the whole-world map, the default map to show.", {},
    kFallbackWorldMapIDRets};

const Game::Doc::Field kMapHasArtRets[] = {
    Game::Doc::Req("hasArt", "bool"),
};
const Game::Doc::Function kMapHasArt{"Returns whether the client has background art for a map.",
                                     kUiMapIDArgs, kMapHasArtRets};

const Game::Doc::Field kMapArtLayerTexturesArgs[] = {
    Game::Doc::Req("uiMapID", "number"),
    Game::Doc::Req("layerIndex", "luaIndex", "A map has only layer 1."),
};
const Game::Doc::Field kMapArtLayerTexturesRets[] = {
    Game::Doc::Req("textures", "table",
                   "Texture paths, left to right then top to bottom; empty when the map has no "
                   "art."),
};
const Game::Doc::Function kGetMapArtLayerTextures{
    "Returns the background tile textures of a map's art layer.", kMapArtLayerTexturesArgs,
    kMapArtLayerTexturesRets};

const Game::Doc::Field kMapArtLayersRets[] = {
    Game::Doc::Req("layerInfo", "table",
                   "An array of UiMapLayerInfo with at most one entry; empty when the map has "
                   "no art."),
};
const Game::Doc::Function kGetMapArtLayers{"Returns the art layers of a map.", kUiMapIDArgs,
                                           kMapArtLayersRets};

void RegisterLuaFunctions() {
    Game::Lua::RegisterIntegerEnum("Enum", "UIMapType", kUIMapTypeEntries, "Map");
    Game::Lua::RegisterTableFunction("C_Map", "GetMapInfo", &Script_GetMapInfo, &kGetMapInfo);
    Game::Lua::RegisterTableFunction("C_Map", "GetMapChildrenInfo",
                                     &Script_GetMapChildrenInfo, &kGetMapChildrenInfo);
    Game::Lua::RegisterTableFunction("C_Map", "GetMapInfoAtPosition",
                                     &Script_GetMapInfoAtPosition, &kGetMapInfoAtPosition);
    Game::Lua::RegisterTableFunction("C_Map", "GetFallbackWorldMapID",
                                     &Script_GetFallbackWorldMapID, &kGetFallbackWorldMapID);
    Game::Lua::RegisterTableFunction("C_Map", "MapHasArt", &Script_MapHasArt, &kMapHasArt);
    Game::Lua::RegisterTableFunction("C_Map", "GetMapArtLayerTextures",
                                     &Script_GetMapArtLayerTextures, &kGetMapArtLayerTextures);
    Game::Lua::RegisterTableFunction("C_Map", "GetMapArtLayers",
                                     &Script_GetMapArtLayers, &kGetMapArtLayers);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Map::MapInfo
