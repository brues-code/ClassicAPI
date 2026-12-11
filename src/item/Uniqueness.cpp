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

// `C_Item.GetItemUniqueness(itemInfo)` and the `*ByID` variant
// — uniqueness cap. Both read `ItemStats_C.m_maxCount` from the
// item's cached record; that's the only uniqueness signal vanilla
// carries. `1` = unique-equipped (one at a time); higher values
// cap the inventory count; `0` = unlimited.
//
// Both take an `ItemInfo` (every flavor's `ItemDocumentation.lua`, Classic
// Era included), read by 3.80.2's shared reader, ported as
// `Item::Location::IDForArg`: an itemID, an item GUID string, a link or the
// name of a carried item. They differ in what they return:
//
//   GetItemUniqueness(itemInfo) →
//       limitCategory (number, non-nilable),
//       limitMax      (number, non-nilable)
//
//   GetItemUniquenessByID(itemInfo) →
//       isUnique           (bool, non-nilable),
//       limitCategoryName  (string, nilable),
//       limitCategoryCount (number, nilable),
//       limitCategoryID    (number, nilable)
//
// Vanilla has no `LimitCategory.dbc` system (TBC+ addition for
// "Unique-Equipped: Brewfest Mug"-style cross-item category caps),
// so the category fields are always nil/0. `isUnique` collapses to
// `m_maxCount > 0`; `limitMax` and `limitCategoryCount` both surface
// the raw `m_maxCount`.

#include "Game.h"
#include "Offsets.h"
#include "item/Data.h"
#include "item/Location.h"
#include "item/Record.h"

#include <cstdint>

namespace Item::Uniqueness {

namespace {

// Returns the item's `m_maxCount` or -1 if the record isn't cached.
// `-1` is a "warm-and-bail" sentinel; caller pushes nothing on -1
// so the Lua side sees the modern "MayReturnNothing" behaviour.
int ReadMaxCount(uint32_t itemID) {
    const uint8_t *record = Item::PeekRecord(itemID);
    if (record == nullptr) {
        Item::Data::WarmCache(itemID);
        return -1;
    }
    return *reinterpret_cast<const int *>(
        record + Offsets::OFF_ITEMSTATS_MAX_COUNT);
}

} // namespace

// `GetItemUniqueness(itemInfo)` shape: `(limitCategory, limitMax)`.
static int __fastcall Script_GetItemUniqueness(void *L) {
    const int itemID = Item::Location::IDForArg(L, 1, Offsets::INVMGR_SEARCH_BANK);
    if (itemID <= 0)
        return 0;
    const int maxCount = ReadMaxCount(static_cast<uint32_t>(itemID));
    if (maxCount < 0)
        return 0; // cache miss — modern API documents "MayReturnNothing"
    Game::Lua::PushNumber(L, 0.0); // limitCategory (vanilla has no LimitCategory.dbc)
    Game::Lua::PushNumber(L, static_cast<double>(maxCount));
    return 2;
}

// `GetItemUniquenessByID(itemInfo)` shape:
// `(isUnique, limitCategoryName, limitCategoryCount, limitCategoryID)`.
static int __fastcall Script_GetItemUniquenessByID(void *L) {
    const int itemID = Item::Location::IDForArg(L, 1, Offsets::INVMGR_SEARCH_BANK);
    if (itemID <= 0)
        return 0;
    const int maxCount = ReadMaxCount(static_cast<uint32_t>(itemID));
    if (maxCount < 0)
        return 0;
    Game::Lua::PushBool(L, maxCount > 0);
    Game::Lua::PushNil(L);          // limitCategoryName (no categories in vanilla)
    if (maxCount > 0)
        Game::Lua::PushNumber(L, static_cast<double>(maxCount));
    else
        Game::Lua::PushNil(L);      // limitCategoryCount — nil when not limited
    Game::Lua::PushNil(L);          // limitCategoryID
    return 4;
}

// --- Documentation ----------------------------------------------------------

static const Game::Doc::Field kUniquenessArgs[] = {
    Game::Doc::Req("itemInfo", "ItemInfo",
                   "An item ID, an item GUID, an item link, or the name of a carried item."),
};
static const Game::Doc::Field kUniquenessRets[] = {
    Game::Doc::Opt("limitCategory", "number", nullptr,
                   "Always 0; nil for input that names no item or an item that is not cached."),
    Game::Doc::Opt("limitMax", "number", nullptr,
                   "How many of the item you can have; 0 for no limit."),
};
static const Game::Doc::Function kGetItemUniqueness{
    "Returns how many of the item you can have, and asks the server for an item that is not "
    "cached.",
    kUniquenessArgs, kUniquenessRets};

static const Game::Doc::Field kUniquenessByIDArgs[] = {
    Game::Doc::Req("itemInfo", "ItemInfo",
                   "An item ID, an item GUID, an item link, or the name of a carried item."),
};
static const Game::Doc::Field kUniquenessByIDRets[] = {
    Game::Doc::Opt("isUnique", "bool", nullptr,
                   "True when the number of the item you can have is limited; nil while the "
                   "item is not cached."),
    Game::Doc::Opt("limitCategoryName", "cstring", nullptr, "Always nil."),
    Game::Doc::Opt("limitCategoryCount", "number", nullptr,
                   "How many of the item you can have; nil when isUnique is false."),
    Game::Doc::Opt("limitCategoryID", "number", nullptr, "Always nil."),
};
static const Game::Doc::Function kGetItemUniquenessByID{
    "Returns whether an item is unique, and asks the server for an item that is not cached.",
    kUniquenessByIDArgs, kUniquenessByIDRets};

static void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemUniqueness",
                                     &Script_GetItemUniqueness, &kGetItemUniqueness);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemUniquenessByID",
                                     &Script_GetItemUniquenessByID, &kGetItemUniquenessByID);
}

static const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace Item::Uniqueness
